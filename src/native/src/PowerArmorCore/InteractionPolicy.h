#pragma once
#include <cstdint>
namespace Aozora::PA::Core {
inline constexpr bool kReadOnlyTargetProbe=false;
inline constexpr const char* kProbeMessage="READ-ONLY TARGET PROBE: armor actions and renaming are disabled. See the F4SE log.";
enum class InteractionStatus { SourceUnavailable, NoResponse, Ambiguous, NoValue, EmptyHandle, ResolveFailed, Target };
constexpr InteractionStatus ClassifyInteraction(bool sourceAvailable,std::uint32_t replies,bool valueValid,
    std::uint32_t rawHandle,std::uint32_t formID){
    if(!sourceAvailable)return InteractionStatus::SourceUnavailable;
    if(!replies)return InteractionStatus::NoResponse;
    if(replies!=1)return InteractionStatus::Ambiguous;
    if(!valueValid)return InteractionStatus::NoValue;
    if(!rawHandle)return InteractionStatus::EmptyHandle;
    return formID?InteractionStatus::Target:InteractionStatus::ResolveFailed;
}
enum class TargetChannel { None, Activation, Container, Conflict, InvalidContainer };
constexpr TargetChannel SelectTargetChannel(InteractionStatus activation, std::uint32_t activationID,
    InteractionStatus container, std::uint32_t containerID, std::uint32_t inventoryID,
    bool containerIsFrame, bool activated, bool menuBlocked){
    if(menuBlocked)return TargetChannel::None;
    if(activation==InteractionStatus::Ambiguous || activation==InteractionStatus::ResolveFailed)
        return TargetChannel::Conflict;
    if(container==InteractionStatus::Ambiguous || container==InteractionStatus::ResolveFailed)
        return TargetChannel::Conflict;
    if(container==InteractionStatus::Target){
        if(activation==InteractionStatus::Target && activationID!=containerID)return TargetChannel::Conflict;
        if(!containerIsFrame || !containerID || inventoryID!=containerID || activated)
            return TargetChannel::InvalidContainer;
        return TargetChannel::Container;
    }
    return activation==InteractionStatus::Target?TargetChannel::Activation:TargetChannel::None;
}
}
