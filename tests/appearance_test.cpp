#include "sources/appearance_native.hpp"
#include "sources/appearance_inventory.hpp"
#include "settings.hpp"
#include <windows.h>
#include <MinHook.h>
#include <cassert>
#include <cstring>
#include <iostream>
using namespace ftools;
using namespace ftools::source;
struct LocalMemory : Memory {
    std::uint32_t denied=0;
    bool read(std::uint32_t address,std::span<std::byte> output) const noexcept override {
        if(denied && address<=denied && std::uint64_t(address)+output.size()>denied) return false;
        SIZE_T count=0;return ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(address),output.data(),output.size(),&count) && count==output.size();
    }
};
template<class T> std::uint32_t ptr(T* value) {return static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(value));}
template<class T> void put(std::byte* b,unsigned offset,const T& v) {std::memcpy(b+offset,&v,sizeof v);}
unsigned calls=0;std::uint32_t seen=0;
bool simulateWings=false;std::uint32_t seenWing=0;
#ifdef _MSC_VER
__declspec(noinline)
#else
__attribute__((noinline))
#endif
void __thiscall builder(void* actor,int,int,int,void*,bool) {
    ++calls;auto* bytes=static_cast<std::byte*>(actor);
    auto* indices=*reinterpret_cast<std::uint32_t**>(bytes+0xa20);
    auto start=*reinterpret_cast<std::uint32_t*>(bytes+0xa24);
    auto* items=*reinterpret_cast<std::byte**>(bytes+0xa2c);
    const auto index=indices[start+26];
    seen=index==UINT32_MAX ? 0:*reinterpret_cast<std::uint32_t*>(items+index*200+8);
    if(simulateWings) {
        const auto wing=indices[start+31];seenWing=wing==UINT32_MAX ? 0:*reinterpret_cast<std::uint32_t*>(items+wing*200+8);
        put(bytes,0x12b0,seenWing);put(bytes,0x12ac,std::uint32_t{seenWing ? 0x456700u:0u});
    }
}
int main(int argc,char** argv) {
    assert(argc==2);LocalMemory memory;ClientLayout layout;
    std::array<std::byte,0x1400> player{};
    std::uint32_t self=ptr(player.data());layout.player=ptr(&self);layout.appearanceActive=layout.player;
    std::array<std::uint32_t,64> indices;indices.fill(UINT32_MAX);indices[1+26]=0;
    std::array<std::byte,400> inventory{};put(inventory.data(),8,std::uint32_t{1});put(inventory.data(),0x70,std::uint16_t{42});
    std::array<std::uint32_t,4> container={ptr(indices.data()),1,33,ptr(inventory.data())};
    put(player.data(),0xa20,container);put(player.data(),0x170,std::uint32_t{5});put(player.data(),0x320,std::uint32_t{11});
    put(player.data(),0x16c,std::uint32_t{1});put(player.data(),0x178,std::uint32_t{0x123400});
    std::array<std::uint32_t,12> looks;looks.fill(77);put(player.data(),0x127c,looks);
    std::array<std::byte,0x300> property{};put(property.data(),0,std::uint32_t{2});
    std::memcpy(property.data()+4,"Test Hat",9);std::memcpy(property.data()+0x2a4,"hat.dds",8);
    put(property.data(),0xa8,std::uint32_t{26});put(property.data(),0x88,int{0});
    std::array<std::uint32_t,3> table={0,0,ptr(property.data())};std::uint32_t tablePointer=ptr(table.data()),count=table.size();
    layout.items=ptr(&tablePointer);layout.itemCount=ptr(&count);layout.appearanceBuild=ptr(&builder);
    AppearanceItem item;
    for(std::size_t i=0;i<7;++i) {
        put(property.data(),0xa8,AppearanceParts[i]);put(property.data(),0x78,std::uint32_t{i==2 ? 156u:0u});
        assert(readAppearanceItem(memory,layout,2,item) && item.slot==static_cast<int>(i) && item.gender==0 && item.name=="Test Hat");
    }
    put(property.data(),0xa8,std::uint32_t{31});put(property.data(),0x78,std::uint32_t{1});assert(!readAppearanceItem(memory,layout,2,item));
    put(property.data(),0xa8,std::uint32_t{26});assert(!readAppearanceItem(memory,layout,3,item));
    AppearanceOptions options;options.enabled=true;options.items[3]=2;
    const auto before=player;const auto originalInventory=inventory;
    AppearanceInventory view;assert(view.prepare(memory,self,options));assert(view.looks[0]==UINT32_MAX && view.looks[4]==77);
    bool threw=false;
    try {view.withView(player.data(),[&]{assert(*reinterpret_cast<std::uint32_t*>(player.data()+0xa24)==1);throw 1;});}
    catch(int) {threw=true;}
    assert(threw && player==before && inventory==originalInventory);
    memory.denied=container[0]+(1+26)*4;assert(!view.prepare(memory,self,options));memory.denied=0;
    assert(MH_Initialize()==MH_OK);int gender=-1;
    assert(updateNativeAppearance(memory,layout,options,gender)==AppearanceApply::Applied && gender==0 && calls==1 && seen==2);
    assert(player==before && inventory==originalInventory);
    using Call=void (__thiscall*)(void*,int,int,int,void*,bool);
    auto volatile invoke=reinterpret_cast<Call>(&builder);
    invoke(player.data(),0,0,0,reinterpret_cast<void*>(0x123400),false);assert(seen==2 && calls==2);
    // Other actors and preview models use the untouched game inventory.
    invoke(player.data(),0,0,0,reinterpret_cast<void*>(0x999900),false);assert(seen==1);
    auto other=player;invoke(other.data(),0,0,0,reinterpret_cast<void*>(0x123400),false);assert(seen==1);
    assert(updateNativeAppearance(memory,layout,options,gender)==AppearanceApply::Applied && calls==4);
    options.enabled=false;assert(updateNativeAppearance(memory,layout,options,gender)==AppearanceApply::Off && seen==1);
    assert(player==before && inventory==originalInventory);
    options.enabled=true;options.items[3]=3;assert(updateNativeAppearance(memory,layout,options,gender)==AppearanceApply::Error);
    options.items[3]=2;put(property.data(),0x88,int{1});assert(updateNativeAppearance(memory,layout,options,gender)==AppearanceApply::Error);
    put(property.data(),0x88,int{0});assert(updateNativeAppearance(memory,layout,options,gender)==AppearanceApply::Applied && seen==2);
    stopNativeAppearance();assert(seen==1 && player==before && inventory==originalInventory);
    const auto originalIndices=indices;
    indices[1+31]=1;put(inventory.data()+200,8,std::uint32_t{1});
    put(player.data(),0x12ac,std::uint32_t{0x456700});put(player.data(),0x12b0,std::uint32_t{1});
    put(property.data(),0xa8,AppearanceParts[2]);put(property.data(),0x78,std::uint32_t{156});
    simulateWings=true;AppearanceOptions wings;wings.enabled=true;wings.items[2]=2;
    assert(updateNativeAppearance(memory,layout,wings,gender)==AppearanceApply::Applied && seenWing==2);
    auto steady=calls;assert(updateNativeAppearance(memory,layout,wings,gender)==AppearanceApply::Applied && calls==steady);
    // The engine replaces only the wing attachment, retaining actor, world,
    // character and main-model identity. The next poll must repair that change.
    for(int cycle=0;cycle<3;++cycle) {
        put(player.data(),0x12b0,std::uint32_t{1});seenWing=1;
        assert(updateNativeAppearance(memory,layout,wings,gender)==AppearanceApply::Applied && seenWing==2 && calls==++steady);
        assert(updateNativeAppearance(memory,layout,wings,gender)==AppearanceApply::Applied && calls==steady);
    }
    put(player.data(),0x12ac,std::uint32_t{0});
    assert(updateNativeAppearance(memory,layout,wings,gender)==AppearanceApply::Applied && calls==++steady && seenWing==2);
    stopNativeAppearance();assert(seenWing==1);
    simulateWings=false;indices=originalIndices;inventory=originalInventory;player=before;
    put(property.data(),0xa8,AppearanceParts[3]);put(property.data(),0x78,std::uint32_t{0});
    AppearanceState state;auto catalog=std::make_shared<AppearanceCatalog>();catalog->status=AppearanceStatus::Ready;catalog->revision=1;
    catalog->items={{2,3,0,"ЁЛКА Hat","",tradeFold("ЁЛКА Hat")},{3,3,1,"Female","","female"},{4,4,-1,"Body","","body"}};
    state.catalog=catalog;state.slot=3;state.gender=0;std::strcpy(state.search.data(),"hat ёлка");state.filter();assert(state.visible==std::vector<std::size_t>{0});
    std::strcpy(state.search.data(),"2");state.dirty=true;state.filter();assert(state.visible.size()==1);
    state.search={};state.compatibleOnly=false;state.dirty=true;state.filter();assert(state.visible.size()==2);
    Settings settings;settings.language=Language::Russian;settings.appearance=options;
    const auto path=std::filesystem::path(argv[1])/"settings.ini";assert(saveSettings(path,settings));auto restored=loadSettings(path);
    assert(restored.appearance==settings.appearance && restored.language==Language::Russian);
    // A login gap destroys the previous actor. Saved choices apply to the next
    // local actor and model without opening the appearance page again.
    self=0;assert(updateNativeAppearance(memory,layout,restored.appearance,gender)==AppearanceApply::Waiting);
    auto reconnected=before;self=ptr(reconnected.data());put(reconnected.data(),0x320,std::uint32_t{9876});
    put(reconnected.data(),0x178,std::uint32_t{0x567800});put(reconnected.data(),0x16c,std::uint32_t{77});
    const auto untouched=reconnected;
    assert(updateNativeAppearance(memory,layout,restored.appearance,gender)==AppearanceApply::Applied && seen==2);
    assert(reconnected==untouched && player==before && inventory==originalInventory);
    stopNativeAppearance();assert(seen==1);
    std::cout<<"Seven slots, gender validation, name/ID filtering, saved settings, model-only view restoration, other actors/models and reset passed\n";
}
