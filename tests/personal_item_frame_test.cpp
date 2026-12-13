#include "sources/personal_item_frame_native.hpp"
#include "item_slot_draw.hpp"
#include <windows.h>
#include <cassert>
#include <iostream>
#ifdef _MSC_VER
#include <intrin.h>
#define NOINLINE __declspec(noinline)
#define CALLER _ReturnAddress()
#else
#define NOINLINE __attribute__((noinline))
#define CALLER __builtin_return_address(0)
#endif

using namespace ftools;
using namespace ftools::source;

namespace {
// Window IDs from the local client's ResData.h.
constexpr unsigned InventoryWindow=887, ShopWindow=280, BankWindow=396;

template<class T> std::uint32_t address(T* p) {
    return static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(p));
}

std::array<unsigned char,0xc8> item{};
std::array<RECT,PersonalItemFrame.size()> strips{};
int renderer=0, control=0;
bool hidden=false;
bool protectedQuantity=false;
std::size_t fills=0, fillsAtQuantity=0;
unsigned icons=0;
std::uint32_t iconReturn=0, slotReturn=0;

NOINLINE void __thiscall drawIcon(const void* self,void* target,unsigned opacity,unsigned tint,
    float scaleX,float scaleY,int,int) {
    assert(self==item.data() && target==&renderer && opacity==255 && tint==0 && scaleX==1 && scaleY==1);
    ++icons;
    iconReturn=address(CALLER);
    SetLastError(102);
}

using Icon=decltype(&drawIcon);
Icon volatile icon=drawIcon;
NOINLINE void __thiscall drawSlot(void* self,void* target,const void* object,int x,int y,unsigned,unsigned opacity) {
    assert(self==&control && target==&renderer && object==item.data() && opacity==255);
    slotReturn=address(CALLER);
    if(!hidden) icon(object,target,opacity,0,1,1,x,y);
    protectedQuantity=ItemSlotDraw::active();
    fillsAtQuantity=fills;
}

using Slot=decltype(&drawSlot);
Slot volatile slot=drawSlot;
NOINLINE void cell(int x,int y,unsigned window=InventoryWindow) {
    slot(&control,&renderer,item.data(),x,y,window,255);
    assert(!ItemSlotDraw::active());
    assert(fillsAtQuantity==fills);
}
NOINLINE void largeIconCell(int x,int y) {
    slot(&control,&renderer,item.data(),x-2,y-2,InventoryWindow,255);
    assert(fillsAtQuantity==fills);
}
NOINLINE void outsideGrid() {
    slot(&control,&renderer,item.data(),0,0,InventoryWindow,255);
    SetLastError(101);
}
// Match the client's RECT at [ebp+0x1c] and its ret 0x24.
NOINLINE int __thiscall fill(void* target,std::uint32_t tl,std::uint32_t tr,std::uint32_t bl,std::uint32_t br,
    std::uint32_t unused,RECT rect) {
    assert(target==&renderer && icons>0 && fills<strips.size());
    assert(unused==0);
    assert((std::array{tl,tr,bl,br}==PersonalItemFrame[fills].colors));
    strips[fills++]=rect;
    SetLastError(103);
    return 1;
}
void assertFrame(int x,int y) {
    assert(fills==PersonalItemFrame.size());
    for(std::size_t i=0;i<fills;++i) {
        const auto& bounds=PersonalItemFrame[i];
        const auto& drawn=strips[i];
        assert(drawn.left==x+bounds.left && drawn.top==y+bounds.top &&
               drawn.right==x+bounds.right && drawn.bottom==y+bounds.bottom);
        assert(bounds.left>=0 && bounds.top>=0 && bounds.right<=31 && bounds.bottom<=31);
    }
    assert(GetLastError()==102);
    fills=0;
}
}

int main() {
    ClientLayout layout;
    assert(updateNativePersonalItemFrame(layout,false)==PersonalItemFrameStatus::Off);
    assert(updateNativePersonalItemFrame(layout,true)==PersonalItemFrameStatus::Unsupported);
    cell(32,64);
    const auto standard=slotReturn;
    largeIconCell(0,32);
    const auto enlarged=slotReturn;
    assert(standard!=enlarged);
    layout.personalItems={address(&drawSlot),address(&drawIcon),iconReturn,address(&fill),InventoryWindow,{enlarged,standard,0,0}};
    item[0x72]=0x02;
    cell(32,64);assert(fills==0);
    assert(!protectedQuantity);
    // Skin-only mode protects every grid without enabling personal frames.
    assert(updateNativePersonalItemFrame(layout,false,true)==PersonalItemFrameStatus::Off);
    for(unsigned id:{InventoryWindow,ShopWindow,BankWindow,0xfedcu}) {
        cell(32,64,id);assert(protectedQuantity && fills==0);
    }
    assert(updateNativePersonalItemFrame(layout,true)==PersonalItemFrameStatus::Active);
    cell(32,64);assertFrame(32,64);
    largeIconCell(0,32);assertFrame(0,32);
    cell(32,0,ShopWindow);assert(fills==0);
    cell(32,0,BankWindow);assert(fills==0);
    outsideGrid();assert(fills==0);
    icon(item.data(),&renderer,255,0,1,1,0,0);assert(fills==0);
    hidden=true;cell(0,0);assert(fills==0);hidden=false;
    item[0x72]=0x08;cell(0,0);assert(fills==0);
    item[0x72]=0x0a;cell(64,0);assertFrame(64,0);
    assert(updateNativePersonalItemFrame(layout,false,true)==PersonalItemFrameStatus::Off);
    cell(64,0);assert(protectedQuantity && fills==0);
    assert(updateNativePersonalItemFrame(layout,false)==PersonalItemFrameStatus::Off);
    cell(64,0);assert(fills==0 && !protectedQuantity);
    assert(updateNativePersonalItemFrame(layout,true)==PersonalItemFrameStatus::Active);
    cell(96,0);assertFrame(96,0);
    stopNativePersonalItemFrame();
    cell(96,0);assert(fills==0);
    std::cout<<"Personal item outlines: x86 fill ABI, inventory and bound-item filtering, cell position and disabling passed\n";
}
