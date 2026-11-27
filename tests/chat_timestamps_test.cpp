#include "sources/chat_timestamps_native.hpp"
#include "settings.hpp"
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
std::vector<std::string> rendered;
std::uint32_t messageCount=0;
unsigned parserCalls=0,rebuilds=0;
std::uintptr_t parserCaller=0;
volatile unsigned deliveries=0;
bool checkArguments=true;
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
    if(checkArguments){assert(color==0xffdd88ff && unused==17 && font==3 && colors==reinterpret_cast<void*>(11) &&
        styles==reinterpret_cast<void*>(22) && languages==reinterpret_cast<void*>(33) && flags==2);}
    ++parserCalls;rendered.emplace_back(value ? value:"<null>");SetLastError(7731);return 91;
}
using Call=int (__stdcall*)(const char*,std::uint32_t,std::uint32_t,std::uint32_t,void*,void*,void*,void*,std::uint32_t);
Call volatile invoke=&parser;
NOINLINE int append(const char* value,void* object=window.data()+0x1ab0){const int result=invoke(value,0xffdd88ff,17,3,object,reinterpret_cast<void*>(11),reinterpret_cast<void*>(22),reinterpret_cast<void*>(33),2);deliveries=deliveries+1;return result;}
NOINLINE int replay(const char* value){return invoke(value,0xffdd88ff,17,3,window.data()+0x1ab0,reinterpret_cast<void*>(11),reinterpret_cast<void*>(22),reinterpret_cast<void*>(33),2);}
NOINLINE void __thiscall rebuild(void* self){
    assert(self==window.data());++rebuilds;rendered.clear();
    for(unsigned i=0;i<messageCount;++i)replay(reinterpret_cast<const char*>(messages[i]));
    put(window.data(),0x16cc,int{30}); // Native rebuild scrolls to the new bottom.
}
bool stamped(const std::string& value){return value.size()>=8 && value[0]=='[' && value[3]==':' && value[6]==']' && value[7]==' ';}
void receive(const char* message){
    SetLastError(2468);
    {ChatTimestampNotification scope(manager.data());assert(GetLastError()==2468);
     messages[messageCount++]=address(message);put(manager.data(),0x120,messageCount);
     assert(append(message)==91);assert(GetLastError()==7731);
     append("\n");assert(rendered.back()=="\n");}
    assert(GetLastError()==7731);
}
int main(int argc,char** argv){
    assert(argc==2);assert(std::string(chatTimestamp(0,0).data())=="[00:00] ");
    assert(std::string(chatTimestamp(23,59).data())=="[23:59] ");assert(!chatTimestamp(24,0)[0]);
    append("Probe");rendered.clear();
    ClientLayout layout;layout.chat={address(&parser),address(&rebuild),address(manager.data()),static_cast<std::uint32_t>(parserCaller)};
    std::uint32_t one=1;std::array<std::uint32_t,2> registry={address(&one),1};one=address(window.data());layout.windows=address(registry.data());
    put(window.data(),0x30,std::uint32_t{0x382});put(manager.data(),0x11c,address(messages.data()));
    std::array<int,5> scroll={4,0,40,0,10};put(window.data(),0x16cc,scroll);
    assert(updateNativeChatTimestamps(layout,false)==ChatTimestampStatus::Off);
    const char first[]="[Guild] Player: #cffff00hello";
    receive(first);assert(rendered[0]==first);rendered.clear();
    assert(updateNativeChatTimestamps(layout,true)==ChatTimestampStatus::Active && rebuilds==1 && stamped(rendered[0]));
    const auto originalStamp=rendered[0].substr(0,8);assert(rendered[0].substr(8)==first);
    assert(*reinterpret_cast<int*>(window.data()+0x16cc)==4); // Preserve a scrolled-up chat.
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
    Settings settings;assert(!settings.chatTimestamps);settings.chatTimestamps=true;settings.language=Language::Russian;
    const auto path=std::filesystem::path(argv[1])/"settings.ini";assert(saveSettings(path,settings));const auto loaded=loadSettings(path);
    assert(loaded.chatTimestamps && loaded.language==Language::Russian);
    std::cout<<"Native chat-only timestamps, local formatting, history replay/toggle, colors and ABI arguments, byte-preserved text, scroll, disable restoration, bounds and saved settings passed\n";
}
