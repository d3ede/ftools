#include "chat_timestamps_native.hpp"
#include "guild_chat.hpp"
#include <windows.h>
#include <MinHook.h>
#include <algorithm>
#include <atomic>
#include <cstring>
#include <span>
#ifdef _MSC_VER
#include <intrin.h>
#endif

namespace ftools::source {
namespace {
constexpr unsigned MaxText=4096,HistoryCapacity=768;
using Parser=int (__stdcall*)(const char*,std::uint32_t,std::uint32_t,std::uint32_t,void*,void*,void*,void*,std::uint32_t);
Parser original=nullptr;
using RichMessage=void (__thiscall*)(void*,const char*,std::uint32_t,std::uint32_t,void*);
RichMessage originalRichMessage=nullptr;
std::uint32_t richTarget=0;
bool richEnabled=false;
thread_local int richChannel=-1;
ClientLayout binding;
unsigned textOffset() noexcept {return binding.expandedWindows ? 0x1ae0:0x1ab0;}
unsigned scrollOffset() noexcept {return binding.expandedWindows ? 0x16f4:0x16cc;}
std::uint32_t target=0;
bool prepared=false;
std::atomic<bool> showing{false},observing{false};
std::atomic<std::uint32_t> guildInk{0},noticeInk{0};
bool parserEnabled=false;
std::atomic<std::uint32_t> chatWindow{0};
std::uint32_t replayedWindow=0;
ULONGLONG nextWindowPoll=0;
DWORD uiThread=0;
thread_local ChatTimestampNotification* notification=nullptr;
thread_local bool formatting=false;
SRWLOCK historyLock=SRWLOCK_INIT;
struct Entry {std::uint32_t text=0,length=0;std::uint64_t hash=0;ChatTimestamp stamp{};};
std::array<Entry,HistoryCapacity> history{};
unsigned nextEntry=0;
struct ErrorGuard {DWORD value=GetLastError();~ErrorGuard(){SetLastError(value);}};
bool bytes(std::uint32_t at,void* out,std::size_t size) noexcept {
    if(at<0x10000 || !size || size>65536 || std::uint64_t(at)+size>UINT32_MAX)return false;
    SIZE_T count=0;return ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(at),out,size,&count) && count==size;
}
template<class T> bool read(std::uint32_t at,T& value) noexcept {return bytes(at,&value,sizeof value);}
bool text(std::uint32_t at,std::array<char,MaxText+1>& buffer,unsigned& length) noexcept {
    length=0;if(at<0x10000 || at>UINT32_MAX-MaxText)return false;
    while(length<MaxText) {
        const auto count=std::min({256u,MaxText-length,4096u-((at+length)&4095u)});
        if(!bytes(at+length,buffer.data()+length,count))return false;
        for(unsigned i=0;i<count;++i)if(!buffer[length+i]){length+=i;return true;}
        length+=count;
    }
    return false;
}
std::uint64_t hash(const char* value,unsigned length) noexcept {
    std::uint64_t result=14695981039346656037ull;
    for(unsigned i=0;i<length;++i){result^=static_cast<unsigned char>(value[i]);result*=1099511628211ull;}return result;
}
bool lastMessage(std::uint32_t manager,std::uint32_t& count,std::uint32_t& pointer) noexcept {
    std::uint32_t data=0;
    return read(manager+0x120,count) && count<=501 && read(manager+0x11c,data) &&
        (count ? data>=0x10000 && data<UINT32_MAX-count*4 && read(data+(count-1)*4,pointer):(pointer=0,true));
}
void remember(std::uint32_t pointer,const ChatTimestamp& stamp) noexcept {
    std::array<char,MaxText+1> buffer{};unsigned length=0;
    if(!pointer || !stamp[0] || !text(pointer,buffer,length) || !length)return;
    const Entry entry{pointer,length,hash(buffer.data(),length),stamp};
    AcquireSRWLockExclusive(&historyLock);
    if(observing.load(std::memory_order_acquire)) {
        auto found=std::find_if(history.begin(),history.end(),[&](const Entry& item){return item.text==pointer;});
        if(found!=history.end())*found=entry;else {history[nextEntry]=entry;nextEntry=(nextEntry+1)%history.size();}
    }
    ReleaseSRWLockExclusive(&historyLock);
}
std::uint32_t findChat() noexcept {
    std::array<std::uint32_t,2> registry{};std::array<std::uint32_t,256> windows{};
    if(!read(binding.windows,registry) || registry[1]>windows.size() ||
       (registry[1] && !bytes(registry[0],windows.data(),registry[1]*4)))return 0;
    for(unsigned i=0;i<registry[1];++i) {
        std::uint32_t id=0;const auto window=windows[i];
        if(window>=0x10000 && window<UINT32_MAX-0x1b60 && read(window+0x30,id) && id==0x382)return window;
    }
    return 0;
}
bool chatTarget(void* object) noexcept {
    const auto pointer=reinterpret_cast<std::uintptr_t>(object);if(pointer<textOffset()+0x10000 || pointer>UINT32_MAX)return false;
    const auto candidate=static_cast<std::uint32_t>(pointer)-textOffset();
    std::uint32_t id=0;if(!read(candidate+0x30,id) || id!=0x382)return false;
    if(candidate!=chatWindow.load(std::memory_order_relaxed))chatWindow.store(findChat(),std::memory_order_relaxed);
    return candidate==chatWindow.load(std::memory_order_relaxed);
}
std::uint32_t chatChannel(const char* value) noexcept {
    if(notification && notification->active)return notification->channel;
    if(richChannel>=0)return static_cast<std::uint32_t>(richChannel);
    // History retains the native channel separately from text and color. Match
    // the retained CString buffer; never infer a channel from names or colors.
    std::uint32_t count=0,data=0,channels=0,channelCount=0;
    if(!binding.chat.channels || !read(binding.chat.manager+0x120,count) || count>501 || !count ||
       !read(binding.chat.manager+0x11c,data) || !read(binding.chat.channels,channels) ||
       !read(binding.chat.channels+4,channelCount) || channelCount!=count)return 0;
    std::array<std::uint32_t,501> pointers{},types{};
    if(!bytes(data,pointers.data(),count*4) || !bytes(channels,types.data(),count*4))return 0;
    const auto pointer=reinterpret_cast<std::uintptr_t>(value);
    for(unsigned i=0;i<count;++i)if(pointers[i]==pointer)return types[i];
    return 0;
}
void __fastcall richMessageHook(void* self,void*,const char* value,std::uint32_t color,std::uint32_t flags,void* links) {
    const auto error=GetLastError();
    const auto previous=richChannel;
    richChannel=-1;
    if((guildInk.load(std::memory_order_acquire) || noticeInk.load(std::memory_order_acquire)) && chatTarget(reinterpret_cast<char*>(self)+0x728))
        richChannel=static_cast<int>(chatChannel(value));
    // Keep channel context across the native wrapper's copied/split text. Item
    // links still use their original writer, metadata, color and click behavior.
    SetLastError(error);originalRichMessage(self,value,color,flags,links);
    const auto resultError=GetLastError();richChannel=previous;SetLastError(resultError);
}
int __stdcall hook(const char* value,std::uint32_t color,std::uint32_t unused,std::uint32_t font,
    void* object,void* colors,void* styles,void* languages,std::uint32_t flags) {
#ifdef _MSC_VER
    const auto caller=reinterpret_cast<std::uintptr_t>(_ReturnAddress());
#else
    const auto caller=reinterpret_cast<std::uintptr_t>(__builtin_return_address(0));
#endif
    const auto error=GetLastError();std::array<char,MaxText+ChatTimestampLength+1> output{};const char* rendered=value;
    const auto ink=guildInk.load(std::memory_order_acquire);
    const bool timestamps=showing.load(std::memory_order_acquire);
    const auto notice=noticeInk.load(std::memory_order_acquire);
    const bool chat=(timestamps || ink || notice) && !formatting && chatTarget(object);
    if(chat && (ink || notice)) {
        const auto channel=chatChannel(value);
        if(ink && channel==GuildChatChannel)color=ink;
        // Reserve the first five channels for players. Only recolor neutral
        // text on single service channels, keeping colored warnings intact.
        else if(notice && channel>GuildChatChannel && channel<=0x8000 && !(channel&(channel-1))) {
            const unsigned r=color>>16&255,g=color>>8&255,b=color&255;
            if(std::max({r,g,b})-std::min({r,g,b})<=12)color=(color&0xff000000u)|(notice&0xffffffu);
        }
    }
    if(chat && timestamps) {
        std::array<char,MaxText+1> buffer{};unsigned length=0;
        const auto pointer=reinterpret_cast<std::uintptr_t>(value);
        if(pointer<=UINT32_MAX && text(static_cast<std::uint32_t>(pointer),buffer,length) && length &&
           std::any_of(buffer.begin(),buffer.begin()+length,[](char c){return c!='\n' && c!='\r' && c!='\t' && c!=' ';})) {
            ChatTimestamp stamp{};
            if(notification && notification->active && !notification->stamped) {
                stamp=notification->stamp;notification->stamped=true;
                std::uint32_t count=0,last=0;if(lastMessage(notification->manager,count,last))remember(last,stamp);
            } else if(!notification && caller==binding.chat.deliveryReturn) {
                SYSTEMTIME time{};GetLocalTime(&time);stamp=chatTimestamp(time.wHour,time.wMinute);
                remember(static_cast<std::uint32_t>(pointer),stamp);
            } else if(!notification) {
                const auto digest=hash(buffer.data(),length);
                AcquireSRWLockShared(&historyLock);
                for(const auto& entry:history)if(entry.text==pointer && entry.length==length && entry.hash==digest){stamp=entry.stamp;break;}
                ReleaseSRWLockShared(&historyLock);
            }
            if(stamp[0]) {std::memcpy(output.data(),stamp.data(),ChatTimestampLength);std::memcpy(output.data()+ChatTimestampLength,buffer.data(),length+1);rendered=output.data();}
        }
    }
    const bool wasFormatting=formatting;formatting=true;SetLastError(error);
    const int result=original(rendered,color,unused,font,object,colors,styles,languages,flags);
    formatting=wasFormatting;return result;
}
void redraw(std::uint32_t window) noexcept {
    if(!window)return;
    std::array<int,5> scroll{};const bool haveScroll=read(window+scrollOffset(),scroll);
    using Rebuild=void (__thiscall*)(void*);
    reinterpret_cast<Rebuild>(binding.chat.rebuild)(reinterpret_cast<void*>(window));
    if(haveScroll && scroll[0]>=scroll[1] && scroll[4]>=0 && scroll[2]>=scroll[1] &&
       scroll[0]<scroll[2]-scroll[4] && findChat()==window) {
        std::array<int,5> current{};
        if(read(window+scrollOffset(),current) && current[4]>=0 && current[2]>=current[1]) {
            const int position=std::clamp(scroll[0],current[1],std::max(current[1],current[2]-current[4]));
            std::memcpy(reinterpret_cast<void*>(window+scrollOffset()),&position,sizeof position);
        }
    }
}
}
ChatTimestampNotification::ChatTimestampNotification(void* object,std::uint32_t type) noexcept {
    if(!observing.load(std::memory_order_acquire) || reinterpret_cast<std::uintptr_t>(object)!=binding.chat.manager)return;
    const ErrorGuard guard;manager=binding.chat.manager;channel=type;
    if(!lastMessage(manager,beforeCount,beforeLast))return;
    SYSTEMTIME time{};GetLocalTime(&time);stamp=chatTimestamp(time.wHour,time.wMinute);
    previous=notification;if(previous)previous->nested=true;notification=this;active=true;
}
ChatTimestampNotification::~ChatTimestampNotification() {
    if(!active)return;const ErrorGuard guard;
    if(observing.load(std::memory_order_acquire) && !nested) {
        std::uint32_t count=0,last=0;
        if(lastMessage(manager,count,last) && count && (count!=beforeCount || last!=beforeLast))remember(last,stamp);
    }
    notification=previous;
}
ChatDisplayStatus updateNativeChatDisplay(const ClientLayout& layout,bool wanted,bool guildColor,int preset,std::uint32_t notice) noexcept {
    const ErrorGuard error;
    const bool guildSupported=layout.chat.channels!=0;
    const auto status=[&](ChatTimestampStatus value) {
        return ChatDisplayStatus{wanted ? value:ChatTimestampStatus::Off,
            !guildColor ? ChatTimestampStatus::Off:!guildSupported ? ChatTimestampStatus::Unsupported:value};
    };
    if(!layout.chat.parser || !layout.chat.rebuild || !layout.chat.manager || !layout.chat.deliveryReturn || !layout.windows) {
        if(prepared)stopNativeChatTimestamps();
        return status(ChatTimestampStatus::Unsupported);
    }
    if(prepared && (binding.chat!=layout.chat || binding.windows!=layout.windows || binding.expandedWindows!=layout.expandedWindows)) {
        stopNativeChatTimestamps();return status(ChatTimestampStatus::Unsupported);
    }
    if(!prepared){binding=layout;prepared=true;}
    observing.store(true,std::memory_order_release);
    const auto ink=guildColor && guildSupported ? GuildChatColors[guildChatPreset(preset)]:0;
    if(!guildSupported)notice=0;
    const bool palette=ink || notice;
    const bool enabled=wanted || palette;
    if(!enabled && !target)return status(ChatTimestampStatus::Off);
    if(!target) {
        const auto initialized=MH_Initialize();if(initialized!=MH_OK && initialized!=MH_ERROR_ALREADY_INITIALIZED)return status(ChatTimestampStatus::Error);
        HMODULE module=nullptr;
        if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,reinterpret_cast<LPCWSTR>(&updateNativeChatDisplay),&module))return status(ChatTimestampStatus::Error);
        Parser trampoline=nullptr;
        if(MH_CreateHook(reinterpret_cast<void*>(layout.chat.parser),reinterpret_cast<void*>(&hook),reinterpret_cast<void**>(&trampoline))!=MH_OK)return status(ChatTimestampStatus::Error);
        original=trampoline;target=layout.chat.parser;uiThread=GetCurrentThreadId();
    }
    if(palette && layout.chat.richMessage && !richTarget) {
        RichMessage trampoline=nullptr;
        if(MH_CreateHook(reinterpret_cast<void*>(layout.chat.richMessage),reinterpret_cast<void*>(&richMessageHook),reinterpret_cast<void**>(&trampoline))!=MH_OK)
            return status(ChatTimestampStatus::Error);
        originalRichMessage=trampoline;richTarget=layout.chat.richMessage;
    }
    if(richTarget && richEnabled!=palette) {
        const auto result=palette ? MH_EnableHook(reinterpret_cast<void*>(richTarget)):MH_DisableHook(reinterpret_cast<void*>(richTarget));
        if(result!=MH_OK && result!=(palette ? MH_ERROR_ENABLED:MH_ERROR_DISABLED))return status(ChatTimestampStatus::Error);
        richEnabled=palette;
    }
    const bool changed=showing.load(std::memory_order_acquire)!=wanted || guildInk.load(std::memory_order_acquire)!=ink ||
        noticeInk.load(std::memory_order_acquire)!=notice;
    if(parserEnabled!=enabled) {
        const auto result=enabled ? MH_EnableHook(reinterpret_cast<void*>(target)):MH_DisableHook(reinterpret_cast<void*>(target));
        if(result!=MH_OK && result!=(enabled ? MH_ERROR_ENABLED:MH_ERROR_DISABLED))return status(ChatTimestampStatus::Error);
        parserEnabled=enabled;
    }
    showing.store(wanted,std::memory_order_release);guildInk.store(ink,std::memory_order_release);noticeInk.store(notice,std::memory_order_release);
    if(changed || (enabled && GetTickCount64()>=nextWindowPoll)) {
        const auto window=findChat();chatWindow.store(window,std::memory_order_relaxed);
        if(changed || window!=replayedWindow){redraw(window);replayedWindow=window;}
        nextWindowPoll=GetTickCount64()+250;
    }
    return status(ChatTimestampStatus::Active);
}
ChatTimestampStatus updateNativeChatTimestamps(const ClientLayout& layout,bool wanted) noexcept {
    return updateNativeChatDisplay(layout,wanted,false,0).timestamps;
}
void stopNativeChatTimestamps() noexcept {
    const ErrorGuard error;const bool wasShowing=showing.exchange(false,std::memory_order_acq_rel);
    const auto previousNotice=noticeInk.exchange(0,std::memory_order_acq_rel);
    const auto previousInk=guildInk.exchange(0,std::memory_order_acq_rel);observing.store(false,std::memory_order_release);
    if(target)MH_DisableHook(reinterpret_cast<void*>(target));
    if(richTarget)MH_DisableHook(reinterpret_cast<void*>(richTarget));
    richEnabled=false;
    parserEnabled=false;
    if((wasShowing || previousInk || previousNotice) && GetCurrentThreadId()==uiThread)redraw(findChat());
    AcquireSRWLockExclusive(&historyLock);history={};nextEntry=0;ReleaseSRWLockExclusive(&historyLock);
    chatWindow.store(0,std::memory_order_relaxed);replayedWindow=0;nextWindowPoll=0;
}
}
