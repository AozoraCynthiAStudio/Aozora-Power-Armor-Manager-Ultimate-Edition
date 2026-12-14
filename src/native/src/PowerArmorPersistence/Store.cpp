#include "Store.h"
#include "Codec.h"
#include "PowerArmorUIBridge/Menu.h"
#include <mutex>
#include <vector>
#include <filesystem>
#include <chrono>
#include "REX/W32/SHELL32.h"
#include "REX/W32/OLE32.h"

namespace Aozora::PA {
std::atomic_bool g_gameReady{false};
std::atomic_uint64_t g_epoch{0};
std::mutex g_stateMutex;
namespace {
constexpr std::uint32_t kUID = 0x554d5041; // APMU
constexpr std::uint32_t kRecord = 0x45524f43; // CORE
Repository repository;
struct RawRecord { std::uint32_t version; std::vector<std::byte> bytes; };
std::vector<RawRecord> rejectedRecords;
// Too-large records are not buffered. A poison marker keeps subsequent loads protected.
bool oversizedRecord = false;
std::filesystem::path loadFile, backupFolder;
bool backupAttempted = false;

void F4SEAPI Save(const F4SE::SerializationInterface* intfc) {
    std::lock_guard lock(g_stateMutex);
    if (repository.protectedData && !rejectedRecords.empty()) {
        for (const auto& raw : rejectedRecords) {
            if (!intfc->WriteRecord(kRecord, raw.version, raw.bytes.data(),
                    static_cast<std::uint32_t>(raw.bytes.size())))
                REX::ERROR("APMU: failed to preserve protected record");
        }
        return;
    }
    const auto bytes = Persistence::Encode(repository);
    if (bytes.empty() || !intfc->WriteRecord(kRecord, Persistence::kVersion,
        bytes.data(), static_cast<std::uint32_t>(bytes.size())))
        REX::ERROR("APMU: warehouse serialization failed");
}
void F4SEAPI Load(const F4SE::SerializationInterface* intfc) {
    g_gameReady = false;
    std::lock_guard lock(g_stateMutex);
    repository = Repository{};
    rejectedRecords.clear();
    oversizedRecord = false;
    std::uint32_t type, version, length;
    std::size_t seen = 0;
    bool rejected = false;
    while (intfc->GetNextRecordInfo(type, version, length)) {
        if (type != kRecord) continue;
        ++seen;
        // Bound both a single record and total recognized records to avoid allocation abuse.
        if (length > Persistence::kMaxRecordBytes || seen > 2) {
            if (!oversizedRecord) {
                RawRecord marker{0, {std::byte{'B'}, std::byte{'A'}, std::byte{'D'}, std::byte{'!'}}};
                for (int shift = 0; shift < 32; shift += 8)
                    marker.bytes.push_back(std::byte((length >> shift) & 255));
                rejectedRecords.push_back(std::move(marker));
                REX::ERROR("APMU: oversized/excess records; protection marker retained, full source requires original save backup");
            }
            oversizedRecord = true;
            rejected = true;
            continue;
        }
        RawRecord raw{version, std::vector<std::byte>(length)};
        const auto read = intfc->ReadRecordData(raw.bytes.data(), length);
        const bool complete = read == length;
        raw.bytes.resize(read);
        Repository candidate;
        const bool valid = complete && (version == 1 || version == Persistence::kVersion) &&
            Persistence::Decode(raw.bytes, candidate);
        rejectedRecords.push_back(std::move(raw));
        if (!valid || seen != 1) { rejected = true; continue; }
        for (auto& slot : candidate.slots) {
            if (!slot.frameID) continue;
            if (slot.identityResolved) {
                if (const auto id = intfc->ResolveFormID(slot.frameID); id && *id) slot.frameID = *id;
                else slot.identityResolved = false;
            }
            if (!slot.identityResolved) Abnormal(slot, Error::FormMappingFailed);
            auto& pose = slot.journal.original;
            if (slot.journal.phase != Phase::None && pose.resolved) {
                auto remap = [&](std::uint32_t& id) {
                    if (!id) return;
                    if (const auto mapped = intfc->ResolveFormID(id); mapped && *mapped) id = *mapped;
                    else pose.resolved = false;
                };
                remap(pose.cellID); remap(pose.worldID);
            }
        }
        // Resolved IDs can collide; preserve the original record rather than commit an invalid view.
        if (!ValidRepository(candidate)) { rejected = true; continue; }
        repository = std::move(candidate);
    }
    if (rejected) {
        repository.Protect("Warehouse records corrupt, unsupported or duplicated. Data protected.");
        for (auto& slot : repository.slots) slot.state = SlotState::Abnormal;
        EnsureDiagnosticBackup();
    } else {
        rejectedRecords.clear();
        for (const auto& slot : repository.slots) if (!slot.identityResolved ||
            (slot.journal.phase != Phase::None && !slot.journal.original.resolved)) { EnsureDiagnosticBackup(); break; }
    }
}
void F4SEAPI Revert(const F4SE::SerializationInterface*) {
    g_gameReady = false;
    ++g_epoch;
    {
        std::lock_guard lock(g_stateMutex);
        repository = Repository{};
        rejectedRecords.clear();
        oversizedRecord = false;
    }
    UI::QueueClose();
}
}
Repository& LockedRepository() { return repository; }
void RememberLoadFile(std::string_view name) {
    std::lock_guard lock(g_stateMutex); backupAttempted = false; loadFile.clear(); backupFolder.clear();
    wchar_t* raw = nullptr;
    const auto result=REX::W32::SHGetKnownFolderPath(REX::W32::FOLDERID_Documents,REX::W32::KF_FLAG_DEFAULT,nullptr,&raw);
    std::unique_ptr<wchar_t[],decltype(&REX::W32::CoTaskMemFree)> documents(raw,REX::W32::CoTaskMemFree);
    if (result != 0 || !documents || name.empty()) return;
    const auto game=std::filesystem::path(documents.get())/"My Games"/std::string(F4SE::GetSaveFolderName());
    std::u8string utf8;utf8.reserve(name.size());for(const unsigned char ch:name)utf8.push_back(static_cast<char8_t>(ch));
    auto file=std::filesystem::path(utf8).filename();file.replace_extension(".f4se");
    loadFile=game/"Saves"/file;
    backupFolder=game/"F4SE"/"AozoraPowerArmorManager"/"RecoveryBackups";
}
void EnsureDiagnosticBackup() {
    if (backupAttempted) return; backupAttempted = true;
    std::error_code error;
    if (loadFile.empty() || !std::filesystem::is_regular_file(loadFile,error)) {
        REX::WARN("APMU: original co-save unavailable for diagnostic backup; alias/record protection remains active");return;
    }
    std::filesystem::create_directories(backupFolder,error);
    if (!error) {
        const auto nonce=std::chrono::steady_clock::now().time_since_epoch().count();
        const auto destination=backupFolder/(loadFile.filename().wstring()+L"."+std::to_wstring(nonce)+L".backup");
        std::filesystem::copy_file(loadFile,destination,std::filesystem::copy_options::none,error);
    }
    if (error) REX::ERROR("APMU: co-save diagnostic backup failed: {}",error.message());
    else REX::INFO("APMU: full original co-save copied to RecoveryBackups; source unchanged");
}
Repository ReadRepository() { std::lock_guard lock(g_stateMutex); return repository; }
Error RenameSlot(std::uint32_t slot, std::string_view name) {
    std::lock_guard lock(g_stateMutex);
    return repository.Rename(slot, name);
}
void ResetForNewGame() {
    g_gameReady = false;
    ++g_epoch;
    std::lock_guard lock(g_stateMutex);
    repository = Repository{};
    rejectedRecords.clear();
    oversizedRecord = false;
    loadFile.clear(); backupAttempted = false;
}
void RegisterPersistence() {
    if (auto* serialization = F4SE::GetSerializationInterface()) {
        serialization->SetUniqueID(kUID);
        serialization->SetSaveCallback(Save);
        serialization->SetLoadCallback(Load);
        serialization->SetRevertCallback(Revert);
    }
}
}
