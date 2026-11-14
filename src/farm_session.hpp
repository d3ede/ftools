#pragma once
#include "statistics.hpp"
#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>
#include <array>
#include <cstring>
#include <compare>

namespace ftools {
inline constexpr uint32_t FarmDataAvailable=0x80000000u;
inline constexpr uint32_t FarmKnownFields=262143u;
enum FarmField : uint32_t {
    FarmMisses=1, FarmCriticals=2, FarmTarget=4, FarmKills=8,
    FarmDamage=16, FarmExperience=32, FarmMoney=64, FarmHits=128,
    FarmProgress=256, FarmXpPercent=512, FarmIncomingDamage=1024,
    FarmIncomingHits=2048, FarmDodges=4096, FarmBlocks=8192,
    FarmIncomingAttempts=16384, FarmLoot=32768, FarmPeak=65536, FarmMoneySpent=131072
};
struct FarmLootItem {
    uint64_t itemId=0, quantity=0;
    std::array<char,128> name{};
    auto operator<=>(const FarmLootItem&) const=default;
};
inline bool validLootName(const std::array<char,128>& name) {
    const auto* end=static_cast<const char*>(std::memchr(name.data(),0,name.size()));
    if(!end) return false;
    const auto length=static_cast<size_t>(end-name.data());
    for(size_t i=0;i<length;) {
        const auto first=static_cast<unsigned char>(name[i]);
        if(first<0x20 || first==0x7f) return false;
        if(first<0x80) { ++i; continue; }
        unsigned bytes=0; uint32_t code=0;
        if(first>=0xc2 && first<=0xdf) { bytes=2; code=first&0x1f; }
        else if(first>=0xe0 && first<=0xef) { bytes=3; code=first&0x0f; }
        else if(first>=0xf0 && first<=0xf4) { bytes=4; code=first&7; }
        else return false;
        if(i+bytes>length) return false;
        for(unsigned j=1;j<bytes;++j) {
            const auto next=static_cast<unsigned char>(name[i+j]);
            if((next&0xc0)!=0x80) return false;
            code=(code<<6)|(next&0x3f);
        }
        if((bytes==3 && code<0x800) || (bytes==4 && code<0x10000) ||
           (code>=0xd800 && code<=0xdfff) || code>0x10ffff) return false;
        i+=bytes;
    }
    return true;
}
enum class FarmPhase { Idle, Running, Paused };
struct FarmSample {
    StatisticsSample stats;
    double levelProgress=0, experiencePercent=0;
    uint64_t killedMobs=0;
    bool knowsKilledMobs=false;
    uint32_t knownFields=0;
    uint64_t incomingDamage=0, incomingHits=0, dodges=0, blocks=0, incomingAttempts=0;
    std::array<FarmLootItem,128> loot{};
    uint32_t lootItems=0;
    double peakHit=0;
    uint64_t penyaSpent=0;
};
struct FarmRecord {
    uint64_t startedMs=0, endedMs=0;
    double activeSeconds=0, damage=0, experience=0, experiencePercent=0;
    uint64_t penya=0, hits=0, misses=0, criticalHits=0, killedMobs=0;
    uint32_t capabilities=0; // source known bits, plus FarmDataAvailable
    uint64_t incomingDamage=0, incomingHits=0, dodges=0, blocks=0, incomingAttempts=0;
    std::array<FarmLootItem,128> loot{};
    uint32_t lootItems=0;
    double peakHit=0;
    uint64_t penyaSpent=0;
    bool operator==(const FarmRecord&) const=default;
};
inline bool validFarmRecord(const FarmRecord& r) {
    if(!(r.endedMs>=r.startedMs && std::isfinite(r.activeSeconds) && r.activeSeconds>=0 &&
        std::isfinite(r.damage) && r.damage>=0 && std::isfinite(r.experience) && r.experience>=0 &&
        std::isfinite(r.experiencePercent) && r.experiencePercent>=0 && r.criticalHits<=r.hits &&
        !(r.capabilities&~(FarmKnownFields|FarmDataAvailable)) && r.lootItems<=r.loot.size() &&
        std::isfinite(r.peakHit) && r.peakHit>=0)) return false;
    auto known=[&](uint32_t fields) { return (r.capabilities&fields)==fields; };
    if(known(FarmIncomingHits|FarmIncomingAttempts) && r.incomingHits>r.incomingAttempts) return false;
    if(known(FarmDodges|FarmIncomingAttempts) && r.dodges>r.incomingAttempts) return false;
    if(known(FarmIncomingHits|FarmDodges|FarmIncomingAttempts) && r.incomingHits>r.incomingAttempts-r.dodges) return false;
    if(known(FarmBlocks|FarmIncomingHits) && r.blocks>r.incomingHits) return false;
    for(uint32_t i=0;i<r.lootItems;++i) {
        if(!r.loot[i].itemId || !r.loot[i].quantity || !validLootName(r.loot[i].name)) return false;
        for(uint32_t j=0;j<i;++j) if(r.loot[i].itemId==r.loot[j].itemId) return false;
    }
    return true;
}
class FarmSession {
public:
    bool rebaseClock(double now) {
        if(!std::isfinite(now) || now<clock_) return false;
        clock_=now; return true;
    }
    bool advance(double now) {
        if(!std::isfinite(now) || now<clock_) return false;
        if(phase_==FarmPhase::Running) seconds_+=now-clock_;
        clock_=now;
        return true;
    }
    bool start(double now,uint64_t utcMs) {
        if(phase_!=FarmPhase::Idle || !advance(now)) return false;
        totals_={}; seconds_=0; started_=utcMs; phase_=FarmPhase::Running;
        hasData_=hasSource_;
        if(hasSource_) metadata(latest_,true);
        return true;
    }
    bool pause(double now) {
        if(phase_!=FarmPhase::Running || !advance(now)) return false;
        phase_=FarmPhase::Paused; return true;
    }
    bool resume(double now) {
        if(phase_!=FarmPhase::Paused || !advance(now)) return false;
        phase_=FarmPhase::Running;
        if(hasSource_) metadata(latest_,false);
        return true;
    }
    std::optional<FarmRecord> checkpoint(uint64_t utcMs) const {
        if(phase_==FarmPhase::Idle) return std::nullopt;
        FarmRecord record{started_,std::max(started_,utcMs),seconds_,totals_.stats.damage,totals_.stats.experience,
            totals_.experiencePercent,totals_.stats.penya,totals_.stats.hits,totals_.stats.misses,
            totals_.stats.criticalHits,totals_.killedMobs,
            hasData_ ? (totals_.knownFields|FarmDataAvailable) : 0u};
        record.incomingDamage=totals_.incomingDamage; record.incomingHits=totals_.incomingHits;
        record.dodges=totals_.dodges; record.blocks=totals_.blocks; record.incomingAttempts=totals_.incomingAttempts;
        record.loot=totals_.loot; record.lootItems=totals_.lootItems;
        record.peakHit=totals_.peakHit;
        record.penyaSpent=totals_.penyaSpent;
        return record;
    }
    std::optional<FarmRecord> stop(double now,uint64_t utcMs) {
        if(phase_==FarmPhase::Idle || !advance(now)) return std::nullopt;
        const auto record=checkpoint(utcMs); phase_=FarmPhase::Idle; return record;
    }
    // Source baselines are deliberately empty on restore: offline changes must never become farm gains.
    bool restore(const FarmRecord& record,FarmPhase phase,double now) {
        if(phase_!=FarmPhase::Idle || (phase!=FarmPhase::Running && phase!=FarmPhase::Paused) ||
           !std::isfinite(now) || now<0 || !validFarmRecord(record)) return false;
        *this=FarmSession{}; clock_=now; phase_=phase; started_=record.startedMs; seconds_=record.activeSeconds;
        hasData_=(record.capabilities&FarmDataAvailable)!=0;
        totals_.stats.damage=record.damage; totals_.stats.experience=record.experience; totals_.stats.penya=record.penya;
        totals_.stats.hits=record.hits; totals_.stats.misses=record.misses; totals_.stats.criticalHits=record.criticalHits;
        totals_.experiencePercent=record.experiencePercent; totals_.killedMobs=record.killedMobs;
        totals_.knownFields=record.capabilities&FarmKnownFields&~(FarmProgress|FarmTarget);
        totals_.incomingDamage=record.incomingDamage; totals_.incomingHits=record.incomingHits;
        totals_.dodges=record.dodges; totals_.blocks=record.blocks; totals_.incomingAttempts=record.incomingAttempts;
        totals_.loot=record.loot; totals_.lootItems=record.lootItems; totals_.peakHit=record.peakHit;
        totals_.penyaSpent=record.penyaSpent;
        totals_.stats.knowsMisses=(totals_.knownFields&(FarmHits|FarmMisses))==(FarmHits|FarmMisses);
        totals_.stats.knowsCriticals=(totals_.knownFields&(FarmHits|FarmCriticals))==(FarmHits|FarmCriticals);
        totals_.knowsKilledMobs=(totals_.knownFields&FarmKills)!=0;
        return true;
    }
    bool observe(const FarmSample& sample) {
        const auto& s=sample.stats;
        if(!std::isfinite(s.damage) || s.damage<0 || !std::isfinite(s.experience) || s.experience<0 ||
           !std::isfinite(s.remainingExperience) || (s.remainingExperience<0 && s.remainingExperience!=-1) ||
           !std::isfinite(sample.experiencePercent) || sample.experiencePercent<0 ||
           !std::isfinite(sample.levelProgress) || sample.levelProgress<0 || sample.levelProgress>1 ||
           (sample.knownFields&~FarmKnownFields) || sample.lootItems>sample.loot.size() ||
           !std::isfinite(sample.peakHit) || sample.peakHit<0) return false;
        if(known(sample,FarmHits|FarmCriticals) && s.criticalHits>s.hits) return false;
        if(known(sample,FarmIncomingHits|FarmIncomingAttempts) && sample.incomingHits>sample.incomingAttempts) return false;
        if(known(sample,FarmDodges|FarmIncomingAttempts) && sample.dodges>sample.incomingAttempts) return false;
        if(known(sample,FarmIncomingHits|FarmDodges|FarmIncomingAttempts) && sample.incomingHits>sample.incomingAttempts-sample.dodges) return false;
        if(known(sample,FarmBlocks|FarmIncomingHits) && sample.blocks>sample.incomingHits) return false;
        for(uint32_t i=0;i<sample.lootItems;++i) {
            if(!sample.loot[i].itemId) return false;
            for(uint32_t j=0;j<i;++j) if(sample.loot[j].itemId==sample.loot[i].itemId) return false;
        }
        if(phase_==FarmPhase::Running && hasSource_) {
            if(knownBoth(sample,FarmHits|FarmCriticals) && s.hits>=latest_.stats.hits && s.criticalHits>=latest_.stats.criticalHits &&
               s.criticalHits-latest_.stats.criticalHits>s.hits-latest_.stats.hits) return false;
            auto next=totals_;
            auto realDelta=[&](uint32_t field,double& target,double value,double before) {
                if(!knownBoth(sample,field)) return;
                if(value<before) next.knownFields&=~field;
                else target+=value-before;
            };
            realDelta(FarmDamage,next.stats.damage,s.damage,latest_.stats.damage);
            realDelta(FarmExperience,next.stats.experience,s.experience,latest_.stats.experience);
            realDelta(FarmXpPercent,next.experiencePercent,sample.experiencePercent,latest_.experiencePercent);
            if(!std::isfinite(next.stats.damage) || !std::isfinite(next.stats.experience) || !std::isfinite(next.experiencePercent)) return false;
            auto accumulate=[&](uint32_t field,uint64_t& target,uint64_t value,uint64_t before) {
                if(!knownBoth(sample,field)) return true;
                if(value<before) { next.knownFields&=~field; return true; }
                return add(target,value-before);
            };
            if(!accumulate(FarmMoney,next.stats.penya,s.penya,latest_.stats.penya) ||
               !accumulate(FarmMoneySpent,next.penyaSpent,sample.penyaSpent,latest_.penyaSpent) ||
               !accumulate(FarmHits,next.stats.hits,s.hits,latest_.stats.hits) ||
               !accumulate(FarmMisses,next.stats.misses,s.misses,latest_.stats.misses) ||
               !accumulate(FarmKills,next.killedMobs,sample.killedMobs,latest_.killedMobs) ||
               !accumulate(FarmIncomingDamage,next.incomingDamage,sample.incomingDamage,latest_.incomingDamage) ||
               !accumulate(FarmIncomingHits,next.incomingHits,sample.incomingHits,latest_.incomingHits) ||
               !accumulate(FarmDodges,next.dodges,sample.dodges,latest_.dodges) ||
               !accumulate(FarmBlocks,next.blocks,sample.blocks,latest_.blocks) ||
               !accumulate(FarmIncomingAttempts,next.incomingAttempts,sample.incomingAttempts,latest_.incomingAttempts)) return false;
            if(s.hits>=latest_.stats.hits && !accumulate(FarmHits|FarmCriticals,next.stats.criticalHits,s.criticalHits,latest_.stats.criticalHits)) return false;
            if(knownBoth(sample,FarmLoot) && !accumulateLoot(next,sample)) return false;
            totals_=next;
        }
        if(phase_==FarmPhase::Running) {
            if(known(sample,FarmPeak)) totals_.peakHit=std::max(totals_.peakHit,sample.peakHit);
            metadata(sample,!hasData_); hasData_=true;
        }
        latest_=sample; hasSource_=true;
        return true;
    }
    FarmPhase phase() const { return phase_; }
    double seconds() const { return seconds_; }
    const FarmSample& totals() const { return totals_; }
    bool hasData() const { return hasData_; }
    void rebaseSource() { hasSource_=false; }
private:
    FarmPhase phase_=FarmPhase::Idle;
    FarmSample latest_{},totals_{};
    bool hasSource_=false,hasData_=false;
    double clock_=0,seconds_=0;
    uint64_t started_=0;
    static bool add(uint64_t& target,uint64_t value) {
        if(value>std::numeric_limits<uint64_t>::max()-target) return false;
        target+=value; return true;
    }
    static bool known(const FarmSample& sample,uint32_t fields) { return (sample.knownFields&fields)==fields; }
    bool knownBoth(const FarmSample& sample,uint32_t fields) const { return known(sample,fields) && known(latest_,fields); }
    bool accumulateLoot(FarmSample& next,const FarmSample& source) const {
        auto find=[](const FarmSample& sample,uint64_t id)->const FarmLootItem* {
            for(uint32_t i=0;i<sample.lootItems;++i) if(sample.loot[i].itemId==id) return &sample.loot[i];
            return nullptr;
        };
        for(uint32_t i=0;i<latest_.lootItems;++i) {
            const auto* current=find(source,latest_.loot[i].itemId);
            if(!current || current->quantity<latest_.loot[i].quantity) { next.knownFields&=~FarmLoot; return true; }
        }
        for(uint32_t i=0;i<source.lootItems;++i) {
            const auto& item=source.loot[i];
            const auto* before=find(latest_,item.itemId);
            const uint64_t delta=item.quantity-(before ? before->quantity : 0);
            uint32_t destination=0;
            while(destination<next.lootItems && next.loot[destination].itemId!=item.itemId) ++destination;
            if(!delta) {
                if(destination<next.lootItems && validLootName(item.name) && item.name[0]) next.loot[destination].name=item.name;
                continue;
            }
            if(destination==next.lootItems) {
                if(next.lootItems==next.loot.size()) return false;
                next.loot[next.lootItems++].itemId=item.itemId;
            }
            if(!add(next.loot[destination].quantity,delta)) return false;
            if(validLootName(item.name) && item.name[0]) next.loot[destination].name=item.name;
        }
        return true;
    }
    void metadata(const FarmSample& s,bool first) {
        totals_.levelProgress=s.levelProgress;
        totals_.stats.remainingExperience=s.stats.remainingExperience;
        constexpr uint32_t current=FarmProgress|FarmTarget;
        totals_.knownFields=first ? s.knownFields : ((totals_.knownFields&s.knownFields&~current)|(s.knownFields&current));
        totals_.stats.knowsMisses=(totals_.knownFields&(FarmHits|FarmMisses))==(FarmHits|FarmMisses);
        totals_.stats.knowsCriticals=(totals_.knownFields&(FarmHits|FarmCriticals))==(FarmHits|FarmCriticals);
        totals_.knowsKilledMobs=(totals_.knownFields&FarmKills)!=0;
    }
};
}
