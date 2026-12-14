#pragma once
#include "PowerArmorCore/Repository.h"
#include <cstddef>
#include <span>
#include <vector>

namespace Aozora::PA::Persistence {
inline constexpr std::uint32_t kVersion = 2;
inline constexpr std::size_t kMaxRecordBytes = 64 * 1024;
std::vector<std::byte> Encode(const Repository& data);
// Atomic: output is unchanged on any parse failure.
bool Decode(std::span<const std::byte> bytes, Repository& output);
}
