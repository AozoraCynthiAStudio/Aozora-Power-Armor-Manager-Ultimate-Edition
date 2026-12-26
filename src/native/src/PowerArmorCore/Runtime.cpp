#include "Runtime.h"
#include "MarkerSettle.h"
#include "RE/msvc/LegacyFunction.h"
#include "ServiceClock.h"
#include "NativeDeploy.h"
#include "DeployRoute.h"
#include "InteractionTarget.h"
#include "ViewTarget.h"
#include "PowerArmorPersistence/Store.h"
#include "PowerArmorUIBridge/Menu.h"
#include "RE/P/PowerArmor.h"
#include "RE/T/ThumbstickEvent.h"
#include "RE/E/ExtraTextDisplayData.h"
#include "RE/S/SendHUDMessage.h"
#include "RE/B/BSScript_Internal_VirtualMachine.h"
#include "RE/B/BSScriptUtil.h"
#include "RE/S/ShaderReferenceEffect.h"
#include <bit>
#include <atomic>
#include <chrono>
#include <thread>
#include <cmath>
#include <algorithm>
#include <map>
#include <unordered_set>

// This local CommonLibF4 SDK declares the callback base destructor but supplies
// no definition. The base owns only its intrusive refcount; no engine cleanup.
namespace RE::BSScript { IStackCallbackFunctor::~IStackCallbackFunctor() = default; }

namespace Aozora::PA::Core {
bool PlayerNearDeploymentDestination(const Pose& destination);
namespace {
bool nativeWarehouseDeploy=true;
bool og163Placement=false, directPrimaryReads=false;
using Clock = std::chrono::steady_clock;
using Ref = RE::NiPointer<RE::TESObjectREFR>;
struct AliasJob {
    std::uint32_t token{0}, epoch{0}, slot{0};
    int kind{0};
    Ref target;
    Clock::time_point deadline;
    bool claimed{false};
    Clock::time_point queuedAt{};
    std::shared_ptr<PumpTicket> moveWorker;
    bool moveAuthorized{false}, replySubmitted{false};
    std::shared_ptr<PumpTicket> readWorker;
    bool readFallback{false};
};
struct Active {
    std::uint32_t slot{0}, request{0};
    Ref frame;
    Pose destination;
    Clock::time_point deadline;
    Error failure{Error::None};
    bool worldMayHaveChanged{false}, reconcileOnly{false};
    bool effectAttempted{false};
    Clock::time_point effectUntil{};
    RE::NiPointer<RE::ShaderReferenceEffect> transferEffect;
    Clock::time_point gateDeadline{};
    std::shared_ptr<std::atomic<int>> riftResult;
    bool moveAliasVerified{false};
    bool ogBurstPending{false}, ogBurstDeploy{false};
    bool gateReady{false}, deploymentPrepared{false};
    Clock::time_point deployStarted{}, deployNoticeAt{};
    bool deploySlow{false}, poseLogged{false};
    ArrivalWatch arrival{};
    ModelRetry modelRetry{};
    bool confirmingHidden{false};
    bool checkSpace{true};
    DeployPlan plan{};
    std::shared_ptr<PumpTicket> previousMove;
    bool nativeUnconfirmed{false};
    bool nativeRequested{false}, probePassed{false}, nativeStarted{false};
};
std::array<Ref, kSlotCount> anchors;
std::array<Ref, kSlotCount> evidence;
std::array<bool, kSlotCount> scanned{};
AliasJob job;
Active active;
void TraceDeploy(const char* stage) {
    if (active.deployStarted==Clock::time_point{}) return;
    const auto elapsed=std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now()-active.deployStarted);
    REX::INFO("APMU deploy request={} slot={} frame={:08X} stage={} elapsedMs={}",
        active.request,active.slot,active.frame->GetFormID(),stage,elapsed.count());
}
Ref captured, focusedFrame;
struct CameraPreview {
    MarkerSettle marker{};
    Clock::time_point started{}, previous{}, sampleAt{};
    float initialError{0}, initialX{0}, initialY{0}, initialYaw{0}, initialPitch{0};
    bool turning{false}, startedInCamera{false}, wroteAngle{false};
} preview;
std::uint32_t pendingPrimaryFrame = 0;
View view;
std::uint64_t runtimeEpoch = ~std::uint64_t{0};
std::uint32_t nextToken = 0, questID = 0, selected = 1;
bool ready = false, scanNeeded = false, scanRequested = false;
Clock::time_point heartbeat{}, detailsAt{};
ServiceClock serviceClock;
PumpGate pumpGate;
class PumpCallback final : public RE::BSScript::IStackCallbackFunctor {
public:
    explicit PumpCallback(std::shared_ptr<PumpTicket> ticket):ticket_(std::move(ticket)){}
    void CallQueued() override {}
    void CallCanceled() override { ticket_->store(PumpStatus::Canceled); }
    void StartMultiDispatch() override {}
    void EndMultiDispatch() override {}
    void operator()(RE::BSScript::Variable) override { ticket_->store(PumpStatus::Complete); }
private:
    std::shared_ptr<PumpTicket> ticket_;
};
class InstituteBurstCallback final : public RE::BSScript::IStackCallbackFunctor {
public:
    InstituteBurstCallback(std::uint32_t frameID,bool deploy,std::shared_ptr<std::atomic<int>> result):frameID_(frameID),deploy_(deploy),result_(std::move(result)){}
    void CallQueued() override {}
    void CallCanceled() override {
        result_->store(-1);
        REX::WARN("APMU institute burst script canceled frame={:08X} deploy={}",frameID_,deploy_);
    }
    void StartMultiDispatch() override {}
    void EndMultiDispatch() override {}
    void operator()(RE::BSScript::Variable result) override {
        if (!result.is<std::int32_t>()) {
            result_->store(-1);
            REX::WARN("APMU institute burst script returned unexpected type frame={:08X} deploy={}",frameID_,deploy_);
            return;
        }
        const auto code=RE::BSScript::get<std::int32_t>(result);
        result_->store(code);
        REX::INFO("APMU institute burst script result frame={:08X} deploy={} code={}",frameID_,deploy_,code);
    }
private:
    std::uint32_t frameID_;
    bool deploy_;
    std::shared_ptr<std::atomic<int>> result_;
};
bool Suspended() {
    const auto* ui=RE::UI::GetSingleton();
    if (!ui) return true;
    // kModal only controls routing. Our menu does not set kPausesGame.
    for (const auto& entry:ui->menuStack)
        if(entry && entry->menuFlags.any(RE::UI_MENU_FLAGS::kPausesGame)) return true;
    return ui->freezeFramePause!=0 || ui->freezeFrameMenuBG!=0;
}
std::uint32_t Token();
void PumpController(Clock::time_point now) {
    if (!UsesNativeAliasDispatch()) return;
    // No reply and the read-only stack has ended. Retire its token before
    // sending the same check to the normal worker. Keep the original deadline.
    if (job.readWorker && NeedsReadFallback(job.readWorker->load(),job.replySubmitted)) {
        const auto previous=job.token;
        job.token=Token();
        job.readWorker.reset();
        job.claimed=false;
        job.readFallback=true;
        REX::WARN("APMU direct read fallback oldToken={} token={} kind={}",previous,job.token,job.kind);
    }
    if (!UsesNativeDispatch() && (!job.kind || job.claimed)) return;
    auto* vm=RE::BSScript::Internal::VirtualMachine::GetSingleton();
    if(!vm)return;
    auto ticket=pumpGate.Start(now,active.deployStarted!=Clock::time_point{} && !job.claimed ? job.token : 0); if(!ticket)return;
    RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> callback{new PumpCallback(ticket)};
    if (!job.claimed && !job.readFallback && job.target && job.slot==active.slot &&
        active.failure==Error::None && active.frame.get()==job.target.get() &&
        DirectReadEligible(directPrimaryReads,job.slot,job.kind,active.nativeRequested,
            active.nativeStarted,active.effectAttempted)) {
        job.claimed=true;
        job.readWorker=ticket;
        const bool preflight=job.kind==kDeployProbe;
        TraceDeploy(preflight?"probe-read-dispatch":"final-read-dispatch");
        const auto id=std::bit_cast<std::int32_t>(job.target->GetFormID());
        if (!static_cast<RE::BSScript::IVirtualMachine*>(vm)->DispatchStaticCall(
            "AozoraPowerArmorManager","ReadPrimaryDeployment",callback,
            static_cast<int>(job.token),static_cast<int>(job.epoch),id,preflight)) {
            ticket->store(PumpStatus::Canceled);
            REX::WARN("APMU direct read rejected token={} kind={}",job.token,job.kind);
        }
        return;
    }
    if(!static_cast<RE::BSScript::IVirtualMachine*>(vm)->DispatchStaticCall(
        "AozoraPowerArmorManager","PollController",callback,static_cast<int>(g_epoch.load()))) {
        ticket->store(PumpStatus::Canceled);
        REX::ERROR("APMU controller pump dispatch failed epoch={}",g_epoch.load());
    }
}

std::uint32_t Token() { if (++nextToken > 0x7fffffff) nextToken = 1; return nextToken; }
std::uint32_t Epoch() { return static_cast<std::uint32_t>(g_epoch.load()); }
bool LegacyControllerLoaded(){
    // Plugins are fixed after startup. Do not log an absent optional plugin on
    // every UI snapshot and bury the actual capture/transaction diagnostics.
    static const bool present=LegacyPluginPresent();
    return present;
}
bool IsFrame(RE::TESObjectREFR* ref) {
    if (!ref || ref->IsDeleted()) return false;
    auto* base = ref->GetObjectReference();
    // FURN record flag bit 25 is Power Armor; independent of names and installed parts.
    return base && base->As<RE::TESFurniture>() && (base->formFlags & 0x02000000) != 0;
}
bool Previewable(RE::TESObjectREFR* frame) {
    // Discovery follows the rendered frame reference. Installed parts and occupancy are status, not discovery filters.
    return IsFrame(frame) && frame->Get3D() && frame->GetParentCell();
}
void SetManualTarget(const Ref& frame) {
    captured=frame;
    view.targetID=view.manualTarget=frame?frame->GetFormID():0;
    const auto* name=frame?frame->GetDisplayFullName():nullptr;
    view.targetName=name && *name?name:"";
    view.targetReason=frame?"Selected from the visible power armor list":"Select a visible power armor frame again";
    if (!frame || frame.get()!=focusedFrame.get()) view.markerVisible=false;
    ++view.session;if(!view.session)++view.session;
}
void TickCameraPreview(RE::PlayerCharacter& player, bool menuOpen, bool suspended) {
    if (!menuOpen) {
        preview={};focusedFrame.reset();view.focusTarget=0;view.candidates.clear();view.manualTarget=0;view.markerVisible=false;
        return;
    }
    if ((!view.manualTarget && !focusedFrame) || suspended) {
        if (preview.turning && suspended) REX::INFO("APMU focus end outcome=menu-suspended");
        preview.turning=false;
        preview.marker={};
        if(view.markerVisible){view.markerVisible=false;UI::QueueMarkerRefresh();}
        return;
    }
    const auto& shown=focusedFrame?focusedFrame:captured;
    if (!Previewable(shown.get())) {
        if (focusedFrame) {
            focusedFrame.reset();view.focusTarget=0;view.markerVisible=false;UI::QueueRefresh();
        } else if (!IsInteractionTargetLocked()) {
            SetManualTarget({});view.candidates.clear();UI::QueueRefresh();
        }
        preview={};
        return;
    }
    const auto now=Clock::now();
    PreviewCamera camera{};
    if (!ReadPreviewCamera(camera)) {
        if (preview.turning) REX::INFO("APMU focus end frame={:08X} outcome=unsupported-camera",shown->GetFormID());
        preview.turning=false;
        preview.marker={};
        if(view.markerVisible){view.markerVisible=false;UI::QueueMarkerRefresh();}
        return;
    }
    const auto point=PreviewChestPoint(*shown);
    auto markerPoint=point;
    // Lower the artwork on the chest while keeping the existing camera aim point.
    markerPoint.z-=12.0f;
    float x=0,y=0;
    const auto angle=PreviewAngle(camera,point);
    const bool onScreen=ProjectPreviewPoint(markerPoint,x,y) && PreviewAngle(camera,markerPoint)<90.0f;
    if (now>=preview.sampleAt) {
        const float distance=(shown->GetPosition()-player.GetPosition()).Length()/70.0f;
        const float markerX=std::clamp(x,0.0f,1.0f);
        const bool reveal=preview.marker.Update(preview.turning,onScreen,x,y);
        if (view.markerVisible!=reveal || (onScreen &&
            (std::abs(view.markerX-markerX)>0.001f || std::abs(view.markerY-y)>0.001f ||
                std::abs(view.markerDistance-distance)>0.05f))) {
            view.markerVisible=reveal;view.markerX=markerX;view.markerY=y;
            view.markerDistance=distance;
            UI::QueueMarkerRefresh();
        }
        preview.sampleAt=now+std::chrono::milliseconds(50);
    }
    if (!preview.turning) return;
    const auto playerAngle=player.data.angle;
    if (!preview.startedInCamera) {
        preview.startedInCamera=true;
        preview.initialError=angle;preview.initialX=x;preview.initialY=y;
        preview.initialYaw=playerAngle.z;preview.initialPitch=playerAngle.x;
        REX::INFO("APMU focus start frame={:08X} cameraState={} menuOpen={} errorDeg={} screen=({},{})",
            shown->GetFormID(),static_cast<int>(camera.state),menuOpen,angle,x,y);
    }
    float aimX=0,aimY=0;
    const bool aimOnScreen=ProjectPreviewPoint(point,aimX,aimY);
    const bool centered=aimOnScreen && angle<1.5f && std::abs(aimX-0.5f)<0.04f && std::abs(aimY-0.5f)<0.04f;
    if (centered || now-preview.started>=std::chrono::milliseconds(850) ||
        IsInteractionTargetLocked() || active.slot || job.kind) {
        REX::INFO("APMU focus end frame={:08X} menuOpen={} cameraState={} outcome={} initialErrorDeg={} finalErrorDeg={} initialScreen=({},{}) finalScreen=({},{}) playerYawDelta={} playerPitchDelta={}",
            shown->GetFormID(),menuOpen,static_cast<int>(camera.state),centered?(preview.wroteAngle?"centered":"already-centered"):
            (IsInteractionTargetLocked() || active.slot || job.kind)?"interrupted":"timeout",
            preview.initialError,angle,preview.initialX,preview.initialY,x,y,
            playerAngle.z-preview.initialYaw,playerAngle.x-preview.initialPitch);
        preview.turning=false;
        return;
    }
    const auto elapsed=std::chrono::duration<float>(now-preview.previous).count();
    preview.previous=now;
    if (elapsed>0.0f) {
        StepPreviewAim(player,camera,point,std::min(elapsed,0.033f));
        preview.wroteAngle=true;
    }
}
Ref Resolve(const Slot& slot) {
    if (!slot.frameID || !slot.identityResolved) return {};
    auto* form = RE::TESForm::GetFormByID(slot.frameID);
    auto* ref = form ? form->As<RE::TESObjectREFR>() : nullptr;
    return IsFrame(ref) ? Ref{ref} : Ref{};
}
Pose Position(RE::TESObjectREFR* ref) {
    Pose pose;
    auto* cell = ref ? ref->GetParentCell() : nullptr;
    if (!cell) return pose;
    pose.cellID = cell->GetFormID();
    if (cell->IsExterior() && cell->worldSpace) pose.worldID = cell->worldSpace->GetFormID();
    const auto pos = ref->GetPosition(); const auto angle = ref->data.angle;
    pose.position = {pos.x,pos.y,pos.z}; pose.angle = {angle.x,angle.y,angle.z};
    pose.disabled = ref->IsDisabled(); return pose;
}
bool Matches(RE::ObjectRefHandle handle, RE::TESObjectREFR* frame) {
    const auto ref = handle.get(); return ref && ref->GetFormID() == frame->GetFormID();
}
RE::TESObjectREFR* WarehouseMarker() {
    auto* handler=RE::TESDataHandler::GetSingleton();
    auto* form=handler?handler->LookupForm(0x80C,"AozoraPowerArmorManager.esp"):nullptr;
    return form?form->As<RE::TESObjectREFR>():nullptr;
}
bool InWarehouse(RE::TESObjectREFR* frame) {
    auto* marker=WarehouseMarker();
    return frame && marker && marker->GetParentCell() && frame->GetParentCell()==marker->GetParentCell();
}
bool WarehouseLanding(Pose& pose,bool reposition,bool checkSpace) {
    auto result=FindWarehouseLanding(reposition,checkSpace);
    if(result.size()!=7 || result[0]!=1.0f) return false;
    auto* player=RE::PlayerCharacter::GetSingleton();
    if (!player || !player->GetParentCell()) return false;
    pose=Position(player); pose.disabled=false;
    pose.position={result[1],result[2],result[3]};
    pose.angle={0,0,player->data.angle.z};
    return ValidPose(pose);
}
bool OccupiedKnown(RE::TESObjectREFR* frame) {
    auto* player = RE::PlayerCharacter::GetSingleton();
    // lastUsed alone is historical and insufficient. Pair it with active engine power-armor state.
    if (player && RE::PowerArmor::ActorInPowerArmor(*player) && Matches(player->lastUsedPowerArmor,frame)) return true;
    if (player && player->currentProcess && Matches(player->currentProcess->GetOccupiedFurniture(),frame)) return true;
    auto* cell = frame->GetParentCell();
    if (!cell) return false;
    bool occupied = false;
    cell->ForEachReferenceInRange(frame->GetPosition(),2048.0f,[&](RE::TESObjectREFR* ref) {
        auto* actor = ref ? ref->As<RE::Actor>() : nullptr;
        if (actor && actor->currentProcess) {
            auto* process = actor->currentProcess;
            if (Matches(process->GetOccupiedFurniture(),frame) ||
                (process->middleHigh && (Matches(process->middleHigh->currentFurniture,frame) ||
                                       Matches(process->middleHigh->occupiedFurniture,frame)))) occupied = true;
        }
        return occupied ? RE::BSContainer::ForEachResult::kStop : RE::BSContainer::ForEachResult::kContinue;
    });
    return occupied;
}
bool Occupied(RE::TESObjectREFR* frame) {
    // Unknown/unloaded occupancy blocks movement but is not positive driver evidence.
    return !frame || !frame->GetParentCell() || OccupiedKnown(frame);
}
Error Validate(RE::TESObjectREFR* frame, bool near, bool storedDeploy=false, bool boundRecall=false) {
    if (!frame) return Error::ReferenceMissing;
    if (!IsFrame(frame)) return Error::NotPowerArmor;
    auto* player = RE::PlayerCharacter::GetSingleton();
    if (!player || !player->GetParentCell()) return Error::PersistenceNotReady;
    // Combat alone does not block warehouse operations; frame safety checks remain below.
    if (storedDeploy && !frame->IsDisabled() && !InWarehouse(frame)) return Error::InvalidState;
    if ((storedDeploy || boundRecall) ? OccupiedKnown(frame) : Occupied(frame)) return Error::Occupied;
    if ((frame->GetHasOwner() || frame->GetOwner()) && !frame->IsAnOwner(player,true,true)) return Error::OwnershipDenied;
    if (near) {
        if (frame->IsDisabled()) return Error::InvalidState;
        const auto p = player->GetPosition(), f = frame->GetPosition();
        const auto a = Position(player), b = Position(frame);
        if (!b.cellID || (a.worldID ? a.worldID != b.worldID : a.cellID != b.cellID) ||
            std::pow(p.x-f.x,2)+std::pow(p.y-f.y,2)+std::pow(p.z-f.z,2) > 1024.0f*1024.0f) return Error::OutOfRange;
    }
    return Error::None;
}
bool Placement(Pose& pose) { return WarehouseLanding(pose,true,active.checkSpace); }
bool AtPose(RE::TESObjectREFR* ref, const Pose& pose, bool require3D=false) {
    if (!ref || !pose.resolved) return false;
    const auto actual = Position(ref);
    float distance = 0;
    for (std::size_t i=0;i<3;++i) { const auto delta=actual.position[i]-pose.position[i]; distance += delta*delta; }
    bool angles = true;
    for (std::size_t i=0;i<3;++i) if (std::abs(std::remainder(actual.angle[i]-pose.angle[i],6.2831853f)) > 0.12f) angles=false;
    // Exterior aliases can use a world's persistent cell; world+position is the space proof there.
    const bool space=pose.worldID ? actual.worldID==pose.worldID : actual.cellID==pose.cellID && !actual.worldID;
    return space && distance<=64*64 && actual.disabled==pose.disabled && angles && (!require3D || ref->Get3D());
}
bool TransferArrived(RE::TESObjectREFR* frame, const Pose& goal, Action action) {
    if (action!=Action::Store && action!=Action::Recall) return AtPose(frame,goal,action==Action::Deploy);
    if (!InWarehouse(frame)) return false;
    const auto actual=Position(frame);
    return actual.cellID==goal.cellID && !actual.disabled &&
        std::hypot(actual.position[0]-goal.position[0],actual.position[1]-goal.position[1],
            actual.position[2]-goal.position[2])<=64.0f;
}
bool Move(RE::TESObjectREFR* frame, const Pose& pose, bool recovery) {
    if (!pose.resolved || !ValidPose(pose) || !IsFrame(frame)) return false;
    auto* cellForm = RE::TESForm::GetFormByID(pose.cellID);
    auto* cell = cellForm ? cellForm->As<RE::TESObjectCELL>() : nullptr;
    if (!cell) return false;
    auto* worldForm = pose.worldID ? RE::TESForm::GetFormByID(pose.worldID) : nullptr;
    auto* world = worldForm ? worldForm->As<RE::TESWorldSpace>() : nullptr;
    if (pose.worldID && (!world || cell->worldSpace != world)) return false;
    frame->Disable();
    if (!frame->IsDisabled()) return false;
    if (frame->GetParentCell() != cell) {
        if (!recovery) TraceDeploy("placement-cell-transfer");
        frame->MoveRefToNewSpace(cell,world);
    }
    frame->SetLocationOnReference({pose.position[0],pose.position[1],pose.position[2]});
    frame->SetAngleOnReference({pose.angle[0],pose.angle[1],pose.angle[2]});
    if (!pose.disabled) { frame->Enable(false); if (recovery) frame->UpdateReference3D(); }
    return true; // verified on later game frames, never committed here
}
struct NativeFrameOps {
    RE::TESObjectREFR* frame;
    RE::TESObjectCELL* cell;
    RE::TESWorldSpace* world;
    const Pose& goal;
    template<class Fn> void Measure(const char* step,Fn call) const {
        const auto start=Clock::now();
        call();
        const auto us=std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-start).count();
        REX::INFO("APMU native deploy request={} step={} durationUs={}",active.request,step,us);
    }
    bool Disable() const {
        Measure("Disable",[&]{ if (!frame->IsDisabled()) frame->Disable(); });
        return frame->IsDisabled();
    }
    bool Transfer() const {
        Measure("MoveRefToNewSpace",[&]{ frame->MoveRefToNewSpace(cell,world); });
        auto* parent=frame->GetParentCell();
        return parent && (world ? parent->worldSpace==world : parent==cell);
    }
    void Position() const {
        Measure("SetLocationOnReference",[&]{ frame->SetLocationOnReference({goal.position[0],goal.position[1],goal.position[2]}); });
    }
    void Rotate() const {
        Measure("SetAngleOnReference",[&]{ frame->SetAngleOnReference({goal.angle[0],goal.angle[1],goal.angle[2]}); });
    }
    void Enable() const { Measure("Enable",[&]{ frame->Enable(false); }); }
};
void ReadInventory(RE::TESObjectREFR* frame) {
    view.inventory.clear();
    view.inventoryAvailable = IsFrame(frame);
    if (!view.inventoryAvailable || !frame->inventoryList) return;
    std::map<std::pair<std::string,std::uint32_t>,std::uint64_t> counts;
    const RE::BSAutoReadLock inventoryLock{frame->inventoryList->rwLock};
    for (const auto& item : frame->inventoryList->data) {
        if (!item.object) continue;
        const auto id = item.object->GetFormID();
        const auto full = RE::TESFullName::GetFullName(*item.object);
        const std::string baseName = full.empty() ? std::format("Unnamed item ({:08X})",id) : std::string(full);
        for (auto* stack = item.stackData.get(); stack; stack = stack->nextStack.get()) {
            if (!stack->GetCount()) continue;
            std::string name = baseName;
            if (stack->extra) if (auto* text = stack->extra->GetByType<RE::ExtraTextDisplayData>()) {
                const auto& actual = text->GetDisplayName(item.object);
                if (!actual.empty()) name = actual.c_str();
            }
            counts[{std::move(name),id}] += stack->GetCount();
        }
    }
    for (const auto& [key,count] : counts)
        view.inventory.push_back(count>1 ? std::format("{} ×{}",key.first,count) : key.first);
}
void NotifyBusy() {
    static auto last=Clock::time_point{};
    const auto now=Clock::now();
    if(now-last<std::chrono::seconds(2)) return;
    last=now;
    const auto message=UI::LocalizeHUDMessage("Power armor operation in progress. Please wait.");
    RE::SendHUDMessage::ShowHUDMessage(message.c_str(),nullptr,false,false);
}
void Result(Error error, const char* success = "Operation complete.",const char* failureOverride=nullptr) {
    view.resultCode = error; view.message = error == Error::None ? success : failureOverride?failureOverride:ErrorText(error);
    ++view.resultSerial;
    REX::INFO("APMU result={} slot={} message={}",static_cast<std::uint32_t>(error),active.slot,view.message);
    const auto hudMessage=UI::LocalizeHUDMessage(view.message);
    RE::SendHUDMessage::ShowHUDMessage(hudMessage.c_str(),nullptr,false,error != Error::None);
    UI::QueueRefresh();
}
void Alias(int kind, std::uint32_t slot, Ref target = {}) {
    job = {Token(),Epoch(),slot,kind,std::move(target),serviceClock.Now()+std::chrono::seconds(5)};
    job.queuedAt=Clock::now();
    REX::INFO("APMU alias request token={} epoch={} kind={} slot={} target={:08X}",job.token,job.epoch,kind,slot,job.target?job.target->GetFormID():0);
}
bool PlayTransferPulse(bool deploy,Clock::time_point now) {
    active.effectAttempted=true;
    auto* handler=RE::TESDataHandler::GetSingleton();
    auto* form=handler?handler->LookupForm(deploy?0x000F62AE:0x000E178E,"Fallout4.esm"):nullptr;
    auto* shader=form?form->As<RE::TESEffectShader>():nullptr;
    auto* root=active.frame?active.frame->Get3D():nullptr;
    if(!shader || !root) {
        REX::WARN("APMU transfer pulse unavailable slot={} deploy={} shader={} root={}",active.slot,deploy,shader!=nullptr,root!=nullptr);
        return false;
    }
    active.transferEffect=RE::NiPointer<RE::ShaderReferenceEffect>{
        active.frame->ApplyEffectShader(shader,deploy?1.5f:0.9f,nullptr,false,true,root,false)};
    if(!active.transferEffect) {
        REX::WARN("APMU transfer pulse rejected slot={} deploy={}",active.slot,deploy);
        return false;
    }
    active.effectUntil=now+std::chrono::milliseconds(deploy?900:400);
    REX::INFO("APMU institute shader start slot={} frame={:08X} deploy={}",active.slot,active.frame->GetFormID(),deploy);
    return true;
}
void StopTransferPulse() {
    if(active.transferEffect) {
        active.transferEffect->finished=true;
        active.transferEffect.reset();
    }
}
void CloseDeployGate() { active.gateReady=false; }
void PlayInstituteBurst(Clock::time_point now, bool deploy) {
    if (!UsesNativeDispatch()) {
        active.ogBurstPending=true;
        active.ogBurstDeploy=deploy;
        active.gateReady=true;
        active.gateDeadline=now+std::chrono::milliseconds(deploy?650:400);
        active.riftResult=std::make_shared<std::atomic<int>>(0);
        return;
    }
    auto* vm=RE::BSScript::Internal::VirtualMachine::GetSingleton();
    if (!vm || !active.frame) return;
    const auto frameID=active.frame->GetFormID();
    const auto scriptFrameID=std::bit_cast<std::int32_t>(frameID);
    active.riftResult=std::make_shared<std::atomic<int>>(0);
    RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> callback{new InstituteBurstCallback(frameID,deploy,active.riftResult)};
    const bool dispatched=static_cast<RE::BSScript::IVirtualMachine*>(vm)->DispatchStaticCall(
        "AozoraPowerArmorManager","PlayInstituteBurstByID",callback,scriptFrameID,deploy);
    if (!dispatched) {
        REX::WARN("APMU institute burst dispatch rejected deploy={}",deploy);
        return;
    }
    active.gateReady=true;
    active.gateDeadline=now+std::chrono::milliseconds(deploy?650:400);
}
bool WaitingForDeployGate(Clock::time_point now) {
    return active.gateReady && now<active.gateDeadline;
}
void Finish(bool rollback = false) {
    TraceDeploy(rollback?"rollback-verified":"commit-start");
    auto& repo = LockedRepository(); auto& slot = repo.slots[active.slot-1];
    if (rollback) {
        REX::INFO("APMU rollback verified slot={} frame={:08X} before={} phase={} originalCell={:08X} originalPos={},{},{} originalDisabled={} failure={}",
            active.slot,slot.frameID,static_cast<unsigned>(slot.journal.before),static_cast<unsigned>(slot.journal.phase),
            slot.journal.original.cellID,slot.journal.original.position[0],slot.journal.original.position[1],slot.journal.original.position[2],
            slot.journal.original.disabled,static_cast<unsigned>(active.failure));
        CompleteRollback(slot);
        if(active.failure==Error::RecoveryRequired){slot.error=Error::None;Result(Error::None,"Original position and state restored and verified.");}
        else if (active.failure==Error::VerificationTimeout && slot.state==SlotState::Stored) {
            slot.error=Error::None;
            Result(active.failure,"","Deployment did not complete. Armor is still stored.");
        }
        else{
            Result(active.failure,"","Transfer failed. Original state restored.");
            UI::QueueRefresh();
        }
    } else {
        const auto action = slot.journal.action;
        const auto error = Commit(repo,active.slot,active.request,true,true);
        Result(error,"Armor operation verified and complete.");
        if (error == Error::None && !active.reconcileOnly) {
            if (action == Action::Store) UI::PlayVoice(active.slot == 1 ? UI::Voice::RecallPrimary : UI::Voice::Store);
            if (action == Action::Recall) UI::PlayVoice(UI::Voice::RecallPrimary);
            if (action == Action::Deploy) {
                UI::PlayVoice(active.slot == 1 ? UI::Voice::SummonPrimary : UI::Voice::Deploy);
            }
        }
    }
    active = {}; job = {}; UI::QueueRefresh();
    if(!slot.frameID)evidence[static_cast<std::size_t>(&slot-repo.slots.data())].reset();
}
void ProtectActive(Error error,const char* reason=nullptr) {
    CloseDeployGate();
    StopTransferPulse();
    auto& slot = LockedRepository().slots[active.slot-1];
    evidence[active.slot-1]=active.frame;
    REX::ERROR("APMU protected slot={} frame={:08X} error={} originalError={} action={} phase={} worldChanged={} originalCell={:08X} originalPos={},{},{}",
        active.slot,slot.frameID,static_cast<unsigned>(error),static_cast<unsigned>(slot.error),
        static_cast<unsigned>(slot.journal.action),static_cast<unsigned>(slot.journal.phase),active.worldMayHaveChanged,
        slot.journal.original.cellID,slot.journal.original.position[0],slot.journal.original.position[1],slot.journal.original.position[2]);
    Abnormal(slot,error); EnsureDiagnosticBackup();
    if (!active.worldMayHaveChanged && !job.moveAuthorized && slot.journal.action==Action::Deploy && anchors[active.slot-1] &&
        anchors[active.slot-1]->GetFormID()==slot.frameID) slot.journal={};
    Result(error,"",reason); active = {}; job = {};
}
bool CancelUnchanged(Error error, bool aliasExists, std::uint32_t aliasID) {
    auto& slot=LockedRepository().slots[active.slot-1];
    if(!CanCancelUnchanged(slot,active.worldMayHaveChanged,
        (slot.journal.action==Action::Recall && !slot.journal.original.cellID && active.frame &&
         active.frame->GetFormID()==slot.frameID) || AtPose(active.frame.get(),slot.journal.original),aliasExists,aliasID))return false;
    REX::INFO("APMU safe cancellation slot={} frame={:08X} error={} phase={}; world unchanged and original alias verified",
        active.slot,slot.frameID,static_cast<unsigned>(error),static_cast<unsigned>(slot.journal.phase));
    CompleteRollback(slot); slot.error=error;
    Result(error,"","Operation canceled. Original bay safely restored.");
    active={};job={};UI::QueueRefresh();return true;
}
void Rollback(Error error) {
    TraceDeploy("rollback-start");
    if (!active.slot) return;
    CloseDeployGate();
    StopTransferPulse();
    auto& slot = LockedRepository().slots[active.slot-1];
    if(CancelUnchanged(error,true,anchors[active.slot-1]?anchors[active.slot-1]->GetFormID():0))return;
    if (error!=Error::VerificationTimeout && slot.journal.action==Action::Deploy && active.frame &&
        anchors[active.slot-1] && anchors[active.slot-1]->GetFormID()==slot.frameID &&
        active.frame->GetFormID()==slot.frameID) {
        const bool storedInWarehouse=InWarehouse(active.frame.get());
        if (!storedInWarehouse && !active.frame->IsDisabled() && !Occupied(active.frame.get())) active.frame->Disable();
        if (storedInWarehouse || active.frame->IsDisabled()) {
            CompleteRollback(slot);
            Result(error,"","Deployment did not complete. Armor is still stored.");
            active={};job={};UI::QueueRefresh();return;
        }
    }
    active.failure = error; slot.error = error; slot.journal.phase = Phase::Rollback;
    active.deadline = serviceClock.Now()+std::chrono::seconds(3);
    if (!active.frame || !slot.journal.original.resolved ||
        (!active.worldMayHaveChanged && !AtPose(active.frame.get(),slot.journal.original)) ||
        (!AtPose(active.frame.get(),slot.journal.original) &&
            (Occupied(active.frame.get()) || !Move(active.frame.get(),slot.journal.original,true)))) {
        ProtectActive(Error::RollbackFailed); return;
    }
    job = {}; UI::QueueRefresh();
}
bool Controller(RE::TESQuest* quest) { return quest && questID && quest->GetFormID() == questID; }
struct BootState {
    std::shared_ptr<PumpTicket> worker;
    unsigned attempts=0;
    Clock::time_point next{};
};
BootState boot;
void ServiceBoot(Clock::time_point now) {
    if (!UsesNativeAliasDispatch() || questID || boot.attempts>=3 || now<boot.next ||
        (boot.worker && boot.worker->load()==PumpStatus::Pending)) return;
    auto* vm=RE::BSScript::Internal::VirtualMachine::GetSingleton();
    if (!vm) return;
    boot.next=now+std::chrono::seconds(3);
    ++boot.attempts;
    boot.worker=std::make_shared<PumpTicket>(PumpStatus::Pending);
    RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> callback{new PumpCallback(boot.worker)};
    const bool queued=static_cast<RE::BSScript::IVirtualMachine*>(vm)->DispatchStaticCall(
        "AozoraPowerArmorManager","EnsureController",callback);
    if (!queued) boot.worker->store(PumpStatus::Canceled);
    REX::INFO("APMU controller bootstrap epoch={} attempt={} queued={}",Epoch(),boot.attempts,queued);
}
void ResetRuntime() {
    boot={};
    pendingPrimaryFrame = 0;
    runtimeEpoch = g_epoch; selected = 1; ready = false; scanNeeded = true; anchors.fill({}); evidence.fill({}); scanned.fill(false);
    job = {}; active = {}; captured.reset(); view = {}; preview = {}; focusedFrame.reset(); heartbeat = {}; questID = 0;
    serviceClock={};pumpGate={};scanRequested=false;
}
void RecoverJournal(std::uint32_t number) {
    auto& slot = LockedRepository().slots[number-1];
    auto ref = Resolve(slot);
    Error error = Error::None;
    if (!slot.identityResolved || !slot.journal.original.resolved) error=Error::FormMappingFailed;
    else if (!ref) error=Error::ReferenceMissing;
    else if (anchors[number-1] && anchors[number-1]->GetFormID()!=slot.frameID) error=Error::AliasMismatch;
    if (error!=Error::None) { Abnormal(slot,error);Result(error);return; }
    REX::WARN("APMU explicit journal recovery slot={} frame={:08X} error={} phase={} originalCell={:08X} originalPos={},{},{}",
        number,slot.frameID,static_cast<unsigned>(slot.error),static_cast<unsigned>(slot.journal.phase),
        slot.journal.original.cellID,slot.journal.original.position[0],slot.journal.original.position[1],slot.journal.original.position[2]);
    EnsureDiagnosticBackup();
    active = {number,Token(),ref,{},serviceClock.Now()+std::chrono::seconds(5),Error::RecoveryRequired,true};
    slot.journal.request = active.request; slot.journal.epoch = Epoch();
    if (!anchors[number-1]) { slot.journal.phase = Phase::Binding; Alias(1,number,ref); }
    else Rollback(Error::RecoveryRequired);
}
bool CanCancelDeployment(const Slot& slot) {
    const auto& anchor=anchors[active.slot-1];
    const auto phase=slot.journal.phase;
    return slot.journal.action==Action::Deploy &&
        (phase==Phase::Binding || phase==Phase::Mutating || phase==Phase::Verifying) &&
        (!active.worldMayHaveChanged || (job.kind==6 && !job.moveAuthorized)) &&
        active.frame && active.frame->GetFormID()==slot.frameID &&
        anchor && anchor->GetFormID()==slot.frameID &&
        AtPose(active.frame.get(),slot.journal.original);
}
void Tick() {
    UI::ServiceInventoryLaunchers();
    // Interaction value requests may invoke engine callbacks. Keep them outside the repository lock.
    const auto sampledEpoch=g_epoch.load();
    Ref aimedTarget;
    std::string aimReason;
    bool aimSampled=false;
    if(g_gameReady){
        auto* currentPlayer=RE::PlayerCharacter::GetSingleton();
        if(currentPlayer && currentPlayer->GetParentCell())
            aimSampled=TickInteractionProbe(sampledEpoch,aimedTarget,aimReason);
    }
    std::lock_guard lock(g_stateMutex);
    if (runtimeEpoch != g_epoch) ResetRuntime();
    if (!g_gameReady) return;
    auto* player = RE::PlayerCharacter::GetSingleton(); if (!player || !player->GetParentCell()) return;
    const bool suspended=Suspended();
    const auto now = serviceClock.Update(Clock::now(),suspended);
    const bool menuOpen=IsInteractionMenuOpen(g_epoch.load());
    TickCameraPreview(*player,menuOpen,suspended);
    if(aimSampled && menuOpen && !focusedFrame && !view.manualTarget && !IsInteractionTargetLocked() && !active.slot && !job.kind){
        const auto newTargetID=aimedTarget?aimedTarget->GetFormID():0;
        if(newTargetID!=view.targetID){
            captured=aimedTarget && IsFrame(aimedTarget.get())?aimedTarget:Ref{};
            view.targetID=captured?captured->GetFormID():0;
            const auto* name=captured?captured->GetDisplayFullName():nullptr;
            view.targetName=name && *name?name:"";
            view.targetReason=aimReason;
            ++view.session;if(!view.session)++view.session;
            REX::INFO("APMU live aim target session={} frame={:08X} reason={}",
                view.session,view.targetID,view.targetReason);
            UI::QueueRefresh();
        }else if(aimedTarget && IsFrame(aimedTarget.get())){
            captured=aimedTarget;
            view.targetReason=aimReason;
        }
    }
    if(suspended)return;
    ServiceBoot(now);
    PumpController(now);
    auto& repo = LockedRepository();
    const bool deploying=active.slot && active.deployStarted!=Clock::time_point{} &&
        repo.slots[active.slot-1].journal.action==Action::Deploy;
    if (deploying && !active.deploySlow && now>=active.deployNoticeAt) {
        active.deploySlow=true;
        TraceDeploy("still-processing");
        const auto message=UI::LocalizeHUDMessage("Deployment is still processing.");
        RE::SendHUDMessage::ShowHUDMessage(message.c_str(),nullptr,false,false);
        UI::QueueRefresh();
    }
    if (!deploying && (heartbeat == Clock::time_point{} ||
        now-heartbeat > std::chrono::seconds(UsesNativeDispatch()?5:15))) {
        ready = false; scanNeeded = true;
        if (active.slot) ProtectActive(Error::ControllerMissing);
        if(scanRequested){scanRequested=false;Result(Error::ControllerMissing);}
        return;
    }
    // The final primary-bay read cannot mutate an alias. Expiry protects the
    // journal without moving the frame again or releasing an in-flight worker.
    if (deploying && active.plan.switched && job.kind && !job.moveAuthorized &&
        now>=job.deadline+std::chrono::seconds(25)) {
        TraceDeploy("fallback-preflight-timeout");
        ProtectActive(Error::VerificationTimeout); UI::QueueRefresh(); return;
    }
    if (deploying && active.nativeStarted && job.kind==2 &&
        now>=job.deadline+std::chrono::seconds(25)) {
        TraceDeploy("native-final-check-timeout");
        ProtectActive(Error::VerificationTimeout);
        UI::QueueRefresh();
        return;
    }
    // Revoke only read-only checks or a move which cannot yet have started.
    // This runs under the same lock as AliasCurrent(beginMove).
    if (deploying && (job.kind==2 || job.kind==kDeployProbe || job.kind==6) && !job.moveAuthorized &&
        now>=job.deadline+std::chrono::seconds(25) && CanCancelDeployment(repo.slots[active.slot-1])) {
        TraceDeploy("unstarted-timeout");
        auto& slot=repo.slots[active.slot-1];
        CompleteRollback(slot);
        active={}; job={};
        Result(Error::VerificationTimeout,"","Deployment did not complete. Armor is still stored.");
        UI::QueueRefresh();
        return;
    }
    if (deploying && job.kind==6 && job.moveWorker &&
        job.moveWorker->load()!=PumpStatus::Pending && !job.replySubmitted) {
        REX::WARN("APMU deployment move stack ended without a reply token={} authorized={}",job.token,job.moveAuthorized);
        const auto workerStatus=job.moveWorker->load();
        active.worldMayHaveChanged=job.moveAuthorized;
        if (job.moveAuthorized && workerStatus==PumpStatus::Complete &&
            TransferArrived(active.frame.get(),active.destination,Action::Deploy)) {
            job={}; // Continue to the normal arrival and Alias verification.
        } else {
            Rollback(Error::VerificationTimeout);
            return;
        }
    }
    if (!deploying && job.kind && now > job.deadline) {
        if(job.kind==5){job={};Result(Error::VerificationTimeout);return;}
        if (active.slot && !active.worldMayHaveChanged && active.failure==Error::None &&
            repo.slots[active.slot-1].state!=SlotState::Abnormal) {
            // The timed-out bind may have executed. Query before releasing any identity.
            active.failure=Error::VerificationTimeout;Alias(2,active.slot,active.frame);
        } else if (active.slot) ProtectActive(Error::VerificationTimeout);
        else {
            job = {}; ready = false; scanNeeded = true;
            if(scanRequested){scanRequested=false;Result(Error::VerificationTimeout);}
        }
    }
    if (active.slot && !job.kind) {
        auto& slot = repo.slots[active.slot-1];
        if (!active.frame || !IsFrame(active.frame.get())) { ProtectActive(Error::ReferenceMissing); return; }
        auto& journal = slot.journal;
        if (journal.phase == Phase::Mutating) {
            // The alias check completed, but the player may have begun entering the frame.
            // Recall/unbind have not changed the world or the verified alias at this point.
            // A disabled-frame unbind only releases metadata; it does not touch the frame.
            const bool disabledUnbind=journal.action==Action::UnbindPrimary && active.frame->IsDisabled();
            if (!disabledUnbind && journal.before == SlotState::PrimaryDeployed && !active.worldMayHaveChanged &&
                anchors[active.slot-1] && anchors[active.slot-1]->GetFormID() == slot.frameID &&
                (active.frame->IsDisabled() || (journal.action==Action::Recall ? OccupiedKnown(active.frame.get()) : Occupied(active.frame.get())))) {
                CloseDeployGate();
                StopTransferPulse();
                CompleteRollback(slot);
                Result(Error::InvalidState, "", "Deployed armor is unavailable. Wait for the exit animation and try again.");
                active = {};
                UI::QueueRefresh();
                return;
            }
            const auto error = disabledUnbind ? Error::None : Validate(active.frame.get(),false,journal.action==Action::Deploy,journal.action==Action::Recall);
            if (error != Error::None) { Rollback(error); return; }
            if (journal.action == Action::Store || journal.action == Action::Recall) {
                if (!active.deploymentPrepared) {
                    active.deploymentPrepared=true;
                    if (journal.action!=Action::Recall || (active.frame->GetParentCell() && active.frame->Get3D())) {
                        PlayTransferPulse(false,now);
                        PlayInstituteBurst(now,false);
                    }
                }
                if (active.gateReady) {
                    const int status=active.riftResult?active.riftResult->load():-1;
                    if(status==0 && WaitingForDeployGate(now)) return;
                    // Per-operation atomic ticket prevents late callbacks from affecting later requests.
                    // Placement completion is an approximation, not a rendered-frame timestamp.
                    REX::INFO("APMU recall placement completed status={} slot={}",status,active.slot);
                    CloseDeployGate();
                }
                if(active.transferEffect && now<active.effectUntil) {
                    return;
                }
                StopTransferPulse();
                REX::INFO("APMU transfer hide slot={} frame={:08X} afterPulse={}",active.slot,active.frame->GetFormID(),active.effectUntil!=Clock::time_point{});
                auto* marker=WarehouseMarker();
                if (!marker || !marker->GetParentCell()) { Rollback(Error::MoveFailed); return; }
                active.worldMayHaveChanged=true;
                active.destination=Position(marker);
                const auto index=active.slot-1;
                active.destination.position[0]+=static_cast<float>(index%10)*256.0f;
                active.destination.position[1]+=static_cast<float>(index/10)*256.0f;
                active.destination.angle={0,0,0};
                active.destination.disabled=false;
                journal.phase=Phase::Verifying;active.deadline=now+std::chrono::seconds(6);
                Alias(6,active.slot,active.frame);UI::QueueRefresh();return;
                CloseDeployGate();
            } else if (journal.action == Action::Deploy) {
                TraceDeploy("placement-recheck-start");
                Pose checked;
                const bool warehouse=InWarehouse(active.frame.get());
                if ((active.plan.route!=DeployRoute::Local)!=warehouse ||
                    (active.plan.switched && (!active.probePassed ||
                        !AtBayOrigin(journal.original,Position(active.frame.get())) ||
                        anchors[active.slot-1].get()!=active.frame.get() || active.frame->GetFormID()!=slot.frameID ||
                        journal.request!=active.request || journal.epoch!=Epoch()))) {
                    ProtectActive(Error::RecoveryRequired); return;
                }
                if (!(warehouse?WarehouseLanding(checked,false,active.checkSpace):Placement(checked))) { Rollback(Error::MoveFailed); return; }
                if (checked.worldID!=active.destination.worldID || checked.cellID!=active.destination.cellID) {
                    TraceDeploy("destination-changed");
                    Rollback(Error::MoveFailed); return;
                }
                TraceDeploy("placement-recheck-end");
                active.destination=checked;
                if (active.nativeRequested) {
                    auto* cell=player->GetParentCell();
                    auto* world=cell && cell->IsExterior()?cell->worldSpace:nullptr;
                    const auto& anchor=anchors[active.slot-1];
                    if (!warehouse || !cell || cell->GetFormID()!=checked.cellID ||
                        (cell->IsExterior() && !world) || (world?world->GetFormID():0u)!=checked.worldID ||
                        !CanBeginNativeDeploy(slot,active.request,Epoch(),active.frame->GetFormID(),
                            anchor?anchor->GetFormID():0u,checked,active.probePassed,
                            PlayerNearDeploymentDestination(checked))) {
                        TraceDeploy("native-preflight-rejected");
                        if (!CancelUnchanged(Error::MoveFailed,!!anchor,anchor?anchor->GetFormID():0u))
                            ProtectActive(Error::RecoveryRequired);
                        return;
                    }
                    journal.phase=Phase::Verifying;
                    active.nativeStarted=true;
                    active.worldMayHaveChanged=true;
                    NativeFrameOps ops{active.frame.get(),cell,world,active.destination};
                    TraceDeploy("native-move-start");
                    if (!RunNativeDeploy(ops)) {
                        TraceDeploy("native-move-unconfirmed");
                        const auto observed=Position(active.frame.get());
                        REX::WARN("APMU native transfer unresolved cell={:08X} world={:08X} expectedWorld={:08X} disabled={}",
                            observed.cellID,observed.worldID,checked.worldID,observed.disabled);
                        active.nativeUnconfirmed=true;
                    } else {
                        TraceDeploy("native-move-returned");
                        TraceDeploy("native-await-engine-3d");
                    }
                    UI::QueueRefresh();
                    return;
                }
                active.worldMayHaveChanged=true;
                if (warehouse) {
                    journal.phase=Phase::Verifying;active.deadline=now+std::chrono::seconds(6);
                    Alias(6,active.slot,active.frame);UI::QueueRefresh();return;
                }
                if (!Move(active.frame.get(),active.destination,false)) {
                    Rollback(Error::MoveFailed); return;
                }
            } else if (journal.action == Action::BindPrimary) {
                if (AtPose(active.frame.get(),journal.original)) Finish();
                else Rollback(Error::InvalidState);
                return;
            } else if (journal.action == Action::UnbindPrimary) {
                journal.phase = Phase::Releasing; Alias(3,active.slot,active.frame); return;
            }
            journal.phase = Phase::Verifying; active.deadline = now+std::chrono::seconds(journal.action==Action::Deploy?5:3);
            UI::QueueRefresh(); return;
        }
        if (journal.phase == Phase::Verifying) {
            const auto actual=Position(active.frame.get());
            const auto& goal=active.destination;
            const bool arrived=TransferArrived(active.frame.get(),goal,journal.action);
            if (deploying && active.nativeStarted && !active.nativeUnconfirmed && !active.effectAttempted && !arrived) {
                auto& retry=active.modelRetry;
                auto* frame=active.frame.get();
                const auto check=[&](bool disabled) {
                    if (!MatchesHiddenTransaction(slot,active.request,Epoch(),frame->GetFormID(),
                            anchors[active.slot-1].get()==frame)) return RetryCheck::Identity;
                    if (InWarehouse(frame)) return RetryCheck::Warehouse;
                    const auto playerPose=Position(player);
                    if (playerPose.cellID!=goal.cellID || playerPose.worldID!=goal.worldID ||
                        actual.worldID!=goal.worldID || (!goal.worldID && actual.cellID!=goal.cellID))
                        return RetryCheck::CellChanged;
                    const auto valid=Validate(frame,false);
                    if (valid==Error::Occupied) return RetryCheck::Occupied;
                    if (valid==Error::OwnershipDenied) return RetryCheck::Ownership;
                    if (valid!=Error::None) return RetryCheck::Invalid;
                    auto expected=goal;
                    expected.disabled=disabled;
                    if (!AtPose(frame,expected)) return RetryCheck::PoseChanged;
                    if (!PlayerNearDeploymentDestination(goal)) return RetryCheck::TooFar;
                    return RetryCheck::Ready;
                };
                const auto logCheck=[&](RetryCheck reason,const char* outcome) {
                    const auto p=Position(player);
                    REX::INFO("APMU reposition check request={} reason={} outcome={} playerCell={:08X} goalCell={:08X} frameCell={:08X} disabled={} distance={}",
                        active.request,RetryReason(reason),outcome,p.cellID,goal.cellID,actual.cellID,actual.disabled,
                        std::hypot(p.position[0]-goal.position[0],p.position[1]-goal.position[1]));
                };
                if (retry.Pending()) {
                    if (!retry.Resume(now)) return;
                    auto reason=check(true);
                    Pose landing;
                    if (reason==RetryCheck::Ready) {
                        if (!Placement(landing)) reason=RetryCheck::NoLanding;
                        else if (!CanReposition(goal,actual,landing) || !PlayerNearDeploymentDestination(landing))
                            reason=RetryCheck::UnsafeLanding;
                        else reason=check(true);
                    }
                    if (reason!=RetryCheck::Ready) {
                        if (CanResample(reason) && retry.Recheck(now)) {
                            logCheck(reason,"recheck");
                            return;
                        }
                        if (CanConfirmHidden(reason) && frame->IsDisabled()) {
                            // No movement or release. Query the actual alias again before
                            // restoring the same disabled-storage state as manual recovery.
                            logCheck(reason,"confirm-hidden");
                            active.confirmingHidden=true;
                            Alias(2,active.slot,active.frame);
                            return;
                        }
                        logCheck(reason,"protect");
                        TraceDeploy("model-retry-protected");
                        ProtectActive(Error::RecoveryRequired);
                        UI::QueueRefresh();
                        return;
                    }
                    if (retry.recheckUntil!=Clock::time_point{}) TraceDeploy("reposition-check-recovered");
                    TraceDeploy("native-reposition-start");
                    REX::INFO("APMU reposition request={} parent={:08X} target={:08X} world={:08X} from=({},{},{}) to=({},{},{})",
                        active.request,actual.cellID,landing.cellID,landing.worldID,
                        actual.position[0],actual.position[1],actual.position[2],
                        landing.position[0],landing.position[1],landing.position[2]);
                    if (!Move(frame,landing,false)) {
                        TraceDeploy("native-reposition-failed");
                        ProtectActive(Error::MoveFailed);
                        UI::QueueRefresh();
                        return;
                    }
                    active.destination=landing;
                    active.poseLogged=false;
                    TraceDeploy("native-reposition-returned");
                    return;
                }
                const bool earlyCandidate=EarlyPlacementCandidate(og163Placement,actual,goal);
                if (retry.Due(now,!frame->Get3D() && AtPose(frame,goal),earlyCandidate)) {
                    if (now-retry.since<std::chrono::milliseconds(1200)) TraceDeploy("early-exterior-reposition");
                    const auto reason=check(false);
                    if (reason!=RetryCheck::Ready) logCheck(reason,"skip-disable");
                    if (reason==RetryCheck::Ready && !frame->Get3D() && AtPose(frame,goal)) {
                        frame->Disable();
                        if (frame->IsDisabled()) {
                            retry.Disabled(now);
                            TraceDeploy("model-retry-disabled");
                            return;
                        }
                    }
                    TraceDeploy("model-retry-skipped");
                }
            }
            if (arrived) {
                active.arrival={};
                if(journal.action==Action::Deploy && !active.effectAttempted) {
                    REX::INFO("APMU transfer visible slot={} frame={:08X}",active.slot,active.frame->GetFormID());
                    TraceDeploy("arrival-verified");
                    PlayTransferPulse(true,now);
                    PlayInstituteBurst(now,true);
                }
                if (WaitingForDeployGate(now) && active.riftResult && active.riftResult->load()==0) return;
                CloseDeployGate();
                if (deploying) TraceDeploy("effect-gate-finished");
                if (journal.action == Action::Deploy && active.slot != 1) {
                    journal.phase = Phase::Releasing; Alias(3,active.slot,active.frame);
                } else if(active.moveAliasVerified) Finish();
                else Alias(2,active.slot,active.frame);
            } else if (deploying) {
                if (!active.poseLogged && AtPose(active.frame.get(),goal)) {
                    active.poseLogged=true;
                    TraceDeploy("pose-ready-awaiting-3d");
                }
                const bool completed=active.nativeStarted || (active.moveAliasVerified &&
                    (!active.previousMove || active.previousMove->load()==PumpStatus::Complete));
                const bool atSource=completed && !active.effectAttempted &&
                    AtBayOrigin(journal.original,actual) && InWarehouse(active.frame.get());
                const auto decision=active.arrival.Observe(now,atSource);
                if (decision==ArrivalDecision::Original) {
                    const bool current=MatchesHiddenTransaction(slot,active.request,Epoch(),active.frame->GetFormID(),
                        anchors[active.slot-1].get()==active.frame.get()) &&
                        Validate(active.frame.get(),false,true)==Error::None;
                    const bool nearPlayer=PlayerNearDeploymentDestination(goal) && Position(player).worldID==goal.worldID;
                    if (!current) { ProtectActive(Error::RecoveryRequired); return; }
                    if (!active.plan.TryOther(nativeWarehouseDeploy,completed,atSource,current,nearPlayer)) {
                        TraceDeploy("original-pose-confirmed");
                        Rollback(Error::MoveFailed);
                        return;
                    }
                    REX::INFO("APMU deploy fallback request={} next={} cell={:08X} world={:08X}",
                        active.request,RouteLabel(active.plan.route),actual.cellID,goal.worldID);
                    active.nativeRequested=active.plan.route==DeployRoute::Native;
                    active.nativeStarted=active.probePassed=active.moveAliasVerified=active.nativeUnconfirmed=false;
                    active.previousMove.reset();
                    active.arrival={}; active.modelRetry={}; active.poseLogged=false;
                    journal.phase=Phase::Binding;
                    Alias(kDeployProbe,active.slot,active.frame);
                    UI::QueueRefresh();
                    return;
                }
                if (decision==ArrivalDecision::Protect) {
                    TraceDeploy("arrival-unresolved");
                    REX::WARN("APMU arrival unresolved slot={} cell={:08X} goal={:08X} disabled={} model={} pose={}",
                        active.slot,actual.cellID,goal.cellID,actual.disabled,active.frame->Get3D()!=nullptr,
                        AtPose(active.frame.get(),goal));
                    ProtectActive(Error::VerificationTimeout,AtPose(active.frame.get(),goal) && !active.frame->Get3D() ?
                        "Armor reached the destination but its model did not load. Check the bay." : nullptr);
                    UI::QueueRefresh();
                    return;
                }
            } else if (!deploying && now > active.deadline) {
                REX::WARN("APMU pose verification timeout slot={} cell={:08X} expectedCell={:08X} disabled={} model={} position=({},{},{}) expected=({},{},{})",
                    active.slot,actual.cellID,active.destination.cellID,actual.disabled,active.frame->Get3D()!=nullptr,
                    actual.position[0],actual.position[1],actual.position[2],active.destination.position[0],active.destination.position[1],active.destination.position[2]);
                Rollback(Error::VerificationTimeout);
            }
        } else if (journal.phase == Phase::Rollback) {
            if (AtPose(active.frame.get(),journal.original)) {
                if (journal.before == SlotState::Empty) {
                    journal.phase = Phase::RollbackRelease; Alias(3,active.slot,active.frame);
                } else Alias(2,active.slot,active.frame);
            } else if (now > active.deadline) ProtectActive(Error::RollbackFailed);
        }
    }
    if (ready && menuOpen && now > detailsAt) {
        bool changed=false;
        if(!active.slot && !repo.protectedData)for(std::size_t i=0;i<50;++i){
            auto& entry=repo.slots[i];
            if(scanned[i] && entry.frameID && entry.journal.phase==Phase::None && entry.state!=SlotState::Abnormal){
                auto ref=Resolve(entry);const auto before=entry.state;
                const bool disabled = ref && (ref->IsDisabled() || (entry.expected==SlotState::Stored && InWarehouse(ref.get())));
                const auto aliasID = anchors[i] ? anchors[i]->GetFormID() : 0;
                Reconcile(entry,static_cast<std::uint32_t>(i+1),aliasID,IsFrame(ref.get()),disabled);
                if (i == 0 && entry.state == SlotState::PrimaryDeployed && disabled) {
                    if (pendingPrimaryFrame != entry.frameID) {
                        pendingPrimaryFrame = entry.frameID;

                        auto last = player ? player->lastUsedPowerArmor : RE::ObjectRefHandle{};
                        auto* process = player ? player->currentProcess : nullptr;
                        auto furniture = process ? process->GetOccupiedFurniture() : RE::ObjectRefHandle{};
                        auto current = process && process->middleHigh ? process->middleHigh->currentFurniture : RE::ObjectRefHandle{};
                        auto occupied = process && process->middleHigh ? process->middleHigh->occupiedFurniture : RE::ObjectRefHandle{};
                        REX::INFO("APMU deployed frame pending frame={:08X} alias={:08X} playerInArmor={} occupiedKnown={} lastUsed={:08X} furniture={:08X} currentFurniture={:08X} occupiedFurniture={:08X}",
                            entry.frameID,aliasID,player && RE::PowerArmor::ActorInPowerArmor(*player),OccupiedKnown(ref.get()),
                            last.get_handle(),furniture.get_handle(),current.get_handle(),occupied.get_handle());
                    }
                } else if (i == 0 && pendingPrimaryFrame) {
                    REX::INFO("APMU deployed frame pending ended frame={:08X} state={} disabled={}",
                        pendingPrimaryFrame,static_cast<unsigned>(entry.state),disabled);
                    pendingPrimaryFrame = 0;
                }
                if(before!=entry.state)REX::WARN("APMU reconcile transition slot={} frame={:08X} before={} after={} expected={} error={} disabled={} occupiedKnown={} alias={:08X}",
                    i+1,entry.frameID,static_cast<unsigned>(before),static_cast<unsigned>(entry.state),static_cast<unsigned>(entry.expected),
                    static_cast<unsigned>(entry.error),ref && ref->IsDisabled(),ref && OccupiedKnown(ref.get()),anchors[i]?anchors[i]->GetFormID():0);
                changed|=before!=entry.state;
            }
        }
        if(changed)EnsureDiagnosticBackup();
        const auto& slot = repo.slots[selected-1];
        auto ref = Resolve(slot); ReadInventory(ref.get()); detailsAt = now+std::chrono::milliseconds(500);
        UI::QueueRefresh();
    }
}
}
void StartController() {
    const auto epoch=g_epoch.load();
    if (auto* tasks=F4SE::GetTaskInterface()) tasks->AddTask([epoch] {
        std::lock_guard lock(g_stateMutex);
        if (epoch!=g_epoch || !g_gameReady) return;
        if (runtimeEpoch!=epoch) ResetRuntime();
        ServiceBoot(serviceClock.Now());
    });
}
View ReadView() {
    std::lock_guard lock(g_stateMutex); auto output = view; output.data = LockedRepository();
    output.ready = ready; output.busy = active.slot != 0 || job.kind != 0;
    output.deploymentSlow=active.deploySlow;
    if (active.slot && CanCancelDeployment(output.data.slots[active.slot-1]))
        output.cancelDeploymentRequest=active.request;
    if(LegacyControllerLoaded()){output.ready=false;output.blockedReason=ErrorText(Error::LegacyControllerActive);}
    else if(!ready)output.blockedReason="Checking persistent references. Check ESP/PEX if the controller does not respond.";
    if(kReadOnlyTargetProbe){output.blockedReason=kProbeMessage;output.probeSummary=ReadInteractionProbeSummary();}
    output.epoch = Epoch(); output.detailSlot = selected; return output;
}
namespace { bool nativeDispatch=true, nativeAliasDispatch=true; }
bool UsesNativeDispatch() { return nativeDispatch; }
bool UsesNativeAliasDispatch() { return nativeAliasDispatch; }

std::vector<int> TakeOGLightning() {
    std::lock_guard lock(g_stateMutex);
    if (!g_gameReady || runtimeEpoch!=g_epoch || !active.slot || !active.frame ||
        !active.ogBurstPending || !active.gateReady || serviceClock.Now()>=active.gateDeadline) return {};
    active.ogBurstPending=false;
    if(active.riftResult)active.riftResult->store(1);
    return {std::bit_cast<std::int32_t>(active.frame->GetFormID()),active.ogBurstDeploy?1:0};
}
// Separate tickets for the two items, independent of the warehouse Alias worker.
void SyncLauncher(std::uint32_t id,bool enabled,int count,bool onUse) {
    if (id!=0x807 && id!=0x808) return;
    static std::array<std::shared_ptr<PumpTicket>,2> pending{};
    static std::uint64_t lastEpoch=0;
    const auto epoch=g_epoch.load();
    if (epoch!=lastEpoch) { pending={}; lastEpoch=epoch; }
    auto& ticket=pending[id-0x807];
    if (ticket && ticket->load()==PumpStatus::Pending) return;
    auto* vm=RE::BSScript::Internal::VirtualMachine::GetSingleton();
    if (!vm || !g_gameReady) return;
    ticket=std::make_shared<PumpTicket>(PumpStatus::Pending);
    RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> callback{new PumpCallback(ticket)};
    if (!static_cast<RE::BSScript::IVirtualMachine*>(vm)->DispatchStaticCall(
            "AozoraPowerArmorManager","SyncInventoryLauncherSilently",callback,static_cast<int>(id),enabled)) {
        ticket->store(PumpStatus::Canceled);
        REX::WARN("APMU launcher inventory sync rejected localID={:X}",id);
    } else REX::INFO("APMU launcher inventory sync queued localID={:X} enabled={} count={} onUse={}",id,enabled,count,onUse);
}
void Initialize(bool usePermanentTasks,bool experimentalOGDispatch) {
    og163Placement=experimentalOGDispatch;
    nativeWarehouseDeploy=UI::NativeDeploymentEnabled();
    directPrimaryReads=experimentalOGDispatch && nativeWarehouseDeploy && UI::DirectPrimaryReadsEnabled();
    REX::INFO("APMU primary deployment alias reads={}",directPrimaryReads?"direct":"standard");
    REX::INFO("APMU warehouse deployment mode={}",nativeWarehouseDeploy?"auto":"papyrus-only");
    nativeDispatch=usePermanentTasks;
    nativeAliasDispatch=usePermanentTasks || experimentalOGDispatch;
    auto* tasks=F4SE::GetTaskInterface();
    if (usePermanentTasks) {
        tasks->AddTaskPermanent(Tick);
        return;
    }
    // OG drains its task queue in one pass. Submit from a separate timer
    // and keep at most one tick queued or running on the game thread.
    std::thread([tasks] {
        static std::atomic_bool pending{false};
        for (;;) {
            std::this_thread::sleep_for(std::chrono::milliseconds(16));
            if (!g_gameReady || pending.exchange(true)) continue;
            const auto epoch=g_epoch.load();
            tasks->AddTask([epoch] {
                struct ResetPending { ~ResetPending() { pending=false; } } reset;
                if (g_gameReady && epoch==g_epoch.load()) Tick();
            });
        }
    }).detach();
}
void Select(std::uint32_t number) {
    if (number < 1 || number > kSlotCount) return;
    if (auto* tasks = F4SE::GetTaskInterface()) tasks->AddTask([number,epoch=g_epoch.load()] {
        std::lock_guard lock(g_stateMutex); if (epoch != g_epoch) return;
        selected = number; ReadInventory(Resolve(LockedRepository().slots[number-1]).get()); UI::QueueRefresh();
    });
}
void ScanVisibleTargets(std::uint64_t epoch) {
    if (auto* tasks=F4SE::GetTaskInterface()) tasks->AddTask([epoch] {
        std::lock_guard lock(g_stateMutex);
        if (epoch!=g_epoch || !g_gameReady || !IsInteractionMenuOpen(epoch)) return;
        view.candidates.clear();
        ++view.targetScan;if(!view.targetScan)++view.targetScan;
        auto* player=RE::PlayerCharacter::GetSingleton();
        auto* world=RE::TES::GetSingleton();
        auto* cell=player?player->GetParentCell():nullptr;
        PreviewCamera camera{};
        struct ScanStats {
            std::uint32_t references{0}, frames{0}, nearbyFurniture{0}, outsideRange{0}, missing3D{0};
            std::uint32_t offScreen{0}, outsideForward{0}, blocked{0};
        } stats;
        std::string failure;
        if (Suspended()) failure="Another menu is blocking target search.";
        else if (active.slot || job.kind) failure="A warehouse operation is still running.";
        else if (!player || !world || !cell) failure="Player or current cell is unavailable.";
        else if (!ReadPreviewCamera(camera)) failure="The active camera is unavailable.";
        if (failure.empty()) {
            struct Entry { Ref frame; float distance, angle, screenDistance; };
            std::vector<Entry> entries;
            std::unordered_set<std::uint32_t> visited;
            const auto origin=player->GetPosition();
            const auto inspect=[&](RE::TESObjectREFR* ref) {
                if (!ref || !visited.insert(ref->GetFormID()).second) return;
                ++stats.references;
                const float distance=(ref->GetPosition()-origin).Length();
                auto* base=ref->GetObjectReference();
                if (distance<=kPreviewRange && base && base->As<RE::TESFurniture>()) {
                    ++stats.nearbyFurniture;
                    const auto* name=ref->GetDisplayFullName();
                    REX::INFO("APMU nearby furniture scan={} ref={:08X} base={:08X} flags={:08X} type={} distance={} disabled={} has3D={} powerArmorFrame={} name={}",
                        view.targetScan,ref->GetFormID(),base->GetFormID(),base->formFlags,base->GetFormTypeString(),
                        distance,ref->IsDisabled(),ref->Get3D()!=nullptr,
                        (base->formFlags&0x02000000)!=0,name?name:"");
                }
                if (!IsFrame(ref)) return;
                ++stats.frames;
                if (!ref->Get3D() || !ref->GetParentCell()) {
                    ++stats.missing3D;
                    return;
                }
                if (distance>kPreviewRange) {
                    ++stats.outsideRange;
                    return;
                }
                const auto point=PreviewPoint(*ref);
                float x=0,y=0;
                if (!ProjectPreviewPoint(point,x,y)) {
                    ++stats.offScreen;
                    return;
                }
                const auto angle=PreviewAngle(camera,point);
                if (angle>=90.0f) {
                    ++stats.outsideForward;
                    return;
                }
                const float dx=x-0.5f,dy=y-0.5f;
                entries.push_back({Ref{ref},distance,angle,dx*dx+dy*dy});
            };
            // Keep references already captured or manually focused in the scan even if
            // the loaded-world/cell iterators omit them from their current traversal.
            inspect(captured.get());
            inspect(focusedFrame.get());
            if(view.manualTarget) {
                auto* form=RE::TESForm::GetFormByID(view.manualTarget);
                inspect(form?form->As<RE::TESObjectREFR>():nullptr);
            }
            world->ForEachReference([&](RE::TESObjectREFR* ref) {
                inspect(ref);
                return RE::BSContainer::ForEachResult::kContinue;
            });
            // Merge the current cell in case the world-grid query omits it.
            cell->ForEachReference([&](RE::TESObjectREFR* ref) {
                inspect(ref);
                return RE::BSContainer::ForEachResult::kContinue;
            });
            std::ranges::sort(entries,[&](const Entry& a,const Entry& b) {
                const auto rank=[&](const Entry& e) {
                    return std::tuple(e.frame->GetFormID()!=view.targetID,e.screenDistance,e.angle,e.distance,e.frame->GetFormID());
                };
                return rank(a)<rank(b);
            });
            const auto checks=std::min(entries.size(),std::size_t{16});
            for (std::size_t i=0;i<checks && view.candidates.size()<8;++i) {
                const auto& entry=entries[i];
                if (!PreviewLineOfSight(*cell,camera.position,PreviewPoint(*entry.frame),
                    entry.frame->Get3D(),player->Get3D())) {
                    ++stats.blocked;
                    continue;
                }
                const auto* name=entry.frame->GetDisplayFullName();
                view.candidates.push_back({entry.frame->GetFormID(),name && *name?name:"",entry.distance/70.0f});
            }
            if (view.candidates.empty()) {
                if (!stats.frames && stats.nearbyFurniture)
                    failure="Nearby furniture was found but no references matched the power armor frame record.";
                else if (!stats.frames) failure="No power armor frame records were found in loaded references.";
                else if (stats.missing3D==stats.frames) failure="Nearby frames have no loaded 3D model.";
                else if (stats.blocked && stats.blocked>=entries.size()) failure="Nearby frames are blocked from the camera.";
                else failure="Nearby frames were outside the camera view or search range.";
            }
        }
        view.targetScanMessage=failure;
        REX::INFO("APMU visible targets scan={} count={} reason={} refs={} frames={} nearbyFurniture={} outsideRange={} missing3D={} offScreen={} outsideForward={} blocked={} rangeUnits={} menuOpen=true",
            view.targetScan,view.candidates.size(),failure,stats.references,stats.frames,stats.nearbyFurniture,stats.outsideRange,
            stats.missing3D,stats.offScreen,stats.outsideForward,stats.blocked,kPreviewRange);
        for (const auto& candidate : view.candidates)
            REX::INFO("APMU visible target scan={} frame={:08X} name={} meters={}",
                view.targetScan,candidate.id,candidate.name,candidate.meters);
        UI::QueueRefresh();
    });
}
void FocusVisibleTarget(std::uint64_t epoch, std::uint32_t scan, std::uint32_t id) {
    if (auto* tasks=F4SE::GetTaskInterface()) tasks->AddTask([epoch,scan,id] {
        std::lock_guard lock(g_stateMutex);
        if (epoch!=g_epoch || !g_gameReady || !IsInteractionMenuOpen(epoch) || Suspended() ||
            active.slot || job.kind || IsInteractionTargetLocked() || scan!=view.targetScan) return;
        if (!std::ranges::any_of(view.candidates,[&](const auto& item){return item.id==id;})) return;
        auto* form=RE::TESForm::GetFormByID(id);
        auto* frame=form?form->As<RE::TESObjectREFR>():nullptr;
        if (!Previewable(frame)) {
            UI::QueueRefresh();
            return;
        }
        focusedFrame=Ref{frame};view.focusTarget=id;view.markerVisible=false;
        const auto now=Clock::now();
        preview={};preview.started=preview.previous=now;preview.turning=true;
        UI::QueueRefresh();
    });
}
void FinishVisibleTarget(std::uint64_t epoch, std::uint32_t scan, std::uint32_t id) {
    if (auto* tasks=F4SE::GetTaskInterface()) tasks->AddTask([epoch,scan,id] {
        std::lock_guard lock(g_stateMutex);
        if (epoch!=g_epoch || !g_gameReady || !IsInteractionMenuOpen(epoch) || scan!=view.targetScan) return;
        if (id && (id!=view.focusTarget || !Previewable(focusedFrame.get()) || Suspended() ||
            IsInteractionTargetLocked() || active.slot || job.kind)) return;
        if (id) {
            SetManualTarget(focusedFrame);
            // Continue the same bounded turn after the picker closes.
        } else {
            preview={};view.markerVisible=false;
        }
        focusedFrame.reset();view.focusTarget=0;
        UI::QueueRefresh();
    });
}
void CaptureForMenu(std::function<void()> continuation) {
    const auto epoch = g_epoch.load();
    if (auto* tasks = F4SE::GetTaskInterface()) tasks->AddTask([epoch,continuation=std::move(continuation)] {
        {
            std::lock_guard lock(g_stateMutex); if (epoch != g_epoch || !g_gameReady) return;
            if (runtimeEpoch != g_epoch) ResetRuntime();
        }
        // The engine query invokes its value-source callbacks. Do not hold our
        // repository lock while broadcasting to an engine event source.
        std::string reason;
        auto target=ReadInteractionTarget(reason);
        {
            std::lock_guard lock(g_stateMutex); if (epoch != g_epoch || !g_gameReady) return;
            preview={};view.candidates.clear();view.manualTarget=0;view.markerVisible=false;
            const bool valid=IsFrame(target.get());
            auto* base=target?target->GetObjectReference():nullptr;
            if(target && !valid)reason="Engine interaction target is not a power armor frame";
            if (!valid) {
                auto* currentPlayer=RE::PlayerCharacter::GetSingleton();
                const auto here=Position(currentPlayer);
                REX::INFO("APMU capture miss epoch={} ready={} cell={:08X} world={:08X} model={} baseFlags={:08X} reason={}",
                    epoch,ready,here.cellID,here.worldID,target && target->Get3D(),base?base->formFlags:0u,reason);
            }
            captured=valid?target:Ref{};view.targetReason=reason;
            view.targetID=captured?captured->GetFormID():0;
            const auto* name=captured?captured->GetDisplayFullName():nullptr;
            view.targetName=name && *name?name:"";
            ++view.session;if(!view.session)++view.session;
            REX::INFO("APMU capture source=engine-interaction epoch={} session={} success={} hitFormID={:08X} baseFormID={:08X} targetType={} reason={}",
                Epoch(),view.session,valid,target?target->GetFormID():0,base?base->GetFormID():0,
                base?base->GetFormTypeString():"NONE",reason);
        }
        if (continuation) continuation();
    });
}
void CancelDeployment(std::uint32_t request,std::uint32_t epoch) {
    if (auto* tasks=F4SE::GetTaskInterface()) tasks->AddTask([request,epoch] {
        std::lock_guard lock(g_stateMutex);
        if (!g_gameReady || epoch!=Epoch() || !active.slot || active.request!=request) return;
        auto& slot=LockedRepository().slots[active.slot-1];
        if (!CanCancelDeployment(slot)) {
            NotifyBusy();
            return;
        }
        REX::INFO("APMU deployment canceled by player request={}",request);
        CloseDeployGate();
        StopTransferPulse();
        if ((job.kind==2 || job.kind==kDeployProbe || job.kind==6) && job.claimed && UsesNativeAliasDispatch()) pumpGate={};
        CompleteRollback(slot);
        Result(Error::Cancelled);
        active={};
        job={};
        UI::QueueRefresh();
    });
}
void Request(Action action, std::uint32_t number, std::uint32_t revision, std::uint32_t epoch, std::uint32_t session) {
    if (auto* tasks = F4SE::GetTaskInterface()) tasks->AddTask([action,number,revision,epoch,session] {
        std::lock_guard lock(g_stateMutex);
        auto& repo = LockedRepository();
        if(kReadOnlyTargetProbe){Result(Error::Protected,"",kProbeMessage);return;}
        REX::INFO("APMU request action={} slot={} revision={} epoch={} session={} captured={:08X}",
            static_cast<unsigned>(action),number,revision,epoch,session,captured?captured->GetFormID():0);
        if (!g_gameReady || epoch != Epoch() || (session && session != view.session)) { Result(Error::StaleRequest); return; }
        if(LegacyControllerLoaded()){Result(Error::LegacyControllerActive);return;}
        if (!session) if (auto* ui=RE::UI::GetSingleton()) for (const auto& entry : ui->menuStack) {
            if (entry && (entry->menuFlags.any(RE::UI_MENU_FLAGS::kModal,RE::UI_MENU_FLAGS::kPausesGame) ||
                (entry->menuFlags.any(RE::UI_MENU_FLAGS::kUsesMenuContext) &&
                 entry->inputContext != RE::UserEvents::INPUT_CONTEXT_ID::kNone &&
                 entry->inputContext != RE::UserEvents::INPUT_CONTEXT_ID::kMainGameplay))) {
                Result(Error::MenuBlocked);return;
            }
        }
        if (!ready) { Result(Error::PersistenceNotReady); return; }
        if(Suspended()){Result(Error::MenuBlocked);return;}
        if (!number || number > kSlotCount) { Result(Error::InvalidSlot); return; }
        auto& slot = repo.slots[number-1];
        if (repo.protectedData) { Result(Error::Protected); return; }
        if (active.slot || job.kind) { NotifyBusy(); return; }
        if (slot.revision != revision) { Result(Error::StaleRequest); return; }
        if (action == Action::Recover) {
            if (slot.journal.phase != Phase::None || (number==1 && slot.state==SlotState::Abnormal && slot.error==Error::VerificationTimeout)) {
                Alias(7,number,Resolve(slot)); UI::QueueRefresh();
            }
            else if(slot.state==SlotState::Abnormal) {
                auto frame=Resolve(slot);
                REX::WARN("APMU explicit recheck slot={} frame={:08X} originalError={} expected={}",
                    number,slot.frameID,static_cast<unsigned>(slot.error),static_cast<unsigned>(slot.expected));
                EnsureDiagnosticBackup();
                const bool deployedRepair=number==1 && slot.expected==SlotState::PrimaryDeployed && slot.error==Error::InvalidState;
                if(!deployedRepair && slot.error!=Error::ReferenceMissing && slot.error!=Error::ControllerMissing && slot.error!=Error::AliasBindFailed){
                    Result(Error::RecoveryRequired);view.message="High-risk state lacks original-position evidence. Protection retained. Check logs.";UI::QueueRefresh();return;
                }
                const auto error=Validate(frame.get(),false);
                if(error!=Error::None){Result(error);return;}
                if(deployedRepair && (!frame || frame->IsDisabled() || !frame->Get3D() ||
                    (scanned[number-1] && (!anchors[number-1] || anchors[number-1]->GetFormID()!=slot.frameID)))){
                    Result(Error::RecoveryRequired);return;
                }
                active={number,Token(),frame,Position(frame.get()),serviceClock.Now()+std::chrono::seconds(5),Error::RecoveryRequired,false,true};
                Alias(2,number,frame);UI::QueueRefresh();
            }else{
                Alias(7,number,Resolve(slot));UI::QueueRefresh();
            }
            return;
        }
        if (action==Action::UnbindPrimary) {
            if(number!=1 || !slot.frameID){Result(Error::NotBound);return;}
            if(slot.journal.phase!=Phase::None){Result(Error::RecoveryRequired);return;}
            const auto bound=Resolve(slot);
            if (slot.state==SlotState::Stored || slot.expected==SlotState::Stored ||
                InWarehouse(bound.get()) || InWarehouse(anchors[0].get())) {
                Result(Error::InvalidState,"","Deploy the primary armor before unbinding.");
                return;
            }
            Alias(5,1,bound);UI::QueueRefresh();return;
        }
        if(slot.state==SlotState::Abnormal){Result(slot.error==Error::None?Error::RecoveryRequired:slot.error);return;}
        const bool target = action == Action::Store || action == Action::BindPrimary;
        auto frame = target ? captured : Resolve(slot);
        if (!frame) {
            if (!target && slot.frameID) Abnormal(slot,Error::ReferenceMissing);
            Result(target ? Error::NoTarget : (number == 1 && !slot.frameID ? Error::NotBound : Error::ReferenceMissing)); return;
        }
        if (target && view.manualTarget) {
            auto* player=RE::PlayerCharacter::GetSingleton();
            auto* cell=player?player->GetParentCell():nullptr;
            PreviewCamera camera{};
            float x=0,y=0;
            if (!cell || !Previewable(frame.get()) || (player->GetPosition()-frame->GetPosition()).Length()>kPreviewRange ||
                !ReadPreviewCamera(camera) || !ProjectPreviewPoint(PreviewPoint(*frame),x,y) ||
                PreviewAngle(camera,PreviewPoint(*frame))>=90.0f ||
                !PreviewLineOfSight(*cell,camera.position,PreviewPoint(*frame),frame->Get3D(),player->Get3D())) {
                Result(Error::NoTarget,"","Selected armor is no longer visible or in range.");return;
            }
        }
        const bool boundRecall=action==Action::Recall && number==1 && anchors[0] &&
            anchors[0].get()==frame.get() && frame->GetFormID()==slot.frameID;
        const auto error = Validate(frame.get(),target,action==Action::Deploy,boundRecall);
        if (action==Action::Recall)
            REX::INFO("APMU recall frame={:08X} bound={} parent={} loaded={} validation={}",
                slot.frameID,boundRecall,frame->GetParentCell()!=nullptr,frame->Get3D()!=nullptr,static_cast<unsigned>(error));
        if(target)REX::INFO("APMU capture revalidation session={} slot={} frame={:08X} action={} result={}",
            session,number,frame->GetFormID(),static_cast<unsigned>(action),static_cast<unsigned>(error));
        if (error != Error::None) { Result(error); return; }
        if (!target && slot.state == SlotState::PrimaryDeployed && frame->IsDisabled()) {
            Result(Error::InvalidState, "", "Deployed armor is unavailable. Wait for the exit animation and try again.");
            return;
        }
        if (!target && slot.state == SlotState::Stored && !frame->IsDisabled() && !InWarehouse(frame.get())) {
            Abnormal(slot,Error::InvalidState);EnsureDiagnosticBackup();Result(Error::InvalidState);return;
        }
        const auto deployStarted=action==Action::Deploy?Clock::now():Clock::time_point{};
        Pose destination;
        const bool checkSpace=action!=Action::Deploy || UI::DeploymentSpaceCheck();
        if (action==Action::Deploy && !checkSpace)
            REX::INFO("APMU deployment space check OFF slot={} frame={:08X}",number,frame->GetFormID());
        if(action==Action::Deploy && !WarehouseLanding(destination,!InWarehouse(frame.get()),checkSpace)){
            REX::WARN("APMU deployment rejected before movement slot={} checkSpace={}",number,checkSpace);
            Result(Error::MoveFailed,"",checkSpace?"No safe landing found. Try a clear, level area.":
                "Deployment position is invalid. Wait for the area to finish loading.");
            return;
        }
        const auto token = Token();
        auto original=Position(frame.get());
        // Detached references have no trustworthy rollback coordinates.
        if (boundRecall && !original.cellID) original.resolved=false;
        if (action==Action::Deploy && !original.cellID && frame->IsDisabled() &&
            anchors[number-1] && anchors[number-1]->GetFormID()==frame->GetFormID()) {
            REX::WARN("APMU stored frame has no parent cell; using checked destination as disabled recovery pose slot={}",number);
            original=destination;original.disabled=true;
        }
        const auto begun = Begin(repo,number,action,revision,frame->GetFormID(),token,epoch,original);
        if (begun != Error::None) {
            Result(begun); return;
        }
        active = {number,token,frame,destination,serviceClock.Now()+std::chrono::seconds(5),Error::None};
        active.checkSpace=checkSpace;
        active.deployStarted=deployStarted;
        active.deployNoticeAt=serviceClock.Now()+std::chrono::seconds(5);
        if (action==Action::Deploy) {
            UI::PlayDeployStart();
            UI::ShowDeployPulse();
        }
        TraceDeploy("initial-placement-checked");
        if (action==Action::Deploy) {
            auto* currentPlayer=RE::PlayerCharacter::GetSingleton();
            auto* currentCell=currentPlayer?currentPlayer->GetParentCell():nullptr;
            active.plan.route=FirstRoute(InWarehouse(frame.get()),nativeWarehouseDeploy,
                currentCell && currentCell->IsExterior(),destination.worldID,
                [](std::uint32_t local,std::string_view file) {
                    auto* data=RE::TESDataHandler::GetSingleton();
                    return data?data->LookupFormID(local,file):0u;
                });
            active.nativeRequested=active.plan.route==DeployRoute::Native;
            REX::INFO("APMU deploy route request={} world={:08X} cell={:08X} first={} automatic={} checkSpace={}",
                token,destination.worldID,destination.cellID,RouteLabel(active.plan.route),nativeWarehouseDeploy,checkSpace);
        }
        Alias(active.nativeRequested?kDeployProbe:(target ? 1 : 2),number,frame); UI::QueueRefresh();
        if(action==Action::Deploy || (!session && action==Action::Recall)) {
            const auto message=UI::LocalizeHUDMessage(action==Action::Deploy?"Deploying power armor...":"Recalling power armor...");
            RE::SendHUDMessage::ShowHUDMessage(message.c_str(),nullptr,false,false);
        }
    });
}
void PrimaryHotkey() {
    const auto current = ReadView(); const auto& slot = current.data.slots[0];
    if(current.busy){Request(Action::None,1,slot.revision,current.epoch,0);return;}
    if(kReadOnlyTargetProbe){Request(Action::None,1,slot.revision,current.epoch,0);return;}
    if (slot.state == SlotState::Stored) Request(Action::Deploy,1,slot.revision,current.epoch,0);
    else if (slot.state == SlotState::PrimaryDeployed) Request(Action::Recall,1,slot.revision,current.epoch,0);
    else if (auto* tasks = F4SE::GetTaskInterface()) tasks->AddTask([epoch=current.epoch,
        error=slot.frameID ? (slot.error==Error::None?Error::RecoveryRequired:slot.error) : Error::NotBound] {
        std::lock_guard lock(g_stateMutex);if (epoch==Epoch() && g_gameReady) Result(error);
    });
}
bool Pulse(RE::TESQuest* quest) {
    if (!quest) return false;
    const auto epoch = g_epoch.load(); const auto id = quest->GetFormID();
    if (auto* tasks = F4SE::GetTaskInterface()) tasks->AddTask([epoch,id] {
        std::lock_guard lock(g_stateMutex); if (epoch != g_epoch || !g_gameReady) return;
        if (runtimeEpoch != g_epoch) ResetRuntime();
        auto* data = RE::TESDataHandler::GetSingleton();
        auto* expected = data ? data->LookupForm(0x800,"AozoraPowerArmorManager.esp") : nullptr;
        if (expected && expected->GetFormID() == id) {
            if(!questID)REX::INFO("APMU controller connected quest={:08X} epoch={}",id,Epoch());
            questID = id; heartbeat = serviceClock.Now();
            if (!ready) {
                for (auto& slot:LockedRepository().slots)
                    if(slot.journal.phase!=Phase::None && slot.state!=SlotState::Abnormal) Abnormal(slot,Error::RecoveryRequired);
                ready=true;UI::QueueRefresh();
                REX::INFO("APMU warehouse ready; slot bindings checked on request");
            }
        }
    });
    return true;
}
int AliasRequest(RE::TESQuest* quest,int dispatchEpoch) {
    std::lock_guard lock(g_stateMutex);
    if (UsesNativeAliasDispatch() && static_cast<std::uint32_t>(dispatchEpoch)!=Epoch()) return 0;
    if (!Controller(quest) || !g_gameReady || !job.kind || job.claimed || job.epoch!=Epoch()) return 0;
    job.claimed = true;
    if (job.kind==6 && UsesNativeAliasDispatch()) job.moveWorker=pumpGate.Current();
    if (job.kind==6) TraceDeploy("move-claimed");
    if (job.kind!=4) REX::INFO("APMU alias claimed token={} epoch={} kind={} slot={} dispatch={} waitMs={}",
        job.token,job.epoch,job.kind,job.slot,UsesNativeAliasDispatch()?"native":"timer",
        std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now()-job.queuedAt).count());
    if (!UsesNativeDispatch() && job.kind==4) job.deadline=serviceClock.Now()+std::chrono::seconds(15);
    return static_cast<int>(job.token);
}
int AliasKind(int token) { std::lock_guard lock(g_stateMutex); return job.token == static_cast<std::uint32_t>(token) ? job.kind : 0; }
int AliasSlot(int token) { std::lock_guard lock(g_stateMutex); return job.token == static_cast<std::uint32_t>(token) ? static_cast<int>(job.slot) : 0; }
int AliasEpoch(int token) { std::lock_guard lock(g_stateMutex); return job.token == static_cast<std::uint32_t>(token) ? static_cast<int>(job.epoch) : -1; }
bool PlayerNearDeploymentDestination(const Pose& destination) {
    auto* player=RE::PlayerCharacter::GetSingleton();
    if (!player) return false;
    const auto& position=player->GetPosition();
    return Position(player).cellID==destination.cellID &&
        std::hypot(position.x-destination.position[0],position.y-destination.position[1])<=280.0f;
}
bool AliasCurrent(int token,int epoch,bool beginMove) {
    std::lock_guard lock(g_stateMutex);
    if (!g_gameReady || !job.kind || job.token!=static_cast<std::uint32_t>(token) ||
        job.epoch!=static_cast<std::uint32_t>(epoch) || job.epoch!=Epoch()) return false;
    if (!beginMove) return true;
    if (job.kind!=6 || !job.claimed || job.moveAuthorized) return false;
    if (active.slot && LockedRepository().slots[active.slot-1].journal.action==Action::Deploy &&
        !PlayerNearDeploymentDestination(active.destination)) return false;
    if (active.plan.switched && (!active.slot || !active.frame || !active.probePassed ||
        anchors[active.slot-1].get()!=active.frame.get() ||
        !AtBayOrigin(LockedRepository().slots[active.slot-1].journal.original,Position(active.frame.get())))) return false;
    job.moveAuthorized=true;
    TraceDeploy("move-authorized");
    job.deadline=serviceClock.Now()+std::chrono::seconds(5);
    REX::INFO("APMU warehouse move authorized token={} slot={}",job.token,job.slot);
    return true;
}
RE::TESObjectREFR* AliasTarget(int token,int epoch) {
    // Keep the returned reference alive through native-return marshalling on this VM thread.
    thread_local Ref returnPin;
    std::lock_guard lock(g_stateMutex);
    returnPin = g_gameReady && job.token == static_cast<std::uint32_t>(token) &&
        job.epoch == static_cast<std::uint32_t>(epoch) && job.epoch == Epoch() ? job.target : Ref{};
    return returnPin.get();
}
std::vector<float> WarehouseMoveDestination(int token,int epoch) {
    std::lock_guard lock(g_stateMutex);
    if (!g_gameReady || job.kind!=6 || job.token!=static_cast<std::uint32_t>(token) ||
        job.epoch!=static_cast<std::uint32_t>(epoch) || job.epoch!=Epoch() || !active.slot) return {};
    auto* destination=active.destination.worldID ? nullptr :
        RE::TESForm::GetFormByID(active.destination.cellID);
    auto* marker=WarehouseMarker();
    const bool inbound=destination && marker && marker->GetParentCell() &&
        marker->GetParentCell()->GetFormID()==destination->GetFormID();
    if (!inbound && !PlayerNearDeploymentDestination(active.destination)) return {};
    const auto& p=active.destination.position;
    return {inbound?1.0f:0.0f,p[0],p[1],p[2],active.destination.angle[2]*57.2957795f};
}
void AliasReply(RE::TESQuest* quest,int token,int epoch,int number,RE::TESObjectREFR* reference,bool aliasExists,int moveResult) {
    if (!quest || number < 1 || number > 50) return;
    const auto caller = quest->GetFormID(); Ref ref{reference};
    {
        std::lock_guard lock(g_stateMutex);
        if ((job.kind==6 || job.readWorker) && caller==questID && job.epoch==Epoch() &&
            job.epoch==static_cast<std::uint32_t>(epoch) && job.token==static_cast<std::uint32_t>(token) &&
            job.slot==static_cast<std::uint32_t>(number)) {
            job.replySubmitted=true;
            if (job.readWorker) TraceDeploy(job.kind==kDeployProbe?"probe-read-submitted":"final-read-submitted");
            else TraceDeploy("move-reply-submitted");
        }
    }
    if (auto* tasks = F4SE::GetTaskInterface()) tasks->AddTask([caller,token,epoch,number,ref=std::move(ref),aliasExists,moveResult] {
        std::lock_guard lock(g_stateMutex);
        if (!g_gameReady || caller != questID || static_cast<std::uint32_t>(epoch) != Epoch() ||
            job.epoch != Epoch() || job.token != static_cast<std::uint32_t>(token)) return;
        const auto index = static_cast<std::size_t>(number-1);
        if(job.kind!=4)REX::INFO("APMU alias reply token={} kind={} slot={} aliasExists={} actual={:08X}",
            token,job.kind,number,aliasExists,ref?ref->GetFormID():0);
        if (!UsesNativeDispatch()) heartbeat=serviceClock.Now();
        if (job.kind == 4) {
            if (!UsesNativeDispatch()) job.deadline=heartbeat+std::chrono::seconds(15);
            scanned[index] = aliasExists; anchors[index] = ref; return;
        }
        if(job.kind==7 && job.slot==static_cast<std::uint32_t>(number)) {
            job={};
            if(!aliasExists){Result(Error::AliasBindFailed);return;}
            anchors[index]=ref;scanned[index]=true;
            auto& slot=LockedRepository().slots[index];
            if(slot.journal.phase!=Phase::None){RecoverJournal(number);return;}
            const auto frame=Resolve(slot);
            if(number==1 && slot.state==SlotState::Abnormal && slot.error==Error::VerificationTimeout &&
                IsFrame(frame.get()) && ref && ref->GetFormID()==slot.frameID) {
                const bool stored=InWarehouse(frame.get());
                auto* player=RE::PlayerCharacter::GetSingleton();
                const auto actual=Position(frame.get());
                const auto playerPose=Position(player);
                const bool sameSpace=actual.cellID && (actual.worldID ?
                    actual.worldID==playerPose.worldID : actual.cellID==playerPose.cellID);
                const bool deployed=!stored && player && sameSpace && !frame->IsDisabled() &&
                    frame->Get3D() && (frame->GetPosition()-player->GetPosition()).Length()<=512.0f;
                if(stored || deployed) {
                    slot.state=slot.expected=stored?SlotState::Stored:SlotState::PrimaryDeployed;
                    slot.error=Error::None;++slot.revision;evidence[index].reset();
                    Result(Error::None,"Reference, alias and expected visibility verified. Protection released.");
                    return;
                }
            }
            Reconcile(slot,number,ref?ref->GetFormID():0,IsFrame(frame.get()),
                frame && (frame->IsDisabled() || (slot.expected==SlotState::Stored && InWarehouse(frame.get()))));
            Result(slot.state==SlotState::Abnormal?slot.error:Error::None);
            return;
        }
        if(job.kind==5 && number==1 && job.slot==1) {
            job={};
            if(!aliasExists || ref){Result(Error::AliasBindFailed);return;}
            auto& slot=LockedRepository().slots[0];
            slot.frameID=0;slot.identityResolved=true;slot.state=slot.expected=SlotState::Empty;
            slot.error=Error::None;slot.journal={};++slot.revision;
            anchors[0].reset();evidence[0].reset();
            Result(Error::None,"Primary bay unbound.");
            return;
        }
        if (job.slot != static_cast<std::uint32_t>(number) || !active.slot) return;
        anchors[index] = ref; scanned[index]=aliasExists;
        auto& slot = LockedRepository().slots[index];
        if(active.reconcileOnly){
            const auto originalError=slot.error;
            const auto currentValidation=Validate(active.frame.get(),false);
            const bool deployedEvidence=number==1 && slot.expected==SlotState::PrimaryDeployed &&
                slot.error==Error::InvalidState && currentValidation==Error::None &&
                AtPose(active.frame.get(),active.destination,true);
            const auto error=currentValidation!=Error::None?currentValidation:
                ConfirmReconciled(slot,number,ref?ref->GetFormID():0,
                    aliasExists && IsFrame(active.frame.get()),active.frame && (active.frame->IsDisabled() || InWarehouse(active.frame.get())),true,deployedEvidence);
            REX::INFO("APMU explicit recheck result slot={} frame={:08X} previousError={} result={} alias={:08X}",
                number,slot.frameID,static_cast<unsigned>(originalError),static_cast<unsigned>(error),ref?ref->GetFormID():0);
            Result(error,"Reference, alias and expected visibility verified. Protection released.");
            active={};job={};UI::QueueRefresh();return;
        }
        if (job.readWorker && (active.slot!=1 || !active.frame || active.frame->GetFormID()!=slot.frameID ||
            slot.journal.action!=Action::Deploy || slot.journal.epoch!=Epoch() ||
            slot.journal.request!=active.request ||
            (job.kind==kDeployProbe ? slot.journal.phase!=Phase::Binding : slot.journal.phase!=Phase::Verifying))) {
            ProtectActive(Error::RecoveryRequired);
            return;
        }
        const bool match = aliasExists && ref && ref->GetFormID() == slot.frameID;
        if (active.confirmingHidden) {
            auto hidden=active.destination;
            hidden.disabled=true;
            const auto p=Position(RE::PlayerCharacter::GetSingleton());
            if (job.kind!=2 || !active.nativeStarted || active.slot!=job.slot || !match ||
                !MatchesHiddenTransaction(slot,active.request,Epoch(),ref->GetFormID(),ref.get()==active.frame.get()) ||
                p.cellID!=hidden.cellID || p.worldID!=hidden.worldID || !AtPose(ref.get(),hidden) ||
                InWarehouse(ref.get()) || Validate(ref.get(),false)!=Error::None) {
                TraceDeploy("hidden-confirmation-failed");
                ProtectActive(Error::RecoveryRequired);
            } else {
                TraceDeploy("hidden-storage-confirmed");
                CompleteRollback(slot);
                active={}; job={};
                Result(Error::Cancelled,"","Deployment did not complete. Armor is still stored.");
            }
            UI::QueueRefresh();
            return;
        }
        if (job.kind==kDeployProbe && match) {
            TraceDeploy("native-probe-reply");
            if (moveResult!=0) {
                const auto error=moveResult==static_cast<int>(Error::Occupied)?Error::Occupied:Error::MoveFailed;
                if (!CancelUnchanged(error,true,slot.frameID)) ProtectActive(error);
                return;
            }
            active.probePassed=true;
        }
        if(job.kind==6) {
            if (slot.journal.action==Action::Deploy) active.previousMove=job.moveWorker;
            job={};
            if(!match) ProtectActive(Error::AliasMismatch);
            else if(moveResult!=0) {
                REX::WARN("APMU warehouse move skipped slot={} result={}",number,moveResult);
                active.worldMayHaveChanged=false;
                if (slot.journal.action==Action::Recall && !slot.journal.original.cellID) {
                    // Matching alias and explicit VM refusal guarantee MoveTo never ran.
                    slot.journal.phase=Phase::Mutating;
                }
                Rollback(moveResult==static_cast<int>(Error::Occupied)?Error::Occupied:Error::MoveFailed);
            } else {
                active.moveAliasVerified=true;
                TraceDeploy("move-reply");
            }
            return;
        }
        if (job.kind == 3) {
            if (!aliasExists || ref) {
                if(CancelUnchanged(Error::AliasBindFailed,aliasExists,ref?ref->GetFormID():0))return;
                ProtectActive(Error::AliasBindFailed); return;
            }
            const bool rollback = slot.journal.phase == Phase::RollbackRelease;
            if (!AtPose(active.frame.get(),rollback ? slot.journal.original :
                    (slot.journal.action == Action::UnbindPrimary ? slot.journal.original : active.destination),
                    !rollback && slot.journal.action==Action::Deploy)) {
                // Alias was released but placement changed: protect and try to restore the anchor.
                Abnormal(slot,Error::RecoveryRequired); slot.journal.phase = Phase::Binding;
                active.failure = Error::RecoveryRequired; Alias(1,active.slot,active.frame); return;
            }
            Finish(rollback); return;
        }
        if(!match){
            if (active.nativeStarted) { ProtectActive(Error::AliasMismatch); return; }
            if(CancelUnchanged(active.failure==Error::None?Error::AliasBindFailed:active.failure,
                aliasExists,ref?ref->GetFormID():0))return;
            if((job.kind==2 || job.kind==kDeployProbe) && aliasExists && !ref && active.frame && IsFrame(active.frame.get())){
                active.failure=Error::AliasBindFailed;slot.journal.phase=Phase::Binding;
                Alias(1,active.slot,active.frame);return;
            }
            ProtectActive(ref?Error::AliasMismatch:Error::AliasBindFailed);return;
        }
        job = {};
        if(slot.journal.phase==Phase::Rollback){
            if(AtPose(active.frame.get(),slot.journal.original))Finish(true);
            else ProtectActive(Error::RollbackFailed);
        } else if (slot.journal.phase == Phase::Verifying) {
            if (TransferArrived(active.frame.get(),active.destination,slot.journal.action)) Finish();
            else if (active.nativeStarted) ProtectActive(Error::VerificationTimeout);
            else Rollback(Error::VerificationTimeout);
        } else if (active.failure != Error::None) Rollback(active.failure);
        else slot.journal.phase = Phase::Mutating;
        UI::QueueRefresh();
    });
}
void ScanFinished(RE::TESQuest* quest,int token,int epoch) {
    if (!quest) return; const auto caller = quest->GetFormID();
    if (auto* tasks = F4SE::GetTaskInterface()) tasks->AddTask([caller,token,epoch] {
        std::lock_guard lock(g_stateMutex);
        if (!g_gameReady || caller != questID || static_cast<std::uint32_t>(epoch) != Epoch() ||
            job.kind != 4 || job.token != static_cast<std::uint32_t>(token)) return;
        auto& repo = LockedRepository();
        if (!std::all_of(scanned.begin(),scanned.end(),[](bool value){return value;})) {
            ready = false; job = {}; scanNeeded = true;scanRequested=false; Result(Error::ControllerMissing); return;
        }
        for (std::size_t i=0;i<50;++i) {
            auto& slot = repo.slots[i]; auto ref = Resolve(slot);
            const auto aliasID = anchors[i] ? anchors[i]->GetFormID() : 0;
            if (!repo.protectedData) Reconcile(slot,static_cast<std::uint32_t>(i+1),aliasID,IsFrame(ref.get()),ref && (ref->IsDisabled() || (slot.expected==SlotState::Stored && InWarehouse(ref.get()))));
            evidence[i]=slot.state==SlotState::Abnormal?ref:Ref{};
        }
        if (!ValidRepository(repo)) {
            repo.Protect("Duplicate identities or invalid states found. Warehouse protected.");
            for (auto& slot : repo.slots) Abnormal(slot,Error::CorruptRecord);
        }
        for (const auto& slot : repo.slots) if (slot.state==SlotState::Abnormal) { EnsureDiagnosticBackup();break; }
        ready = true; scanNeeded=false; heartbeat=serviceClock.Now(); job = {}; UI::QueueRefresh();
        REX::INFO("APMU alias scan ready epoch={} protected={}",Epoch(),repo.protectedData);
        if(scanRequested){scanRequested=false;Result(repo.protectedData?Error::Protected:Error::None,
            "All 50 aliases checked. Existing abnormal records remain protected.");}
        // A scan never moves a protected reference. Explicit recovery confirmation
        // is required before replaying rollback from the persisted original pose.

    });
}
}

