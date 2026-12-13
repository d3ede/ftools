#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include "currency.hpp"
#include <numeric>
#include <string>
#include <string_view>
#include <vector>

namespace ftools {
inline constexpr std::size_t TradeLimit=16384;
// Currency item records used by this client's native trade-list renderer.
inline constexpr std::uint32_t TradePenyaItem=15,TradePerinItem=4414;
enum class TradeStatus { Unavailable, Closed, Ready, Error };
struct TradeOffer {
    std::uint32_t item=0,sellerId=0;
    std::string name,seller,shop;
    std::uint64_t price=0;
    int quantity=0,level=1,gender=-1,job=-1;
    std::uint32_t perin=0;
    bool operator==(const TradeOffer&) const = default;
    std::uint64_t unitValue() const { return price+std::uint64_t(perin)*PenyaPerPerin; }
    bool totalOverflow() const { return quantity>0 && unitValue()>UINT64_MAX/static_cast<unsigned>(quantity); }
    std::uint64_t total() const { return totalOverflow() ? UINT64_MAX:unitValue()*static_cast<unsigned>(std::max(0,quantity)); }
};
struct TradeText {std::string text;std::uint32_t color=0xff000000;};
struct TradeTooltip {std::vector<TradeText> spans;bool available=false;};
struct TradeSnapshot {
    TradeStatus status=TradeStatus::Unavailable;
    std::uint32_t character=0,world=0;
    std::uint64_t generation=0;
    std::vector<TradeOffer> offers;
    std::array<std::string,40> jobs;
    bool operator==(const TradeSnapshot&) const = default;
};
// UTF-8 case folding for the catalog's Latin/Cyrillic names, including Ё/ё.
inline std::string tradeFold(std::string_view value) {
    std::string out;
    for(std::size_t i=0;i<value.size();) {
        auto c=static_cast<unsigned char>(value[i++]);
        if(c<128) {out+=static_cast<char>(c>='A' && c<='Z' ? c+32:c);continue;}
        if((c==0xd0 || c==0xd1) && i<value.size()) {
            auto d=static_cast<unsigned char>(value[i++]);
            if(c==0xd0 && d==0x81) {c=0xd1;d=0x91;}
            else if(c==0xd0 && d>=0x90 && d<=0x9f) d+=0x20;
            else if(c==0xd0 && d>=0xa0 && d<=0xaf) {c=0xd1;d-=0x20;}
            out+=static_cast<char>(c);out+=static_cast<char>(d);
        } else out+=static_cast<char>(c);
    }
    return out;
}
inline bool tradeContains(std::string_view text,std::string_view words) {
    const auto folded=tradeFold(text),query=tradeFold(words);
    std::size_t at=0;
    while(at<query.size()) {
        at=query.find_first_not_of(" \t",at);if(at==std::string::npos) break;
        auto end=query.find_first_of(" \t",at);
        if(folded.find(query.substr(at,end-at))==std::string::npos) return false;
        if(end==std::string::npos) break;
        at=end;
    }
    return true;
}
struct TradeFilter {
    std::array<char,128> name{},seller{},shop{};
    int minLevel=1,maxLevel=200,minQuantity=1,gender=-1,job=-1;
    std::uint64_t minPrice=0,maxPrice=0; // zero upper bound means unlimited
    bool totalPrice=false,favoritesOnly=false;
};
enum class TradeColumn { Favorite, Item, Level, Quantity, Seller, Shop, Price, Total };
struct TradeSort { TradeColumn column=TradeColumn::Price; bool descending=false; };
struct TradeState {
    TradeSnapshot snapshot;
    TradeFilter filter;
    std::vector<TradeOffer> favorites;
    std::vector<TradeSort> sorting{{}};
    std::vector<std::size_t> visible;
    TradeOffer selected;
    bool hasSelection=false,dirty=true,refresh=false,openNative=false,whisper=false,actionError=false;
    bool wasOpen=false,loading=false;
    std::uint64_t requestedGeneration=0;
    double nextPoll=0,clock=0;
    double requestedAt=0,updatedAt=-1;
    std::size_t tooltipIndex=TradeLimit;
    std::uint64_t tooltipGeneration=0;
    double tooltipRetry=0;
    TradeTooltip tooltip;
    bool favorite(const TradeOffer& offer) const {
        return std::ranges::find(favorites,offer)!=favorites.end();
    }
    void toggleFavorite(const TradeOffer& offer) {
        const auto it=std::ranges::find(favorites,offer);
        if(it!=favorites.end()) favorites.erase(it);
        else if(favorites.size()<TradeLimit) favorites.push_back(offer);
        dirty=true;
    }
    void replace(TradeSnapshot next) {
        if(snapshot.character!=next.character || snapshot.world!=next.world) {favorites.clear();hasSelection=false;}
        if(snapshot!=next) {
            tooltip={};tooltipIndex=TradeLimit;tooltipGeneration=0;tooltipRetry=0;
            snapshot=std::move(next);dirty=true;
        }
        if(hasSelection && std::ranges::find(snapshot.offers,selected)==snapshot.offers.end()) hasSelection=false;
    }
    void observe(TradeSnapshot next,double time) {
        clock=time;
        if(next.character!=snapshot.character || next.world!=snapshot.world) {updatedAt=-1;requestedAt=0;loading=false;}
        const bool confirmed=requestedAt>0 && next.generation!=requestedGeneration;
        if(next.status==TradeStatus::Ready) {
            if(next.generation!=snapshot.generation || (confirmed && updatedAt<requestedAt)) updatedAt=time;
            if(loading && confirmed) loading=false;
        }
        replace(std::move(next));
    }
    void rebuild() {
        if(!dirty) return;
        dirty=false;visible.clear();
        for(std::size_t i=0;i<snapshot.offers.size();++i) {
            const auto& o=snapshot.offers[i];const auto p=filter.totalPrice ? o.total():o.unitValue();
            if(o.level<filter.minLevel || o.level>filter.maxLevel || o.quantity<filter.minQuantity ||
               p<filter.minPrice || (filter.maxPrice && (p>filter.maxPrice || (filter.totalPrice && o.totalOverflow()))) ||
               (filter.gender!=-1 && o.gender!=filter.gender) || (filter.job!=-1 && o.job!=filter.job) ||
               (filter.favoritesOnly && !favorite(o)) || !tradeContains(o.name,filter.name.data()) ||
               !tradeContains(o.seller,filter.seller.data()) || !tradeContains(o.shop,filter.shop.data())) continue;
            visible.push_back(i);
        }
        auto cmp=[](const auto& a,const auto& b){return a<b ? -1:a>b ? 1:0;};
        std::stable_sort(visible.begin(),visible.end(),[&](auto a,auto b) {
            const auto& x=snapshot.offers[a];const auto& y=snapshot.offers[b];
            for(const auto& sort:sorting) {
                int order=0;
                switch(sort.column) {
                case TradeColumn::Favorite:order=cmp(favorite(x),favorite(y));break;
                case TradeColumn::Item:order=cmp(tradeFold(x.name),tradeFold(y.name));break;
                case TradeColumn::Level:order=cmp(x.level,y.level);break;
                case TradeColumn::Quantity:order=cmp(x.quantity,y.quantity);break;
                case TradeColumn::Seller:order=cmp(tradeFold(x.seller),tradeFold(y.seller));break;
                case TradeColumn::Shop:order=cmp(tradeFold(x.shop),tradeFold(y.shop));break;
                case TradeColumn::Price:order=cmp(x.unitValue(),y.unitValue());break;
                case TradeColumn::Total:order=cmp(x.total(),y.total());break;
                }
                if(order) return sort.descending ? order>0:order<0;
            }
            return a<b;
        });
        if(hasSelection && std::ranges::none_of(visible,[&](auto i){return snapshot.offers[i]==selected;})) hasSelection=false;
    }
};
}
