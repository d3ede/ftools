#include "trade.hpp"
#include "sources/source_core.hpp"
#include <cassert>
#include <cstring>
#include <iostream>
#include <map>
using namespace ftools;
using namespace ftools::source;
namespace {
struct MemoryImage : Memory {
    std::map<std::uint32_t,std::byte> data;
    std::uint32_t unstable=0;mutable unsigned reads=0;
    template<class T> void put(std::uint32_t address,const T& value) {
        auto bytes=std::as_bytes(std::span(&value,1));
        for(std::size_t i=0;i<bytes.size();++i) data[address+static_cast<std::uint32_t>(i)]=bytes[i];
    }
    bool read(std::uint32_t address,std::span<std::byte> output) const noexcept override {
        for(std::size_t i=0;i<output.size();++i) {
            auto entry=data.find(address+static_cast<std::uint32_t>(i));if(entry==data.end())return false;output[i]=entry->second;
        }
        if(address==unstable && ++reads==2 && !output.empty()) output[0]^=std::byte{1};
        return true;
    }
    void text(std::uint32_t address,const char* value) {
        const auto length=std::strlen(value);put(address-12,static_cast<std::int32_t>(length));
        for(std::size_t i=0;i<=length;++i)put(address+static_cast<std::uint32_t>(i),value[i]);
    }
};
struct Fixture {
    MemoryImage memory;ClientLayout layout;
    Fixture() {
        layout.player=0x10000;layout.windows=0x10004;layout.items=0x10010;layout.itemCount=0x10014;
        layout.trade.vtable=0x20000;layout.trade.jobs=0x21000;
        memory.put(layout.player,0x30000u);memory.put(0x30004,0u);memory.put(0x30170,5u);
        memory.put(0x30320,7u);memory.put(0x3016c,9u);
        memory.put(layout.windows,std::array{0x40000u,1u});memory.put(0x40000,0x50000u);
        memory.put(0x50000,layout.trade.vtable);memory.put(0x50030,0x3bdu);
        memory.put(0x51098,std::array{0x60000u,0x60010u,0x60010u});
        memory.put(0x60000,std::array{0x70000u,10u,0x80000u,0x81000u});
        memory.put(0x70008,1u);memory.put(0x7000c,2000000000u);memory.put(0x70070,std::uint16_t{32767});
        memory.put(layout.items,0x90000u);memory.put(layout.itemCount,2u);memory.put(0x90004,0xa0000u);
        memory.put(0xa0000,1u);memory.put(0xa0004,std::array<char,64>{"Scroll"});
        memory.put(0xa02a4,std::array<char,64>{"itm.dds"});
        memory.put(0xa0250,1);memory.put(0xa0088,0);memory.put(0xa007c,1);
        memory.text(0x80000,"Seller");memory.text(0x81000,"Shop");
        for(int i=0;i<40;++i)memory.put(layout.trade.jobs+i*72,std::array<char,64>{"Class"});
    }
};
void snapshots() {
    Fixture f;
    auto s=readTrade(f.memory,f.layout);assert(s.status==TradeStatus::Ready && s.character==7 && s.world==9);
    assert(s.offers.size()==1 && s.offers[0].name=="Scroll" && s.offers[0].seller=="Seller");
    assert(s.offers[0].total()==65534000000000ull && s.offers[0].level==1 && s.offers[0].gender==0 && s.offers[0].job==1);
    // Native CP1251 strings become printable UTF-8.
    f.memory.text(0x80000,"\xd4\xe5\xf5\xf2\xee");assert(readTrade(f.memory,f.layout).offers[0].seller=="Фехто");
    f.memory.put(0x51098,std::array{0u,0u,0u});assert(readTrade(f.memory,f.layout).status==TradeStatus::Ready);
    {Fixture x;x.memory.put(0x51098,std::array{0x60000u,0x60001u,0x60010u});auto bad=readTrade(x.memory,x.layout);assert(bad.status==TradeStatus::Error && bad.offers.empty());}
    {Fixture x;x.memory.put(0x51098,std::array{0x60000u,0x60000u+16*(TradeLimit+1),0x60000u+16*(TradeLimit+1)});assert(readTrade(x.memory,x.layout).status==TradeStatus::Error);}
    {Fixture x;x.memory.put(0x70070,std::uint16_t{0});assert(readTrade(x.memory,x.layout).status==TradeStatus::Error);}
    {Fixture x;x.memory.put(0x7000c,UINT32_MAX);assert(readTrade(x.memory,x.layout).status==TradeStatus::Error);}
    {Fixture x;x.memory.put(0x7fff4,200);assert(readTrade(x.memory,x.layout).status==TradeStatus::Error);}
    {Fixture x;x.memory.put(0x80002,'\n');assert(readTrade(x.memory,x.layout).status==TradeStatus::Error);}
    {Fixture x;x.memory.unstable=0x60000;assert(readTrade(x.memory,x.layout).status==TradeStatus::Error);}
    {Fixture x;x.memory.unstable=0x10000;assert(readTrade(x.memory,x.layout).status==TradeStatus::Error);}
    {Fixture x;x.memory.put(0x50030,0x24fu);assert(readTrade(x.memory,x.layout).status==TradeStatus::Closed);}
    {Fixture x;x.memory.put(0x30004,1u);assert(readTrade(x.memory,x.layout).status==TradeStatus::Unavailable);}
    {Fixture x;x.layout.trade={};assert(readTrade(x.memory,x.layout).status==TradeStatus::Unavailable);}
}
void filtering() {
    assert(tradeContains("СВИТОК воскрешения Ёж","ёж свиток"));
    assert(tradeContains("Resurrection SCROLL","scroll resurrection"));
    assert(!tradeContains("Свиток","свиток отсутствует"));
    TradeState t;TradeSnapshot s;s.status=TradeStatus::Ready;s.character=1;s.world=2;
    s.offers={{1,10,"Свиток","Фехто","предлы в чат",900000000,10,1,0,1},
              {1,11,"Свиток","Другой","Shop",1000000000,1,60,1,2},
              {2,12,"Аркан","Seller","Shop",7,100,100,-1,-1}};
    t.replace(s);t.rebuild();assert((t.visible==std::vector<std::size_t>{2,0,1}));
    t.filter.totalPrice=true;t.filter.maxPrice=1000000000;t.dirty=true;t.rebuild();assert((t.visible==std::vector<std::size_t>{2,1}));
    t.filter={};std::strcpy(t.filter.name.data(),"СВИТОК");t.dirty=true;t.rebuild();assert(t.visible.size()==2);
    std::strcpy(t.filter.seller.data(),"фЕхТо");t.dirty=true;t.rebuild();assert(t.visible.size()==1 && t.visible[0]==0);
    t.filter={};t.filter.gender=1;t.filter.job=2;t.dirty=true;t.rebuild();assert((t.visible==std::vector<std::size_t>{1}));
    t.filter={};t.filter.minLevel=60;t.filter.maxLevel=60;t.dirty=true;t.rebuild();assert((t.visible==std::vector<std::size_t>{1}));
    t.filter={};t.filter.minPrice=100;t.filter.maxPrice=50;t.dirty=true;t.rebuild();assert(t.visible.empty());
    t.filter={};t.filter.minQuantity=100;t.dirty=true;t.rebuild();assert((t.visible==std::vector<std::size_t>{2}));
    t.filter={};t.sorting={{TradeColumn::Item,true},{TradeColumn::Price,true}};t.dirty=true;t.rebuild();assert((t.visible==std::vector<std::size_t>{1,0,2}));
    t.toggleFavorite(s.offers[1]);t.filter.favoritesOnly=true;t.rebuild();assert((t.visible==std::vector<std::size_t>{1}));
    t.selected=s.offers[1];t.hasSelection=true;t.replace(s);assert(t.hasSelection && t.favorites.size()==1);
    t.filter.minQuantity=2;t.dirty=true;t.rebuild();assert(!t.hasSelection);
    t.filter.minQuantity=1;t.selected=s.offers[1];t.hasSelection=true;
    s.offers.erase(s.offers.begin()+1);t.replace(s);assert(!t.hasSelection && t.favorites.size()==1);
    ++s.world;t.replace(s);assert(t.favorites.empty());
    t.toggleFavorite(s.offers[0]);t.toggleFavorite(s.offers[0]);assert(t.favorites.empty());
}
void responses() {
    TradeState t;TradeSnapshot s;s.status=TradeStatus::Ready;s.character=1;s.world=1;s.generation=1;
    t.observe(s,1);assert(t.updatedAt==1);
    t.requestedAt=2;t.requestedGeneration=1;t.loading=true;
    t.observe(s,3);assert(t.loading && t.updatedAt==1);
    // A response can arrive during an unstable read. Recovery must confirm it
    // even when the generation was already observed in the failed snapshot.
    s.generation=2;s.status=TradeStatus::Error;t.observe(s,4);assert(t.loading && t.updatedAt==1);
    s.status=TradeStatus::Ready;t.observe(s,5);assert(!t.loading && t.updatedAt==5);
    t.requestedAt=6;t.requestedGeneration=2;t.loading=false; // timed out
    t.observe(s,17);assert(t.updatedAt==5);
    s.generation=3;t.observe(s,18);assert(t.updatedAt==18);
    ++s.character;t.observe(s,19);assert(t.requestedAt==0 && !t.loading);
}
}
int main(){snapshots();filtering();responses();std::cout<<"Trade snapshots, bounds, encoding, races, filters, numeric multi-sort, response recovery and selection lifetime passed\n";}
