#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>

namespace ftools {
// Source-independent cumulative totals. Unknown remaining XP is deliberately
// distinct from zero; legacy adapters cannot invent an ETA or a miss rate.
struct StatisticsSample {
    double damage=0, experience=0, remainingExperience=-1;
    uint64_t hits=0, misses=0, criticalHits=0, penya=0;
    bool knowsMisses=false;
    bool knowsCriticals=true;
};
enum class EtaState { Unknown, Learning, Ready, Idle };
struct StatisticsView {
    double dps=0, experiencePerHour=0, penyaPerHour=0;
    double hitPercent=0, missPercent=0, criticalPercent=0;
    double etaSeconds=0;
    bool accuracyAvailable=false, criticalAvailable=false;
    EtaState etaState=EtaState::Unknown;
};

class RollingStatistics {
public:
    static constexpr double WindowSeconds=300;
    static constexpr double RefreshSeconds=5;
    static constexpr double EtaWarmupSeconds=30;

    bool observe(double now,const StatisticsSample& sample) {
        if(!valid(sample) || !std::isfinite(now) || now<0 ||
           now>=static_cast<double>(std::numeric_limits<uint64_t>::max()) ||
           (initialized_ && (now<lastObserved_ || now<refreshed_))) return false;
        if(!initialized_ || decreased(sample) || sample.knowsMisses!=last_.knowsMisses || sample.knowsCriticals!=last_.knowsCriticals) {
            *this=RollingStatistics{};
            initialized_=true; start_=lastObserved_=now; last_=sample;
            return true;
        }
        const auto hits=sample.hits-last_.hits, misses=sample.misses-last_.misses;
        const auto critical=sample.criticalHits-last_.criticalHits;
        if(critical>hits) return false; // atomic source counts, not delayed critical corrections
        const double damage=sample.damage-last_.damage, xp=sample.experience-last_.experience;
        const auto penya=sample.penya-last_.penya;
        const bool activity=damage>0 || xp>0 || penya>0 || hits || misses;
        if(activity && now-(lastActivity_>=0 ? lastActivity_ : start_)>=WindowSeconds) {
            // Starting to farm after a long walk/AFK should not average the new
            // fight over the entire preceding idle period.
            clearRecent(now-std::min(1.,now-lastObserved_));
        }
        if(activity) {
            const auto stamp=static_cast<uint64_t>(std::floor(now));
            auto& b=buckets_[stamp%buckets_.size()];
            if(!b.used || b.stamp!=stamp) { b=Bucket{}; b.used=true; b.stamp=stamp; }
            b.time=now; b.damage+=damage; b.experience+=xp;
            b.penya+=static_cast<long double>(penya);
            b.hits+=static_cast<long double>(hits); b.misses+=static_cast<long double>(misses);
            b.critical+=static_cast<long double>(critical);
            if(xp>0) {
                if(firstXp_<0) firstXp_=now;
                lastXp_=now;
                b.xpPulses=std::min(65535u,b.xpPulses+1);
            }
            if(damage>0 || hits || misses) lastCombat_=now;
            lastActivity_=now;
        }
        last_=sample; lastObserved_=now;
        return true;
    }

    const StatisticsView& update(double now,bool force=false) {
        if(!initialized_ || !std::isfinite(now) || now<lastObserved_ || now<refreshed_ || (!force && now<refreshed_+RefreshSeconds)) return view_;
        const double elapsed=refreshed_>=0 ? now-refreshed_ : RefreshSeconds;
        refreshed_=now;
        long double damage=0,xp=0,penya=0,hits=0,misses=0,critical=0;
        unsigned xpPulses=0;
        for(const auto& b:buckets_) {
            const double age=now-b.time;
            if(!b.used || age<0 || age>=WindowSeconds) continue;
            // Linear time weighting makes older attacks fade smoothly. Ratios
            // remain ratios, not fabricated percentages tending towards zero.
            const double weight=1-age/WindowSeconds;
            damage+=b.damage*weight; xp+=b.experience*weight; penya+=b.penya*weight;
            hits+=b.hits*weight; misses+=b.misses*weight; critical+=b.critical*weight;
            xpPulses+=b.xpPulses;
        }
        const double span=std::clamp(now-start_,1.,WindowSeconds);
        const double exposure=span-span*span/(2*WindowSeconds);
        view_.dps=finite(static_cast<double>(damage/exposure));
        view_.penyaPerHour=finite(static_cast<double>(penya/exposure*3600));
        const double xpRate=finite(static_cast<double>(xp/exposure*3600));
        if(!xpRateInitialized_ && xpRate>0) { smoothedXp_=xpRate; xpRateInitialized_=true; }
        else smoothedXp_+=(xpRate-smoothedXp_)*(-std::expm1(-elapsed/30.));
        const bool xpIdle=lastXp_<0 || now-lastXp_>=WindowSeconds;
        if(xpIdle) smoothedXp_=0;
        view_.experiencePerHour=smoothedXp_;
        const bool combat=lastCombat_>=0 && now-lastCombat_<WindowSeconds;
        const auto attempts=hits+misses;
        view_.accuracyAvailable=last_.knowsMisses && combat && attempts>0;
        view_.criticalAvailable=last_.knowsCriticals && combat && hits>0;
        view_.hitPercent=view_.accuracyAvailable ? std::clamp(static_cast<double>(100*hits/attempts),0.,100.) : 0;
        view_.missPercent=view_.accuracyAvailable ? 100-view_.hitPercent : 0;
        view_.criticalPercent=view_.criticalAvailable ? std::clamp(static_cast<double>(100*critical/hits),0.,100.) : 0;
        view_.etaState=EtaState::Unknown;
        view_.etaSeconds=0;
        if(last_.remainingExperience>=0) {
            if(xpIdle) view_.etaState=EtaState::Idle;
            else if(now-firstXp_<EtaWarmupSeconds || xpPulses<3) view_.etaState=EtaState::Learning;
            else if(smoothedXp_>0) {
                const double seconds=last_.remainingExperience/(smoothedXp_/3600);
                if(std::isfinite(seconds)) {
                    // Half-minute precision avoids distracting second-by-second
                    // jumps. The whole view is published at most once per 5 s.
                    view_.etaSeconds=std::ceil(seconds/30)*30;
                    view_.etaState=EtaState::Ready;
                }
            }
        }
        return view_;
    }
    const StatisticsView& view() const { return view_; }

private:
    struct Bucket {
        bool used=false;
        uint64_t stamp=0;
        double time=0,damage=0,experience=0;
        long double penya=0,hits=0,misses=0,critical=0;
        unsigned xpPulses=0;
    };
    std::array<Bucket,301> buckets_{};
    StatisticsSample last_{};
    StatisticsView view_{};
    bool initialized_=false,xpRateInitialized_=false;
    double start_=0,lastObserved_=0,refreshed_=-1e30;
    double firstXp_=-1,lastXp_=-1,lastCombat_=-1,lastActivity_=-1,smoothedXp_=0;
    static double finite(double value) { return std::isfinite(value) ? std::max(0.,value) : 0; }
    static bool valid(const StatisticsSample& s) {
        return std::isfinite(s.damage) && s.damage>=0 && std::isfinite(s.experience) && s.experience>=0 &&
            std::isfinite(s.remainingExperience) && (s.remainingExperience>=0 || s.remainingExperience==-1) && s.criticalHits<=s.hits;
    }
    bool decreased(const StatisticsSample& s) const {
        return s.damage<last_.damage || s.experience<last_.experience || s.hits<last_.hits ||
            s.misses<last_.misses || s.criticalHits<last_.criticalHits || s.penya<last_.penya;
    }
    void clearRecent(double now) {
        buckets_={}; view_={}; start_=now; refreshed_=-1e30;
        firstXp_=lastXp_=lastCombat_=lastActivity_=-1;
        smoothedXp_=0; xpRateInitialized_=false;
    }
};
}
