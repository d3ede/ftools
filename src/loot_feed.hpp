#pragma once
#include "farm_session.hpp"
#include <array>
#include <string_view>

namespace ftools {
enum class LootChangeKind { Item, Penya };
struct LootChange {
    uint64_t sequence=0, itemId=0, amount=0;
    LootChangeKind kind=LootChangeKind::Item;
    bool gain=true;
    std::array<char,128> name{};
    std::array<char,64> icon{};
};
inline bool assetFilename(std::string_view name) {
    const auto dot=name.rfind('.');
    if(dot==std::string_view::npos) return false;
    auto extension=name.substr(dot);
    auto matches=[&](std::string_view suffix) {
        if(extension.size()!=suffix.size()) return false;
        for(size_t i=0;i<suffix.size();++i) {
            char c=extension[i]; if(c>='A' && c<='Z') c=static_cast<char>(c-'A'+'a');
            if(c!=suffix[i]) return false;
        }
        return true;
    };
    return matches(".dds") || matches(".png") || matches(".tga");
}
inline bool safeItemIcon(std::string_view name) {
    if(name.empty() || name.size()>63 || !assetFilename(name) || name.find("..")!=std::string_view::npos) return false;
    for(char c:name) if(!((c>='a' && c<='z') || (c>='A' && c<='Z') || (c>='0' && c<='9') || c=='_' || c=='-' || c=='.')) return false;
    return true;
}
struct LootFeedEntry {
    LootChange change;
    double born=0, updated=0;
    uint64_t token=0;
};
class LootFeed {
public:
    static constexpr size_t Capacity=32;
    static constexpr double Lifetime=14;
    bool advance(double now) {
        if(!std::isfinite(now) || now<0 || now<clock_) return false;
        clock_=now;
        size_t kept=0;
        for(size_t i=0;i<count_;++i) if(now-entries_[i].updated<Lifetime) entries_[kept++]=entries_[i];
        count_=kept; return true;
    }
    bool push(double now,const LootChange& change) {
        if(!change.amount || (change.kind!=LootChangeKind::Item && change.kind!=LootChangeKind::Penya) ||
           (change.kind==LootChangeKind::Item && !change.itemId) ||
           (change.sequence && change.sequence<=sequence_) || !advance(now)) return false;
        auto clean=change;
        if(!validLootName(clean.name)) clean.name={};
        const auto* end=static_cast<const char*>(std::memchr(clean.icon.data(),0,clean.icon.size()));
        if(!end || !safeItemIcon(std::string_view(clean.icon.data(),end-clean.icon.data()))) clean.icon={};
        if(assetFilename(clean.name.data())) {
            if(!clean.icon[0] && safeItemIcon(clean.name.data()))
                std::memcpy(clean.icon.data(),clean.name.data(),std::strlen(clean.name.data())+1);
            clean.name={};
        }
        if(change.sequence) sequence_=change.sequence;
        if(count_) {
            auto& last=entries_[count_-1];
            if(now-last.updated<=.6 && last.change.itemId==clean.itemId && last.change.kind==clean.kind &&
               last.change.gain==clean.gain && clean.amount<=UINT64_MAX-last.change.amount) {
                last.change.amount+=clean.amount; last.updated=now;
                if(clean.name[0]) last.change.name=clean.name;
                if(clean.icon[0]) last.change.icon=clean.icon;
                return true;
            }
        }
        if(count_==entries_.size()) {
            for(size_t i=1;i<count_;++i) entries_[i-1]=entries_[i];
            --count_;
        }
        entries_[count_++]={clean,now,now,nextToken_++}; return true;
    }
    void clear() { count_=0; sequence_=0; clock_=-1; }
    size_t size() const { return count_; }
    const LootFeedEntry& operator[](size_t index) const { return entries_[index]; }
    float alpha(size_t index,bool animated) const {
        if(!animated) return 1;
        const auto& entry=entries_[index];
        const double in=std::clamp((clock_-entry.born)/.15,0.,1.);
        const double out=std::clamp((Lifetime-(clock_-entry.updated))/1.5,0.,1.);
        return static_cast<float>(std::min(in,out));
    }
private:
    std::array<LootFeedEntry,Capacity> entries_{};
    size_t count_=0;
    uint64_t sequence_=0;
    uint64_t nextToken_=1;
    double clock_=-1;
};
}
