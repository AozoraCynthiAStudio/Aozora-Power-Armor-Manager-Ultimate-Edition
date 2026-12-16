#pragma once
#include <array>
#include <cmath>
#include <vector>

namespace Aozora::PA::Core {
struct LandingStats {
    unsigned path{},ground{},support{},headroom{},edge{},span{};
    bool bodyOnly{};
};
// Use the same probes for initial, disabled-frame and second-stage placement.
// Distinct distance order preserves the small relocation used to load exterior 3D.
template<class Point, class Cast>
std::vector<float> SearchLanding(const Point& p,float yaw,bool reposition,Cast cast,
    bool checkSpace=true,LandingStats* report=nullptr,bool indoor=false) {
    if (!std::isfinite(yaw) || !std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z)) return {0.f};
    if (!checkSpace) {
        const float distance=reposition?190.f:175.f;
        return {1.f,p.x+std::sin(yaw)*distance,p.y+std::cos(yaw)*distance,p.z+4.f,p.x,p.y,p.z};
    }
    LandingStats local{};
    auto& stats=report?*report:local;
    const auto distances=reposition ? std::array{190.f,155.f,120.f} : std::array{175.f,135.f,195.f};
    float hit=0;
    const Point eye{p.x,p.y,p.z+65};
    const bool blocked=cast(eye,{p.x+std::sin(yaw)*32,p.y+std::cos(yaw)*32,p.z+65},hit);
    for (int pass=0;pass<(indoor?3:1);++pass) {
        // Final indoor pass checks the body without requiring nine clear sight lines.
        const bool body=pass==2;
        const auto ranges=pass==0?distances:(body?std::array{104.f,80.f,132.f}:std::array{112.f,96.f,84.f});
        for (const float turn : {0.f,-0.45f,0.45f,-0.75f,0.75f,-1.25f,1.25f,-1.57f,1.57f}) {
            if (!body && blocked && turn==0.f) { stats.path+=3; continue; }
            const float dx=std::sin(yaw+turn),dy=std::cos(yaw+turn);
            for (const float distance:ranges) {
                const float x=p.x+dx*distance,y=p.y+dy*distance;
                // Include the first 64 units and the endpoint, even on the retry.
                if (cast(eye,{x,y,p.z+65},hit) && (!body || cast({p.x,p.y,p.z+102},{x,y,p.z+102},hit))) { ++stats.path; continue; }
                if (!cast({x,y,p.z+36},{x,y,p.z-56},hit) || !std::isfinite(hit) || hit<0 || hit>1) { ++stats.ground; continue; }
                const float floor=p.z+36-92*hit;
                bool clear=true;
                const float r=pass==0?32.f:(body?21.f:28.f);
                // Ignore small floor clutter. Keep the torso and head clear.
                if (body && cast({x,y,floor+32},{x,y,floor+112},hit)) { ++stats.headroom; continue; }
                const float offsets[][2]={{0,0},{r,0},{-r,0},{0,r},{0,-r},{r,r},{r,-r},{-r,r},{-r,-r}};
                if (!body) for (const auto& offset:offsets) {
                    const float ox=offset[0],oy=offset[1];
                    if (!cast({x+ox,y+oy,floor+16},{x+ox,y+oy,floor-18},hit)) ++stats.support;
                    else if (cast({x+ox,y+oy,floor+8},{x+ox,y+oy,floor+(pass==0?156.f:132.f)},hit)) ++stats.headroom;
                    else if (cast(eye,{x+ox,y+oy,floor+65},hit)) ++stats.edge;
                    else continue;
                    clear=false;
                    break;
                }
                if (!clear) continue;
                // Horizontal spans catch thin walls between the vertical samples.
                for (float z:{floor+(body?38.f:18.f),floor+70,floor+(body?102.f:126.f)}) {
                    if (cast({x-r,y-r,z},{x+r,y+r,z},hit) || cast({x-r,y+r,z},{x+r,y-r,z},hit)) {
                        ++stats.span; clear=false;
                        break;
                    }
                }
                if (clear) { stats.bodyOnly=body; return {1.f,x,y,floor+4,p.x,p.y,p.z}; }
            }
        }
    }
    return {0.f};
}
}
