#include "Codec.h"
#include <utility>
#include <bit>

namespace Aozora::PA::Persistence {
namespace {
constexpr std::uint32_t kMagic = 0x55415041; // APAU, little-endian
std::uint32_t CRC(std::span<const std::byte> bytes) {
    std::uint32_t crc = 0xffffffff;
    for (const auto byte : bytes) {
        crc ^= std::to_integer<std::uint32_t>(byte);
        for (int bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ ((crc & 1) ? 0xedb88320 : 0);
    }
    return ~crc;
}
void U32(std::vector<std::byte>& bytes, std::uint32_t value) {
    for (int shift = 0; shift < 32; shift += 8) bytes.push_back(std::byte((value >> shift) & 255));
}
void String(std::vector<std::byte>& bytes, const std::string& value) {
    U32(bytes, static_cast<std::uint32_t>(value.size()));
    for (const unsigned char ch : value) bytes.push_back(std::byte(ch));
}
struct Reader {
    std::span<const std::byte> bytes;
    std::size_t offset = 0;
    bool U32(std::uint32_t& value) {
        if (bytes.size() - offset < 4) return false;
        value = 0;
        for (int shift = 0; shift < 32; shift += 8)
            value |= std::to_integer<std::uint32_t>(bytes[offset++]) << shift;
        return true;
    }
    bool String(std::string& value, std::uint32_t maximum = static_cast<std::uint32_t>(kNameBytes)) {
        std::uint32_t size;
        if (!U32(size) || size > maximum || size > bytes.size() - offset) return false;
        value.assign(reinterpret_cast<const char*>(bytes.data() + offset), size);
        offset += size;
        return true;
    }
};
}
std::vector<std::byte> Encode(const Repository& data) {
    if (!ValidRepository(data) || data.protectionReason.size() > 1024) return {};
    std::vector<std::byte> bytes;
    U32(bytes, kMagic); U32(bytes, kVersion); U32(bytes, static_cast<std::uint32_t>(kSlotCount));
    U32(bytes, data.protectedData ? 1 : 0); String(bytes, data.protectionReason);
    for (const auto& slot : data.slots) {
        U32(bytes, static_cast<std::uint32_t>(slot.state));
        U32(bytes, slot.frameID); U32(bytes, slot.identityResolved ? 1 : 0);
        String(bytes, slot.name);
        U32(bytes, slot.revision); U32(bytes, static_cast<std::uint32_t>(slot.expected));
        U32(bytes, static_cast<std::uint32_t>(slot.error));
        const auto& job = slot.journal;
        U32(bytes, static_cast<std::uint32_t>(job.action)); U32(bytes, static_cast<std::uint32_t>(job.phase));
        U32(bytes, static_cast<std::uint32_t>(job.before)); U32(bytes, job.request); U32(bytes, job.epoch);
        U32(bytes, job.original.cellID); U32(bytes, job.original.worldID);
        for (float value : job.original.position) U32(bytes, std::bit_cast<std::uint32_t>(value));
        for (float value : job.original.angle) U32(bytes, std::bit_cast<std::uint32_t>(value));
        U32(bytes, job.original.disabled ? 1 : 0); U32(bytes, job.original.resolved ? 1 : 0);
    }
    U32(bytes, CRC(bytes));
    return bytes;
}
bool Decode(std::span<const std::byte> bytes, Repository& output) {
    if (bytes.size() < 16 || bytes.size() > kMaxRecordBytes) return false;
    const auto payload = bytes.first(bytes.size() - 4);
    Reader checksumReader{bytes.last(4)};
    std::uint32_t checksum;
    if (!checksumReader.U32(checksum) || CRC(payload) != checksum) return false;
    Reader reader{payload};
    std::uint32_t magic, version, count;
    if (!reader.U32(magic) || !reader.U32(version) || !reader.U32(count) ||
        magic != kMagic || (version != 1 && version != kVersion) || count != kSlotCount) return false;
    Repository candidate;
    if (version == 2) {
        std::uint32_t protect;
        if (!reader.U32(protect) || protect > 1 || !reader.String(candidate.protectionReason, 1024)) return false;
        candidate.protectedData = protect != 0;
    }
    for (auto& slot : candidate.slots) {
        std::uint32_t state, resolved;
        if (!reader.U32(state) || state > 3 || !reader.U32(slot.frameID) ||
            !reader.U32(resolved) || resolved > 1 || !reader.String(slot.name)) return false;
        slot.state = static_cast<SlotState>(state);
        slot.identityResolved = resolved != 0;
        slot.expected = slot.state == SlotState::Abnormal ? SlotState::Empty : slot.state;
        if (version == 2) {
            std::uint32_t expected, error, action, phase, before, value;
            auto& job = slot.journal;
            if (!reader.U32(slot.revision) || !reader.U32(expected) || !reader.U32(error) ||
                !reader.U32(action) || !reader.U32(phase) || !reader.U32(before) ||
                !reader.U32(job.request) || !reader.U32(job.epoch) ||
                !reader.U32(job.original.cellID) || !reader.U32(job.original.worldID)) return false;
            slot.expected = static_cast<SlotState>(expected); slot.error = static_cast<Error>(error);
            job.action = static_cast<Action>(action); job.phase = static_cast<Phase>(phase);
            job.before = static_cast<SlotState>(before);
            for (auto& component : job.original.position) {
                if (!reader.U32(value)) return false; component = std::bit_cast<float>(value);
            }
            for (auto& component : job.original.angle) {
                if (!reader.U32(value)) return false; component = std::bit_cast<float>(value);
            }
            if (!reader.U32(value) || value > 1) return false; job.original.disabled = value != 0;
            if (!reader.U32(value) || value > 1) return false; job.original.resolved = value != 0;
        }
    }
    // Earlier validation builds stored the UI's Chinese defaults as bay names.
    // Normalize only known defaults at their original indices. Custom names,
    // identities and journals are retained; no user-owned references are moved.
    if (candidate.slots[0].name == "\u4e3b\u52a8\u529b\u7532") {
        constexpr std::string_view oldNames[]{"\u4e3b\u52a8\u529b\u7532", "\u6218\u6597\u5907\u7528",
            "\u6536\u85cf\u5c55\u793a", "\u4efb\u52a1\u5907\u7528"};
        const Repository defaults;
        for(std::size_t i=0;i<kSlotCount;++i){
            const auto old=i<4?oldNames[i]:std::string_view{"\u7a7a\u7f6e\u673a\u4f4d"};
            if(candidate.slots[i].name==old)candidate.slots[i].name=defaults.slots[i].name;
        }
    }
    if (reader.offset != payload.size() || !ValidRepository(candidate)) return false;
    output = std::move(candidate);
    return true;
}
}
