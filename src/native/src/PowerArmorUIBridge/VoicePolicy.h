#pragma once
#include <chrono>
#include <cstdint>
#include <optional>

namespace Aozora::PA::UI {
enum class Voice { Open, Close, Store, Deploy, SummonPrimary, RecallPrimary };

struct LegacyVoice {
    unsigned pack;
    bool muted;
    constexpr bool Enabled() const { return !muted && pack >= 1 && pack <= 4; }
    constexpr unsigned Index() const { return pack >= 1 && pack <= 4 ? pack - 1 : 0; }
};

class VoicePolicy {
    using Time = std::chrono::steady_clock::time_point;
    std::optional<Time> warehouse, store, deploy;
    std::uint64_t epoch{};
public:
    bool Allow(Time now, std::uint64_t session, Voice event, bool enabled, bool reduce) {
        if (epoch != session || !reduce) {
            epoch = session;
            warehouse.reset();
            store.reset();
            deploy.reset();
        }
        if (!enabled || !reduce) return enabled;
        if (event == Voice::SummonPrimary || event == Voice::RecallPrimary) return true;
        auto& last = event == Voice::Store ? store : event == Voice::Deploy ? deploy : warehouse;
        // A suppressed action extends only its own group's quiet period.
        const bool allow = !last || now - *last >= std::chrono::seconds{5};
        last = now;
        return allow;
    }
};
}
