#include "sources/game_skin_layout_native.cpp"
#include <cassert>
#include <iostream>
#include <fstream>

using namespace ftools;
using namespace ftools::source;
namespace {
alignas(16) std::array<std::byte,0x1100> root;
alignas(16) std::array<std::array<std::byte,0x200>,16> controls;
std::array<std::uint32_t,16> children;
std::array<std::uint32_t,64> windowTable{},controlTable{};
std::array<std::array<int,5>,9> textures{};
unsigned resizeCalls=0,textureCalls=0;
template<class T> void put(std::byte* object,unsigned offset,const T& value){std::memcpy(object+offset,&value,sizeof value);}
std::uint32_t pointer(const void* value){return reinterpret_cast<std::uintptr_t>(value);}
void __thiscall resizeControl(void* object,SkinRect rect,int notify) {
    assert(notify);++resizeCalls;
    put(static_cast<std::byte*>(object),0x78,rect);
    put(static_cast<std::byte*>(object),0x88,rect);
}
void __thiscall loadTexture(void* object,IDirect3DDevice9*,const char* path,int loader) {
    assert(loader==TRUE);++textureCalls;
    unsigned id=0;std::memcpy(&id,static_cast<std::byte*>(object)+0x30,4);
    for(unsigned i=0;i<artControls.size();++i)if(artControls[i]==id) {
        assert(artPaths[i]==path);put(static_cast<std::byte*>(object),0xe4,pointer(textures[i].data()));return;
    }
    if(sendReady && id==304 && sendPath==path){put(static_cast<std::byte*>(object),0xe4,pointer(textures[8].data()));return;}
    assert(false);
}
void setup(int width,int height) {
    textOriginCount=0;messageWindowCount=0;messageWindowsScanned=false;originalKeys=false;
    root={};controls={};saved={};dockedWindow=0;resizeCalls=textureCalls=0;sendReady=false;
    binding={};binding.base=pointer(GetModuleHandleW(nullptr));
    const auto* dos=reinterpret_cast<IMAGE_DOS_HEADER*>(binding.base);
    const auto* nt=reinterpret_cast<IMAGE_NT_HEADERS32*>(binding.base+dos->e_lfanew);
    binding.size=nt->OptionalHeader.SizeOfImage;
    binding.themeLayout.chatVtable=pointer(windowTable.data());
    binding.themeLayout.setTexture=pointer(reinterpret_cast<void*>(&loadTexture));
    owner=GetCurrentThreadId();wanted=true;applying=false;
    controlTable[6]=pointer(reinterpret_cast<void*>(&resizeControl));
    const auto plan=goldChatLayout(width,height);assert(plan[0].id);
    put(root.data(),0,binding.themeLayout.chatVtable);put(root.data(),0x30,0x382u);
    const SkinRect outer{97,201,109+width,213+height};
    put(root.data(),0x78,outer);put(root.data(),0x58,outer);
    const SkinRect native{97,205,106+width,207+height};
    put(root.data(),0x88,native);put(root.data(),0x98,native);put(root.data(),0x68,native);
    put(root.data(),0x20,pointer(children.data()));put(root.data(),0x24,15u);
    for(unsigned i=0;i<15;++i) {
        children[i]=pointer(controls[i].data());
        put(controls[i].data(),0,pointer(controlTable.data()));put(controls[i].data(),0x18,pointer(root.data()));
        put(controls[i].data(),0x30,plan[i].id);put(controls[i].data(),0x34,static_cast<unsigned char>(i%2));
        put(controls[i].data(),0x78,SkinRect{int(i)*3,10,int(i)*3+46,27});
    }
    for(unsigned i=0;i<8;++i){textures[i][3]=i<5?156:i==7?120:80;textures[i][4]=i<5?16:20;artPaths[i]=artNames[i];}
}
void geometry() {
    for(int width:{300,461,525,781,1280,1920,2560,3840,7680,8180})for(int height:{60,70,118,256,550,2160,8180}) {
        const auto plan=goldChatLayout(width,height);
        assert(plan[0].rect.left>=6 && plan[0].rect.top>=8); // text stays below the inner bevel
        for(unsigned i=0;i<plan.size();++i)if(!plan[i].hidden) {
            const auto& a=plan[i].rect;
            assert(a.left>=0 && a.top>=0 && a.right<=width && a.bottom<=height && a.width()>0 && a.height()>0);
            for(unsigned j=i+1;j<plan.size();++j)if(!plan[j].hidden) {
                const auto& b=plan[j].rect;
                assert(a.right<=b.left || b.right<=a.left || a.bottom<=b.top || b.bottom<=a.top);
            }
        }
        setup(width,height);const auto original=controls;
        apply(pointer(root.data()));assert(saved.active && textureCalls==8 && resizeCalls==12);
        for(unsigned i=0;i<15;++i) {
            SkinRect rect;read(children[i]+0x78,rect);
            unsigned char visible=0;read(children[i]+0x34,visible);
            if(plan[i].hidden)assert(!visible);else assert(rect==plan[i].rect);
        }
        apply(pointer(root.data()));assert(textureCalls==8 && resizeCalls==12); // no per-frame resizing/reloading
        wanted=false;apply(pointer(root.data()));assert(!saved.active);
        // Native setter updates client rectangles; original window rectangles,
        // visibility and texture ownership must still restore byte-for-byte.
        for(unsigned i=0;i<15;++i)for(unsigned at:{0x34u,0x78u,0x7cu,0x80u,0x84u,0xe4u})
            assert(std::memcmp(controls[i].data()+at,original[i].data()+at,at==0x34?1:4)==0);
        wanted=true;apply(pointer(root.data()));assert(saved.active);
    }
    assert(!goldChatLayout(299,128)[0].id && !goldChatLayout(500,59)[0].id);
    assert(!goldChatLayout(INT_MAX,INT_MAX)[0].id);
}
void rejection() {
    for(unsigned failure=0;failure<7;++failure) {
        setup(461,133);
        if(failure==0)put(controls[3].data(),0x18,0u);
        if(failure==1)put(root.data(),0x24,65u);
        if(failure==2)put(controls[3].data(),0x30,113u);
        if(failure==3)controlTable[6]=1;
        if(failure==4)textures[0][3]=276;
        if(failure==5)put(root.data(),0x88,SkinRect{INT_MIN,0,INT_MAX,133});
        if(failure==6)put(controls[3].data(),0x78,SkinRect{INT_MIN,0,INT_MAX,133});
        const auto original=controls;apply(pointer(root.data()));assert(!saved.active);
        if(failure!=4)assert(!resizeCalls && !textureCalls);
        for(unsigned i=0;i<15;++i)for(unsigned at:{0x34u,0x78u,0xe4u})
            assert(std::memcmp(controls[i].data()+at,original[i].data()+at,at==0x34?1:4)==0);
    }
}
unsigned nativeResizeCalls=0,nativeInitializeCalls=0;
void nativeRects() {
    for(unsigned i=0;i<15;++i)put(controls[i].data(),0x78,SkinRect{int(i)*3,10,int(i)*3+46,27});
}
__declspec(noinline) void __thiscall nativeResize(void* self,unsigned type,int width,int height) {
    assert(self==root.data() && type==7 && GetLastError()==1234);++nativeResizeCalls;
    // The adapter must restore before delegating, rather than feed modified
    // child geometry back into the client's own resize implementation.
    SkinRect original;read(children[0]+0x78,original);assert((original==SkinRect{0,10,46,27}));
    nativeRects();
    const SkinRect outer{244,444,256+width,456+height},native{244,448,253+width,450+height};
    put(root.data(),0x78,outer);put(root.data(),0x58,outer);
    put(root.data(),0x88,native);put(root.data(),0x98,native);put(root.data(),0x68,native);SetLastError(5678);
}
__declspec(noinline) void __thiscall nativeInitialize(void* self) {
    assert(self==root.data());++nativeInitializeCalls;nativeRects();SetLastError(9012);
}
void lifecycle() {
    setup(461,134);apply(pointer(root.data()));
    originalSize=&nativeResize;originalInitialize=&nativeInitialize;
    for(const auto size:{std::array{461,70},std::array{781,550},std::array{461,134}}) {
        SetLastError(1234);sizeHook(root.data(),nullptr,7,size[0],size[1]);
        assert(GetLastError()==5678 && saved.active);
        const auto plan=goldChatLayout(size[0],size[1]);
        for(unsigned i=0;i<15;++i)if(!plan[i].hidden) {
            SkinRect rect;read(children[i]+0x78,rect);assert(rect==plan[i].rect);
        }
    }
    // Reinitialization at the same address must discard the previous snapshot.
    initializeHook(root.data(),nullptr);assert(saved.active && GetLastError()==9012);
    wanted=false;apply(pointer(root.data()));
    initializeHook(root.data(),nullptr);assert(!saved.active);
    assert(nativeResizeCalls==3 && nativeInitializeCalls==2);
    assert(GetLastError()==9012);
}

__declspec(noinline) void __thiscall nativeRect(void* self,SkinRect outer,int notify) {
    assert(self==root.data());
    const SkinRect native{outer.left,outer.top+4,outer.right-3,outer.bottom-6};
    put(root.data(),0x78,outer);put(root.data(),0x58,outer);
    put(root.data(),0x88,native);put(root.data(),0x98,native);put(root.data(),0x68,native);
    if(notify)nativeRects();
}
unsigned drawCalls=0;
__declspec(noinline) void __thiscall nativeDraw(void* self,void*) {
    assert(self==root.data());++drawCalls;
    unsigned alpha=0,direction=0,cached=0;read(pointer(self)+0xd4,alpha);read(pointer(self)+0xc,direction);read(pointer(self)+0x1090,cached);
    if(wanted && saved.active){assert(alpha==0 && direction==cached);}
    // Reproduce the client's resize-dependent reset that broke Gold's history.
    if(direction!=cached)put(controls[0].data(),0x78,SkinRect{0,0,464,120});
    put(root.data(),0x1090,direction);SetLastError(9876);
}
void nativeBoundaries() {
    setup(452,164);originalRect=&nativeRect;originalDraw=&nativeDraw;
    const auto before=root;
    apply(pointer(root.data()));assert(saved.active);
    SkinRect outer{},client{},current{};read(pointer(root.data())+0x78,outer);read(pointer(root.data())+0x88,client);read(pointer(root.data())+0x68,current);
    assert(client==goldChatClient(outer) && current==client);
    const auto contains=[](SkinRect r,int x,int y){return x>=r.left && x<r.right && y>=r.top && y<r.bottom;};
    // DefWindowProc dispatches client hits before GetResizeDir. Every visible
    // border/corner must therefore remain outside BOTH native client rectangles.
    for(auto p:{std::array{outer.left+4,outer.top+40},std::array{outer.right-2,outer.top+40},
                std::array{outer.left+40,outer.top+4},std::array{outer.left+40,outer.bottom-2},
                std::array{outer.left+4,outer.top+4},std::array{outer.right-2,outer.bottom-2}})
        assert(contains(outer,p[0],p[1]) && !contains(client,p[0],p[1]) && !contains(current,p[0],p[1]));
    put(root.data(),0xd4,173u);
    for(unsigned direction:{1u,0u,1u,0u}) {
        put(root.data(),0xc,direction);drawHook(root.data(),nullptr,nullptr);
        SkinRect history{};read(children[0]+0x78,history);assert(history==goldChatLayout(452,164)[0].rect);
        unsigned alpha=0;read(pointer(root.data())+0xd4,alpha);assert(alpha==173 && GetLastError()==9876);
    }
    assert(drawCalls==4);
    wanted=false;apply(pointer(root.data()));
    for(unsigned offset:{0x58u,0x68u,0x78u,0x88u,0x98u})assert(!std::memcmp(root.data()+offset,before.data()+offset,sizeof(SkinRect)));
    wanted=true;
    for(int width:{464,528,784}) {
        rectHook(root.data(),nullptr,{20,30,20+width,230},FALSE);assert(saved.active);
        assert(saved.client==goldChatClient(SkinRect{20,30,20+width,230}));
    }
    assert((goldChatAboveTaskbar({0,904,464,1080},{320,1032,1920,1080})==SkinRect{0,852,464,1028}));
    assert((goldChatAboveTaskbar({0,200,464,376},{320,1032,1920,1080})==SkinRect{0,200,464,376}));
    for(int height:{600,720,768,900,1080,1440,2160}) {
        const auto chat=goldChatAboveTaskbar({0,height-176,464,height},{320,height-48,1920,height});
        assert(chat.height()==176 && chat.bottom==height-52 && chat.top>=0);
    }
    setup(452,164);originalRect=&nativeRect;
    std::array<std::byte,0x200> bar{};
    put(bar.data(),0,pointer(windowTable.data()));put(bar.data(),0x30,938u);
    put(bar.data(),0x34,static_cast<unsigned char>(1));put(bar.data(),0x78,SkinRect{320,1032,1600,1080});
    std::array<unsigned,2> windows{pointer(root.data()),pointer(bar.data())};
    std::array<unsigned,2> registry{pointer(windows.data()),2};binding.windows=pointer(registry.data());
    nativeRect(root.data(),{0,904,464,1080},TRUE);apply(pointer(root.data()));
    read(pointer(root.data())+0x78,outer);assert((outer==SkinRect{0,852,464,1028}));
    for(int x=1;x<120;++x) {
        rectHook(root.data(),nullptr,{x,904,x+464,1080},TRUE);
        read(pointer(root.data())+0x78,outer);assert((outer==SkinRect{x,904,x+464,1080}));
        assert(saved.active && saved.client==goldChatClient(outer));
    }
    wanted=false;apply(pointer(root.data()));wanted=true;apply(pointer(root.data()));
    read(pointer(root.data())+0x78,outer);assert(outer.bottom==1028); // new activation only
    originalRect=nullptr;
}

unsigned notificationCalls=0,lastMessage=0,lastId=0;void* lastSender=nullptr;
__declspec(noinline) int __thiscall nativeNotify(void* self,unsigned message,unsigned id,void* sender) {
    assert(self==root.data());assert(GetLastError()==2468);
    ++notificationCalls;lastMessage=message;lastId=id;lastSender=sender;
    SetLastError(1357);return 123;
}
void sending() {
    for(int width:{300,452,768,1920,3840,8180})for(int height:{60,164,550,2160}) {
        setup(width,height);sendReady=true;sendPath="send.tga";
        textures[8][3]=184;textures[8][4]=23;originalNotify=&nativeNotify;
        const auto before=controls;apply(pointer(root.data()));assert(saved.active && textureCalls==9 && nativeChatSendActive());
        const auto plan=goldChatLayout(width,height,true);
        for(unsigned i=0;i<plan.size();++i)if(!plan[i].hidden)for(unsigned j=i+1;j<plan.size();++j)if(!plan[j].hidden) {
            const auto a=plan[i].rect,b=plan[j].rect;
            assert(a.right<=b.left || b.right<=a.left || a.bottom<=b.top || b.bottom<=a.top);
        }
        unsigned sendIndex=0;for(unsigned i=0;i<15;++i)if(plan[i].id==304)sendIndex=i;
        unsigned char visible=0;read(children[sendIndex]+0x34,visible);assert(visible);
        const auto invoke=[&](unsigned message,unsigned id,void* sender) {
            const auto count=notificationCalls;SetLastError(2468);
            assert(notifyHook(root.data(),nullptr,message,id,sender)==123 && GetLastError()==1357);
            assert(notificationCalls==count+1);
        };
        invoke(6,304,controls[sendIndex].data());assert(lastMessage==0x603 && lastId==107 && !lastSender);
        invoke(7,304,controls[sendIndex].data());assert(lastMessage==7 && lastId==304);
        invoke(6,304,nullptr);assert(lastMessage==6 && lastId==304);
        invoke(0x603,107,nullptr);assert(lastMessage==0x603 && lastId==107);
        wanted=false;apply(pointer(root.data()));
        assert(!nativeChatSendActive());
        invoke(6,304,controls[sendIndex].data());assert(lastMessage==6 && lastId==304);
        for(unsigned at:{0x34u,0x78u,0xe4u})assert(!std::memcmp(controls[sendIndex].data()+at,before[sendIndex].data()+at,at==0x34?1:4));
    }
    setup(452,164);sendReady=true;sendPath="send.tga";
    textures[8][3]=128;textures[8][4]=16;
    const auto before=controls;apply(pointer(root.data()));
    assert(!saved.active && !nativeChatSendActive());
    for(unsigned i=0;i<15;++i)for(unsigned at:{0x34u,0x78u,0x7cu,0x80u,0x84u,0xe4u})
        assert(!std::memcmp(controls[i].data()+at,before[i].data()+at,at==0x34?1:4));
    sendReady=false;
}
void panelBounds() {
    setup(452,164);prepared=true;
    std::array<std::uint32_t,1> windows{pointer(root.data())};
    std::array<std::uint32_t,2> registry{pointer(windows.data()),1};binding.windows=pointer(registry.data());
    std::array<std::byte,64> texture{};
    auto* graphics=reinterpret_cast<IDirect3DBaseTexture9*>(0x123450u);
    put(texture.data(),0x3c,0x123450u);put(root.data(),0xe4,pointer(texture.data()));
    put(root.data(),0x34,static_cast<unsigned char>(1));
    std::array<float,4> box{};
    assert(nativeGamePanelBounds(graphics,box) && (box==std::array{97.f,201.f,561.f,377.f}));
    assert(!nativeGamePanelBounds(reinterpret_cast<IDirect3DBaseTexture9*>(0x123454u),box));
    // Native collector tab from ResData. Track child movement rather than
    // deducing an item region from the outer window's width or caption.
    NativeItemGrids grids;
    put(root.data(),0x30,1025u);
    put(root.data(),0x58,SkinRect{97,201,641,473});put(root.data(),0x68,SkinRect{101,221,637,469});
    put(controls[1].data(),0x30,580u);put(controls[1].data(),0x88,SkinRect{8,8,419,230});
    assert(nativeGamePanelBounds(graphics,box,&grids));
    assert((grids.boxes[0]==std::array{109.f,229.f,506.f,433.f}));
    put(controls[1].data(),0x78,SkinRect{8,8,419,230});
    put(controls[1].data(),0x88,SkinRect{8,8,405,212});
    assert(nativeGamePanelBounds(graphics,box,&grids));
    assert((grids.boxes[0]==std::array{109.f,229.f,506.f,433.f}));
    put(controls[1].data(),0x88,SkinRect{28,18,439,240});
    assert(nativeGamePanelBounds(graphics,box,&grids));
    assert((grids.boxes[0]==std::array{129.f,239.f,526.f,443.f}));
    for(unsigned i=0;i<textOriginCount;++i)if(textOrigins[i].panel.texture==graphics)
        assert(textOrigins[i].panel.grids.boxes==grids.boxes);
    put(root.data(),0x30,223u);
    assert(nativeGamePanelBounds(graphics,box,&grids) && grids.empty());
    put(root.data(),0x58,SkinRect{97,201,561,377});put(root.data(),0x68,SkinRect{97,205,558,371});
    put(controls[1].data(),0x88,SkinRect{});
    put(controls[0].data(),0x30,107u);put(controls[1].data(),0x30,164u);put(controls[2].data(),0x30,113u);
    put(controls[2].data(),0x34,static_cast<unsigned char>(1));put(controls[2].data(),0x68,SkinRect{});put(controls[2].data(),0x88,SkinRect{8,20,443,105});
    assert(nativeGameMessageBounds(graphics,box) && (box==std::array{105.f,225.f,540.f,310.f}));
    assert(nativeGamePanelBounds(graphics,box));
    assert(textOriginCount>=2);
    const auto count=textOriginCount;assert(nativeGamePanelBounds(graphics,box) && textOriginCount==count);
    bool childFound=false;for(unsigned i=0;i<textOriginCount;++i)childFound|=textOrigins[i].origin==std::array{105,225};assert(childFound);
    put(controls[0].data(),0x30,125u);put(controls[1].data(),0x30,288u);
    assert(!nativeGameMessageBounds(graphics,box));
    put(controls[2].data(),0x30,159u);
    assert(nativeGameMessageBounds(graphics,box) && (box==std::array{105.f,225.f,540.f,310.f}));
    put(controls[0].data(),0x30,107u);put(controls[1].data(),0x30,164u);put(controls[2].data(),0x30,113u);
    std::array<int,2> historyOrigin{105,225};assert(messageBounds(nullptr,&historyOrigin,box));
    historyOrigin={0,0};assert(!messageBounds(nullptr,&historyOrigin,box));
    put(root.data(),0x58,SkinRect{197,301,661,477});put(root.data(),0x68,SkinRect{197,305,658,471});
    historyOrigin={205,325};assert(messageBounds(nullptr,&historyOrigin,box) && (box==std::array{205.f,325.f,640.f,410.f}));
    put(root.data(),0x58,SkinRect{97,201,561,377});put(root.data(),0x68,SkinRect{97,205,558,371});
    put(controls[1].data(),0x30,999u);assert(!nativeGameMessageBounds(graphics,box));put(controls[1].data(),0x30,164u);
    put(root.data(),0x30,224u);assert(!nativeGameMessageBounds(graphics,box));put(root.data(),0x30,223u);
    unsigned activeEdit=pointer(controls[0].data());binding.themeLayout.activeEdit=pointer(&activeEdit);
    binding.themeLayout.editFocus=controlTable[37]=pointer(reinterpret_cast<void*>(&resizeControl));
    binding.themeLayout.editBlur=controlTable[38]=pointer(reinterpret_cast<void*>(&loadTexture));
    put(controls[0].data(),0x110,1u);put(controls[0].data(),0x34,static_cast<unsigned char>(1));
    put(controls[0].data(),0x58,SkinRect{105,320,480,368});put(controls[0].data(),0xe4,pointer(texture.data()));
    assert(nativeGameFocusedEdit(graphics,box) && (box==std::array{105.f,320.f,480.f,368.f}));
    assert(nativeGameFocusedEdit(nullptr,box));
    assert(!nativeGameFocusedEdit(reinterpret_cast<IDirect3DBaseTexture9*>(0x123454u),box));
    put(controls[0].data(),0x110,0u);assert(!nativeGameFocusedEdit(nullptr,box));put(controls[0].data(),0x110,1u);
    put(root.data(),0x34,static_cast<unsigned char>(0));assert(!nativeGameFocusedEdit(nullptr,box));put(root.data(),0x34,static_cast<unsigned char>(1));
    activeEdit=0;assert(!nativeGameFocusedEdit(nullptr,box));
    put(root.data(),0x30,936u);put(root.data(),0x68,SkinRect{320,1000,1600,1048});
    int x=1054,y=10;binding.themeLayout.actionX=pointer(&x);binding.themeLayout.actionY=pointer(&y);
    std::array<float,2> point{};
    for(unsigned id:{936u,937u,938u,655u,662u,663u,653u,657u}) {
        put(root.data(),0x30,id);assert(nativeGameActionOrigin(point) && (point==std::array{1374.f,1010.f}));
    }
    x=2147483647;assert(!nativeGameActionOrigin(point));x=1054;
    put(root.data(),0x34,static_cast<unsigned char>(0));assert(!nativeGamePanelBounds(graphics,box) && !nativeGameActionOrigin(point));
    std::array<std::byte,0x6700> taskbar{};windows[0]=pointer(taskbar.data());
    put(taskbar.data(),0x30,936u);put(taskbar.data(),0x34,static_cast<unsigned char>(1));
    put(taskbar.data(),0x66f4,pointer(texture.data()));binding.themeLayout.actionButtonOffset=0x66f4;
    assert(nativeGameActionButton(graphics));
    assert(!nativeGameActionButton(reinterpret_cast<IDirect3DBaseTexture9*>(0x123454u)));
    put(taskbar.data(),0x30,1u);assert(!nativeGameActionButton(graphics));
    put(taskbar.data(),0x30,936u);wanted=false;assert(!nativeGameActionButton(graphics));
    prepared=false;
}
__declspec(noinline) int __thiscall nativeSurface(void* renderer,unsigned tl,unsigned tr,unsigned bl,unsigned br,unsigned unused,SkinRect rect) {
    NativeSkinSurface captured{};IDirect3DDevice9* graphics=nullptr;read(pointer(renderer)+0x1c,graphics);
    const bool capturedNow=nativeGameSurface(graphics,captured);
    assert(capturedNow==(wanted && tl==tr && tl==bl && tl==br));
    if(capturedNow) {
        assert(nativeGameSurface(device,captured)); // forwarded draw on the actual presentation device
        assert((captured.bounds==std::array{110.f,220.f,187.f,248.f}) && captured.color==tl);
        assert(!nativeGameSurface(reinterpret_cast<IDirect3DDevice9*>(2),captured));
    }
    assert(unused==123 && rect.left==10 && rect.top==20 && GetLastError()==2468);
    SetLastError(1357);return 71;
}
__declspec(noinline) int __thiscall nativeOutline(void* renderer,unsigned tl,unsigned tr,unsigned bl,unsigned br,unsigned unused,SkinRect rect) {
    return nativeSurface(renderer,tl,tr,bl,br,unused,rect)+1;
}
bool expectHotkey=false;
bool expectTextPanel=false;
__declspec(noinline) void __thiscall nativeText(void* renderer,int x,int y,const char* text,unsigned color,unsigned shadow) {
    IDirect3DDevice9* graphics=nullptr;read(pointer(renderer)+0x1c,graphics);
    assert(nativeGameHotkeyText(graphics)==expectHotkey);
    assert(nativeGameHotkeyText(device)==expectHotkey);
    assert(!nativeGameHotkeyText(reinterpret_cast<IDirect3DDevice9*>(2)));
    NativeSkinTextPanel panel;assert(nativeGameTextPanel(graphics,panel)==expectTextPanel);
    if(expectTextPanel)assert(panel.texture==reinterpret_cast<IDirect3DBaseTexture9*>(0x123450));
    assert(x==12 && y==34 && std::string_view(text)=="F1" && color==0xffffffff && shadow==0 && GetLastError()==2468);
    SetLastError(1357);
}
void nativeSurfaces() {
    setup(452,164);prepared=true;device=reinterpret_cast<IDirect3DDevice9*>(1);
    std::array<std::byte,64> renderer{};put(renderer.data(),0x1c,reinterpret_cast<IDirect3DDevice9*>(3));
    put(renderer.data(),0x28,std::array{100,200});originalFill=originalOutline=&nativeSurface;
    for(bool enabled:{true,false})for(bool uniform:{true,false}) {
        wanted=enabled;SetLastError(2468);
        assert(fillHook(renderer.data(),nullptr,0xdfffffff,uniform?0xdfffffff:0,0xdfffffff,0xdfffffff,123,{10,20,87,48})==71);
        NativeSkinSurface captured{};assert(!nativeGameSurface(reinterpret_cast<IDirect3DDevice9*>(1),captured) && GetLastError()==1357);
    }
    static unsigned surfaceCallbacks=0;surfaceCallbacks=0;
    setNativeGameSurfaceInk(+[](IDirect3DDevice9*,NativeSkinSurface& surface) noexcept {
        ++surfaceCallbacks;assert((surface.bounds==std::array{110.f,220.f,187.f,248.f}));
        surface.color=surface.outline ? 0xfff6cc4du:0xe8000000u;
    });
    wanted=true;SetLastError(2468);
    assert(fillHook(renderer.data(),nullptr,0xdfffffff,0xdfffffff,0xdfffffff,0xdfffffff,123,{10,20,87,48})==71);
    SetLastError(2468);assert(outlineHook(renderer.data(),nullptr,0xdfcceeff,0xdfcceeff,0xdfcceeff,0xdfcceeff,123,{10,20,87,48})==71);
    assert(surfaceCallbacks==2);setNativeGameSurfaceInk(nullptr);
    originalTextOut=&nativeText;binding.themeLayout.hotkeyReturn=1234;
    for(bool enabled:{true,false})for(unsigned caller:{1234u,999u}) {
        wanted=enabled;expectHotkey=enabled && caller==1234;SetLastError(2468);
        textCall(caller,renderer.data(),12,34,"F1",0xffffffff,0);
        assert(!nativeGameHotkeyText(reinterpret_cast<IDirect3DDevice9*>(1)) && GetLastError()==1357);
    }
    wanted=false;originalKeys=true;expectHotkey=true;SetLastError(2468);
    textCall(1234,renderer.data(),12,34,"F1",0xffffffff,0);
    assert(!saved.active);originalKeys=false;
    setNativeGameTextInk(+[](IDirect3DDevice9*,int,int,unsigned color,const char*) noexcept {return color==0xff000000?0xffffffffu:color;});
    wanted=true;expectHotkey=false;SetLastError(2468);textCall(999,renderer.data(),12,34,"F1",0xff000000,0);assert(GetLastError()==1357);
    setNativeGameTextInk(nullptr);
    textOrigins[0]={{100,200},{100,200,300,400},{reinterpret_cast<IDirect3DBaseTexture9*>(0x123450),{90,190,310,410}}};textOriginCount=1;
    for(bool enabled:{true,false}) {
        wanted=enabled;expectTextPanel=enabled;SetLastError(2468);
        textCall(999,renderer.data(),12,34,"F1",0xffffffff,0);
        NativeSkinTextPanel panel;assert(!nativeGameTextPanel(device,panel));
    }
    expectTextPanel=false;textOriginCount=0;
    setup(452,164);prepared=true;
    std::array<std::uint32_t,1> entries{pointer(root.data())};std::array<std::uint32_t,2> registry{pointer(entries.data()),1};
    binding.windows=pointer(registry.data());binding.personalItems.inventoryWindow=887;
    put(root.data(),0x30,887u);put(root.data(),0x34,static_cast<unsigned char>(1));put(root.data(),0x58,SkinRect{100,200,368,820});
    put(renderer.data(),0x28,std::array{100,200});
    assert(penyaText(renderer.data(),90,582,"609,445,417",0xff3377aa));
    assert(!penyaText(renderer.data(),90,300,"609,445,417",0xff3377aa));
    assert(!penyaText(renderer.data(),90,582,"Item 123",0xff3377aa));
    assert(!penyaText(renderer.data(),90,582,"609,445,417",0xffff7700));
    put(root.data(),0x34,static_cast<unsigned char>(0));assert(!penyaText(renderer.data(),90,582,"123",0xff3377aa));
    prepared=false;
}
void detours(bool send=false) {
    setup(461,134);
    const auto folder=std::filesystem::path(send ? "build/native-chat-send-test-data":"build/native-chat-adapter-test-data");
    std::filesystem::create_directories(folder/"gold");
    for(const auto name:artNames)std::ofstream(folder/"gold"/name,std::ios::binary).put('\0');
    if(send){std::ofstream(folder/"gold/ftools-chatsend.tga",std::ios::binary).put('x');textures[8][3]=184;textures[8][4]=23;}
    std::array<std::uint32_t,1> windows{pointer(root.data())};
    std::array<std::uint32_t,2> registry{pointer(windows.data()),1};
    binding.windows=pointer(registry.data());
    binding.themeLayout.chatSize=pointer(reinterpret_cast<void*>(&nativeResize));
    binding.themeLayout.chatInitialize=pointer(reinterpret_cast<void*>(&nativeInitialize));
    binding.themeLayout.chatRect=pointer(reinterpret_cast<void*>(&nativeRect));
    binding.themeLayout.chatDraw=pointer(reinterpret_cast<void*>(&nativeDraw));
    if(send)binding.themeLayout.chatNotify=pointer(reinterpret_cast<void*>(&nativeNotify));
    binding.personalItems.fill=pointer(reinterpret_cast<void*>(&nativeSurface));
    binding.themeLayout.outline=pointer(reinterpret_cast<void*>(&nativeOutline));
    binding.themeLayout.textOut=pointer(reinterpret_cast<void*>(&nativeText));binding.themeLayout.hotkeyReturn=1234;
    const auto layout=binding;
    assert(updateNativeGameLayout(layout,false,reinterpret_cast<IDirect3DDevice9*>(1),folder/"missing-gold-pack",true));
    assert(prepared && originalKeys && !wanted && !saved.active);
    assert(updateNativeGameLayout(layout,true,reinterpret_cast<IDirect3DDevice9*>(1),folder));
    assert(prepared && saved.active && !originalKeys);
    std::array<std::byte,64> renderer{};put(renderer.data(),0x1c,reinterpret_cast<IDirect3DDevice9*>(1));put(renderer.data(),0x28,std::array{100,200});
    Surface volatile fill=&nativeSurface,outline=&nativeOutline;DrawTextNative volatile text=&nativeText;
    SetLastError(2468);assert(fill(renderer.data(),0xdfffffff,0xdfffffff,0xdfffffff,0xdfffffff,123,{10,20,87,48})==71 && GetLastError()==1357);
    SetLastError(2468);assert(outline(renderer.data(),0xdfcceeff,0xdfcceeff,0xdfcceeff,0xdfcceeff,123,{10,20,87,48})==72 && GetLastError()==1357);
    expectHotkey=false;SetLastError(2468);text(renderer.data(),12,34,"F1",0xffffffff,0);assert(GetLastError()==1357);
    Resize volatile resize=&nativeResize;Initialize volatile initialize=&nativeInitialize;
    decltype(&nativeRect) volatile move=&nativeRect;Draw volatile draw=&nativeDraw;
    for(int x=0;x<200;++x) {
        const unsigned loads=textureCalls;
        move(root.data(),{x,900,x+464,1076},FALSE);
        assert(saved.active && saved.client==goldChatClient(SkinRect{x,900,x+464,1076}));
        for(unsigned id:{512u,324u,304u})for(const auto& item:saved.controls)if(item.id==id) {
            unsigned char visible=1;read(item.object+0x34,visible);assert(bool(visible)==(send && id==304));
        }
        draw(root.data(),nullptr);
        assert(textureCalls==loads+(x==0 ? (send?9:8):0)); // pure moves retain controls and cached textures
    }
    if(send) {
        Notify volatile notify=&nativeNotify;
        for(const auto& item:saved.controls)if(item.id==304) {
            SetLastError(2468);const auto count=notificationCalls;
            assert(notify(root.data(),6,304,reinterpret_cast<void*>(item.object))==123);
            assert(notificationCalls==count+1 && lastMessage==0x603 && lastId==107 && !lastSender && GetLastError()==1357);
        }
    }
    SetLastError(1234);resize(root.data(),7,781,550);
    assert(saved.active && GetLastError()==5678 && saved.client.width()==781);
    initialize(root.data());assert(saved.active && GetLastError()==9012);
    assert(updateNativeGameLayout(layout,false,reinterpret_cast<IDirect3DDevice9*>(1),folder));
    assert(!saved.active);
    stopNativeGameLayout();
    SetLastError(1234);resize(root.data(),7,461,134);assert(!saved.active && GetLastError()==5678);
    assert(MH_DisableHook(reinterpret_cast<void*>(layout.themeLayout.chatSize))==MH_OK);
    assert(MH_DisableHook(reinterpret_cast<void*>(layout.themeLayout.chatInitialize))==MH_OK);
    assert(MH_RemoveHook(reinterpret_cast<void*>(layout.themeLayout.chatSize))==MH_OK);
    assert(MH_RemoveHook(reinterpret_cast<void*>(layout.themeLayout.chatInitialize))==MH_OK);
    for(auto at:{layout.themeLayout.chatRect,layout.themeLayout.chatDraw}) {
        assert(MH_DisableHook(reinterpret_cast<void*>(at))==MH_OK);
        assert(MH_RemoveHook(reinterpret_cast<void*>(at))==MH_OK);
    }
    if(send){assert(MH_DisableHook(reinterpret_cast<void*>(layout.themeLayout.chatNotify))==MH_OK);assert(MH_RemoveHook(reinterpret_cast<void*>(layout.themeLayout.chatNotify))==MH_OK);}
    for(auto at:{layout.personalItems.fill,layout.themeLayout.outline,layout.themeLayout.textOut}) {
        assert(MH_DisableHook(reinterpret_cast<void*>(at))==MH_OK);assert(MH_RemoveHook(reinterpret_cast<void*>(at))==MH_OK);
    }
    prepared=false;
}
}
int main(){geometry();rejection();lifecycle();nativeBoundaries();sending();panelBounds();nativeSurfaces();detours();detours(true);std::cout<<"Native chat adapter: bounds, nonoverlapping hit rectangles, native atlas sizes, restoration, resize/recreation, x86 detours, idempotence and rejection passed\n";}
