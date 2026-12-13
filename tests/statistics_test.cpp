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
    {
        MobLevelEstimate mobs;
        assert(!mobs.remainingMobs());
        assert(mobs.observe(0,1000,10,10000,true));
        assert(!mobs.remainingMobs()); // Baseline is not an observed reward.
        assert(mobs.observe(1,1100,11,9900,true));
        assert(mobs.remainingMobs()==99);
        assert(mobs.observe(2,1300,13,9701,true));
        assert(mobs.remainingMobs()==98); // Always round up, even by one XP.
        assert(mobs.observe(3,1300,13,50000,true));
        assert(mobs.remainingMobs()==500); // New level target, same XP per mob.
        assert(mobs.observe(4,1300,13,0,true));
        assert(mobs.remainingMobs()==0);
        assert(mobs.observe(5,1300,13,-1,true));
        assert(!mobs.remainingMobs());
        assert(!mobs.observe(4,1400,14,100,true)); // Rejected time cannot alter state.
        assert(!mobs.observe(6,std::numeric_limits<double>::infinity(),14,100,true));
        assert(mobs.observe(301,1300,13,9700,true));
        assert(mobs.remainingMobs()==97); // Only the later two mobs remain.
        assert(mobs.observe(302,1300,13,9700,true));
        assert(!mobs.remainingMobs()); // Stale pace does not invent a result.
        assert(mobs.observe(303,1800,14,9200,true));
        assert(mobs.remainingMobs()==19); // Adapts to a new mob/XP bonus.
        assert(mobs.observe(304,1800,14,9200,false));
        assert(!mobs.remainingMobs());
        assert(mobs.observe(305,2000,20,9000,true));
        assert(!mobs.remainingMobs()); // Missing capabilities establish a fresh baseline.
        assert(mobs.observe(306,2100,21,8900,true));
        assert(mobs.remainingMobs()==89);
        assert(mobs.observe(307,0,0,10000,true));
        assert(!mobs.remainingMobs()); // Counter/session reset.
        assert(mobs.observe(308,100,0,9900,true));
        assert(!mobs.remainingMobs()); // XP alone is insufficient.
        assert(mobs.observe(309,100,1,9900,true));
        assert(mobs.remainingMobs()==99); // Separate XP/death polls still pair.
        assert(mobs.observe(610,100,1,9900,true));
        assert(!mobs.remainingMobs());
        assert(mobs.observe(611,100,2,9900,true));
        assert(!mobs.remainingMobs()); // Kills without XP are insufficient.
        MobLevelEstimate huge;
        assert(huge.observe(0,0,0,1e300,true));
        assert(huge.observe(1,1,UINT64_MAX,1e300,true));
        assert(!huge.remainingMobs()); // Never cast an overflowing estimate.
        MobLevelEstimate paused;
        assert(paused.observe(0,0,0,1000,true));
        assert(paused.observe(10,100,1,900,true));
        assert(paused.observe(10,100,1,900,true)); // Paused active clock remains stable.
        assert(paused.remainingMobs()==9);
    }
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
    assert(early==50 && later==50); // actual frequencies stay stable until events expire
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

    RollingStatistics outcomes;
    {
        RollingStatistics overlap;StatisticsSample both;both.knowsOutcomes=both.knowsMisses=true;
        assert(overlap.observe(0,both));both.hits=both.criticalHits=both.blockedHits=100;
        assert(overlap.observe(1,both));const auto view=overlap.update(1,true);
        assert(view.criticalPercent==100 && view.blockPercent==100 && view.hitPercent==100);
    }
    s=sample(); s.knowsOutcomes=true;
    assert(outcomes.observe(0,s)); outcomes.update(0);
    s.hits=10; s.misses=2; s.criticalHits=3; s.blockedHits=2;
    assert(outcomes.observe(1,s)); const auto exact=outcomes.update(1,true);
    assert(exact.hits==10 && exact.misses==2 && exact.criticalHits==3 && exact.blockedHits==2);
    assert(exact.blockAvailable && exact.criticalAvailable && exact.criticalPercent==30 && exact.criticalMaxPercent==30);
    assert(close(exact.blockPercent,100.*2/12) && exact.blockMaxPercent==exact.blockPercent);
    // Missing finishing flags widen bounds, without clearing accuracy or the DPS window.
    s.hits+=2; s.unknownOutcomeHits=2; s.knowsCriticals=false; s.damage=1200;
    assert(outcomes.observe(2,s)); const auto uncertain=outcomes.update(2,true);
    assert(uncertain.hits==12 && uncertain.unknownOutcomeHits==2 && uncertain.dps>0);
    assert(uncertain.criticalAvailable && uncertain.blockAvailable && uncertain.accuracyAvailable);
    assert(uncertain.criticalPercent==25 && close(uncertain.criticalMaxPercent,100.*5/12));
    assert(close(uncertain.blockPercent,100.*2/14) && close(uncertain.blockMaxPercent,100.*4/14));
    auto invalid=s; invalid.unknownOutcomeHits=13; assert(!outcomes.observe(3,invalid));
    invalid=s; invalid.blockedHits=11; assert(!outcomes.observe(3,invalid));
    invalid=s; ++invalid.criticalHits; assert(!outcomes.observe(3,invalid)); // delayed correction cannot fabricate an attack
    assert(outcomes.view().hits==12);
    // Fresh known hits after old unknown hits expire recover an exact percentage.
    s.hits+=4; s.criticalHits+=2; s.blockedHits+=1; s.damage+=400;
    assert(outcomes.observe(299,s)); const auto recovered=outcomes.update(303,true);
    assert(recovered.hits==4 && recovered.misses==0 && recovered.unknownOutcomeHits==0);
    assert(recovered.criticalPercent==50 && recovered.criticalMaxPercent==50 && recovered.blockPercent==25);
    assert(!outcomes.update(599,true).blockAvailable && !outcomes.view().criticalAvailable);
    assert(outcomes.view().hits==0 && outcomes.view().unknownOutcomeHits==0);
    // All finishing hits are unknown: honest 0–100% bounds, never false zeroes.
    RollingStatistics unknownOnly; s=sample(); s.knowsOutcomes=true;
    assert(unknownOnly.observe(0,s)); s.hits=1;s.unknownOutcomeHits=1;s.knowsCriticals=false;
    assert(unknownOnly.observe(1,s)); const auto unknownView=unknownOnly.update(1,true);
    assert(unknownView.criticalAvailable && unknownView.criticalPercent==0 && unknownView.criticalMaxPercent==100);
    assert(unknownView.blockAvailable && unknownView.blockPercent==0 && unknownView.blockMaxPercent==100);
    RollingStatistics missesOnly; s=sample(); s.knowsOutcomes=true;
    assert(missesOnly.observe(0,s)); s.misses=4;
    assert(missesOnly.observe(1,s)); const auto missesView=missesOnly.update(1,true);
    assert(missesView.missPercent==100 && !missesView.criticalAvailable);
    assert(missesView.blockAvailable && missesView.blockPercent==0 && missesView.blockMaxPercent==0);
    // Integer counts and percentages remain valid beyond the uint64 multiplication limit.
    RollingStatistics large; s=sample(); s.knowsOutcomes=true; assert(large.observe(0,s));
    s.hits=UINT64_MAX;s.criticalHits=UINT64_MAX/2;s.blockedHits=UINT64_MAX/4;
    assert(large.observe(1,s)); const auto largeView=large.update(1,true);
    assert(close(largeView.criticalPercent,50) && close(largeView.blockPercent,25));
    s.misses=UINT64_MAX; assert(large.observe(2,s)); const auto bothLarge=large.update(2,true);
    assert(close(bothLarge.hitPercent,50) && close(bothLarge.missPercent,50) && close(bothLarge.blockPercent,12.5));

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
