#include "farm_session.hpp"
#include "history.hpp"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <cstring>

using namespace ftools;
namespace {
FarmSample source() {
    FarmSample s;
    s.stats={5000,1000,9000,100,10,20,4000,true,true};
    s.levelProgress=.1; s.experiencePercent=10; s.killedMobs=50;
    s.knowsKilledMobs=true; s.knownFields=1023;
    return s;
}
void gains(FarmSample& s) {
    s.stats.damage+=100; s.stats.experience+=10; s.stats.remainingExperience-=10;
    s.stats.hits+=3; s.stats.misses+=1; s.stats.criticalHits+=1;
    s.stats.penya+=5; s.killedMobs+=1; s.experiencePercent+=.1;
}
}
int main(int argc,char** argv) {
    assert(argc==2);
    FarmSession farm;
    auto s=source(); assert(farm.observe(s));
    assert(farm.phase()==FarmPhase::Idle && !farm.hasData());
    assert(!farm.pause(0) && !farm.resume(0) && !farm.stop(0,0));
    assert(farm.start(10,1000));
    assert(!farm.start(11,1001));
    auto delayed=s; delayed.stats.criticalHits+=1;
    assert(!farm.observe(delayed)); // a delayed crit cannot invent a new landed hit
    assert(farm.advance(20)); gains(s); assert(farm.observe(s));
    assert(farm.totals().stats.damage==100 && farm.seconds()==10);
    assert(farm.pause(20));
    assert(farm.advance(120)); gains(s); gains(s); assert(farm.observe(s));
    assert(farm.seconds()==10 && farm.totals().stats.damage==100);
    assert(farm.resume(120));
    assert(farm.advance(125)); gains(s); assert(farm.observe(s));
    auto stopped=farm.stop(130,120000);
    assert(stopped && stopped->activeSeconds==20);
    assert(stopped->damage==200 && stopped->experience==20 && stopped->penya==10);
    assert(stopped->hits==6 && stopped->misses==2 && stopped->criticalHits==2 && stopped->killedMobs==2);
    assert(stopped->capabilities==(1023u|FarmDataAvailable) && !farm.stop(131,121000));
    gains(s); assert(farm.observe(s));
    assert(farm.totals().stats.damage==200); // stopped session is immutable
    assert(farm.start(200,200000));
    assert(farm.totals().stats.damage==0 && farm.seconds()==0);
    s=source(); assert(farm.advance(201) && farm.observe(s)); // source reset is a new baseline
    gains(s); assert(farm.advance(202) && farm.observe(s));
    assert(farm.totals().stats.damage==100 && farm.totals().killedMobs==1);
    assert(!farm.advance(201));
    auto reversedClock=farm.stop(203,1);
    assert(reversedClock && reversedClock->endedMs==reversedClock->startedMs);

    FarmSession unknown;
    assert(unknown.start(0,1));
    auto empty=unknown.stop(5,5000);
    assert(empty && empty->activeSeconds==5 && empty->capabilities==0);

    FarmSession overflow;
    FarmSample raw; raw.knownFields=1023; raw.stats.knowsMisses=true;
    assert(overflow.observe(raw) && overflow.start(0,1));
    raw.stats.penya=std::numeric_limits<uint64_t>::max();
    assert(overflow.advance(1) && overflow.observe(raw));
    raw.stats.penya=0; assert(overflow.advance(2) && overflow.observe(raw));
    raw.stats.penya=1; assert(!overflow.observe(raw));
    assert(overflow.totals().stats.penya==std::numeric_limits<uint64_t>::max());

    // Wallet debits have their own baseline; they never subtract gross receipts.
    FarmSession spending; auto wallet=source(); wallet.knownFields|=FarmMoneySpent; wallet.penyaSpent=100;
    assert(spending.observe(wallet) && spending.start(0,1));
    wallet.stats.penya+=50; wallet.penyaSpent+=20;
    assert(spending.advance(1) && spending.observe(wallet));
    assert(spending.totals().stats.penya==50 && spending.totals().penyaSpent==20);
    assert(spending.pause(1)); wallet.penyaSpent+=900;
    assert(spending.advance(10) && spending.observe(wallet) && spending.resume(10));
    wallet.penyaSpent+=30; assert(spending.advance(11) && spending.observe(wallet));
    assert(spending.totals().penyaSpent==50);
    spending.rebaseSource(); wallet.penyaSpent=9000; assert(spending.observe(wallet));
    wallet.penyaSpent+=7; assert(spending.advance(12) && spending.observe(wallet));
    auto spentRecord=spending.stop(12,12000); assert(spentRecord && spentRecord->penyaSpent==57);
    assert((spentRecord->capabilities&FarmMoneySpent) && spentRecord->penya==50);
    FarmSession expenseOverflow; FarmSample expense; expense.knownFields=FarmMoneySpent;
    assert(expenseOverflow.observe(expense) && expenseOverflow.start(0,1));
    expense.penyaSpent=UINT64_MAX; assert(expenseOverflow.observe(expense));
    expense.penyaSpent=0; assert(expenseOverflow.observe(expense));
    expense.penyaSpent=1; assert(!expenseOverflow.observe(expense));
    assert(expenseOverflow.totals().penyaSpent==UINT64_MAX);

    // A temporarily unknown crit stream must not discard other source deltas.
    FarmSession partial;
    auto p=source(); partial.observe(p); partial.start(0,1);
    gains(p); p.knownFields&=~FarmCriticals; p.stats.criticalHits=0; p.stats.knowsCriticals=false;
    assert(partial.advance(1) && partial.observe(p));
    assert(partial.totals().stats.experience==10 && partial.totals().stats.penya==5 && partial.totals().killedMobs==1);
    assert(!(partial.totals().knownFields&FarmCriticals));
    assert(partial.totals().knownFields&FarmExperience);
    p.stats.damage=0; p.stats.experience+=40;
    assert(partial.advance(2) && partial.observe(p));
    assert(partial.totals().stats.damage==100 && partial.totals().stats.experience==50);

    FarmSession combat;
    auto c=source(); c.knownFields=FarmKnownFields;
    c.incomingDamage=1000; c.incomingHits=10; c.dodges=2; c.blocks=3; c.incomingAttempts=12;
    c.peakHit=999;
    c.lootItems=1; c.loot[0].itemId=4482; c.loot[0].quantity=5;
    std::strcpy(c.loot[0].name.data(),"Камень");
    assert(combat.observe(c) && combat.start(0,1));
    gains(c); c.incomingDamage+=200; c.incomingHits+=2; c.dodges+=1; c.blocks+=1; c.incomingAttempts+=3;
    c.peakHit=1234;
    c.loot[0].quantity+=2;
    assert(combat.advance(10) && combat.observe(c));
    assert(combat.pause(10));
    c.incomingDamage+=800; c.incomingHits+=8; c.blocks+=2; c.incomingAttempts+=8;
    c.peakHit=99999;
    c.loot[0].quantity+=100;
    assert(combat.advance(100) && combat.observe(c));
    assert(combat.resume(100));
    c.incomingDamage+=100; c.incomingHits+=1; c.incomingAttempts+=1; c.loot[0].quantity+=3;
    c.peakHit=2000;
    assert(combat.advance(110) && combat.observe(c));
    auto defended=combat.stop(110,110000);
    assert(defended && defended->incomingDamage==300 && defended->incomingHits==3);
    assert(defended->dodges==1 && defended->blocks==1 && defended->incomingAttempts==4);
    assert(defended->lootItems==1 && defended->loot[0].quantity==5);
    assert(defended->peakHit==2000); // pre-start and paused peaks are excluded
    assert(std::string(defended->loot[0].name.data())=="Камень");
    auto impossible=c; impossible.blocks=impossible.incomingHits+1;
    assert(!combat.observe(impossible));
    impossible=c; impossible.lootItems=2; impossible.loot[1]=impossible.loot[0];
    assert(!combat.observe(impossible));
    combat.rebaseSource(); assert(combat.observe(source()));

    auto root=std::filesystem::path(argv[1]); std::filesystem::create_directories(root);
    auto path=root/"history.tsv";
    FarmHistory records{*stopped};
    records[0].penya=std::numeric_limits<uint64_t>::max();
    assert(saveHistory(path,records));
    auto loaded=loadHistory(path);
    assert(loaded && loaded->size()==1 && (*loaded)[0].penya==records[0].penya);
    assert((*loaded)[0].activeSeconds==20 && (*loaded)[0].killedMobs==2);
    assert(!saveHistory(root,records)); // failure does not destroy the valid history
    assert(loadHistory(path)->at(0).penya==records[0].penya);
    for(uint64_t i=0;i<120;++i) {
        auto record=*stopped; record.startedMs=i; record.endedMs=i+1; appendHistory(records,record);
    }
    assert(records.size()==121 && records.front().startedMs==stopped->startedMs);
    assert(saveHistory(path,records) && loadHistory(path)->size()==121); // old records are retained
    auto another=records;
    auto recordA=*stopped; recordA.startedMs=500001; recordA.endedMs=500002;
    auto recordB=*stopped; recordB.startedMs=500003; recordB.endedMs=500004;
    appendHistory(records,recordA); assert(mergeHistory(path,records));
    appendHistory(another,recordB); assert(mergeHistory(path,another));
    assert(loadHistory(path)->size()==123); // a stale second client does not overwrite the first
    auto detailedPath=root/"detailed.tsv";
    assert(saveHistory(detailedPath,FarmHistory{*defended}));
    const auto detailed=loadHistory(detailedPath);
    assert(detailed && detailed->at(0)==*defended);
    auto exactExpense=*spentRecord; exactExpense.penyaSpent=UINT64_MAX;
    assert(saveHistory(detailedPath,FarmHistory{exactExpense}));
    assert(loadHistory(detailedPath)->at(0)==exactExpense);
    auto fullLoot=*defended; fullLoot.lootItems=128;
    for(uint32_t i=0;i<128;++i) {
        fullLoot.loot[i].itemId=i+1; fullLoot.loot[i].quantity=std::numeric_limits<uint64_t>::max();
        fullLoot.loot[i].name.fill('x'); fullLoot.loot[i].name.back()=0;
    }
    assert(saveHistory(detailedPath,FarmHistory{fullLoot}));
    assert(loadHistory(detailedPath)->at(0)==fullLoot); // no truncated loot/name rows
    {
        std::ofstream file(path); file<<"FTools farm history\t1\n1\t2\t1\t100\t10\t0.1\t50\t3\t1\t1\t1\t2047\n";
    }
    const auto legacyHistory=loadHistory(path);
    assert(legacyHistory && legacyHistory->at(0).capabilities==(1023u|FarmDataAvailable));
    {
        std::ofstream file(path); file<<"FTools farm history\t2\n1\t2\t1\t100\t10\t0.1\t50\t3\t1\t1\t1\t2147484671\n";
    }
    const auto version2=loadHistory(path);
    assert(version2 && version2->at(0).lootItems==0 && version2->at(0).incomingDamage==0);
    assert(!(version2->at(0).capabilities&FarmIncomingDamage));
    {
        std::ofstream file(path); file<<"FTools farm history\t3\n1\t2\t1\t100\t10\t0.1\t50\t3\t1\t1\t1\t2147614719\t0\t0\t0\t0\t0\t0\t0\n";
    }
    const auto version3=loadHistory(path);
    assert(version3 && !(version3->at(0).capabilities&FarmMoneySpent) && version3->at(0).penyaSpent==0);
    assert(saveHistory(path,*version3) && loadHistory(path)->at(0)==version3->at(0));
    {
        std::ofstream file(path); file<<"FTools farm history\t3\n1\t2\t1\t100\t10\t0.1\t50\t3\t1\t1\t1\t32768\t0\t0\t0\t0\t0\t0\t1\t44\t1\tff\n";
    }
    assert(!loadHistory(path)); // invalid UTF-8 in an item name is not rendered/saved
    {
        std::ofstream file(path); file<<"unsupported format\n";
    }
    assert(!loadHistory(path));
    assert(!mergeHistory(path,records)); // unsupported history is preserved
    assert(!loadHistory(root));
    std::cout<<"Manual session boundaries, pauses, source resets, overflow, exact history round-trip, limits and failed saves passed\n";
}
