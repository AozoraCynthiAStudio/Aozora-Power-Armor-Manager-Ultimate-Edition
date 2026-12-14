#pragma once
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <memory>

namespace Aozora::PA::Core {
// Counts serviced time, not time while the game thread/VM is suspended.
// The manager's non-pausing modal menu is explicitly allowed to make progress.
class ServiceClock {
public:
    using Clock = std::chrono::steady_clock;
    using Time = Clock::time_point;
    Time Update(Time wall, bool suspended) {
        if (initialized_ && !suspended && !wasSuspended_)
            time_ += std::clamp(wall-last_,Clock::duration::zero(),
                std::chrono::duration_cast<Clock::duration>(std::chrono::milliseconds(250)));
        last_=wall; initialized_=true; wasSuspended_=suspended; return time_;
    }
    Time Now() const { return time_; }
private:
    Time last_{},time_{Clock::duration{1}};
    bool initialized_{false},wasSuspended_{false};
};
enum class PumpStatus { Pending, Complete, Canceled };
using PumpTicket = std::atomic<PumpStatus>;
// Evaluate after movement only. Elapsed time never authorizes another move.
enum class ArrivalDecision { Wait, Original, Protect };
struct ArrivalWatch {
    ServiceClock::Time started{}, originalSince{};
    ArrivalDecision Observe(ServiceClock::Time now, bool original) {
        if (started==ServiceClock::Time{}) started=now;
        if (!original) originalSince={};
        else if (originalSince==ServiceClock::Time{}) originalSince=now;
        else if (now-originalSince>=std::chrono::milliseconds(750)) return ArrivalDecision::Original;
        return now-started>=std::chrono::seconds(30)?ArrivalDecision::Protect:ArrivalDecision::Wait;
    }
};
// At most one staged placement of the same reference per deployment.
struct ModelRetry {
    using Time=ServiceClock::Time;
    Time since{}, resumeAt{};
    bool used=false;
    Time differentCellSince{};
    bool Due(Time now,bool missing,bool ogExteriorMismatch=false) {
        if (used) return false;
        if (!missing) { since={}; differentCellSince={}; return false; }
        if (since==Time{}) since=now;
        if (!ogExteriorMismatch) differentCellSince={};
        else if (differentCellSince==Time{}) differentCellSince=now;
        const bool early=differentCellSince!=Time{} &&
            now-differentCellSince>=std::chrono::milliseconds(200);
        if (!early && now-since<std::chrono::milliseconds(1200)) return false;
        used=true;
        return true;
    }
    void Disabled(Time now) { resumeAt=now+std::chrono::milliseconds(150); }
    // Only re-sample failed checks; never repeat Disable or a world move.
    Time recheckUntil{};
    bool Recheck(Time now) {
        if (!used || Pending()) return false;
        if (recheckUntil==Time{}) recheckUntil=now+std::chrono::milliseconds(450);
        if (now>=recheckUntil) return false;
        resumeAt=std::min(recheckUntil,now+std::chrono::milliseconds(75));
        return true;
    }
    bool Pending() const { return resumeAt!=Time{}; }
    bool Resume(Time now) {
        if (!Pending() || now<resumeAt) return false;
        resumeAt={};
        return true;
    }
};
inline bool NeedsReadFallback(PumpStatus status,bool submitted) {
    return status!=PumpStatus::Pending && !submitted;
}
class PumpGate {
public:
    std::shared_ptr<PumpTicket> Current() const { return ticket_; }
    std::shared_ptr<PumpTicket> Start(ServiceClock::Time now, std::uint32_t work=0) {
        const auto status=ticket_?ticket_->load():PumpStatus::Complete;
        if (status==PumpStatus::Pending) return {};
        if (now<next_ && (!work || work==lastWork_ || status!=PumpStatus::Complete)) return {};
        if (work) lastWork_=work;
        next_=now+std::chrono::milliseconds(100);
        ticket_=std::make_shared<PumpTicket>(PumpStatus::Pending); return ticket_;
    }
private:
    std::shared_ptr<PumpTicket> ticket_;
    ServiceClock::Time next_{};
    std::uint32_t lastWork_{};
};
}
