#include "monster_resources.hpp"
#include "settings.hpp"
#include "sources/source_core.hpp"
#include <cassert>
#include <iostream>

namespace {
void write(const std::filesystem::path& path,const std::string& data) {
    std::filesystem::create_directories(path.parent_path());std::ofstream f(path,std::ios::binary);f<<data;assert(f);
}
void archive(const std::filesystem::path& path,const std::map<std::string,std::string>& files) {
    std::vector<unsigned char> index(9);const std::uint16_t count=static_cast<std::uint16_t>(files.size());std::memcpy(index.data()+7,&count,2);
    const auto append=[&](auto value){const auto* p=reinterpret_cast<const unsigned char*>(&value);index.insert(index.end(),p,p+sizeof value);};
    std::uint32_t offset=15;for(const auto& [name,data]:files)offset+=static_cast<std::uint32_t>(2+name.size()+12);
    for(const auto& [name,data]:files) {
        append(static_cast<std::uint16_t>(name.size()));index.insert(index.end(),name.begin(),name.end());
        append(static_cast<std::uint32_t>(data.size()));append(std::uint32_t{0});append(offset);offset+=static_cast<std::uint32_t>(data.size());
    }
    const auto length=static_cast<std::uint32_t>(index.size());std::string bytes(6,'\0');bytes[0]=42;bytes[1]=1;std::memcpy(bytes.data()+2,&length,4);
    const auto encode=[&](unsigned char value){return static_cast<char>(~(((value>>4)|(value<<4))^42));};
    for(auto b:index)bytes+=encode(b);for(const auto& [name,data]:files)for(unsigned char b:data)bytes+=encode(b);write(path,bytes);
}
}
int main(int argc,char** argv) {
    assert(argc==2);using namespace ftools;const auto root=std::filesystem::path(argv[1]);
    std::map<std::string,std::string> files{
        {"defineObj.h","#define MI_GIANT 23\n#define MI_CHIEF 1182\n#define MI_NORMAL 20\n"},
        {"defineWorld.h","#define WI_TEST 1\n"},{"World.inc","WI_TEST \"Test\"\n"},
        {"propMover.csv","MI_GIANT\tGIANT\t0\t0\t0\t0\t0\t0\t0\t0\t0\t0\t0\t0\t0\tRANK_BOSS\nMI_CHIEF\tCHIEF\t0\t0\t0\t0\t0\t0\t0\t0\t0\t0\t0\t0\t0\tRANK_SUPER\nMI_NORMAL\tNORMAL\t0\t0\t0\t0\t0\t0\t0\t0\t0\t0\t0\t0\t0\tRANK_NORMAL\n"},
        {"propMover.txt.txt","GIANT\tGiant\nCHIEF\tВождь Бубон\nNORMAL\tNormal\n"}};
    archive(root/"Data.res",files);
    write(root/"Theme/Default/TexMapMonster_Test.inc","texture \"TexMapMonster_Test.bmp\" 0xffff00ff\nserialize 2 40 40 0 80 0 0\n1 MI_GIANT 0 0\n1 MI_CHIEF 0 0\n");
    const auto region=root/"World/Test/Test.rgn";
    write(region,"respawn7 5 23 10 0 10 1 2100 1 0 0 20 20\nrespawn7 5 1182 30 0 30 1 7200 1 25 25 40 40\nrespawn7 5 20 10 0 10 1 60 1 0 0 20 20\n");
    MonsterResources resources;resources.load(root);assert(resources.available);RespawnEntry giant,chief;
    assert(resources.resolve({1,23,1,10,10,1000},giant));assert(giant.seconds==2100 && giant.icon.y==80 && giant.icon.x==0);
    assert(resources.resolve({2,1182,1,30,30,1000},chief));assert(chief.seconds==7200 && chief.name=="Вождь Бубон" && chief.icon.x==40);
    assert(!resources.resolve({3,20,1,10,10,1000},chief));assert(!resources.resolve({1,23,2,10,10,1000},giant));

    // Roaming never changes the identity of a boss type or its common interval.
    RespawnEntry distant;assert(resources.resolve({4,23,1,10000,10000,2000000},distant));assert(distant.seconds==giant.seconds);
    RespawnTimers repeated;repeated.character(7);assert(repeated.add(giant));const auto oldDue=repeated.entries.front().dueMs;
    assert(repeated.add(distant) && repeated.entries.size()==1 && repeated.entries[0].death.actor==4);
    assert(repeated.entries[0].dueMs==distant.death.atMs+std::uint64_t(distant.seconds)*1000);
    assert(!repeated.add(distant));auto stale=giant;stale.death.actor=5;assert(!repeated.add(stale));
    repeated.expire(oldDue,true);assert(repeated.entries.size()==1);
    auto legacy=giant;legacy.dueMs=oldDue;repeated.entries.push_back(legacy);
    distant.death.actor=6;distant.death.atMs=oldDue+10000;assert(repeated.add(distant) && repeated.entries.size()==1);
    // All locations/populations of the same type share one timer on a map.
    files["defineWorld.h"]+="#define WI_OTHER 2\n";files["World.inc"]+="WI_OTHER \"Other\"\n";archive(root/"Data.res",files);
    write(region,"respawn7 5 23 10 0 10 1 2100 1 0 0 20 20\nrespawn7 5 23 100 0 100 2 2100 1 90 90 110 110\n");
    write(root/"World/Other/Other.rgn","respawn7 5 23 10 0 10 1 2100 1 0 0 20 20\n");resources.load(root);
    RespawnEntry second,other;assert(resources.resolve({10,23,1,100,100,10000},second));
    assert(resources.resolve({11,23,2,10,10,1000},other));
    RespawnTimers types;assert(types.add(giant) && types.add(second) && types.entries.size()==1);
    assert(types.add(other) && types.add(chief) && types.entries.size()==3);
    assert(types.add(distant) && types.entries.size()==3);
    assert(std::count_if(types.entries.begin(),types.entries.end(),[](const auto& entry){return entry.death.world==2;})==1);
    assert(std::count_if(types.entries.begin(),types.entries.end(),[](const auto& entry){return entry.death.monster==1182;})==1);
    RespawnEntry roaming;assert(resources.resolve({20,23,1,50000,50000,3000000},roaming));assert(types.add(roaming) && types.entries.size()==3);
    // If different local intervals cannot be matched after movement, reuse the
    // existing type's last known estimate rather than leave its old timer behind.
    write(region,"respawn7 5 23 10 0 10 1 2100 1 0 0 20 20\nrespawn7 5 23 100 0 100 1 3600 1 90 90 110 110\n");resources.load(root);
    assert(!resources.resolve({21,23,1,50000,50000,4000000},roaming));
    assert(types.restart({21,23,1,50000,50000,4000000}) && types.entries.size()==3);
    const auto updated=std::find_if(types.entries.begin(),types.entries.end(),[](const auto& entry){return entry.death.world==1 && entry.death.monster==23;});
    assert(updated!=types.entries.end() && updated->death.actor==21 && updated->dueMs==6100000);
    assert(!types.restart({22,9999,1,50000,50000,5000000}));assert(!types.restart({23,23,1,0,0,1000}));
    RespawnTimers channels;channels.character(7);const ServerChannel one{1,1,1},two{1,2,2},otherServer{2,1,1};
    auto first=giant;first.death={1,23,1,10,10,1000,one};assert(channels.channel(one));assert(channels.add(first));
    const auto firstDue=channels.entries.front().dueMs;assert(channels.channel(two) && channels.entries.empty());
    auto channelSecond=first;channelSecond.death.channel=two;assert(channels.add(channelSecond)); // same actor and timestamp on another channel
    channelSecond.death.actor=2;channelSecond.death.atMs=200000;assert(channels.add(channelSecond));const auto secondDue=channels.entries.front().dueMs;
    assert(channels.channel(one) && channels.entries.size()==1 && channels.entries.front().dueMs==firstDue);
    assert(respawnTime(firstDue,121000)=="00:33:00");
    auto late=channelSecond;late.death.actor=3;late.death.atMs=300000;
    assert(channels.add(late));assert(channels.entries.front().dueMs==firstDue); // queued kill stays on its captured channel
    assert(channels.channel(two));assert(channels.entries.front().dueMs>secondDue);
    assert(!channels.restart({20,9999,1,0,0,400000,one}));
    auto unknown=first;unknown.death.channel={};unknown.death.actor=10;assert(!channels.add(unknown));
    assert(channels.channel({}) && channels.entries.empty());assert(channels.channel(one) && channels.entries.size()==1);
    assert(channels.channel(otherServer) && channels.entries.empty());auto third=first;third.death.channel=otherServer;assert(channels.add(third));
    channels.channel(two);channels.expire(firstDue,true);assert(channels.entries.size()==1);
    channels.channel(one);assert(channels.entries.empty());channels.channel(otherServer);assert(channels.entries.empty());
    channels.channel(two);assert(channels.entries.size()==1);channels.character(8);channels.channel(two);assert(channels.entries.empty());
    RespawnTimers fullChannels;fullChannels.character(7);
    for(unsigned n=1;n<=RespawnTimers::ChannelCapacity+1;++n) {
        auto entry=first;entry.death.channel={1,n,n};fullChannels.channel(entry.death.channel);assert(fullChannels.add(entry));
    }
    fullChannels.channel(one);assert(fullChannels.entries.size()==1); // restore the oldest destination before cache eviction
    RespawnTimers timers;timers.character(7);assert(timers.add(chief));assert(timers.add(giant));assert(!timers.add(giant));
    assert(timers.entries.size()==2 && timers.entries.front().death.actor==1);
    assert(respawnTime(2101000,1000)=="00:35:00" && respawnTime(2101000,1001)=="00:35:00");
    assert(respawnTime(1000,1000)=="00:00:00" && respawnTime(90061000,1000)=="25:01:00");
    timers.expire(2101000,false);assert(timers.entries.size()==2);timers.expire(2101000,true);assert(timers.entries.size()==1);
    timers.character(7);assert(timers.entries.size()==1);timers.character(8);assert(timers.entries.empty());
    for(unsigned i=1;i<200;++i) {giant.death.actor=i;giant.death.monster=1000+i;assert(timers.add(giant));}assert(timers.entries.size()==RespawnTimers::Capacity);
    giant.death.actor=500;giant.death.atMs=3000000;assert(timers.add(giant) && timers.entries.size()==RespawnTimers::Capacity);
    write(region,"respawn7 5 23 10 0 10 1 2100 1 0 0 20 20\nrespawn7 5 23 10 0 10 1 3600 1 0 0 20 20\n");
    resources.load(root);assert(!resources.resolve({1,23,1,10,10,1000},giant));
    write(root/"Data.res","invalid");resources.load(root);assert(!resources.available);
    source::EventTotals totals;totals.reset(100);source::Attack attack{1,100,10,0,true,false,true,true};attack.death={1,23,1,10,10,1000};
    attack.death.channel=two;assert(totals.attack(attack));assert(totals.sample().monsterDeathCount==1);
    assert(totals.sample().monsterDeaths[0].channel==two);
    totals.clearMonsterDeaths();assert(totals.sample().monsterDeathCount==0);
    attack.attacker=200;attack.victim=100;assert(totals.attack(attack));assert(totals.sample().monsterDeathCount==0);
    Settings s;s.language=Language::Russian;s.bosses.visible=false;s.bosses.x=.8f;s.bosses.y=.3f;s.bosses.opacity=.4f;
    s.bossesFollowDamage=s.bossesIcons=s.bossesHideExpired=false;assert(saveSettings(root/"settings.ini",s));
    const auto saved=loadSettings(root/"settings.ini");assert(saved.language==s.language && !saved.bosses.visible && saved.bosses.x==.8f &&
        saved.bosses.y==.3f && saved.bosses.opacity==.4f && !saved.bossesFollowDamage && !saved.bossesIcons && !saved.bossesHideExpired);
    std::cout<<"Respawn resources, giant/chief ranks, portraits, ambiguity, death attribution, timers and settings passed\n";
}
