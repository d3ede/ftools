#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace ftools {
struct ServerChannel {
    std::uint32_t server=0,instance=0,number=0;
    // instance is the native channel ID plus one; zero means unidentified.
    bool known()const {return server && instance;}
    bool operator==(const ServerChannel& other)const {return server==other.server && instance==other.instance;}
};
struct MonsterDeath {
    std::uint32_t actor=0,monster=0,world=0;
    float x=0,z=0;
    std::uint64_t atMs=0;
    ServerChannel channel{};
};
struct MonsterIcon {
    std::string file;
    unsigned x=0,y=0,width=0,height=0;
};
struct RespawnEntry {
    MonsterDeath death;
    std::string name;
    MonsterIcon icon;
    std::uint32_t seconds=0;
    std::uint64_t dueMs=0;
};
inline std::string respawnTime(std::uint64_t due,std::uint64_t now) {
    const auto seconds=due>now ? (due-now+999)/1000:0;
    char text[32];std::snprintf(text,sizeof text,"%02llu:%02llu:%02llu",
        static_cast<unsigned long long>(seconds/3600),static_cast<unsigned long long>(seconds/60%60),
        static_cast<unsigned long long>(seconds%60));return text;
}
class RespawnTimers {
    std::uint32_t character_=0;
    std::array<MonsterDeath,128> recent_{};
    std::size_t next_=0;
    ServerChannel channel_;
    struct SavedChannel {ServerChannel channel;std::vector<RespawnEntry> entries;};
    std::vector<SavedChannel> saved_;
    std::vector<RespawnEntry>& saved(ServerChannel channel) {
        const auto found=std::find_if(saved_.begin(),saved_.end(),[&](const auto& bank){return bank.channel==channel;});
        if(found!=saved_.end())return found->entries;
        if(saved_.size()>=ChannelCapacity)saved_.erase(saved_.begin());
        saved_.push_back({channel,{}});return saved_.back().entries;
    }
    std::vector<RespawnEntry>& storage(ServerChannel channel) {return channel==channel_?entries:saved(channel);}
public:
    static constexpr std::size_t Capacity=64;
    static constexpr std::size_t ChannelCapacity=32;
    std::vector<RespawnEntry> entries;
    ServerChannel currentChannel()const{return channel_;}
    bool channel(ServerChannel channel) {
        if(!channel.known())channel={};
        if(channel==channel_){channel_=channel;return false;}
        // Restore the destination before saving the previous channel, so a full
        // cache cannot evict the channel the player is returning to.
        std::vector<RespawnEntry> restored;
        const auto found=std::find_if(saved_.begin(),saved_.end(),[&](const auto& bank){return bank.channel==channel;});
        if(found!=saved_.end()){restored=std::move(found->entries);saved_.erase(found);}
        if(!entries.empty())saved(channel_)=std::move(entries);
        entries=std::move(restored);channel_=channel;
        return true;
    }
    void character(std::uint32_t id) {
        if(id!=character_) {entries.clear();saved_.clear();recent_={};next_=0;character_=id;channel_={};}
    }
    bool add(RespawnEntry entry) {
        const auto& d=entry.death;
        if(!d.actor || !d.monster || !d.world || !d.atMs || !entry.seconds || entry.seconds>7*24*3600 ||
           entry.name.empty() || !std::isfinite(d.x) || !std::isfinite(d.z))return false;
        if(!d.channel.known() && channel_.known())return false;
        for(const auto& old:recent_)if(old.actor==d.actor && old.world==d.world && old.monster==d.monster &&
            old.channel==d.channel &&
            d.atMs>=old.atMs && d.atMs-old.atMs<5000)return false;
        auto& target=storage(d.channel);
        const auto sameBoss=[&](const RespawnEntry& old) {
            return old.death.world==d.world && old.death.monster==d.monster;
        };
        for(const auto& old:target)if(sameBoss(old) && old.death.atMs>=d.atMs)return false;
        recent_[next_++%recent_.size()]=d;
        entry.dueMs=d.atMs+std::uint64_t(entry.seconds)*1000;
        // Movement and the new actor ID assigned on respawn do not identify a
        // different boss type. Keep only the latest kill for that type and map.
        std::erase_if(target,sameBoss);
        if(target.size()==Capacity)target.erase(target.begin());
        target.push_back(std::move(entry));
        std::stable_sort(target.begin(),target.end(),[](const auto& a,const auto& b){return a.dueMs<b.dueMs;});
        return true;
    }
    bool restart(const MonsterDeath& death) {
        if(!death.channel.known() && channel_.known())return false;
        auto& target=storage(death.channel);
        const auto old=std::find_if(target.begin(),target.end(),[&](const auto& entry) {
            return entry.death.world==death.world && entry.death.monster==death.monster;
        });
        if(old==target.end())return false;
        auto entry=*old;entry.death=death;return add(std::move(entry));
    }
    void expire(std::uint64_t now,bool hide) {
        if(hide) {
            const auto expired=[&](const auto& entry){return entry.dueMs<=now;};
            std::erase_if(entries,expired);for(auto& bank:saved_)std::erase_if(bank.entries,expired);
        }
    }
};
}
