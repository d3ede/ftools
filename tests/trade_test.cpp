#include "trade.hpp"
#include "sources/source_core.hpp"
#include "sources/trade_native.hpp"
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
    explicit Fixture(std::uint32_t offers=0x1098) {
        layout.player=0x10000;layout.windows=0x10004;layout.items=0x10010;layout.itemCount=0x10014;
        layout.trade.vtable=0x20000;layout.trade.jobs=0x21000;
        layout.trade.offers=offers;
        memory.put(layout.player,0x30000u);memory.put(0x30004,0u);memory.put(0x30170,5u);
        memory.put(0x30320,7u);memory.put(0x3016c,9u);
        memory.put(layout.windows,std::array{0x40000u,1u});memory.put(0x40000,0x50000u);
        memory.put(0x50000,layout.trade.vtable);memory.put(0x50030,0x3bdu);
        memory.put(0x50000+offers,std::array{0x60000u,0x60010u,0x60010u});
        memory.put(0x60000,std::array{0x70000u,10u,0x80000u,0x81000u});
        memory.put(0x70008,1u);memory.put(0x7000c,32767u);memory.put(0x70030,std::array{2000000000u,0u});memory.put(0x70070,std::uint16_t{1});
        memory.put(layout.items,0x90000u);memory.put(layout.itemCount,2u);memory.put(0x90004,0xa0000u);
        memory.put(0xa0000,1u);memory.put(0xa0004,std::array<char,64>{"Scroll"});
        memory.put(0xa02a4,std::array<char,64>{"itm.dds"});
        memory.put(0xa0250,1);memory.put(0xa0088,0);memory.put(0xa007c,1);
        memory.text(0x80000,"Seller");memory.text(0x81000,"Shop");
        for(int i=0;i<40;++i)memory.put(layout.trade.jobs+i*72,std::array<char,64>{"Class"});
    }
};
void snapshots() {
    for(auto offset:{0x1098u,0x1094u,0x10c0u,0x1200u}) {
        Fixture shifted(offset);const auto list=readTrade(shifted.memory,shifted.layout);
        assert(list.status==TradeStatus::Ready && list.offers.size()==1 && list.offers[0].price==2000000000u && list.offers[0].quantity==32767);
        std::uint32_t item=0,property=0;
        assert(tradeItem(shifted.memory,shifted.layout,list.offers[0],0,item,property) && item==0x70000 && property==0xa0000);
    }
    Fixture f;
    auto s=readTrade(f.memory,f.layout);assert(s.status==TradeStatus::Ready && s.character==7 && s.world==9);
    assert(s.offers.size()==1 && s.offers[0].name=="Scroll" && s.offers[0].seller=="Seller");
    assert(s.offers[0].total()==65534000000000ull && s.offers[0].level==1 && s.offers[0].gender==0 && s.offers[0].job==1);
    f.memory.put(0x70030,std::array{20000000u,2u});auto priced=readTrade(f.memory,f.layout);
    assert(priced.status==TradeStatus::Ready && priced.offers[0].price==20000000 && priced.offers[0].perin==2 && priced.offers[0].unitValue()==220000000);
    std::uint32_t record=0,property=0;
    assert(tradeItem(f.memory,f.layout,priced.offers[0],0,record,property) && record==0x70000 && property==0xa0000);
    auto wrong=priced.offers[0];++wrong.perin;assert(!tradeItem(f.memory,f.layout,wrong,0,record,property));
    assert(!tradeItem(f.memory,f.layout,priced.offers[0],1,record,property));
    // Native CP1251 strings become printable UTF-8.
    f.memory.text(0x80000,"\xd4\xe5\xf5\xf2\xee");assert(readTrade(f.memory,f.layout).offers[0].seller=="Фехто");
    f.memory.put(0x51098,std::array{0u,0u,0u});assert(readTrade(f.memory,f.layout).status==TradeStatus::Ready);
    {Fixture x;x.memory.put(0x51098,std::array{0x60000u,0x60001u,0x60010u});auto bad=readTrade(x.memory,x.layout);assert(bad.status==TradeStatus::Error && bad.offers.empty());}
    {Fixture x;x.memory.put(0x51098,std::array{0x60000u,0x60000u+16*(TradeLimit+1),0x60000u+16*(TradeLimit+1)});assert(readTrade(x.memory,x.layout).status==TradeStatus::Error);}
    {Fixture x;x.memory.put(0x7000c,std::uint16_t{0});assert(readTrade(x.memory,x.layout).status==TradeStatus::Error);}
    {Fixture x;x.memory.put(0x70030,UINT32_MAX);assert(readTrade(x.memory,x.layout).status==TradeStatus::Error);}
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
void currencies() {
    TradeState t;TradeSnapshot s;s.status=TradeStatus::Ready;s.character=1;s.world=1;
    s.offers={{1,1,"Ticket","A","Shop",20000000,1,1,-1,-1,0},
              {2,2,"Helmet","B","Shop",0,1,1,-1,-1,1},
              {3,3,"Mixed","C","Shop",5000000,2,1,-1,-1,1},
              {4,4,"Cheap","D","Shop",9000,100,1,-1,-1,0}};
    t.replace(s);t.rebuild();assert((t.visible==std::vector<std::size_t>{3,0,1,2}));
    t.sorting={{TradeColumn::Price,true}};t.dirty=true;t.rebuild();assert((t.visible==std::vector<std::size_t>{2,1,0,3}));
    t.filter.minPrice=100000000;t.filter.maxPrice=100000000;t.dirty=true;t.rebuild();assert((t.visible==std::vector<std::size_t>{1}));
    t.filter.totalPrice=true;t.filter.minPrice=200000000;t.filter.maxPrice=210000000;t.dirty=true;t.rebuild();assert((t.visible==std::vector<std::size_t>{2}));
    TradeOffer huge;huge.perin=INT32_MAX;huge.quantity=INT16_MAX;assert(huge.totalOverflow() && huge.total()==UINT64_MAX);
}
std::array<char,160> nativeText{};std::array<std::uint32_t,128> nativeColors{};
void* ownedRich=nullptr;int richCreated=0,richDestroyed=0,richBuilt=0;
void __thiscall richCreate(void* self,const char* empty) {assert(!*empty);ownedRich=self;++richCreated;}
void __thiscall richDestroy(void* self) {assert(self==ownedRich);++richDestroyed;std::memset(self,0,0x68);ownedRich=nullptr;}
void __thiscall richBuild(void* manager,void* item,void* property,void* rich,std::uint32_t window) {
    assert(manager==reinterpret_cast<void*>(0xb0000) && item==reinterpret_cast<void*>(0x70000) && property==reinterpret_cast<void*>(0xa0000) && rich==ownedRich && window==0x3bd);++richBuilt;
    const char* value="Helmet\n\xc7\xd9\xd2 344 ~ 346\n\xd1\xc8\xcb +1";
    const auto length=static_cast<std::uint32_t>(std::strlen(value));std::memcpy(nativeText.data()+4,&length,4);std::memcpy(nativeText.data()+16,value,length+1);
    nativeColors.fill(0xff000000);for(unsigned i=7;i<length;++i)nativeColors[i]=0xff0000ff;
    const auto text=static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(nativeText.data()+16));
    const auto colors=static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(nativeColors.data()));
    auto* bytes=static_cast<std::byte*>(rich);std::memcpy(bytes,&text,4);std::memcpy(bytes+0x1c,&colors,4);std::memcpy(bytes+0x20,&length,4);std::memcpy(bytes+0x24,&length,4);SetLastError(9876);
}
struct NativeMemory : Memory {
    MemoryImage& fixture;
    explicit NativeMemory(MemoryImage& f):fixture(f){}
    bool read(std::uint32_t at,std::span<std::byte> out) const noexcept override {
        auto range=[&](const void* p,std::size_t n){const auto begin=reinterpret_cast<std::uintptr_t>(p);return at>=begin && std::uint64_t(at)+out.size()<=begin+n;};
        if((ownedRich && range(ownedRich,0x68)) || range(nativeText.data(),nativeText.size()) || range(nativeColors.data(),sizeof nativeColors)) {std::memcpy(out.data(),reinterpret_cast<void*>(at),out.size());return true;}
        return fixture.read(at,out);
    }
};
void richTooltips() {
    Fixture f;NativeMemory memory(f.memory);
    f.layout.trade.manager=0xb0000;f.layout.trade.tooltipBuild=static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&richBuild));
    f.layout.trade.richCreate=static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&richCreate));f.layout.trade.richDestroy=static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&richDestroy));
    const auto offer=readTrade(f.memory,f.layout).offers[0];SetLastError(4321);
    auto tooltip=buildTradeTooltip(memory,f.layout,offer,0);
    assert(tooltip.available && richCreated==1 && richBuilt==1 && richDestroyed==1 && !ownedRich && GetLastError()==4321);
    assert(tooltip.spans.size()==2 && tooltip.spans[0].text=="Helmet\n" && tooltip.spans[1].text=="ЗЩТ 344 ~ 346\nСИЛ +1" && tooltip.spans[1].color==0xff0000ff);
    assert(!buildTradeTooltip(memory,f.layout,offer,1).available && richCreated==1);
    TradeState cache;auto snapshot=readTrade(f.memory,f.layout);cache.replace(snapshot);
    cache.tooltip=tooltip;cache.tooltipIndex=0;cache.tooltipGeneration=snapshot.generation;
    ++snapshot.character;cache.replace(snapshot);
    assert(!cache.tooltip.available && cache.tooltipIndex==TradeLimit);
    cache.tooltip=tooltip;cache.tooltipIndex=0;++snapshot.offers[0].price;cache.replace(snapshot);
    assert(!cache.tooltip.available && cache.tooltipIndex==TradeLimit);
    TradeTooltip bad;f.memory.put(0xc0000,0xd0010u);f.memory.put(0xd0004,8193);assert(!readTradeTooltip(f.memory,0xc0000,bad));
    f.memory.put(0xd0004,1);f.memory.put(0xc001c,0xe0000u);f.memory.put(0xc0020,0);f.memory.put(0xc0024,1);assert(!readTradeTooltip(f.memory,0xc0000,bad));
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
    s.generation=3;t.observe(s,18);assert(t.updatedAt==18 && t.clock==18);
    ++s.character;t.observe(s,19);assert(t.requestedAt==0 && !t.loading);
}
}
int main(){snapshots();filtering();currencies();richTooltips();responses();std::cout<<"Trade prices, filters, tooltips, response recovery passed\n";}
