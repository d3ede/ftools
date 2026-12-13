#pragma once
#include "source_core.hpp"
#include <cstring>
namespace ftools::source {
// A private, short-lived read view for the synchronous native model builder.
// No original item record, quantity, option, equipment index or look ID is edited.
struct AppearanceInventory {
    std::array<std::uint32_t,33> indices{};
    std::array<std::array<std::byte,200>,32> records{};
    std::array<std::uint32_t,12> looks{};
    template<class T> static bool get(const Memory& m,std::uint32_t address,T& value) {
        return address>=0x10000 && std::uint64_t(address)+sizeof(T)<=UINT32_MAX &&
            m.read(address,std::as_writable_bytes(std::span(&value,1)));
    }
    bool prepare(const Memory& memory,std::uint32_t player,const AppearanceOptions& options) {
        std::array<std::uint32_t,4> source{};
        if(player>UINT32_MAX-0x12ac || !get(memory,player+0xa20,source) || source[0]<0x10000 || source[3]<0x10000 ||
           std::uint64_t(source[0])+4096>UINT32_MAX || std::uint64_t(source[3])+1024*200>UINT32_MAX || source[1]>source[2] || source[2]>1024 || source[2]-source[1]<32 ||
           !get(memory,player+0x127c,looks)) return false;
        indices.fill(UINT32_MAX);
        for(std::uint32_t part=0;part<32;++part) {
            std::uint32_t index=UINT32_MAX;
            if(!get(memory,source[0]+(source[1]+part)*4,index)) return false;
            if(index!=UINT32_MAX) {
                if(index>=source[2] || !get(memory,source[3]+index*200,records[part])) return false;
                indices[part+1]=part;
            }
        }
        // Verified native part-to-look mapping: cape=4, mask=5, wings=10, fashion=0..3.
        constexpr std::array<unsigned,7> lookSlots={4,5,10,0,1,2,3};
        for(std::size_t slot=0;slot<options.items.size();++slot) if(options.items[slot]) {
            // Weapon IDs and native look IDs remain real, even inside the
            // builder. Weapon selection changes only a mesh loader argument.
            if(slot==AppearanceWeaponSlot)continue;
            const auto part=AppearanceParts[slot];
            std::memcpy(records[part].data()+8,&options.items[slot],4);
            records[part][0x72]&=std::byte{0xfe};
            indices[part+1]=part;
            looks[lookSlots[slot]]=UINT32_MAX;
        }
        return true;
    }
    template<class Callback> void withView(std::byte* player,Callback&& build) {
        std::array<std::byte,16> inventory{};
        std::array<std::byte,48> originalLooks{};
        std::memcpy(inventory.data(),player+0xa20,inventory.size());
        std::memcpy(originalLooks.data(),player+0x127c,originalLooks.size());
        struct Restore {
            std::byte* player;std::array<std::byte,16>& inventory;std::array<std::byte,48>& looks;
            ~Restore() {std::memcpy(player+0xa20,inventory.data(),inventory.size());std::memcpy(player+0x127c,looks.data(),looks.size());}
        } restore{player,inventory,originalLooks};
        const std::array<std::uint32_t,4> view={static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(indices.data())),1,33,
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(records.data()))};
        std::memcpy(player+0xa20,view.data(),sizeof view);
        std::memcpy(player+0x127c,looks.data(),sizeof looks);
        build();
    }
};
}
