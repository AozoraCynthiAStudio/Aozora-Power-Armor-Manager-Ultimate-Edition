#pragma once
#include "Repository.h"
#include "InteractionPolicy.h"
#include "RE/Fallout.h"
#include <functional>
#include <vector>

namespace Aozora::PA::Core {
struct TargetCandidate { std::uint32_t id; std::string name; float meters; };
struct View {
    Repository data;
    bool ready{false}, busy{false}, deploymentSlow{false};
    std::uint32_t cancelDeploymentRequest{0};
    std::uint32_t epoch{0}, session{0}, targetID{0}, resultSerial{0}, detailSlot{1};
    Error resultCode{Error::None};
    std::string targetName, targetReason, probeSummary, message, blockedReason;
    std::vector<std::string> inventory;
    bool inventoryAvailable{false};
    std::vector<TargetCandidate> candidates;
    std::uint32_t targetScan{0}, manualTarget{0}, focusTarget{0};
    bool markerVisible{false};
    float markerX{0}, markerY{0};
    float markerDistance{0};
    std::string targetScanMessage;
};
View ReadView();
void SyncLauncher(std::uint32_t id,bool enabled,int count,bool onUse);
void StartController();
void Initialize(bool usePermanentTasks,bool experimentalOGDispatch);
bool UsesNativeAliasDispatch();
bool UsesNativeDispatch();
std::vector<int> TakeOGLightning();
void CaptureForMenu(std::function<void()> continuation);
void Request(Action action, std::uint32_t slot, std::uint32_t revision,
    std::uint32_t epoch, std::uint32_t session);
void CancelDeployment(std::uint32_t request,std::uint32_t epoch);
void Select(std::uint32_t slot);
void ScanVisibleTargets(std::uint64_t epoch);
void FocusVisibleTarget(std::uint64_t epoch, std::uint32_t scan, std::uint32_t id);
void FinishVisibleTarget(std::uint64_t epoch, std::uint32_t scan, std::uint32_t id);
void PrimaryHotkey();
bool Pulse(RE::TESQuest* quest);
int AliasRequest(RE::TESQuest* quest,int dispatchEpoch);
int AliasKind(int request);
int AliasSlot(int request);
int AliasEpoch(int request);
bool AliasCurrent(int request, int epoch,bool beginMove);
RE::TESObjectREFR* AliasTarget(int request, int epoch);
void AliasReply(RE::TESQuest* quest, int request, int epoch, int slot, RE::TESObjectREFR* ref, bool aliasExists,int moveResult=-1);
std::vector<float> FindWarehouseLanding(bool reposition,bool checkSpace);
bool LegacyPluginPresent();
std::vector<float> WarehouseMoveDestination(int token,int epoch);
void ScanFinished(RE::TESQuest* quest, int request, int epoch);
}
