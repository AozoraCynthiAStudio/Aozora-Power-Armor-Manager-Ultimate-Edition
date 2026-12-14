#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <string_view>

namespace Aozora::PA {
inline constexpr std::size_t kSlotCount = 50;
inline constexpr std::size_t kNameBytes = 192;
inline constexpr std::size_t kNameCharacters = 48;
enum class SlotState : std::uint32_t { Empty, Stored, PrimaryDeployed, Abnormal };
enum class Error : std::uint32_t {
    None, InvalidSlot, ReservedName, InvalidName, Protected, NoTarget, NotPowerArmor,
    OutOfRange, Occupied, OwnershipDenied, InCombat, SlotOccupied, DuplicateIdentity,
    NotBound, Busy, StaleRequest, PersistenceNotReady, AliasBindFailed, ReferenceMissing,
    FormMappingFailed, MoveFailed, EnableFailed, VerificationTimeout, RollbackFailed,
    CorruptRecord, UnsupportedVersion, InvalidState, AliasMismatch, RecoveryRequired,
    ControllerMissing, Cancelled, MenuBlocked, LegacyControllerActive
};
enum class Action : std::uint32_t { None, Store, Deploy, Recall, BindPrimary, UnbindPrimary, Recover };
enum class Phase : std::uint32_t { None, Binding, Mutating, Verifying, Releasing, Rollback, RollbackRelease };
struct Pose {
    std::uint32_t cellID{0}, worldID{0};
    std::array<float, 3> position{}, angle{};
    bool disabled{false}, resolved{true};
    bool operator==(const Pose&) const = default;
};
struct Journal {
    Action action{Action::None};
    Phase phase{Phase::None};
    SlotState before{SlotState::Empty};
    std::uint32_t request{0}, epoch{0};
    Pose original;
    bool operator==(const Journal&) const = default;
};
struct Slot {
    std::string name;
    SlotState state{SlotState::Empty};
    std::uint32_t frameID{0};
    // An unresolved ID is diagnostic evidence, never eligible for world lookup.
    bool identityResolved{true};
    std::uint32_t revision{1};
    SlotState expected{SlotState::Empty};
    Error error{Error::None};
    Journal journal;
    bool operator==(const Slot&) const = default;
};
struct Repository {
    std::array<Slot, kSlotCount> slots;
    bool protectedData{false};
    std::string protectionReason;
    Repository();
    Error Rename(std::uint32_t slot, std::string_view name);
    void Protect(std::string reason);
    bool operator==(const Repository&) const = default;
};
bool ValidName(std::string_view name);
bool ValidRepository(const Repository& data);
const char* StateText(SlotState state);
const char* ErrorText(Error error);
bool ValidPose(const Pose& pose);
Error Begin(Repository& data, std::uint32_t slot, Action action, std::uint32_t revision,
    std::uint32_t frameID, std::uint32_t request, std::uint32_t epoch, const Pose& pose);
Error Commit(Repository& data, std::uint32_t slot, std::uint32_t request, bool worldVerified, bool aliasVerified);
void Abnormal(Slot& slot, Error error);
void CompleteRollback(Slot& slot);
bool CanCancelUnchanged(const Slot& slot, bool worldMayHaveChanged, bool originalVerified,
    bool aliasExists, std::uint32_t aliasID);
Error ConfirmReconciled(Slot& slot, std::uint32_t number, std::uint32_t aliasID,
    bool exists, bool disabled, bool confirmed, bool deployedEvidence=false);
void Reconcile(Slot& slot, std::uint32_t number, std::uint32_t aliasID, bool exists, bool disabled);
}
