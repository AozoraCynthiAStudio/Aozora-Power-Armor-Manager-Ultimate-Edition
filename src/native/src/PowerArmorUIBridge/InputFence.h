#pragma once
#include <cstdint>
#include <unordered_set>
namespace Aozora::PA::UI {
class HeldButtons {
public:
    static std::uint64_t Key(std::uint32_t device,std::uint32_t code) { return (std::uint64_t{device}<<32)|code; }
    void Observe(std::uint32_t device,std::uint32_t code,bool pressed) {
        const auto key=Key(device,code);if(pressed)buttons_.insert(key);else buttons_.erase(key);
    }
    void RemoveDevice(std::uint32_t device) {
        for(auto i=buttons_.begin();i!=buttons_.end();){if((*i>>32)==device)i=buttons_.erase(i);else++i;}
    }
    bool Empty() const { return buttons_.empty(); }
    bool Contains(std::uint32_t device,std::uint32_t code) const { return buttons_.contains(Key(device,code)); }
    bool ShouldFence(std::uint32_t device,std::uint32_t code,bool freshPress){
        if(!Contains(device,code))return false;
        if(freshPress){Observe(device,code,false);return false;}
        return true;
    }
    void Clear() { buttons_.clear(); }
private:std::unordered_set<std::uint64_t> buttons_;
};
}
