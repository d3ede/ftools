#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>

namespace ftools {
// A bounded recent XP/kill average, independent of pace and session storage.
// XP packets carry no reward reason, so this remains an estimate.
class MobLevelEstimate {
public:
    bool observe(double now,double experience,uint64_t kills,double remaining,bool countersKnown) {
        if(!std::isfinite(now) || now<0 || now>=static_cast<double>(UINT64_MAX) ||
           !std::isfinite(experience) || experience<0 || !std::isfinite(remaining) ||
           (remaining<0 && remaining!=-1) || (initialized_ && now<time_)) return false;
        if(!countersKnown) { *this={}; return true; }
        if(!initialized_ || experience<experience_ || kills<kills_) {
            *this={}; initialized_=true; time_=now; experience_=experience; kills_=kills;
            remaining_=remaining; return true;
        }
        const long double xp=static_cast<long double>(experience)-experience_;
        const long double killed=kills-kills_;
        if(xp>0 || killed>0) {
            const auto stamp=static_cast<uint64_t>(std::floor(now));
            auto& bucket=buckets_[stamp%buckets_.size()];
            if(!bucket.used || bucket.stamp!=stamp) bucket={true,stamp,now,0,0};
            bucket.time=now; bucket.experience+=xp; bucket.kills+=killed;
        }
        time_=now; experience_=experience; kills_=kills; remaining_=remaining;
        return true;
    }
    std::optional<uint64_t> remainingMobs() const {
        if(!initialized_ || remaining_<0) return std::nullopt;
        if(remaining_==0) return 0;
        long double xp=0,kills=0;
        for(const auto& bucket:buckets_) {
            if(!bucket.used || time_-bucket.time>=300) continue;
            xp+=bucket.experience; kills+=bucket.kills;
        }
        if(xp<=0 || kills<=0) return std::nullopt;
        const long double count=std::ceil(static_cast<long double>(remaining_)/xp*kills);
        if(!std::isfinite(count) || count<0 || count>static_cast<long double>(UINT64_MAX)) return std::nullopt;
        return static_cast<uint64_t>(count);
    }
private:
    struct Bucket { bool used=false; uint64_t stamp=0; double time=0; long double experience=0,kills=0; };
    std::array<Bucket,301> buckets_{};
    bool initialized_=false;
    double time_=0,experience_=0,remaining_=-1;
    uint64_t kills_=0;
};
// Source-independent cumulative totals. Unknown remaining XP is deliberately
// distinct from zero; legacy adapters cannot invent an ETA or a miss rate.
struct StatisticsSample {
    double damage=0, experience=0, remainingExperience=-1;
    uint64_t hits=0, misses=0, criticalHits=0, penya=0;
    bool knowsMisses=false;
    bool knowsCriticals=true;
    uint64_t blockedHits=0, unknownOutcomeHits=0;
    bool knowsOutcomes=false;
};
enum class EtaState { Unknown, Learning, Ready, Idle };
struct StatisticsView {
    double dps=0, experiencePerHour=0, penyaPerHour=0;
    double hitPercent=0, missPercent=0, criticalPercent=0;
    double etaSeconds=0;
    bool accuracyAvailable=false, criticalAvailable=false;
    double criticalMaxPercent=0, blockPercent=0, blockMaxPercent=0;
    uint64_t hits=0, misses=0, criticalHits=0, blockedHits=0, unknownOutcomeHits=0;
    bool blockAvailable=false;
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
        if(!initialized_ || decreased(sample) || sample.knowsMisses!=last_.knowsMisses ||
           sample.knowsOutcomes!=last_.knowsOutcomes ||
           (sample.knowsCriticals!=last_.knowsCriticals && !sample.knowsOutcomes)) {
            *this=RollingStatistics{};
            initialized_=true; start_=lastObserved_=now; last_=sample;
            return true;
        }
        const auto hits=sample.hits-last_.hits, misses=sample.misses-last_.misses;
        const auto critical=sample.criticalHits-last_.criticalHits;
        const auto blocked=sample.blockedHits-last_.blockedHits, unknown=sample.unknownOutcomeHits-last_.unknownOutcomeHits;
        if(critical>hits) return false; // atomic source counts, not delayed critical corrections
        if(sample.knowsOutcomes && (unknown>hits || critical>hits-unknown || blocked>hits-unknown)) return false;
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
            b.hits+=hits; b.misses+=misses; b.critical+=critical;
            b.blocked+=blocked; b.unknown+=unknown;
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
        long double damage=0,xp=0,penya=0;
        uint64_t hits=0,misses=0,critical=0,blocked=0,unknown=0;
        unsigned xpPulses=0;
        for(const auto& b:buckets_) {
            const double age=now-b.time;
            if(!b.used || age<0 || age>=WindowSeconds) continue;
            // Smooth rates by age; outcome frequencies use actual window counts.
            const double weight=1-age/WindowSeconds;
            damage+=b.damage*weight; xp+=b.experience*weight; penya+=b.penya*weight;
            hits+=b.hits; misses+=b.misses; critical+=b.critical;
            blocked+=b.blocked; unknown+=b.unknown;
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
        const auto attempts=static_cast<long double>(hits)+misses;
        view_.accuracyAvailable=last_.knowsMisses && combat && attempts>0;
        view_.criticalAvailable=(last_.knowsCriticals || last_.knowsOutcomes) && combat && hits>0;
        view_.blockAvailable=last_.knowsOutcomes && last_.knowsMisses && combat && attempts>0;
        view_.hits=hits; view_.misses=misses; view_.criticalHits=critical;
        view_.blockedHits=blocked; view_.unknownOutcomeHits=last_.knowsOutcomes ? unknown : 0;
        view_.hitPercent=view_.accuracyAvailable ? std::clamp(static_cast<double>(100.L*hits/attempts),0.,100.) : 0;
        view_.missPercent=view_.accuracyAvailable ? 100-view_.hitPercent : 0;
        view_.criticalPercent=view_.criticalAvailable ? std::clamp(static_cast<double>(100.L*critical/hits),0.,100.) : 0;
        view_.criticalMaxPercent=view_.criticalAvailable ? std::clamp(static_cast<double>(100.L*(critical+view_.unknownOutcomeHits)/hits),0.,100.) : 0;
        view_.blockPercent=view_.blockAvailable ? std::clamp(static_cast<double>(100.L*blocked/attempts),0.,100.) : 0;
        view_.blockMaxPercent=view_.blockAvailable ? std::clamp(static_cast<double>(100.L*(blocked+view_.unknownOutcomeHits)/attempts),0.,100.) : 0;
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
        long double penya=0;
        uint64_t hits=0,misses=0,critical=0,blocked=0,unknown=0;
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
            std::isfinite(s.remainingExperience) && (s.remainingExperience>=0 || s.remainingExperience==-1) && s.criticalHits<=s.hits &&
            (!s.knowsOutcomes || (s.unknownOutcomeHits<=s.hits && s.criticalHits<=s.hits-s.unknownOutcomeHits &&
             s.blockedHits<=s.hits-s.unknownOutcomeHits));
    }
    bool decreased(const StatisticsSample& s) const {
        return s.damage<last_.damage || s.experience<last_.experience || s.hits<last_.hits ||
            s.misses<last_.misses || s.criticalHits<last_.criticalHits || s.penya<last_.penya ||
            s.blockedHits<last_.blockedHits || s.unknownOutcomeHits<last_.unknownOutcomeHits;
    }
    void clearRecent(double now) {
        buckets_={}; view_={}; start_=now; refreshed_=-1e30;
        firstXp_=lastXp_=lastCombat_=lastActivity_=-1;
        smoothedXp_=0; xpRateInitialized_=false;
    }
};
}
