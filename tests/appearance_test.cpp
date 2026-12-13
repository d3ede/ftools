#include "sources/appearance_native.hpp"
#include "sources/appearance_inventory.hpp"
#include "sources/appearance_weapon.hpp"
#include "settings.hpp"
#include <windows.h>
#include <MinHook.h>
#include <cassert>
#include <cstring>
#include <iostream>
#include <fstream>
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
bool simulateWeapons=false,missingMesh=false;
std::string seenMesh;int seenPart=0;unsigned meshCalls=0;std::uint32_t seenWeapon=0;
#ifdef _MSC_VER
__declspec(noinline)
#else
__attribute__((noinline))
#endif
int __thiscall loadMesh(void*,const char* name,int part) {
    ++meshCalls;seenMesh=name;seenPart=part;SetLastError(5317);
    return missingMesh && seenMesh=="Model/selected.o3d" ? -1:1;
}
using LoadMesh=int (__thiscall*)(void*,const char*,int);
LoadMesh volatile mesh=&loadMesh;
DWORD WINAPI otherThreadMesh(void*) {mesh(reinterpret_cast<void*>(0x123400),"Model/other-thread.o3d",10);return 0;}
void __thiscall modelName(void*,char* output,unsigned kind,unsigned id) {
    assert(kind==4 && id==2);std::strcpy(output,"Model/selected.o3d");SetLastError(9876);
}
#ifdef _MSC_VER
__declspec(noinline)
#else
__attribute__((noinline))
#endif
void __thiscall builder(void* actor,int,int,int,void* model,bool) {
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
    if(simulateWeapons) {
        const auto weapon=indices[start+10];seenWeapon=weapon==UINT32_MAX ? 0:*reinterpret_cast<std::uint32_t*>(items+weapon*200+8);
        if(seenWeapon)mesh(model,"Model/real.o3d",10);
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
    for(std::size_t i=0;i<AppearanceParts.size();++i) {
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
    // A weapon skin never enters the inventory/looks read view. The native
    // builder sees the real weapon, while only its mesh filename is substituted.
    indices[1+10]=1;put(inventory.data()+200,8,std::uint32_t{1});
    std::array<std::byte,0xb4> modelManager{};std::array<std::uint32_t,3> modelTable={0,0,ptr(property.data())};
    put(modelManager.data(),0xa0,ptr(modelTable.data()));put(modelManager.data(),0xb0,std::uint32_t{3});
    layout.appearanceWeapon={ptr(&loadMesh),ptr(&modelName),ptr(modelManager.data())};
    put(property.data(),0xa8,AppearanceParts[AppearanceWeaponSlot]);
    AppearanceOptions weapon;weapon.enabled=true;weapon.items[AppearanceWeaponSlot]=2;simulateWeapons=true;
    const auto weaponPlayer=player;const auto weaponInventory=inventory;
    assert(view.prepare(memory,self,weapon));
    assert(*reinterpret_cast<std::uint32_t*>(view.records[10].data()+8)==1 && view.looks==looks);
    for(auto style:{1u,2u,3u,4u,5u,6u,11u,12u}) {
        put(player.data(),0x11c0,style);const auto authentic=player;
        assert(updateNativeAppearance(memory,layout,weapon,gender)==AppearanceApply::Applied && seenMesh=="Model/selected.o3d" && seenWeapon==1 && seenPart==10);
        assert(player==authentic && inventory==weaponInventory);
        const auto stable=calls;assert(updateNativeAppearance(memory,layout,weapon,gender)==AppearanceApply::Applied && calls==stable);
        stopNativeAppearance();assert(seenMesh=="Model/real.o3d" && player==authentic && inventory==weaponInventory);
    }
    player=weaponPlayer;
    assert(updateNativeAppearance(memory,layout,weapon,gender)==AppearanceApply::Applied);
    const auto stable=calls;mesh(reinterpret_cast<void*>(0x123400),"Model/refreshed.o3d",10);
    assert(updateNativeAppearance(memory,layout,weapon,gender)==AppearanceApply::Applied && calls==stable+1 && seenMesh=="Model/selected.o3d");
    mesh(reinterpret_cast<void*>(0x999900),"Model/other.o3d",10);assert(seenMesh=="Model/other.o3d");
    {SetLastError(4321);WeaponAppearanceScope scope(memory,layout,0x123400,2);assert(scope.ready && GetLastError()==4321);
     assert(mesh(reinterpret_cast<void*>(0x123400),"Model/real.o3d",9)==1 && seenMesh=="Model/selected.o3d" && seenPart==9 && GetLastError()==5317);
     mesh(reinterpret_cast<void*>(0x123400),"Model/shield.o3d",11);assert(seenMesh=="Model/shield.o3d");
     const auto thread=CreateThread(nullptr,0,&otherThreadMesh,nullptr,0,nullptr);
     assert(thread && WaitForSingleObject(thread,10000)==WAIT_OBJECT_0);CloseHandle(thread);assert(seenMesh=="Model/other-thread.o3d");
     {WeaponAppearanceScope nested(memory,layout,0x999900,0);mesh(reinterpret_cast<void*>(0x123400),"Model/nested.o3d",10);assert(seenMesh=="Model/nested.o3d");}
     mesh(reinterpret_cast<void*>(0x123400),"Model/real.o3d",10);assert(seenMesh=="Model/selected.o3d");
     mesh(reinterpret_cast<void*>(0x123400),"",10);assert(seenMesh.empty());
     missingMesh=true;assert(mesh(reinterpret_cast<void*>(0x123400),"Model/real.o3d",10)==1 && scope.failed && seenMesh=="Model/real.o3d");missingMesh=false;}
    stopNativeAppearance();assert(player==weaponPlayer && inventory==weaponInventory);
    modelTable[2]=0;assert(updateNativeAppearance(memory,layout,weapon,gender)==AppearanceApply::Error && seenMesh=="Model/real.o3d");stopNativeAppearance();
    modelTable[2]=ptr(property.data());auto unsupported=layout;unsupported.appearanceWeapon={};
    assert(updateNativeAppearance(memory,unsupported,weapon,gender)==AppearanceApply::Unsupported);
    simulateWeapons=false;indices=originalIndices;inventory=originalInventory;player=before;
    put(property.data(),0xa8,AppearanceParts[3]);put(property.data(),0x78,std::uint32_t{0});
    AppearanceState state;auto catalog=std::make_shared<AppearanceCatalog>();catalog->status=AppearanceStatus::Ready;catalog->revision=1;
    catalog->items={{2,3,0,"ЁЛКА Hat","",tradeFold("ЁЛКА Hat")},{3,3,1,"Female","","female"},{4,4,-1,"Body","","body"}};
    state.catalog=catalog;state.slot=3;state.gender=0;std::strcpy(state.search.data(),"hat ёлка");state.filter();assert(state.visible==std::vector<std::size_t>{0});
    std::strcpy(state.search.data(),"2");state.dirty=true;state.filter();assert(state.visible.size()==1);
    state.search={};state.compatibleOnly=false;state.dirty=true;state.filter();assert(state.visible.size()==2);
    Settings settings;settings.language=Language::Russian;settings.appearance=options;settings.appearance.items[AppearanceWeaponSlot]=2;
    assert(!settings.appearance.weaponGlow.active());settings.appearance.weaponGlow={3,20};
    const auto path=std::filesystem::path(argv[1])/"settings.ini";assert(saveSettings(path,settings));auto restored=loadSettings(path);
    assert(restored.appearance==settings.appearance && restored.language==Language::Russian);
    for(int element=1;element<=5;++element)for(int level=1;level<=20;++level) {
        settings.appearance.weaponGlow={element,level};assert(saveSettings(path,settings));
        assert(loadSettings(path).appearance.weaponGlow==settings.appearance.weaponGlow);
    }
    {std::ofstream invalid(path);invalid<<"appearance.weaponGlow.element=-1\nappearance.weaponGlow.level=21\n";}
    assert(loadSettings(path).appearance.weaponGlow==AppearanceGlow{});
    restored.appearance.weaponGlow={};
    restored.appearance.items[AppearanceWeaponSlot]=0; // Reconnection below exercises the original hat fixture.
    // A login gap destroys the previous actor. Saved choices apply to the next
    // local actor and model without opening the appearance page again.
    self=0;assert(updateNativeAppearance(memory,layout,restored.appearance,gender)==AppearanceApply::Waiting);
    auto reconnected=before;self=ptr(reconnected.data());put(reconnected.data(),0x320,std::uint32_t{9876});
    put(reconnected.data(),0x178,std::uint32_t{0x567800});put(reconnected.data(),0x16c,std::uint32_t{77});
    const auto untouched=reconnected;
    assert(updateNativeAppearance(memory,layout,restored.appearance,gender)==AppearanceApply::Applied && seen==2);
    assert(reconnected==untouched && player==before && inventory==originalInventory);
    stopNativeAppearance();assert(seen==1);
    std::cout<<"Eight slots, weapon mesh-only substitution, real equipment/looks and attack-style preservation, native refresh, nested scopes, failure restoration, other actors/models, saved settings and reconnect passed\n";
}
