#pragma once
#include "RE/Fallout.h"
#include <string>
namespace Aozora::PA::Core {
RE::NiPointer<RE::TESObjectREFR> ReadInteractionTarget(std::string& reason);
bool TickInteractionProbe(std::uint64_t epoch, RE::NiPointer<RE::TESObjectREFR>& target, std::string& reason);
bool IsInteractionMenuOpen(std::uint64_t epoch);
bool IsInteractionTargetLocked();
void SetInteractionTargetLocked(bool locked);
void MarkInteractionProbe(const char* phase);
void SetInteractionProbeMenu(bool open);
std::string ReadInteractionProbeSummary();
}
