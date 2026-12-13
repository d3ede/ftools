#include "sources/appearance_weapon.hpp"
#include <windows.h>
#include <cassert>
#include <cstring>
#include <iostream>
#include <filesystem>
#include <stdexcept>
using namespace ftools;
using namespace ftools::source;
struct LocalMemory:Memory {
    std::uint32_t denied=0;
    bool read(std::uint32_t at,std::span<std::byte> out) const noexcept override {
        // Match Reader::Impl, including the production per-read size limit.
        if(out.empty() || out.size()>65536 || (denied && at<=denied && std::uint64_t(at)+out.size()>denied))return false;
        SIZE_T size=0;return ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(at),out.data(),out.size(),&size)&&size==out.size();
    }
};
template<class T> std::uint32_t addr(T* p){return reinterpret_cast<std::uintptr_t>(p);}
template<class T> void put(void* p,unsigned at,const T& v){std::memcpy(static_cast<std::byte*>(p)+at,&v,sizeof v);}
template<class T> T get(const void* p,unsigned at){T v;std::memcpy(&v,static_cast<const std::byte*>(p)+at,sizeof v);return v;}
using Model=std::array<std::byte,0x15c>;
Model realModel{},ownedModel{},foreignModel{};
std::array<std::byte,0x1400> actor{};
std::array<std::byte,0x154> skeleton{};
std::array<std::byte,0x40> element{};
std::array<std::byte,0x1fc> rightPart{},leftPart{};
std::array<float,96> bones{};
std::vector<AppearanceMotionName> names(4096);
std::array<unsigned,4096> motionObjects{};
std::array<std::uint32_t,32> methods{};
unsigned loads=0,created=0,destroyed=0,lastVisual=UINT_MAX,lastResource=0,lastKind=0,lastType=0;
unsigned lastLookup=0,effectStyle=15;
std::string lastName;
int lastLevel=0,lastElement=0;float lastOffset=0,drawFrame=0;
bool throwDraw=false;
bool throwWings=false;float wingRotation=0,wingPosition=0;
bool glowFixture=false,throwEffects=false;unsigned effectCalls=0,seenFlags=0;
void __thiscall destroy(void* object,unsigned flags){assert(object==ownedModel.data() && flags==1);++destroyed;}
void* __thiscall create(void*,void*,unsigned type,unsigned id,bool owned){
    assert(type==5&&(id==11||id==12)&&owned);++created;ownedModel={};
    put(ownedModel.data(),0,addr(methods.data()));put(ownedModel.data(),0x90,addr(element.data()));
    put(ownedModel.data(),0x100,addr(skeleton.data()));return ownedModel.data();
}
void* __thiscall parts(void* object,int slot){assert(object==realModel.data());return slot==10?rightPart.data():slot==9?leftPart.data():nullptr;}
void __thiscall parent(void* object,int slot,int bone){assert(object==realModel.data()&&slot==10&&bone==2);put(rightPart.data(),0,bone);put(rightPart.data(),0x48,123.f);}
void* __thiscall hand(void*,int slot){assert(slot==10);return nullptr;}
int __thiscall paired(void*){return false;}
#ifdef _MSC_VER
#define NOINLINE __declspec(noinline)
#else
#define NOINLINE __attribute__((noinline))
#endif
NOINLINE void __thiscall wings(void*,void*,void* model,const void*) {
    assert(model==realModel.data());wingRotation=bones[64];wingPosition=bones[80];
    if(throwWings)throw std::runtime_error("aborted wing draw");
    SetLastError(765);
}
using Wings=void (__thiscall*)(void*,void*,void*,const void*);
Wings volatile drawWings=&wings;
NOINLINE int __thiscall motion(void*,void* model,unsigned type,unsigned id,unsigned animation){
    assert(type==5&&(id==11||id==12)&&animation<motionObjects.size());++loads;
    put(model,0x108,addr(&motionObjects[animation]));put(model,0x104,addr(&motionObjects[animation]));
    put(model,0xa8,int{animation>=2385&&animation<=2413?60:40});SetLastError(998);return 123;
}
// Match the client's nonstandard xmm3/thiscall AnimateBone ABI exactly.
#ifdef _MSC_VER
__declspec(naked) void animate(){__asm {mov edx,[esp+4] movss [edx],xmm3 ret 24}}
#else
__attribute__((naked,noinline)) void animate(){__asm__ volatile("movl 4(%esp),%edx\nmovss %xmm3,(%edx)\nretl $24");}
#endif
NOINLINE void* __thiscall modelElement(void*,unsigned type,unsigned id){assert(type==3);lastLookup=id;return element.data();}
using Element=void* (__thiscall*)(void*,unsigned,unsigned);Element volatile lookup=&modelElement;
NOINLINE void __thiscall modelName(void* manager,char* output,unsigned type,unsigned id){lookup(manager,type,id);std::strcpy(output,"fly_wfx_wind_bow_lv_1");}
using Name=void (__thiscall*)(void*,char*,unsigned,unsigned);Name volatile name=&modelName;
NOINLINE void __thiscall effectCreate(void*,void*,const float* offset,unsigned resource){char file[260]{};name(nullptr,file,3,resource);lastName=file;lastResource=resource;lastOffset=offset[0];SetLastError(567);}
using CreateEffect=void (__thiscall*)(void*,void*,const float*,unsigned);
CreateEffect volatile makeEffect=&effectCreate;
NOINLINE void __thiscall weaponEffect(void* model,int slot,unsigned kind,const void*,int type,int level,int elementLevel){
    ++effectCalls;
    assert(model==realModel.data()&&(slot==10||slot==9));lastKind=kind;lastType=type;lastLevel=level;lastElement=elementLevel;
    unsigned resource=2240;
    if(glowFixture) {
        // Native helper: types 8/10 select electricity/water, respectively.
        unsigned family=0;
        switch(type){case 7:family=5;break;case 8:family=20;break;case 10:family=10;break;
            case 11:family=15;break;case 12:family=25;break;default:assert(false);}
        const unsigned tier=elementLevel>=20?5:elementLevel>=16?4:elementLevel>=11?3:elementLevel>=6?2:1;
        resource=2225+family+tier-1;
    }
    float offset[3]={0,2,3};makeEffect(nullptr,nullptr,offset,resource);assert(offset[0]==0&&offset[1]==2&&offset[2]==3);
}
using WeaponEffect=void (__thiscall*)(void*,int,unsigned,const void*,int,int,int);
WeaponEffect volatile glow=&weaponEffect;
NOINLINE void __thiscall effects(void* model,void*,const void* world,unsigned left,unsigned right,int levelLeft,int levelRight){
    if(glowFixture) {
        assert(model==realModel.data() && left==3 && right==12 && levelLeft==7);
        seenFlags=get<unsigned>(rightPart.data(),0x1f4);
        if(throwEffects)throw std::runtime_error("aborted glow draw");
        constexpr std::array<unsigned,5> flags={0x8000,0x10000,0x40000,0x20000,0x80000};
        constexpr std::array<int,5> types={7,8,11,10,12};
        for(unsigned i=0;i<flags.size();++i)if(seenFlags&flags[i])glow(model,10,right,world,types[i],10,levelRight);
        return;
    }
    assert(model==realModel.data()&&left==3&&right==12&&levelLeft==7&&levelRight==20);
    assert(get<int>(rightPart.data(),0)==2 && bones[0]==drawFrame);
    assert(get<std::uint32_t>(model,0x108)==addr(&motionObjects[2328]));
    glow(model,10,right,world,effectStyle,10,levelRight);
}
NOINLINE int __thiscall draw(void* model,void*,const void*){
    if(model==realModel.data()) {
        lastVisual=(get<std::uint32_t>(model,0x108)-addr(motionObjects.data()))/4;
        drawFrame=get<float>(model,0xa0);bones[0]=drawFrame;bones[64]=drawFrame+100;bones[80]=drawFrame+200;
        if((lastVisual>=2385&&lastVisual<=2413)||lastVisual==BowRunMotion||lastVisual==3001||lastVisual==3002) {
            assert(get<int>(rightPart.data(),0)==2&&get<float>(rightPart.data(),0x48)==123.f);
            assert((get<unsigned>(leftPart.data(),0x1f4)&0x40)!=0);
        }
        if(throwDraw)throw std::runtime_error("aborted native draw");
    }
    SetLastError(678);return 42;
}
using Motion=int (__thiscall*)(void*,void*,unsigned,unsigned,unsigned);
using Draw=int (__thiscall*)(void*,void*,const void*);
using Effects=void (__thiscall*)(void*,void*,const void*,unsigned,unsigned,int,int);
Motion volatile animateModel=&motion;Draw volatile drawModel=&draw;Effects volatile drawEffects=&effects;
DWORD WINAPI otherThread(void*){drawModel(foreignModel.data(),nullptr,nullptr);return 0;}
DWORD WINAPI disconnectThread(void*){stopWeaponAppearancePose();return 0;}
DWORD WINAPI otherEffectsThread(void*){drawEffects(realModel.data(),nullptr,nullptr,3,12,7,20);return 0;}
int main(int argc,char** argv){
    assert(argc==1||argc==2);
    if(argc==2) {
        unsigned checked=0;const auto folder=std::filesystem::path(argv[1])/"SFX";
        for(unsigned id=2195;id<2225;++id) {
            const auto file=crossbowVisualEffectName(id);
            assert(std::filesystem::is_regular_file(folder/(std::string(file.data())+".sfx")));++checked;
        }
        std::cout<<"Client crossbow glow resources: "<<checked<<" native files found\n";
    }
    LocalMemory memory;ClientLayout layout;std::uint32_t self=addr(actor.data()),device=0x123400;
    layout.player=addr(&self);layout.appearancePreview={addr(&create),addr(&motion),0,0,1,0,addr(&device),0,0};
    layout.appearancePose={addr(&hand),addr(&paired),addr(&draw),addr(&effects),addr(&parts),addr(&parent),addr(&animate),addr(&weaponEffect),addr(&effectCreate),addr(&modelElement),addr(&wings)};
    layout.appearanceWeapon.name=addr(&modelName);
    methods[0]=addr(&destroy);put(skeleton.data(),0x44,unsigned{6});put(skeleton.data(),0x150,unsigned{2});
    put(element.data(),0x38,static_cast<unsigned>(names.size()));put(element.data(),0x3c,addr(names.data()));
    for(unsigned i=2385;i<=2413;++i)std::strcpy(names[i].data(),"Crossbow");
    std::strcpy(names[2385].data(),"AtkStand-15");std::strcpy(names[2328].data(),"AtkStand-13");
    std::strcpy(names[5].data(),"GenRun");
    std::strcpy(names[BowRunMotion].data(),"AtkRun-13");
    std::strcpy(names[3000].data(),"SklAcrAimed");std::strcpy(names[3001].data(),"SklCracksAimed");
    std::strcpy(names[3002].data(),"SklCracksBow");std::strcpy(names[3003].data(),"SklWizard");std::strcpy(names[3004].data(),"mot_baseDance");
    put(actor.data(),0x170,unsigned{5});put(actor.data(),0x174,unsigned{11});put(actor.data(),0x178,addr(realModel.data()));
    put(actor.data(),0x320,unsigned{1});put(actor.data(),0x16c,unsigned{2});
    std::array<unsigned,3> action={0,0,1};put(actor.data(),0x324,addr(action.data()));
    std::array<unsigned,33> indices;indices.fill(UINT_MAX);indices[11]=0;
    std::array<std::byte,200> item{};put(item.data(),8,unsigned{197});
    put(actor.data(),0xa20,std::array<unsigned,4>{addr(indices.data()),1,33,addr(item.data())});
    put(realModel.data(),0x100,addr(skeleton.data()));put(realModel.data(),0x118,addr(bones.data()));
    put(rightPart.data(),0,int{1});const auto partBefore=rightPart,leftBefore=leftPart;
    auto apply=[&] {const auto before=actor;const auto beforeItem=item;const auto beforeIndices=indices;
        SetLastError(777);assert(updateWeaponAppearancePose(memory,layout,self,AppearanceCrossbowItem));
        assert(GetLastError()==777&&actor==before&&item==beforeItem&&indices==beforeIndices);};
    auto realMotion=[&](unsigned resource,unsigned actionId){
        assert(animateModel(nullptr,realModel.data(),5,get<unsigned>(actor.data(),0x174),resource)==123);
        put(actor.data(),0x35c,actionId);put(realModel.data(),0xa0,10.f);put(realModel.data(),0xa4,9.f);put(realModel.data(),0xa8,int{20});
    };
    auto checkDraw=[&](unsigned expected){const auto before=realModel;const auto beforeActor=actor;const auto beforePart=rightPart;
        assert(drawModel(realModel.data(),nullptr,nullptr)==42&&lastVisual==expected&&GetLastError()==678);
        assert(realModel==before&&actor==beforeActor&&rightPart==beforePart&&leftPart==leftBefore&&bones[0]==10.f);};
    for(unsigned gender:{11u,12u}) {
        put(actor.data(),0x174,gender);realMotion(2328,0);apply();checkDraw(2385);
        assert(std::abs(drawFrame-10.f/19.f*59.f)<.001f);
        const auto authenticBones=bones;const auto authenticActor=actor;
        drawWings(actor.data(),nullptr,realModel.data(),nullptr);
        assert(wingRotation==drawFrame+100 && wingPosition==drawFrame+200 && GetLastError()==765);
        assert(bones==authenticBones && actor==authenticActor);
        throwWings=true;try {drawWings(actor.data(),nullptr,realModel.data(),nullptr);assert(false);}catch(const std::runtime_error&){}
        throwWings=false;assert(bones==authenticBones);
        drawWings(nullptr,nullptr,realModel.data(),nullptr);assert(wingRotation==authenticBones[64]);
        put(realModel.data(),0xa0,11.f);drawWings(actor.data(),nullptr,realModel.data(),nullptr);
        assert(wingPosition==authenticBones[80]);put(realModel.data(),0xa0,10.f);
        const auto authentic=realModel;drawEffects(realModel.data(),nullptr,nullptr,3,12,7,20);
        assert(realModel==authentic&&bones[0]==10&&rightPart==partBefore&&leftPart==leftBefore);
        assert(lastResource==2210&&lastOffset==.1f&&lastKind==12&&lastType==15&&lastLevel==10&&lastElement==20);
        assert(lastLookup==2240&&lastName=="fly_wfx_wind_crossbow_lv_1");
        for(effectStyle=7;effectStyle<=12;++effectStyle) {
            drawEffects(realModel.data(),nullptr,nullptr,3,12,7,20);
            assert(lastName=="fly_wfx_wind_crossbow_lv_1"&&lastResource==2210&&lastLookup==2240);
            assert(lastType==static_cast<int>(effectStyle)&&lastLevel==10&&lastElement==20);
        }
        effectStyle=15;
        glow(realModel.data(),10,3,nullptr,11,10,20);assert(lastResource==2240&&lastName=="fly_wfx_wind_bow_lv_1"&&lastOffset==0&&lastKind==3);
        for(unsigned actionId:{1u,2u,3u,5u,6u,13u,20u,23u,24u,25u,28u}){realMotion(2328,actionId);checkDraw(actionId==5 ? BowRunMotion:2385+actionId);}
        realMotion(BowRunMotion,5);checkDraw(BowRunMotion);realMotion(5,5);checkDraw(BowRunMotion);
        realMotion(3000,3000);checkDraw(3001);realMotion(3003,3003);checkDraw(3002);realMotion(3004,3004);checkDraw(3004);
        realMotion(2328,0);throwDraw=true;try{drawModel(realModel.data(),nullptr,nullptr);assert(false);}catch(const std::runtime_error&){}
        throwDraw=false;assert(get<std::uint32_t>(realModel.data(),0x108)==addr(&motionObjects[2328])&&rightPart==partBefore&&bones[0]==10.f);
        const auto thread=CreateThread(nullptr,0,&otherThread,nullptr,0,nullptr);assert(thread&&WaitForSingleObject(thread,10000)==WAIT_OBJECT_0);CloseHandle(thread);
        action[2]=0x100;checkDraw(2328);action[2]=1;stopWeaponAppearancePose();checkDraw(2328);
    }
    for(unsigned effect=2225;effect<2255;++effect)assert(crossbowVisualEffect(effect)==effect-30);
    assert(crossbowVisualEffect(2224)==2224&&crossbowVisualEffect(2255)==2255&&crossbowVisualEffect(2180)==2180);
    assert(appearanceVisualFrame(NAN,20,60)==0&&appearanceVisualFrame(10,1,60)==0);
    realMotion(2328,0);apply();self=0;stopWeaponAppearancePose();self=addr(actor.data());
    apply();const auto thread=CreateThread(nullptr,0,&disconnectThread,nullptr,0,nullptr);
    assert(thread&&WaitForSingleObject(thread,10000)==WAIT_OBJECT_0);CloseHandle(thread);
    checkDraw(2328);apply();checkDraw(2385);stopWeaponAppearancePose();
    indices[11]=UINT_MAX;const auto count=created;apply();assert(created==count);indices[11]=0;
    auto missing=layout;missing.appearancePose.render=0;assert(!updateWeaponAppearancePose(memory,missing,self,AppearanceCrossbowItem));
    assert(created==destroyed);
    memory.denied=addr(names.data())+65536;
    assert(!updateWeaponAppearancePose(memory,layout,self,AppearanceCrossbowItem));
    stopWeaponAppearancePose();assert(created==destroyed);memory.denied=0;
    apply();checkDraw(2385);stopWeaponAppearancePose();assert(created==destroyed);
    // Adding and replacing local weapon glow needs no mesh override or real upgrade.
    glowFixture=true;put(rightPart.data(),4,unsigned{1});const auto nativePart=rightPart;
    const auto actorBefore=actor;const auto itemBefore=item;const auto baseLoads=created;
    for(unsigned flags:{0u,0x03004080u})for(int element=1;element<=5;++element)for(int level=1;level<=20;++level) {
        put(rightPart.data(),0x1f4,flags);const auto before=rightPart;const AppearanceGlow selection{element,level};
        assert(updateWeaponAppearancePose(memory,layout,self,0,selection));
        realMotion(2328,0);checkDraw(2328);const auto beforeBones=bones;
        const auto count=effectCalls;drawEffects(realModel.data(),nullptr,nullptr,3,12,7,20);
        assert(effectCalls==count+1 && seenFlags==((flags&~0xf8f80u)|selection.flag()));
        constexpr std::array<unsigned,5> types={7,10,11,8,12};
        assert(lastType==types[element-1] && lastElement==std::max(3,level) && lastLevel==10);
        const unsigned tier=level>=20?5:level>=16?4:level>=11?3:level>=6?2:1;
        assert(lastResource==2225+element*5+tier-1);
        assert(rightPart==before && bones==beforeBones && actor==actorBefore && item==itemBefore);
    }
    assert(created==baseLoads);
    const auto foreign=CreateThread(nullptr,0,&otherEffectsThread,nullptr,0,nullptr);
    assert(foreign && WaitForSingleObject(foreign,10000)==WAIT_OBJECT_0);CloseHandle(foreign);assert(seenFlags==0x03004080u);
    action[2]=0x100;drawEffects(realModel.data(),nullptr,nullptr,3,12,7,20);assert(seenFlags==0x03004080u);action[2]=1;
    put(rightPart.data(),4,unsigned{0});drawEffects(realModel.data(),nullptr,nullptr,3,12,7,20);assert(seenFlags==0x03004080u);put(rightPart.data(),4,unsigned{1});
    throwEffects=true;const auto partBeforeThrow=rightPart;
    try {drawEffects(realModel.data(),nullptr,nullptr,3,12,7,20);assert(false);}catch(const std::runtime_error&){}
    throwEffects=false;assert(rightPart==partBeforeThrow);
    stopWeaponAppearancePose();drawEffects(realModel.data(),nullptr,nullptr,3,12,7,20);assert(seenFlags==0x03004080u);
    rightPart=nativePart;
    // The same selection on the crossbow still selects its own SFX and visual grip.
    assert(updateWeaponAppearancePose(memory,layout,self,AppearanceCrossbowItem,{3,20}));
    realMotion(2328,0);checkDraw(2385);drawEffects(realModel.data(),nullptr,nullptr,3,12,7,20);
    assert(lastType==11 && lastElement==20 && lastName=="fly_wfx_wind_crossbow_lv_5");
    for(const auto [element,name]:{std::pair{2,"fly_wfx_water_crossbow_lv_5"},std::pair{4,"fly_wfx_electronic_crossbow_lv_5"}}) {
        assert(updateWeaponAppearancePose(memory,layout,self,AppearanceCrossbowItem,{element,20}));
        checkDraw(2385);drawEffects(realModel.data(),nullptr,nullptr,3,12,7,20);assert(lastName==name);
    }
    assert(updateWeaponAppearancePose(memory,layout,self,0,{3,20}));
    assert(updateWeaponAppearancePose(memory,layout,self,AppearanceCrossbowItem,{3,20}));checkDraw(2385);
    stopWeaponAppearancePose();rightPart=partBefore;
    std::cout<<"Crossbow render-only movement, shooting and skills; xmm3 ABI; normalized frames; authentic motion/event state; right-hand attachment; elemental/arcane resources and levels; exception/thread/flight/reset isolation passed\n";
}
