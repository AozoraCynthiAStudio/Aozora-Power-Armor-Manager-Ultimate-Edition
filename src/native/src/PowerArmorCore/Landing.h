#pragma once
#include <array>
#include <cmath>
#include <vector>

namespace Aozora::PA::Core {
// Use the same probes for initial, disabled-frame and second-stage placement.
// Distinct distance order preserves the small relocation used to load exterior 3D.
template<class Point, class Cast>
std::vector<float> SearchLanding(const Point& p,float yaw,bool reposition,Cast cast) {
    const auto distances=reposition ? std::array{190.f,155.f,120.f} : std::array{175.f,135.f,195.f};
    float hit=0;
    const Point eye{p.x,p.y,p.z+65};
    const bool blocked=cast(eye,{p.x+std::sin(yaw)*32,p.y+std::cos(yaw)*32,p.z+65},hit);
    for (const float turn : {0.f,-0.45f,0.45f,-0.75f,0.75f,-1.25f,1.25f,-1.57f,1.57f}) {
        if (blocked && turn==0.f) continue;
        const float dx=std::sin(yaw+turn),dy=std::cos(yaw+turn);
        for (const float distance:distances) {
            const float x=p.x+dx*distance,y=p.y+dy*distance;
            // Include the first 64 units and the endpoint, even on the retry.
            if (cast(eye,{x,y,p.z+65},hit)) continue;
            if (!cast({x,y,p.z+36},{x,y,p.z-56},hit) || !std::isfinite(hit) || hit<0 || hit>1) continue;
            const float floor=p.z+36-92*hit;
            bool clear=true;
            constexpr float r=32.f;
            constexpr float offsets[][2]={{0,0},{r,0},{-r,0},{0,r},{0,-r},{r,r},{r,-r},{-r,r},{-r,-r}};
            for (const auto& offset:offsets) {
                const float ox=offset[0],oy=offset[1];
                if (!cast({x+ox,y+oy,floor+16},{x+ox,y+oy,floor-18},hit) ||
                    cast({x+ox,y+oy,floor+8},{x+ox,y+oy,floor+156},hit) ||
                    cast(eye,{x+ox,y+oy,floor+65},hit)) {
                    clear=false;
                    break;
                }
            }
            if (!clear) continue;
            // Horizontal spans catch thin walls between the vertical samples.
            for (float z:{floor+18,floor+70,floor+126}) {
                if (cast({x-r,y-r,z},{x+r,y+r,z},hit) || cast({x-r,y+r,z},{x+r,y-r,z},hit)) {
                    clear=false;
                    break;
                }
            }
            if (clear) return {1.f,x,y,floor+4,p.x,p.y,p.z};
        }
    }
    return {0.f};
}
}
