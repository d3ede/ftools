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
    std::uint32_t find(std::string_view text) const {
        const auto pattern = parse(text);
        if(pattern.empty() || pattern[0] < 0) return 0;
        std::uint32_t result = 0;
        for(const auto& section : sections) {
            if(section.code.size() < pattern.size()) continue;
            const auto limit = section.code.size()-pattern.size();
            for(std::size_t i=0; i<=limit; ++i) {
                if(std::to_integer<int>(section.code[i]) != pattern[0] || !matches(std::span(section.code).subspan(i), pattern)) continue;
                if(result) return 0; // Multiple matches are not a usable ABI binding.
                result = section.address+static_cast<std::uint32_t>(i);
            }
        }
        return result;
    }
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
        result.handlers[i]=image.find(signatures::handlers[i]);
        if(!result.handlers[i]) return false;
        for(std::size_t j=0; j<i; ++j) if(result.handlers[j]==result.handlers[i]) return false;
    }
    for(const auto& guard : signatures::guards)
        if(!image.code(result.handlers[guard.handler]+guard.offset,guard.bytes)) return false;
    const auto player=image.find(signatures::player), xp=image.find(signatures::xp);
    const auto windows=image.find(signatures::windows), farm=image.find(signatures::farm), items=image.find(signatures::items);
    if(!player || !xp || !windows || !farm || !items) return false;
    result.player=image.value(player+1);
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
    if(image.value(player+17)!=result.player || image.value(xp+17)!=result.experience+4 ||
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
    result.notification=image.find(signatures::notification);
    result.centerText=image.find(signatures::centerText);
    result.floatingText=image.find(signatures::floatingText);
    if(!result.notification || !result.centerText || !result.floatingText ||
       !image.code(result.handlers[2]+0x406,"51 68 00 06 00 00 50 6A 00 56 B9 ?? ?? ?? ?? E8 ?? ?? ?? ??") ||
       !image.code(money+0x47c,"51 68 00 06 00 00 50 6A 00 56 B9 ?? ?? ?? ?? E8 ?? ?? ?? ??") ||
       image.call(result.handlers[2]+0x415)!=result.notification || image.call(money+0x48b)!=result.notification ||
       !image.code(result.notification+0x29c,"8B 75 08 F6 C3 01 74 0A 51 FF 75 10 56 E8 ?? ?? ?? ??") ||
       image.call(result.notification+0x2a9)!=result.floatingText ||
       !image.code(result.floatingText+0x145,"C2 0C 00") ||
       !image.code(result.notification+0x46d,"51 6A 01") ||
       image.call(result.notification+0x479)!=result.centerText || image.call(result.notification+0x483)!=result.centerText ||
       !image.code(result.notification+0x530,"C2 14 00") || !image.code(result.centerText+0x25a,"C2 10 00")) return false;
    result.receiptNotificationReturn=result.handlers[2]+0x41a;
    result.moneyNotificationReturn=money+0x490;
    if(const auto update=image.find(signatures::randomOptionUpdate);
       update && image.code(update+0x5e,"B9 ?? ?? ?? ?? 8D 44 24 10 89 56 08 50 FF 75 08 E8 ?? ?? ?? ??") &&
       image.value(update+0x5f)==result.objects && image.call(update+0x6e)==result.lookup &&
       image.code(update+0x91,signatures::randomOptionWrite) && image.code(update+0xe6,"C2 08 00"))
        result.randomOptionUpdate=update;
    const auto giftUpdate=image.find(signatures::onlineGiftUpdate);
    const auto giftType=image.find(signatures::onlineGiftWorldType);
    if(giftUpdate && giftType) {
        const auto setter=image.call(giftUpdate+0x16);
        const auto world=image.value(giftUpdate+2),vtable=image.value(giftType+8);
        if(setter && image.code(setter+0x32,signatures::onlineGiftState) && image.data(world,4) &&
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
    const auto boards=image.find(signatures::shopBoards),time=image.find(signatures::shopBoardTime);
    const auto vendor=image.find(signatures::shopWindow),opened=image.find(signatures::shopOpen);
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
               close && image.code(close+0x17b,signatures::shopCloseBoard) && image.code(close+0x2b2,"C2 08 00"))
                result.shops.closeHandler=close;
        }
    }
    const auto tradeCtor=image.find(signatures::tradeConstructor);
    const auto tradeResponse=image.find(signatures::tradeResponse);
    const auto tradeNotify=image.find(signatures::tradeNotify);
    const auto jobList=image.find("83 FE 05 74 20 83 FE 0E 74 1B 83 FE 0F 74 16 8B 8F 90 10 00 00 8D 04 F6 8D 04 C5 ?? ?? ?? ?? 50 E8 ?? ?? ?? ??");
    if(tradeCtor && tradeResponse && tradeNotify && jobList && image.find(signatures::tradePrice)) {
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
           image.code(init+0x16,"68 55 02 10 88 B9 ?? ?? ?? ?? E8 ?? ?? ?? ??") &&
           image.code(findWhisper,"55 8B EC 6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00 50 83 EC 08") &&
           image.code(createWhisper,"53 8B DC 83 EC 08 83 E4 F8"))
            result.trade={vtable,manager,open,tradeNotify,findWhisper,createWhisper,jobs,receive};
        if(result.trade.vtable) if(const auto at=image.find(signatures::tradeTooltip);at && image.value(at+1)==manager) {
            const auto tooltip=image.call(at+20),create=image.call(tooltip+0x8f),build=image.call(tooltip+0xaa),destroy=image.call(tooltip+0x2e9);
            if(image.code(tooltip,"53 8B DC 83 EC 08 83 E4 F8 83 C4 04 55") &&
               image.code(tooltip+0x84,"68 ?? ?? ?? ?? 8D 8D 70 FF FF FF E8 ?? ?? ?? ?? FF 73 10 8B 4D EC 8D 85 70 FF FF FF 50 57 56 C7 45 FC 00 00 00 00 E8 ?? ?? ?? ??") &&
               image.code(create,"55 8B EC 6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00") &&
               image.code(destroy,"55 8B EC 6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00") &&
               image.code(create+0x8d,"8D 4E 18 C7 45 FC 01 00 00 00 E8 ?? ?? ?? ?? 8D 4E 2C C6 45 FC 02 E8 ?? ?? ?? ?? 8D 4E 40") &&
               image.code(destroy+0x25,"8D 4E 54 E8 ?? ?? ?? ?? 8D 4E 40 E8 ?? ?? ?? ?? 8D 4E 2C E8 ?? ?? ?? ?? 8D 4E 18") &&
               image.code(build,"53 8B DC 83 EC 08 83 E4 F8 83 C4 04 55") &&
               image.code(build+0x47,"81 7B 14 FB 01 00 00 8B 43 0C 8B 73 08 8B 7B 10")) {
                result.trade.tooltipBuild=build;result.trade.richCreate=create;result.trade.richDestroy=destroy;
            }
        }
    }
    const auto appearance=image.find(signatures::appearanceUpdate);
    const auto builder=appearance ? image.call(appearance+0x23) : 0;
    if(builder && image.code(builder,"53 8B DC 83 EC 08 83 E4 F8 83 C4 04 55") &&
       image.code(builder+0x1b1,"39 3D ?? ?? ?? ?? 74 29 80 7B 18 00") &&
       image.data(image.value(builder+0x1b3),4) &&
       image.value(builder+0x1b3)==image.value(builder+0x33b) &&
       image.code(builder+0x1e2,"8B 87 24 0A 00 00 85 C0") &&
       image.code(builder+0x37a,"8B 84 87 7C 12 00 00")) {
        const auto mapper=image.call(builder+0x370);
        bool valid=mapper && image.code(mapper,"55 8B EC 8B 45 08 83 C0 F8 83 F8 17 77 65 0F B6 80 ?? ?? ?? ?? FF 24 85");
        const auto indices=valid ? image.value(mapper+17):0,targets=valid ? image.value(mapper+24):0;
        constexpr std::array<std::uint32_t,7> expected={4,5,10,0,1,2,3};
        for(std::size_t slot=0;valid && slot<AppearanceParts.size();++slot) {
            const auto index=image.value(indices+AppearanceParts[slot]-8)&0xff;
            const auto branch=index<11 ? image.value(targets+index*4):0;
            valid=expected[slot]==0 ? image.code(branch,"33 C0 5D C2 04 00"):
                image.code(branch,"B8 ?? ?? ?? ?? 5D C2 04 00") && image.value(branch+1)==expected[slot];
        }
        if(valid) {result.appearanceBuild=builder;result.appearanceActive=image.value(builder+0x1b3);}
    }
    const auto modelCreate=image.find(signatures::appearanceModelCreate),modelDraw=image.find(signatures::appearanceModelDraw);
    if(result.appearanceBuild && modelCreate && modelDraw) {
        ClientLayout::AppearancePreview p;
        p.create=image.call(modelCreate+0x41);p.motion=image.call(modelCreate+0x57);
        p.models=image.value(modelCreate+0x23);p.device=image.value(modelCreate+0x3d);
        p.render=image.call(modelDraw+0x58);p.initialize=image.call(modelDraw+0x12);p.manager=image.value(modelDraw+0x32);
        p.matrices=image.value(p.render+0x8dc);p.camera=image.value(modelDraw+0x3f);
        bool valid=image.value(modelCreate+0x1e)==result.player && image.value(modelCreate+0x69)==result.player &&
            image.call(modelCreate+0x84)==result.appearanceBuild && image.value(modelCreate+0x4d)==p.models &&
            image.value(modelDraw+0x28)==result.player && image.data(p.device,4) && image.data(p.models,0x100) && image.data(p.manager,0x700) &&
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
    if(const auto rebuild=image.find(signatures::chatRebuild);rebuild) {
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
    }
    output=result;
    return true;
}
}
