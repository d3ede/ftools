#include "checkpoint.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
#include <windows.h>
#include <memory>
#include <vector>
using namespace ftools;
int main(int argc,char** argv) {
    if(argc==3 && std::string_view(argv[2])=="--second-client") {
        CheckpointSlot slot;
        const auto settings=std::filesystem::path(argv[1])/"settings.ini";
        assert(slot.acquire(settings,42));
        assert(slot.path()==settings.parent_path()/"characters/42/active-2.tsv");
        assert(!loadCheckpoint(slot.path()).value);
        return 0;
    }
    assert(argc==2); auto root=std::filesystem::path(argv[1]); std::filesystem::create_directories(root);
    FarmSession active; FarmSample sample; sample.knownFields=FarmKnownFields;
    sample.stats.knowsMisses=true; sample.stats.knowsCriticals=true; sample.stats.remainingExperience=10000;
    sample.lootItems=1; sample.loot[0].itemId=42; sample.loot[0].quantity=10;
    sample.penyaSpent=200;
    assert(active.observe(sample) && active.start(0,1000));
    sample.stats.damage=2000; sample.stats.experience=300; sample.stats.hits=5; sample.stats.criticalHits=1; sample.stats.penya=500;
    sample.incomingHits=2; sample.incomingAttempts=3; sample.dodges=1; sample.blocks=1; sample.incomingDamage=150;
    sample.loot[0].quantity=12; sample.peakHit=900;
    sample.penyaSpent=250;
    assert(active.advance(42) && active.observe(sample));
    const auto record=active.checkpoint(2000); assert(record && active.phase()==FarmPhase::Running);
    assert(record->activeSeconds==42 && record->loot[0].quantity==2);
    assert(record->penyaSpent==50);
    auto path=root/"active-1.tsv";
    assert(saveCheckpoint(path,{1,CheckpointPhase::Running,*record}));
    auto loaded=loadCheckpoint(path); assert(loaded.ok && loaded.value && loaded.value->record==*record && loaded.value->characterId==1);
    FarmSession restored;
    assert(restored.restore(loaded.value->record,FarmPhase::Running,5000));
    assert(restored.seconds()==42);
    sample.stats.damage=100000; sample.stats.experience=9000; sample.stats.hits=900; sample.stats.criticalHits=50;
    sample.stats.penya=99999; sample.loot[0].quantity=99; sample.peakHit=0;
    sample.penyaSpent=100000;
    assert(restored.observe(sample));
    assert(restored.totals().stats.damage==2000 && restored.totals().stats.penya==500 && restored.totals().loot[0].quantity==2);
    assert(restored.totals().penyaSpent==50);
    assert(restored.rebaseClock(6000) && restored.seconds()==42);
    assert(restored.advance(6005)); sample.stats.damage+=100; sample.stats.experience+=20; sample.stats.penya+=10;
    sample.stats.hits+=1; sample.loot[0].quantity+=1;
    sample.penyaSpent+=20;
    assert(restored.observe(sample) && restored.seconds()==47 && restored.totals().stats.damage==2100);
    assert(restored.totals().stats.experience==320 && restored.totals().loot[0].quantity==3);
    assert(restored.totals().penyaSpent==70);
    assert(restored.totals().knownFields&FarmTarget);
    // A source gap invalidates coverage, not already saved totals. Reconnection
    // must not relabel incomplete lifetime counters as complete.
    auto partial=*record;
    partial.capabilities=FarmDataAvailable|FarmProgress|FarmTarget;
    FarmSession partialRestore;
    assert(partialRestore.restore(partial,FarmPhase::Running,7000));
    assert(partialRestore.observe(sample));
    assert(partialRestore.totals().stats.damage==record->damage && partialRestore.totals().killedMobs==record->killedMobs);
    assert(!(partialRestore.totals().knownFields&FarmDamage));
    const auto partialSaved=partialRestore.checkpoint(8000);
    assert(partialSaved && partialSaved->damage==record->damage && !(partialSaved->capabilities&FarmDamage));
    assert(restored.pause(6005)); const auto paused=restored.checkpoint(7000);
    assert(paused && saveCheckpoint(path,{1,CheckpointPhase::Paused,*paused}));
    FarmSession pausedAgain;
    assert(pausedAgain.restore(*paused,FarmPhase::Paused,9000) && pausedAgain.advance(10000));
    assert(pausedAgain.seconds()==47 && pausedAgain.phase()==FarmPhase::Paused);
    auto other=root/"active-2.tsv";
    assert(saveCheckpoint(other,{2,CheckpointPhase::Running,*record}));
    assert(loadCheckpoint(path).value->characterId==1 && loadCheckpoint(other).value->characterId==2);
    const auto finished=pausedAgain.stop(10000,11000); assert(finished);
    assert(saveCheckpoint(path,{1,CheckpointPhase::Finished,*finished}));
    loaded=loadCheckpoint(path); assert(loaded.value->phase==CheckpointPhase::Finished);
    FarmHistory history{loaded.value->record}; auto historyPath=root/"history.tsv";
    // This disposable fixture must not inherit records from an earlier test revision.
    std::filesystem::remove(historyPath);
    assert(mergeHistory(historyPath,history)); appendHistory(history,loaded.value->record); assert(mergeHistory(historyPath,history));
    assert(history.size()==1);
    assert(clearCheckpoint(path)); assert(loadCheckpoint(path).ok && !loadCheckpoint(path).value);
    assert(loadCheckpoint(other).value);
    auto broken=root/"broken.tsv"; { std::ofstream file(broken); file<<"unsupported checkpoint\n"; }
    assert(!loadCheckpoint(broken).ok && !saveCheckpoint(broken,{1,CheckpointPhase::Running,*record}) && !clearCheckpoint(broken));
    assert(!saveCheckpoint(root,{1,CheckpointPhase::Running,*record}));
    auto invalid=*record; invalid.damage=-1; assert(!encodeFarmRecord(invalid)); FarmSession reject;
    assert(!reject.restore(invalid,FarmPhase::Running,0) && !reject.restore(*record,FarmPhase::Idle,0));
    auto legacy=root/"legacy.tsv";
    {
        std::ofstream file(legacy); file<<"FTools active farm\t1\n3\t1\n1\t2\t1\t100\t10\t0.1\t50\t3\t1\t1\t1\t2147614719\t0\t0\t0\t0\t0\t0\t0\n";
    }
    const auto old=loadCheckpoint(legacy);
    assert(old.ok && old.value && !(old.value->record.capabilities&FarmMoneySpent));
    assert(saveCheckpoint(legacy,*old.value) && loadCheckpoint(legacy).value->record==old.value->record);
    const auto clients=root/("clients-"+std::to_string(GetCurrentProcessId()));
    const auto settings=clients/"settings.ini";
    CheckpointSlot first,second,otherCharacter;
    assert(!first.acquire(settings,0));
    assert(first.acquire(settings,42));
    assert(saveCheckpoint(first.path(),{42,CheckpointPhase::Paused,*paused}));
    // A real second process cannot restore or overwrite the first one's farm.
    wchar_t executable[32768]{};assert(GetModuleFileNameW(nullptr,executable,32768));
    auto command=L"\""+std::wstring(executable)+L"\" \""+clients.wstring()+L"\" --second-client";
    STARTUPINFOW startup{};startup.cb=sizeof startup;PROCESS_INFORMATION child{};
    assert(CreateProcessW(nullptr,command.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,nullptr,&startup,&child));
    assert(WaitForSingleObject(child.hProcess,10000)==WAIT_OBJECT_0);
    DWORD exitCode=1;assert(GetExitCodeProcess(child.hProcess,&exitCode) && exitCode==0);
    CloseHandle(child.hThread);CloseHandle(child.hProcess);
    assert(loadCheckpoint(first.path()).value->record==*paused);
    assert(second.acquire(settings,42) && second.path()!=first.path());
    assert(otherCharacter.acquire(settings,43) && otherCharacter.path()!=first.path());
    const auto original=first.path();first.release();second.release();otherCharacter.release();
    assert(first.acquire(settings,42) && first.path()==original);
    assert(loadCheckpoint(first.path()).value->phase==CheckpointPhase::Paused);
    first.release();
    // Reproduce a zero-filled journal without altering or discarding it.
    const std::string damaged(2627,'\0');
    {std::ofstream file(original,std::ios::binary|std::ios::trunc);file.write(damaged.data(),damaged.size());}
    assert(first.acquire(settings,42) && first.path()!=original);
    assert(saveCheckpoint(first.path(),{42,CheckpointPhase::Running,*record}));
    const auto recovered=first.path();first.release();
    assert(first.acquire(settings,42) && first.path()==recovered);
    assert(loadCheckpoint(first.path()).value->record==*record);
    std::ifstream preserved(original,std::ios::binary);
    assert(std::string(std::istreambuf_iterator<char>(preserved),{})==damaged);
    // Exhaustion fails safely and becomes retryable when another client exits.
    std::vector<std::unique_ptr<CheckpointSlot>> occupied;
    for(unsigned i=0;i<32;++i) {
        auto slot=std::make_unique<CheckpointSlot>();assert(slot->acquire(settings,44));
        occupied.push_back(std::move(slot));
    }
    CheckpointSlot full;assert(!full.acquire(settings,44) && full.path().empty());
    occupied.pop_back();assert(full.acquire(settings,44));
    std::cout<<"Active checkpoint persistence, offline clocks, fresh baselines, paused restore, character isolation and finish journal passed\n";
    std::cout<<"Cross-process journal ownership, corrupt journal preservation, recovery and slot exhaustion passed\n";
}
