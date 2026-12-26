#include "F4SE/F4SE.h"
#include "RE/Fallout.h"
#include "PowerArmorPersistence/Store.h"
#include "PowerArmorUIBridge/Menu.h"
#include "PowerArmorCore/Runtime.h"
#include "PowerArmorCore/Landing.h"
#include "RE/B/BSScript_Internal_VirtualMachine.h"
#include "RE/B/BSScriptUtil.h"
#include <chrono>
#include <cmath>
#include <mutex>
#include <vector>
#include "RE/B/bhkPickData.h"
#include <bit>
#include <filesystem>
#include <spdlog/sinks/basic_file_sink.h>
#include <spdlog/spdlog.h>
#include <Windows.h>
#undef ERROR

namespace {
constexpr std::initializer_list<REL::Version> kSupportedRuntimes{
    F4SE::RUNTIME_1_10_162, F4SE::RUNTIME_1_10_163, F4SE::RUNTIME_1_10_980, F4SE::RUNTIME_1_10_984, F4SE::RUNTIME_1_11_137, F4SE::RUNTIME_1_11_159, F4SE::RUNTIME_1_11_169, F4SE::RUNTIME_1_11_191, F4SE::RUNTIME_1_11_221, F4SE::RUNTIME_1_11_240
};
}

extern "C" __declspec(dllexport) F4SE::PluginVersionData F4SEPlugin_Version = []() noexcept {
    F4SE::PluginVersionData value{};
    value.PluginVersion({1, 0, 5, 0}); value.PluginName("AozoraPowerArmorManager");
    value.AuthorName("Aozora"); value.UsesAddressLibrary(true); value.UsesAddressLibraryNG(true);
    value.UsesSigScanning(false); value.IsLayoutDependent(true); value.IsLayoutDependentNG(true);
    value.HasNoStructUse(false);
    // Metadata only; these runtimes have not been tested in the game.
    value.CompatibleVersions(kSupportedRuntimes);
    return value;
}();

namespace {
void AddMO2Log() {
    try {
        std::array<wchar_t, 32768> path{};
        const auto length=GetModuleFileNameW(nullptr,path.data(),static_cast<DWORD>(path.size()));
        if (!length || length>=path.size()) return;
        const auto log=std::filesystem::path(path.data()).parent_path()/"Data/F4SE/Plugins/AozoraPowerArmorManager.log";
        spdlog::default_logger()->sinks().push_back(std::make_shared<spdlog::sinks::basic_file_sink_mt>(log.string(),true));
        spdlog::flush_on(spdlog::level::info);
        REX::INFO("APMU MO2 log mirror enabled");
    } catch (const std::exception& error) {
        REX::WARN("APMU MO2 log mirror unavailable: {}",error.what());
    }
}
bool PrototypeFrameAllowed(std::monostate,RE::TESObjectREFR* ref) {
    const auto* base=ref?ref->GetObjectReference():nullptr;
    return base && base->As<RE::TESFurniture>() && (base->formFlags & 0x02000000)!=0 && !ref->IsDeleted();
}
std::mutex prototypeLandingMutex;
std::uint32_t prototypeLandingTicket=0;
std::uint64_t prototypeLandingEpoch=0;
std::vector<float> prototypeLandingResult;

std::vector<float> FindPrototypeLanding(bool reposition=false,bool checkSpace=true) {
    auto* player=RE::PlayerCharacter::GetSingleton();
    auto* cell=player?player->GetParentCell():nullptr;
    if (!cell) return {0.0f};
    const auto p=player->GetPosition();
    const float yaw=player->data.angle.z;
    auto cast=[cell](RE::NiPoint3 start,RE::NiPoint3 end, float& fraction) {
        RE::bhkPickData pick;
        pick.SetStartEnd(start,end);
        static_cast<void>(cell->Pick(pick));
        if (!pick.HasHit()) return false;
        fraction=pick.GetHitFraction();
        return true;
    };
    Aozora::PA::Core::LandingStats stats;
    const auto world=cell->IsExterior() && cell->worldSpace?cell->worldSpace->GetFormID():0u;
    auto result=Aozora::PA::Core::SearchLanding(p,yaw,reposition,cast,checkSpace,&stats,!cell->IsExterior());
    if (stats.bodyOnly)
        REX::INFO("APMU indoor relaxed landing cell={:08X} path={} floor={} support={} height={} edge={} wall={}",
            cell->GetFormID(),stats.path,stats.ground,stats.support,stats.headroom,stats.edge,stats.span);
    if (result.size()==7) {
        REX::INFO("APMU landing checked checkSpace={} world={:08X} cell={:08X} reposition={} yawRad={} target=({},{},{})",checkSpace,world,cell->GetFormID(),reposition,yaw,result[1],result[2],result[3]);
    } else REX::WARN("APMU landing blocked reposition={} cell={:08X} world={:08X} player=({},{},{}) path={} ground={} support={} headroom={} edge={} span={}",
        reposition,cell->GetFormID(),world,p.x,p.y,p.z,stats.path,stats.ground,stats.support,stats.headroom,stats.edge,stats.span);
    return result;
}

int RequestPrototypeLanding(std::monostate) {
    auto* tasks=F4SE::GetTaskInterface();
    if (!tasks || !Aozora::PA::g_gameReady) return 0;
    std::lock_guard lock(prototypeLandingMutex);
    if (++prototypeLandingTicket>0x7fffffffu) prototypeLandingTicket=1;
    const auto ticket=prototypeLandingTicket;
    const auto epoch=Aozora::PA::g_epoch.load();
    prototypeLandingEpoch=epoch;
    prototypeLandingResult.clear();
    tasks->AddTask([ticket,epoch] {
        if (epoch!=Aozora::PA::g_epoch || !Aozora::PA::g_gameReady) return;
        auto result=FindPrototypeLanding();
        std::lock_guard lock(prototypeLandingMutex);
        if (ticket==prototypeLandingTicket && epoch==Aozora::PA::g_epoch)
            prototypeLandingResult=std::move(result);
    });
    return static_cast<int>(ticket);
}

std::vector<float> ReadPrototypeLanding(std::monostate,int ticket) {
    std::lock_guard lock(prototypeLandingMutex);
    if (static_cast<std::uint32_t>(ticket)!=prototypeLandingTicket ||
        prototypeLandingEpoch!=Aozora::PA::g_epoch || !Aozora::PA::g_gameReady) return {0.0f};
    return prototypeLandingResult;
}

void PrototypeLog(std::monostate,RE::BSFixedString message) {
    REX::INFO("APMU prototype: {}",message.c_str());
}
void RequestToggleMenu(std::monostate) { Aozora::PA::UI::QueueToggle(); }
void RequestCloseMenu(std::monostate) { Aozora::PA::UI::QueueClose(); }
void RequestInventoryLauncher(std::monostate,bool primary) { Aozora::PA::UI::QueueInventoryLauncher(primary); }
void RequestPrimary(std::monostate) { Aozora::PA::Core::PrimaryHotkey(); }
bool ControllerPulse(std::monostate,RE::TESQuest* quest) { return Aozora::PA::Core::Pulse(quest); }
int GetAliasRequest(std::monostate,RE::TESQuest* quest,int epoch) { return Aozora::PA::Core::AliasRequest(quest,epoch); }
int GetAliasKind(std::monostate,int token) { return Aozora::PA::Core::AliasKind(token); }
int GetAliasSlot(std::monostate,int token) { return Aozora::PA::Core::AliasSlot(token); }
int GetAliasEpoch(std::monostate,int token) { return Aozora::PA::Core::AliasEpoch(token); }
bool IsAliasCurrent(std::monostate,int token,int epoch,bool beginMove) { return Aozora::PA::Core::AliasCurrent(token,epoch,beginMove); }
int GetAliasTargetID(std::monostate,int token,int epoch) {
    // Scalar transport avoids the failing TESObjectREFR* -> Papyrus object return.
    // AliasTarget still validates token/epoch and retains the exact original pin.
    auto* target=Aozora::PA::Core::AliasTarget(token,epoch);
    const auto id=target?target->GetFormID():0;
    REX::INFO("APMU alias target transport token={} epoch={} formID={:08X}",token,epoch,id);
    return std::bit_cast<std::int32_t>(id);
}
void ReportAlias(std::monostate,RE::TESQuest* quest,int token,int epoch,int slot,RE::TESObjectREFR* ref,bool exists) {
    Aozora::PA::Core::AliasReply(quest,token,epoch,slot,ref,exists);
}
void FinishAliasScan(std::monostate,RE::TESQuest* quest,int token,int epoch) {
    Aozora::PA::Core::ScanFinished(quest,token,epoch);
}
bool UsesPapyrusTimer(std::monostate) { return !Aozora::PA::Core::UsesNativeAliasDispatch(); }
void BootstrapController() {
    Aozora::PA::UI::QueueTranslations();
    Aozora::PA::Core::StartController();
}
bool RegisterPapyrus(RE::BSScript::IVirtualMachine* vm) {
    if (!vm) return false;
    vm->BindNativeMethod("AozoraPowerArmorNative", "PrototypeFrameAllowed", PrototypeFrameAllowed);
    vm->BindNativeMethod("AozoraPowerArmorNative", "RequestPrototypeLanding", RequestPrototypeLanding);
    vm->BindNativeMethod("AozoraPowerArmorNative", "ReadPrototypeLanding", ReadPrototypeLanding);
    vm->BindNativeMethod("AozoraPowerArmorNative", "WarehouseMoveDestination", +[](std::monostate,int token,int epoch) { return Aozora::PA::Core::WarehouseMoveDestination(token,epoch); });
    vm->BindNativeMethod("AozoraPowerArmorNative", "PrototypeLog", PrototypeLog);
    vm->BindNativeMethod("AozoraPowerArmorNative", "RequestToggleMenu", RequestToggleMenu);
    vm->BindNativeMethod("AozoraPowerArmorNative", "RequestCloseMenu", RequestCloseMenu);
    vm->BindNativeMethod("AozoraPowerArmorNative", "RequestInventoryLauncher", RequestInventoryLauncher);
    vm->BindNativeMethod("AozoraPowerArmorNative", "RequestPrimary", RequestPrimary);
    vm->BindNativeMethod("AozoraPowerArmorNative", "TakeOGLightning", +[](std::monostate) { return Aozora::PA::Core::TakeOGLightning(); });
    vm->BindNativeMethod("AozoraPowerArmorNative", "UsesPapyrusTimer", UsesPapyrusTimer);
    vm->BindNativeMethod("AozoraPowerArmorNative", "ControllerPulse", ControllerPulse);
    vm->BindNativeMethod("AozoraPowerArmorNative", "GetAliasRequest", GetAliasRequest);
    vm->BindNativeMethod("AozoraPowerArmorNative", "GetAliasKind", GetAliasKind);
    vm->BindNativeMethod("AozoraPowerArmorNative", "GetAliasSlot", GetAliasSlot);
    vm->BindNativeMethod("AozoraPowerArmorNative", "GetAliasEpoch", GetAliasEpoch);
    vm->BindNativeMethod("AozoraPowerArmorNative", "IsAliasCurrent", IsAliasCurrent);
    vm->BindNativeMethod("AozoraPowerArmorNative", "GetAliasTargetID", GetAliasTargetID);
    vm->BindNativeMethod("AozoraPowerArmorNative", "ReportWarehouseMove", +[](std::monostate,RE::TESQuest* quest,int token,int epoch,int slot,RE::TESObjectREFR* ref,bool exists,int result) { Aozora::PA::Core::AliasReply(quest,token,epoch,slot,ref,exists,result); });
    vm->BindNativeMethod("AozoraPowerArmorNative", "ReportAlias", ReportAlias);
    vm->BindNativeMethod("AozoraPowerArmorNative", "FinishAliasScan", FinishAliasScan);
    return true;
}
void Message(F4SE::MessagingInterface::Message* message) {
    if (!message) return;
    switch (message->type) {
    case F4SE::MessagingInterface::kGameDataReady:
        if (message->data) { Aozora::PA::UI::RegisterMenu(); Aozora::PA::UI::QueueTranslations(); } break;
    case F4SE::MessagingInterface::kPreLoadGame:
        Aozora::PA::g_gameReady = false;
        ++Aozora::PA::g_epoch;
        if (message->data && message->dataLen && message->dataLen <= 4096) {
            const auto* file=static_cast<const char*>(message->data);
            std::size_t length=0;while(length<message->dataLen && file[length])++length;
            Aozora::PA::RememberLoadFile(std::string_view(file,length));
        }
        Aozora::PA::UI::QueueClose(); break;
    case F4SE::MessagingInterface::kNewGame:
        Aozora::PA::ResetForNewGame();
        Aozora::PA::g_gameReady = true; BootstrapController(); break;
    case F4SE::MessagingInterface::kPostLoadGame:
        // F4SE sends a boolean success value in data (not a pointer to bool).
        Aozora::PA::g_gameReady = reinterpret_cast<std::uintptr_t>(message->data) != 0;
        if (Aozora::PA::g_gameReady) BootstrapController(); break;
    default: break;
    }
}
}
std::vector<float> Aozora::PA::Core::FindWarehouseLanding(bool reposition,bool checkSpace) { return FindPrototypeLanding(reposition,checkSpace); }

// The SDK convenience wrapper logs missing optional plugins as errors.
static decltype(F4SE::Impl::F4SEInterface::GetPluginInfo) queryLegacy{};
bool Aozora::PA::Core::LegacyPluginPresent() {
    return GetModuleHandleW(L"PowerArmorMgr.dll") || (queryLegacy && queryLegacy("PowerArmorMgr"));
}

F4SE_PLUGIN_LOAD(const F4SE::LoadInterface* intfc) {
    F4SE::Init(intfc, {.log = true, .hook = false});
    AddMO2Log();
    if (intfc->F4SEVersion()>=REL::Version{0,6,22,0})
        queryLegacy=reinterpret_cast<const F4SE::Impl::F4SEInterface*>(intfc)->GetPluginInfo;
    auto* papyrus = F4SE::GetPapyrusInterface();
    auto* messaging = F4SE::GetMessagingInterface();
    if (!papyrus || !messaging || !F4SE::GetSerializationInterface() || !F4SE::GetTaskInterface()) return false;
    if (!papyrus->Register(RegisterPapyrus) || !messaging->RegisterListener(Message)) return false;
    // The OG and newer task interfaces both report version 2.
    const bool usePermanentTasks=intfc->F4SEVersion()>=REL::Version{0,7,1,0};
    Aozora::PA::g_epoch = static_cast<std::uint32_t>(std::chrono::steady_clock::now().time_since_epoch().count()) & 0x7fffffff;
    Aozora::PA::UI::UpgradeVoiceSettings();
    Aozora::PA::RegisterPersistence();
    const bool experimentalOGDispatch=intfc->RuntimeVersion()==F4SE::RUNTIME_1_10_163;
    Aozora::PA::Core::Initialize(usePermanentTasks,experimentalOGDispatch);
    REX::INFO("APMU alias dispatch mode={}",Aozora::PA::Core::UsesNativeAliasDispatch()?"native":"timer");
    REX::INFO("APMU startup complete scheduler={}",usePermanentTasks?"permanent":"OG queued");
    return true;
}
extern "C" __declspec(dllexport) bool F4SEPlugin_Query(const F4SE::QueryInterface* intfc, F4SE::PluginInfo* info) {
    if (!intfc || !info || intfc->IsEditor()) return false;
    info->infoVersion = F4SE::PluginInfo::kVersion;
    info->name = "AozoraPowerArmorManager"; info->version = F4SEPlugin_Version.pluginVersion;
    const auto version = intfc->RuntimeVersion();
    for(const auto& supported:kSupportedRuntimes)if(version==supported)return true;
    return false;
}



