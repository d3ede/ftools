#include "statistics.hpp"
#include "farm_session.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
#include <limits>

using namespace ftools;
namespace {
StatisticsSample sample() {
    StatisticsSample s; s.knowsMisses=true; s.remainingExperience=100000;
    return s;
}
void gain(StatisticsSample& s) {
    s.damage+=100; s.experience+=10; s.remainingExperience-=10;
    s.hits+=8; s.misses+=2; s.criticalHits+=2; s.penya+=1000;
}
bool close(double a,double b,double epsilon=.001) { return std::abs(a-b)<epsilon; }
}
int main() {
    RollingStatistics stats;
    auto s=sample(); assert(stats.observe(0,s)); stats.update(0);
    for(int t=1;t<=120;++t) { gain(s); assert(stats.observe(t,s)); stats.update(t); }
    auto active=stats.view();
    assert(active.accuracyAvailable && active.criticalAvailable);
    assert(close(active.hitPercent,80) && close(active.missPercent,20));
    assert(close(active.hitPercent+active.missPercent,100));
    assert(close(active.criticalPercent,25)); // denominator is landed hits
    assert(std::abs(active.dps-100)<1);
    assert(std::abs(active.experiencePerHour-36000)<500);
    assert(active.etaState==EtaState::Ready);
    assert(std::fmod(active.etaSeconds,30)==0);
    assert(std::abs(active.etaSeconds-s.remainingExperience/10)<180);
    // Publish at most every five seconds even when new source samples arrive.
    assert(stats.observe(121,s));
    assert(stats.update(124.99).dps==active.dps);
    double previousDps=active.dps,previousXp=active.experiencePerHour;
    for(int t=125;t<=420;t+=5) {
        // A heartbeat with unchanged totals is idle, not a new combat event.
        assert(stats.observe(t,s));
        auto view=stats.update(t);
        assert(view.dps<=previousDps+.0001 && view.experiencePerHour<=previousXp+.0001);
        previousDps=view.dps; previousXp=view.experiencePerHour;
        if(t<420) {
            assert(view.accuracyAvailable);
            assert(close(view.hitPercent,80)); // do not invent declining accuracy on AFK
        }
    }
    assert(stats.view().dps==0 && stats.view().experiencePerHour==0);
    assert(!stats.view().accuracyAvailable && !stats.view().criticalAvailable);
    assert(stats.view().etaState==EtaState::Idle);
    // Resuming after AFK starts a new recent window, retaining cumulative totals.
    s.misses+=1;
    assert(stats.observe(500,s));
    auto resumed=stats.update(500);
    assert(resumed.accuracyAvailable && resumed.hitPercent==0 && resumed.missPercent==100);
    assert(!resumed.criticalAvailable);

    RollingStatistics warm;
    s=sample(); warm.observe(0,s); warm.update(0);
    for(int t=1;t<=30;++t) { gain(s); warm.observe(t,s); warm.update(t); }
    assert(warm.view().etaState==EtaState::Learning);
    for(int t=31;t<=35;++t) { gain(s); warm.observe(t,s); warm.update(t); }
    assert(warm.view().etaState==EtaState::Ready);
    const double beforeLevel=warm.view().etaSeconds;
    s.remainingExperience=500000; // crossed a level: source supplies new requirement
    assert(warm.observe(40,s)); warm.update(40);
    assert(warm.view().etaSeconds>beforeLevel);

    RollingStatistics weighted;
    s=sample(); weighted.observe(0,s);
    s.misses=10; weighted.observe(1,s); weighted.update(1);
    s.hits=10; s.criticalHits=5; weighted.observe(101,s);
    const auto early=weighted.update(101).hitPercent;
    const auto later=weighted.update(201).hitPercent;
    assert(later>early && later<100); // old misses lose influence gradually
    assert(weighted.update(301).hitPercent==100);
    assert(!weighted.update(401).accuracyAvailable);

    // Legacy snapshots must not imply zero misses or manufacture remaining XP.
    RollingStatistics legacy;
    s=sample(); s.knowsMisses=false; s.remainingExperience=-1;
    legacy.observe(0,s); gain(s); s.remainingExperience=-1; legacy.observe(10,s);
    assert(!legacy.update(10).accuracyAvailable);
    assert(legacy.view().criticalAvailable && legacy.view().etaState==EtaState::Unknown);
    RollingStatistics partial;
    s=sample(); s.knowsCriticals=false;
    partial.observe(0,s); gain(s); partial.observe(10,s);
    assert(!partial.update(10).criticalAvailable); // absent capability is not 0% crits

    RollingStatistics sparse;
    s=sample(); sparse.observe(0,s); gain(s); sparse.observe(1,s);
    sparse.update(60);
    assert(sparse.view().etaState==EtaState::Learning); // one gain is insufficient
    const auto old=s;
    s.criticalHits=s.hits+1; assert(!sparse.observe(61,s));
    s=old; s.remainingExperience=-2; assert(!sparse.observe(61,s));
    s=old; s.damage=std::numeric_limits<double>::quiet_NaN(); assert(!sparse.observe(61,s));
    assert(!sparse.observe(-1,old));
    assert(!sparse.observe(0,old)); // out-of-order timestamp
    s=sample(); assert(sparse.observe(62,s)); // counter reset clears recent state
    assert(sparse.update(62).dps==0 && !sparse.view().accuracyAvailable);
    // Long pauses work without iterating every missing second or relying on FPS.
    assert(sparse.update(360000).experiencePerHour==0);
    RollingStatistics boundary;
    s=sample(); boundary.observe(0,s); boundary.update(0);
    gain(s); boundary.observe(1,s);
    assert(boundary.update(1).experiencePerHour==0);
    assert(boundary.update(1,true).experiencePerHour>0); // explicit pause/stop publishes a short session
    // Live combat uses wall time and raw counters, independently of farm controls.
    RollingStatistics liveCombat; FarmSession farm; FarmSample raw;
    raw.knownFields=FarmDamage|FarmHits|FarmMisses|FarmCriticals; raw.stats.knowsMisses=true;
    auto combatSample=[&](int t) {
        assert(farm.advance(t) && farm.observe(raw));
        assert(liveCombat.observe(t,raw.stats));liveCombat.update(t);
    };
    combatSample(0);
    for(int t=1;t<=10;++t){raw.stats.damage+=100;++raw.stats.hits;combatSample(t);}
    assert(!farm.hasData() && liveCombat.view().dps>0);
    assert(farm.start(10,1));
    for(int t=11;t<=20;++t){raw.stats.damage+=100;++raw.stats.hits;combatSample(t);}
    assert(farm.totals().stats.damage==1000 && farm.pause(20));
    for(int t=21;t<=30;++t){raw.stats.damage+=100;++raw.stats.hits;combatSample(t);}
    assert(liveCombat.view().dps>0 && farm.totals().stats.damage==1000 && farm.seconds()==10);
    assert(farm.stop(30,2));
    for(int t=31;t<=40;++t){raw.stats.damage+=100;++raw.stats.hits;combatSample(t);}
    assert(liveCombat.view().dps>0 && farm.totals().stats.damage==1000);
    std::cout<<"Rolling rates, smoothing, ETA, misses/crit denominators, AFK decay, resets and legacy compatibility passed\n";
}
