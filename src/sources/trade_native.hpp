#pragma once
#include "source_core.hpp"
#include <windows.h>
namespace ftools::source {
// Build into an owned native rich string. Do not touch the game's tooltip
// singleton, its hover timer, rectangles, text buffers or renderer state.
inline TradeTooltip buildTradeTooltip(const Memory& memory,const ClientLayout& layout,const TradeOffer& offer,std::size_t index) {
    TradeTooltip result;const auto& binding=layout.trade;
    if(!binding.tooltipBuild || !binding.richCreate || !binding.richDestroy) return result;
    std::uint32_t item=0,property=0;
    if(!tradeItem(memory,layout,offer,index,item,property)) return result;
    struct Owned {
        alignas(8) std::array<std::byte,0x68> data{};
        std::uint32_t destroy;DWORD error=GetLastError();
        Owned(std::uint32_t create,std::uint32_t d):destroy(d) {
            using Create=void* (__thiscall*)(void*,const char*);
            reinterpret_cast<Create>(create)(data.data(),"");
        }
        ~Owned() {using Destroy=void (__thiscall*)(void*);reinterpret_cast<Destroy>(destroy)(data.data());SetLastError(error);}
    } rich(binding.richCreate,binding.richDestroy);
    using Build=void (__thiscall*)(void*,void*,void*,void*,std::uint32_t);
    reinterpret_cast<Build>(binding.tooltipBuild)(reinterpret_cast<void*>(binding.manager),reinterpret_cast<void*>(item),
        reinterpret_cast<void*>(property),rich.data.data(),0x3bd);
    readTradeTooltip(memory,static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(rich.data.data())),result);
    return result;
}
}
