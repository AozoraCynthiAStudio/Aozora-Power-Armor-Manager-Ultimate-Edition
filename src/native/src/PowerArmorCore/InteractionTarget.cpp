#include "InteractionTarget.h"
#include "InteractionPolicy.h"
#include "ProbeCadence.h"
#include "PowerArmorPersistence/Store.h"
#include "RE/Q/QuickContainerStateEvent.h"
#include "RE/M/MultiActivateUseRolloverEvent.h"
#include "RE/M/MultiActivateRolloverMode.h"
#include <mutex>
#include <atomic>
#include <array>
#include <cstring>
#include "RE/P/PlayerActivatePickRefEvent.h"
#include "RE/RTTI.h"
#include <cstddef>
#include <vector>
#include <algorithm>

namespace Aozora::PA::Core {
namespace {
template<class Event> using Request=RE::BSTValueRequestEvent<Event>;
template<class Event> using Source=RE::BSTGlobalEvent::EventSource<Request<Event>>;
using Kill=RE::BSTGlobalEvent::KillSDMEvent;
using KillSink=RE::BSTEventSink<Kill>;

// Read-only ABI adapter for the private sink list in this SDK's BSTEventSource.
// Every global source registers its KillSDM base here (BSTEvent.h constructor).
// No fixed executable address, vtable offset or guessed crosshair handle offset.
struct KillSourceLayout {
    RE::BSSpinLock lock;
    RE::BSTArray<KillSink*> sinks,pendingRegisters,pendingUnregisters;
    std::int8_t notifying;
};
static_assert(sizeof(KillSourceLayout)==sizeof(RE::BSTEventSource<Kill>));
static_assert(offsetof(KillSourceLayout,sinks)==0x08);
static_assert(offsetof(KillSourceLayout,pendingRegisters)==0x20);
static_assert(offsetof(KillSourceLayout,pendingUnregisters)==0x38);
static_assert(offsetof(KillSourceLayout,notifying)==0x50);

std::vector<KillSink*> RegistrySnapshot(){
    auto* global=RE::BSTGlobalEvent::GetSingleton();if(!global)return {};
    auto& list=*reinterpret_cast<KillSourceLayout*>(&global->eventSourceSDMKiller);
    std::vector<KillSink*> snapshot;
    const RE::BSAutoLock guard{list.lock};
    if(list.sinks.size()>4096 || list.pendingRegisters.size()>4096 || list.pendingUnregisters.size()>4096){
        REX::ERROR("APMU probe: global registry bounds invalid");return {};
    }
    snapshot.assign(list.sinks.begin(),list.sinks.end());
    snapshot.insert(snapshot.end(),list.pendingRegisters.begin(),list.pendingRegisters.end());
    snapshot.erase(std::remove_if(snapshot.begin(),snapshot.end(),[&](auto* sink){
        return std::find(list.pendingUnregisters.begin(),list.pendingUnregisters.end(),sink)!=list.pendingUnregisters.end();
    }),snapshot.end());
    return snapshot;
}
template<class Event>
Source<Event>* FindSource(const std::vector<KillSink*>& snapshot,REL::ID targetType){
    REL::Relocation<void*> from{RE::RTTI::BSTEventSink_BSTGlobalEvent__KillSDMEvent_};
    REL::Relocation<void*> to{targetType};Source<Event>* found=nullptr;
    for(auto* sink:snapshot){
        if(!sink)continue;
        auto* source=static_cast<Source<Event>*>(RE::RTDynamicCast(sink,0,from.get(),to.get(),false));
        if(!source)continue;
        if(found && found!=source)return nullptr;
        found=source;
    }
    return found;
}
struct HandleData {
    std::uint32_t raw{0},id{0},base{0},flags{0};
    std::string type{"NONE"};
    RE::NiPointer<RE::TESObjectREFR> pin;
};
HandleData Inspect(RE::ObjectRefHandle handle){
    HandleData data;data.raw=handle.get_handle();
    if(!data.raw)return data;
    data.pin=handle.get();if(!data.pin)return data;
    data.id=data.pin->GetFormID();
    auto* base=data.pin->GetObjectReference();
    if(base){data.base=base->GetFormID();data.flags=base->formFlags;data.type=base->GetFormTypeString();}
    return data;
}
class ActivationReply final:public RE::BSTValueEventSink<RE::PlayerActivatePickRefEvent>{
public:
    RE::BSEventNotifyControl ProcessEvent(const RE::PlayerActivatePickRefEvent& event,
        RE::BSTEventSource<RE::PlayerActivatePickRefEvent>*) override{
        ++count;valid=event.optionalValue.has_value();
        handle=valid?event.optionalValue.value():RE::ObjectRefHandle{};
        // Log representation separately: inactive optional payload is diagnostic
        // evidence only and is never interpreted as a selectable handle.
        static_assert(sizeof(event)==8);std::memcpy(packet.data(),&event,packet.size());
        return RE::BSEventNotifyControl::kContinue;
    }
    std::uint32_t count{0};bool valid{false};RE::ObjectRefHandle handle;
    std::array<unsigned char,8> packet{};
};
class ContainerReply final:public RE::BSTValueEventSink<RE::QuickContainerStateEvent>{
public:
    RE::BSEventNotifyControl ProcessEvent(const RE::QuickContainerStateEvent& event,
        RE::BSTEventSource<RE::QuickContainerStateEvent>*) override{
        ++count;valid=event.optionalValue.has_value();container={};inventory={};
        mode=0;buttonA=false;buttonX=false;activated=false;
        if(valid){const auto& data=event.optionalValue.value();
            container=data.containerRef;inventory=data.inventoryRef;
            mode=data.mode.underlying();buttonA=data.buttonAEnabled;buttonX=data.buttonXEnabled;
            activated=data.containerActivated;
        }
        return RE::BSEventNotifyControl::kContinue;
    }
    std::uint32_t count{0};bool valid{false},buttonA{false},buttonX{false},activated{false};
    RE::ObjectRefHandle container,inventory;std::int32_t mode{0};
};
class ModeReply final:public RE::BSTValueEventSink<RE::MultiActivateUseRolloverEvent>{
public:
    RE::BSEventNotifyControl ProcessEvent(const RE::MultiActivateUseRolloverEvent& event,
        RE::BSTEventSource<RE::MultiActivateUseRolloverEvent>*) override{
        ++count;valid=event.optionalValue.has_value();
        mode=valid?static_cast<std::int32_t>(event.optionalValue.value()):-1;
        return RE::BSEventNotifyControl::kContinue;
    }
    std::uint32_t count{0};bool valid{false};std::int32_t mode{-1};
};
struct Sample {
    bool activationSource{false},containerSource{false},modeSource{false};
    ActivationReply activation;ContainerReply container;ModeReply mode;
    HandleData activeRef,containerRef,inventoryRef;
    std::uint32_t uiModeBefore{0},uiModeAfter{0},freezePause{0},freezeBackground{0};
};
// Never copied to a slot, journal or co-save. Sampling retains pins only for
// this local invocation; the published summary contains numbers/text only.
void SampleCurrent(Sample& sample){
    if(auto* ui=RE::UI::GetSingleton())sample.uiModeBefore=ui->menuMode;
    auto registry=RegistrySnapshot();
    auto* activation=FindSource<RE::PlayerActivatePickRefEvent>(registry,
        RE::RTTI::BSTGlobalEvent__EventSource_BSTValueRequestEvent_PlayerActivatePickRefEvent__);
    auto* container=FindSource<RE::QuickContainerStateEvent>(registry,
        RE::RTTI::BSTGlobalEvent__EventSource_BSTValueRequestEvent_QuickContainerStateEvent__);
    auto* mode=FindSource<RE::MultiActivateUseRolloverEvent>(registry,
        RE::RTTI::BSTGlobalEvent__EventSource_BSTValueRequestEvent_MultiActivateUseRolloverEvent__);
    sample.activationSource=activation!=nullptr;sample.containerSource=container!=nullptr;sample.modeSource=mode!=nullptr;
    if(activation){const Request<RE::PlayerActivatePickRefEvent> request{sample.activation};activation->Notify(request);}
    if(container){const Request<RE::QuickContainerStateEvent> request{sample.container};container->Notify(request);}
    if(mode){const Request<RE::MultiActivateUseRolloverEvent> request{sample.mode};mode->Notify(request);}
    sample.activeRef=Inspect(sample.activation.handle);
    sample.containerRef=Inspect(sample.container.container);sample.inventoryRef=Inspect(sample.container.inventory);
    if(auto* ui=RE::UI::GetSingleton()){
        sample.uiModeAfter=ui->menuMode;sample.freezePause=ui->freezeFramePause;
        sample.freezeBackground=ui->freezeFrameMenuBG;
    }
}
std::mutex runMutex,summaryMutex;
std::string summary="Read-only target probe: waiting for gameplay samples";
std::atomic_bool warehouseOpen{false};
std::atomic<std::uint64_t> warehouseEpoch{0};
std::atomic<std::uint64_t> sequence{0};
std::atomic_bool targetLocked{false};
std::uint64_t sampleEpoch=~std::uint64_t{0};ProbeCadence cadence;
bool WarehouseOpen(std::uint64_t epoch){return warehouseOpen.load() && warehouseEpoch.load()==epoch;}
std::string Signature(const Sample& s,std::uint64_t epoch){
    auto signature=std::format("{}:{}:{}:{}:{}:{}:{}:{}:{}:{}:{}:{}:{}:{}:{}:{}:{}:{}:{}:{}:{}:{}:{}:{}:{}",
        s.activationSource,s.activation.count,s.activation.valid,s.activeRef.raw,s.activeRef.id,
        s.containerSource,s.container.count,s.container.valid,s.containerRef.raw,s.containerRef.id,
        s.inventoryRef.raw,s.inventoryRef.id,s.modeSource,s.mode.count,s.mode.valid,s.mode.mode,
        s.container.mode,s.container.buttonA,s.container.buttonX,s.container.activated,WarehouseOpen(epoch),
        s.activeRef.base,s.activeRef.flags,s.containerRef.base,s.inventoryRef.base);
    // Ignore optional trailing padding when detecting packet changes.
    signature+=std::format("/{:02X}{:02X}{:02X}{:02X}{:02X}/{}/{}/{}/{}",s.activation.packet[0],s.activation.packet[1],
        s.activation.packet[2],s.activation.packet[3],s.activation.packet[4],s.uiModeBefore,s.uiModeAfter,s.freezePause,s.freezeBackground);
    return signature;
}
void Publish(const Sample& s){
    const auto text=std::format("A {:08X}->{:08X} | C {:08X} I {:08X} | mode {}",
        s.activeRef.raw,s.activeRef.id,s.containerRef.id,s.inventoryRef.id,s.mode.mode);
    std::lock_guard lock(summaryMutex);
    summary=text;
}
RE::NiPointer<RE::TESObjectREFR> SelectCurrentTarget(const Sample& sample, std::string& reason,
    TargetChannel* selectedChannel=nullptr){
    const auto activationStatus=ClassifyInteraction(sample.activationSource,sample.activation.count,
        sample.activation.valid,sample.activeRef.raw,sample.activeRef.id);
    const auto containerStatus=ClassifyInteraction(sample.containerSource,sample.container.count,
        sample.container.valid,sample.containerRef.raw,sample.containerRef.id);
    auto* base=sample.containerRef.pin?sample.containerRef.pin->GetObjectReference():nullptr;
    const bool frame=base && base->As<RE::TESFurniture>() && (base->formFlags & 0x02000000)!=0 &&
        !sample.containerRef.pin->IsDeleted();
    const bool blocked=sample.uiModeBefore || sample.uiModeAfter || sample.freezePause || sample.freezeBackground;
    const auto channel=SelectTargetChannel(activationStatus,sample.activeRef.id,containerStatus,
        sample.containerRef.id,sample.inventoryRef.id,frame,sample.container.activated,blocked);
    if(selectedChannel)*selectedChannel=channel;
    switch(channel){
    case TargetChannel::Container:
        reason="Current quick-container power armor target";return sample.containerRef.pin;
    case TargetChannel::Activation:
        reason="Current engine activation target";return sample.activeRef.pin;
    case TargetChannel::Conflict:
        reason="Interaction targets conflict or have ambiguous/unresolved handles";return {};
    case TargetChannel::InvalidContainer:
        reason="Container is not an idle power armor frame with matching inventory identity";return {};
    case TargetChannel::None:
        reason=blocked?"Target capture blocked by another menu":"No current engine activation or power armor container target";return {};
    }
    reason="Unknown interaction selection state";return {};
}
void LogSample(const Sample& s,const char* phase,std::uint64_t epoch){
    const auto serial=++sequence;
    REX::INFO("APMU probe sample={} phase={} epoch={} warehouseOpen={} sources(A,C,M)={},{},{} uiModeBefore={} uiModeAfter={} freezePause={} freezeBackground={}",
        serial,phase,epoch,WarehouseOpen(epoch),s.activationSource,s.containerSource,s.modeSource,
        s.uiModeBefore,s.uiModeAfter,s.freezePause,s.freezeBackground);
    const auto status=ClassifyInteraction(s.activationSource,s.activation.count,s.activation.valid,s.activeRef.raw,s.activeRef.id);
    REX::INFO("APMU probe activation sample={} replies={} optional={} raw={:08X} resolved={:08X} base={:08X} type={} flags={:08X} status={} packet={:02X}:{:02X}:{:02X}:{:02X}:{:02X}:{:02X}:{:02X}:{:02X}",
        serial,s.activation.count,s.activation.valid,s.activeRef.raw,s.activeRef.id,s.activeRef.base,s.activeRef.type,
        s.activeRef.flags,static_cast<unsigned>(status),s.activation.packet[0],s.activation.packet[1],s.activation.packet[2],
        s.activation.packet[3],s.activation.packet[4],s.activation.packet[5],s.activation.packet[6],s.activation.packet[7]);
    REX::INFO("APMU probe container sample={} replies={} optional={} containerRaw={:08X} containerRef={:08X} containerBase={:08X} containerType={} containerFlags={:08X} inventoryRaw={:08X} inventoryRef={:08X} inventoryBase={:08X} inventoryType={} inventoryFlags={:08X} mode={} buttonA={} buttonX={} activated={}",
        serial,s.container.count,s.container.valid,s.containerRef.raw,s.containerRef.id,s.containerRef.base,s.containerRef.type,
        s.containerRef.flags,s.inventoryRef.raw,s.inventoryRef.id,s.inventoryRef.base,s.inventoryRef.type,s.inventoryRef.flags,
        s.container.mode,s.container.buttonA,s.container.buttonX,s.container.activated);
    REX::INFO("APMU probe rollover sample={} replies={} optional={} mode={}",serial,s.mode.count,s.mode.valid,s.mode.mode);
}
}
void MarkInteractionProbe(const char* phase){
    const auto epoch=g_epoch.load();
    REX::INFO("APMU probe marker={} epoch={} warehouseOpen={}",phase,epoch,WarehouseOpen(epoch));
}
void SetInteractionProbeMenu(bool open){
    warehouseEpoch=g_epoch.load();
    warehouseOpen=open;
    if(!open)targetLocked=false;
    MarkInteractionProbe(open?"warehouse-added":"warehouse-removed");
}
bool IsInteractionMenuOpen(std::uint64_t epoch){return WarehouseOpen(epoch);}
bool IsInteractionTargetLocked(){return targetLocked.load();}
void SetInteractionTargetLocked(bool locked){targetLocked=locked;}
std::string ReadInteractionProbeSummary(){std::lock_guard lock(summaryMutex);return summary;}
bool TickInteractionProbe(std::uint64_t epoch,RE::NiPointer<RE::TESObjectREFR>& target,std::string& reason){
    if(targetLocked.load())return false;
    if(!kReadOnlyTargetProbe && !WarehouseOpen(epoch))return false;
    std::unique_lock lock(runMutex,std::try_to_lock);if(!lock.owns_lock())return false;
    if(sampleEpoch!=epoch){sampleEpoch=epoch;cadence={};}
    const auto now=ProbeCadence::Clock::now();if(!cadence.SampleDue(now))return false;
    Sample sample;SampleCurrent(sample);
    if(epoch!=g_epoch || !g_gameReady)return false;
    Publish(sample);
    target=SelectCurrentTarget(sample,reason);
    if(cadence.ReportDue(now,Signature(sample,epoch))){
        LogSample(sample,WarehouseOpen(epoch)?"menu-aim-sample":"gameplay-sample",epoch);
        TargetChannel channel=TargetChannel::None;
        static_cast<void>(SelectCurrentTarget(sample,reason,&channel));
        REX::INFO("APMU aim sample target={:08X} channel={} reason={}",target?target->GetFormID():0,
            static_cast<unsigned>(channel),reason);
    }
    return true;
}
RE::NiPointer<RE::TESObjectREFR> ReadInteractionTarget(std::string& reason){
    const auto epoch=g_epoch.load();
    std::lock_guard lock(runMutex);Sample sample;SampleCurrent(sample);
    if(epoch!=g_epoch || !g_gameReady){reason="Load changed during target probe";return {};}
    Publish(sample);LogSample(sample,"before-capture",epoch);
    const auto status=ClassifyInteraction(sample.activationSource,sample.activation.count,sample.activation.valid,
        sample.activeRef.raw,sample.activeRef.id);
    REX::INFO("APMU interaction query source={} replies={} optional={} raw={:08X} current={:08X} status={}",
        sample.activationSource,sample.activation.count,sample.activation.valid,sample.activeRef.raw,
        sample.activeRef.id,static_cast<unsigned>(status));
    const auto target=SelectCurrentTarget(sample,reason);
    if (!target) {
        if(sampleEpoch!=epoch){sampleEpoch=epoch;cadence={};}
        cadence.CaptureMiss();
    }
    REX::INFO("APMU target selection current={:08X} reason={}",target?target->GetFormID():0,reason);
    return target;
}
}
