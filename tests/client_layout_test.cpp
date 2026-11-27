#include "sources/source_core.hpp"
#include "sources/client_signatures.hpp"
#include <windows.h>
#include <cassert>
#include <cstring>
#include <fstream>
#include <iostream>
#include <vector>

using namespace ftools::source;
namespace {
struct ImageMemory final : Memory {
    std::uint32_t base=0x400000;
    std::vector<std::byte> image=std::vector<std::byte>(0x14000);
    std::uint32_t unreadable=0;
    bool read(std::uint32_t address,std::span<std::byte> output) const noexcept override {
        if(address<base || std::uint64_t(address-base)+output.size()>image.size() ||
           (unreadable && address<=unreadable && std::uint64_t(address)+output.size()>unreadable)) return false;
        std::memcpy(output.data(),image.data()+address-base,output.size());return true;
    }
    template<class T> void put(std::uint32_t address,const T& value) {
        assert(address>=base && std::uint64_t(address-base)+sizeof value<=image.size());
        std::memcpy(image.data()+address-base,&value,sizeof value);
    }
    void pattern(std::uint32_t address,std::string_view text) {
        while(!text.empty()) {
            const auto end=text.find(' ');const auto token=text.substr(0,end);
            const auto value=token=="??" ? 0 : std::stoul(std::string(token),nullptr,16);
            put(address++,static_cast<std::uint8_t>(value));
            if(end==std::string_view::npos) break;
            text.remove_prefix(end+1);
        }
    }
    void call(std::uint32_t at,std::uint32_t target) {
        put(at,std::uint8_t{0xe8});put(at+1,static_cast<std::int32_t>(std::int64_t(target)-at-5));
    }
};
struct Fixture {
    ImageMemory memory;
    ClientLayout expected;
    std::uint32_t playerAnchor,xpAnchor,windowsAnchor,farmAnchor,itemsAnchor;
    // Shift every code/data anchor independently of the load base.
    Fixture(std::uint32_t base=0x400000,std::uint32_t shift=0) {
        memory.base=base;
        IMAGE_DOS_HEADER dos{};dos.e_magic=IMAGE_DOS_SIGNATURE;dos.e_lfanew=0x80;memory.put(base,dos);
        IMAGE_NT_HEADERS32 nt{};nt.Signature=IMAGE_NT_SIGNATURE;nt.FileHeader.Machine=IMAGE_FILE_MACHINE_I386;
        nt.FileHeader.NumberOfSections=3;nt.FileHeader.SizeOfOptionalHeader=sizeof(IMAGE_OPTIONAL_HEADER32);
        nt.OptionalHeader.Magic=IMAGE_NT_OPTIONAL_HDR32_MAGIC;nt.OptionalHeader.SizeOfImage=memory.image.size();
        nt.OptionalHeader.ImageBase=0x400000;memory.put(base+0x80,nt);
        IMAGE_SECTION_HEADER section{};section.VirtualAddress=0x1000;section.Misc.VirtualSize=0x5000;
        section.Characteristics=IMAGE_SCN_MEM_READ|IMAGE_SCN_MEM_EXECUTE;memory.put(base+0x178,section);
        section.VirtualAddress=0x6000;section.Misc.VirtualSize=0x1000;section.Characteristics=IMAGE_SCN_MEM_READ;
        memory.put(base+0x1a0,section);
        section.VirtualAddress=0x7000;section.Misc.VirtualSize=0xd000;section.Characteristics=IMAGE_SCN_MEM_READ|IMAGE_SCN_MEM_WRITE;
        memory.put(base+0x1c8,section);
        expected.base=base;expected.size=memory.image.size();
        for(std::size_t i=0;i<8;++i) {
            expected.handlers[i]=base+0x1100+static_cast<std::uint32_t>(i)*0x300+shift;
            memory.pattern(expected.handlers[i],signatures::handlers[i]);
        }
        for(const auto& guard : signatures::guards) memory.pattern(expected.handlers[guard.handler]+guard.offset,guard.bytes);
        expected.lookup=base+0x3000+shift;memory.pattern(expected.lookup,signatures::lookup);
        expected.player=base+0x7100+shift;expected.experience=base+0x8000+shift;
        expected.windows=base+0x7200+shift;expected.farmVtable=base+0x6100+shift;
        expected.items=base+0xa000+shift;expected.itemCount=base+0xa100+shift;expected.objects=base+0xa200+shift;
        playerAnchor=base+0x3200+shift;xpAnchor=base+0x3300+shift;windowsAnchor=base+0x3400+shift;
        farmAnchor=base+0x3507+shift;itemsAnchor=base+0x3600+shift;
        memory.pattern(playerAnchor,signatures::player);memory.put(playerAnchor+1,expected.player);memory.put(playerAnchor+17,expected.player);
        memory.pattern(xpAnchor,signatures::xp);memory.put(xpAnchor+11,expected.experience);memory.put(xpAnchor+17,expected.experience+4);
        memory.pattern(windowsAnchor,signatures::windows);memory.put(windowsAnchor+2,expected.windows+4);memory.put(windowsAnchor+14,expected.windows);
        memory.pattern(farmAnchor-7,"83 3D ?? ?? ?? ?? 00");memory.put(farmAnchor-5,expected.player);
        memory.pattern(farmAnchor,signatures::farm);memory.put(farmAnchor+2,expected.farmVtable);
        memory.pattern(itemsAnchor,signatures::items);memory.put(itemsAnchor+7,expected.itemCount);memory.put(itemsAnchor+30,expected.items);
        memory.pattern(expected.handlers[2]+0x74,"8B 35 ?? ?? ?? ?? 81 C6 64 06 00 00");memory.put(expected.handlers[2]+0x76,expected.player);
        memory.call(expected.handlers[2]+0x49,expected.handlers[3]);
        memory.pattern(expected.handlers[4]+0x5f,"B9 ?? ?? ?? ?? 8D 45 EC 50 FF 75 08 E8 ?? ?? ?? ??");
        memory.put(expected.handlers[4]+0x60,expected.objects);memory.call(expected.handlers[4]+0x6b,expected.lookup);
        memory.pattern(expected.handlers[5]+0x4d,"B9 ?? ?? ?? ?? E8 ?? ?? ?? ??");
        memory.put(expected.handlers[5]+0x4e,expected.objects);memory.call(expected.handlers[5]+0x52,expected.lookup);
        memory.pattern(expected.handlers[6]+0x5c,"B9 ?? ?? ?? ?? E8 ?? ?? ?? ??");
        memory.put(expected.handlers[6]+0x5d,expected.objects);memory.call(expected.handlers[6]+0x61,expected.lookup);
        memory.put(expected.farmVtable,expected.handlers[0]);
        expected.notification=base+0x3800+shift;expected.centerText=base+0x4000+shift;expected.floatingText=base+0x4400+shift;
        expected.receiptNotificationReturn=expected.handlers[2]+0x41a;
        expected.moneyNotificationReturn=expected.handlers[4]+0x490;
        memory.pattern(expected.notification,signatures::notification);memory.pattern(expected.centerText,signatures::centerText);
        for(auto at:{expected.handlers[2]+0x406,expected.handlers[4]+0x47c}) {
            memory.pattern(at,"51 68 00 06 00 00 50 6A 00 56 B9 ?? ?? ?? ?? E8 ?? ?? ?? ??");
            memory.call(at+15,expected.notification);
        }
        memory.pattern(expected.floatingText,signatures::floatingText);
        memory.pattern(expected.floatingText+0x145,"C2 0C 00");
        memory.pattern(expected.notification+0x29c,"8B 75 08 F6 C3 01 74 0A 51 FF 75 10 56 E8 ?? ?? ?? ??");
        memory.call(expected.notification+0x2a9,expected.floatingText);
        memory.pattern(expected.notification+0x46d,"51 6A 01");
        memory.call(expected.notification+0x479,expected.centerText);memory.call(expected.notification+0x483,expected.centerText);
        memory.pattern(expected.notification+0x530,"C2 14 00");memory.pattern(expected.centerText+0x25a,"C2 10 00");
    }
    void reject() {
        ClientLayout actual=expected;
        assert(!discoverClientLayout(memory,memory.base,actual));assert(actual==expected);
    }
    void accept() {
        ClientLayout actual;assert(discoverClientLayout(memory,memory.base,actual));assert(actual==expected);
    }
};
void discovery() {
    Fixture{}.accept();Fixture{0x17000000,0x90}.accept();
    for(auto base:{0x400000u,0x17000000u}) for(auto shift:{0u,0x20u}) {
        Fixture f{base,shift};const auto code=base+shift;
        const auto ctor=code+0x4800,notify=code+0x4900,response=code+0x4b00,receive=code+0x4b80;
        const auto init=code+0x4c00,open=code+0x4c40,find=code+0x4c80,create=code+0x4cc0,list=code+0x4d00;
        f.expected.trade={base+0x6500,base+0xb000,open,notify,find,create,base+0xc000,receive};
        const auto& t=f.expected.trade;
        f.memory.pattern(ctor,signatures::tradeConstructor);f.memory.put(ctor+17,t.vtable);
        f.memory.pattern(response,signatures::tradeResponse);f.memory.put(response+12,t.manager);
        f.memory.call(response+16,open);f.memory.call(response+30,receive);
        f.memory.pattern(notify,signatures::tradeNotify);
        f.memory.call(notify+0xeb,find);f.memory.call(notify+0x117,create);
        f.memory.put(notify+0xe4,t.manager);f.memory.put(notify+0x110,t.manager);
        f.memory.put(t.vtable+0x30,init);f.memory.put(t.vtable+0xa4,notify);
        f.memory.pattern(open,"53 8B DC 83 EC 08 83 E4 F8 83 C4 04 55");
        f.memory.pattern(receive,"55 8B EC 6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00 50 81 EC C0 00 00 00");
        f.memory.pattern(receive+0x2e,"8B C1 89 85 68 FF FF FF 8B 75 08 E8 ?? ?? ?? ??");
        f.memory.pattern(init+0x16,"68 55 02 10 88 B9 ?? ?? ?? ?? E8 ?? ?? ?? ??");
        f.memory.pattern(find,"55 8B EC 6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00 50 83 EC 08");
        f.memory.pattern(create,"53 8B DC 83 EC 08 83 E4 F8");
        f.memory.pattern(list,"83 FE 05 74 20 83 FE 0E 74 1B 83 FE 0F 74 16 8B 8F 90 10 00 00 8D 04 F6 8D 04 C5 ?? ?? ?? ?? 50 E8 ?? ?? ?? ??");
        f.memory.put(list+27,t.jobs);f.memory.pattern(code+0x4d40,signatures::tradePrice);f.accept();
        const auto tooltipSite=code+0x4d80,wrapper=code+0x4e00,richCreate=code+0x5200,tooltipBuild=code+0x5400,richDestroy=code+0x5500;
        f.memory.pattern(tooltipSite,signatures::tradeTooltip);f.memory.put(tooltipSite+1,t.manager);f.memory.call(tooltipSite+20,wrapper);
        f.memory.pattern(wrapper,"53 8B DC 83 EC 08 83 E4 F8 83 C4 04 55");
        f.memory.pattern(wrapper+0x84,"68 ?? ?? ?? ?? 8D 8D 70 FF FF FF E8 ?? ?? ?? ?? FF 73 10 8B 4D EC 8D 85 70 FF FF FF 50 57 56 C7 45 FC 00 00 00 00 E8 ?? ?? ?? ??");
        f.memory.call(wrapper+0x8f,richCreate);f.memory.call(wrapper+0xaa,tooltipBuild);f.memory.call(wrapper+0x2e9,richDestroy);
        f.memory.pattern(richCreate,"55 8B EC 6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00");
        f.memory.pattern(richDestroy,"55 8B EC 6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00");
        f.memory.pattern(richCreate+0x8d,"8D 4E 18 C7 45 FC 01 00 00 00 E8 ?? ?? ?? ?? 8D 4E 2C C6 45 FC 02 E8 ?? ?? ?? ?? 8D 4E 40");
        f.memory.pattern(richDestroy+0x25,"8D 4E 54 E8 ?? ?? ?? ?? 8D 4E 40 E8 ?? ?? ?? ?? 8D 4E 2C E8 ?? ?? ?? ?? 8D 4E 18");
        f.memory.pattern(tooltipBuild,"53 8B DC 83 EC 08 83 E4 F8 83 C4 04 55");
        f.memory.pattern(tooltipBuild+0x47,"81 7B 14 FB 01 00 00 8B 43 0C 8B 73 08 8B 7B 10");
        f.expected.trade.tooltipBuild=tooltipBuild;f.expected.trade.richCreate=richCreate;f.expected.trade.richDestroy=richDestroy;f.accept();
        f.memory.put(richCreate,std::uint8_t{0xe9});f.expected.trade.tooltipBuild=f.expected.trade.richCreate=f.expected.trade.richDestroy=0;f.accept();
        f.memory.put(richCreate,std::uint8_t{0x55});f.expected.trade.tooltipBuild=tooltipBuild;f.expected.trade.richCreate=richCreate;f.expected.trade.richDestroy=richDestroy;f.accept();
        const auto saved=t;
        f.memory.put(notify+0xe4,t.manager+4);f.expected.trade={};f.accept();
        f.expected.trade=saved;f.memory.put(notify+0xe4,t.manager);
        f.memory.put(receive,std::uint8_t{0xe9});f.expected.trade={};f.accept();
    }
    for(auto base:{0x400000u,0x17000000u}) {
        Fixture f{base};
        const auto boards=base+0x4800,time=base+0x4850,vendor=base+0x48a0,opened=base+0x4900;
        const auto text=base+0x4950,textFrame=base+0x49a0,fontCall=textFrame+0xce,fontFrame=base+0x4b00;
        const auto flush=fontFrame+0x4b8,draw=fontFrame+0x5a2;
        const auto title=base+0x5300,close=base+0x5400;
        f.expected.shops={base+0xa300,base+0x6200,base+0xa400,text+38,fontCall+42,{flush+22,draw+27}};
        f.memory.pattern(boards,signatures::shopBoards);f.memory.put(boards+1,f.expected.shops.boards+4);
        f.memory.put(boards+32,f.expected.shops.boards);
        f.memory.pattern(time,signatures::shopBoardTime);
        f.memory.pattern(title,signatures::shopTitle);
        f.memory.pattern(vendor,signatures::shopWindow);f.memory.put(vendor+25,f.expected.shops.vendorVtable);
        f.memory.put(f.expected.shops.vendorVtable,f.expected.handlers[0]);
        f.memory.pattern(opened,signatures::shopOpen);f.memory.put(opened+1,f.expected.shops.activePlayer);
        f.memory.pattern(text,signatures::shopText);f.memory.call(text+33,textFrame);f.memory.put(text+45,f.expected.shops.boards+4);
        f.memory.pattern(textFrame,signatures::shopTextFrame);
        f.memory.pattern(textFrame+0x46,signatures::shopTextArgument);
        f.memory.pattern(fontCall,signatures::shopFontCall);f.memory.call(fontCall+37,fontFrame);
        f.memory.pattern(fontFrame,signatures::shopFontFrame);
        f.memory.pattern(fontFrame+0x1c,signatures::shopFontStack);
        f.expected.shops.fontHandler=f.expected.handlers[0];
        f.memory.put(fontFrame+6,f.expected.shops.fontHandler);
        f.memory.pattern(flush,signatures::shopGlyphFlush);
        f.memory.pattern(draw,signatures::shopGlyphDraw);
        f.memory.pattern(close,signatures::shopCloseHandler);
        f.memory.pattern(close+0x17b,signatures::shopCloseBoard);
        f.memory.pattern(close+0x2b2,"C2 08 00");
        f.expected.shops.closeHandler=close;
        f.accept();
        f.memory.put(close+0x17b,std::uint8_t{0x90});
        f.expected.shops.closeHandler=0;f.accept();
        f.memory.pattern(close+0x17b,signatures::shopCloseBoard);
        f.expected.shops.closeHandler=close;
        f.memory.put(fontFrame+6,f.expected.player);
        f.expected.shops.fontHandler=0;f.accept();
        f.expected.shops.fontHandler=f.expected.handlers[0];
        f.memory.put(fontFrame+6,f.expected.shops.fontHandler);
        f.memory.put(textFrame+0x51,std::uint8_t{0xc4});
        const auto shops=f.expected.shops;f.expected.shops={};f.accept();
        f.memory.pattern(textFrame+0x46,signatures::shopTextArgument);f.expected.shops=shops;
        f.memory.put(text+45,f.expected.shops.boards+8);f.expected.shops={};f.accept();
    }
    // Optional camera discovery must not disable otherwise supported statistics.
    for(auto base:{0x400000u,0x17000000u})for(auto shift:{0u,0x30u}) {
        Fixture f{base};f.memory.image.resize(0x18000);f.expected.size=0x18000;
        f.memory.put(base+0x80+offsetof(IMAGE_NT_HEADERS32,FileHeader)+offsetof(IMAGE_FILE_HEADER,NumberOfSections),std::uint16_t{4});
        f.memory.put(base+0x80+offsetof(IMAGE_NT_HEADERS32,OptionalHeader)+offsetof(IMAGE_OPTIONAL_HEADER32,SizeOfImage),std::uint32_t{0x18000});
        IMAGE_SECTION_HEADER section{};section.VirtualAddress=0x14000;section.Misc.VirtualSize=0x4000;
        section.Characteristics=IMAGE_SCN_MEM_READ|IMAGE_SCN_MEM_EXECUTE;f.memory.put(base+0x1f0,section);
        const auto code=base+shift,frame=code+0x14000,update=code+0x14100,render=code+0x14700;
        const auto setup=code+0x14900,objects=code+0x14c00,ground=code+0x15000,at=code+0x15c00;
        const auto actors=code+0x15e00;
        const auto object=base+0xb200+shift,projection=base+0xb400+shift;
        f.expected.camera={object,update,setup,projection,f.expected.player,f.expected.objects,objects,ground,actors};
        f.memory.pattern(actors,signatures::cameraPickActors);f.memory.pattern(actors+0xaa,"F3 0F 5E 0E");
        f.memory.pattern(actors+0xd1,"F3 0F 5E 4E 14");f.memory.pattern(actors+0x2ea,"C2 30 00");
        f.memory.pattern(frame,signatures::cameraFrame);f.memory.put(frame+9,object);f.memory.put(frame+31,object);
        f.memory.call(frame+19,update);f.memory.call(frame+41,render);f.memory.put(frame+26,f.expected.objects);
        f.memory.pattern(update,signatures::cameraUpdate);f.memory.put(update+27,f.expected.player);
        f.memory.pattern(update+0x518,"8B 8C 24 9C 00 00 00 5F 5E 33 CC E8 ?? ?? ?? ?? 8B E5 5D C2 08 00");
        f.memory.pattern(render,"55 8B EC 83 EC 2C");f.memory.pattern(render+0x12c,"8D 7B 10 57 FF 15 ?? ?? ?? ??");
        f.memory.pattern(setup,signatures::cameraProjection);
        f.memory.pattern(setup+0x146,"83 EC 10 C7 44 24 0C 00 00 00 44 C7 44 24 08 48 E1 FA 3E F3 0F 11 54 24 04 F3 0F 11 1C 24 68 ?? ?? ?? ?? FF 15 ?? ?? ?? ??");
        f.memory.put(setup+0x165,projection);f.memory.put(setup+0x174,projection);
        f.memory.pattern(setup+0x17d,"FF 90 B0 00 00 00");f.memory.pattern(setup+0x192,"C2 04 00");
        f.memory.pattern(objects,signatures::cameraPickObjects);f.memory.pattern(ground,signatures::cameraPickGround);
        for(auto [offset,value]:std::array<std::pair<unsigned,std::uint32_t>,2>{{{0xb0,projection},{0xdb,projection+20}}}) {
            f.memory.pattern(objects+offset,"F3 0F 5E 0D ?? ?? ?? ??");f.memory.put(objects+offset+4,value);
        }
        f.memory.pattern(objects+0x38d,"C2 34 00");
        f.memory.pattern(ground+0xe9,"F3 0F 5E 0D ?? ?? ?? ??");f.memory.put(ground+0xed,projection);
        f.memory.pattern(ground+0x113,"F3 0F 5E 0D ?? ?? ?? ??");f.memory.put(ground+0x117,projection+20);
        f.memory.pattern(ground+0xa85,"C2 2C 00");
        f.memory.pattern(at,signatures::worldSnapshot);f.memory.put(at+3,object+16);f.memory.put(at+71,projection);
        f.expected.worldProjection=base+0xb000;f.expected.worldView=base+0xb040;f.expected.worldViewport=base+0xb0c0;
        f.memory.put(at+14,f.expected.worldViewport);f.memory.put(at+21,f.expected.worldView);
        for(unsigned row=1;row<4;++row)f.memory.put(at+21+15+(row-1)*14,f.expected.worldView+row*16);
        for(unsigned row=0;row<4;++row)f.memory.put(at+78+row*14,f.expected.worldProjection+row*16);
        f.memory.put(at-15,object);f.memory.call(at-5,render);f.accept();
        for(auto bad:{frame,update,render,setup,objects,ground,actors,actors+0xaa,objects+0x38d,ground+0x117,update+0x518,setup+0x165,at+3,at-15}) {
            auto broken=f;broken.memory.put(bad,std::uint8_t{0xff});broken.expected.camera={};broken.accept();
        }
        auto ambiguous=f;ambiguous.memory.pattern(code+0x16400,signatures::cameraFrame);ambiguous.expected.camera={};ambiguous.accept();
    }
    for(auto base:{0x400000u,0x17000000u}) {
        Fixture f{base};const auto at=base+0x4800;
        f.memory.pattern(at,signatures::worldSnapshot);
        f.expected.worldProjection=base+0xb000;f.expected.worldView=base+0xb040;f.expected.worldViewport=base+0xb0c0;
        f.memory.put(at+14,f.expected.worldViewport);f.memory.put(at+21,f.expected.worldView);
        for(unsigned row=1;row<4;++row)f.memory.put(at+21+15+(row-1)*14,f.expected.worldView+row*16);
        for(unsigned row=0;row<4;++row)f.memory.put(at+78+row*14,f.expected.worldProjection+row*16);
        f.accept();f.memory.put(at+92,f.expected.worldProjection+17);
        f.expected.worldView=f.expected.worldProjection=f.expected.worldViewport=0;f.accept();
    }
    for(auto base:{0x400000u,0x17000000u}) {
        Fixture f{base};
        const auto at=base+0x4800;
        f.memory.pattern(at,signatures::randomOptionUpdate);
        f.memory.pattern(at+0x5e,"B9 ?? ?? ?? ?? 8D 44 24 10 89 56 08 50 FF 75 08 E8 ?? ?? ?? ??");
        f.memory.put(at+0x5f,f.expected.objects);
        f.memory.call(at+0x6e,f.expected.lookup);
        f.memory.pattern(at+0x91,signatures::randomOptionWrite);
        f.memory.pattern(at+0xe6,"C2 08 00");
        f.expected.randomOptionUpdate=at;
        f.accept();
        f.memory.call(at+0x6e,f.expected.lookup+1);
        f.expected.randomOptionUpdate=0;
        f.accept();
    }
    for(auto base:{0x400000u,0x17000000u}) {
        Fixture f{base};
        const auto update=base+0x4800,setter=base+0x4900,constructor=base+0x4a00;
        f.memory.pattern(update,signatures::onlineGiftUpdate);
        f.memory.pattern(setter+0x32,signatures::onlineGiftState);
        f.memory.pattern(constructor,signatures::onlineGiftWorldType);
        f.expected.onlineGiftWorld=base+0xa300;f.expected.onlineGiftWorldVtable=base+0x6200;
        f.memory.put(update+2,f.expected.onlineGiftWorld);
        f.memory.call(update+0x16,setter);
        f.memory.put(constructor+8,f.expected.onlineGiftWorldVtable);
        f.memory.put(f.expected.onlineGiftWorldVtable,f.expected.handlers[0]);
        f.accept();
        f.memory.call(update+0x16,setter+1);
        f.expected.onlineGiftWorld=f.expected.onlineGiftWorldVtable=0;
        f.accept();
    }
    for(auto base:{0x400000u,0x17000000u}) {
        Fixture f{base};const auto update=base+0x4800,builder=base+0x4900,mapper=base+0x4d00;
        f.memory.pattern(update,signatures::appearanceUpdate);f.memory.call(update+0x23,builder);
        f.memory.pattern(builder,"53 8B DC 83 EC 08 83 E4 F8 83 C4 04 55");
        f.memory.pattern(builder+0x1b1,"39 3D ?? ?? ?? ?? 74 29 80 7B 18 00");f.memory.put(builder+0x1b3,f.expected.player);f.memory.put(builder+0x33b,f.expected.player);
        f.memory.pattern(builder+0x1e2,"8B 87 24 0A 00 00 85 C0");
        f.memory.pattern(builder+0x37a,"8B 84 87 7C 12 00 00");f.memory.call(builder+0x370,mapper);
        f.memory.pattern(mapper,"55 8B EC 8B 45 08 83 C0 F8 83 F8 17 77 65 0F B6 80 ?? ?? ?? ?? FF 24 85");
        f.memory.put(mapper+17,mapper+0x200);f.memory.put(mapper+24,mapper+0x240);
        constexpr std::array<std::uint32_t,7> slots={8,12,31,26,27,28,29},values={4,5,10,0,1,2,3};
        for(unsigned i=0;i<7;++i) {
            f.memory.put(mapper+0x200+slots[i]-8,static_cast<std::uint8_t>(i));f.memory.put(mapper+0x240+i*4,mapper+0x100+i*16);
            if(values[i]) {f.memory.pattern(mapper+0x100+i*16,"B8 ?? ?? ?? ?? 5D C2 04 00");f.memory.put(mapper+0x101+i*16,values[i]);}
            else f.memory.pattern(mapper+0x100+i*16,"33 C0 5D C2 04 00");
        }
        f.expected.appearanceBuild=builder;f.expected.appearanceActive=f.expected.player;f.accept();
        const auto ctor=base+0x4680,draw=base+0x4780,renderer=base+0x5000;
        ClientLayout::AppearancePreview preview{base+0x4580,base+0x45a0,renderer,base+0x45c0,base+0xb100,base+0xb500,base+0xb010,base+0xb600,base+0x6400};
        f.memory.pattern(ctor,signatures::appearanceModelCreate);f.memory.put(ctor+0x1e,f.expected.player);f.memory.put(ctor+0x23,preview.models);
        f.memory.put(ctor+0x3d,preview.device);f.memory.call(ctor+0x41,preview.create);f.memory.put(ctor+0x4d,preview.models);
        f.memory.call(ctor+0x57,preview.motion);f.memory.put(ctor+0x69,f.expected.player);f.memory.call(ctor+0x84,builder);
        f.memory.pattern(draw,signatures::appearanceModelDraw);f.memory.call(draw+0x12,preview.initialize);f.memory.put(draw+0x28,f.expected.player);
        f.memory.put(draw+0x32,preview.manager);f.memory.put(draw+0x3f,preview.camera);f.memory.call(draw+0x58,preview.render);
        f.memory.pattern(preview.create,"55 8B EC 83 E4 F8 81 EC 1C 01 00 00");f.memory.pattern(preview.motion,"55 8B EC 81 EC 1C 01 00 00");
        f.memory.pattern(preview.initialize,"C7 01 00 00 00 00 8B C1 C7 41 04 00 00 00 00 C7 41 08 00 00 40 40");
        f.memory.pattern(preview.initialize+0x5c,"C7 41 34 00 00 80 40 C3");
        f.memory.pattern(renderer,"55 8B EC 83 E4 F0 81 EC 98 02 00 00");f.memory.pattern(renderer+0xdf6,"C2 18 00");
        for(unsigned i=0;i<8;++i) {f.memory.pattern(renderer+0x8d9+i*15,"0F 11 05 ?? ?? ?? ??");f.memory.put(renderer+0x8dc+i*15,preview.matrices+i*16);}
        f.expected.appearancePreview=preview;f.accept();
        f.memory.put(renderer+0xdf7,std::uint8_t{0x10});f.expected.appearancePreview={};f.accept();
        f.memory.put(mapper+0x101,std::uint32_t{9});f.expected.appearanceBuild=f.expected.appearanceActive=0;f.accept();
    }
    for(auto base:{0x400000u,0x17000000u}) {
        Fixture f{base};const auto rebuild=base+0x4800,append=base+0x4b00,edit=base+0x4c00,wrapper=base+0x4d00,parser=base+0x5000,manager=base+0xa600;
        f.memory.pattern(rebuild,signatures::chatRebuild);f.memory.put(rebuild+0x8b,manager+0x120);f.memory.put(rebuild+0xcb,manager+0x11c);
        f.memory.put(rebuild+0x1ed,manager+0x120);f.memory.put(f.expected.handlers[2]+0x411,manager);f.memory.put(f.expected.handlers[4]+0x487,manager);
        f.memory.pattern(f.expected.notification+0x206,"68 82 03 00 00");f.memory.call(f.expected.notification+0x44f,append);
        f.memory.pattern(append,"55 8B EC 83 E4 F8 83 EC 08 53 57 6A 71");f.memory.pattern(append+0x98,"C2 0C 00");f.memory.call(append+0x34,edit);
        f.memory.pattern(edit+0x11,"8B B3 68 07 00 00 8D BB 20 07 00 00");f.memory.call(edit+0x3b,parser);
        f.memory.pattern(rebuild+0x108,"8D 8F B0 1A 00 00");f.memory.call(rebuild+0x10e,wrapper);f.memory.pattern(rebuild+0x23d,"C3");
        f.memory.call(wrapper+0x2e,parser);f.memory.pattern(parser,"55 8B EC 6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00 50 83 EC 58");
        f.memory.pattern(parser+0x31,"8B 45 18 89 45 9C 8B 45 1C 89 45 C4 8B 45 20 89 45 C0");f.memory.pattern(parser+0x58b,"C2 24 00");
        f.expected.chat={parser,rebuild,manager,edit+0x40};f.accept();
        f.memory.put(parser+0x58c,std::uint8_t{0x20});f.expected.chat={};f.accept();
    }
    auto resources=Fixture{};resources.memory.image.resize(0x16000);
    resources.expected.size=0x16000;resources.memory.put(resources.memory.base+0x80+offsetof(IMAGE_NT_HEADERS32,OptionalHeader)+offsetof(IMAGE_OPTIONAL_HEADER32,SizeOfImage),std::uint32_t{0x16000});
    resources.memory.put(resources.memory.base+0x80+offsetof(IMAGE_NT_HEADERS32,FileHeader)+offsetof(IMAGE_FILE_HEADER,TimeDateStamp),std::uint32_t{123456});
    resources.memory.put(resources.memory.base+0x13700,std::uint32_t{0xdeadbeef});resources.accept();
    // Every missing/modified event anchor fails closed, without changing the output.
    for(unsigned i=0;i<8;++i) {Fixture f;f.memory.put(f.expected.handlers[i],std::uint8_t{0xe9});f.reject();}
    for(unsigned i=0;i<8;++i) {Fixture f;f.memory.pattern(f.memory.base+0x4800,signatures::handlers[i]);f.reject();}
    for(const auto& guard : signatures::guards) {Fixture f;f.memory.put(f.expected.handlers[guard.handler]+guard.offset,std::uint8_t{0});f.reject();}
    {Fixture f;f.memory.call(f.expected.handlers[2]+0x415,f.expected.notification+1);f.reject();}
    {Fixture f;f.memory.call(f.expected.handlers[4]+0x48b,f.expected.notification+1);f.reject();}
    {Fixture f;f.memory.call(f.expected.notification+0x479,f.expected.centerText+1);f.reject();}
    {Fixture f;f.memory.put(f.expected.centerText+0x25a,std::uint8_t{0xc3});f.reject();}
    {Fixture f;f.memory.pattern(f.memory.base+0x4800,signatures::notification);f.reject();}
    {Fixture f;f.memory.pattern(f.memory.base+0x4800,signatures::centerText);f.reject();}
    {Fixture f;f.memory.pattern(f.memory.base+0x4800,signatures::floatingText);f.reject();}
    {Fixture f;f.memory.put(f.expected.floatingText,std::uint8_t{0xe9});f.reject();}
    {Fixture f;f.memory.put(f.expected.floatingText+0x145,std::uint8_t{0xc3});f.reject();}
    {Fixture f;f.memory.call(f.expected.notification+0x2a9,f.expected.floatingText+1);f.reject();}
    {Fixture f;f.memory.put(f.expected.notification+0x2a0,std::uint8_t{0});f.reject();}
    {Fixture f;f.memory.put(f.playerAnchor+17,f.expected.player+4);f.reject();}
    {Fixture f;f.memory.put(f.xpAnchor+17,f.expected.experience+8);f.reject();}
    {Fixture f;f.memory.put(f.windowsAnchor+2,f.expected.windows+8);f.reject();}
    {Fixture f;f.memory.put(f.expected.handlers[2]+0x76,f.expected.player+4);f.reject();}
    {Fixture f;f.memory.call(f.expected.handlers[2]+0x49,f.expected.handlers[3]+1);f.reject();}
    {Fixture f;f.memory.call(f.expected.handlers[4]+0x6b,f.expected.lookup+1);f.reject();}
    {Fixture f;f.memory.put(f.expected.handlers[5]+0x4e,f.expected.objects+4);f.reject();}
    {Fixture f;f.memory.call(f.expected.handlers[6]+0x61,f.expected.lookup+1);f.reject();}
    {Fixture f;f.memory.put(f.expected.lookup+0x66,std::uint8_t{0x04});f.reject();}
    {Fixture f;f.memory.put(f.expected.farmVtable,f.expected.player);f.reject();}
    {Fixture f;f.memory.put(f.itemsAnchor+30,f.expected.handlers[0]);f.reject();}
    {Fixture f;f.memory.put(f.memory.base+0x178+offsetof(IMAGE_SECTION_HEADER,Characteristics),std::uint32_t{IMAGE_SCN_MEM_READ|IMAGE_SCN_MEM_EXECUTE|IMAGE_SCN_MEM_WRITE});f.reject();}
    {Fixture f;f.memory.put(f.memory.base+0x1a0+offsetof(IMAGE_SECTION_HEADER,VirtualAddress),std::uint32_t{0x2000});f.reject();}
    {Fixture f;f.memory.put(f.memory.base+0x80+offsetof(IMAGE_NT_HEADERS32,FileHeader)+offsetof(IMAGE_FILE_HEADER,Machine),std::uint16_t{IMAGE_FILE_MACHINE_AMD64});f.reject();}
    {Fixture f;f.memory.unreadable=f.memory.base+0x2000;f.reject();}
    {Fixture f;f.memory.image.resize(0x180);f.reject();}
}
// Explicit offline verification of a local executable. Never loads or executes it.
void file(const char* path) {
    std::ifstream stream(path,std::ios::binary|std::ios::ate);assert(stream);
    const auto length=stream.tellg();assert(length>0 && length<128*1024*1024);
    std::vector<std::byte> bytes(static_cast<std::size_t>(length));stream.seekg(0);stream.read(reinterpret_cast<char*>(bytes.data()),length);assert(stream);
    auto get=[&]<class T>(std::size_t offset,T& value){assert(offset+sizeof value<=bytes.size());std::memcpy(&value,bytes.data()+offset,sizeof value);};
    IMAGE_DOS_HEADER dos{};get(0,dos);assert(dos.e_magic==IMAGE_DOS_SIGNATURE && dos.e_lfanew>0);
    IMAGE_NT_HEADERS32 nt{};get(dos.e_lfanew,nt);assert(nt.Signature==IMAGE_NT_SIGNATURE && nt.OptionalHeader.SizeOfImage<=128*1024*1024);
    ImageMemory memory;memory.base=nt.OptionalHeader.ImageBase;memory.image.resize(nt.OptionalHeader.SizeOfImage);
    assert(nt.OptionalHeader.SizeOfHeaders<=bytes.size() && nt.OptionalHeader.SizeOfHeaders<=memory.image.size());
    std::memcpy(memory.image.data(),bytes.data(),nt.OptionalHeader.SizeOfHeaders);
    for(unsigned i=0;i<nt.FileHeader.NumberOfSections;++i) {
        IMAGE_SECTION_HEADER section{};get(dos.e_lfanew+24+nt.FileHeader.SizeOfOptionalHeader+i*sizeof section,section);
        assert(std::uint64_t(section.PointerToRawData)+section.SizeOfRawData<=bytes.size() && std::uint64_t(section.VirtualAddress)+section.SizeOfRawData<=memory.image.size());
        std::memcpy(memory.image.data()+section.VirtualAddress,bytes.data()+section.PointerToRawData,section.SizeOfRawData);
    }
    ClientLayout layout;assert(discoverClientLayout(memory,memory.base,layout));
    assert(layout.chat.parser && layout.chat.rebuild && layout.chat.manager);
    std::cout<<"Optional chat timestamps: bound\n";
    assert(layout.worldView && layout.worldProjection && layout.worldViewport);
    assert(layout.camera.update && layout.camera.setupProjection && layout.camera.pickObjects && layout.camera.pickGround && layout.camera.pickActors);
    std::cout<<"Optional alternative camera: update, projection and all three picking paths bound\n";
    std::cout<<"Local client layout verified: handlers="<<layout.handlers.size()<<", player=0x"<<std::hex<<layout.player<<", XP=0x"<<layout.experience<<", windows=0x"<<layout.windows<<", world view=0x"<<layout.worldView<<", random option update=0x"<<layout.randomOptionUpdate<<std::dec<<"\n";
    std::cout<<"Optional online gift HUD: "<<(layout.onlineGiftWorld ? "bound" : "unavailable")<<"\n";
    std::cout<<"Optional viewed shop signs: "<<(layout.shops.boards ? "bound" : "unavailable")<<"\n";
    std::cout<<"Optional character preview: "<<(layout.appearancePreview.render ? "bound" : "unavailable")<<"\n";
    std::cout<<"Optional appearance model builder: "<<(layout.appearanceBuild ? "bound" : "unavailable")<<"\n";
    std::cout<<"Optional trade search: "<<(layout.trade.vtable ? "bound" : "unavailable")<<"; full item tooltip: "<<(layout.trade.tooltipBuild ? "bound":"unavailable")<<"\n";
}
}
int main(int argc,char** argv) {
    discovery();if(argc==2)file(argv[1]);else assert(argc==1);
    std::cout<<"Client discovery: rebasing, moved code/data, resource changes, ambiguity, ABI and PE rejection passed\n";
}
