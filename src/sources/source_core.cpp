#include "source_core.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <windows.h>

namespace ftools::source {
namespace {
template<class T> bool read(const Memory& memory, std::uint32_t address, T& output) noexcept {
    if(address < 0x10000 || std::uint64_t(address) + sizeof(T) > 0x100000000ull) return false;
    return memory.read(address, std::as_writable_bytes(std::span<T>(&output, 1)));
}
template<class T> T field(const std::array<std::byte, 40>& bytes, std::size_t offset) noexcept {
    T value{}; std::memcpy(&value, bytes.data() + offset, sizeof value); return value;
}
bool add(std::uint64_t& value, std::uint64_t amount) noexcept {
    if(amount > UINT64_MAX - value) return false;
    value += amount; return true;
}
bool threshold(const Memory& memory, const ClientLayout& layout, std::uint32_t level, std::uint64_t& result) noexcept {
    std::int64_t value = 0;
    if(level == 0 || level >= MaxLevel || !read(memory, layout.experience + level * 32, value) || value <= 0) return false;
    result = static_cast<std::uint64_t>(value); return true;
}
bool readItemProperty(const Memory& memory,const ClientLayout& layout,std::uint32_t id,std::uint32_t& property) noexcept {
    std::uint32_t table=0,count=0,actualId=0;
    if(!id || !read(memory,layout.items,table) || table<0x10000 ||
       !read(memory,layout.itemCount,count) || count>1000000 || id>=count)
        return false;
    const auto entry=std::uint64_t(table)+std::uint64_t(id)*4;
    return entry<=UINT32_MAX && read(memory,static_cast<std::uint32_t>(entry),property) &&
        read(memory,property,actualId) && actualId==id;
}
}
ServerChannel readServerChannel(const Memory& memory,const ClientLayout& layout) noexcept {
    const auto& c=layout.channel;std::uint32_t server=0,instance=0,againServer=0,againInstance=0;std::int32_t selection=-1,againSelection=-1;
    if(!c.server || !c.instance || !c.selection || !read(memory,c.server,server) || !server || server>1000000 ||
       !read(memory,c.instance,instance) || instance>65534 || !read(memory,c.selection,selection) || selection<0 || selection>=1024 ||
       !read(memory,c.server,againServer) || !read(memory,c.instance,againInstance) || !read(memory,c.selection,againSelection) ||
       server!=againServer || instance!=againInstance || selection!=againSelection)return {};
    return {server,instance+1,static_cast<std::uint32_t>(selection+1)};
}
Status readRaw(const Memory& memory, const ClientLayout& layout, RawSample& output) noexcept {
    RawSample result;
    if(layout.base < 0x10000 || !layout.size || std::uint64_t(layout.base) + layout.size > UINT32_MAX) return Status::Unsupported;
    if(!read(memory, layout.player, result.player)) return Status::ReadError;
    if(!result.player) return Status::Waiting;
    std::array<std::uint32_t, 3> actor{};
    std::uint32_t actorType = 0, deleted = 0;
    if(!read(memory, result.player + 4, deleted) || !read(memory, result.player + 0x170, actorType) ||
       !read(memory, result.player + 0x2d4, result.playerId) || !read(memory, result.player + 0x320, result.characterId) ||
       !read(memory, result.player + 0x64c, actor)) return Status::ReadError;
    if((deleted & 1) || actorType != 5 || !result.playerId || !result.characterId) return Status::Waiting;
    result.level = actor[0];
    const auto xp = std::uint64_t(actor[1]) | (std::uint64_t(actor[2]) << 32);
    if(!threshold(memory, layout, result.level, result.requiredXp) || xp >= result.requiredXp) return Status::InvalidData;
    result.xp = xp;
    struct Windows { std::uint32_t entries; std::int32_t count; } windows{};
    if(!read(memory, layout.windows, windows)) return Status::ReadError;
    if(windows.count < 0 || windows.count > 256) return Status::InvalidData;
    std::array<std::uint32_t, 256> pointers{};
    if(windows.count && !memory.read(windows.entries, std::as_writable_bytes(std::span(pointers).first(windows.count)))) return Status::ReadError;
    for(std::int32_t i = 0; i < windows.count; ++i) {
        std::uint32_t id = 0;
        if(!pointers[i] || !read(memory, pointers[i] + 0x30, id)) return Status::Unstable;
        if(id != 0x3de) continue;
        if(result.farm) return Status::InvalidData;
        std::uint32_t vtable = 0;
        if(!read(memory, pointers[i], vtable)) return Status::ReadError;
        if(vtable != layout.farmVtable) return Status::Unsupported;
        std::array<std::byte, 40> bytes{};
        if(!read(memory, pointers[i] + (layout.expandedWindows ? 0x10a0:0x1080), bytes)) return Status::ReadError;
        result.farm = pointers[i]; result.farmState = field<std::uint32_t>(bytes, 0);
        const auto kills = field<std::int32_t>(bytes, 4);
        const auto damage = field<std::int64_t>(bytes, 16), penya = field<std::int64_t>(bytes, 32);
        if(result.farmState > 2 || kills < 0 || damage < 0 || penya < 0) return Status::InvalidData;
        result.kills = kills; result.damage = damage; result.penya = penya;
        result.farmKnown = result.farmState == 1;
    }
    std::uint32_t playerAfter = 0;
    std::array<std::uint32_t, 3> actorAfter{};
    Windows windowsAfter{};
    if(!read(memory, layout.player, playerAfter) || !read(memory, result.player + 0x64c, actorAfter) ||
       !read(memory, layout.windows, windowsAfter)) return Status::ReadError;
    if(playerAfter != result.player || actorAfter != actor || windowsAfter.entries != windows.entries || windowsAfter.count != windows.count)
        return Status::Unstable;
    if(result.farm) {
        std::array<std::byte, 40> again{};
        std::uint32_t id = 0, vtable = 0;
        if(!read(memory, result.farm, vtable) || !read(memory, result.farm + 0x30, id) ||
           !read(memory, result.farm + (layout.expandedWindows ? 0x10a0:0x1080), again)) return Status::ReadError;
        if(vtable != layout.farmVtable || id != 0x3de || field<std::uint32_t>(again, 0) != result.farmState ||
           field<std::int32_t>(again, 4) != static_cast<std::int64_t>(result.kills) ||
           field<std::int64_t>(again, 16) != static_cast<std::int64_t>(result.damage) ||
           field<std::int64_t>(again, 32) != static_cast<std::int64_t>(result.penya)) return Status::Unstable;
    }
    output = result; return Status::Ok;
}
bool readItemMetadata(const Memory& memory,const ClientLayout& layout,std::uint64_t id,ItemMetadata& output) noexcept {
    output={};
    std::uint32_t property=0;
    if(id>UINT32_MAX || !readItemProperty(memory,layout,static_cast<std::uint32_t>(id),property) ||
       property>UINT32_MAX-0x2e4) return false;
    std::array<char,64> nativeName{},nativeIcon{};
    if(!read(memory,property+4,nativeName) || !read(memory,property+0x2a4,nativeIcon)) return false;
    ItemMetadata result;
    if(const auto* end=static_cast<const char*>(std::memchr(nativeName.data(),0,nativeName.size()))) {
        const auto length=static_cast<int>(end-nativeName.data());
        std::array<wchar_t,64> wide{};
        int converted=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,nativeName.data(),length,wide.data(),static_cast<int>(wide.size()));
        // This profile's live property names were verified as Windows-1251.
        if(!converted && length) converted=MultiByteToWideChar(1251,0,nativeName.data(),length,wide.data(),static_cast<int>(wide.size()));
        bool printable=true;
        for(int i=0;i<converted;++i) if(wide[i]<32 || (wide[i]>=127 && wide[i]<160)) printable=false;
        if(printable && converted) {
            const int bytes=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,wide.data(),converted,result.name.data(),127,nullptr,nullptr);
            if(bytes<=0) result.name={};
        }
    }
    if(const auto* end=static_cast<const char*>(std::memchr(nativeIcon.data(),0,nativeIcon.size()))) {
        bool safe=true;
        for(const char* p=nativeIcon.data();p!=end;++p)
            if(!((*p>='a' && *p<='z') || (*p>='A' && *p<='Z') || (*p>='0' && *p<='9') || *p=='_' || *p=='-' || *p=='.')) safe=false;
        if(safe) std::copy_n(nativeIcon.data(),end-nativeIcon.data(),result.icon.begin());
    }
    output=result; return true;
}
bool readAppearanceItem(const Memory& memory,const ClientLayout& layout,std::uint32_t id,AppearanceItem& output) noexcept {
    std::uint32_t property=0,part=0,kind=0;int gender=-1;
    if(!readItemProperty(memory,layout,id,property) || property>UINT32_MAX-0x2e4 ||
       !read(memory,property+0xa8,part) || !read(memory,property+0x78,kind) ||
       !read(memory,property+0x88,gender)) return false;
    const int slot=appearanceSlot(part);
    if(slot<0 || (slot==2 && kind!=156)) return false;
    ItemMetadata metadata;
    if(!readItemMetadata(memory,layout,id,metadata) || !metadata.name[0]) return false;
    try {output={id,slot,gender==0 || gender==1 ? gender:-1,metadata.name.data(),metadata.icon.data(),tradeFold(metadata.name.data())};}
    catch(...) {return false;}
    return true;
}
std::uint32_t tradeWindow(const Memory& memory,const ClientLayout& layout) noexcept {
    if(!layout.trade.vtable) return 0;
    std::array<std::uint32_t,2> list{};
    std::array<std::uint32_t,256> windows{};
    if(!layout.trade.validOffers())return 0;
    if(!read(memory,layout.windows,list) || list[1]>windows.size() ||
       (list[1] && !memory.read(list[0],std::as_writable_bytes(std::span(windows).first(list[1]))))) return 0;
    for(const auto window:std::span(windows).first(list[1])) {
        std::uint32_t vtable=0,id=0;
        if(window>=0x10000 && window<=UINT32_MAX-layout.trade.offers-12 && read(memory,window,vtable) &&
           vtable==layout.trade.vtable && read(memory,window+0x30,id) && id==0x3bd) return window;
    }
    return 0;
}
TradeSnapshot readTrade(const Memory& memory,const ClientLayout& layout) {
    TradeSnapshot result;
    auto error=[&] {result.offers.clear();result.status=TradeStatus::Error;return result;};
    std::uint32_t player=0,flags=0,type=0;
    if(!layout.trade.vtable || !read(memory,layout.player,player) || player<0x10000 || player>UINT32_MAX-0x324 ||
       !read(memory,player+4,flags) || (flags&1) || !read(memory,player+0x170,type) || type!=5 ||
       !read(memory,player+0x320,result.character) || !result.character || result.character==UINT32_MAX ||
       !read(memory,player+0x16c,result.world) || !result.world) return result;
    const auto window=tradeWindow(memory,layout);
    if(!window) {result.status=TradeStatus::Closed;return result;}
    std::array<std::uint32_t,3> vector{};
    if(!layout.trade.validOffers() || !read(memory,window+layout.trade.offers,vector) || vector[1]<vector[0] || vector[2]<vector[1] ||
       (vector[1]-vector[0])%16 || (vector[2]-vector[0])%16 ||
       (vector[1]-vector[0])/16>TradeLimit || (vector[0] && vector[0]<0x10000)) return error();
    using Row=std::array<std::uint32_t,4>;
    std::vector<Row> rows((vector[1]-vector[0])/16);
    auto readRows=[&](auto& output) {
        auto bytes=std::as_writable_bytes(std::span(output));
        for(std::size_t offset=0;offset<bytes.size();offset+=65536)
            if(!memory.read(vector[0]+static_cast<std::uint32_t>(offset),bytes.subspan(offset,std::min<std::size_t>(65536,bytes.size()-offset)))) return false;
        return true;
    };
    if(!readRows(rows)) return error();
    auto nativeText=[](std::string_view bytes,std::string& out) {
        if(bytes.find('\0')!=std::string_view::npos) return false;
        std::array<wchar_t,128> wide{};
        auto n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,bytes.data(),static_cast<int>(bytes.size()),wide.data(),128);
        if(!n && !bytes.empty()) n=MultiByteToWideChar(1251,0,bytes.data(),static_cast<int>(bytes.size()),wide.data(),128);
        if(!n && !bytes.empty()) return false;
        for(int i=0;i<n;++i) if(wide[i]<32 || (wide[i]>=127 && wide[i]<160)) return false;
        std::array<char,512> utf8{};
        auto count=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,wide.data(),n,utf8.data(),static_cast<int>(utf8.size()),nullptr,nullptr);
        out.assign(utf8.data(),count);return count>0 || bytes.empty();
    };
    auto string=[&](std::uint32_t pointer,std::string& out) {
        std::int32_t length=0,again=0;
        std::array<char,128> bytes{};
        return pointer>=0x10010 && pointer<UINT32_MAX-128 && read(memory,pointer-12,length) && length>=0 && length<128 &&
            memory.read(pointer,std::as_writable_bytes(std::span(bytes).first(length+1))) && !bytes[length] &&
            read(memory,pointer-12,again) && again==length && nativeText({bytes.data(),static_cast<std::size_t>(length)},out);
    };
    for(const auto& row:rows) {
        TradeOffer offer;offer.sellerId=row[1];
        std::uint32_t property=0;std::array<std::uint32_t,2> prices{};std::int16_t quantity=0;
        ItemMetadata metadata;
        if(row[0]<0x10000 || row[0]>UINT32_MAX-0xc8 || !offer.sellerId || offer.sellerId==UINT32_MAX ||
           !read(memory,row[0]+8,offer.item) || !offer.item || !read(memory,row[0]+0x30,prices) ||
           prices[0]>INT32_MAX || prices[1]>INT32_MAX || !read(memory,row[0]+0xc,quantity) || quantity<=0 ||
           !readItemProperty(memory,layout,offer.item,property) || property>UINT32_MAX-0x254 ||
           !readItemMetadata(memory,layout,offer.item,metadata) ||
           !read(memory,property+0x250,offer.level) || !read(memory,property+0x88,offer.gender) ||
           !read(memory,property+0x7c,offer.job) || !string(row[2],offer.seller) || offer.seller.empty() ||
           !string(row[3],offer.shop)) return error();
        offer.price=prices[0];offer.perin=prices[1];offer.quantity=quantity;offer.name=metadata.name.data();
        if(offer.level<=0 || offer.level==INT32_MAX) offer.level=1;
        if(offer.level>200) return error();
        if(offer.gender<0 || offer.gender>1) offer.gender=-1;
        if(offer.job<0 || offer.job>=40) offer.job=-1;
        std::uint32_t itemAfter=0;std::array<std::uint32_t,2> pricesAfter{};std::int16_t quantityAfter=0;
        if(!read(memory,row[0]+8,itemAfter) || itemAfter!=offer.item ||
           !read(memory,row[0]+0x30,pricesAfter) || pricesAfter!=prices ||
           !read(memory,row[0]+0xc,quantityAfter) || quantityAfter!=quantity) return error();
        result.offers.push_back(std::move(offer));
    }
    for(std::size_t i=0;i<result.jobs.size();++i) {
        std::array<char,64> bytes{};
        if(!read(memory,layout.trade.jobs+static_cast<std::uint32_t>(i)*72,bytes)) return error();
        const auto end=std::find(bytes.begin(),bytes.end(),'\0');
        if(end==bytes.end() || !nativeText({bytes.data(),static_cast<std::size_t>(end-bytes.begin())},result.jobs[i])) return error();
    }
    std::array<std::uint32_t,3> after{};
    std::uint32_t playerAfter=0,character=0,world=0;
    std::vector<Row> rowsAfter(rows.size());
    if(!read(memory,window+layout.trade.offers,after) || after!=vector || !readRows(rowsAfter) || rowsAfter!=rows ||
       tradeWindow(memory,layout)!=window || !read(memory,layout.player,playerAfter) || playerAfter!=player ||
       !read(memory,player+0x320,character) || character!=result.character ||
       !read(memory,player+0x16c,world) || world!=result.world) return error();
    result.status=TradeStatus::Ready;return result;
}
bool tradeItem(const Memory& memory,const ClientLayout& layout,const TradeOffer& offer,std::size_t index,std::uint32_t& item,std::uint32_t& property) noexcept {
    item=property=0;const auto window=tradeWindow(memory,layout);
    std::array<std::uint32_t,2> list{},prices{};std::array<std::uint32_t,4> row{};
    std::uint32_t id=0;std::int16_t quantity=0;
    if(!window || !layout.trade.validOffers() || !read(memory,window+layout.trade.offers,list) || list[1]<list[0] || (list[1]-list[0])%16 ||
       (list[1]-list[0])/16>TradeLimit || index>=(list[1]-list[0])/16 ||
       !read(memory,list[0]+static_cast<std::uint32_t>(index)*16,row) || row[1]!=offer.sellerId ||
       row[0]<0x10000 || row[0]>UINT32_MAX-0xc8 || !read(memory,row[0]+8,id) || id!=offer.item ||
       !read(memory,row[0]+0xc,quantity) || quantity!=offer.quantity ||
       !read(memory,row[0]+0x30,prices) || prices[0]!=offer.price || prices[1]!=offer.perin ||
       !readItemProperty(memory,layout,id,property)) return false;
    item=row[0];return true;
}
bool readTradeTooltip(const Memory& memory,std::uint32_t rich,TradeTooltip& output) {
    output={};constexpr std::size_t limit=8192;
    std::uint32_t text=0,colors=0;std::int32_t length=0,count=0,capacity=0;
    if(rich<0x10000 || rich>UINT32_MAX-0x68 || !read(memory,rich,text) || text<0x10010 ||
       !read(memory,text-12,length) || length<=0 || length>static_cast<int>(limit) || text>UINT32_MAX-limit ||
       !read(memory,rich+0x1c,colors) || colors<0x10000 || colors>UINT32_MAX-limit*4 ||
       !read(memory,rich+0x20,count) || !read(memory,rich+0x24,capacity) || count<length || count>static_cast<int>(limit) || capacity<count) return false;
    std::vector<char> bytes(length+1);std::vector<std::uint32_t> ink(length);
    if(!memory.read(text,std::as_writable_bytes(std::span(bytes))) || bytes[length] ||
       std::find(bytes.begin(),bytes.end()-1,'\0')!=bytes.end()-1 ||
       !memory.read(colors,std::as_writable_bytes(std::span(ink)))) return false;
    const bool utf8=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,bytes.data(),length,nullptr,0)>0;
    TradeTooltip result;
    for(std::size_t i=0;i<static_cast<std::size_t>(length);) {
        const auto color=ink[i];const auto c=static_cast<unsigned char>(bytes[i]);
        std::string glyph;std::size_t size=1;
        if(c=='\r') {++i;continue;}
        if(c=='\t') glyph="    ";
        else if(c<32 && c!='\n') return false;
        else if(utf8) {
            size=c<0x80 ? 1:c<0xe0 ? 2:c<0xf0 ? 3:4;
            if(i+size>static_cast<std::size_t>(length)) return false;
            glyph.assign(bytes.data()+i,size);
        } else {
            wchar_t wide=0;char encoded[4]{};
            if(MultiByteToWideChar(1251,0,bytes.data()+i,1,&wide,1)!=1) return false;
            const int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,&wide,1,encoded,4,nullptr,nullptr);
            if(n<=0) return false;glyph.assign(encoded,n);
        }
        if(result.spans.empty() || result.spans.back().color!=color) result.spans.push_back({{},color});
        result.spans.back().text+=glyph;i+=size;
    }
    result.available=!result.spans.empty();output=std::move(result);return output.available;
}
bool readHudLayout(const Memory& memory,const ClientLayout& layout,HudLayout& output) noexcept {
    output={};
    std::array<std::uint32_t,2> windows{};
    if(!read(memory,layout.windows,windows) || windows[1]>256) return false;
    std::array<std::uint32_t,256> pointers{};
    if(windows[1] && !memory.read(windows[0],std::as_writable_bytes(std::span(pointers).first(windows[1])))) return false;
    std::array<std::int32_t,4> viewport{},status{},buffs{},chat{},taskbar{};
    for(std::uint32_t i=0;i<windows[1];++i) {
        std::uint32_t id=0;
        if(!pointers[i] || !read(memory,pointers[i]+0x30,id)) continue;
        auto* target=id==0x64 ? &viewport : id==0x241 ? &status : id==0x255 ? &buffs : id==0x382 ? &chat : id==0x3aa ? &taskbar : nullptr;
        if(target) read(memory,pointers[i]+0x58,*target);
    }
    if(viewport[0]!=0 || viewport[1]!=0 || viewport[2]<64 || viewport[3]<64 || viewport[2]>16384 || viewport[3]>16384) return false;
    const auto width=viewport[2],height=viewport[3];
    auto valid=[&](const auto& r){return r[0]>=0 && r[1]>=0 && r[2]>r[0] && r[3]>r[1] && r[2]<=width && r[3]<=height;};
    std::int32_t top=0,bottom=height;
    for(const auto& r:{status,buffs}) if(valid(r) && r[0]<width/4 && r[1]<height/2) top=std::max(top,r[3]);
    if(!top) return false;
    for(const auto& r:{chat,taskbar}) if(valid(r) && r[0]<width/4 && r[1]>height/2) bottom=std::min(bottom,r[1]);
    if(top>=bottom) return false;
    output={static_cast<std::uint32_t>(width),static_cast<std::uint32_t>(height),
        static_cast<std::uint32_t>(top),static_cast<std::uint32_t>(bottom),true};
    return true;
}
OnlineGift readOnlineGift(const Memory& memory,const ClientLayout& layout) noexcept {
    constexpr std::uint32_t worldAppletId=0x39f;
    std::uint32_t player=0,type=0,deleted=0,character=0,world=0,vtable=0,id=0;
    if(!layout.onlineGiftWorld || !layout.onlineGiftWorldVtable ||
       !read(memory,layout.player,player) || player<0x10000 || player>UINT32_MAX-0x324 ||
       !read(memory,player+4,deleted) || (deleted&1) || !read(memory,player+0x170,type) || type!=5 ||
       !read(memory,player+0x320,character) || !character ||
       !read(memory,layout.onlineGiftWorld,world) || world<0x10000 || world>UINT32_MAX-0x10d8 ||
       !read(memory,world,vtable) || vtable!=layout.onlineGiftWorldVtable ||
       !read(memory,world+0x30,id) || id!=worldAppletId) return {};

    // The world HUD owns up to ten shortcut buttons. The gift has its own entry key.
    struct Shortcut { std::uint32_t window,key; };
    constexpr std::uint32_t giftKey=0x7fff0001;
    std::array<std::uint32_t,2> range{};
    std::array<Shortcut,10> shortcuts{};
    if(!read(memory,world+(layout.expandedWindows ? 0x10bc:0x109c),range) || range[0]<0x10000 || range[1]<range[0] ||
       (range[1]-range[0])%sizeof(Shortcut) || range[1]-range[0]>sizeof(shortcuts)) return {};
    const auto count=(range[1]-range[0])/sizeof(Shortcut);
    if(count && !memory.read(range[0],std::as_writable_bytes(std::span(shortcuts).first(count)))) return {};
    const auto end=shortcuts.begin()+count;
    const auto button=std::find_if(shortcuts.begin(),end,[](const Shortcut& entry){return entry.key==giftKey;});
    std::array<std::uint32_t,4> gift{}; // availability, native deadline, item ID, quantity
    if(!read(memory,world+(layout.expandedWindows ? 0x10c8:0x10a8),gift)) return {};
    if(!gift[0] || !gift[2] || gift[2]==UINT32_MAX || !gift[3] || gift[3]>INT32_MAX)
        return {OnlineGift::State::Waiting,character};
    if(button==end) return {};
    const auto icon=button->window;
    std::uint32_t parent=0;
    if(icon<0x10000 || icon>UINT32_MAX-0x88 || !read(memory,icon+0x18,parent) || parent!=world) return {};

    OnlineGift result{OnlineGift::State::Ready,character,gift[2],gift[3]};
    std::uint8_t worldVisible=0,iconVisible=0;
    std::uint32_t style=0;
    std::array<std::int32_t,4> rect{},viewport{};
    std::array<std::int32_t,2> origin{};
    if(!read(memory,world+0x34,worldVisible) || !worldVisible ||
       !read(memory,icon+0x34,iconVisible) || !iconVisible ||
       !read(memory,icon+0x40,style) || !(style&0x20000) ||
       !read(memory,world+0x78,viewport) || viewport[0]!=0 || viewport[1]!=0 ||
       viewport[2]<64 || viewport[3]<64 || viewport[2]>16384 || viewport[3]>16384 ||
       !read(memory,world+((style&0x4000000) ? 0x78 : 0x88),origin) ||
       !read(memory,icon+0x78,rect)) return result;
    // Child rectangles are relative to the parent's frame or client origin.
    const auto left=std::int64_t(rect[0])+origin[0],top=std::int64_t(rect[1])+origin[1];
    const auto right=std::int64_t(rect[2])+origin[0],bottom=std::int64_t(rect[3])+origin[1];
    if(left>=0 && top>=0 && right>left && bottom>top && right<=viewport[2] && bottom<=viewport[3]) {
        result.bounds={static_cast<std::int32_t>(left),static_cast<std::int32_t>(top),
                       static_cast<std::int32_t>(right),static_cast<std::int32_t>(bottom)};
        result.width=viewport[2];result.height=viewport[3];
    }
    return result;
}
std::uint64_t shopSellerIdentity(const Memory& memory,std::uint32_t owner) noexcept {
    std::uint32_t character=0,marker=0,actor=0;
    if(owner<0x10000 || owner>UINT32_MAX-0x324 || !read(memory,owner+0x320,character)) return 0;
    if(character && character!=UINT32_MAX) return character;
    // The native offline trader is a non-player mover with the character
    // sentinel, while its confirmed shop response still identifies its actor.
    if(!read(memory,owner+0x31c,marker) || marker || !read(memory,owner+0x2d4,actor) || !actor || actor==UINT32_MAX) return 0;
    return ShopActorSellerTag|actor;
}
ShopSign readShopSign(const Memory& memory,std::uint32_t owner,const ShopVisits* visited) noexcept {
    ShopSign shop;
    std::uint32_t flags=0,type=0;
    // The actor's native shop name uses a 16-byte inline buffer or a heap pointer.
    struct Title { std::array<char,16> storage; std::uint32_t length,capacity; } name{};
    if(owner<0x10000 || owner>UINT32_MAX-0xc50 ||
       !(shop.seller=shopSellerIdentity(memory,owner)) ||
       (visited && !visited->hasSeller(shop.seller)) || !read(memory,owner+4,flags) || (flags&1) ||
       !read(memory,owner+0x170,type) || type!=5 || !read(memory,owner+0x16c,shop.world) || !shop.world ||
       !read(memory,owner+0xc38,name) || !name.length || name.length>=shop.title.size() || name.length>name.capacity) return {};
    auto text=std::span(shop.title).first(name.length+1);
    if(name.capacity<=15) std::copy_n(name.storage.begin(),text.size(),text.begin());
    else {
        std::uint32_t pointer=0;
        std::memcpy(&pointer,name.storage.data(),sizeof pointer);
        if(pointer<0x10000 || pointer>UINT32_MAX-text.size() || !memory.read(pointer,std::as_writable_bytes(text))) return {};
    }
    if(text.back() || std::find(text.begin(),text.end()-1,'\0')!=text.end()-1) return {};
    return shop;
}
ShopSign readShopBoard(const Memory& memory,std::uint32_t address,const ShopVisits* visited) noexcept {
    std::uint32_t owner=0;
    if(address<0x10000 || address>UINT32_MAX-0x7c || !read(memory,address+0x78,owner)) return {};
    return readShopSign(memory,owner,visited);
}
ShopBrowse readShopBrowse(const Memory& memory,const ClientLayout& layout) noexcept {
    ShopBrowse browse;
    std::uint32_t player=0,type=0,flags=0,seller=0,active=0;
    if(!layout.shops.boards || !read(memory,layout.player,player) || player<0x10000 || player>UINT32_MAX-0xc30 ||
       !read(memory,player+4,flags) || (flags&1) || !read(memory,player+0x170,type) || type!=5 ||
       !read(memory,player+0x320,browse.character) || !browse.character || browse.character==UINT32_MAX ||
       !read(memory,player+0x16c,browse.world) || !browse.world) return {};
    // The server's successful inventory response sets this seller ID. The
    // window owner alone can still refer to a pending request or your own shop.
    if(!read(memory,layout.shops.activePlayer,active) || active!=player ||
       !read(memory,active+0xc2c,seller) || !seller || seller==UINT32_MAX) return browse;
    std::array<std::uint32_t,2> windows{};
    std::array<std::uint32_t,256> handles{};
    if(!read(memory,layout.windows,windows) || windows[1]>handles.size() ||
       !windows[1] || !memory.read(windows[0],std::as_writable_bytes(std::span(handles).first(windows[1])))) return browse;
    std::uint32_t owner=0;
    for(const auto window:std::span(handles).first(windows[1])) {
        std::uint32_t vtable=0,id=0;
        std::uint8_t visible=0;
        if(window<0x10000 || window>UINT32_MAX-0x11c8 || !read(memory,window,vtable) || vtable!=layout.shops.vendorVtable ||
           !read(memory,window+0x30,id) || id!=0x24f || !read(memory,window+0x34,visible) || !visible ||
           !read(memory,window+(layout.expandedWindows ? 0x11c4:0x11a4),owner) || owner<0x10000 || owner==player || owner>UINT32_MAX-0x324) continue;
        std::uint32_t actor=0,world=0;
        if(!read(memory,owner+4,flags) || (flags&1) || !read(memory,owner+0x170,type) || type!=5 ||
           !read(memory,owner+0x2d4,actor) || actor!=seller || !read(memory,owner+0x16c,world) || world!=browse.world) continue;
        browse.window=window;
        browse.actor=seller;
        browse.sign=readShopSign(memory,owner);
        return browse;
    }
    return browse;
}
std::uint32_t shopBoardForDraw(const Memory& memory,const ClientLayout::Shops& shops,const ShopDrawOrigin& origin) noexcept {
    if(!shops.textReturn) return 0;
    auto isGlyphReturn=[&](std::uintptr_t address) {
        return address && (address==shops.drawReturns[0] || address==shops.drawReturns[1]);
    };
    auto boardFromFont=[&](std::uintptr_t fontFrame) -> std::uint32_t {
        if(fontFrame<0x10000 || fontFrame>UINT32_MAX-8 || (fontFrame&3)) return 0;
        // The font reuses its text argument slot for the vertex buffer. Read
        // the original object from the verified text caller's saved local.
        std::array<std::uint32_t,2> font{};
        if(!read(memory,static_cast<std::uint32_t>(fontFrame),font) || font[1]!=shops.fontReturn ||
           font[0]<=fontFrame || font[0]-fontFrame>4096 || font[0]>UINT32_MAX-8 || (font[0]&3)) return 0;
        std::uint32_t textReturn=0,board=0;
        return read(memory,font[0]+4,textReturn) && textReturn==shops.textReturn &&
            read(memory,font[0]-0x38,board) ? board : 0;
    };
    if(isGlyphReturn(origin.returnAddress)) return boardFromFont(origin.fontFrame);

    // A graphics proxy can omit frame pointers. The game's x86 font routine
    // registers an active SEH record at EBP-0xc, above its DrawPrimitive
    // return slot at EBP-0x70. Validate the live call and its arguments there.
    constexpr std::uint32_t recordToDraw=0x70-0xc,recordToFont=0xc;
    constexpr std::uint32_t triangleList=4;
    if(!shops.fontHandler || !origin.primitiveCount || origin.stackLimit<0x10000 ||
       origin.stackBase<=origin.stackLimit) return 0;
    auto record=origin.exceptionHead;
    for(unsigned depth=0;depth<16;++depth) {
        if(record<origin.stackLimit || record>=origin.stackBase || origin.stackBase-record<8 || (record&3)) break;
        std::array<std::uint32_t,2> entry{};
        if(!read(memory,record,entry)) break;
        if(entry[1]==shops.fontHandler) {
            std::array<std::uint32_t,5> draw{};
            if(record-origin.stackLimit<recordToDraw || origin.stackBase-record<recordToFont+8 ||
               !read(memory,record-recordToDraw,draw) || !isGlyphReturn(draw[0]) ||
               draw[2]!=triangleList || draw[3]!=0 || draw[4]!=origin.primitiveCount) return 0;
            return boardFromFont(record+recordToFont);
        }
        if(entry[0]<=record) break;
        record=entry[0];
    }
    return 0;
}
bool decodeMainInventoryUpdate(std::span<const std::byte> packet,std::uint32_t& slot) noexcept {
    if(packet.size()<15) return false;
    const auto kind=std::to_integer<unsigned>(packet[2]);
    std::uint32_t container=0;
    for(unsigned i=0;i<4;++i) container|=std::to_integer<std::uint32_t>(packet[11+i])<<(8*i);
    // Both native cases set the stack count, including full deletion at zero.
    if((kind!=0 && kind!=8) || container!=1) return false;
    slot=std::to_integer<std::uint32_t>(packet[1]); return true;
}
bool readMainInventorySlot(const Memory& memory,const ClientLayout& layout,std::uint32_t slot,InventorySlot& output) noexcept {
    InventorySlot result; std::uint32_t flags=0,type=0,capacity=0;
    if(!read(memory,layout.player,result.player) || result.player<0x10000 ||
       std::uint64_t(result.player)+0xa10>UINT32_MAX ||
       !read(memory,result.player+4,flags) || (flags&1) ||
       !read(memory,result.player+0x170,type) || type!=5 ||
       !read(memory,result.player+0x2d4,result.owner) || !result.owner ||
       !read(memory,result.player+0x320,result.character) || !result.character ||
       !read(memory,result.player+0xa0c,result.container) || result.container!=result.player+0x664 ||
       !read(memory,result.container+0xc,capacity) || capacity>1024 || slot>=capacity ||
       !read(memory,result.container+0x10,result.storage) || result.storage<0x10000) return false;
    const auto record=std::uint64_t(result.storage)+std::uint64_t(slot)*0xc8;
    if(record+0x72>UINT32_MAX) return false;
    result.record=static_cast<std::uint32_t>(record); result.index=slot;
    if(!read(memory,result.record+8,result.itemId) || !read(memory,result.record+0x70,result.quantity)) return false;
    // Clear() leaves the old quantity bytes behind; an empty ID owns no items.
    if(!result.itemId) result.quantity=0;
    else if(!result.quantity || result.quantity>INT16_MAX) return false;
    output=result; return true;
}
bool confirmedInventoryChange(const InventorySlot& before,const InventorySlot& after,Change& output) noexcept {
    if(!before.player || !before.owner || !before.character || !before.container || !before.storage || !before.record ||
       !before.itemId || !before.quantity || before.quantity>INT16_MAX ||
       before.player!=after.player || before.owner!=after.owner || before.character!=after.character ||
       before.container!=after.container || before.storage!=after.storage || before.index!=after.index || before.record!=after.record ||
       (after.itemId && (after.itemId!=before.itemId || !after.quantity || after.quantity>INT16_MAX))) return false;
    const auto quantity=after.itemId ? after.quantity : 0;
    if(before.quantity==quantity) return false;
    Change result; result.kind=ChangeKind::Item; result.itemId=before.itemId;
    result.gain=quantity>before.quantity;
    result.amount=result.gain ? quantity-before.quantity : before.quantity-quantity;
    output=result; return true;
}
bool decodeRandomOptionUpdate(std::span<const std::byte> packet,RandomOptionUpdate& output) noexcept {
    if(packet.size()<10 || packet[1]!=std::byte{10}) return false;
    RandomOptionUpdate result;
    result.slot=std::to_integer<std::uint8_t>(packet[0]);
    for(unsigned i=0;i<8;++i) result.option|=std::to_integer<std::uint64_t>(packet[i+2])<<(8*i);
    output=result;
    return true;
}
bool readTouchTarget(const Memory& memory,const ClientLayout& layout,std::uint32_t player,std::uint32_t character,
    std::uint8_t slot,TouchTarget& output) noexcept {
    std::uint32_t current=0,capacity=0,storage=0;
    if(!character || player<0x10000 || player>UINT32_MAX-0xa30 || !read(memory,layout.player,current) || player!=current ||
       !read(memory,player+0xa28,capacity) || capacity>1024 || slot>=capacity ||
       !read(memory,player+0xa2c,storage) || storage<0x10000) return false;
    const auto address=std::uint64_t(storage)+std::uint64_t(slot)*0xc8;
    if(address+0x88>UINT32_MAX) return false;
    TouchTarget result{player,character,static_cast<std::uint32_t>(address)};
    if(!read(memory,result.record+8,result.itemId) || !result.itemId) return false;
    output=result;
    return true;
}
bool readAppliedOptionPart(const Memory& memory,const ClientLayout& layout,const TouchTarget& target,std::uint64_t option,
    std::uint32_t& part) noexcept {
    std::uint32_t property=0;
    std::uint64_t applied=0;
    return read(memory,target.record+0x80,applied) && applied==option &&
        readItemProperty(memory,layout,target.itemId,property) && property<=UINT32_MAX-0xac &&
        read(memory,property+0xa8,part);
}
namespace {
constexpr unsigned OptionSlotBits=18;
constexpr auto OptionSlotMask=(UINT64_C(1)<<OptionSlotBits)-1;
constexpr auto OptionSlotsMask=(UINT64_C(1)<<(3*OptionSlotBits))-1;
constexpr auto DisabledOption=UINT64_C(1)<<61;

template<class Property,std::size_t Tiers,std::size_t Count>
bool decodeOptionRoll(std::uint64_t packed,const std::array<unsigned,Count>& attributeIds,
    const std::array<OptionBonus<Tiers>,Count>& bonuses,OptionRoll<Property>& output) noexcept {
    if(packed&0x200) return false;
    const auto attribute=static_cast<unsigned>((packed>>10)&0x7f);
    const auto entry=std::find(attributeIds.begin(),attributeIds.end(),attribute);
    if(entry==attributeIds.end()) return false;
    const auto index=static_cast<std::size_t>(entry-attributeIds.begin());
    int value=static_cast<int>(packed&0x1ff);
    if(attribute==24) { // Native attack-speed bonuses use 20 units per percentage point.
        if(value%20) return false;
        value/=20;
    }
    const auto& values=bonuses[index].values;
    const auto tier=std::find(values.begin(),values.end(),value);
    if(tier==values.end()) return false;
    output={static_cast<Property>(index),static_cast<std::size_t>(tier-values.begin())};
    return true;
}
}
bool decodeTouch(std::uint32_t part,std::uint64_t option,TouchRoll& output) noexcept {
    // Match the supported client's blessing category (costume pieces, mask, cape and wings).
    if(part!=8 && part!=12 && part!=26 && part!=27 && part!=28 && part!=29 && part!=31) return false;
    const auto packed=(option>>8)&OptionSlotsMask;
    if((option&DisabledOption) || packed>>OptionSlotBits) return false;
    constexpr std::array attributeIds{1u,2u,3u,4u,9u,77u,11u,24u,79u,66u,52u,36u,75u,54u,53u};
    return decodeOptionRoll(packed,attributeIds,TouchBonuses,output);
}
bool decodeAwakening(std::uint32_t part,std::uint64_t option,AwakeningResult& output) noexcept {
    // Native equipment awakening category, separate from blessings and pets.
    if(part!=2 && part!=4 && part!=5 && part!=6 && part!=10 && part!=11) return false;
    if(option&DisabledOption) return false;
    constexpr std::array attributeIds{1u,2u,3u,4u,9u,77u,11u,24u,26u,83u,35u,36u,37u,75u};
    AwakeningResult result;
    for(auto packed=(option>>8)&OptionSlotsMask;packed;packed>>=OptionSlotBits) {
        if(!decodeOptionRoll(packed&OptionSlotMask,attributeIds,AwakeningBonuses,result.rolls[result.count])) return false;
        ++result.count;
    }
    if(!result.count) return false;
    output=result;
    return true;
}
bool experienceDifference(const Memory& memory,const ClientLayout& layout,std::uint32_t beforeLevel,std::uint64_t beforeXp,
    std::uint32_t afterLevel,std::uint64_t afterXp,Change& output) noexcept {
    std::uint64_t beforeRequired=0,afterRequired=0;
    if(!threshold(memory,layout,beforeLevel,beforeRequired) || !threshold(memory,layout,afterLevel,afterRequired) ||
       beforeXp>=beforeRequired || afterXp>=afterRequired) return false;
    auto low=beforeXp,high=afterXp;
    for(auto level=std::min(beforeLevel,afterLevel);level<std::max(beforeLevel,afterLevel);++level) {
        std::uint64_t needed=0;
        if(!threshold(memory,layout,level,needed) || !add(beforeLevel<afterLevel ? high : low,needed)) return false;
    }
    const auto percentage=static_cast<double>((static_cast<long double>(afterLevel)+static_cast<long double>(afterXp)/afterRequired-
        beforeLevel-static_cast<long double>(beforeXp)/beforeRequired)*100);
    if(!std::isfinite(percentage)) return false;
    Change result;result.kind=ChangeKind::Experience;result.gain=high>=low;
    result.amount=result.gain ? high-low : low-high;result.percent=std::abs(percentage);result.percentKnown=true;
    output=result; return true;
}
Status ProgressTracker::observe(const Memory& memory, const ClientLayout& layout, const RawSample& raw, Sample& output) noexcept {
    auto candidate = *this;
    if(!raw.playerId || !raw.requiredXp || raw.xp >= raw.requiredXp || raw.level == 0 || raw.level >= MaxLevel) return Status::InvalidData;
    const auto key = raw.characterId ? raw.characterId : raw.playerId;
    const auto previousKey = candidate.previous_.characterId ? candidate.previous_.characterId : candidate.previous_.playerId;
    if(!candidate.previous_.playerId || previousKey != key) {
        if(candidate.generation_ == UINT64_MAX) return Status::Overflow;
        ++candidate.generation_; candidate.gained_ = candidate.lost_ = 0; candidate.percent_ = 0;
    } else {
        const auto& before = candidate.previous_;
        std::uint64_t low = before.xp, high = raw.xp;
        if(before.level <= raw.level) {
            for(auto level = before.level; level < raw.level; ++level) {
                std::uint64_t needed = 0;
                if(!threshold(memory, layout, level, needed) || !add(high, needed)) return Status::InvalidData;
            }
        } else {
            for(auto level = raw.level; level < before.level; ++level) {
                std::uint64_t needed = 0;
                if(!threshold(memory, layout, level, needed) || !add(low, needed)) return Status::InvalidData;
            }
        }
        if(high >= low) {
            if(!add(candidate.gained_, high - low)) return Status::Overflow;
            if(high != low) {
                const long double oldPosition = before.level + static_cast<long double>(before.xp) / before.requiredXp;
                const long double newPosition = raw.level + static_cast<long double>(raw.xp) / raw.requiredXp;
                const auto percent = static_cast<double>((newPosition - oldPosition) * 100);
                if(percent < 0 || !std::isfinite(percent) || !std::isfinite(candidate.percent_ + percent)) return Status::InvalidData;
                candidate.percent_ += percent;
            }
        } else if(!add(candidate.lost_, low - high)) return Status::Overflow;
    }
    candidate.previous_ = raw;
    Sample result;
    result.generation = candidate.generation_;
    result.characterId=raw.characterId;
    result.known = Experience | Progress | LevelTarget | XpPercent;
    result.level = raw.level; result.xpIntoLevel = raw.xp; result.xpForLevel = raw.requiredXp;
    result.experience = candidate.gained_; result.experienceLost = candidate.lost_;
    result.experiencePercent = candidate.percent_;
    result.levelProgress = static_cast<double>(raw.xp) / static_cast<double>(raw.requiredXp);
    result.experienceToNextLevel = static_cast<double>(raw.requiredXp - raw.xp);
    if(raw.farmKnown) {
        result.known |= Damage | Money | Kills;
        result.damage = raw.damage; result.penya = raw.penya; result.killedMobs = raw.kills;
    }
    *this = candidate; output = result; return Status::Ok;
}
void EventTotals::reset(std::uint32_t playerId) noexcept {
    playerId_ = playerId; sample_ = {}; sequence_=0;
    mobs_={}; mobCount_=mobCursor_=0;
    sample_.changesComplete=playerId!=0;
    if(playerId) sample_.known = Damage | IncomingDamage | Money | MoneySpent | Experience | XpPercent | Kills | Hits | Misses | Criticals | Peak | Loot |
        IncomingHits | Dodges | Blocks | IncomingAttempts | OutgoingOutcomes;
}
void EventTotals::switchObjectId(std::uint32_t id) noexcept {
    if(id!=playerId_) {
        mobs_={}; mobCount_=mobCursor_=0;
        sample_.mobDamage=0; sample_.mobId=0; sample_.mobDamageKnown=false;
        sample_.lastHitDamage=0; sample_.lastHitKnown=false;
    }
    playerId_=id;
}
bool EventTotals::attack(const Attack& event) noexcept {
    if(!playerId_ || !event.victim || !event.attacker) return false;
    if(event.damage < 0 || (event.victim != playerId_ && event.attacker != playerId_)) return true;
    const bool parried = (event.flags & AttackParry) != 0;
    // Native PARRY precedes miss. Partial BLOCK is a separate effect, emitted
    // before the miss/critical branches, and can coexist with a damaging crit.
    // The conditional outcome (0x400) displays a miss only for zero damage.
    const bool conditional = (event.flags & 0x400) != 0;
    const bool missed = !parried && (conditional ? event.damage == 0 : (event.flags & AttackMiss) != 0);
    const bool blocked = !missed && (event.flags & AttackBlock) != 0;
    if(missed && event.damage) return false;
    auto next = sample_;
    if(event.attacker == playerId_ && event.victim != playerId_) {
        if(!add(next.damage, event.damage)) return false;
        next.lastHitDamage=static_cast<std::uint64_t>(event.damage); next.lastHitKnown=true;
        if(missed) { if(!add(next.missedHits, 1)) return false; }
        else {
            if(!add(next.hits, 1)) return false;
            if(!event.criticalKnown) {
                if(!add(next.unknownOutcomeHits,1)) return false;
            } else {
                if((event.flags & AttackCritical) && !add(next.criticalHits, 1)) return false;
                if(blocked && !add(next.blockedHits,1)) return false;
            }
            next.peakHit = std::max(next.peakHit, std::uint64_t(event.damage));
        }
        if(event.killedMonster && !add(next.killedMobs, 1)) return false;
        if(event.killedMonster && event.death.actor==event.victim && event.death.monster &&
           next.monsterDeathCount<next.monsterDeaths.size())next.monsterDeaths[next.monsterDeathCount++]=event.death;
        if(!event.criticalKnown) next.known &= ~Criticals;
    }
    if(event.victim == playerId_ && event.attacker != playerId_) {
        if(!add(next.incomingDamage, event.damage) || !add(next.incomingAttempts, 1)) return false;
        if(missed) { if(!add(next.dodges, 1)) return false; }
        else if(!add(next.incomingHits, 1)) return false;
        if(blocked && !add(next.blocks, 1)) return false;
    }
    if(event.attacker==playerId_ && event.victim!=playerId_) {
        if(event.victimKindKnown && event.victimIsNpc) {
            std::size_t index=0;
            while(index<mobCount_ && mobs_[index].id!=event.victim) ++index;
            MobTotal mob=index<mobCount_ && !mobs_[index].finished ? mobs_[index] : MobTotal{event.victim};
            if(!add(mob.damage,event.damage)) return false;
            mob.finished=event.killedMonster;
            if(index==mobCount_) {
                if(mobCount_<mobs_.size()) ++mobCount_;
                else {index=mobCursor_;mobCursor_=(mobCursor_+1)%mobs_.size();}
            }
            mobs_[index]=mob;
            next.mobDamage=mob.damage; next.mobId=mob.id; next.mobDamageKnown=true;
        } else {
            next.mobDamage=0; next.mobId=0; next.mobDamageKnown=false;
        }
    }
    sample_ = next; return true;
}
bool EventTotals::receipt(std::uint32_t itemId, std::uint32_t quantity) noexcept {
    if(!playerId_ || !itemId || !quantity) return false;
    for(std::uint32_t i = 0; i < sample_.lootItems; ++i)
        if(sample_.loot[i].itemId == itemId) {
            if(quantity>UINT64_MAX-sample_.loot[i].quantity || !change(ChangeKind::Item,itemId,quantity,true)) return false;
            sample_.loot[i].quantity+=quantity; return true;
        }
    if(sample_.lootItems == sample_.loot.size()) return false;
    if(!change(ChangeKind::Item,itemId,quantity,true)) return false;
    sample_.loot[sample_.lootItems++] = {itemId, quantity}; return true;
}
bool EventTotals::money(std::uint32_t previous, std::uint32_t current) noexcept {
    if(!playerId_ || previous > INT32_MAX || current > INT32_MAX) return false;
    if(current==previous) return true;
    const bool gain=current>previous;
    const auto amount=gain ? current-previous : previous-current;
    const bool earned=gain && amount!=100000000;
    if(earned && amount>UINT64_MAX-sample_.penya) return false;
    if(!gain && amount>UINT64_MAX-sample_.penyaSpent) return false;
    if(!change(ChangeKind::Penya,0,amount,gain)) return false;
    // Match the client's farm counter: converting one perin is not new income.
    if(earned) sample_.penya+=amount;
    if(!gain) sample_.penyaSpent+=amount;
    return true;
}
bool EventTotals::change(ChangeKind kind,std::uint64_t id,std::uint64_t amount,bool gain) noexcept {
    if(!amount || sequence_==UINT64_MAX || sample_.changeCount==sample_.changes.size()) return false;
    auto& entry=sample_.changes[sample_.changeCount++];
    entry={}; entry.sequence=++sequence_; entry.kind=kind; entry.itemId=id; entry.amount=amount; entry.gain=gain;
    return true;
}
bool EventTotals::inventory(std::uint32_t itemId,std::uint32_t previous,std::uint32_t current) noexcept {
    if(!playerId_ || !itemId) return false;
    if(previous==current) return true;
    return current>previous ? receipt(itemId,current-previous) : change(ChangeKind::Item,itemId,previous-current,false);
}
bool EventTotals::experience(std::uint64_t amount,bool gain,double percent) noexcept {
    if(!playerId_ || !amount || !std::isfinite(percent) || percent<0) return false;
    auto& total=gain ? sample_.experience : sample_.experienceLost;
    if(amount>UINT64_MAX-total || (gain && !std::isfinite(sample_.experiencePercent+percent))) return false;
    if(!change(ChangeKind::Experience,0,amount,gain)) return false;
    total+=amount;if(gain)sample_.experiencePercent+=percent;
    auto& event=sample_.changes[sample_.changeCount-1];event.percent=percent;event.percentKnown=true;
    return true;
}
}
