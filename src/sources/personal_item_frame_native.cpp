#include "personal_item_frame_native.hpp"
#include "item_slot_draw.hpp"
#include <windows.h>
#include <MinHook.h>
#include <atomic>
#include <utility>
#ifdef _MSC_VER
#include <intrin.h>
#endif

namespace ftools::source {
namespace {
using SlotPaint = void (__thiscall*)(void*, void*, const void*, int, int, unsigned, unsigned);
using IconPaint = void (__thiscall*)(const void*, void*, unsigned, unsigned, float, float, int, int);
// The x86 client pops 36 bytes. The word before the by-value RECT is unused.
using Fill = int (__thiscall*)(void* renderer, std::uint32_t topLeft, std::uint32_t topRight,
    std::uint32_t bottomLeft, std::uint32_t bottomRight, std::uint32_t unused, RECT bounds);

ClientLayout::PersonalItems binding;
SlotPaint slotOriginal = nullptr;
IconPaint iconOriginal = nullptr;
std::atomic<bool> active{false};
std::atomic<bool> drawFrames{false};
bool failed = false;

struct Slot {
    void* renderer;
    const void* item;
    int x, y;
};
thread_local const Slot* currentSlot = nullptr;

void __fastcall paintIcon(const void* item, void*, void* renderer, unsigned opacity, unsigned tint,
    float scaleX, float scaleY, int x, int y) {
#ifdef _MSC_VER
    const auto caller = reinterpret_cast<std::uintptr_t>(_ReturnAddress());
#else
    const auto caller = reinterpret_cast<std::uintptr_t>(__builtin_return_address(0));
#endif
    iconOriginal(item,renderer,opacity,tint,scaleX,scaleY,x,y);
    const auto* slot = currentSlot;
    if(!slot || item!=slot->item || renderer!=slot->renderer || caller!=binding.iconReturn) return;

    // The icon is already painted. The grid draws quantities and other cell state afterwards.
    const DWORD error = GetLastError();
    const auto fill = reinterpret_cast<Fill>(binding.fill);
    for(const auto& strip : PersonalItemFrame) {
        const RECT bounds{slot->x+strip.left,slot->y+strip.top,slot->x+strip.right,slot->y+strip.bottom};
        const auto& colors = strip.colors;
        fill(renderer,colors[0],colors[1],colors[2],colors[3],0,bounds);
    }
    SetLastError(error);
}

void __fastcall paintSlot(void* control, void*, void* renderer, const void* item, int x, int y,
    unsigned window, unsigned opacity) {
#ifdef _MSC_VER
    const auto caller = reinterpret_cast<std::uintptr_t>(_ReturnAddress());
#else
    const auto caller = reinterpret_cast<std::uintptr_t>(__builtin_return_address(0));
#endif
    if(!active.load(std::memory_order_acquire) || !renderer || !item) {
        slotOriginal(control,renderer,item,x,y,window,opacity);
        return;
    }
    // Protect synchronous quantities here. Tab controls can also draw
    // quantities separately, after returning from the slot painter.
    ItemSlotDraw drawing;
    if(drawFrames.load(std::memory_order_relaxed) && window==binding.inventoryWindow &&
        (caller==binding.slotReturns[0] || caller==binding.slotReturns[1] ||
         caller==binding.slotReturns[2] || caller==binding.slotReturns[3])) {
        // The tooltip uses this item-instance bit for equipment already bound to the owner.
        const auto flags = static_cast<const unsigned char*>(item)[0x72];
        const int correction = caller==binding.slotReturns[0] ? 2 : 0; // Enlarged icon; cell origin is fixed.
        if((flags&0x02) && x>=-correction && y>=-correction && x<8192 && y<8192) {
            const Slot slot{renderer,item,x+correction,y+correction};
            const auto* previous = std::exchange(currentSlot,&slot);
            slotOriginal(control,renderer,item,x,y,window,opacity);
            currentSlot = previous;
            return;
        }
    }
    slotOriginal(control,renderer,item,x,y,window,opacity);
}

bool install(const ClientLayout::PersonalItems& layout) noexcept {
    const auto initialized = MH_Initialize();
    if(initialized!=MH_OK && initialized!=MH_ERROR_ALREADY_INITIALIZED) return false;
    HMODULE module = nullptr;
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,
        reinterpret_cast<LPCWSTR>(&updateNativePersonalItemFrame),&module)) return false;

    const auto slot = reinterpret_cast<void*>(layout.slot);
    const auto icon = reinterpret_cast<void*>(layout.icon);
    void* slotTrampoline = nullptr;
    void* iconTrampoline = nullptr;
    if(MH_CreateHook(slot,reinterpret_cast<void*>(&paintSlot),&slotTrampoline)!=MH_OK) return false;
    if(MH_CreateHook(icon,reinterpret_cast<void*>(&paintIcon),&iconTrampoline)!=MH_OK) {
        MH_RemoveHook(slot);
        return false;
    }
    slotOriginal = reinterpret_cast<SlotPaint>(slotTrampoline);
    iconOriginal = reinterpret_cast<IconPaint>(iconTrampoline);
    binding = layout;
    return true;
}

bool enable() noexcept {
    return MH_QueueEnableHook(reinterpret_cast<void*>(binding.slot))==MH_OK &&
        MH_QueueEnableHook(reinterpret_cast<void*>(binding.icon))==MH_OK && MH_ApplyQueued()==MH_OK;
}
}

void stopNativePersonalItemFrame() noexcept {
    if(active.exchange(false,std::memory_order_acq_rel) || failed) {
        if(binding.slot) {
            MH_QueueDisableHook(reinterpret_cast<void*>(binding.slot));
            MH_QueueDisableHook(reinterpret_cast<void*>(binding.icon));
            MH_ApplyQueued();
        }
    }
    failed = false;
}

PersonalItemFrameStatus updateNativePersonalItemFrame(const ClientLayout& layout, bool enabled, bool preserveCounters) noexcept {
    drawFrames.store(enabled,std::memory_order_relaxed);
    if(!enabled && !preserveCounters) {
        stopNativePersonalItemFrame();
        return PersonalItemFrameStatus::Off;
    }
    if(!layout.personalItems.slot || !layout.personalItems.inventoryWindow || (binding.slot && binding!=layout.personalItems)) {
        stopNativePersonalItemFrame();
        return enabled ? PersonalItemFrameStatus::Unsupported:PersonalItemFrameStatus::Off;
    }
    const auto status=enabled ? PersonalItemFrameStatus::Active:PersonalItemFrameStatus::Off;
    if(active.load(std::memory_order_acquire)) return status;
    if(failed) return enabled ? PersonalItemFrameStatus::Error:PersonalItemFrameStatus::Off;
    if((!binding.slot && !install(layout.personalItems)) || !enable()) {
        failed = true;
        return enabled ? PersonalItemFrameStatus::Error:PersonalItemFrameStatus::Off;
    }
    active.store(true,std::memory_order_release);
    return status;
}
}
