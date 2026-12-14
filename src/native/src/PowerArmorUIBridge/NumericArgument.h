#pragma once
#include <cmath>
#include <cstdint>
namespace Aozora::PA::UI {
// GFx preserves AS3 int, uint and Number as distinct runtime types.
template<class Value> bool ReadUInt32(const Value& value,std::uint32_t& output){
    if(value.IsUInt()){output=value.GetUInt();return true;}
    if(value.IsInt()){const auto n=value.GetInt();if(n<0)return false;output=static_cast<std::uint32_t>(n);return true;}
    if(!value.IsNumber())return false;
    const auto n=value.GetNumber();
    if(!std::isfinite(n) || n<0 || n>4294967295.0 || std::floor(n)!=n)return false;
    output=static_cast<std::uint32_t>(n);return true;
}
}
