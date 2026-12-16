#include "Repository.h"
#include <unordered_set>
#include <cmath>
#include <limits>

namespace Aozora::PA {
Repository::Repository() {
    for (auto& slot : slots) slot.name = "Empty Bay";
    slots[0].name = "Primary Power Armor";
    slots[1].name = "Combat Reserve";
    slots[2].name = "Collection";
    slots[3].name = "Mission Reserve";
}

bool ValidName(std::string_view name) {
    if (name.empty() || name.size() > kNameBytes) return false;
    std::size_t count = 0;
    bool visible = false;
    for (std::size_t i = 0; i < name.size();) {
        const auto first = static_cast<unsigned char>(name[i++]);
        std::uint32_t cp = first;
        std::size_t tail = 0;
        std::uint32_t minimum = 0;
        if (first < 0x80) {
            if (first < 0x20 || first == 0x7f) return false;
        } else if (first >= 0xc2 && first <= 0xdf) { tail = 1; cp &= 0x1f; minimum = 0x80; }
        else if (first >= 0xe0 && first <= 0xef) { tail = 2; cp &= 0x0f; minimum = 0x800; }
        else if (first >= 0xf0 && first <= 0xf4) { tail = 3; cp &= 7; minimum = 0x10000; }
        else return false;
        if (tail > name.size() - i) return false;
        for (std::size_t j = 0; j < tail; ++j) {
            const auto next = static_cast<unsigned char>(name[i++]);
            if ((next & 0xc0) != 0x80) return false;
            cp = (cp << 6) | (next & 0x3f);
        }
        if (cp < minimum || cp > 0x10ffff || (cp >= 0xd800 && cp <= 0xdfff) ||
            (cp >= 0x80 && cp <= 0x9f)) return false;
        visible |= cp != 0x20 && cp != 0x3000;
        if (++count > kNameCharacters) return false;
    }
    return visible;
}

Error Repository::Rename(std::uint32_t slot, std::string_view name) {
    if (protectedData) return Error::Protected;
    if (slot < 1 || slot > kSlotCount) return Error::InvalidSlot;
    if (slot == 1) return Error::ReservedName;
    if (slots[slot - 1].journal.phase != Phase::None) return Error::Busy;
    if (!ValidName(name)) return Error::InvalidName;
    slots[slot - 1].name = name;
    ++slots[slot - 1].revision;
    return Error::None;
}

void Repository::Protect(std::string reason) {
    protectedData = true;
    protectionReason = std::move(reason);
}

static bool ValidOrigin(Action action,const Pose& pose) {
    Pose detached{};
    detached.resolved=false;
    return ValidPose(pose) || (action==Action::Recall && pose==detached);
}
bool ValidRepository(const Repository& data) {
    std::unordered_set<std::uint32_t> ids;
    if (data.slots[0].name != "Primary Power Armor") return false;
    std::size_t transactions = 0;
    for (std::size_t i = 0; i < data.slots.size(); ++i) {
        const auto& slot = data.slots[i];
        if (!ValidName(slot.name) || static_cast<std::uint32_t>(slot.state) > 3 ||
            static_cast<std::uint32_t>(slot.expected) > 2 || !slot.revision ||
            static_cast<std::uint32_t>(slot.error) > static_cast<std::uint32_t>(Error::LegacyControllerActive)) return false;
        if (slot.state == SlotState::Empty && slot.journal.phase == Phase::None &&
            (slot.frameID || !slot.identityResolved || slot.expected != SlotState::Empty)) return false;
        if ((slot.state == SlotState::Stored || slot.state == SlotState::PrimaryDeployed) &&
            (!slot.frameID || !slot.identityResolved)) return false;
        if (slot.state == SlotState::PrimaryDeployed && i != 0) return false;
        if (slot.journal.phase == Phase::None && slot.state != SlotState::Abnormal && slot.state != slot.expected) return false;
        if (slot.expected == SlotState::PrimaryDeployed && i != 0) return false;
        const auto& job = slot.journal;
        if (static_cast<std::uint32_t>(job.action) > 6 || static_cast<std::uint32_t>(job.phase) > 6 ||
            static_cast<std::uint32_t>(job.before) > 2) return false;
        if (job.phase != Phase::None) {
            if ((slot.state!=SlotState::Abnormal && ++transactions > 1) || job.action == Action::None || !job.request || !slot.frameID ||
                !ValidOrigin(job.action,job.original)) return false;
            if ((job.action == Action::Store || job.action == Action::BindPrimary) && job.before != SlotState::Empty) return false;
            if (job.action == Action::Deploy && job.before != SlotState::Stored) return false;
            if ((job.action == Action::Recall || job.action == Action::UnbindPrimary) &&
                (i != 0 || job.before != SlotState::PrimaryDeployed)) return false;
        } else if (job.action != Action::None) return false;
        if (slot.frameID && !ids.insert(slot.frameID).second &&
            !(data.protectedData && slot.state == SlotState::Abnormal)) return false;
    }
    return true;
}
const char* StateText(SlotState state) {
    switch (state) {
    case SlotState::Empty: return "Empty";
    case SlotState::Stored: return "Stored";
    case SlotState::PrimaryDeployed: return "Primary Deployed";
    default: return "Abnormal: Protected";
    }
}
const char* ErrorText(Error error) {
    switch (error) {
    case Error::None: return "Bay renamed. Names are saved with your game.";
    case Error::InvalidSlot: return "Invalid bay number.";
    case Error::ReservedName: return "Bay 01 has a reserved primary armor name.";
    case Error::InvalidName: return "Use 1-48 valid characters, not only spaces or control characters.";
    case Error::Protected: return "Save data is protected. Changes are blocked.";
    case Error::NoTarget: return "No captured target. Close the menu, aim at power armor, then reopen.";
    case Error::NotPowerArmor: return "Target is not a valid power armor frame.";
    case Error::OutOfRange: return "Target is out of range or in a different space.";
    case Error::Occupied: return "Armor is occupied or being entered. Movement is blocked.";
    case Error::OwnershipDenied: return "Armor must be unowned or owned by the player.";
    case Error::InCombat: return "Armor operations are blocked during combat.";
    case Error::SlotOccupied: return "Bay occupied. No overwrite allowed. Deploy and unbind primary armor first.";
    case Error::DuplicateIdentity: return "This armor is already assigned to another bay.";
    case Error::NotBound: return "No primary armor is bound to bay 01.";
    case Error::Busy: return "An operation or recovery is in progress. Please wait.";
    case Error::StaleRequest: return "Confirmation expired: save, target, or bay state changed.";
    case Error::PersistenceNotReady: return "Checking saved references. Operations are temporarily blocked.";
    case Error::AliasBindFailed: return "Alias bind/release was not verified. Records retained.";
    case Error::ReferenceMissing: return "Recorded reference not found. Bay protected.";
    case Error::FormMappingFailed: return "FormID mapping failed. Old-ID lookup and overwrite blocked.";
    case Error::MoveFailed: return "Power armor movement failed.";
    case Error::EnableFailed: return "Armor enable state was not verified.";
    case Error::VerificationTimeout: return "Verification timed out. Original-state recovery is required.";
    case Error::RollbackFailed: return "Rollback failed. Reference and journal protected. Recovery may be retried.";
    case Error::CorruptRecord: return "Warehouse records are corrupt. Changes blocked.";
    case Error::UnsupportedVersion: return "Unsupported save-record version.";
    case Error::InvalidState: return "Invalid operation for this state. Deploy stored primary armor first.";
    case Error::AliasMismatch: return "Alias identity conflict. Automatic takeover and overwrite blocked.";
    case Error::RecoveryRequired: return "Unfinished operation needs recovery. Records retained.";
    case Error::ControllerMissing: return "Alias controller unavailable. Check the ESP and PEX files.";
    case Error::Cancelled: return "Operation canceled.";
    case Error::MenuBlocked: return "Another menu has focus. Return to gameplay before using the primary hotkey.";
    case Error::LegacyControllerActive: return "Legacy PowerArmorMgr DLL detected. Concurrent armor controllers are blocked.";
    default: return "Unknown operation error. Records protected.";
    }
}
bool ValidPose(const Pose& pose) {
    for (const auto value : pose.position) if (!std::isfinite(value) || std::abs(value) > 1.0e8f) return false;
    for (const auto value : pose.angle) if (!std::isfinite(value) || std::abs(value) > 100.0f) return false;
    return pose.cellID != 0;
}
Error Begin(Repository& data, std::uint32_t number, Action action, std::uint32_t revision,
    std::uint32_t frameID, std::uint32_t request, std::uint32_t epoch, const Pose& pose) {
    if (data.protectedData) return Error::Protected;
    if (!number || number > kSlotCount) return Error::InvalidSlot;
    auto& slot = data.slots[number - 1];
    if (slot.revision != revision) return Error::StaleRequest;
    for (const auto& entry : data.slots) if (entry.journal.phase != Phase::None && (&entry==&slot || entry.state!=SlotState::Abnormal)) return Error::Busy;
    if (slot.state == SlotState::Abnormal) return slot.error == Error::None ? Error::RecoveryRequired : slot.error;
    if (!frameID || !request || !ValidOrigin(action,pose)) return Error::ReferenceMissing;
    if (action == Action::Store || action == Action::BindPrimary) {
        if (slot.state != SlotState::Empty || slot.frameID) return Error::SlotOccupied;
        if (action == Action::BindPrimary && number != 1) return Error::InvalidSlot;
        for (const auto& entry : data.slots) if (entry.frameID == frameID) return Error::DuplicateIdentity;
    } else if (action == Action::Deploy || action == Action::Recall || action == Action::UnbindPrimary) {
        if (slot.frameID != frameID || !slot.identityResolved) return Error::ReferenceMissing;
        if (action == Action::Deploy && slot.state != SlotState::Stored) return Error::InvalidState;
        if (action != Action::Deploy && (number != 1 || slot.state != SlotState::PrimaryDeployed)) return Error::InvalidState;
    } else return Error::InvalidState;
    slot.journal = {action, Phase::Binding, slot.state, request, epoch, pose};
    slot.frameID = frameID; slot.identityResolved = true; slot.error = Error::None;
    ++slot.revision;
    return Error::None;
}
Error Commit(Repository& data, std::uint32_t number, std::uint32_t request, bool worldVerified, bool aliasVerified) {
    if (!number || number > kSlotCount) return Error::InvalidSlot;
    auto& slot = data.slots[number - 1];
    if (slot.journal.phase == Phase::None || slot.journal.request != request) return Error::StaleRequest;
    if (!worldVerified || !aliasVerified) return Error::RecoveryRequired;
    const auto action = slot.journal.action;
    const auto phase = slot.journal.phase;
    if ((action == Action::Store || action == Action::Recall || (action == Action::Deploy && number == 1)) && phase != Phase::Verifying)
        return Error::InvalidState;
    if ((action == Action::UnbindPrimary || (action == Action::Deploy && number != 1)) && phase != Phase::Releasing)
        return Error::InvalidState;
    if (action == Action::BindPrimary && phase != Phase::Mutating) return Error::InvalidState;
    if (action == Action::Store || action == Action::Recall) slot.state = SlotState::Stored;
    else if (action == Action::BindPrimary || (action == Action::Deploy && number == 1)) slot.state = SlotState::PrimaryDeployed;
    else if (action == Action::Deploy || action == Action::UnbindPrimary) {
        slot.state = SlotState::Empty; slot.frameID = 0; slot.identityResolved = true;
    } else return Error::InvalidState;
    slot.expected = slot.state; slot.error = Error::None; slot.journal = {}; ++slot.revision;
    return Error::None;
}
void Abnormal(Slot& slot, Error error) { slot.state = SlotState::Abnormal; slot.error = error; ++slot.revision; }
void CompleteRollback(Slot& slot) {
    const auto before = slot.journal.before;
    slot.state = before; slot.expected = before;
    if (before == SlotState::Empty) { slot.frameID = 0; slot.identityResolved = true; }
    slot.journal = {}; ++slot.revision;
}
bool CanCancelUnchanged(const Slot& slot, bool worldMayHaveChanged, bool originalVerified,
    bool aliasExists, std::uint32_t aliasID) {
    return !worldMayHaveChanged && originalVerified && aliasExists &&
        slot.state != SlotState::Abnormal &&
        (slot.journal.phase==Phase::Binding || slot.journal.phase==Phase::Mutating ||
            (slot.journal.phase==Phase::Releasing && slot.journal.action==Action::UnbindPrimary)) &&
        (slot.journal.before==SlotState::Empty ? aliasID==0 : aliasID==slot.frameID);
}
Error ConfirmReconciled(Slot& slot, std::uint32_t number, std::uint32_t aliasID,
    bool exists, bool disabled, bool confirmed, bool deployedEvidence) {
    if (!confirmed || slot.state!=SlotState::Abnormal || slot.journal.phase!=Phase::None)
        return Error::RecoveryRequired;
    // No original pose is available without a journal. Never guess recovery of a
    // conflict, failed rollback or unexpected world state from visibility alone.
    const bool deployedRepair=deployedEvidence && number==1 && slot.expected==SlotState::PrimaryDeployed &&
        slot.error==Error::InvalidState;
    if (!deployedRepair && slot.error!=Error::ReferenceMissing && slot.error!=Error::ControllerMissing &&
        slot.error!=Error::AliasBindFailed) return Error::RecoveryRequired;
    if (!slot.identityResolved) return Error::FormMappingFailed;
    if (!slot.frameID || !exists) return Error::ReferenceMissing;
    if (aliasID!=slot.frameID) {
        if(aliasID)Abnormal(slot,Error::AliasMismatch); // a proven conflict becomes sticky
        return Error::AliasMismatch;
    }
    if (slot.expected!=SlotState::Stored && !(number==1 && slot.expected==SlotState::PrimaryDeployed))
        return Error::InvalidState;
    if (disabled!=(slot.expected==SlotState::Stored)) return Error::InvalidState;
    slot.state=slot.expected; slot.error=Error::None; ++slot.revision; return Error::None;
}
void Reconcile(Slot& slot, std::uint32_t number, std::uint32_t aliasID, bool exists, bool disabled) {
    // Ordinary scans cannot erase the original diagnosis or release protection.
    if (slot.state==SlotState::Abnormal) return;
    if (!slot.frameID && slot.state == SlotState::Empty && !aliasID) return;
    if (!slot.frameID && aliasID) {
        slot.frameID = aliasID; slot.identityResolved = true;
        Abnormal(slot, Error::AliasMismatch); return;
    }
    if (!slot.identityResolved) { Abnormal(slot, Error::FormMappingFailed); return; }
    if (!exists) { Abnormal(slot, Error::ReferenceMissing); return; }
    if (slot.journal.phase != Phase::None) { Abnormal(slot, Error::RecoveryRequired); return; }
    if (aliasID != slot.frameID) { Abnormal(slot, Error::AliasMismatch); return; }
    // A disabled deployed frame can be part of the game's enter/exit sequence.
    // Its visibility gates operations separately from the identity reconciliation above.
    if (number == 1 && slot.expected == SlotState::PrimaryDeployed && disabled) return;
    if (slot.expected == SlotState::Stored && disabled) { slot.state = SlotState::Stored; slot.error = Error::None; }
    else if (number == 1 && slot.expected == SlotState::PrimaryDeployed && !disabled) {
        slot.state = SlotState::PrimaryDeployed; slot.error = Error::None;
    } else Abnormal(slot, Error::InvalidState);
}
}
