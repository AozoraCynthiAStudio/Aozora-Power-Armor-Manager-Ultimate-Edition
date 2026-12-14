#pragma once
#include <cmath>

namespace Aozora::PA::Core {
// Two consecutive projected positions must agree before revealing the mascot.
// Once visible, allow normal tracking. A new focus resets this with CameraPreview.
struct MarkerSettle {
    float x{},y{};
    bool sampled{}, visible{};
    bool Update(bool turning,bool onScreen,float px,float py) {
        if (turning || !onScreen || !std::isfinite(px) || !std::isfinite(py)) {
            sampled=visible=false;
            return false;
        }
        visible=visible || (sampled && std::abs(x-px)<=0.012f && std::abs(y-py)<=0.012f);
        x=px; y=py; sampled=true;
        return visible;
    }
};
}
