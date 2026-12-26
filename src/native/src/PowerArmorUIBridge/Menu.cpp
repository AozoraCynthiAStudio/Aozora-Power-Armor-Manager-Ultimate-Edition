#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "Menu.h"
#include "InputFence.h"
#include "NumericArgument.h"
#include "PowerArmorPersistence/Store.h"
#include "PowerArmorCore/Runtime.h"
#include "PowerArmorCore/InteractionTarget.h"
#include "RE/Fallout.h"
#include "RE/B/BSInputEnableLayer.h"
#include "RE/B/BSInputEnableManager.h"
#include "RE/C/CharacterEvent.h"
#include "RE/T/ThumbstickEvent.h"
#include "RE/U/UIMessageQueue.h"
#include "RE/M/MenuControls.h"
#include "RE/P/PlayerInputHandler.h"
#include "RE/P/PipboyManager.h"
#include "RE/B/BSScript_Internal_VirtualMachine.h"
#include "RE/B/BSScriptUtil.h"
#include "RE/M/MenuOpenCloseEvent.h"
#include "RE/B/BSInputDeviceManager.h"
#include "Scaleform/G/GFx_ASMovieRootBase.h"
#include "Scaleform/G/GFx_Viewport.h"
#include <Windows.h>
#include "RenameClipboard.h"
#include <mmsystem.h>
#include <fstream>
#include <mutex>
#include <vector>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <string_view>
#include "Locale.h"
#include <atomic>
#include <memory>

namespace Aozora::PA::UI {
namespace {
constexpr const char* kName = "AozoraPowerArmorMenu";
enum class Method : std::intptr_t { Initialize, Close, Rename, EditFocus, Action, Select, TargetLock, ScanTargets, FocusTarget, FinishTarget, ScrollMode, ReportTexture, RememberPage, CancelDeployment };
std::uint32_t rememberedPage=0;
std::uint64_t pageEpoch=0;
class PowerArmorMenu;
PowerArmorMenu* menu = nullptr; // UI-thread only; lifetime ends on destructor.
bool registered = false;
std::atomic_bool togglePending{false};
std::atomic<std::uint64_t> reopenAfterConsoleEpoch{0},consoleClosedEpoch{0};
std::atomic_bool refreshPending{false};
std::atomic_bool markerRefreshPending{false};
HeldButtons heldButtons;
std::optional<std::uint64_t> releaseEpoch;
bool fenceRegistered=false;
bool menuEventsRegistered=false;
std::mutex fenceMutex;
std::atomic<std::int64_t> lastLookTraceMs{0};
struct ThemeColor { float r{},g{},b{};std::uint32_t mode{},preset{}; };
std::filesystem::path GameRoot() {
    std::array<wchar_t,MAX_PATH> path{};
    const auto length=GetModuleFileNameW(nullptr,path.data(),static_cast<DWORD>(path.size()));
    return length?std::filesystem::path(path.data()).parent_path():std::filesystem::path{};
}
// Load on the UI task, share an immutable snapshot with HUD notifications.
std::atomic<std::shared_ptr<const Locale::Table>> displayTable{};
void EnsureTranslations() {
    static bool registeredTable=false;
    if (registeredTable) return;
    auto* manager=RE::BSScaleformManager::GetSingleton();
    if (!manager || !manager->loader) return;
    auto* translator=manager->GetTranslator();
    if (!translator) return;
    const auto* setting=RE::GetINISetting("sLanguage:General");
    const auto language=Locale::Code(setting?setting->GetString():std::string_view{"en"});
    auto table=std::make_shared<Locale::Table>();
    std::string nativeFile;
    for (const auto& code:Locale::Candidates(language)) {
        const auto fileName="AozoraPowerArmorManager_"+code+".txt";
        std::ifstream file(GameRoot()/"Data"/"Interface"/"Translations"/fileName,std::ios::binary|std::ios::ate);
        if (!file) continue;
        const std::streamoff size=file.tellg();
        if (size<1 || size>static_cast<std::streamoff>(Locale::Limit)) {
            REX::WARN("APMU translation invalid size file={}",fileName);
            continue;
        }
        std::string bytes(static_cast<size_t>(size),'\0');
        file.seekg(0);
        if (!file.read(bytes.data(),size)) continue;
        const auto count=Locale::Merge(*table,Locale::Decode(bytes));
        REX::INFO("APMU translations file={} entries={} utf16={}",fileName,count,Locale::Wide(bytes));
        if (count && Locale::Wide(bytes)) nativeFile="Interface\\Translations\\"+fileName;
    }
    if (!nativeFile.empty()) translator->AddTranslationsFile(nativeFile.c_str());
    translator->Release();
    registeredTable=!table->empty();
    REX::INFO("APMU localization language={} merged={} scaleform={}",language,table->size(),nativeFile);
    if (registeredTable) displayTable.store(table);
}
ThemeColor ReadThemeColor() {
    const auto settings=(GameRoot()/"Data"/"MCM"/"Settings"/"AozoraPowerArmorManager.ini").wstring();
    ThemeColor theme;
    theme.mode=static_cast<std::uint32_t>(std::clamp(static_cast<int>(GetPrivateProfileIntW(L"General",L"iThemeColorMode",0,settings.c_str())),0,1));
    theme.preset=static_cast<std::uint32_t>(std::clamp(static_cast<int>(GetPrivateProfileIntW(L"General",L"iThemeColorPreset",4,settings.c_str())),0,5));
    if(theme.mode==0){
        const auto hud=RE::HUDMenuUtils::GetGameplayHUDColor();
        theme.r=std::clamp(hud.r,0.0F,1.0F);theme.g=std::clamp(hud.g,0.0F,1.0F);theme.b=std::clamp(hud.b,0.0F,1.0F);
        if(theme.r+theme.g+theme.b>=0.05F)return theme;
        theme.r=0.40F;theme.g=1.00F;theme.b=0.70F;return theme;
    }
    constexpr std::array<std::array<float,3>,6> presets{{
        {{0.40F,1.00F,0.70F}},{{1.00F,0.78F,0.28F}},{{0.38F,0.88F,1.00F}},
        {{1.00F,0.42F,0.30F}},{{0.82F,0.58F,1.00F}},{{0.92F,0.96F,1.00F}}
    }};
    const auto& rgb=presets[theme.preset];theme.r=rgb[0];theme.g=rgb[1];theme.b=rgb[2];return theme;
}
void RestoreLayer(RE::BSTSmartPointer<RE::BSInputEnableLayer>& layer) {
    if(layer){
        const auto id = layer->layerID;
        auto* manager = RE::BSInputEnableManager::GetSingleton();
        const bool restored = manager && manager->EnableUserEvent(id,RE::UserEvents::USER_EVENT_FLAG::kAll,true,RE::UserEvents::SENDER_ID::kMenu);
        layer.reset();
        REX::INFO("APMU warehouse input released layer={} restored={} held={}", id, restored, !heldButtons.Empty());
    }
}
class ReleaseFence final:public RE::BSInputEventUser {
public:
    bool ShouldHandleEvent(const RE::InputEvent* event) override {
        std::lock_guard lock(fenceMutex);
        if(!releaseEpoch)return false;
        if(*releaseEpoch!=g_epoch || !g_gameReady){releaseEpoch.reset();heldButtons.Clear();return false;}
        if(auto* devices=RE::BSInputDeviceManager::GetSingleton())
            for(std::uint32_t device=0;device<3;++device)
                if(!devices->devices[device] || !devices->devices[device]->IsConnected())heldButtons.RemoveDevice(device);
        if(heldButtons.Empty()){releaseEpoch.reset();return false;}
        if(!event || event->eventType!=RE::INPUT_EVENT_TYPE::kButton)return false;
        const auto* button=static_cast<const RE::ButtonEvent*>(event);
        const auto device=static_cast<std::uint32_t>(button->device.get());
        const auto code=static_cast<std::uint32_t>(button->GetBSButtonCode());
        const bool consume=heldButtons.ShouldFence(device,code,button->QJustPressed());
        if(heldButtons.Empty())releaseEpoch.reset();
        return consume;
    }
    void OnButtonEvent(const RE::ButtonEvent* event) override {
        std::lock_guard lock(fenceMutex);
        if(!event)return;
        if(!event->QPressed())heldButtons.Observe(static_cast<std::uint32_t>(event->device.get()),
            static_cast<std::uint32_t>(event->GetBSButtonCode()),false);
        const_cast<RE::ButtonEvent*>(event)->handled=RE::InputEvent::HANDLED_RESULT::kStop;
        if(heldButtons.Empty())releaseEpoch.reset();
    }
};
ReleaseFence releaseFence;
bool IsWarehousePointerButton(const RE::ButtonEvent& event) {
    if (event.device!=RE::INPUT_DEVICE::kMouse) return false;
    using Key=RE::BS_BUTTON_CODE;
    const auto code=event.GetBSButtonCode();
    return code==Key::kLeftButton || code==Key::kWheelUp || code==Key::kWheelDown;
}
bool IsConsoleTrigger(const RE::InputEvent* event) {
    if (!event || event->eventType != RE::INPUT_EVENT_TYPE::kButton) return false;
    const auto* button = event->As<RE::ButtonEvent>();
    if (!button) return false;
    const std::string_view userEvent{button->QUserEvent().c_str()};
    return userEvent == "Console" || userEvent == "ConsoleOpen";
}
bool IsPassiveHudMenu(const RE::IMenu& a_menu)
{
    const auto menuName = std::string_view(a_menu.menuName.c_str());
    // CursorMenu renders the pointer; FaderMenu renders transitions.
    // Neither owns an independent interactive screen.
    if (menuName == "CursorMenu" || menuName == "FaderMenu") {
        return true;
    }
    const bool namedHud = menuName == "HUDMenu" || menuName == "PowerArmorHUDMenu";
    const bool buttonHints = menuName == "ButtonBarMenu";
    const bool takesInput =
        a_menu.menuFlags.all(RE::UI_MENU_FLAGS::kModal) ||
        a_menu.menuFlags.all(RE::UI_MENU_FLAGS::kUsesCursor) ||
        a_menu.menuFlags.all(RE::UI_MENU_FLAGS::kUsesMenuContext) ||
        a_menu.menuFlags.all(RE::UI_MENU_FLAGS::kPausesGame) ||
        a_menu.menuFlags.all(RE::UI_MENU_FLAGS::kUsesMovementToDirection);
    // Transient third-party display layers need not be HUD-named or
    // AlwaysOpen. Classify them by input ownership instead.
    // A gameplay context alone does not establish menu interaction.
    const bool hasInteractiveContext =
        a_menu.inputContext != RE::UserEvents::INPUT_CONTEXT_ID::kNone &&
        a_menu.inputContext != RE::UserEvents::INPUT_CONTEXT_ID::kMainGameplay;
    return !takesInput && (namedHud || buttonHints || !hasInteractiveContext);
}

bool OtherInteractiveMenuOpen(std::string* a_reason)
{
    auto* ui = RE::UI::GetSingleton();
    if (!ui) {
        return true;
    }
    for (const auto& menuHandle : ui->menuStack) {
        auto* entry = menuHandle.get();
        if (!entry || !entry->OnStack() || !entry->IsMenuDisplayEnabled()) {
            continue;
        }
        if (IsPassiveHudMenu(*entry)) {
            continue;
        }
        if (a_reason) {
            *a_reason = "menu=" + std::string(entry->menuName.c_str()) +
                " flags=" + std::to_string(entry->menuFlags.underlying()) +
                " input-context=" + std::to_string(entry->inputContext.underlying());
        }
        return true;
    }
    return false;
}

std::string GameplayOpenBlockReason(bool allowArmorRollover=false)
{
    auto* ui = RE::UI::GetSingleton();
    if (!ui) {
        return "ui-missing";
    }
    // Dialogue can remain unpaused and expose passive-looking menu flags.
    // Never infer dialogue from a lingering speaker/target handle.
    if (ui->GetMenuOpen(RE::BSFixedString("DialogueMenu"))) {
        return "dialogue-menu";
    }
    // AE runtime log shows menuOpen can remain true in gameplay with
    // no DialogueMenu and only passive HUD layers. Do not use it as an
    // independent veto; actual menus and active input contexts follow.
    if (ui->menuMode != 0) {
        return "ui-menu-mode=" + std::to_string(ui->menuMode);
    }
    if (auto* main = RE::Main::GetSingleton(); main && main->inMenuMode) {
        return "main-menu-mode";
    }
    if (auto* controls = RE::PlayerControls::GetSingleton();
        controls && controls->blockPlayerInput) {
        return "player-input-blocked";
    }
    // HUD widgets can own input without registering another IMenu.
    // Observe the engine context stack, not only visible menu flags.
    if (auto* mappings = RE::ControlMap::GetSingleton()) {
        if (mappings->byTextEntryCount > 0) {
            return "text-entry";
        }
        for (const auto context : mappings->contextPriorityStack) {
            const auto id = context.underlying();
            using Context = RE::UserEvents::INPUT_CONTEXT_ID;
            switch (static_cast<Context>(id)) {
            case Context::kBasicMenuNav:
            case Context::kThumbNav:
            case Context::kCursor:
            case Context::kLThumbCursor:
            case Context::kConsole:
            case Context::kBook:
            case Context::kTFC:
            case Context::kLockpick:
            case Context::kVATS:
            case Context::kVATSPlayback:
            case Context::kWorkshop:
            case Context::kWorkshopAddendum:
            case Context::kRobotModAddendum:
            case Context::kSitWait:
            case Context::kLooksMenu:
            case Context::kPauseMenu:
            case Context::kLevelUpMenu:
            case Context::kLevelUpMenuPrevNext:
            case Context::kMainMenu:
            case Context::kPlayBinkMenu:
            case Context::kCreationClub:
                return "active-input-context=" + std::to_string(id);
            case Context::kQuickContainerMenu:
            case Context::kQuickContainerMenuPerk:
                if (!allowArmorRollover) return "quick-container";
                break;
            default:
                // Gameplay, virtual controller and scope do not by
                // themselves own an interactive selection interface.
                break;
            }
        }
    }
    // Photo modes/free-camera tools may keep their UI outside menuStack.
    if (auto* camera = RE::PlayerCamera::GetSingleton();
        camera && camera->QCameraEquals(RE::CameraState::kFree)) {
        return "free-camera";
    }
    std::string reason;
    OtherInteractiveMenuOpen(&reason);
    return reason;
}

class DirectHandler final : public Scaleform::GFx::FunctionHandler {
public:
    explicit DirectHandler(PowerArmorMenu* owner) : owner_(owner) {}
    void Call(const Params& params) override;
private:
    PowerArmorMenu* owner_;
};
void CloseNow() {
    if (auto* queue = RE::UIMessageQueue::GetSingleton())
        queue->AddMessage(RE::BSFixedString(kName), RE::UI_MESSAGE_TYPE::kHide);
}
class PowerArmorMenu final : public RE::GameMenuBase {
public:
    PowerArmorMenu() {
        menuFlags.set(RE::UI_MENU_FLAGS::kModal, RE::UI_MENU_FLAGS::kUsesMenuContext,
            RE::UI_MENU_FLAGS::kUsesCursor, RE::UI_MENU_FLAGS::kUpdateUsesCursor);
        depthPriority = RE::UI_DEPTH_PRIORITY::kStandard;
        inputContext = RE::UserEvents::INPUT_CONTEXT_ID::kMainGameplay;
        MapCodeObjectFunctions();
        auto* manager = RE::BSScaleformManager::GetSingleton();
        bool loaded=false;
        if(manager){
            EnsureTranslations();
            // Match Favorites/Item Extractor: use the game's normal menu loader
            // (and its runtime integrations) before the simplified SDK fallback.
            loaded=manager->LoadMovie(*this,uiMovie,kName,"root1.BGSCodeObj",
                Scaleform::GFx::Movie::ScaleModeType::kShowAll,0.0f);
            REX::INFO("APMU menu load native={}",loaded);
            if(!loaded){
                loaded=manager->LoadMovieEx(*this,"Interface/AozoraPowerArmorMenu.swf","root1.BGSCodeObj",
                    Scaleform::GFx::Movie::ScaleModeType::kShowAll,0.0f);
                REX::WARN("APMU menu load fallback={}; native loader unavailable, check text rendering in game",loaded);
            }
        }
        if (loaded) {
            menu = this;
            Scaleform::GFx::Value code;
            if (uiMovie->GetVariable(&code, "root1.BGSCodeObj") && code.IsObject()) {
                constexpr std::array methods{
                    std::pair{"RememberPage", Method::RememberPage}, std::pair{"Initialize", Method::Initialize}, std::pair{"Close", Method::Close},
                    std::pair{"Rename", Method::Rename}, std::pair{"EditFocus", Method::EditFocus},
                    std::pair{"Action",Method::Action},std::pair{"CancelDeployment",Method::CancelDeployment},std::pair{"Select",Method::Select},
                    std::pair{"TargetLock",Method::TargetLock}, std::pair{"ScanTargets",Method::ScanTargets},
                    std::pair{"FocusTarget",Method::FocusTarget}, std::pair{"FinishTarget",Method::FinishTarget},
                    std::pair{"ScrollMode",Method::ScrollMode},std::pair{"ReportTexture",Method::ReportTexture}};
                for (const auto& [name, id] : methods) {
                    auto* handler = new DirectHandler(this);
                    Scaleform::GFx::Value callback;
                    uiMovie->CreateFunction(&callback, handler,
                        reinterpret_cast<void*>(static_cast<std::intptr_t>(id)));
                    code.SetMember(name, callback);
                    handler->Release();
                }
            }
        }
    }
    ~PowerArmorMenu() override { SetEditFocus(false); ReleaseInput(); if (menu == this) menu = nullptr; }
    void MapCodeObjectFunctions() override {
        MapCodeMethodToASFunction("RememberPage", static_cast<std::int32_t>(Method::RememberPage));
        MapCodeMethodToASFunction("Initialize", static_cast<std::int32_t>(Method::Initialize));
        MapCodeMethodToASFunction("Close", static_cast<std::int32_t>(Method::Close));
        MapCodeMethodToASFunction("Rename", static_cast<std::int32_t>(Method::Rename));
        MapCodeMethodToASFunction("EditFocus", static_cast<std::int32_t>(Method::EditFocus));
        MapCodeMethodToASFunction("CancelDeployment",static_cast<std::int32_t>(Method::CancelDeployment));
        MapCodeMethodToASFunction("Action", static_cast<std::int32_t>(Method::Action));
        MapCodeMethodToASFunction("Select", static_cast<std::int32_t>(Method::Select));
        MapCodeMethodToASFunction("TargetLock", static_cast<std::int32_t>(Method::TargetLock));
        MapCodeMethodToASFunction("ScanTargets", static_cast<std::int32_t>(Method::ScanTargets));
        MapCodeMethodToASFunction("FocusTarget", static_cast<std::int32_t>(Method::FocusTarget));
        MapCodeMethodToASFunction("FinishTarget", static_cast<std::int32_t>(Method::FinishTarget));
        MapCodeMethodToASFunction("ScrollMode", static_cast<std::int32_t>(Method::ScrollMode));
        MapCodeMethodToASFunction("ReportTexture", static_cast<std::int32_t>(Method::ReportTexture));
    }
    void Call(const Params& params) override {
        if(yielded_)return;
        switch (static_cast<Method>(reinterpret_cast<std::intptr_t>(params.userData))) {
        case Method::Initialize: PushSnapshot(); break;
        case Method::ReportTexture:
            if (params.args && params.argCount == 2 && params.args[0].IsString() && params.args[1].IsString())
                REX::INFO("APMU texture {}: {}",params.args[0].GetString(),params.args[1].GetString());
            break;
        case Method::RememberPage: {
            std::uint32_t page=0;
            if (OnStack() && epoch_==g_epoch && params.args && params.argCount==1 &&
                ReadUInt32(params.args[0],page) && page<=2) { rememberedPage=page; pageEpoch=epoch_; }
            break;
        }
        case Method::Close: CloseNow(); break;
        case Method::EditFocus:
            SetEditFocus(OnStack() && !yielded_ && params.argCount == 1 && params.args && params.args[0].IsBoolean() &&
                params.args[0].GetBoolean());
            break;
        case Method::TargetLock:
            Core::SetInteractionTargetLocked(params.argCount == 1 && params.args &&
                params.args[0].IsBoolean() && params.args[0].GetBoolean());
            break;
        case Method::ScrollMode:
            scrollable_=OnStack() && params.argCount==1 && params.args &&
                params.args[0].IsBoolean() && params.args[0].GetBoolean();
            break;
        case Method::ScanTargets:
            if (OnStack() && !editing_) Core::ScanVisibleTargets(epoch_);
            break;
        case Method::FinishTarget:
        case Method::FocusTarget: {
            std::uint32_t scan=0, id=0;
            if (OnStack() && !editing_ && params.args && params.argCount==2 &&
                ReadUInt32(params.args[0],scan) && ReadUInt32(params.args[1],id))
            {
                if (static_cast<Method>(reinterpret_cast<std::intptr_t>(params.userData))==Method::FocusTarget)
                    Core::FocusVisibleTarget(epoch_,scan,id);
                else Core::FinishVisibleTarget(epoch_,scan,id);
            }
            break;
        }
        case Method::Select: {
            std::uint32_t number=0;
            if(params.args && params.argCount==1 && ReadUInt32(params.args[0],number) && number>=1 && number<=50){
                REX::INFO("APMU bridge select slot={}",number);Core::Select(number);
            }else REX::WARN("APMU bridge select rejected argc={}",params.argCount);
            break;
        }
        case Method::CancelDeployment: {
            std::uint32_t request=0;
            if (OnStack() && params.args && params.argCount==1 && ReadUInt32(params.args[0],request))
                Core::CancelDeployment(request,static_cast<std::uint32_t>(epoch_));
            break;
        }
        case Method::Action: {
            bool accepted=false;
            if (OnStack() && params.args && params.argCount == 4) {
                std::array<std::uint32_t,4> values{}; bool valid=true;
                for(std::size_t i=0;i<4;++i)if(!ReadUInt32(params.args[i],values[i])){valid=false;break;}
                if(valid && values[0]>=1 && values[0]<=6 && values[1]>=1 && values[1]<=50 && values[3]>0){
                    Core::Request(static_cast<Action>(values[0]),values[1],values[2],static_cast<std::uint32_t>(epoch_),values[3]);
                    accepted=true;
                    REX::INFO("APMU bridge action queued action={} slot={} revision={} session={}",values[0],values[1],values[2],values[3]);
                }
            }
            if(params.retVal)*params.retVal=Scaleform::GFx::Value(accepted);
            if(!accepted)REX::WARN("APMU bridge action rejected argc={} onStack={}",params.argCount,OnStack());
            break;
        }
        case Method::Rename: {
            Error error = Core::kReadOnlyTargetProbe?Error::Protected:Error::InvalidSlot;
            if (!Core::kReadOnlyTargetProbe && OnStack() && g_gameReady && g_epoch == epoch_ && params.args && params.argCount == 2 &&
                params.args[1].IsString()) {
                std::uint32_t number=0;
                if (ReadUInt32(params.args[0],number) && number >= 1 && number <= kSlotCount) {
                    const auto* text = params.args[1].GetString();
                    if (Core::ReadView().busy) error = Error::Busy;
                    else if (text) error = RenameSlot(static_cast<std::uint32_t>(number), text);
                }
            }
            PushSnapshot();
            std::array<Scaleform::GFx::Value, 2> result;
            result[0] = Scaleform::GFx::Value(error == Error::None);
            uiMovie->asMovieRoot->CreateString(&result[1], Core::kReadOnlyTargetProbe?Core::kProbeMessage:ErrorText(error));
            Invoke("root1.Menu_mc.HandleResult", result.data(), 2);
            break;
        }
        }
    }
    void OnAddedToMenuStack() override {
        RE::GameMenuBase::OnAddedToMenuStack();
        Core::SetInteractionProbeMenu(true);
        epoch_ = g_epoch;
        const auto settings=(GameRoot()/"Data/MCM/Settings/AozoraPowerArmorManager.ini").wstring();
        wchar_t confirm[32]{};
        GetPrivateProfileStringW(L"General",L"bConfirmRoutineActions",L"1",confirm,32,settings.c_str());
        confirmRoutine_=ConfirmEnabled(confirm);
        markerStyle_=GetPrivateProfileIntW(L"General",L"iTargetMarkerStyle",1,settings.c_str())==0?0u:1u;
        reopenAfterConsoleEpoch.store(0);consoleClosedEpoch.store(0);
        {std::lock_guard lock(fenceMutex);releaseEpoch.reset();heldButtons.Clear();}
        if (!g_gameReady || !uiMovie || !uiMovie->asMovieRoot) { CloseNow(); return; }
        auto* manager = RE::BSInputEnableManager::GetSingleton();
        using Flag = RE::UserEvents::USER_EVENT_FLAG;
        const bool allocated = manager && manager->AllocateNewLayer(layer_, "AozoraPowerArmorMenu") && layer_;
        const bool blocked = allocated && manager->EnableUserEvent(layer_->layerID, Flag::kAll,
            false, RE::UserEvents::SENDER_ID::kMenu);
        const bool looking = blocked && manager->EnableUserEvent(layer_->layerID, Flag::kLooking,
            true, RE::UserEvents::SENDER_ID::kMenu);
        const bool console = looking && manager->EnableUserEvent(layer_->layerID, Flag::kConsole,
            true, RE::UserEvents::SENDER_ID::kMenu);
        if (!console) {
            ReleaseInput(); CloseNow(); return;
        }
        Scaleform::GFx::Value imageBridge;
        for (const auto* path : {"root1.f4se","root.f4se"}) {
            if (uiMovie->GetVariable(&imageBridge,path) && imageBridge.IsObject() && imageBridge.HasMember("MountImage")) {
                Invoke("root1.onF4SEObjCreated",&imageBridge,1);
                break;
            }
        }
        PushDisplayTranslations();
        PushSnapshot();
    }
    void OnRemovedFromMenuStack() override {
        Core::SetInteractionProbeMenu(false);
        ReleaseInput();
        SetEditFocus(false);scrollable_=false;
        Core::SetInteractionTargetLocked(false);
        RE::GameMenuBase::OnRemovedFromMenuStack();
        if(auto* ui=RE::UI::GetSingleton())ui->RefreshCursor();
    }
    void YieldToOtherMenu(const char* name){
        if(yielded_)return;
        yielded_=true;SetEditFocus(false);scrollable_=false;
        {
            std::lock_guard lock(fenceMutex);
            RestoreLayer(layer_);releaseEpoch.reset();heldButtons.Clear();
        }
        REX::INFO("APMU input yielded to {}; warehouse closing, core operation retained",name);
        CloseNow();
    }
    bool CanHandleWhenDisabled(const RE::ButtonEvent*) override { return true; }
    bool ShouldHandleEvent(const RE::InputEvent* event) override {
        if (IsConsoleTrigger(event)) {
            if (const auto* button=event->As<RE::ButtonEvent>(); button && button->QJustPressed() && OnStack()) {
                reopenAfterConsoleEpoch.store(g_epoch.load());
                consoleClosedEpoch.store(0);
                REX::INFO("APMU console trigger passed through; reopen warehouse after console closes");
            }
            return false;
        }
        if (event && event->eventType == RE::INPUT_EVENT_TYPE::kThumbstick) {
            const auto* stick = event->As<RE::ThumbstickEvent>();
            if (stick && stick->QIDCode() == RE::ThumbstickEvent::kRight) {
                const bool vertical=stick->currDir==RE::DIRECTION_VAL::kUp || stick->currDir==RE::DIRECTION_VAL::kDown;
                if(!(scrollable_ && vertical)) {
                    const auto now=std::chrono::duration_cast<std::chrono::milliseconds>(
                        std::chrono::steady_clock::now().time_since_epoch()).count();
                    auto previous=lastLookTraceMs.load();
                    if(now-previous>=1000 && lastLookTraceMs.compare_exchange_strong(previous,now))
                        REX::INFO("APMU right-stick look passthrough x={} y={} inputContext=MainGameplay",stick->xValue,stick->yValue);
                    return false;
                }
            }
        }
        if (!event || yielded_ || !OnStack() || !layer_ || epoch_ != g_epoch || !g_gameReady) return false;
        // A menu above this one owns input. Modal layering must not create two consumers.
        auto* ui = RE::UI::GetSingleton();
        if (!ui) return false;
        bool found = false;
        for (const auto& entry : ui->menuStack) {
            if (entry.get() == this) { found = true; continue; }
            if (found && entry && entry->IsMenuDisplayEnabled() && !IsPassiveHudMenu(*entry)) return false;
        }
        if (!found) return false;
        return event->eventType == RE::INPUT_EVENT_TYPE::kButton ||
            event->eventType == RE::INPUT_EVENT_TYPE::kThumbstick ||
            event->eventType == RE::INPUT_EVENT_TYPE::kChar;
    }
    void OnButtonEvent(const RE::ButtonEvent* event) override {
        if (!event || IsConsoleTrigger(event) || event->handled==RE::InputEvent::HANDLED_RESULT::kStop) return;
        {std::lock_guard lock(fenceMutex);heldButtons.Observe(static_cast<std::uint32_t>(event->device.get()),
            static_cast<std::uint32_t>(event->GetBSButtonCode()),event->QPressed());}
        if (IsWarehousePointerButton(*event)) { RE::IMenu::OnButtonEvent(event); return; }
        if (event->device == RE::INPUT_DEVICE::kMouse) {
            const_cast<RE::ButtonEvent*>(event)->handled=RE::InputEvent::HANDLED_RESULT::kStop;
            return;
        }
        const_cast<RE::ButtonEvent*>(event)->handled = RE::InputEvent::HANDLED_RESULT::kStop;
        if (!event->QJustPressed()) return;
        pendingOpeningChar_=0;
        if (editing_ && event->device==RE::INPUT_DEVICE::kKeyboard) {
            const auto button=event->GetBSButtonCode();
            using Key=RE::BS_BUTTON_CODE;
            const bool ctrl=(GetAsyncKeyState(VK_CONTROL)&0x8000)!=0;
            if (ctrl && !(GetAsyncKeyState(VK_MENU)&0x8000) && (button==Key::kA || button==Key::kC || button==Key::kV)) {
                if (!yielded_ && OnStack() && epoch_==g_epoch && g_gameReady && uiMovie && uiMovie->asMovieRoot) {
                    Scaleform::GFx::Value value;
                    if (button==Key::kA) {
                        const bool invoked=uiMovie->Invoke("root1.Menu_mc.SelectAllRename",&value,
                            static_cast<const Scaleform::GFx::Value*>(nullptr),0);
                        REX::INFO("APMU rename select-all invoked={} selected={}",invoked,
                            invoked && value.IsBoolean() && value.GetBoolean());
                    } else if (button==Key::kC) {
                        const bool invoked=uiMovie->Invoke("root1.Menu_mc.CopySelection",&value,
                            static_cast<const Scaleform::GFx::Value*>(nullptr),0);
                        const auto* selected=invoked && value.IsString()?value.GetString():nullptr;
                        const bool copied=selected && *selected && RenameClipboard::Write(selected);
                        REX::INFO("APMU rename copy invoked={} selection={} written={}",invoked,
                            selected && *selected,copied);
                        if (copied) Invoke("root1.Menu_mc.CopySucceeded");
                        else if (!selected || *selected) Invoke("root1.Menu_mc.ClipboardError");
                    } else {
                        const auto text=RenameClipboard::Read();
                        uiMovie->asMovieRoot->CreateString(&value,text.c_str());
                        Invoke("root1.Menu_mc.HandlePaste",&value,1);
                    }
                }
                return;
            }
            if (ctrl && button==Key::kX) {
                const_cast<RE::ButtonEvent*>(event)->handled=RE::InputEvent::HANDLED_RESULT::kUnhandled;
                RE::IMenu::OnButtonEvent(event);
                return;
            }
            switch (button) {
            case Key::kEscape: case Key::kTab: SendKey("back"); break;

            case Key::kEnter: SendKey("confirm"); break;
            case Key::kBackspace: SendKey("backspace"); break;
            case Key::kDelete: SendKey("delete"); break;
            case Key::kLeft: SendKey("left"); break;
            case Key::kRight: SendKey("right"); break;
            case Key::kHome: SendKey("home"); break;
            case Key::kEnd: SendKey("end"); break;
            default: break; // Printable keys arrive as CharacterEvent.
            }
            return;
        }
        std::string_view key;
        switch (event->GetBSButtonCode()) {
        case RE::BS_BUTTON_CODE::kUp: case RE::BS_BUTTON_CODE::kW:
        case RE::BS_BUTTON_CODE::kDPAD_Up: key = "up"; break;
        case RE::BS_BUTTON_CODE::kDown: case RE::BS_BUTTON_CODE::kS:
        case RE::BS_BUTTON_CODE::kDPAD_Down: key = "down"; break;
        case RE::BS_BUTTON_CODE::kLeft: case RE::BS_BUTTON_CODE::kA:
        case RE::BS_BUTTON_CODE::kDPAD_Left: key = "left"; break;
        case RE::BS_BUTTON_CODE::kRight: case RE::BS_BUTTON_CODE::kD:
        case RE::BS_BUTTON_CODE::kDPAD_Right: key = "right"; break;
        case RE::BS_BUTTON_CODE::kEnter: case RE::BS_BUTTON_CODE::kAButton: key = "confirm"; break;
        case RE::BS_BUTTON_CODE::kEscape: case RE::BS_BUTTON_CODE::kTab:
        case RE::BS_BUTTON_CODE::kBButton: case RE::BS_BUTTON_CODE::kBack:
        case RE::BS_BUTTON_CODE::kStart: key = "back"; break;
        case RE::BS_BUTTON_CODE::kR: case RE::BS_BUTTON_CODE::kXButton: key = "details"; break;
        case RE::BS_BUTTON_CODE::kE: if (!editing_) key = "confirm"; break;
        case RE::BS_BUTTON_CODE::kQ: case RE::BS_BUTTON_CODE::kYButton: key = "bind"; break;
        case RE::BS_BUTTON_CODE::kT: case RE::BS_BUTTON_CODE::kRShoulder: key = "targets"; break;
        case RE::BS_BUTTON_CODE::kF: case RE::BS_BUTTON_CODE::kLShoulder: key = "recover"; break;
        case RE::BS_BUTTON_CODE::kBackspace: key = "backspace"; break;
        case RE::BS_BUTTON_CODE::kDelete: key = "delete"; break;
        case RE::BS_BUTTON_CODE::kHome: key = "home"; break;
        case RE::BS_BUTTON_CODE::kEnd: key = "end"; break;
        default: break;
        }
        if (!key.empty()) {
            const bool wasEditing=editing_;
            SendKey(key.data(),event->device == RE::INPUT_DEVICE::kGamepad ? 2 : 1);
            if (!wasEditing && editing_ && event->device==RE::INPUT_DEVICE::kKeyboard)
                pendingOpeningChar_=key=="bind" ? 'q' : key=="details" ? 'r' : 0;
        }
    }
    void OnCharacterEvent(const RE::CharacterEvent* event) override {
        if (!event) return;
        const_cast<RE::CharacterEvent*>(event)->handled = RE::InputEvent::HANDLED_RESULT::kStop;
        if (!editing_ || event->charCode < 0x20 || event->charCode > 0x10ffff) return;
        if ((event->charCode=='a' || event->charCode=='A' || event->charCode=='v' || event->charCode=='V' || event->charCode=='c' || event->charCode=='C') &&
            (GetAsyncKeyState(VK_CONTROL)&0x8000) && !(GetAsyncKeyState(VK_MENU)&0x8000)) return;
        const auto opening=pendingOpeningChar_;
        pendingOpeningChar_=0;
        if (opening && (event->charCode==opening || event->charCode==opening-32)) return;
        if (event->charCode>=0x80) REX::INFO("APMU rename unicode code={}",event->charCode);
        Scaleform::GFx::Value value(event->charCode);
        Invoke("root1.Menu_mc.HandleCharacter", &value, 1);
    }
    void OnThumbstickEvent(const RE::ThumbstickEvent* event) override {
        if (!event) return;
        if(event->QIDCode()==RE::ThumbstickEvent::kRight) {
            if(!scrollable_ || (event->currDir!=RE::DIRECTION_VAL::kUp && event->currDir!=RE::DIRECTION_VAL::kDown))return;
            const_cast<RE::ThumbstickEvent*>(event)->handled=RE::InputEvent::HANDLED_RESULT::kStop;
            const auto now=std::chrono::steady_clock::now();
            if(lastRightScroll_.time_since_epoch().count()!=0 && now-lastRightScroll_<std::chrono::milliseconds(130))return;
            lastRightScroll_=now;
            SendKey(event->currDir==RE::DIRECTION_VAL::kUp?"scrollUp":"scrollDown",2);
            REX::INFO("APMU right-stick scroll direction={}",event->currDir==RE::DIRECTION_VAL::kUp?"up":"down");
            return;
        }
        if(event->QIDCode()!=RE::ThumbstickEvent::kLeft)return;
        const_cast<RE::ThumbstickEvent*>(event)->handled = RE::InputEvent::HANDLED_RESULT::kStop;
        if (event->prevDir == event->currDir) return;
        switch (event->currDir) {
        case RE::DIRECTION_VAL::kUp: SendKey("up",2); break;
        case RE::DIRECTION_VAL::kDown: SendKey("down",2); break;
        case RE::DIRECTION_VAL::kLeft: SendKey("left",2); break;
        case RE::DIRECTION_VAL::kRight: SendKey("right",2); break;
        default: break;
        }
    }
    void PushSnapshot() {
        if (!uiMovie || !uiMovie->asMovieRoot) return;
        const auto view = Core::ReadView(); const auto& data = view.data;
        Scaleform::GFx::Value snapshot, rows;
        uiMovie->CreateObject(&snapshot); uiMovie->CreateArray(&rows);
        for (std::size_t i = 0; i < data.slots.size(); ++i) {
            const auto& slot = data.slots[i];
            Scaleform::GFx::Value row, text, state;
            uiMovie->CreateObject(&row);
            row.SetMember("number", Scaleform::GFx::Value(static_cast<std::uint32_t>(i + 1)));
            uiMovie->asMovieRoot->CreateString(&text, slot.name.c_str());
            row.SetMember("name", text);
            uiMovie->asMovieRoot->CreateString(&state, StateText(slot.state));
            row.SetMember("status", state);
            row.SetMember("canRename", Scaleform::GFx::Value(i != 0 && !data.protectedData));
            row.SetMember("revision",Scaleform::GFx::Value(slot.revision));
            row.SetMember("state",Scaleform::GFx::Value(static_cast<std::uint32_t>(slot.state)));
            row.SetMember("busy",Scaleform::GFx::Value(slot.journal.phase != Phase::None && (view.busy || slot.state != SlotState::Abnormal)));
            row.SetMember("frameID",Scaleform::GFx::Value(slot.frameID));
            row.SetMember("error",Scaleform::GFx::Value(static_cast<std::uint32_t>(slot.error)));
            uiMovie->asMovieRoot->CreateString(&text,slot.error == Error::None ? "" : ErrorText(slot.error)); row.SetMember("errorReason",text);
            rows.PushBack(row);
        }
        snapshot.SetMember("slots", rows);
        snapshot.SetMember("protocol",Scaleform::GFx::Value(2));
        snapshot.SetMember("probeOnly",Scaleform::GFx::Value(Core::kReadOnlyTargetProbe));
        snapshot.SetMember("protectedData", Scaleform::GFx::Value(data.protectedData));
        snapshot.SetMember("confirmRoutine",Scaleform::GFx::Value(confirmRoutine_));
        snapshot.SetMember("ready",Scaleform::GFx::Value(view.ready));
        snapshot.SetMember("deploymentSlow",Scaleform::GFx::Value(view.deploymentSlow));
        snapshot.SetMember("cancelDeploymentRequest",Scaleform::GFx::Value(view.cancelDeploymentRequest));
        snapshot.SetMember("busy",Scaleform::GFx::Value(view.busy));
        const auto theme=ReadThemeColor();
        snapshot.SetMember("themeMode",Scaleform::GFx::Value(theme.mode));
        snapshot.SetMember("themePreset",Scaleform::GFx::Value(theme.preset));
        snapshot.SetMember("themeR",Scaleform::GFx::Value(theme.r));
        snapshot.SetMember("themeG",Scaleform::GFx::Value(theme.g));
        snapshot.SetMember("themeB",Scaleform::GFx::Value(theme.b));
        snapshot.SetMember("session",Scaleform::GFx::Value(view.session));
        snapshot.SetMember("targetID",Scaleform::GFx::Value(view.targetID));
        snapshot.SetMember("targetDistance",Scaleform::GFx::Value(view.markerDistance));
        snapshot.SetMember("targetScan",Scaleform::GFx::Value(view.targetScan));
        Scaleform::GFx::Value targetScanMessage;
        uiMovie->asMovieRoot->CreateString(&targetScanMessage,view.targetScanMessage.c_str());
        snapshot.SetMember("targetScanMessage",targetScanMessage);
        snapshot.SetMember("manualTarget",Scaleform::GFx::Value(view.manualTarget));
        snapshot.SetMember("focusTarget",Scaleform::GFx::Value(view.focusTarget));
        Scaleform::GFx::Value targets; uiMovie->CreateArray(&targets);
        for (const auto& candidate : view.candidates) {
            Scaleform::GFx::Value item, name;
            uiMovie->CreateObject(&item);
            uiMovie->asMovieRoot->CreateString(&name,candidate.name.c_str());
            item.SetMember("name",name);
            item.SetMember("id",Scaleform::GFx::Value(candidate.id));
            item.SetMember("meters",Scaleform::GFx::Value(candidate.meters));
            targets.PushBack(item);
        }
        snapshot.SetMember("candidates",targets);
        PushTargetMarker(view);
        snapshot.SetMember("resultSerial",Scaleform::GFx::Value(view.resultSerial));
        snapshot.SetMember("rememberedPage",Scaleform::GFx::Value(pageEpoch==epoch_?rememberedPage:0u));
        snapshot.SetMember("detailSlot",Scaleform::GFx::Value(view.detailSlot));
        snapshot.SetMember("resultCode",Scaleform::GFx::Value(static_cast<std::uint32_t>(view.resultCode)));
        Scaleform::GFx::Value text;
        uiMovie->asMovieRoot->CreateString(&text,view.targetName.c_str()); snapshot.SetMember("targetName",text);
        uiMovie->asMovieRoot->CreateString(&text,view.targetReason.c_str()); snapshot.SetMember("targetReason",text);
        uiMovie->asMovieRoot->CreateString(&text,view.probeSummary.c_str()); snapshot.SetMember("probeSummary",text);
        uiMovie->asMovieRoot->CreateString(&text,view.message.c_str()); snapshot.SetMember("message",text);
        uiMovie->asMovieRoot->CreateString(&text,view.blockedReason.c_str()); snapshot.SetMember("blockedReason",text);
        Scaleform::GFx::Value inventory; uiMovie->CreateArray(&inventory);
        for (const auto& item : view.inventory) { uiMovie->asMovieRoot->CreateString(&text,item.c_str()); inventory.PushBack(text); }
        snapshot.SetMember("inventory",inventory);
        snapshot.SetMember("inventoryAvailable",Scaleform::GFx::Value(view.inventoryAvailable));
        Scaleform::GFx::Value reason;
        uiMovie->asMovieRoot->CreateString(&reason, data.protectionReason.c_str());
        snapshot.SetMember("reason", reason);
        Invoke("root1.Menu_mc.ApplySnapshot", &snapshot, 1);
    }

    void PushDisplayTranslations() {
        if (!uiMovie || !uiMovie->asMovieRoot) return;
        const auto table=displayTable.load();
        if (!table) return;
        const auto utf8=Locale::Flatten(*table);
        if(utf8.empty())return;
        Scaleform::GFx::Value text;
        uiMovie->asMovieRoot->CreateString(&text,utf8.c_str());
        Invoke("root1.Menu_mc.ApplyDisplayTranslations",&text,1);
    }

    void PushTargetMarker(const Core::View& view) {
        std::array<Scaleform::GFx::Value,5> marker{Scaleform::GFx::Value(view.markerVisible),
            Scaleform::GFx::Value(view.markerX),Scaleform::GFx::Value(view.markerY),
            Scaleform::GFx::Value(view.markerDistance),Scaleform::GFx::Value(markerStyle_)};
        Invoke("root1.SetTargetMarker",marker.data(),static_cast<std::uint32_t>(marker.size()));
    }
private:
    void Invoke(const char* path, const Scaleform::GFx::Value* values = nullptr, std::uint32_t count = 0) {
        if (uiMovie) uiMovie->Invoke(path, nullptr, values, count);
    }
    void SendKey(const char* key,int source = 1) {
        if (!uiMovie || !uiMovie->asMovieRoot) return;
        std::array<Scaleform::GFx::Value,2> values;
        uiMovie->asMovieRoot->CreateString(&values[0], key); values[1] = Scaleform::GFx::Value(source);
        Invoke("root1.Menu_mc.HandleKey", values.data(), 2);
    }
    void ReleaseInput() {
        std::lock_guard lock(fenceMutex);
        if (layer_) {
            // Lost button-up events must never keep gameplay disabled.
            RestoreLayer(layer_);
            if (epoch_ == g_epoch && g_gameReady && !heldButtons.Empty()) {
                releaseEpoch = epoch_;
            } else {
                releaseEpoch.reset();
                heldButtons.Clear();
            }
        }
    }
    RE::BSTSmartPointer<RE::BSInputEnableLayer> layer_;
    std::uint64_t epoch_{0};
    std::chrono::steady_clock::time_point lastRightScroll_{};
    const char* textEntryBridge_{nullptr};
    bool textEntryOwned_{false};
    void SetEditFocus(bool enabled) {
        editing_=enabled;
        if (textEntryOwned_==enabled) return;
        Scaleform::GFx::Value flag(enabled);
        bool bridged=false;
        if (uiMovie && uiMovie->asMovieRoot) {
            if (enabled) {
                for (const char* path:{"root.f4se.AllowTextInput","root1.f4se.AllowTextInput"})
                    if (uiMovie->Invoke(path,nullptr,&flag,1)) { textEntryBridge_=path;bridged=true;break; }
            } else if (textEntryBridge_) {
                bridged=uiMovie->Invoke(textEntryBridge_,nullptr,&flag,1);
            }
        }
        if (!bridged) {
            auto* controls=RE::ControlMap::GetSingleton();
            if (!controls) return;
            controls->SetTextEntryMode(enabled);
        }
        textEntryOwned_=enabled;
        if (!enabled) textEntryBridge_=nullptr;
        REX::INFO("APMU rename text entry enabled={} bridge={}",enabled,bridged?"f4se":"engine");
    }
    std::uint32_t markerStyle_{1};
    unsigned pendingOpeningChar_{0};
    bool confirmRoutine_{true};
    bool editing_{false},yielded_{false},scrollable_{false};
};
void QueueConsoleReopen(std::uint64_t epoch,unsigned attempt=0){
    if(auto* tasks=F4SE::GetTaskInterface())tasks->AddUITask([epoch,attempt]{
        if(epoch!=g_epoch || !g_gameReady || reopenAfterConsoleEpoch.load()!=epoch ||
            consoleClosedEpoch.load()!=epoch)return;
        auto* ui=RE::UI::GetSingleton();
        if(!ui)return;
        if (!GameplayOpenBlockReason().empty()) {
            if(attempt<20)QueueConsoleReopen(epoch,attempt+1);
            return;
        }
        auto expected=epoch;
        if(reopenAfterConsoleEpoch.compare_exchange_strong(expected,0)){
            consoleClosedEpoch.store(0);
            REX::INFO("APMU console closed; restoring warehouse UI");
            QueueToggle();
        }
    });
}
// F4SE registers a key listener on PlayerControls for non-pausing menus.
class WarehousePlayerInput final : public RE::PlayerInputHandler {
public:
    explicit WarehousePlayerInput(RE::PlayerControlsData& data) : RE::PlayerInputHandler(data) {}
    bool ShouldHandleEvent(const RE::InputEvent* event) override {
        const auto* button=event?event->As<RE::ButtonEvent>():nullptr;
        if (!button || IsWarehousePointerButton(*button) ||
            event->handled==RE::InputEvent::HANDLED_RESULT::kStop || IsConsoleTrigger(event)) return false;
        return (menu && menu->ShouldHandleEvent(event)) || releaseFence.ShouldHandleEvent(event);
    }
    void OnButtonEvent(const RE::ButtonEvent* event) override {
        if (menu && menu->ShouldHandleEvent(event)) menu->OnButtonEvent(event);
        else releaseFence.OnButtonEvent(event);
    }
};
void RegisterWarehousePlayerInput() {
    static RE::PlayerControls* registeredControls=nullptr;
    static std::optional<WarehousePlayerInput> handler;
    auto* controls=RE::PlayerControls::GetSingleton();
    if (!controls || registeredControls==controls) return;
    handler.emplace(controls->data);
    auto& handlers=controls->handlers;
    handlers.insert(handlers.begin(),std::addressof(*handler));
    registeredControls=controls;
    REX::INFO("APMU warehouse gameplay input gate registered");
}
class MenuFocusSink final:public RE::BSTEventSink<RE::MenuOpenCloseEvent>{
public:
    RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent& event,
        RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override {
        if(Core::kReadOnlyTargetProbe){
            const auto phase=std::format("menu-event:{}:{}",event.menuName.c_str(),event.opening?"open":"close");
            Core::MarkInteractionProbe(phase.c_str());
        }
        if (event.menuName == RE::BSFixedString(kName)) {
            PlayVoice(event.opening ? Voice::Open : Voice::Close);
            return RE::BSEventNotifyControl::kContinue;
        }
        if(!event.opening){
            const auto reopenEpoch=reopenAfterConsoleEpoch.load();
            if(reopenEpoch && event.menuName==RE::BSFixedString("Console"))
                consoleClosedEpoch.store(reopenEpoch);
            if(consoleClosedEpoch.load())QueueConsoleReopen(consoleClosedEpoch.load());
            return RE::BSEventNotifyControl::kContinue;
        }
        const std::string name=event.menuName.c_str();const auto epoch=g_epoch.load();
        if(name=="Console" && menu && Core::IsInteractionMenuOpen(epoch)){
            reopenAfterConsoleEpoch.store(epoch);
            consoleClosedEpoch.store(0);
            REX::INFO("APMU console opened from warehouse; restoration armed");
        }
        if(auto* tasks=F4SE::GetTaskInterface())tasks->AddUITask([name,epoch]{
            if(epoch!=g_epoch || !g_gameReady)return;
            auto* ui=RE::UI::GetSingleton();auto other=ui?ui->GetMenu(RE::BSFixedString(name.c_str())):nullptr;
            if((other && other->IsMenuDisplayEnabled() && !IsPassiveHudMenu(*other)) || name=="PauseMenu" || name=="Console" || name=="DialogueMenu"){
                if(menu && menu->OnStack())menu->YieldToOtherMenu(name.c_str());
                std::lock_guard lock(fenceMutex);releaseEpoch.reset();heldButtons.Clear();
            }
        });
        return RE::BSEventNotifyControl::kContinue;
    }
};
MenuFocusSink menuFocusSink;
void DirectHandler::Call(const Params& params) { if (menu && menu == owner_) owner_->Call(params); }
constexpr const char* kDeployMovie="AozoraDeployPulse";
// Written and sampled only on the UI thread. A second phase restarts the clock.
unsigned pulseSerial=0;
std::uint32_t pulseColor=0;
std::uint64_t pulseEpoch=0;
class DeployPulseMenu final : public RE::GameMenuBase {
public:
    DeployPulseMenu() {
        depthPriority=RE::UI_DEPTH_PRIORITY::kTerminal;
        inputContext=RE::UserEvents::INPUT_CONTEXT_ID::kNone;
        if (auto* manager=RE::BSScaleformManager::GetSingleton()) {
            bool loaded=manager->LoadMovie(*this,uiMovie,kDeployMovie,"root1.BGSCodeObj",
                Scaleform::GFx::Movie::ScaleModeType::kExactFit,0.0f);
            if (!loaded) loaded=manager->LoadMovieEx(*this,"Interface/AozoraDeployPulse.swf","root1.BGSCodeObj",
                Scaleform::GFx::Movie::ScaleModeType::kExactFit,0.0f);
            REX::INFO("APMU deployment overlay loaded={}",loaded);
        }
    }
    void AdvanceMovie(float dt,std::uint64_t time) override {
        FitToRenderBuffer();
        RE::IMenu::AdvanceMovie(dt,time);
        const auto now=std::chrono::steady_clock::now();
        if (serial_!=pulseSerial) {
            serial_=pulseSerial;
            started_=now;
            previous_=-1;
            closing_=false;
        }
        const auto elapsed=std::chrono::duration_cast<std::chrono::milliseconds>(now-started_).count();
        if (!g_gameReady || pulseEpoch!=g_epoch.load() || elapsed>=510 || !uiMovie) {
            if (!closing_) if (auto* queue=RE::UIMessageQueue::GetSingleton()) {
                queue->AddMessage(RE::BSFixedString(kDeployMovie),RE::UI_MESSAGE_TYPE::kHide);
                closing_=true;
            }
            return;
        }
        const int frame=static_cast<int>(elapsed/17);
        if(frame==previous_) return;
        Scaleform::GFx::Value args[2];
        args[0]=pulseColor;
        args[1]=frame;
        const bool shown=menuObj.IsObject() && menuObj.Invoke("ShowFrame",nullptr,args,2) ||
            uiMovie->Invoke("root1.ShowFrame",nullptr,args,2);
        if (!shown && frame==0) REX::WARN("APMU deployment overlay frame bridge unavailable");
        if(previous_==-1 && shown) REX::INFO("APMU deployment overlay started color={:06X}",pulseColor);
        if(shown) previous_=frame;
    }
private:
    void FitToRenderBuffer() {
        if (!uiMovie) return;
        Scaleform::GFx::Viewport viewport{};
        uiMovie->GetViewport(&viewport);
        if (viewport.bufferWidth<=0 || viewport.bufferHeight<=0) return;
        using Flag=Scaleform::Render::Viewport::Flag;
        if (!viewport.left && !viewport.top && viewport.width==viewport.bufferWidth &&
            viewport.height==viewport.bufferHeight && !viewport.flags.any(Flag::kUseScissorRect)) return;
        viewport.left=0;
        viewport.top=0;
        viewport.width=viewport.bufferWidth;
        viewport.height=viewport.bufferHeight;
        viewport.flags.reset(Flag::kUseScissorRect);
        uiMovie->SetViewport(viewport);
        REX::INFO("APMU overlay viewport fitted width={} height={}",viewport.width,viewport.height);
    }
    unsigned serial_=0;
    int previous_=-1;
    bool closing_=false;
    std::chrono::steady_clock::time_point started_{};
};
RE::IMenu* CreatePulse(const RE::UIMessage&) { return new DeployPulseMenu(); }
RE::IMenu* Create(const RE::UIMessage&) { return new PowerArmorMenu(); }
}
bool DeploymentSpaceCheck() {
    const auto ini=(GameRoot()/"Data/MCM/Settings/AozoraPowerArmorManager.ini").wstring();
    // Only an explicit opt-out may bypass the collision probes.
    wchar_t value[32]{};
    GetPrivateProfileStringW(L"General",L"bDeploymentSpaceCheck",L"1",value,32,ini.c_str());
    return std::wstring_view(value)!=L"0" && _wcsicmp(value,L"false")!=0;
}
void QueueTranslations() {
    if (auto* tasks=F4SE::GetTaskInterface()) tasks->AddUITask([] {
        EnsureTranslations();
        REX::INFO("APMU settings deploymentSpaceCheck={} nativeDeploy={} directReads={}",
            DeploymentSpaceCheck(),NativeDeploymentEnabled(),DirectPrimaryReadsEnabled());
    });
}
void RegisterMenu() {
    RegisterWarehousePlayerInput();
    if(!menuEventsRegistered)if(auto* ui=RE::UI::GetSingleton()){
        ui->RegisterSink<RE::MenuOpenCloseEvent>(&menuFocusSink);menuEventsRegistered=true;
    }
    if(!fenceRegistered)if(auto* controls=RE::MenuControls::GetSingleton()){
        controls->handlers.insert(controls->handlers.begin(),&releaseFence);fenceRegistered=true;
    }
    if (registered) return;
    if (auto* ui = RE::UI::GetSingleton()) { ui->RegisterMenu(kName, Create); ui->RegisterMenu(kDeployMovie, CreatePulse); registered = true; }
}
namespace {
using LauncherClock=std::chrono::steady_clock;
struct LauncherRequest {
    std::uint64_t epoch{};
    LauncherClock::time_point deadline{}, clearSince{};
    bool primary{};
};
LauncherRequest launcherRequest;
}
void ShowDeployPulse() {
    const auto theme=ReadThemeColor();
    const auto rgb=(static_cast<unsigned>(theme.r*255)<<16) |
        (static_cast<unsigned>(theme.g*255)<<8) | static_cast<unsigned>(theme.b*255);
    if (auto* tasks=F4SE::GetTaskInterface()) tasks->AddUITask([rgb,epoch=g_epoch.load()] {
        if (!g_gameReady || epoch!=g_epoch.load()) return;
        auto* queue=RE::UIMessageQueue::GetSingleton();
        if (!queue) return;
        pulseColor=rgb;
        pulseEpoch=epoch;
        ++pulseSerial;
        queue->AddMessage(RE::BSFixedString(kDeployMovie),RE::UI_MESSAGE_TYPE::kShow);
        REX::INFO("APMU deployment overlay queued color={:06X}",rgb);
    });
}
void QueueInventoryLauncher(bool primary) {
    const auto epoch=g_epoch.load();
    if (auto* tasks=F4SE::GetTaskInterface()) tasks->AddTask([epoch,primary] {
        if (g_gameReady && epoch==g_epoch && launcherRequest.deadline==LauncherClock::time_point{})
            launcherRequest={epoch,LauncherClock::now()+std::chrono::seconds(8),{},primary};
    });
}
bool DirectPrimaryReadsEnabled() {
    const auto settings=(GameRoot()/"Data/MCM/Settings/AozoraPowerArmorManager.ini").wstring();
    return GetPrivateProfileIntW(L"General",L"bDirectPrimaryAliasReads",1,settings.c_str())!=0;
}
bool NativeDeploymentEnabled() {
    const auto settings=(GameRoot()/"Data/MCM/Settings/AozoraPowerArmorManager.ini").wstring();
    return GetPrivateProfileIntW(L"General",L"bNativeWarehouseDeploy",1,settings.c_str())!=0;
}
static void SyncLauncherInventory(RE::PlayerCharacter* player,std::uint32_t consumed,bool all) {
    const auto settings=(GameRoot()/"Data/MCM/Settings/AozoraPowerArmorManager.ini").wstring();
    auto* data=RE::TESDataHandler::GetSingleton();
    if (!data) return;
    const std::pair<std::uint32_t,const wchar_t*> launchers[]{
        {0x807,L"bWarehouseLauncherEnabled"},{0x808,L"bPrimaryLauncherEnabled"}
    };
    for (const auto& [id,key]:launchers) {
        if (!all && consumed!=id) continue;
        auto* form=data->LookupForm(id,"AozoraPowerArmorManager.esp");
        auto* item=form?form->As<RE::TESBoundObject>():nullptr;
        if (!item) continue;
        const bool enabled=GetPrivateProfileIntW(L"General",key,1,settings.c_str())!=0;
        const auto count=player->GetInventoryObjectCount(item);
        if ((enabled && count==0) || (!enabled && count>0)) {
            Core::SyncLauncher(id,enabled,count,consumed==id);
        }
    }
}
void ServiceInventoryLaunchers() {
    static auto nextSync=LauncherClock::time_point{};
    static std::uint64_t syncEpoch=0;
    const auto now=LauncherClock::now();
    const auto epoch=g_epoch.load();
    if (syncEpoch!=epoch) { syncEpoch=epoch;nextSync=now+std::chrono::seconds(1); }
    if (launcherRequest.deadline!=LauncherClock::time_point{} &&
        (!g_gameReady || launcherRequest.epoch!=epoch || now>=launcherRequest.deadline)) launcherRequest={};
    const bool hasRequest=launcherRequest.deadline!=LauncherClock::time_point{};
    const bool syncDue=Core::UsesNativeAliasDispatch() && now>=nextSync;
    if (!g_gameReady || (!hasRequest && !syncDue)) return;
    // Background inventory checks may wait through a blocked menu. An explicit
    // launch still samples every tick to detect 200 ms of uninterrupted gameplay.
    if (syncDue) nextSync=now+std::chrono::milliseconds(1500);
    auto* ui=RE::UI::GetSingleton();
    auto* player=RE::PlayerCharacter::GetSingleton();
    auto* pipboy=RE::PipboyManager::GetSingleton();
    bool blocked=!ui || !player || !player->GetParentCell() || !player->inventoryList ||
        (pipboy && (pipboy->pipboyOpening || pipboy->pipboyClosing || pipboy->pipboyRaising));
    if (!blocked) {
        blocked=ui->GetMenuOpen(RE::BSFixedString("PipboyMenu")) || ui->GetMenuOpen(RE::BSFixedString(kName)) ||
            ui->freezeFramePause!=0 || ui->freezeFrameMenuBG!=0;
        blocked=blocked || !GameplayOpenBlockReason().empty();
    }
    if (blocked) { launcherRequest.clearSince={};return; }
    if (hasRequest) {
        if (launcherRequest.clearSince==LauncherClock::time_point{}) launcherRequest.clearSince=now;
        if (now-launcherRequest.clearSince<std::chrono::milliseconds(200)) return;
        const bool primary=launcherRequest.primary;
        launcherRequest={};
        // The menu itself blocks background checks. Refill on the clear gameplay
        // tick, before opening it, even if the next periodic pass is not due.
        if (Core::UsesNativeAliasDispatch()) {
            SyncLauncherInventory(player,primary?0x808u:0x807u,syncDue);
            nextSync=now+std::chrono::milliseconds(1500);
        }
        if (primary) Core::PrimaryHotkey(); else QueueToggle();
        return;
    }
    if (!syncDue) return;
    SyncLauncherInventory(player,0,true);
}
void QueueToggle() {
    Core::MarkInteractionProbe("hotkey-native-callback");
    if (!g_gameReady || togglePending.exchange(true)) return;
    const auto epoch = g_epoch.load();
    if (auto* tasks = F4SE::GetTaskInterface()) tasks->AddUITask([epoch] {
        Core::MarkInteractionProbe("hotkey-ui-task");
        struct ReleasePending { ~ReleasePending() { togglePending = false; } } releasePending;
        if (!g_gameReady || epoch != g_epoch) return;
        static auto lastToggle = std::chrono::steady_clock::time_point::min();
        const auto now = std::chrono::steady_clock::now();
        if (lastToggle != std::chrono::steady_clock::time_point::min() &&
            now - lastToggle < std::chrono::milliseconds(250)) return;
        lastToggle = now;
        RegisterMenu();
        auto* ui = RE::UI::GetSingleton();
        if (!ui) return;
        if (ui->GetMenuOpen(RE::BSFixedString(kName))) { CloseNow(); return; }
        if (ui->menuStack.empty()) return;
        // Permit only the normal gameplay HUD on the stack. No framework-specific checks.
        if (auto reason=GameplayOpenBlockReason(true); !reason.empty()) {
            REX::INFO("APMU open blocked reason={}",reason);return;
        }
        Core::CaptureForMenu([epoch] {
            if (auto* tasks = F4SE::GetTaskInterface()) tasks->AddUITask([epoch] {
                if (epoch != g_epoch || !g_gameReady) return;
                auto* ui = RE::UI::GetSingleton(); if (!ui) return;
                if (!GameplayOpenBlockReason(Core::ReadView().targetID!=0).empty()) return;
                if (auto* queue = RE::UIMessageQueue::GetSingleton())
                {
                    Core::MarkInteractionProbe("warehouse-show-queued");
                    queue->AddMessage(RE::BSFixedString(kName),RE::UI_MESSAGE_TYPE::kShow);
                }
            });
        });
    }); else togglePending = false;
}
void QueueClose() {
    const auto epoch = g_epoch.load();
    if (auto* tasks = F4SE::GetTaskInterface()) tasks->AddUITask([epoch] {
        if(epoch==g_epoch){
            {std::lock_guard lock(fenceMutex);if(!g_gameReady || (releaseEpoch && *releaseEpoch!=g_epoch)){
                releaseEpoch.reset();heldButtons.Clear();
            }}
            CloseNow();
        }
    });
}
void QueueRefresh() {
    if (refreshPending.exchange(true)) return;
    const auto epoch = g_epoch.load();
    if (auto* tasks = F4SE::GetTaskInterface()) tasks->AddUITask([epoch] {
        refreshPending = false;
        if (epoch == g_epoch && menu && menu->OnStack()) menu->PushSnapshot();
    }); else refreshPending = false;
}
void QueueMarkerRefresh() {
    if (markerRefreshPending.exchange(true)) return;
    const auto epoch=g_epoch.load();
    if (auto* tasks=F4SE::GetTaskInterface()) tasks->AddUITask([epoch] {
        markerRefreshPending=false;
        if (epoch==g_epoch && menu && menu->OnStack()) menu->PushTargetMarker(Core::ReadView());
    }); else markerRefreshPending=false;
}

std::string LocalizeHUDMessage(const std::string& message) {
    static constexpr std::pair<std::string_view,std::string_view> keys[]{
        {"Deployment is still processing.","$APMU_DEPLOYMENT_STILL_PROCESSING"},
        {"Deploying power armor...","$APMU_DEPLOYING_ARMOR"},
        {"Recalling power armor...","$APMU_RECALLING_ARMOR"},
        {"Power armor operation in progress. Please wait.","$APMU_POWER_ARMOR_OPERATION_IN_PROGRESS"},
        {"Deployment did not complete. Armor is still stored.","$APMU_DEPLOYMENT_STILL_STORED"},
        {"Primary bay unbound.","$APMU_PRIMARY_UNBOUND"},
        {"Duplicate identities or invalid states found. Warehouse protected.","$APMU_PROTECTED_DUPLICATE_ID"},
        {"No power armor captured","$APMU_NO_POWER_ARMOR_CAPTURED"},
        {"Transfer failed. Original state restored.","$APMU_TRANSFER_FAILED_RESTORED"},
        {"Operation canceled. Original bay safely restored.","$APMU_OPERATION_CANCELED_RESTORED"},
        {"Empty Bay","$APMU_EMPTY_BAY_LABEL"},
        {"Primary Power Armor","$APMU_PRIMARY_POWER_ARMOR"},
        {"Combat Reserve","$APMU_COMBAT_RESERVE"},
        {"Collection","$APMU_COLLECTION"},
        {"Mission Reserve","$APMU_MISSION_RESERVE"},
        {"Empty","$APMU_EMPTY"},
        {"Stored","$APMU_STORED"},
        {"Deploy the primary armor before unbinding.","$APMU_DEPLOY_THE_PRIMARY_ARMOR_BEFORE_UNBINDING"},
        {"Bay renamed. Names are saved with your game.","$APMU_BAY_RENAMED_NAMES_ARE_SAVED_WITH_YOUR_GAME"},
        {"Invalid bay number.","$APMU_INVALID_BAY_NUMBER"},
        {"Bay 01 has a reserved primary armor name.","$APMU_BAY_01_HAS_A_RESERVED_PRIMARY_ARMOR_NAME"},
        {"Use 1-48 valid characters, not only spaces or control characters.","$APMU_USE_1_48_VALID_CHARACTERS_NOT_ONLY_SPACES_OR_CONTROL_CHARACTERS"},
        {"Save data is protected. Changes are blocked.","$APMU_SAVE_DATA_IS_PROTECTED_CHANGES_ARE_BLOCKED"},
        {"No captured target. Close the menu, aim at power armor, then reopen.","$APMU_NO_CAPTURED_TARGET_CLOSE_THE_MENU_AIM_AT_POWER_ARMOR_THEN_REOPEN"},
        {"Target is not a valid power armor frame.","$APMU_TARGET_IS_NOT_A_VALID_POWER_ARMOR_FRAME"},
        {"Target is out of range or in a different space.","$APMU_TARGET_IS_OUT_OF_RANGE_OR_IN_A_DIFFERENT_SPACE"},
        {"Armor is occupied or being entered. Movement is blocked.","$APMU_ARMOR_IS_OCCUPIED_OR_BEING_ENTERED_MOVEMENT_IS_BLOCKED"},
        {"Armor must be unowned or owned by the player.","$APMU_ARMOR_MUST_BE_UNOWNED_OR_OWNED_BY_THE_PLAYER"},
        {"Armor operations are blocked during combat.","$APMU_ARMOR_OPERATIONS_ARE_BLOCKED_DURING_COMBAT"},
        {"Bay occupied. No overwrite allowed. Deploy and unbind primary armor first.","$APMU_BAY_OCCUPIED_NO_OVERWRITE_ALLOWED_DEPLOY_AND_UNBIND_PRIMARY_ARMOR_FIRST"},
        {"This armor is already assigned to another bay.","$APMU_THIS_ARMOR_IS_ALREADY_ASSIGNED_TO_ANOTHER_BAY"},
        {"No primary armor is bound to bay 01.","$APMU_NO_PRIMARY_ARMOR_IS_BOUND_TO_BAY_01"},
        {"An operation or recovery is in progress. Please wait.","$APMU_AN_OPERATION_OR_RECOVERY_IS_IN_PROGRESS_PLEASE_WAIT"},
        {"Confirmation expired: save, target, or bay state changed.","$APMU_CONFIRMATION_EXPIRED_SAVE_TARGET_OR_BAY_STATE_CHANGED"},
        {"Checking saved references. Operations are temporarily blocked.","$APMU_CHECKING_SAVED_REFERENCES_OPERATIONS_ARE_TEMPORARILY_BLOCKED"},
        {"Alias bind/release was not verified. Records retained.","$APMU_ALIAS_BIND_RELEASE_WAS_NOT_VERIFIED_RECORDS_RETAINED"},
        {"Recorded reference not found. Bay protected.","$APMU_RECORDED_REFERENCE_NOT_FOUND_BAY_PROTECTED"},
        {"FormID mapping failed. Old-ID lookup and overwrite blocked.","$APMU_FORMID_MAPPING_FAILED_OLD_ID_LOOKUP_AND_OVERWRITE_BLOCKED"},
        {"No safe landing found. Try a clear, level area.","$APMU_LANDING_UNAVAILABLE"},
        {"Deployment position is invalid. Wait for the area to finish loading.","$APMU_LANDING_INVALID"},
        {"Armor reached the destination but its model did not load. Check the bay.","$APMU_MODEL_MISSING"},
        {"Power armor movement failed.","$APMU_NO_SAFE_DEPLOYMENT_POSITION_OR_REFERENCE_MOVEMENT_FAILED"},
        {"Armor enable state was not verified.","$APMU_ARMOR_ENABLE_STATE_WAS_NOT_VERIFIED"},
        {"Verification timed out. Original-state recovery is required.","$APMU_VERIFICATION_TIMED_OUT_ORIGINAL_STATE_RECOVERY_IS_REQUIRED"},
        {"Rollback failed. Reference and journal protected. Recovery may be retried.","$APMU_ROLLBACK_FAILED_REFERENCE_AND_JOURNAL_PROTECTED_RECOVERY_MAY_BE_RETRIED"},
        {"Warehouse records are corrupt. Changes blocked.","$APMU_WAREHOUSE_RECORDS_ARE_CORRUPT_CHANGES_BLOCKED"},
        {"Unsupported save-record version.","$APMU_UNSUPPORTED_SAVE_RECORD_VERSION"},
        {"Invalid operation for this state. Deploy stored primary armor first.","$APMU_INVALID_OPERATION_FOR_THIS_STATE_DEPLOY_STORED_PRIMARY_ARMOR_FIRST"},
        {"Alias identity conflict. Automatic takeover and overwrite blocked.","$APMU_ALIAS_IDENTITY_CONFLICT_AUTOMATIC_TAKEOVER_AND_OVERWRITE_BLOCKED"},
        {"Unfinished operation needs recovery. Records retained.","$APMU_UNFINISHED_OPERATION_NEEDS_RECOVERY_RECORDS_RETAINED"},
        {"Alias controller unavailable. Check the ESP and PEX files.","$APMU_ALIAS_CONTROLLER_UNAVAILABLE_CHECK_THE_ESP_AND_PEX_FILES"},
        {"Operation canceled.","$APMU_OPERATION_CANCELED"},
        {"Another menu has focus. Return to gameplay before using the primary hotkey.","$APMU_ANOTHER_MENU_HAS_FOCUS_RETURN_TO_GAMEPLAY_BEFORE_USING_THE_PRIMARY_HOTKEY"},
        {"Legacy PowerArmorMgr DLL detected. Concurrent armor controllers are blocked.","$APMU_LEGACY_POWERARMORMGR_DLL_DETECTED_CONCURRENT_ARMOR_CONTROLLERS_ARE_BLOCKED"},
        {"Unknown operation error. Records protected.","$APMU_UNKNOWN_OPERATION_ERROR_RECORDS_PROTECTED"},
        {"Armor operation verified and complete.","$APMU_ARMOR_OPERATION_VERIFIED_AND_COMPLETE"},
        {"Operation complete.","$APMU_OPERATION_COMPLETE"},
        {"Original position and state restored and verified.","$APMU_ORIGINAL_POSITION_AND_STATE_RESTORED_AND_VERIFIED"},
        {"Deployed armor is unavailable. Wait for the exit animation and try again.","$APMU_DEPLOYED_ARMOR_IS_UNAVAILABLE_WAIT_FOR_THE_EXIT_ANIMATION_AND_TRY_AGAIN"},
        {"Selected armor is no longer visible or in range.","$APMU_SELECTED_ARMOR_IS_NO_LONGER_VISIBLE_OR_IN_RANGE"},
        {"Reference, alias and expected visibility verified. Protection released.","$APMU_REFERENCE_ALIAS_AND_EXPECTED_VISIBILITY_VERIFIED_PROTECTION_RELEASED"},
        {"Another menu is blocking target search.","$APMU_ANOTHER_MENU_IS_BLOCKING_TARGET_SEARCH"},
        {"A warehouse operation is still running.","$APMU_A_WAREHOUSE_OPERATION_IS_STILL_RUNNING"},
        {"Player or current cell is unavailable.","$APMU_PLAYER_OR_CURRENT_CELL_IS_UNAVAILABLE"},
        {"The active camera is unavailable.","$APMU_THE_ACTIVE_CAMERA_IS_UNAVAILABLE"},
        {"Nearby furniture was found but no references matched the power armor frame record.","$APMU_NEARBY_FURNITURE_WAS_FOUND_BUT_NO_REFERENCES_MATCHED_THE_POWER_ARMOR_FRAME_RECORD"},
        {"No power armor frame records were found in loaded references.","$APMU_NO_POWER_ARMOR_FRAME_RECORDS_WERE_FOUND_IN_LOADED_REFERENCES"},
        {"Nearby frames have no loaded 3D model.","$APMU_NEARBY_FRAMES_HAVE_NO_LOADED_3D_MODEL"},
        {"Nearby frames are blocked from the camera.","$APMU_NEARBY_FRAMES_ARE_BLOCKED_FROM_THE_CAMERA"},
        {"Nearby frames were outside the camera view or search range.","$APMU_NEARBY_FRAMES_WERE_OUTSIDE_THE_CAMERA_VIEW_OR_SEARCH_RANGE"},
        {"High-risk state lacks original-position evidence. Protection retained. Check logs.","$APMU_HIGH_RISK_STATE_LACKS_ORIGINAL_POSITION_EVIDENCE_PROTECTION_RETAINED_CHECK_LOGS"},
        {"Recheck queued. Waiting for all aliases. Abnormal records stay protected.","$APMU_RECHECK_QUEUED_WAITING_FOR_ALL_ALIASES_ABNORMAL_RECORDS_STAY_PROTECTED"},
        {"All 50 aliases checked. Existing abnormal records remain protected.","$APMU_ALL_50_ALIASES_CHECKED_EXISTING_ABNORMAL_RECORDS_REMAIN_PROTECTED"},
    };
    for(const auto& [english,key]:keys) {
        if(message!=english)continue;
        const auto table=displayTable.load();
        if (table) {
            const auto it=table->find(key);
            if (it!=table->end()) return it->second;
        }
        break;
    }
    return message;
}
void PlayDeployStart() {
    const auto file=GameRoot()/L"Data/Sound/FX/PowerArmorMgr/DeployStart.wav";
    ::PlaySoundW(file.c_str(),nullptr,SND_FILENAME | SND_ASYNC | SND_NODEFAULT);
}
static LegacyVoice ReadLegacyVoice(const wchar_t* file) {
    return {GetPrivateProfileIntW(L"General", L"iVoicePack", 1, file),
        GetPrivateProfileIntW(L"General", L"bMuteWarehouseVoice", 0, file) != 0};
}

void UpgradeVoiceSettings() {
    const auto file = (GameRoot() / "Data/MCM/Settings/AozoraPowerArmorManager.ini").wstring();
    const auto old = ReadLegacyVoice(file.c_str());
    // Seed only non-default values. Never overwrite a choice made in the new MCM.
    const auto seed = [&](const wchar_t* key, unsigned value) {
        wchar_t existing[32]{};
        if (GetPrivateProfileStringW(L"General", key, L"", existing, 32, file.c_str())) return;
        if (!WritePrivateProfileStringW(L"General", key, std::to_wstring(value).c_str(), file.c_str()))
            REX::WARN("APMU voice settings migration failed error={}", GetLastError());
    };
    if (!old.Enabled()) seed(L"bUseVoice", 0);
    if (old.Index()) seed(L"iVoicePackIndex", old.Index());
    if (GetPrivateProfileIntW(L"General", L"iVoiceInterval", 2, file.c_str()) == 0)
        seed(L"bReduceVoiceRepeats", 0);
}

void PlayVoice(Voice event) {
    static std::mutex mutex;
    static std::vector<char> playing;
    const std::scoped_lock lock(mutex);
    const auto root = GameRoot();
    const auto settings = (root / "Data/MCM/Settings/AozoraPowerArmorManager.ini").wstring();
    const auto old = ReadLegacyVoice(settings.c_str());
    if (!GetPrivateProfileIntW(L"General", L"bUseVoice", old.Enabled(), settings.c_str())) return;
    const auto pack = GetPrivateProfileIntW(L"General", L"iVoicePackIndex", static_cast<int>(old.Index()), settings.c_str());
    constexpr std::array voices{L"en_female", L"en_male", L"chs_female", L"chs_male"};
    if (pack >= voices.size()) return;

    constexpr std::array names{L"ui_open.wav", L"ui_close.wav", L"ui_store.wav",
        L"ui_deploy.wav", L"primary_summon.wav", L"primary_recall.wav"};
    constexpr std::array switches{L"bVoiceOpen", L"bVoiceClose", L"bVoiceStore",
        L"bVoiceDeploy", L"bVoiceSummonPrimary", L"bVoiceRecallPrimary"};
    static_assert(names.size() == switches.size());
    const auto index = static_cast<std::size_t>(event);
    const bool enabled = GetPrivateProfileIntW(L"General", switches[index], 1, settings.c_str()) != 0;
    const bool reduce = GetPrivateProfileIntW(L"General", L"bReduceVoiceRepeats", 1, settings.c_str()) != 0;
    static VoicePolicy policy;
    if (!policy.Allow(std::chrono::steady_clock::now(), g_epoch.load(), event, enabled, reduce)) return;
    const auto name = names[index];
    const auto file = root / "Data/Sound/FX/PowerArmorMgr/Voice" / voices[pack] / name;
    std::ifstream input(file, std::ios::binary | std::ios::ate);
    const auto size = input ? input.tellg() : std::streampos{-1};
    if (size < 44 || size > 1024 * 1024) {
        REX::WARN("APMU voice asset unavailable event={} pack={}", static_cast<int>(event), pack);
        return;
    }
    std::vector<char> clip(static_cast<std::size_t>(size));
    input.seekg(0);
    if (!input.read(clip.data(), static_cast<std::streamsize>(clip.size()))) return;
    // WinMM retains the WAV buffer for async playback.
    if (!::PlaySoundW(nullptr, nullptr, 0)) return;
    playing = std::move(clip);
    const bool started = ::PlaySoundW(reinterpret_cast<LPCWSTR>(playing.data()), nullptr,
        SND_MEMORY | SND_ASYNC | SND_NODEFAULT) != FALSE;
    REX::INFO("APMU voice event={} pack={} started={}", static_cast<int>(event), pack, started);
}
}
