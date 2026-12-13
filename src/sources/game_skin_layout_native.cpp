#include "game_skin_layout_native.hpp"
#include "../game_skin_layout.hpp"
#include "../game_skin.hpp"
#include <windows.h>
#include <MinHook.h>
#include <array>
#include <cstring>
#include <atomic>
#include <vector>

namespace ftools::source {
static bool messageBounds(IDirect3DBaseTexture9*,const std::array<int,2>*,std::array<float,4>&) noexcept;
namespace {
using Resize=void (__thiscall*)(void*,unsigned,int,int);
using Initialize=void (__thiscall*)(void*);
using SetRect=void (__thiscall*)(void*,SkinRect,int);
using SetTexture=void (__thiscall*)(void*,IDirect3DDevice9*,const char*,int);
using Draw=void (__thiscall*)(void*,void*);
using Notify=int (__thiscall*)(void*,unsigned,unsigned,void*);
using Surface=int (__thiscall*)(void*,unsigned,unsigned,unsigned,unsigned,unsigned,SkinRect);
Surface originalFill=nullptr,originalOutline=nullptr;
using DrawTextNative=void (__thiscall*)(void*,int,int,const char*,unsigned,unsigned);
DrawTextNative originalTextOut=nullptr;
thread_local IDirect3DDevice9* hotkeyDevice=nullptr;
thread_local IDirect3DDevice9* penyaDevice=nullptr;
thread_local IDirect3DDevice9* messageDevice=nullptr;
thread_local std::array<float,4> messageTextBounds{};
thread_local IDirect3DDevice9* textPanelDevice=nullptr;
thread_local NativeSkinTextPanel textPanel{};
struct TextOrigin {std::array<int,2> origin{};SkinRect client{};NativeSkinTextPanel panel;};
std::array<TextOrigin,512> textOrigins{};
unsigned textOriginCount=0;
std::array<std::uint32_t,16> messageWindows{};
unsigned messageWindowCount=0;
bool messageWindowsScanned=false;
NativeTextInk textInkCallback=nullptr;
NativeSurfaceInk surfaceInkCallback=nullptr;
struct SurfaceScope {IDirect3DDevice9* device=nullptr;NativeSkinSurface surface;};
thread_local const SurfaceScope* surfaceScope=nullptr;
ClientLayout binding{};
Resize originalSize=nullptr;
Initialize originalInitialize=nullptr;
SetRect originalRect=nullptr;
Draw originalDraw=nullptr;
Notify originalNotify=nullptr;
bool sendReady=false;
std::string sendPath;
DWORD owner=0;
std::uint32_t dockedWindow=0;
std::uint32_t actionWindow=0;
bool actionWindowScanned=false;
bool prepared=false,applying=false;
ULONGLONG nextAttempt=0;
std::atomic<bool> wanted{false},originalKeys{false};
IDirect3DDevice9* device=nullptr;
constexpr std::array<unsigned,8> artControls{549,348,325,335,338,570,116,239};
constexpr auto& artNames=skinNativeChatArt;
std::array<std::string,8> artPaths;
struct Control {std::uint32_t object=0,id=0,setRect=0,texture=0;SkinRect rect{};unsigned char visible=0;};
struct Snapshot {
    std::uint32_t window=0;
    std::array<Control,15> controls{};
    SkinRect client{},nativeClient{},nativeLayout{},nativeCurrentClient{};
    bool active=false;
} saved;
bool bytes(std::uint32_t at,void* out,std::size_t count) noexcept {
    if(at<0x10000 || !count || count>4096 || std::uint64_t(at)+count>UINT32_MAX)return false;
    SIZE_T got=0;return ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(at),out,count,&got) && got==count;
}
template<class T> bool read(std::uint32_t at,T& value) noexcept {return bytes(at,&value,sizeof value);}
bool inImage(std::uint32_t at,std::size_t length) noexcept {
    return at>=binding.base && length<=binding.size && std::uint64_t(at-binding.base)+length<=binding.size;
}
bool saneRect(const SkinRect& rect) noexcept {
    for(const int value:{rect.left,rect.top,rect.right,rect.bottom})if(value < -32768 || value>32768)return false;
    return rect.width()>=0 && rect.width()<=8192 && rect.height()>=0 && rect.height()<=8192;
}
void cacheTextOrigins(std::uint32_t object,const SkinRect& client,NativeSkinTextPanel& panel,unsigned depth=0) noexcept {
    if(depth>8 || textOriginCount==textOrigins.size() || !saneRect(client))return;
    textOrigins[textOriginCount++]={{client.left,client.top},client,panel};
    std::array<std::uint32_t,2> registry{};std::array<std::uint32_t,256> children{};
    if(!read(object+0x20,registry) || registry[1]>children.size() || (registry[1] && !bytes(registry[0],children.data(),registry[1]*4)))return;
    unsigned window=0;
    if(!depth)read(object+0x30,window);
    for(unsigned i=0;i<registry[1] && textOriginCount<textOrigins.size();++i) {
        unsigned parent=0,table=0;unsigned char visible=0;SkinRect child{};
        if(!read(children[i]+0x18,parent) || parent!=object || !read(children[i],table) || !inImage(table,28) ||
           !read(children[i]+0x34,visible) || !visible || !read(children[i]+0x88,child) || !saneRect(child))continue;
        child.left+=client.left;child.right+=client.left;child.top+=client.top;child.bottom+=client.top;
        if(child.left<panel.bounds[0] || child.top<panel.bounds[1] || child.right>panel.bounds[2] || child.bottom>panel.bounds[3])continue;
        unsigned id=0;
        if(window && child.width()>=46 && child.height()>=32 &&
           read(children[i]+0x30,id) && NativeItemGrids::itemTab(window,id)) {
            // Use the full tab if the client area already excludes its
            // caption. Subtract the caption and scrollbar only once.
            SkinRect tab=child,outer{};
            if(read(children[i]+0x78,outer) && saneRect(outer)) {
                outer.left+=client.left;outer.right+=client.left;
                outer.top+=client.top;outer.bottom+=client.top;
                if(outer.left<=child.left && outer.top<=child.top && outer.right>=child.right &&
                   outer.bottom>=child.bottom && outer.width()-child.width()<=24 && outer.height()-child.height()<=24)
                    tab=outer;
            }
            panel.grids.addTab({float(tab.left),float(tab.top),float(tab.right),float(tab.bottom)});
        }
        cacheTextOrigins(children[i],child,panel,depth+1);
    }
}
int surfaceCall(Surface original,void* renderer,unsigned tl,unsigned tr,unsigned bl,unsigned br,unsigned unused,SkinRect rect,bool outline=false) {
    SurfaceScope scope;const auto previous=surfaceScope;
    const DWORD error=GetLastError();
    const auto at=static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(renderer));
    std::array<int,2> origin{};
    if(wanted && GetCurrentThreadId()==owner && tl==tr && tl==bl && tl==br && saneRect(rect) &&
       read(at+0x1c,scope.device) && scope.device && read(at+0x28,origin) &&
       origin[0]>=-32768 && origin[0]<=32768 && origin[1]>=-32768 && origin[1]<=32768) {
        scope.surface={{float(rect.left+origin[0]),float(rect.top+origin[1]),float(rect.right+origin[0]),float(rect.bottom+origin[1])},tl};
        scope.surface.outline=outline;
        if(surfaceInkCallback) {
            surfaceInkCallback(scope.device,scope.surface);
            tl=tr=bl=br=scope.surface.color;
        }
        surfaceScope=&scope;
    } else surfaceScope=nullptr;
    struct Restore {const SurfaceScope* previous;~Restore(){surfaceScope=previous;}} restore{previous};
    SetLastError(error);
    return original(renderer,tl,tr,bl,br,unused,rect);
}
int __fastcall fillHook(void* renderer,void*,unsigned tl,unsigned tr,unsigned bl,unsigned br,unsigned unused,SkinRect rect) {
    return surfaceCall(originalFill,renderer,tl,tr,bl,br,unused,rect);
}
int __fastcall outlineHook(void* renderer,void*,unsigned tl,unsigned tr,unsigned bl,unsigned br,unsigned unused,SkinRect rect) {
    return surfaceCall(originalOutline,renderer,tl,tr,bl,br,unused,rect,true);
}
bool penyaText(void* renderer,int x,int y,const char* text,unsigned color) {
    if(!text || !binding.windows || !binding.personalItems.inventoryWindow)return false;
    const int r=color>>16&255,g=color>>8&255,b=color&255;
    if(b<=r+24 || g<=r+16)return false;
    unsigned digits=0;bool end=false;
    for(unsigned i=0;i<32;++i){char c=0;if(!read(reinterpret_cast<std::uintptr_t>(text)+i,c))return false;
        if(!c){end=true;break;}if(c>='0' && c<='9')++digits;else if(c!=',' && c!='.' && c!=' ')return false;}
    if(!end || !digits)return false;
    std::array<int,2> origin{};if(!read(reinterpret_cast<std::uintptr_t>(renderer)+0x28,origin))return false;
    if(origin[0]<-32768 || origin[0]>32768 || origin[1]<-32768 || origin[1]>32768 || x<-32768 || x>32768 || y<-32768 || y>32768)return false;
    std::array<std::uint32_t,2> registry{};std::array<std::uint32_t,256> windows{};
    if(!read(binding.windows,registry) || registry[1]>windows.size() || !bytes(registry[0],windows.data(),registry[1]*4))return false;
    for(unsigned i=0;i<registry[1];++i){unsigned id=0;unsigned char visible=0;SkinRect rect{};
        if(!read(windows[i]+0x30,id) || id!=binding.personalItems.inventoryWindow || !read(windows[i]+0x34,visible) || !visible ||
           !read(windows[i]+0x58,rect) || !saneRect(rect) || rect.width()<240 || rect.height()<400)continue;
        const int ax=origin[0]+x,ay=origin[1]+y;
        if(ax>=rect.left+65 && ax<rect.right-12 && ay>=rect.bottom-60 && ay<rect.bottom-16)return true;
    }
    return false;
}
void textCall(std::uint32_t caller,void* renderer,int x,int y,const char* text,unsigned color,unsigned shadow) {
    const auto previous=hotkeyDevice,previousPenya=penyaDevice;hotkeyDevice=nullptr;penyaDevice=nullptr;
    const DWORD error=GetLastError();
    if((wanted || originalKeys) && GetCurrentThreadId()==owner && caller==binding.themeLayout.hotkeyReturn)
        read(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(renderer))+0x1c,hotkeyDevice);
    if(wanted && GetCurrentThreadId()==owner && penyaText(renderer,x,y,text,color))
        read(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(renderer))+0x1c,penyaDevice);
    struct Restore {IDirect3DDevice9* previous;IDirect3DDevice9* penya;IDirect3DDevice9* message;std::array<float,4> bounds;
        ~Restore(){hotkeyDevice=previous;penyaDevice=penya;messageDevice=message;messageTextBounds=bounds;}} restore{previous,previousPenya,messageDevice,messageTextBounds};
    messageDevice=nullptr;
    struct PanelRestore {IDirect3DDevice9* device;NativeSkinTextPanel panel;~PanelRestore(){textPanelDevice=device;textPanel=panel;}} panelRestore{textPanelDevice,textPanel};
    textPanelDevice=nullptr;
    if(wanted && GetCurrentThreadId()==owner) {
        std::array<int,2> origin{};IDirect3DDevice9* graphics=nullptr;
        const auto address=reinterpret_cast<std::uintptr_t>(renderer);
        if(read(address+0x1c,graphics) && read(address+0x28,origin) &&
           origin[0]>=-32768 && origin[0]<=32768 && origin[1]>=-32768 && origin[1]<=32768 &&
           x>=-32768 && x<=32768 && y>=-32768 && y<=32768) {
            // Only roots whose artwork was actually submitted register these
            // origins. Match the native control origin, not merely a screen
            // rectangle: world labels behind a panel must keep their colors.
            for(unsigned i=textOriginCount;i>0;--i) {
                const auto& entry=textOrigins[i-1];const auto& c=entry.client;
                if(entry.origin==origin && x>=0 && y>=0 && x<c.width() && y<c.height()) {
                    textPanel=entry.panel;textPanelDevice=graphics;break;
                }
            }
            if(messageBounds(nullptr,&origin,messageTextBounds))messageDevice=graphics;
            if(penyaDevice)color=(color&0xff000000u)|0xffffffu;
            else if(textInkCallback)color=textInkCallback(graphics,origin[0]+x,origin[1]+y,color,text);
        }
    }
    SetLastError(error);originalTextOut(renderer,x,y,text,color,shadow);
}
void __fastcall textHook(void* renderer,void*,int x,int y,const char* text,unsigned color,unsigned shadow) {
    textCall(reinterpret_cast<std::uintptr_t>(__builtin_return_address(0)),renderer,x,y,text,color,shadow);
}
bool validWindow(std::uint32_t window) noexcept {
    std::uint32_t table=0,id=0;
    return read(window,table) && table==binding.themeLayout.chatVtable && read(window+0x30,id) && id==0x382;
}
bool validControl(const Control& control,std::uint32_t window) noexcept {
    std::uint32_t id=0,parent=0,table=0,setter=0;
    return read(control.object+0x30,id) && id==control.id && read(control.object+0x18,parent) && parent==window &&
        read(control.object,table) && inImage(table,28) && read(table+24,setter) && setter==control.setRect && inImage(setter,16);
}
void setRect(const Control& control,const SkinRect& rect) noexcept {
    reinterpret_cast<SetRect>(control.setRect)(reinterpret_cast<void*>(control.object),rect,TRUE);
}
void restore() noexcept {
    if(!saved.active)return;
    if(validWindow(saved.window)) {
        bool valid=true;for(const auto& item:saved.controls)valid=valid && validControl(item,saved.window);
        if(valid) {
          std::memcpy(reinterpret_cast<void*>(saved.window+0x88),&saved.nativeClient,sizeof(SkinRect));
          std::memcpy(reinterpret_cast<void*>(saved.window+0x98),&saved.nativeLayout,sizeof(SkinRect));
          std::memcpy(reinterpret_cast<void*>(saved.window+0x68),&saved.nativeCurrentClient,sizeof(SkinRect));
          for(const auto& item:saved.controls) {
            std::memcpy(reinterpret_cast<void*>(item.object+0xe4),&item.texture,4);
            setRect(item,item.rect);
            std::memcpy(reinterpret_cast<void*>(item.object+0x34),&item.visible,1);
          }
        }
    }
    saved={};
}
bool capture(std::uint32_t window,Snapshot& snapshot) noexcept {
    SkinRect outer{};
    if(!validWindow(window) || !read(window+0x78,outer) || !saneRect(outer) ||
       !read(window+0x88,snapshot.nativeClient) || !saneRect(snapshot.nativeClient) ||
       !read(window+0x98,snapshot.nativeLayout) || !saneRect(snapshot.nativeLayout) ||
       !read(window+0x68,snapshot.nativeCurrentClient) || !saneRect(snapshot.nativeCurrentClient))return false;
    snapshot.client=goldChatClient(outer);
    const auto plan=goldChatLayout(snapshot.client.width(),snapshot.client.height(),sendReady);
    if(!plan[0].id)return false;
    std::array<std::uint32_t,2> registry{};std::array<std::uint32_t,64> children{};
    if(!read(window+0x20,registry) || registry[1]<plan.size() || registry[1]>children.size() ||
       !bytes(registry[0],children.data(),registry[1]*4))return false;
    snapshot.window=window;
    for(unsigned i=0;i<plan.size();++i) {
        auto& control=snapshot.controls[i];control.id=plan[i].id;
        for(unsigned j=0;j<registry[1];++j) {
            std::uint32_t id=0;if(!read(children[j]+0x30,id))return false;
            if(id!=control.id)continue;
            if(control.object)return false; // ambiguous duplicate IDs
            control.object=children[j];
        }
        std::uint32_t table=0;
        if(!control.object || !read(control.object,table) || !inImage(table,28) || !read(table+24,control.setRect) ||
           !validControl(control,window) || !read(control.object+0xe4,control.texture) ||
           !read(control.object+0x78,control.rect) || !read(control.object+0x34,control.visible) ||
           !saneRect(control.rect))return false;
    }
    return true;
}
void avoidTaskbar(std::uint32_t window) noexcept {
    if(!originalRect || !binding.windows || !validWindow(window))return;
    std::array<std::uint32_t,2> registry{};std::array<std::uint32_t,256> windows{};
    SkinRect rect{};
    if(!read(window+0x78,rect) || !saneRect(rect) || !read(binding.windows,registry) || registry[1]>windows.size() ||
       !bytes(registry[0],windows.data(),registry[1]*4))return;
    for(unsigned i=0;i<registry[1];++i) {
        std::uint32_t id=0,table=0;unsigned char visible=0;SkinRect bar{};
        if(!read(windows[i]+0x30,id) || (id!=936 && id!=937 && id!=938) ||
           !read(windows[i],table) || !inImage(table,28) || !read(windows[i]+0x34,visible) || !visible ||
           !read(windows[i]+0x78,bar) || !saneRect(bar))continue;
        const auto adjusted=goldChatAboveTaskbar(rect,bar);
        if(adjusted!=rect)originalRect(reinterpret_cast<void*>(window),adjusted,TRUE);
        return;
    }
}
void publishClient(std::uint32_t window) noexcept {
    std::memcpy(reinterpret_cast<void*>(window+0x88),&saved.client,sizeof(SkinRect));
    std::memcpy(reinterpret_cast<void*>(window+0x98),&saved.client,sizeof(SkinRect));
    SkinRect currentWindow{};
    if(read(window+0x58,currentWindow) && saneRect(currentWindow) && currentWindow.width()==saved.client.width()+12 &&
       currentWindow.height()==saved.client.height()+12) {
        const auto current=goldChatClient(currentWindow);
        std::memcpy(reinterpret_cast<void*>(window+0x68),&current,sizeof(SkinRect));
    }
}
void apply(std::uint32_t window) noexcept {
    if(applying || GetCurrentThreadId()!=owner)return;
    applying=true;
    if(!wanted){restore();dockedWindow=0;applying=false;return;}
    // Initialization and resize callbacks invalidate this snapshot. Ordinary
    // frames only inspect the owning window, not every child and atlas again.
    SkinRect client{};
    if(saved.active && saved.window==window && validWindow(window) &&
       read(window+0x88,client) && client==saved.client){applying=false;return;}
    if(!saved.active && dockedWindow!=window) {
        avoidTaskbar(window);
        dockedWindow=window;
    }
    Snapshot current;
    if(!capture(window,current)){applying=false;return;}
    if(saved.active && saved.window==window) {
        restore();
        if(!capture(window,current)){applying=false;return;}
    } else saved={};
    saved=current;
    saved.active=true;
    // The native TGA loader pads to a power of two without resampling. The
    // D3DX path stretches a 156px atlas to 256px, then filters it back down
    // while drawing each 26px state, blurring the original artwork twice.
    bool textures=true;
    for(unsigned a=0;a<artControls.size();++a)for(const auto& control:saved.controls)if(control.id==artControls[a]) {
        reinterpret_cast<SetTexture>(binding.themeLayout.setTexture)(reinterpret_cast<void*>(control.object),device,artPaths[a].c_str(),TRUE);
        std::uint32_t texture=0;std::array<int,2> dimensions{};
        textures=textures && read(control.object+0xe4,texture) && texture && read(texture+12,dimensions) &&
            dimensions[0]==(a<5 ? 156:a==7 ? 120:80) && dimensions[1]==(a<5 ? 16:20);
    }
    if(sendReady)for(const auto& control:saved.controls)if(control.id==304) {
        reinterpret_cast<SetTexture>(binding.themeLayout.setTexture)(reinterpret_cast<void*>(control.object),device,sendPath.c_str(),TRUE);
        std::uint32_t texture=0;std::array<int,2> dimensions{};
        textures=textures && read(control.object+0xe4,texture) && texture && read(texture+12,dimensions) &&
            dimensions[0]==184 && dimensions[1]==23;
    }
    if(!textures){restore();applying=false;return;}
    // Both persistent and current rectangles participate in native hit testing.
    // Changing only child coordinates leaves the painted left frame inside the
    // old client area, where DefWindowProc never starts a resize operation.
    publishClient(window);
    const auto plan=goldChatLayout(saved.client.width(),saved.client.height(),sendReady);
    for(unsigned i=0;i<plan.size();++i) {
        const auto& item=plan[i];const auto& control=saved.controls[i];
        if(item.hidden) {
            const unsigned char hidden=0;std::memcpy(reinterpret_cast<void*>(control.object+0x34),&hidden,1);
        } else {
            setRect(control,item.rect);
            if(sendReady && item.id==304) {
                const unsigned char visible=1;std::memcpy(reinterpret_cast<void*>(control.object+0x34),&visible,1);
            }
        }
    }
    saved.active=true;applying=false;
}
void __fastcall rectHook(void* self,void*,SkinRect rect,int notify) {
    const auto error=GetLastError();
    const bool own=GetCurrentThreadId()==owner && !applying;
    const auto window=static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(self));
    if(own && wanted && saved.active && saved.window==window && validWindow(window) && saneRect(rect) &&
       rect.width()==saved.client.width()+12 && rect.height()==saved.client.height()+12) {
        // A pure move must not tear down the skin or invoke the old resize
        // layout. That produced intermediate stock buttons and snapped text.
        applying=true;SetLastError(error);originalRect(self,rect,FALSE);
        const auto resultError=GetLastError();
        read(window+0x88,saved.nativeClient);read(window+0x98,saved.nativeLayout);
        SkinRect current{};
        if(read(window+0x58,current) && saneRect(current))
            saved.nativeCurrentClient={current.left,current.top+4,current.right-3,current.bottom-6};
        saved.client=goldChatClient(rect);publishClient(window);applying=false;
        SetLastError(resultError);return;
    }
    if(own){applying=true;restore();applying=false;}
    SetLastError(error);originalRect(self,rect,notify);const auto resultError=GetLastError();
    // Move() and saved-position restoration can call SetWndRect without OnSize.
    if(own)apply(reinterpret_cast<std::uintptr_t>(self));
    SetLastError(resultError);
}
int __fastcall notifyHook(void* self,void*,unsigned message,unsigned id,void* sender) {
    const auto error=GetLastError();
    const auto window=static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(self));
    if(GetCurrentThreadId()==owner && !applying && wanted && sendReady && saved.active && saved.window==window &&
       validWindow(window) && message==6 && id==304) {
        for(const auto& control:saved.controls)if(control.id==304 && control.object==reinterpret_cast<std::uintptr_t>(sender) &&
           validControl(control,window)) {
            // Exactly the client's Enter path: preserve channel selection,
            // native validation, command completion, history and input clearing.
            SetLastError(error);return originalNotify(self,0x603,107,nullptr);
        }
    }
    SetLastError(error);return originalNotify(self,message,id,sender);
}
void __fastcall drawHook(void* self,void*,void* render) {
    const auto window=static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(self));
    const bool own=GetCurrentThreadId()==owner && !applying && wanted && saved.active && saved.window==window && validWindow(window);
    if(!own){originalDraw(self,render);return;}
    const auto error=GetLastError();
    unsigned alpha=0,direction=0;
    read(window+0xd4,alpha);read(window+0xc,direction);
    // The verified native OnDraw shades just the old history rectangle and
    // changes that rectangle on resize transitions. Gold has one backdrop;
    // the existing fade remains owned by the client's frame renderer.
    const unsigned transparent=0;
    std::memcpy(reinterpret_cast<void*>(window+0xd4),&transparent,4);
    std::memcpy(reinterpret_cast<void*>(window+0x1090),&direction,4);
    SetLastError(error);originalDraw(self,render);const auto resultError=GetLastError();
    std::memcpy(reinterpret_cast<void*>(window+0xd4),&alpha,4);
    SetLastError(resultError);
}
void __fastcall sizeHook(void* self,void*,unsigned type,int width,int height) {
    const auto error=GetLastError();
    const bool own=GetCurrentThreadId()==owner && !applying;
    if(own){applying=true;restore();applying=false;}
    SetLastError(error);originalSize(self,type,width,height);const auto resultError=GetLastError();
    if(own)apply(reinterpret_cast<std::uintptr_t>(self));
    SetLastError(resultError);
}
void __fastcall initializeHook(void* self,void*) {
    if(GetCurrentThreadId()==owner) {
        if(saved.window==reinterpret_cast<std::uintptr_t>(self))saved={};
        if(dockedWindow==reinterpret_cast<std::uintptr_t>(self))dockedWindow=0;
    }
    originalInitialize(self);const auto error=GetLastError();
    apply(reinterpret_cast<std::uintptr_t>(self));SetLastError(error);
}
std::uint32_t findChat() noexcept {
    std::array<std::uint32_t,2> registry{};std::array<std::uint32_t,256> windows{};
    if(!read(binding.windows,registry) || registry[1]>windows.size() ||
       (registry[1] && !bytes(registry[0],windows.data(),registry[1]*4)))return 0;
    for(unsigned i=0;i<registry[1];++i)if(validWindow(windows[i]))return windows[i];
    return 0;
}
}
bool updateNativeGameLayout(const ClientLayout& layout,bool gold,IDirect3DDevice9* graphics,const std::filesystem::path& resources,bool original) noexcept {
    const auto error=GetLastError();
    struct LastError {DWORD value;~LastError(){SetLastError(value);}} guard{error};
    if(!layout.themeLayout.chatVtable || !layout.windows)return false;
    if(prepared && (binding.themeLayout!=layout.themeLayout || binding.windows!=layout.windows || owner!=GetCurrentThreadId()))return false;
    if(!prepared && !gold && !original)return true;
    device=graphics;
    if(!prepared || (gold && !wanted)) {
        const auto now=GetTickCount64();if(now<nextAttempt)return false;
        nextAttempt=now+1000;
        try {
            for(unsigned i=0;i<artNames.size();++i) {
                const auto path=resources/L"gold"/artNames[i];
                if(gold && !std::filesystem::is_regular_file(path))return false;
                artPaths[i]=path.string();
            }
        } catch(...) {return false;}
        sendReady=false;sendPath.clear();
        if(layout.themeLayout.chatNotify)try {
            const auto path=resources/L"gold"/"ftools-chatsend.tga";
            if(std::filesystem::is_regular_file(path)){sendPath=path.string();sendReady=true;}
        } catch(...) {}
    }
    if(!prepared) {
        if(!graphics || !layout.themeLayout.setTexture || !layout.themeLayout.chatRect || !layout.themeLayout.chatDraw)return false;
        binding=layout;owner=GetCurrentThreadId();
        const auto status=MH_Initialize();if(status!=MH_OK && status!=MH_ERROR_ALREADY_INITIALIZED)return false;
        HMODULE module=nullptr;
        if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,
           reinterpret_cast<LPCWSTR>(&updateNativeGameLayout),&module))return false;
        struct Hook {void* target;void* callback;void** original;};
        std::vector<Hook> hooks{
            Hook{reinterpret_cast<void*>(layout.themeLayout.chatSize),reinterpret_cast<void*>(&sizeHook),reinterpret_cast<void**>(&originalSize)},
            Hook{reinterpret_cast<void*>(layout.themeLayout.chatInitialize),reinterpret_cast<void*>(&initializeHook),reinterpret_cast<void**>(&originalInitialize)},
            Hook{reinterpret_cast<void*>(layout.themeLayout.chatRect),reinterpret_cast<void*>(&rectHook),reinterpret_cast<void**>(&originalRect)},
            Hook{reinterpret_cast<void*>(layout.themeLayout.chatDraw),reinterpret_cast<void*>(&drawHook),reinterpret_cast<void**>(&originalDraw)}};
        if(layout.themeLayout.chatNotify)hooks.push_back(Hook{reinterpret_cast<void*>(layout.themeLayout.chatNotify),reinterpret_cast<void*>(&notifyHook),reinterpret_cast<void**>(&originalNotify)});
        if(layout.themeLayout.textOut && layout.themeLayout.hotkeyReturn)
            hooks.push_back(Hook{reinterpret_cast<void*>(layout.themeLayout.textOut),reinterpret_cast<void*>(&textHook),reinterpret_cast<void**>(&originalTextOut)});
        if(layout.personalItems.fill && layout.themeLayout.outline) {
            hooks.push_back(Hook{reinterpret_cast<void*>(layout.personalItems.fill),reinterpret_cast<void*>(&fillHook),reinterpret_cast<void**>(&originalFill)});
            hooks.push_back(Hook{reinterpret_cast<void*>(layout.themeLayout.outline),reinterpret_cast<void*>(&outlineHook),reinterpret_cast<void**>(&originalOutline)});
        }
        unsigned created=0;
        for(const auto& hook:hooks) {
            if(MH_CreateHook(hook.target,hook.callback,hook.original)!=MH_OK)break;
            ++created;
        }
        bool enabled=created==hooks.size();
        if(enabled)for(const auto& hook:hooks)if(MH_EnableHook(hook.target)!=MH_OK){enabled=false;break;}
        if(!enabled) {
            for(unsigned i=0;i<created;++i){MH_DisableHook(hooks[i].target);MH_RemoveHook(hooks[i].target);}
            return false;
        }
        prepared=true;
        nextAttempt=0;
    }
    wanted=gold;originalKeys=original;
    nextAttempt=0;
    actionWindow=0;actionWindowScanned=false;
    textOriginCount=0;
    messageWindowsScanned=false;messageWindowCount=0;
    if(const auto window=findChat())apply(window);else if(!gold)saved={};
    return true;
}
void stopNativeGameLayout() noexcept {
    if(!prepared)return;
    wanted=false;originalKeys=false;
    dockedWindow=0;
    if(GetCurrentThreadId()==owner){applying=true;restore();applying=false;}
    // Keep callbacks installed but inert: existing client calls may be in flight.
}
void setNativeGameTextInk(NativeTextInk callback) noexcept {textInkCallback=callback;}
void setNativeGameSurfaceInk(NativeSurfaceInk callback) noexcept {surfaceInkCallback=callback;}
bool nativeChatSendActive() noexcept {
    return GetCurrentThreadId()==owner && wanted && sendReady && saved.active;
}
bool nativeGameSurface(IDirect3DDevice9* graphics,NativeSkinSurface& surface) noexcept {
    // A graphics mod can forward the game's wrapper call to the verified
    // presentation device. The native call scope remains on this thread.
    if(!graphics || !prepared || !wanted || GetCurrentThreadId()!=owner || !surfaceScope ||
       (surfaceScope->device!=graphics && device!=graphics))return false;
    surface=surfaceScope->surface;return true;
}
bool nativeGameHotkeyText(IDirect3DDevice9* graphics) noexcept {
    return graphics && prepared && (wanted || originalKeys) && GetCurrentThreadId()==owner && hotkeyDevice && (hotkeyDevice==graphics || device==graphics);
}
bool nativeGamePenyaText(IDirect3DDevice9* graphics) noexcept {
    return graphics && prepared && wanted && GetCurrentThreadId()==owner && penyaDevice && (penyaDevice==graphics || device==graphics);
}
bool nativeGameActionButton(IDirect3DBaseTexture9* texture) noexcept {
    if(!texture || !prepared || !wanted || GetCurrentThreadId()!=owner || binding.themeLayout.actionButtonOffset!=0x66f4)return false;
    const auto taskbar=[](unsigned id){return id==936 || id==937 || id==938 || id==655 || id==662 || id==663 || id==653 || id==657;};
    // Scan the registry once per native layout update, not for every skill or
    // item icon. Recheck the selected object's identity/texture before use.
    if(!actionWindowScanned) {
        actionWindowScanned=true;
        std::array<std::uint32_t,2> registry{};std::array<std::uint32_t,256> windows{};
        if(!read(binding.windows,registry) || registry[1]>windows.size() || !bytes(registry[0],windows.data(),registry[1]*4))return false;
        for(unsigned i=0;i<registry[1];++i) {
            unsigned id=0;unsigned char visible=0;
            if(read(windows[i]+0x30,id) && taskbar(id) && read(windows[i]+0x34,visible) && visible){actionWindow=windows[i];break;}
        }
    }
    unsigned id=0;unsigned char visible=0;std::uint32_t art=0,native=0;
    return actionWindow && read(actionWindow+0x30,id) && taskbar(id) && read(actionWindow+0x34,visible) && visible &&
        read(actionWindow+binding.themeLayout.actionButtonOffset,art) && art && read(art+0x3c,native) && native==reinterpret_cast<std::uintptr_t>(texture);
}
bool nativeGamePanelBounds(IDirect3DBaseTexture9* texture,std::array<float,4>& bounds,NativeItemGrids* grids) noexcept {
    if(grids)*grids={};
    if(!texture || !prepared || !wanted || GetCurrentThreadId()!=owner || !binding.windows)return false;
    std::array<std::uint32_t,2> registry{};std::array<std::uint32_t,256> windows{};
    if(!read(binding.windows,registry) || registry[1]>windows.size() ||
       !bytes(registry[0],windows.data(),registry[1]*4))return false;
    for(unsigned i=0;i<registry[1];++i) {
        std::uint32_t table=0,art=0,native=0;unsigned char visible=0;SkinRect rect{};
        if(!read(windows[i],table) || !inImage(table,28) || !read(windows[i]+0x34,visible) || !visible ||
           !read(windows[i]+0xe4,art) || !art || !read(art+0x3c,native) ||
           native!=reinterpret_cast<std::uintptr_t>(texture) || !read(windows[i]+0x58,rect) ||
           !saneRect(rect) || rect.width()<16 || rect.height()<20)continue;
        bounds={float(rect.left),float(rect.top),float(rect.right),float(rect.bottom)};
        SkinRect client{};
        if(read(windows[i]+0x68,client) && saneRect(client)) {
            // Refresh a root rather than accumulating stale positions when it
            // is redrawn/moved in the same frame. No per-glyph registry walk.
            for(unsigned j=0;j<textOriginCount;) {
                if(textOrigins[j].panel.texture==texture)textOrigins[j]=textOrigins[--textOriginCount];else ++j;
            }
            NativeSkinTextPanel panel{texture,bounds};
            const auto first=textOriginCount;
            cacheTextOrigins(windows[i],client,panel);
            // The first child's text can be batched until after the last tab.
            if(!panel.grids.empty())for(unsigned j=first;j<textOriginCount;++j)
                textOrigins[j].panel.grids=panel.grids;
            if(grids)*grids=panel.grids;
        }
        return true;
    }
    return false;
}
bool nativeGameActionOrigin(std::array<float,2>& origin) noexcept {
    if(!prepared || !wanted || GetCurrentThreadId()!=owner || !binding.windows || !binding.themeLayout.actionX || !binding.themeLayout.actionY)return false;
    int x=0,y=0;
    if(!read(binding.themeLayout.actionX,x) || !read(binding.themeLayout.actionY,y))return false;
    std::array<std::uint32_t,2> registry{};std::array<std::uint32_t,256> windows{};
    if(!read(binding.windows,registry) || registry[1]>windows.size() || !bytes(registry[0],windows.data(),registry[1]*4))return false;
    for(unsigned i=0;i<registry[1];++i) {
        std::uint32_t table=0,id=0;unsigned char visible=0;SkinRect rect{};
        constexpr std::array taskbars{936u,937u,938u,655u,662u,663u,653u,657u};
        if(!read(windows[i],table) || !inImage(table,28) || !read(windows[i]+0x30,id) || std::find(taskbars.begin(),taskbars.end(),id)==taskbars.end() ||
           !read(windows[i]+0x34,visible) || !visible || !read(windows[i]+0x68,rect) || !saneRect(rect) ||
           x<0 || y<0 || x>rect.width()-140 || y>rect.height()-28)continue;
        origin={float(rect.left+x),float(rect.top+y)};return true;
    }
    return false;
}
static bool messageBounds(IDirect3DBaseTexture9* texture,const std::array<int,2>* origin,std::array<float,4>& bounds) noexcept {
    if((!texture && !origin) || !prepared || !wanted || GetCurrentThreadId()!=owner || !binding.windows)return false;
    std::array<std::uint32_t,2> registry{};std::array<std::uint32_t,256> windows{},children{};
    if(texture || !messageWindowsScanned) {
        messageWindowsScanned=true;messageWindowCount=0;
        if(!read(binding.windows,registry) || registry[1]>windows.size() || (registry[1] && !bytes(registry[0],windows.data(),registry[1]*4)))return false;
        for(unsigned i=0;i<registry[1] && messageWindowCount<messageWindows.size();++i) {
            unsigned id=0;if(read(windows[i]+0x30,id) && id==223)messageWindows[messageWindowCount++]=windows[i];
        }
    }
    std::copy_n(messageWindows.begin(),messageWindowCount,windows.begin());
    for(unsigned i=0;i<messageWindowCount;++i) {
        unsigned id=0,art=0,native=0;unsigned char visible=0;SkinRect outer{},client{};std::array<std::uint32_t,2> childRegistry{};
        if(!read(windows[i]+0x30,id) || id!=223 || !read(windows[i]+0x34,visible) || !visible ||
           (texture && (!read(windows[i]+0xe4,art) || !art || !read(art+0x3c,native) || native!=reinterpret_cast<std::uintptr_t>(texture))) ||
           !read(windows[i]+0x58,outer) || !saneRect(outer) || !read(windows[i]+0x68,client) || !saneRect(client) || !read(windows[i]+0x20,childRegistry) ||
           childRegistry[1]>children.size() || !bytes(childRegistry[0],children.data(),childRegistry[1]*4))continue;
        // Homesickness and the classic UI assign different IDs to the
        // same three controls. Never combine IDs from different layouts.
        unsigned edits=0,sends=0,histories=0;std::array<SkinRect,2> historyRects{};
        for(unsigned j=0;j<childRegistry[1];++j) {
            unsigned parent=0;
            if(!read(children[j]+0x18,parent) || parent!=windows[i] || !read(children[j]+0x30,id))continue;
            edits|=id==107 ? 1u:id==125 ? 2u:0u;
            sends|=id==164 ? 1u:id==288 ? 2u:0u;
            // Parent artwork is submitted before PaintChild updates the child's
            // current screen rectangle. Use its client layout and this frame's
            // parent origin instead of a stale/zero previous-frame rectangle.
            auto& history=historyRects[id==159];
            if((id==113 || id==159) && read(children[j]+0x34,visible) && visible && read(children[j]+0x88,history) && saneRect(history)) {
                history.left+=client.left;history.right+=client.left;
                history.top+=client.top;history.bottom+=client.top;
                histories|=id==113 ? 1u:2u;
            }
        }
        const unsigned layout=edits&sends&histories;
        const auto& history=historyRects[layout==2];
        if(layout && history.width()>0 && history.height()>0 && history.left>=outer.left && history.top>=outer.top &&
           history.right<=outer.right && history.bottom<=outer.bottom) {
            if(origin && (history.left!=(*origin)[0] || history.top!=(*origin)[1]))continue;
            bounds={float(history.left),float(history.top),float(history.right),float(history.bottom)};return true;
        }
    }
    return false;
}
bool nativeGameMessageBounds(IDirect3DBaseTexture9* texture,std::array<float,4>& bounds) noexcept {return messageBounds(texture,nullptr,bounds);}
bool nativeGameMessageText(IDirect3DDevice9* graphics,std::array<float,4>& bounds) noexcept {
    if(!graphics || !prepared || !wanted || GetCurrentThreadId()!=owner || !messageDevice || (messageDevice!=graphics && device!=graphics))return false;
    bounds=messageTextBounds;return true;
}
bool nativeGameTextPanel(IDirect3DDevice9* graphics,NativeSkinTextPanel& panel) noexcept {
    if(!graphics || !prepared || !wanted || GetCurrentThreadId()!=owner || !textPanelDevice || (textPanelDevice!=graphics && device!=graphics))return false;
    panel=textPanel;return true;
}
bool nativeGameFocusedEdit(IDirect3DBaseTexture9* texture,std::array<float,4>& bounds) noexcept {
    if(!prepared || !wanted || GetCurrentThreadId()!=owner || !binding.themeLayout.activeEdit)return false;
    unsigned object=0,table=0,focus=0,blur=0,caret=0;unsigned char visible=0;SkinRect rect{};
    if(!read(binding.themeLayout.activeEdit,object) || !object || !read(object,table) || !inImage(table,39*4) ||
       !read(table+37*4,focus) || focus!=binding.themeLayout.editFocus || !read(table+38*4,blur) || blur!=binding.themeLayout.editBlur ||
       !read(object+0x110,caret) || caret!=1 || !read(object+0x58,rect) || !saneRect(rect) || rect.width()<8 || rect.height()<8)return false;
    if(texture) {
        unsigned art=0,native=0;
        if(!read(object+0xe4,art) || !art || !read(art+0x3c,native) || native!=reinterpret_cast<std::uintptr_t>(texture))return false;
    }
    for(unsigned depth=0,at=object;at && depth<16;++depth) {
        if(!read(at+0x34,visible) || !visible || !read(at+0x18,at))return false;
        if(!at){bounds={float(rect.left),float(rect.top),float(rect.right),float(rect.bottom)};return true;}
    }
    return false;
}
}
