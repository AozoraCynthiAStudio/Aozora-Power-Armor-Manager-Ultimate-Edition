#pragma once
#include "PowerArmorCore/Repository.h"
#include "F4SE/F4SE.h"
#include <atomic>
#include <mutex>

namespace Aozora::PA {
extern std::atomic_bool g_gameReady;
extern std::atomic_uint64_t g_epoch;
extern std::mutex g_stateMutex;
// Caller holds g_stateMutex; shared by serialization and the core game-thread driver.
Repository& LockedRepository();
Repository ReadRepository();
Error RenameSlot(std::uint32_t slot, std::string_view name);
void RegisterPersistence();
void ResetForNewGame();
void RememberLoadFile(std::string_view name);
// Caller holds g_stateMutex. Writes a full co-save diagnostic copy only on an anomaly.
void EnsureDiagnosticBackup();
}
