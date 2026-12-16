#pragma once
#include "Repository.h"
#include <cmath>
#include <string_view>

namespace Aozora::PA::Core {
enum class DeployRoute { Local, Native, Papyrus };
inline const char* RouteLabel(DeployRoute r) {
    return r==DeployRoute::Native?"native":r==DeployRoute::Papyrus?"papyrus":"local";
}
template<class Lookup>
DeployRoute FirstRoute(bool fromWarehouse,bool automatic,bool exterior,std::uint32_t world,Lookup lookup) {
    if (!fromWarehouse) return DeployRoute::Local;
    if (!automatic) return DeployRoute::Papyrus;
    if (!exterior) return world==0 ? DeployRoute::Native : DeployRoute::Papyrus;
    if (!world) return DeployRoute::Papyrus;
    if (world==0x3Cu || world==lookup(0xB0Fu,"DLCCoast.esm") ||
        world==lookup(0x290Fu,"DLCNukaWorld.esm") ||
        world==lookup(0x52931u,"DLCNukaWorld.esm") ||
        world==lookup(0x53C58u,"DLCNukaWorld.esm")) return DeployRoute::Native;
    return DeployRoute::Papyrus;
}
inline bool AtBayOrigin(const Pose& original,const Pose& actual) {
    // Disable and SetAngle can change visibility/rotation even if movement failed.
    return original.resolved && actual.resolved && ValidPose(original) && ValidPose(actual) &&
        !original.worldID && !actual.worldID && original.cellID==actual.cellID &&
        std::hypot(actual.position[0]-original.position[0],actual.position[1]-original.position[1],
            actual.position[2]-original.position[2])<=8.f;
}
struct DeployPlan {
    DeployRoute route=DeployRoute::Local;
    bool switched=false;
    bool TryOther(bool automatic,bool finished,bool atOriginal,bool current,bool nearPlayer) {
        if (switched || route==DeployRoute::Local || !automatic || !finished || !atOriginal ||
            !current || !nearPlayer) return false;
        switched=true;
        route=route==DeployRoute::Native?DeployRoute::Papyrus:DeployRoute::Native;
        return true;
    }
};
}
