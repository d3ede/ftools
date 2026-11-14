#pragma once
#include <charconv>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <array>
namespace ftools {
inline constexpr size_t UpdateManifestLimit = 16384;
inline constexpr uint64_t UpdateArchiveLimit = 64 * 1024 * 1024;
struct UpdateManifest {
    std::string version, archive, sha256, notesEn, notesRu;
    uint64_t bytes=0;
};
inline std::optional<uint32_t> updateVersion(std::string_view value) {
    if(value.size()<2 || value.front()!='t' || value[1]=='0') return {};
    uint32_t number=0;
    auto [end,error]=std::from_chars(value.data()+1,value.data()+value.size(),number);
    if(error!=std::errc{} || end!=value.data()+value.size() || !number) return {};
    return number;
}
inline bool updateHttpsUrl(std::string_view value) {
    if(!value.starts_with("https://") || value.size()>2048) return false;
    const auto start=size_t(8), slash=value.find('/',start);
    if(slash==std::string_view::npos || slash==start) return false;
    // Deliberately narrow release URLs: no credentials, fragments, escapes in
    // authority, whitespace or alternate ports. Percent escapes in paths work.
    for(size_t i=0;i<value.size();++i) {
        const auto c=static_cast<unsigned char>(value[i]);
        if(c<=32 || c>=127 || c=='#' || c=='\\' || c=='@') return false;
        if(i>=start && i<slash && !((c>='a' && c<='z') || (c>='A' && c<='Z') ||
            (c>='0' && c<='9') || c=='.' || c=='-')) return false;
    }
    return true;
}
inline bool updateDownloadUrl(std::string_view value) {
    if(!updateHttpsUrl(value)) return false;
    return value.starts_with("https://github.com/d3ede/ftools/releases/") ||
        value.starts_with("https://release-assets.githubusercontent.com/") ||
        value.starts_with("https://objects.githubusercontent.com/");
}
inline std::string updateArchiveUrl(std::string_view version) {
    return "https://github.com/d3ede/ftools/releases/download/"+std::string(version)+"/FTools-"+std::string(version)+"-win32.zip";
}
// Small, strict UTF-8 key=value protocol. No filesystem paths or executable
// commands are accepted. Validation does not authenticate an archive's bytes.
inline std::optional<UpdateManifest> parseUpdateManifest(std::string_view body) {
    if(body.empty() || body.size()>UpdateManifestLimit) return {};
    if(body.starts_with("\xef\xbb\xbf")) body.remove_prefix(3);
    // Validate UTF-8, rejecting controls, overlong forms and surrogate codepoints.
    for(size_t i=0;i<body.size();) {
        const auto c=static_cast<unsigned char>(body[i++]);
        if(c<128) { if((c<32 && c!='\r' && c!='\n') || c==127) return {}; continue; }
        unsigned count=0, code=0, minimum=0;
        if(c>=0xc2 && c<=0xdf) { count=1; code=c&31; minimum=0x80; }
        else if(c>=0xe0 && c<=0xef) { count=2; code=c&15; minimum=0x800; }
        else if(c>=0xf0 && c<=0xf4) { count=3; code=c&7; minimum=0x10000; }
        else return {};
        if(i+count>body.size()) return {};
        while(count--) { auto next=static_cast<unsigned char>(body[i++]); if((next&0xc0)!=0x80) return {}; code=(code<<6)|(next&63); }
        if(code<minimum || code>0x10ffff || (code>=0xd800 && code<=0xdfff) || (code>=0x80 && code<=0x9f)) return {};
    }
    constexpr std::array<std::string_view,7> keys={"schema","version","archive","bytes","sha256","notes.en","notes.ru"};
    std::array<std::string_view,7> values{};
    std::array<bool,7> seen{};
    while(!body.empty()) {
        auto end=body.find('\n'); auto line=body.substr(0,end);
        body=end==std::string_view::npos ? std::string_view{} : body.substr(end+1);
        if(line.ends_with('\r')) line.remove_suffix(1);
        if(line.empty()) continue;
        if(line.find('\r')!=std::string_view::npos) return {};
        auto split=line.find('='); if(split==std::string_view::npos) return {};
        size_t field=0; while(field<keys.size() && keys[field]!=line.substr(0,split)) ++field;
        if(field==keys.size() || seen[field]) return {};
        seen[field]=true; values[field]=line.substr(split+1);
    }
    for(bool present:seen) if(!present) return {};
    if(values[0]!="1" || !updateVersion(values[1]) || !updateHttpsUrl(values[2])) return {};
    uint64_t bytes=0;
    auto [end,error]=std::from_chars(values[3].data(),values[3].data()+values[3].size(),bytes);
    if(error!=std::errc{} || end!=values[3].data()+values[3].size() || bytes<512 || bytes>UpdateArchiveLimit) return {};
    if(values[4].size()!=64) return {};
    for(char c:values[4]) if(!((c>='0' && c<='9') || (c>='a' && c<='f'))) return {};
    if(values[5].empty() || values[6].empty() || values[5].size()>4096 || values[6].size()>4096) return {};
    return UpdateManifest{std::string(values[1]),std::string(values[2]),std::string(values[4]),
        std::string(values[5]),std::string(values[6]),bytes};
}
}
