#pragma once
#include <chrono>
#include <string>
namespace Aozora::PA::Core {
class ProbeCadence {
public:
    using Clock=std::chrono::steady_clock;
    void CaptureMiss(){ sampled_=false; quickSamples_=2; }
    bool SampleDue(Clock::time_point now){
        if(sampled_ && now<nextSample_)return false;
        sampled_=true;
        nextSample_=now+std::chrono::milliseconds(quickSamples_?85:250);
        if (quickSamples_) --quickSamples_;
        return true;
    }
    bool ReportDue(Clock::time_point now,const std::string& signature){
        if(reported_ && signature==last_ && now<nextReport_)return false;
        reported_=true;last_=signature;nextReport_=now+std::chrono::seconds(5);return true;
    }
private:
    unsigned quickSamples_=0;
    bool sampled_{false},reported_{false};
    Clock::time_point nextSample_{},nextReport_{};
    std::string last_;
};
}
