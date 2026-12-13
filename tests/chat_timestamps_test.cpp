#include "sources/chat_timestamps_native.hpp"
#include "settings.hpp"
#include "guild_chat.hpp"
#include <fstream>
#include <windows.h>
#include <cassert>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>
using namespace ftools;
using namespace ftools::source;
template<class T> std::uint32_t address(T* p){return static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(p));}
template<class T> void put(std::byte* p,unsigned offset,const T& value){std::memcpy(p+offset,&value,sizeof value);}
std::array<std::byte,0x1c00> window{};
std::array<std::byte,0x700> manager{};
std::array<std::uint32_t,501> messages{};
std::array<std::uint32_t,501> channels{};
std::vector<std::string> rendered;
std::vector<std::uint32_t> renderedColors;
std::uint32_t messageCount=0;
unsigned parserCalls=0,rebuilds=0;
unsigned textOffset=0x1ab0,scrollOffset=0x16cc;
std::uintptr_t parserCaller=0;
volatile unsigned deliveries=0;
bool checkArguments=true;
bool checkColor=true,expanded=false,copyFragments=false;
#ifdef _MSC_VER
#define NOINLINE __declspec(noinline)
#else
#define NOINLINE __attribute__((noinline))
#endif
NOINLINE int __stdcall parser(const char* value,std::uint32_t color,std::uint32_t unused,std::uint32_t font,
    void* object,void* colors,void* styles,void* languages,std::uint32_t flags) {
#ifdef _MSC_VER
    parserCaller=reinterpret_cast<std::uintptr_t>(_ReturnAddress());
#else
    parserCaller=reinterpret_cast<std::uintptr_t>(__builtin_return_address(0));
#endif
    if(checkColor)assert(color==0xffdd88ff);
    if(checkArguments){assert(unused==17 && font==3 && colors==reinterpret_cast<void*>(11) &&
        styles==reinterpret_cast<void*>(22) && languages==reinterpret_cast<void*>(33) && flags==2);}
    ++parserCalls;rendered.emplace_back(value ? value:"<null>");renderedColors.push_back(color);SetLastError(7731);return 91;
}
using Call=int (__stdcall*)(const char*,std::uint32_t,std::uint32_t,std::uint32_t,void*,void*,void*,void*,std::uint32_t);
Call volatile invoke=&parser;
NOINLINE int append(const char* value,void* object=window.data()+textOffset){const int result=invoke(value,0xffdd88ff,17,3,object,reinterpret_cast<void*>(11),reinterpret_cast<void*>(22),reinterpret_cast<void*>(33),2);deliveries=deliveries+1;return result;}
NOINLINE int replay(const char* value){return invoke(value,0xffdd88ff,17,3,window.data()+textOffset,reinterpret_cast<void*>(11),reinterpret_cast<void*>(22),reinterpret_cast<void*>(33),2);}
NOINLINE void __thiscall richMessage(void* self,const char* value,std::uint32_t color,std::uint32_t flags,void* links) {
    assert(self==window.data()+0x13b8 && color==0xffdd88ff && flags==2 && links==reinterpret_cast<void*>(44));
    // Expanded clients copy fragments around clickable links before parsing.
    if(copyFragments){const std::string copy(value);replay(copy.c_str());}
    else replay(value);
}
using RichCall=void (__thiscall*)(void*,const char*,std::uint32_t,std::uint32_t,void*);
RichCall volatile invokeRich=&richMessage;
NOINLINE void __thiscall rebuild(void* self){
    assert(self==window.data());++rebuilds;rendered.clear();renderedColors.clear();
    for(unsigned i=0;i<messageCount;++i) {
        const auto value=reinterpret_cast<const char*>(messages[i]);
        if(expanded)invokeRich(window.data()+0x13b8,value,0xffdd88ff,2,reinterpret_cast<void*>(44));
        else replay(value);
    }
    put(window.data(),scrollOffset,int{30}); // Native rebuild scrolls to the new bottom.
}
bool stamped(const std::string& value){return value.size()>=8 && value[0]=='[' && value[3]==':' && value[6]==']' && value[7]==' ';}
void receive(const char* message,std::uint32_t channel=1){
    SetLastError(2468);
    {ChatTimestampNotification scope(manager.data(),channel);assert(GetLastError()==2468);
     channels[messageCount]=channel;messages[messageCount++]=address(message);put(manager.data(),0x120,messageCount);
     put(manager.data(),expanded ? 0x154:0x148,messageCount);
     assert(append(message)==91);assert(GetLastError()==7731);
     append("\n");assert(rendered.back()=="\n");}
    assert(GetLastError()==7731);
}
int main(int argc,char** argv){
    assert(argc==2 || (argc==3 && std::strcmp(argv[2],"--expanded")==0));
    if(argc==3){expanded=true;textOffset=0x1ae0;scrollOffset=0x16f4;}assert(std::string(chatTimestamp(0,0).data())=="[00:00] ");
    assert(std::string(chatTimestamp(23,59).data())=="[23:59] ");assert(!chatTimestamp(24,0)[0]);
    append("Probe");rendered.clear();
    ClientLayout layout;layout.expandedWindows=argc==3;layout.chat={address(&parser),address(&rebuild),address(manager.data()),static_cast<std::uint32_t>(parserCaller)};
    assert(updateNativeChatDisplay({},true,true,0).guildColor==ChatTimestampStatus::Unsupported);
    layout.chat.channels=address(manager.data())+(expanded ? 0x150:0x144);
    put(manager.data(),expanded ? 0x150:0x144,address(channels.data()));
    if(expanded)layout.chat.richMessage=address(&richMessage);
    std::uint32_t one=1;std::array<std::uint32_t,2> registry={address(&one),1};one=address(window.data());layout.windows=address(registry.data());
    put(window.data(),0x30,std::uint32_t{0x382});put(manager.data(),0x11c,address(messages.data()));
    std::array<int,5> scroll={4,0,40,0,10};put(window.data(),scrollOffset,scroll);
    assert(updateNativeChatTimestamps(layout,false)==ChatTimestampStatus::Off);
    const char first[]="[Guild] Player: #cffff00hello";
    receive(first,GuildChatChannel);assert(rendered[0]==first);rendered.clear();
    assert(updateNativeChatTimestamps(layout,true)==ChatTimestampStatus::Active && rebuilds==1 && stamped(rendered[0]));
    const auto originalStamp=rendered[0].substr(0,8);assert(rendered[0].substr(8)==first);
    assert(*reinterpret_cast<int*>(window.data()+scrollOffset)==4); // Preserve a scrolled-up chat.
    assert(GetLastError()==7731); // Configuration restores the caller's last error.
    const char second[]="[\xCC\xE0\xEA\xF0\xEE\xF1] \xCF\xF0\xE8\xE2\xE5\xF2"; // CP1251 stays byte-for-byte intact.
    rendered.clear();receive(second);assert(stamped(rendered[0]) && rendered[0].substr(8)==second);
    assert(std::strcmp(reinterpret_cast<const char*>(messages[0]),first)==0 && std::strcmp(reinterpret_cast<const char*>(messages[1]),second)==0);
    rendered.clear();append("Direct local message");assert(stamped(rendered[0]) && rendered[0].substr(8)=="Direct local message");
    rendered.clear();replay("Unobserved history");assert(rendered[0]=="Unobserved history");
    std::array<std::byte,0x100> tooltip{};rendered.clear();append("Tooltip text",tooltip.data());assert(rendered[0]=="Tooltip text");
    std::string oversized(4096,'x');rendered.clear();{ChatTimestampNotification scope(manager.data());append(oversized.c_str());}assert(rendered[0]==oversized);
    rendered.clear();append(nullptr);assert(rendered[0]=="<null>");

    assert(updateNativeChatTimestamps(layout,false)==ChatTimestampStatus::Off && rendered[0]==first && rendered[1]==second);
    const char third[]="UTF-8: Привет";rendered.clear();receive(third);assert(rendered[0]==third);
    assert(updateNativeChatTimestamps(layout,true)==ChatTimestampStatus::Active && rendered[0].substr(0,8)==originalStamp && rendered[2].substr(8)==third);
    const auto before=rebuilds;assert(updateNativeChatTimestamps(layout,true)==ChatTimestampStatus::Active && rebuilds==before);
    stopNativeChatTimestamps();assert(rendered[0]==first && rendered[1]==second && rendered[2]==third);
    checkColor=false;
    copyFragments=true;
    for(int preset=0;preset<3;++preset) {
        auto status=updateNativeChatDisplay(layout,false,true,preset);
        assert(status.timestamps==ChatTimestampStatus::Off && status.guildColor==ChatTimestampStatus::Active);
        assert(rendered[0]==first && renderedColors[0]==GuildChatColors[preset]);
        assert(rendered[1]==second && renderedColors[1]==0xffdd88ff && renderedColors[2]==0xffdd88ff);
        assert(*reinterpret_cast<int*>(window.data()+scrollOffset)==4);
    }
    rendered.clear();renderedColors.clear();append("Same color in another widget",tooltip.data());assert(renderedColors[0]==0xffdd88ff);
    rendered.clear();renderedColors.clear();
    {ChatTimestampNotification scope(manager.data(),GuildChatChannel);append("Live guild message");assert(renderedColors[0]==GuildChatColors[2]);}
    rendered.clear();renderedColors.clear();
    {ChatTimestampNotification scope(manager.data(),4);append("Whisper with matching native color");assert(renderedColors[0]==0xffdd88ff);}
    const char fourth[]="New retained guild message";receive(fourth,GuildChatChannel);
    copyFragments=false;
    auto both=updateNativeChatDisplay(layout,true,true,0);assert(both.timestamps==ChatTimestampStatus::Active && both.guildColor==ChatTimestampStatus::Active);
    assert(stamped(rendered[3]) && renderedColors[3]==GuildChatColors[0]);
    auto timestampsOnly=updateNativeChatDisplay(layout,true,false,0);
    assert(timestampsOnly.timestamps==ChatTimestampStatus::Active && timestampsOnly.guildColor==ChatTimestampStatus::Off);
    assert(stamped(rendered[3]) && renderedColors[3]==0xffdd88ff);
    updateNativeChatDisplay(layout,false,false,0,0xffffcf69);
    const auto send=[&](unsigned channel,unsigned color,unsigned expected){
        ChatTimestampNotification scope(manager.data(),channel);
        invoke("Service text",color,17,3,window.data()+textOffset,reinterpret_cast<void*>(11),reinterpret_cast<void*>(22),reinterpret_cast<void*>(33),2);
        assert(renderedColors.back()==expected);
    };
    send(0x20,0xffffffff,0xffffcf69);send(0x40,0xff000000,0xffffcf69);send(0x20,0xffff0000,0xffff0000);
    send(0x21,0xffffffff,0xffffffff);send(0,0xffffffff,0xffffffff);send(1,0xffffffff,0xffffffff);
    send(GuildChatChannel,0xffffffff,0xffffffff);
    updateNativeChatDisplay(layout,false,false,0,0xff8fe4c6);
    send(0x100,0xffffffff,0xff8fe4c6);
    stopNativeChatTimestamps();assert(rendered[0]==first && renderedColors[0]==0xffdd88ff);
    Settings settings;assert(!settings.chatTimestamps && !settings.contrastGuildChat && settings.guildChatColor==DefaultGuildChatColor);
    settings.chatTimestamps=true;settings.contrastGuildChat=true;settings.guildChatColor=2;settings.language=Language::Russian;
    const auto path=std::filesystem::path(argv[1])/"settings.ini";assert(saveSettings(path,settings));const auto loaded=loadSettings(path);
    assert(loaded.chatTimestamps && loaded.contrastGuildChat && loaded.guildChatColor==2 && loaded.language==Language::Russian);
    for(const auto invalid:{"-1","3","999999999999","1junk",""}) {
        {std::ofstream file(path);file<<"language=ru\ncontrastGuildChat=invalid\nguildChatColor="<<invalid<<"\n";}
        const auto value=loadSettings(path);assert(!value.contrastGuildChat && value.guildChatColor==DefaultGuildChatColor && value.language==Language::Russian);
    }
    std::cout<<"Native chat-only timestamps, local formatting, history replay/toggle, colors and ABI arguments, byte-preserved text, scroll, disable restoration, bounds and saved settings passed\n";
}
