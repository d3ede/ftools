#include "client_layout.hpp"
#include "client_signatures.hpp"
#include "source_core.hpp"
#include <windows.h>
#include <algorithm>
#include <cstring>
#include <vector>

namespace ftools::source {
namespace {
using Pattern = std::vector<int>;
Pattern parse(std::string_view text) {
    Pattern result;
    while(!text.empty()) {
        const auto end = text.find(' ');
        const auto token = text.substr(0, end);
        auto hex = [](char c) { return c >= '0' && c <= '9' ? c-'0' : c >= 'A' && c <= 'F' ? c-'A'+10 : -1; };
        if(token == "??") result.push_back(-1);
        else if(token.size() == 2 && hex(token[0]) >= 0 && hex(token[1]) >= 0)
            result.push_back(hex(token[0])*16+hex(token[1]));
        else return {};
        if(end == std::string_view::npos) break;
        text.remove_prefix(end+1);
    }
    return result;
}
bool matches(std::span<const std::byte> bytes, const Pattern& pattern) {
    if(pattern.empty() || bytes.size() < pattern.size()) return false;
    for(std::size_t i=0; i<pattern.size(); ++i)
        if(pattern[i] >= 0 && std::to_integer<int>(bytes[i]) != pattern[i]) return false;
    return true;
}
class Image {
    struct Section {
        std::uint32_t address, size, flags;
        std::vector<std::byte> code;
    };
    const Memory& memory;
    std::uint32_t base, size = 0;
    std::vector<Section> sections;
    template<class T> bool read(std::uint32_t address, T& value) const {
        return address >= base && std::uint64_t(address)+sizeof(T) <= std::uint64_t(base)+size &&
            memory.read(address, std::as_writable_bytes(std::span(&value, 1)));
    }
public:
    Image(const Memory& input, std::uint32_t address) : memory(input), base(address) {}
    bool load() {
        if(base < 0x10000 || std::uint64_t(base)+4096 > UINT32_MAX) return false;
        size = 4096;
        IMAGE_DOS_HEADER dos{};
        IMAGE_NT_HEADERS32 nt{};
        if(!read(base, dos) || dos.e_magic != IMAGE_DOS_SIGNATURE || dos.e_lfanew <= 0 || dos.e_lfanew > 3072 ||
           !read(base+dos.e_lfanew, nt) || nt.Signature != IMAGE_NT_SIGNATURE ||
           nt.FileHeader.Machine != IMAGE_FILE_MACHINE_I386 || nt.OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR32_MAGIC ||
           nt.FileHeader.SizeOfOptionalHeader != sizeof(IMAGE_OPTIONAL_HEADER32) ||
           !nt.FileHeader.NumberOfSections || nt.FileHeader.NumberOfSections > 32 ||
           nt.OptionalHeader.SizeOfImage < 4096 || nt.OptionalHeader.SizeOfImage > 128*1024*1024 ||
           std::uint64_t(base)+nt.OptionalHeader.SizeOfImage > UINT32_MAX) return false;
        size = nt.OptionalHeader.SizeOfImage;
        const auto table = base+dos.e_lfanew+24+nt.FileHeader.SizeOfOptionalHeader;
        std::size_t totalCode = 0;
        for(unsigned i=0; i<nt.FileHeader.NumberOfSections; ++i) {
            IMAGE_SECTION_HEADER header{};
            if(!read(table+i*sizeof(header), header)) return false;
            const auto length = header.Misc.VirtualSize;
            if(!length || header.VirtualAddress < 4096 || header.VirtualAddress >= size || length > size-header.VirtualAddress)
                return false;
            const auto start = base+header.VirtualAddress;
            for(const auto& previous : sections)
                if(start < previous.address+previous.size && previous.address < start+length) return false;
            Section section{start, length, header.Characteristics, {}};
            if((header.Characteristics & (IMAGE_SCN_MEM_EXECUTE|IMAGE_SCN_MEM_READ)) == (IMAGE_SCN_MEM_EXECUTE|IMAGE_SCN_MEM_READ)) {
                if(header.Characteristics & (IMAGE_SCN_MEM_WRITE|IMAGE_SCN_MEM_DISCARDABLE)) return false;
                totalCode += length;
                if(totalCode > 64*1024*1024) return false;
                section.code.resize(length);
                for(std::size_t offset=0; offset<length; offset+=65536) {
                    const auto count = std::min<std::size_t>(65536, length-offset);
                    if(!memory.read(start+static_cast<std::uint32_t>(offset), std::span(section.code).subspan(offset, count))) return false;
                }
            }
            sections.push_back(std::move(section));
        }
        return totalCode != 0;
    }
    bool region(std::uint32_t address, std::size_t count, std::uint32_t required, std::uint32_t forbidden) const {
        for(const auto& section : sections)
            if(address >= section.address && address-section.address < section.size && count <= section.size-(address-section.address))
                return (section.flags & required) == required && !(section.flags & (forbidden|IMAGE_SCN_MEM_DISCARDABLE));
        return false;
    }
    bool data(std::uint32_t address, std::size_t count) const {
        return region(address, count, IMAGE_SCN_MEM_READ|IMAGE_SCN_MEM_WRITE, IMAGE_SCN_MEM_EXECUTE);
    }
    bool code(std::uint32_t address, std::string_view text) const {
        const auto pattern = parse(text);
        for(const auto& section : sections)
            if(address >= section.address && address-section.address < section.code.size())
                return matches(std::span(section.code).subspan(address-section.address), pattern);
        return false;
    }
    template<class Predicate> std::uint32_t find(std::string_view text,Predicate accept) const {
        const auto pattern = parse(text);
        if(pattern.empty() || pattern[0] < 0) return 0;
        std::uint32_t result = 0;
        for(const auto& section : sections) {
            if(section.code.size() < pattern.size()) continue;
            const auto limit = section.code.size()-pattern.size();
            for(std::size_t i=0; i<=limit; ++i) {
                if(std::to_integer<int>(section.code[i]) != pattern[0] || !matches(std::span(section.code).subspan(i), pattern) ||
                   !accept(section.address+static_cast<std::uint32_t>(i))) continue;
                if(result) return 0; // Multiple matches are not a usable ABI binding.
                result = section.address+static_cast<std::uint32_t>(i);
            }
        }
        return result;
    }
    std::uint32_t find(std::string_view text) const {return find(text,[](std::uint32_t){return true;});}
    std::uint32_t value(std::uint32_t address) const {
        std::uint32_t result = 0;
        return read(address, result) ? result : 0;
    }
    std::uint32_t call(std::uint32_t address) const {
        if(!code(address, "E8 ?? ?? ?? ??")) return 0;
        const auto target = std::int64_t(address)+5+static_cast<std::int32_t>(value(address+1));
        return target >= base && target < std::int64_t(base)+size ? static_cast<std::uint32_t>(target) : 0;
    }
    std::uint32_t imageSize() const { return size; }
};
}
bool discoverClientLayout(const Memory& memory, std::uint32_t base, ClientLayout& output) {
    // Leave the caller's binding untouched on every rejection.
    Image image(memory, base);
    if(!image.load()) return false;
    ClientLayout result; result.base=base; result.size=image.imageSize();
    for(std::size_t i=0; i<result.handlers.size(); ++i) {
        if(i==0) {
            result.handlers[i]=image.find(signatures::hitEntry,[&](std::uint32_t at){
                return image.code(at,signatures::hit) || image.code(at,signatures::hitExpanded);
            });
            result.expandedWindows=image.code(result.handlers[i],signatures::hitExpanded);
        } else result.handlers[i]=image.find(signatures::handlers[i]);
        if(!result.handlers[i]) return false;
        for(std::size_t j=0; j<i; ++j) if(result.handlers[j]==result.handlers[i]) return false;
    }
    for(const auto& guard : signatures::guards)
        if(!image.code(result.handlers[guard.handler]+guard.offset,guard.bytes)) return false;
    const bool expanded=result.expandedWindows;
    const auto player=expanded ? result.handlers[2]+0x74 : image.find(signatures::player);
    const auto xp=image.find(signatures::xp);
    const auto windows=image.find(signatures::windows), farm=image.find(signatures::farm), items=image.find(signatures::items);
    if(!player || !xp || !windows || !farm || !items) return false;
    result.player=image.value(player+(expanded ? 2:1));
    result.experience=image.value(xp+11);
    result.windows=image.value(windows+14);
    result.farmVtable=image.value(farm+2);
    result.itemCount=image.value(items+7);
    result.items=image.value(items+30);
    const auto money=result.handlers[4];
    if(!image.code(money+0x5f, "B9 ?? ?? ?? ?? 8D 45 EC 50 FF 75 08 E8 ?? ?? ?? ??")) return false;
    result.objects=image.value(money+0x60);
    result.lookup=image.call(money+0x6b);
    // Independent references must agree before any function is called or patched.
    if((!expanded && image.value(player+17)!=result.player) || image.value(xp+17)!=result.experience+4 ||
       image.value(windows+2)!=result.windows+4 || image.value(farm-5)!=result.player ||
       !image.code(farm-7,"83 3D ?? ?? ?? ?? 00") ||
       !image.code(result.handlers[2]+0x74,"8B 35 ?? ?? ?? ?? 81 C6 64 06 00 00") ||
       image.value(result.handlers[2]+0x76)!=result.player ||
       image.call(result.handlers[2]+0x49)!=result.handlers[3] || !image.code(result.lookup,signatures::lookup) ||
       !image.code(result.handlers[5]+0x4d,"B9 ?? ?? ?? ?? E8 ?? ?? ?? ??") ||
       image.value(result.handlers[5]+0x4e)!=result.objects || image.call(result.handlers[5]+0x52)!=result.lookup ||
       !image.code(result.handlers[6]+0x5c,"B9 ?? ?? ?? ?? E8 ?? ?? ?? ??") ||
       image.value(result.handlers[6]+0x5d)!=result.objects || image.call(result.handlers[6]+0x61)!=result.lookup) return false;
    if(!image.data(result.player,4) || !image.data(result.experience,200*32) || !image.data(result.windows,8) ||
       !image.data(result.items,4) || !image.data(result.itemCount,4) || !image.data(result.objects,24) ||
       !image.region(result.farmVtable,4,IMAGE_SCN_MEM_READ,IMAGE_SCN_MEM_EXECUTE|IMAGE_SCN_MEM_WRITE) ||
       !image.region(image.value(result.farmVtable),16,IMAGE_SCN_MEM_READ|IMAGE_SCN_MEM_EXECUTE,IMAGE_SCN_MEM_WRITE)) return false;
    // Bind the exact item-receipt/wallet message call sites and the screen-only
    // sinks independently. Never classify translated text or suppress the chat path.
    result.notification=image.find(expanded ? signatures::notificationExpanded:signatures::notification);
    result.centerText=image.find(signatures::centerText);
    result.floatingText=image.find(signatures::floatingText);
    const auto receiptCall=result.handlers[2]+(expanded ? 0x401:0x406);
    const auto moneyCall=money+(expanded ? 0x477:0x47c);
    if(!result.notification || !result.centerText || !result.floatingText ||
       !image.code(receiptCall,"51 68 00 06 00 00 50 6A 00 56 B9 ?? ?? ?? ?? E8 ?? ?? ?? ??") ||
       !image.code(moneyCall,"51 68 00 06 00 00 50 6A 00 56 B9 ?? ?? ?? ?? E8 ?? ?? ?? ??") ||
       image.call(receiptCall+15)!=result.notification || image.call(moneyCall+15)!=result.notification ||
       !image.code(result.floatingText+0x145,"C2 0C 00") ||
       !image.code(result.centerText+(expanded ? 0x25c:0x25a),"C2 10 00")) return false;
    if(expanded) {
        if(!image.code(receiptCall-2,"6A 00") || !image.code(moneyCall-2,"6A 00") ||
           !image.code(result.notification+0x3b0,"F6 C3 01 74 0A 51 FF 75 10 56 E8") ||
           image.call(result.notification+0x3ba)!=result.floatingText ||
           !image.code(result.notification+0x6c6,"51 6A 01 74 08 FF B0 2C 17 00 00 EB 02 6A 00 FF 75 08 E8") ||
           image.call(result.notification+0x6d8)!=result.centerText ||
           !image.code(result.notification+0x7a0,"C2 18 00")) return false;
    } else if(!image.code(result.notification+0x29c,"8B 75 08 F6 C3 01 74 0A 51 FF 75 10 56 E8 ?? ?? ?? ??") ||
       image.call(result.notification+0x2a9)!=result.floatingText ||
       !image.code(result.notification+0x46d,"51 6A 01") ||
       image.call(result.notification+0x479)!=result.centerText || image.call(result.notification+0x483)!=result.centerText ||
       !image.code(result.notification+0x530,"C2 14 00")) return false;
    result.receiptNotificationReturn=receiptCall+20;
    result.moneyNotificationReturn=moneyCall+20;
    if(const auto update=image.find(signatures::randomOptionUpdate);
       update && image.code(update+0x5e,"B9 ?? ?? ?? ?? 8D 44 24 10 89 56 08 50 FF 75 08 E8 ?? ?? ?? ??") &&
       image.value(update+0x5f)==result.objects && image.call(update+0x6e)==result.lookup &&
       image.code(update+0x91,signatures::randomOptionWrite) && image.code(update+0xe6,"C2 08 00"))
        result.randomOptionUpdate=update;
    const auto giftUpdate=image.find(signatures::onlineGiftUpdate);
    const auto giftType=image.find(expanded ? signatures::expanded::onlineGiftWorldType:signatures::onlineGiftWorldType);
    if(giftUpdate && giftType) {
        const auto setter=image.call(giftUpdate+0x16);
        const auto world=image.value(giftUpdate+2),vtable=image.value(giftType+8);
        if(setter && image.code(setter+0x32,expanded ? signatures::expanded::onlineGiftState:signatures::onlineGiftState) && image.data(world,4) &&
           image.region(vtable,4,IMAGE_SCN_MEM_READ,IMAGE_SCN_MEM_WRITE|IMAGE_SCN_MEM_EXECUTE) &&
           image.region(image.value(vtable),16,IMAGE_SCN_MEM_READ|IMAGE_SCN_MEM_EXECUTE,IMAGE_SCN_MEM_WRITE)) {
            result.onlineGiftWorld=world;
            result.onlineGiftWorldVtable=vtable;
        }
    }
    if(const auto snapshot=image.find(signatures::worldSnapshot)) {
        const auto view=image.value(snapshot+21),projection=image.value(snapshot+78),viewport=image.value(snapshot+14);
        bool coherent=image.data(view,64) && image.data(projection,64) && image.data(viewport,24) &&
            std::uint64_t(projection)+64==view && std::uint64_t(view)+128==viewport;
        for(unsigned row=1;row<4;++row) coherent=coherent && image.value(snapshot+21+15+(row-1)*14)==view+row*16;
        for(unsigned row=1;row<4;++row) coherent=coherent && image.value(snapshot+78+row*14)==projection+row*16;
        if(coherent) {result.worldView=view;result.worldProjection=projection;result.worldViewport=viewport;}
        const auto frame=image.find(signatures::cameraFrame),setup=image.find(signatures::cameraProjection);
        const auto update=frame ? image.call(frame+19):0,render=frame ? image.call(frame+41):0;
        const auto object=frame ? image.value(frame+9):0,projectionSource=image.value(snapshot+71);
        const auto pickObjects=image.find(signatures::cameraPickObjects),pickGround=image.find(signatures::cameraPickGround);
        const auto pickActors=image.find(signatures::cameraPickActors);
        if(coherent && frame && setup && update && render && snapshot>=22 &&
           image.code(update,signatures::cameraUpdate) && image.data(object,0x110) &&
           image.value(frame+31)==object && image.value(snapshot-15)==object && image.call(snapshot-5)==render &&
           image.value(snapshot+3)==object+0x10 && image.data(projectionSource,64) &&
           image.code(setup+0x146,"83 EC 10 C7 44 24 0C 00 00 00 44 C7 44 24 08 48 E1 FA 3E F3 0F 11 54 24 04 F3 0F 11 1C 24 68 ?? ?? ?? ?? FF 15 ?? ?? ?? ??") &&
           image.value(setup+0x165)==projectionSource && image.value(setup+0x174)==projectionSource &&
           image.code(setup+0x17d,"FF 90 B0 00 00 00") && image.code(setup+0x192,"C2 04 00") &&
           image.code(update+0x518,"8B 8C 24 9C 00 00 00 5F 5E 33 CC E8 ?? ?? ?? ?? 8B E5 5D C2 08 00") &&
           image.code(render,"55 8B EC 83 EC 2C") && image.code(render+0x12c,"8D 7B 10 57 FF 15 ?? ?? ?? ??") &&
           image.data(image.value(update+27),4) && image.data(image.value(frame+26),4) && pickObjects && pickGround &&
           image.code(pickObjects+0xb0,"F3 0F 5E 0D ?? ?? ?? ??") && image.value(pickObjects+0xb4)==projectionSource &&
           image.code(pickObjects+0xdb,"F3 0F 5E 0D ?? ?? ?? ??") && image.value(pickObjects+0xdf)==projectionSource+20 &&
           image.code(pickObjects+0x38d,"C2 34 00") &&
           image.code(pickGround+0xe9,"F3 0F 5E 0D ?? ?? ?? ??") && image.value(pickGround+0xed)==projectionSource &&
           image.code(pickGround+0x113,"F3 0F 5E 0D ?? ?? ?? ??") && image.value(pickGround+0x117)==projectionSource+20 &&
           image.code(pickGround+0xa85,"C2 2C 00") && pickActors &&
           image.code(pickActors+0xaa,"F3 0F 5E 0E") && image.code(pickActors+0xd1,"F3 0F 5E 4E 14") &&
           image.code(pickActors+0x2ea,"C2 30 00"))
            result.camera={object,update,setup,projectionSource,image.value(update+27),image.value(frame+26),pickObjects,pickGround,pickActors};
    }
    if(const auto shortcut=image.find(signatures::quickCastShortcut); shortcut && result.camera.pickActors &&
       image.value(shortcut+16)==result.player &&
       image.code(shortcut+0x3e,"A1 ?? ?? ?? ?? 83 CF FF 8B 50 20 85 D2 74 12") &&
       image.code(shortcut+0x5f,"8B 83 04 06 00 00 83 B8 40 67 00 00 00") &&
       image.code(shortcut+0x7b,"8B 0D ?? ?? ?? ?? 6A 00 56 57 E8 ?? ?? ?? ?? 8B 8B E8 03 00 00 "
           "C7 81 6C 16 00 00 FF FF FF FF") &&
       image.value(shortcut+0x7d)==result.player &&
       image.code(shortcut+0xb2,"8B 83 E8 03 00 00 89 B0 6C 16 00 00") && image.code(shortcut+0xc3,"C2 08 00")) {
        const auto input=image.find(signatures::quickCastInput,[&](auto at){return image.call(at+6)==shortcut;});
        const auto retry=image.find(signatures::quickCastRetry,[&](auto at){return image.call(at+41)==shortcut;});
        const auto hover=image.find(signatures::quickCastMouseWindow);
        const auto cast=image.call(shortcut+0x85);
        const auto world=image.value(shortcut+0x3f);
        if(input && retry && hover && cast && world==result.camera.world &&
           image.code(cast,"55 8B EC 83 E4 F0 83 EC 68 A1 ?? ?? ?? ?? 33 C4") &&
           image.code(cast+0x6e,"8D 40 7B 8D 04 C6") &&
           image.code(cast+0x80,"8B 08 A1 ?? ?? ?? ??") &&
           image.code(cast+0x9d,"A1 ?? ?? ?? ?? 8B 04 88") &&
           image.code(cast+0xfc,"8B 82 E8 01 00 00 83 E8 01 0F 84 ?? ?? ?? ?? 83 E8 03 0F 84 ?? ?? ?? ?? 83 E8 08") &&
           image.code(cast+0x5d3,"8B 86 6C 01 00 00 8B 40 20 85 C0 74 0F 83 B8 70 01 00 00 05") &&
           image.code(cast+0x71e,"C2 0C 00")) {
            const auto manager=image.value(retry+37),properties=image.value(cast+0x9e),count=image.value(cast+0x83);
            const auto mouseWindow=image.value(hover+9);
            const auto mouseMove=image.call(hover+65),pick=mouseMove ? image.call(mouseMove+0x54):0;
            if(image.data(manager,0x608) && image.data(properties,4) && image.data(count,4) &&
               image.data(mouseWindow,4) && pick &&
               image.code(pick+0x75,"51 FF 35 ?? ?? ?? ?? 6A 34 68 ?? ?? ?? ?? 68 ?? ?? ?? ?? E8") &&
               image.value(pick+0x7f)==result.camera.object+0x10 &&
               image.value(pick+0x84)==result.camera.projection && image.call(pick+0x88)==result.camera.pickActors &&
               image.data(image.value(pick+0x78),4))
                result.quickCast={shortcut,input+11,retry+46,manager,world,properties,count,mouseWindow,image.value(pick+0x78)};
        }
    }
    const auto boards=image.find(signatures::shopBoards),time=image.find(signatures::shopBoardTime);
    const auto vendor=image.find(expanded ? signatures::expanded::shopWindow:signatures::shopWindow),opened=image.find(signatures::shopOpen);
    const auto text=image.find(signatures::shopText),fontCall=image.find(signatures::shopFontCall);
    const auto draw=image.find(signatures::shopGlyphDraw);
    if(boards && time && vendor && opened && text && fontCall && draw && image.find(signatures::shopTitle)) {
        const auto list=image.value(boards+32),vtable=image.value(vendor+25),activePlayer=image.value(opened+1);
        const auto textFunction=image.call(text+33),fontFunction=image.call(fontCall+37);
        const auto flush=fontFunction+0x4b8;
        if(image.data(list,8) && image.value(boards+1)==list+4 && image.value(text+45)==list+4 &&
           image.data(activePlayer,4) &&
           image.region(vtable,4,IMAGE_SCN_MEM_READ,IMAGE_SCN_MEM_WRITE|IMAGE_SCN_MEM_EXECUTE) &&
           image.region(image.value(vtable),16,IMAGE_SCN_MEM_READ|IMAGE_SCN_MEM_EXECUTE,IMAGE_SCN_MEM_WRITE) &&
           image.code(textFunction,signatures::shopTextFrame) && image.code(textFunction+0x46,signatures::shopTextArgument) &&
           fontCall>=textFunction && fontCall-textFunction<0x100 &&
           image.code(fontFunction,signatures::shopFontFrame) && image.code(flush,signatures::shopGlyphFlush) &&
           draw>=flush && draw-fontFunction<0x800) {
            result.shops={list,vtable,activePlayer,text+38,fontCall+42,{flush+22,draw+27}};
            const auto handler=image.value(fontFunction+6);
            if(image.code(fontFunction+0x1c,signatures::shopFontStack) &&
               image.region(handler,1,IMAGE_SCN_MEM_READ|IMAGE_SCN_MEM_EXECUTE,IMAGE_SCN_MEM_WRITE))
                result.shops.fontHandler=handler;
            if(const auto close=image.find(signatures::shopCloseHandler);
               close && image.code(close+(expanded ? 0x17e:0x17b),signatures::shopCloseBoard) && image.code(close+0x2b2,"C2 08 00"))
                result.shops.closeHandler=close;
        }
    }
    const auto tradeResponse=image.find(signatures::tradeResponse);
    const auto tradeNotify=image.find(signatures::tradeNotify);
    const auto tradeCtor=image.find(signatures::tradeConstructor,[&](std::uint32_t at){
        const auto vtable=image.value(at+17),offers=image.value(at+25);
        return tradeNotify && image.region(vtable,0xd4,IMAGE_SCN_MEM_READ,IMAGE_SCN_MEM_WRITE|IMAGE_SCN_MEM_EXECUTE) &&
            image.value(vtable+0xa4)==tradeNotify && offers>=0x1000 && offers<=0x2000 && !(offers&3) &&
            image.value(at+35)==offers+4 && image.code(at+43,"C7 86 ?? ?? ?? ?? 00 00 00 00") && image.value(at+45)==offers+8;
    });
    const auto tradeOffers=tradeCtor ? image.value(tradeCtor+25):0;
    const auto tradeInit=tradeCtor ? image.value(image.value(tradeCtor+17)+0x30):0;
    const auto jobList=image.find(expanded ? "83 FF 05 74 20 83 FF 0E 74 1B 83 FF 0F 74 16 8B 8E ?? ?? ?? ?? 8D 04 FF 8D 04 C5 ?? ?? ?? ?? 50 E8 ?? ?? ?? ??" : "83 FE 05 74 20 83 FE 0E 74 1B 83 FE 0F 74 16 8B 8F ?? ?? ?? ?? 8D 04 F6 8D 04 C5 ?? ?? ?? ?? 50 E8 ?? ?? ?? ??",
        [&](std::uint32_t at){return tradeInit && at>=tradeInit && at-tradeInit<0x800 && image.value(at+17)+8==tradeOffers;});
    if(tradeCtor && tradeResponse && tradeNotify && jobList && image.find(expanded ? signatures::expanded::tradePrice:signatures::tradePrice)) {
        const auto vtable=image.value(tradeCtor+17),manager=image.value(tradeResponse+12);
        const auto open=image.call(tradeResponse+16),receive=image.call(tradeResponse+30);
        const auto findWhisper=image.call(tradeNotify+0xeb),createWhisper=image.call(tradeNotify+0x117);
        const auto jobs=image.value(jobList+27);
        const auto init=image.value(vtable+0x30);
        if(image.region(vtable,0xd4,IMAGE_SCN_MEM_READ,IMAGE_SCN_MEM_WRITE|IMAGE_SCN_MEM_EXECUTE) &&
           image.value(vtable+0xa4)==tradeNotify && image.data(manager,0x700) && image.data(jobs,40*72) &&
           image.value(tradeNotify+0xe4)==manager && image.value(tradeNotify+0x110)==manager &&
           image.code(open,"53 8B DC 83 EC 08 83 E4 F8 83 C4 04 55") &&
           image.code(receive,"55 8B EC 6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00 50 81 EC C0 00 00 00") &&
           image.code(receive+0x2e,"8B C1 89 85 68 FF FF FF 8B 75 08 E8 ?? ?? ?? ??") &&
           image.find("8B 85 68 FF FF FF 05 ?? ?? ?? ?? 89 85 40 FF FF FF",[&](std::uint32_t at){
               return at>=receive && at-receive<0x400 && image.value(at+7)==tradeOffers;
           }) &&
           image.code(init+(expanded ? 0x12:0x16),"68 55 02 10 88 B9 ?? ?? ?? ?? E8 ?? ?? ?? ??") &&
           image.code(findWhisper,"55 8B EC 6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00 50 83 EC 08") &&
           image.code(createWhisper,"53 8B DC 83 EC 08 83 E4 F8"))
        {
            result.trade={vtable,manager,open,tradeNotify,findWhisper,createWhisper,jobs,receive};
            result.trade.offers=tradeOffers;
        }
        if(result.trade.vtable) if(const auto at=image.find(expanded ? signatures::expanded::tradeTooltip:signatures::tradeTooltip);at && image.value(at+1)==manager) {
            const auto tooltip=image.call(at+20),create=image.call(tooltip+(expanded ? 0x7d:0x8f)),build=image.call(tooltip+(expanded ? 0x95:0xaa)),destroy=image.call(tooltip+(expanded ? 0xcf:0x2e9));
            if(image.code(tooltip,"53 8B DC 83 EC 08 83 E4 F8 83 C4 04 55") &&
               image.code(tooltip+(expanded ? 0x75:0x84),expanded ? "68 ?? ?? ?? ?? 8D 4D 80 E8 ?? ?? ?? ?? FF 73 10 8B 4D EC 8D 45 80 50 57 56 C7 45 FC 00 00 00 00 E8 ?? ?? ?? ??":"68 ?? ?? ?? ?? 8D 8D 70 FF FF FF E8 ?? ?? ?? ?? FF 73 10 8B 4D EC 8D 85 70 FF FF FF 50 57 56 C7 45 FC 00 00 00 00 E8 ?? ?? ?? ??") &&
               image.code(create,"55 8B EC 6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00") &&
               image.code(destroy,"55 8B EC 6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00") &&
               image.code(create+0x8d,"8D 4E 18 C7 45 FC 01 00 00 00 E8 ?? ?? ?? ?? 8D 4E 2C C6 45 FC 02 E8 ?? ?? ?? ?? 8D 4E 40") &&
               image.code(destroy+0x25,"8D 4E 54 E8 ?? ?? ?? ?? 8D 4E 40 E8 ?? ?? ?? ?? 8D 4E 2C E8 ?? ?? ?? ?? 8D 4E 18") &&
               image.code(build,"53 8B DC 83 EC 08 83 E4 F8 83 C4 04 55") &&
               image.code(build+(expanded ? 0x40:0x47),expanded ? "81 7B 14 FB 01 00 00 8B 3D ?? ?? ?? ?? 89 7D E8":"81 7B 14 FB 01 00 00 8B 43 0C 8B 73 08 8B 7B 10")) {
                result.trade.tooltipBuild=build;result.trade.richCreate=create;result.trade.richDestroy=destroy;
            }
        }
    }
    const auto appearance=image.find(signatures::appearanceUpdate);
    const auto builder=appearance ? image.call(appearance+0x23) : 0;
    if(builder && image.code(builder,"53 8B DC 83 EC 08 83 E4 F8 83 C4 04 55") &&
       image.code(builder+(expanded ? 0x1bf:0x1b1),"39 3D ?? ?? ?? ?? 74 29 80 7B 18 00") &&
       image.data(image.value(builder+(expanded ? 0x1c1:0x1b3)),4) &&
       image.value(builder+(expanded ? 0x1c1:0x1b3))==image.value(builder+(expanded ? 0x341:0x33b)) &&
       image.code(builder+(expanded ? 0x1f0:0x1e2),"8B 87 24 0A 00 00 85 C0") &&
       image.code(builder+(expanded ? 0x380:0x37a),"8B 84 87 7C 12 00 00")) {
        const auto mapper=image.call(builder+(expanded ? 0x376:0x370));
        bool valid=mapper && image.code(mapper,"55 8B EC 8B 45 08 83 C0 F8 83 F8 17 77 65 0F B6 80 ?? ?? ?? ?? FF 24 85");
        const auto indices=valid ? image.value(mapper+17):0,targets=valid ? image.value(mapper+24):0;
        constexpr std::array<std::uint32_t,7> expected={4,5,10,0,1,2,3};
        for(std::size_t slot=0;valid && slot<expected.size();++slot) {
            const auto index=image.value(indices+AppearanceParts[slot]-8)&0xff;
            const auto branch=index<11 ? image.value(targets+index*4):0;
            valid=expected[slot]==0 ? image.code(branch,"33 C0 5D C2 04 00"):
                image.code(branch,"B8 ?? ?? ?? ?? 5D C2 04 00") && image.value(branch+1)==expected[slot];
        }
        if(valid) {result.appearanceBuild=builder;result.appearanceActive=image.value(builder+(expanded ? 0x1c1:0x1b3));}
    }
    const auto modelCreate=image.find(expanded ? signatures::expanded::appearanceModelCreate:signatures::appearanceModelCreate),modelDraw=image.find(expanded ? signatures::expanded::appearanceModelDraw:signatures::appearanceModelDraw);
    if(result.appearanceBuild && modelCreate && modelDraw) {
        ClientLayout::AppearancePreview p;
        p.create=image.call(modelCreate+0x41);p.motion=image.call(modelCreate+0x57);
        p.models=image.value(modelCreate+0x23);p.device=image.value(modelCreate+0x3d);
        p.render=image.call(modelDraw+(expanded ? 0x57:0x58));p.initialize=image.call(modelDraw+0x12);p.manager=image.value(modelDraw+(expanded ? 0x41:0x32));
        p.matrices=image.value(p.render+0x8dc);p.camera=image.value(modelDraw+(expanded ? 0x4e:0x3f));
        bool valid=image.value(modelCreate+0x1e)==result.player && image.value(modelCreate+0x69)==result.player &&
            image.call(modelCreate+0x84)==result.appearanceBuild && image.value(modelCreate+0x4d)==p.models &&
            image.value(modelDraw+(expanded ? 0x37:0x28))==result.player && image.data(p.device,4) && image.data(p.models,0x100) && image.data(p.manager,0x700) &&
            image.data(p.matrices,128) && image.region(p.camera,16,IMAGE_SCN_MEM_READ,IMAGE_SCN_MEM_WRITE|IMAGE_SCN_MEM_EXECUTE) && image.code(p.create,"55 8B EC 83 E4 F8 81 EC 1C 01 00 00") && image.code(p.motion,"55 8B EC 81 EC 1C 01 00 00") &&
            image.code(p.render,"55 8B EC 83 E4 F0 81 EC 98 02 00 00") && image.code(p.render+0xdf6,"C2 18 00") &&
            image.code(p.initialize,"C7 01 00 00 00 00 8B C1 C7 41 04 00 00 00 00 C7 41 08 00 00 40 40") &&
            image.code(p.initialize+0x5c,"C7 41 34 00 00 80 40 C3");
        for(unsigned i=0;valid && i<8;++i) {
            const auto offset=0x8d9+i*15;
            valid=image.code(p.render+offset,"0F 11 05 ?? ?? ?? ??") && image.value(p.render+offset+3)==p.matrices+i*16;
        }
        if(valid) result.appearancePreview=p;
    }
    if(const auto pose=image.find(signatures::appearancePose);pose && result.appearancePreview.motion) {
        const auto hand=image.call(pose+0x1d),dual=image.call(pose+0xfc);
        if(hand && dual && image.call(pose+0x24f)==result.appearancePreview.motion &&
           image.value(pose+0x23f)==result.appearancePreview.models &&
           image.code(pose+0x36,"F6 45 10 02") &&
           image.code(pose+0x11c,"8B 90 A0 00 00 00 8B 40 78 83 C0 FE 83 F8 0A") &&
           image.code(pose+0x203,"39 86 5C 03 00 00") &&
           image.code(pose+0x20e,"39 86 60 03 00 00") &&
           image.code(pose+0x237,"57 FF B6 74 01 00 00 B9") &&
           image.code(pose+0x25b,"89 86 5C 03 00 00 8B 45 10 89 86 60 03 00 00") &&
           image.code(result.appearancePreview.motion+0x13,"83 7D 0C 05") &&
           image.code(result.appearancePreview.motion+0x37,"C2 10 00"))
            result.appearancePose={hand,dual};
    }
    if(result.appearancePose.hand) {
        auto& api=result.appearancePose;
        const auto render=image.find(signatures::appearanceRender),effects=image.find(signatures::appearanceEffects);
        const auto parent=image.call(result.appearanceBuild+0xb04),parts=effects ? image.call(effects+0x73):0;
        const auto animate=render ? image.call(render+0x86):0,weaponEffect=effects ? image.call(effects+0x135):0;
        const auto effectCreate=weaponEffect ? image.call(weaponEffect+0x4bb):0;
        const auto modelElement=image.call(result.appearancePreview.create+0x37);
        if(render && effects && parent && parts && animate && weaponEffect && effectCreate && modelElement &&
           image.code(render+0x80,"FF B7 18 01 00 00") && image.code(render+0x94c,"C2 08 00") &&
           image.code(effects+0x329,"C2 18 00") &&
           image.code(parent,"55 8B EC 56 FF 75 08 8B F1 E8") && image.call(parent+9)==parts &&
           image.code(parent+0x55,"3B 91 50 01 00 00") &&
           image.code(parts,"55 8B EC 56 57 8B B9 F4 00 00 00 33 C0 8B 89 F8 00 00 00") &&
           image.code(parts+0x30,"69 C8 FC 01 00 00 03 CF 39 B1 F8 01 00 00") &&
           image.code(animate,"55 8B EC 81 EC 04 01 00 00") &&
           image.code(animate+0x16,"0F 28 CB 53 8B 59 54") &&
           image.code(weaponEffect+0x39e,"BE B1 08 00 00") &&
           image.call(weaponEffect+0x56f)==effectCreate &&
           image.code(effectCreate,"55 8B EC 53 8B 5D 10 56 8B F1 57 8B 4E 18") &&
           image.code(effectCreate+0x58,"C2 0C 00") && image.call(effectCreate+0x37)==result.appearancePreview.create &&
           image.code(result.appearancePreview.motion+0xc1,"8B 46 3C 85 C0") &&
           image.code(result.appearancePreview.motion+0x65,"3B 5E 38")) {
            api.render=render;api.effects=effects;api.parts=parts;api.parent=parent;api.animate=animate;
            api.weaponEffect=weaponEffect;api.effectCreate=effectCreate;
            api.modelElement=modelElement;
        }
        if(const auto wings=image.find(signatures::appearanceWings);wings && api.render &&
           image.code(wings+0x8e,"83 BA 00 01 00 00 00") &&
           image.code(wings+0xca,"8B 8A 18 01 00 00") &&
           image.code(wings+0xd4,"8D 81 00 01 00 00") && image.code(wings+0xe5,"8D 81 40 01 00 00") &&
           image.code(wings+0x314,"8B 01 FF 50 4C") && image.code(wings+0x33c,"C2 0C 00"))api.wings=wings;
    }
    if(result.appearanceBuild && result.appearancePreview.create) {
        const auto build=result.appearanceBuild,load=image.call(build+0xa49),name=image.call(build+0xa30);
        const auto models=image.value(build+0xa2b),element=image.call(name+0xe);
        if(load && name && element && models==result.appearancePreview.models && image.data(models,0xb4) &&
           image.call(build+(expanded ? 0x137:0x129))==load && image.call(build+(expanded ? 0x170:0x162))==load &&
           image.code(build+0xa21,"51 6A 04 8D 85 68 FF FF FF B9 ?? ?? ?? ?? 50 E8") &&
           image.code(build+0xa3b,"8D 85 68 FF FF FF 8B 8D 20 FE FF FF 56 50 E8") &&
           image.code(load,"55 8B EC 6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00 50 81 EC 0C 02 00 00") &&
           image.code(load+0x70,"C2 08 00") &&
           image.code(name,"55 8B EC 53 56 8B 75 0C 57 8B 7D 10 57 56 E8") && image.code(name+0x14d,"C2 0C 00") &&
           element==image.call(result.appearancePreview.create+0x37) &&
           image.code(element,"55 8B EC 8B 55 08 53 56 57 8B 7D 0C 8D 04 D2 3B 7C 81 20 8D 1C 81") &&
           image.code(element+0x1c,"8B 43 10 8B 34 B8 85 F6"))
            result.appearanceWeapon={load,name,models};
    }
    if(const auto rebuild=expanded ? 0:image.find(signatures::chatRebuild);rebuild) {
        const auto append=image.call(result.notification+0x44f),wrapper=image.call(rebuild+0x10e);
        const auto edit=image.call(append+0x34),parser=image.call(wrapper+0x2e);
        const auto count=image.value(rebuild+0x8b),manager=count>=0x120 ? count-0x120:0;
        if(append && wrapper && edit && parser && image.data(manager,0x700) &&
           image.value(rebuild+0xcb)==manager+0x11c && image.value(rebuild+0x1ed)==manager+0x120 &&
           image.value(result.handlers[2]+0x411)==manager && image.value(money+0x487)==manager &&
           image.code(result.notification+0x206,"68 82 03 00 00") &&
           image.code(append,"55 8B EC 83 E4 F8 83 EC 08 53 57 6A 71") && image.code(append+0x98,"C2 0C 00") &&
           image.code(edit+0x11,"8B B3 68 07 00 00 8D BB 20 07 00 00") && image.call(edit+0x3b)==parser &&
           image.code(rebuild+0x108,"8D 8F B0 1A 00 00") && image.code(rebuild+0x23d,"C3") &&
           image.code(parser,"55 8B EC 6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00 50 83 EC 58") &&
           image.code(parser+0x31,"8B 45 18 89 45 9C 8B 45 1C 89 45 C4 8B 45 20 89 45 C0") && image.code(parser+0x58b,"C2 24 00"))
            result.chat={parser,rebuild,manager,edit+0x40};
        if(result.chat.parser && image.code(rebuild+0xa8,"3B 3D") && image.value(rebuild+0xaa)==manager+0x148 &&
           image.code(rebuild+0xb4,"A1") && image.value(rebuild+0xb5)==manager+0x144)
            result.chat.channels=manager+0x144;
    }
    if(expanded) if(const auto rebuild=image.find(signatures::expanded::chatRebuild)) {
        const auto wrapper=image.call(rebuild+0x143),edit=image.find(signatures::expanded::chatEdit);
        const auto parser=image.call(edit+0x3b),count=image.value(rebuild+0xb5);
        const auto manager=count>=0x120 ? count-0x120:0;
        if(wrapper && edit && parser && image.data(manager,0x700) &&
           image.value(rebuild+0xfd)==manager+0x11c && image.value(rebuild+0x234)==manager+0x120 &&
           image.value(receiptCall+11)==manager && image.value(moneyCall+11)==manager &&
           image.code(result.notification+0x207,"68 82 03 00 00") &&
           image.call(wrapper+0x10d)==edit && image.call(wrapper+0x236)==edit &&
           image.code(wrapper+0x4e,"8D 83 28 07 00 00") &&
           image.code(rebuild+0x247,"8D 8E B8 13 00 00") &&
           image.code(rebuild+0x252,"8B 86 FC 16 00 00") && image.code(rebuild+0x284,"C3") &&
           image.code(parser,"55 8B EC 6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00 50 83 EC 58") &&
           image.code(parser+0x31,"8B 45 18 89 45 9C 8B 45 1C 89 45 C4 8B 45 20 89 45 C0") &&
           image.code(parser+0x58b,"C2 24 00"))
            result.chat={parser,rebuild,manager,edit+0x40};
        if(result.chat.parser && image.code(rebuild+0xda,"3B 3D") && image.value(rebuild+0xdc)==manager+0x154 &&
           image.code(rebuild+0xe6,"A1") && image.value(rebuild+0xe7)==manager+0x150 &&
           image.code(wrapper+0x24c,"C2 10 00")) {
            result.chat.channels=manager+0x150;result.chat.richMessage=wrapper;
        }
    }
    if(const auto grid=image.find(signatures::personalItemGrid);grid && image.find(expanded ? signatures::expanded::personalItemBinding:signatures::personalItemBinding)) {
        const auto slot=image.call(grid+0x16f), icon=slot ? image.call(slot+(expanded ? 0x494:0x495)):0;
        const auto fill=image.find(signatures::personalItemFill);
        // The grid compares the owning window's ID and later looks up the same inventory window.
        const auto inventoryWindow=image.value(grid+0xf7);
        if(slot && icon && fill && inventoryWindow &&
           image.code(grid-0x15d,"8B 7E 18 89 85 70 FF FF FF 85 FF 0F 84 ?? ?? ?? ?? 8B 4F 18 85 C9 0F 84 ?? ?? ?? ?? 8B 41 30") &&
           image.code(grid+0xf2,"8B 4D 8C 81 F9 ?? ?? ?? ?? 75 ?? 8B 8D 7C FF FF FF 57 E8") &&
           image.code(grid+(expanded ? 0x459:0x463),"68 ?? ?? ?? ?? E8") && image.value(grid+(expanded ? 0x45a:0x464))==inventoryWindow &&
           image.code(grid+0x152,"B8 FF 00 00 00 50 FF 75 8C 8B 45 9C 8B CE 83 C0 FE 50 8B 45 A4 83 C0 FE 50 57 FF 75 AC") &&
           image.call(grid+0x1a4)==slot && image.call(grid+0x1bf)==slot && image.call(grid+0x1d9)==slot &&
           image.code(slot,expanded ? "55 8B EC 6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00 50 83 EC 1C 56 57":"55 8B EC 6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00 50 83 EC 24 56 57") &&
           image.code(slot+(expanded ? 0x4a9:0x4aa),"C2 18 00") &&
           image.code(slot+(expanded ? 0x46a:0x46b),"FF 75 14 8B CE FF 75 10 83 EC 08 83 FF 01 0F 94 C0 0F B6 C0 "
                                 "C7 44 24 04 00 00 80 3F C7 04 24 00 00 80 3F 50 FF 75 1C FF 75 08") &&
           image.code(icon,"55 8B EC 6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00 50 81 EC 8C 00 00 00") &&
           image.code(icon+0x310,"C2 1C 00") &&
           image.code(fill+0x25e,"C2 24 00") && image.code(fill+0x269,"C2 24 00"))
            result.personalItems={slot,icon,slot+(expanded ? 0x499:0x49a),fill,inventoryWindow,{grid+0x174,grid+0x1a9,grid+0x1c4,grid+0x1de}};
    }
    const auto selection=image.find(expanded ? signatures::expanded::serverChannelSelection:signatures::serverChannelSelection);
    if(selection) {
        const auto channel=image.value(selection+5),server=image.value(selection+22),index=image.value(selection-10);
        const auto initializer=image.find(signatures::serverChannelInitialize,[&](std::uint32_t at){
            return image.value(at+2)==server && image.value(at+22)==channel && image.value(at+32)==image.value(selection+14);
        });
        const auto connect=image.find(signatures::serverChannelConnect,[&](std::uint32_t at){return image.value(at+2)==channel;});
        if(initializer && connect && channel!=server && channel!=index && server!=index &&
           image.data(channel,4) && image.data(server,4) && image.data(index,4) &&
           image.code(selection-12,"89 0D ?? ?? ?? ?? 89 BD ?? ?? ?? ??") &&
           image.code(selection-54,"89 0D ?? ?? ?? ??") && image.value(selection-52)==server)
            result.channel={server,channel,index};
    }
    // Optional native UI geometry. A texture match alone is never permission
    // to call a window method; independently check its constructor, destructor,
    // vtable, child registry, rectangle fields and resize dispatch.
    if(expanded) {
        const auto ctor=image.find(signatures::themeChatConstructor);
        const auto dtor=image.find(signatures::themeChatDestructor);
        const auto rect=image.find(signatures::themeBaseRect,[&](std::uint32_t at){
            return image.code(at+0xe7,"FF 50 7C") && image.code(at+0x100,"C2 14 00");
        });
        const auto texture=image.find(signatures::themeSetTexture);
        const auto table=ctor ? image.value(ctor+2):0;
        if(ctor && dtor && rect && texture && image.data(image.value(texture+10),24) &&
           image.region(image.call(texture+25),16,IMAGE_SCN_MEM_READ|IMAGE_SCN_MEM_EXECUTE,IMAGE_SCN_MEM_WRITE) && image.value(dtor+8)==table &&
           image.region(table,53*4,IMAGE_SCN_MEM_READ,IMAGE_SCN_MEM_WRITE|IMAGE_SCN_MEM_EXECUTE)) {
            const auto resize=image.value(table+31*4),initialize=image.value(table+12*4),chatRect=image.value(table+6*4),draw=image.value(table+10*4),notify=image.value(table+41*4);
            if(image.code(resize,signatures::themeChatSize) && image.code(initialize,signatures::themeChatInitialize) &&
               image.code(chatRect+0x4b,"0F 11 46 78 0F 10 46 78 0F 11 86 88 00 00 00") &&
               image.code(chatRect+0x5a,"83 86 8C 00 00 00 04 83 86 90 00 00 00 FD 83 86 94 00 00 00 FA") &&
               image.code(chatRect,"55 8B EC 83 E4 F8 51 53 56 57 6A 50 68 D0 01 00 00") && image.code(chatRect+0xcb,"C2 14 00") &&
               image.code(draw,"55 8B EC 6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00 50 83 EC 64") &&
               image.code(draw+0x42,"8B 86 D4 00 00 00 B9 7D 00 00 00") &&
               image.code(draw+0xd5,"83 7F 0C 00 8B F0 8B 87 90 10 00 00") &&
               image.code(draw+0x168,"89 87 90 10 00 00") &&
               image.code(rect+0xe7,"FF 50 7C") && image.code(rect+0x100,"C2 14 00") &&
               image.code(resize+0x8ca,"C2 0C 00"))
            {
                result.themeLayout={table,resize,initialize,rect,texture,chatRect,draw};
                // Read-only focus discovery. Both acquisition and release must
                // refer to the same active edit pointer; never infer focus from
                // cursor position or mutate the client's input state.
                const auto editFocus=image.find("55 8B EC 83 E4 F8 83 EC 0C 56 8B F1 F7 46 40 00 08 00 00");
                const auto editBlur=image.find("55 8B EC 83 E4 F0 83 EC 28 A1 ?? ?? ?? ?? 33 C4 89 44 24 24 56 8B F1 57 83 BE A8 07 00 00 00");
                if(editFocus && editBlur && image.code(editFocus+0x60,"83 BE A4 07 00 00 00 89 35") &&
                   image.code(editFocus+0xd7,"C7 86 10 01 00 00 01 00 00 00") &&
                   image.code(editBlur+0x88,"C7 86 10 01 00 00 00 00 00 00 C7 05") &&
                   image.code(editBlur+0x98,"00 00 00 00") &&
                   image.value(editFocus+0x69)==image.value(editBlur+0x94) && image.data(image.value(editFocus+0x69),4)) {
                    result.themeLayout.activeEdit=image.value(editFocus+0x69);
                    result.themeLayout.editFocus=editFocus;result.themeLayout.editBlur=editBlur;
                }
                const auto outline=image.find("55 8B EC 83 E4 F8 51 53 56 57 8B F9 6A 00 68 A1 00 00 00 8B 47 1C 50 8B 00 FF 90 E4 00 00 00 FF 77 2C 8D 45 1C FF 77 28 50 FF 15 ?? ?? ?? ?? 8B 5F 08");
                if(outline && image.code(outline+0x2da,"8B 47 1C 6A 04 6A 00 6A 02 50 8B 00 FF 90 44 01 00 00") &&
                   image.code(outline+0x30a,"C2 24 00"))result.themeLayout.outline=outline;
                const auto hotkey=image.find("8B 4D 9C 6A 00 6A FF 56 FF B5 58 FF FF FF 50 E8 ?? ?? ?? ?? 8B 45 9C 83 C6 F0 8B 8D 5C FF FF FF");
                const auto textOut=hotkey ? image.call(hotkey+15):0;
                if(textOut && image.code(textOut,"55 8B EC 83 E4 F8 83 EC 2C A1 ?? ?? ?? ?? 33 C4") &&
                   image.code(textOut+0x1d,"8B 4F 24") && image.code(textOut+0x233,"C2 14 00")) {
                    result.themeLayout.textOut=textOut;result.themeLayout.hotkeyReturn=hotkey+20;
                }
                const auto queue=image.find("A1 ?? ?? ?? ?? 8B 8F 3C 66 00 00 8B 15 ?? ?? ?? ?? 89 45 98 33 C0 89 55 84 89 45 8C");
                if(queue && image.code(queue+0x7d,"83 C2 1C 8B 45 8C 40") &&
                   image.code(queue+0x69,"50 E8 ?? ?? ?? ?? 8B 55 84") &&
                   image.code(queue+0x93,"A1 ?? ?? ?? ?? 8B 15") &&
                   image.value(queue+1)==image.value(queue+0x94) && image.value(queue+13)==image.value(queue+0x9a) &&
                   image.data(image.value(queue+1),4) && image.data(image.value(queue+13),4)) {
                    result.themeLayout.actionX=image.value(queue+13);result.themeLayout.actionY=image.value(queue+1);
                    if(image.code(queue-16,"68 FF 00 00 00 FF B7 F4 66 00 00 E8") &&
                       image.code(image.call(queue-5),"55 8B EC 6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00"))result.themeLayout.actionButtonOffset=0x66f4;
                }
                // Optional native button -> existing edit Enter notification.
                // Check the dispatcher and its edit/return branch independently.
                if(image.code(notify,"55 8B EC 6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00 50 81 EC C0 08 00 00") &&
                   image.code(notify+0x35,"8B 75 0C 8B 4D 08 81 FE 00 02 00 00") &&
                   image.code(notify+0x4d,"8D 46 95 3D F1 00 00 00") &&
                   image.code(notify+0x29a,"81 F9 04 06 00 00") &&
                   image.code(notify+0x32c,"81 F9 03 06 00 00"))result.themeLayout.chatNotify=notify;
            }
        }
    }
    output=result;
    return true;
}
}
