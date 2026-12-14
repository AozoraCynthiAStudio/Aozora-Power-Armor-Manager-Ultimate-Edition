#pragma once
#include "Repository.h"

namespace Aozora::PA::Core {
inline constexpr int kDeployProbe=8;
enum class RetryCheck { Ready, Identity, Warehouse, Occupied, Ownership, Invalid,
    CellChanged, PoseChanged, TooFar, NoLanding, UnsafeLanding };
inline const char* RetryReason(RetryCheck reason) {
    switch (reason) {
    case RetryCheck::Ready: return "ready";
    case RetryCheck::Identity: return "identity";
    case RetryCheck::Warehouse: return "warehouse";
    case RetryCheck::Occupied: return "occupied";
    case RetryCheck::Ownership: return "ownership";
    case RetryCheck::CellChanged: return "cell-changed";
    case RetryCheck::PoseChanged: return "pose-changed";
    case RetryCheck::TooFar: return "player-distance";
    case RetryCheck::NoLanding: return "no-landing";
    case RetryCheck::UnsafeLanding: return "unsafe-landing";
    default: return "invalid-reference";
    }
}
inline bool CanResample(RetryCheck r) {
    return r==RetryCheck::PoseChanged || r==RetryCheck::TooFar || r==RetryCheck::NoLanding;
}
inline bool CanConfirmHidden(RetryCheck r) {
    return r==RetryCheck::TooFar || r==RetryCheck::NoLanding;
}
inline bool MatchesHiddenTransaction(const Slot& slot,std::uint32_t request,std::uint32_t epoch,
    std::uint32_t frameID,bool sameAlias) {
    const auto& j=slot.journal;
    return sameAlias && request && frameID && slot.frameID==frameID && slot.identityResolved &&
        slot.state==SlotState::Stored && j.before==SlotState::Stored && j.action==Action::Deploy &&
        j.phase==Phase::Verifying && j.request==request && j.epoch==epoch;
}
inline bool DirectReadEligible(bool enabled, std::uint32_t slot, int kind,
    bool nativeRequested, bool nativeStarted, bool arrived) {
    if (!enabled || slot!=1 || !nativeRequested) return false;
    return (kind==kDeployProbe && !nativeStarted && !arrived) ||
        (kind==2 && nativeStarted && arrived);
}
inline bool EarlyPlacementCandidate(bool og163,const Pose& actual,const Pose& goal) {
    return og163 && goal.worldID && actual.worldID==goal.worldID &&
        actual.cellID && goal.cellID && actual.cellID!=goal.cellID && !actual.disabled;
}
inline bool CanBeginNativeDeploy(const Slot& slot, std::uint32_t request, std::uint32_t epoch,
    std::uint32_t frameID, std::uint32_t aliasID, const Pose& target, bool free, bool nearPlayer)
{
    const auto& j=slot.journal;
    return request && j.request==request && j.epoch==epoch && j.action==Action::Deploy &&
        j.phase==Phase::Mutating && j.before==SlotState::Stored && slot.state==SlotState::Stored &&
        slot.identityResolved && frameID && frameID==slot.frameID && aliasID==frameID &&
        target.resolved && !target.disabled && ValidPose(target) && free && nearPlayer;
}

// Exterior references can use the persistent cell. The two *landing* cells
// must nevertheless agree: this retry must never follow the player elsewhere.
inline bool CanReposition(const Pose& first, const Pose& hidden, const Pose& next)
{
    return first.resolved && hidden.resolved && next.resolved &&
        ValidPose(first) && ValidPose(hidden) && ValidPose(next) &&
        !first.disabled && hidden.disabled && !next.disabled &&
        first.worldID==hidden.worldID && first.worldID==next.worldID &&
        first.cellID==next.cellID && (first.worldID || first.cellID==hidden.cellID);
}

// The caller owns the transaction. Never fall through to another movement path.
template<class Operations>
bool RunNativeDeploy(Operations& ops)
{
    if (!ops.Disable() || !ops.Transfer()) return false;
    ops.Position();
    ops.Rotate();
    ops.Enable();
    // OG 1.10.163 can fault in QueueReference when forced to reload here.
    // Tick verifies the engine-created 3D before any commit.
    return true;
}
}
