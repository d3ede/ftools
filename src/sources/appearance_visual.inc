// Included in appearance_weapon.cpp's internal namespace.
template<class T> T visualField(std::uint32_t object,unsigned offset) {
    T value{};poseRead(object+offset,value);return value;
}
template<class T> void visualSet(std::uint32_t object,unsigned offset,const T& value) {
    std::memcpy(reinterpret_cast<void*>(object+offset),&value,sizeof value);
}
void releaseVisualModel() {
    if(!pose.owned)return;
    using Destroy=void (__thiscall*)(void*,unsigned);
    if(pose.ownedDestroy)reinterpret_cast<Destroy>(pose.ownedDestroy)(reinterpret_cast<void*>(pose.owned),1);
    pose.owned=pose.ownedDestroy=0;
    pose.loaded=UINT_MAX;pose.cachedMotion=pose.cachedBones=0;pose.cachedFrame=-1;
}
bool createVisualModel() {
    if(pose.owned)return !pose.motions.empty();
    const auto& api=pose.layout.appearancePreview;
    const auto device=visualField<std::uint32_t>(api.device,0),id=visualField<unsigned>(pose.player,0x174);
    if(device<0x10000 || (id!=11 && id!=12))return false;
    using Create=void* (__thiscall*)(void*,void*,unsigned,unsigned,bool);
    pose.owned=reinterpret_cast<std::uintptr_t>(reinterpret_cast<Create>(api.create)(reinterpret_cast<void*>(api.models),reinterpret_cast<void*>(device),5,id,true));
    if(!pose.owned)return false;
    pose.ownedDestroy=visualField<std::uint32_t>(visualField<std::uint32_t>(pose.owned,0),0);
    if(!pose.ownedDestroy)return false;
    const auto element=visualField<std::uint32_t>(pose.owned,0x90),count=visualField<unsigned>(element,0x38),names=visualField<std::uint32_t>(element,0x3c);
    if(count<=AppearanceCrossbowStand+28 || count>8192 || names<0x10000 || std::uint64_t(names)+count*32ull>UINT32_MAX)return false;
    pose.motions.resize(count);
    auto bytes=std::as_writable_bytes(std::span(pose.motions));
    // The production Memory provider accepts at most 64 KiB per read. Human
    // motion catalogs exceed that limit even in the supported client.
    for(std::size_t offset=0;offset<bytes.size();offset+=65536)
        if(!pose.memory->read(names+static_cast<std::uint32_t>(offset),bytes.subspan(offset,std::min<std::size_t>(65536,bytes.size()-offset))))return false;
    for(unsigned at=0;at<29;++at)if(appearanceMotionName(pose.motions[AppearanceCrossbowStand+at]).empty())return false;
    return appearanceMotionName(pose.motions[AppearanceCrossbowStand])=="AtkStand-15";
}
unsigned naturalVisualMotion(unsigned action) {
    const auto current=visualField<std::uint32_t>(pose.model,0x108);
    if(current==pose.naturalPointer)return pose.natural;
    if(action>28)return action;
    const auto options=visualField<unsigned>(pose.player,0x360),flags=visualField<unsigned>(visualField<std::uint32_t>(pose.player,0x324),8);
    if(!(flags&1) || (options&2))return action;
    using Hand=void* (__thiscall*)(void*,int);using Dual=int (__thiscall*)(void*);
    const auto property=reinterpret_cast<std::uintptr_t>(reinterpret_cast<Hand>(pose.layout.appearancePose.hand)(reinterpret_cast<void*>(pose.player),10));
    if(property<0x10000 || property>UINT32_MAX-0xa4)return UINT_MAX;
    const auto kind=visualField<unsigned>(property,0x78),handed=visualField<unsigned>(property,0xa0),job=visualField<unsigned>(pose.player,0x6c0);
    unsigned base=200;
    if(reinterpret_cast<Dual>(pose.layout.appearancePose.dual)(reinterpret_cast<void*>(pose.player)))base=900;
    else switch(kind) {
    case 2:base=handed==2 ? 800:200;break;case 3:base=handed==2 ? 800:500;break;
    case 4:base=400;break;case 5:base=700;break;case 6:base=(job==12 || job==22 || job==30 || job==38) ? 2200:300;break;
    case 7:base=600;break;case 11:base=2356;break;case 12:base=2328;break;
    }
    return action+base;
}
// The supported client's optimized AnimateBone ABI carries the current frame
// in xmm3 and six arguments on the stack. Do not call it as ordinary thiscall.
#ifdef _MSC_VER
__declspec(naked) void __cdecl animateVisualBones(std::uint32_t,std::uint32_t,std::uint32_t,std::uint32_t,float,int,int,int,float) {
    __asm {
        push ebp
        mov ebp,esp
        push [ebp+40]
        push [ebp+36]
        push [ebp+32]
        push [ebp+28]
        push [ebp+20]
        push [ebp+16]
        movss xmm3,[ebp+24]
        mov ecx,[ebp+12]
        call [ebp+8]
        mov esp,ebp
        pop ebp
        ret
    }
}
#else
__attribute__((naked,noinline)) void __cdecl animateVisualBones(std::uint32_t,std::uint32_t,std::uint32_t,std::uint32_t,float,int,int,int,float) {
    __asm__ volatile("pushl %ebp\nmovl %esp,%ebp\npushl 40(%ebp)\npushl 36(%ebp)\npushl 32(%ebp)\npushl 28(%ebp)\npushl 20(%ebp)\npushl 16(%ebp)\nmovss 24(%ebp),%xmm3\nmovl 12(%ebp),%ecx\ncall *8(%ebp)\nmovl %ebp,%esp\npopl %ebp\nretl");
}
#endif
bool visualOwner(void* model) {
    const auto thread=poseThread.load(std::memory_order_acquire);
    return thread && thread==GetCurrentThreadId() && (pose.modelId==11 || pose.modelId==12) && !drawing &&
        reinterpret_cast<std::uintptr_t>(model)==pose.model && samePoseOwner() && equippedPoseHand() && groundedPose();
}
struct VisualScope {
    std::array<std::byte,128*64> bones{};
    std::array<std::byte,0x148> part{};
    std::array<std::byte,0x15c> model{};
    std::uint32_t boneAddress=0,partAddress=0,other=0,otherFlags=0;
    unsigned boneCount=0;bool active=false;
    void* previous=visualModel;
    VisualScope(bool effects) {
        if(pose.item!=AppearanceCrossbowItem || !pose.owned || !poseRead(pose.model,model))return;
        const auto skeleton=visualField<std::uint32_t>(pose.model,0x100);
        boneCount=visualField<unsigned>(skeleton,0x44);boneAddress=visualField<std::uint32_t>(pose.model,0x118);
        if(!skeleton || skeleton!=visualField<std::uint32_t>(pose.owned,0x100) || !boneCount || boneCount>128 ||
           boneAddress<0x10000 || std::uint64_t(boneAddress)+boneCount*64ull>UINT32_MAX)return;
        const auto current=visualField<std::uint32_t>(pose.model,0x108);
        const auto frame=visualField<float>(pose.model,0xa0);
        const auto realMax=visualField<int>(pose.model,0xa8);
        if(!current || !std::isfinite(frame) || realMax<1 || realMax>1000000)return;
        if(effects) {
            if(pose.cachedMotion!=current || pose.cachedFrame!=frame || pose.cachedBones!=boneCount)return;
        } else {
            const auto action=visualField<unsigned>(pose.player,0x35c),natural=naturalVisualMotion(action);
            const auto selected=crossbowVisualMotion(natural,action,pose.motions);
            if(selected==UINT_MAX || selected>=pose.motions.size() || appearanceMotionName(pose.motions[selected]).empty())return;
            if(pose.loaded!=selected) {
                originalMotion(reinterpret_cast<void*>(pose.layout.appearancePreview.models),reinterpret_cast<void*>(pose.owned),5,
                    visualField<unsigned>(pose.player,0x174),selected);
                pose.loaded=selected;
            }
            if(!visualField<std::uint32_t>(pose.owned,0x108) || visualField<int>(pose.owned,0xa8)<1)return;
            // Maintain the authentic skeleton exactly as the native renderer
            // would, then keep the visual pose inside this synchronous draw.
            const auto next=static_cast<int>(frame)+1<realMax ? static_cast<int>(frame)+1:
                ((visualField<unsigned>(pose.model,0xb4)&4) ? 0:realMax-1);
            animateVisualBones(pose.layout.appearancePose.animate,current,boneAddress,visualField<std::uint32_t>(pose.model,0x104),
                frame,next,visualField<int>(pose.model,0x114),visualField<int>(pose.model,0xe4),visualField<float>(pose.model,0xe8));
        }
        if(!pose.memory->read(boneAddress,std::span(bones).first(boneCount*64)))return;
        using Parts=void* (__thiscall*)(void*,int);
        auto get=reinterpret_cast<Parts>(pose.layout.appearancePose.parts);
        partAddress=reinterpret_cast<std::uintptr_t>(get(reinterpret_cast<void*>(pose.model),10));
        if(!partAddress || !poseRead(partAddress,part))return;
        if(!prepareWeaponAppearanceGrip(*pose.memory,pose.layout,pose.model,AppearanceCrossbowItem))return;
        other=reinterpret_cast<std::uintptr_t>(get(reinterpret_cast<void*>(pose.model),9));
        if(other) {otherFlags=visualField<unsigned>(other,0x1f4);visualSet(other,0x1f4,otherFlags|0x40);}
        if(effects)std::memcpy(reinterpret_cast<void*>(boneAddress),pose.visualBones.data(),boneCount*64);
        else {
            const auto motion=visualField<std::uint32_t>(pose.owned,0x108);const auto count=visualField<int>(pose.owned,0xa8);
            visualSet(pose.model,0xa0,appearanceVisualFrame(frame,realMax,count));
            visualSet(pose.model,0xa4,appearanceVisualFrame(visualField<float>(pose.model,0xa4),realMax,count));
            visualSet(pose.model,0xa8,count);visualSet(pose.model,0x104,motion);visualSet(pose.model,0x108,motion);
            visualSet(pose.model,0x114,int{0});visualSet(pose.model,0xe4,int{0});visualSet(pose.model,0xe8,1.f);
        }
        active=true;drawing=true;visualModel=reinterpret_cast<void*>(pose.model);
    }
    void capture() {
        if(!active)return;
        std::memcpy(pose.visualBones.data(),reinterpret_cast<void*>(boneAddress),boneCount*64);
        std::memcpy(&pose.cachedMotion,model.data()+0x108,4);std::memcpy(&pose.cachedFrame,model.data()+0xa0,4);pose.cachedBones=boneCount;
    }
    ~VisualScope() {
        if(!active)return;
        for(auto [offset,size]:{std::pair{0xa0u,12u},{0xe4u,8u},{0x104u,8u},{0x114u,4u}})
            std::memcpy(reinterpret_cast<void*>(pose.model+offset),model.data()+offset,size);
        std::memcpy(reinterpret_cast<void*>(boneAddress),bones.data(),boneCount*64);
        std::memcpy(reinterpret_cast<void*>(partAddress),part.data(),part.size());
        if(other)visualSet(other,0x1f4,otherFlags);
        visualModel=previous;drawing=false;
    }
};
int __fastcall drawVisual(void* model,void*,void* device,const void* world) {
    const auto error=GetLastError();
    if(!poseThread.load(std::memory_order_acquire) || drawing){SetLastError(error);return originalDraw(model,device,world);}
    const PoseRead lock;
    if(pose.item!=AppearanceCrossbowItem || !visualOwner(model)){SetLastError(error);return originalDraw(model,device,world);}
    VisualScope scope(false);SetLastError(error);
    const auto result=originalDraw(model,device,world);const auto nativeError=GetLastError();
    scope.capture();SetLastError(nativeError);return result;
}
struct GlowFlags {
    std::uint32_t part=0,flags=0;
    GlowFlags(void* model,unsigned kind) {
        if(!pose.glow.active() || kind<2 || kind>12)return;
        using Parts=void* (__thiscall*)(void*,int);
        const auto address=reinterpret_cast<std::uintptr_t>(reinterpret_cast<Parts>(pose.layout.appearancePose.parts)(model,10));
        std::uint32_t mesh=0;
        if(address<0x10000 || address>UINT32_MAX-0x1f8 || !poseRead(address+4,mesh) || !mesh ||
           !poseRead(address+0x1f4,flags) || (flags&0x40))return;
        part=address;visualSet(part,0x1f4,(flags&~0xf8f80u)|pose.glow.flag());
    }
    ~GlowFlags(){if(part)visualSet(part,0x1f4,flags);}
};
void __fastcall drawVisualEffects(void* model,void*,void* device,const void* world,unsigned left,unsigned right,int levelLeft,int levelRight) {
    const auto error=GetLastError();
    if(!poseThread.load(std::memory_order_acquire) || drawing){SetLastError(error);originalEffects(model,device,world,left,right,levelLeft,levelRight);return;}
    const PoseRead lock;
    if(!visualOwner(model)){SetLastError(error);originalEffects(model,device,world,left,right,levelLeft,levelRight);return;}
    VisualScope scope(true);GlowFlags glow(model,right);
    if(glow.part)levelRight=pose.glow.nativeLevel();
    SetLastError(error);originalEffects(model,device,world,left,right,levelLeft,levelRight);
}
// Wings read the body's spine after its draw has restored authentic bones.
// Borrow only the completed visual draw; keep the wings' own animation intact.
struct WingBones {
    std::array<std::byte,128*64> saved{};
    std::uint32_t address=0;unsigned size=0;
    WingBones() {
        const auto skeleton=visualField<std::uint32_t>(pose.model,0x100);
        const auto count=visualField<unsigned>(skeleton,0x44);
        const auto bones=visualField<std::uint32_t>(pose.model,0x118);
        if(count<6 || count>128 || count!=pose.cachedBones || bones<0x10000 ||
           std::uint64_t(bones)+count*64ull>UINT32_MAX ||
           pose.cachedMotion!=visualField<std::uint32_t>(pose.model,0x108) ||
           pose.cachedFrame!=visualField<float>(pose.model,0xa0) ||
           !pose.memory->read(bones,std::span(saved).first(count*64)))return;
        address=bones;size=count*64;
        std::memcpy(reinterpret_cast<void*>(address),pose.visualBones.data(),size);drawing=true;
    }
    ~WingBones(){if(address){std::memcpy(reinterpret_cast<void*>(address),saved.data(),size);drawing=false;}}
};
void __fastcall drawVisualWings(void* actor,void*,void* device,void* model,const void* world) {
    const auto error=GetLastError();
    if(!poseThread.load(std::memory_order_acquire) || drawing){SetLastError(error);originalWings(actor,device,model,world);return;}
    const PoseRead lock;
    if(pose.item!=AppearanceCrossbowItem || reinterpret_cast<std::uintptr_t>(actor)!=pose.player || !visualOwner(model)) {
        SetLastError(error);originalWings(actor,device,model,world);return;
    }
    WingBones scope;SetLastError(error);originalWings(actor,device,model,world);
}
void __fastcall weaponVisualEffect(void* model,void*,int part,unsigned kind,const void* world,int type,int level,int elementLevel) {
    struct Restore {bool flag=crossbowEffect;~Restore(){crossbowEffect=flag;}} restore;
    crossbowEffect=visualModel==model && part==10;
    if(crossbowEffect)kind=12; // Use the native bow family and substitute its resource below.
    originalWeaponEffect(model,part,kind,world,type,level,elementLevel);
}
void __fastcall createVisualEffect(void* effect,void*,void* device,const float* offset,unsigned resource) {
    std::array<float,3> shifted{};
    const auto selected=crossbowEffect ? crossbowVisualEffect(resource):resource;
    if(selected!=resource && offset) {std::copy_n(offset,3,shifted.begin());shifted[0]+=.1f;offset=shifted.data();}
    struct Restore {bool flag=crossbowEffectLoading;~Restore(){crossbowEffectLoading=flag;}} restore;
    crossbowEffectLoading=selected!=resource;originalEffectCreate(effect,device,offset,selected);
}
void* __fastcall visualModelElement(void* manager,void*,unsigned type,unsigned id) {
    // The client ships crossbow SFX files without registering these model IDs.
    // Borrow only the native SFX descriptor; name substitution below selects
    // the actual file. No model table, equipment or global descriptor is edited.
    if(crossbowEffectLoading && type==3 && id>=2195 && id<2225)id+=30;
    return originalModelElement(manager,type,id);
}
void __fastcall visualModelName(void* manager,void*,char* output,unsigned type,unsigned id) {
    originalModelName(manager,output,type,id);
    if(crossbowEffectLoading && type==3 && id>=2195 && id<2225) {
        const auto error=GetLastError();
        const auto name=crossbowVisualEffectName(id);
        std::memcpy(output,name.data(),std::strlen(name.data())+1);SetLastError(error);
    }
}
int __fastcall loadMotion(void* manager,void*,void* model,unsigned type,unsigned id,unsigned animation) {
    const auto result=originalMotion(manager,model,type,id,animation);const auto error=GetLastError();
    if(!poseThread.load(std::memory_order_acquire) || drawing){SetLastError(error);return result;}
    const PoseRead lock;
    if(poseThread.load(std::memory_order_acquire)==GetCurrentThreadId() && reinterpret_cast<std::uintptr_t>(model)==pose.model && type==5 && (id==11 || id==12)) {
        pose.natural=animation;pose.naturalPointer=visualField<std::uint32_t>(pose.model,0x108);
    }
    SetLastError(error);return result;
}
bool enableMotion(std::uint32_t target,std::uint32_t name,const ClientLayout::AppearancePose& api) {
    if(originalMotion && (target!=motionTarget || poseBinding!=api || name!=modelNameTarget))return false;
    if(motionEnabled)return true;
    const auto initialized=MH_Initialize();
    if(initialized!=MH_OK && initialized!=MH_ERROR_ALREADY_INITIALIZED)return false;
    HMODULE module=nullptr;
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,reinterpret_cast<LPCWSTR>(&stopWeaponAppearancePose),&module))return false;
    struct Hook {std::uint32_t target;void* hook;void** original;};
    const std::array hooks={Hook{target,reinterpret_cast<void*>(&loadMotion),reinterpret_cast<void**>(&originalMotion)},
        Hook{api.render,reinterpret_cast<void*>(&drawVisual),reinterpret_cast<void**>(&originalDraw)},
        Hook{api.effects,reinterpret_cast<void*>(&drawVisualEffects),reinterpret_cast<void**>(&originalEffects)},
        Hook{api.wings,reinterpret_cast<void*>(&drawVisualWings),reinterpret_cast<void**>(&originalWings)},
        Hook{api.weaponEffect,reinterpret_cast<void*>(&weaponVisualEffect),reinterpret_cast<void**>(&originalWeaponEffect)},
        Hook{api.effectCreate,reinterpret_cast<void*>(&createVisualEffect),reinterpret_cast<void**>(&originalEffectCreate)},
        Hook{api.modelElement,reinterpret_cast<void*>(&visualModelElement),reinterpret_cast<void**>(&originalModelElement)},
        Hook{name,reinterpret_cast<void*>(&visualModelName),reinterpret_cast<void**>(&originalModelName)}};
    motionTarget=target;poseBinding=api;modelNameTarget=name;
    for(const auto& hook:hooks) {
        if(!hook.target)return false;
        if(!*hook.original && MH_CreateHook(reinterpret_cast<void*>(hook.target),hook.hook,hook.original)!=MH_OK)return false;
        const auto status=MH_EnableHook(reinterpret_cast<void*>(hook.target));
        if(status!=MH_OK && status!=MH_ERROR_ENABLED)return false;
    }
    motionEnabled=true;return true;
}
