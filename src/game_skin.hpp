#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string_view>
#include <string>
#include <vector>

namespace ftools {
enum class GameSkin { Homesickness, Original, Gold, Mint };
constexpr GameSkin validGameSkin(int value) {
    return value>=0 && value<=3 ? static_cast<GameSkin>(value):GameSkin::Homesickness;
}
constexpr std::string_view gameSkinKey(GameSkin skin) {
    constexpr std::array keys{"homesickness","original","gold","mint"};
    return keys[static_cast<unsigned>(validGameSkin(static_cast<int>(skin)))];
}
constexpr bool skinUsesGoldLayout(GameSkin skin) {return skin==GameSkin::Gold || skin==GameSkin::Mint;}
inline constexpr std::array skinNativeChatArt{"buttchatchat02.tga","buttchatwhisper.tga","buttchatshout.tga",
    "buttchattroupe.tga","buttchatguild.tga","buttchatfilter.tga","buttchatexit.tga","ftools-chatsystem-toggle.tga"};
struct SkinPalette {std::uint32_t edge,highlight,surface,ink;};
constexpr SkinPalette skinPalette(GameSkin skin) {
    switch(skin) {
    case GameSkin::Original:return {0xffb87554,0xffffd6b8,0xfffaf3eb,0xff352e2a};
    case GameSkin::Gold:return {0xffb49a50,0xfff0d579,0xb3000000,0xfff4f0e2};
    case GameSkin::Mint:return {0xff64c8a1,0xffa3edd3,0xb3101b16,0xffe6f4ec};
    default:return {0xff468fbc,0xffb8e3fc,0xfff7faff,0xff263a50};
    }
}
inline std::uint32_t skinMix(std::uint32_t a,std::uint32_t b,float amount) {
    std::uint32_t out=0;
    for(unsigned shift:{0u,8u,16u})out|=static_cast<unsigned>(std::lround(((a>>shift)&255)*(1-amount)+((b>>shift)&255)*amount))<<shift;
    return out;
}
// Original and Gold bypass this transform: they use original resource pixels.
// Only the independently authored Mint style changes colors.
inline std::uint32_t skinPixel(std::uint32_t pixel,GameSkin skin) {
    if(skin!=GameSkin::Mint || !(pixel>>24))return pixel;
    const auto alpha=pixel&0xff000000u,rgb=pixel&0xffffffu;
    if(rgb==0xff00ff)return pixel; // BMP color key
    const int r=(pixel>>16)&255,g=(pixel>>8)&255,b=pixel&255;
    const float light=(r*.2126f+g*.7152f+b*.0722f)/255.f;
    const int warm=std::min(r-b,2*(g-b));
    const int cool=std::min(b-r,b-g+12);
    const float amount=std::clamp((std::max(warm,cool)-3)/30.f,0.f,1.f);
    // Keep the bevel's luminance order, including dark and partially transparent
    // edge pixels. Switching dark chrome to white makes the contour look torn.
    const auto color=light<.64f ? skinMix(0x040a08,0x68bb9f,light/.64f)
                               : skinMix(0x68bb9f,0xd1f4e7,(light-.64f)/.36f);
    return alpha|skinMix(rgb,color,amount);
}
// Mint shares Gold's finished artwork and geometry. Recolor only warm metal;
// keep alpha, neutral glyph coverage and red/blue/green semantic colors intact.
inline std::uint32_t skinMintPixel(std::uint32_t pixel) {
    const int r=pixel>>16&255,g=pixel>>8&255,b=pixel&255;
    return std::min(r-b,2*(g-b))>3 ? skinPixel(pixel,GameSkin::Mint):pixel;
}
// Explicit resource families, never an indiscriminate recolor of game textures.
inline bool fixedWindowArt(std::string_view lower) {
    constexpr std::array names{
        "wndmessagebox.tga","wndcharacter2.tga","wndquicklist.bmp","wndshop.tga",
        "wndpvp.tga","wndinstantmsg.tga","wndcredit.tga","wndbeautyshop.tga",
        "wndupgradebase.tga","wndflyffshop_frame.tga","wnchangeskillasis.tga",
        "wnchangeskillmagi.tga","wnchangeskillmerc.tga","wndchangeface.tga",
        "wndselectchar.tga","wndqueryequip.tga","wndfontedit.tga","wndbeautyshop_ex.tga",
        "wndbeautyshopskin_ex.tga","wnddialogex.tga","wnddialog.tga",
        "wndcharacter.bmp","wndcharacter.tga"};
    return std::find(names.begin(),names.end(),lower)!=names.end();
}
// Only applet/menu artwork; item, spell and world textures are never candidates.
inline constexpr std::array skinMenuIcons{
    "icon_actionskill.dds", "icon_applet.dds", "icon_folder.dds", "icon_character.dds", "icon_inventory.dds",
    "icon_navigator.dds", "icon_logout.dds", "icon_quit.dds", "icon_skill.dds",
    "icon_bagbag.dds", "icon_troupe.dds", "icon_optvideo.dds", "icon_optsound.dds",
    "icon_citemmall.dds", "icon_chat.dds", "icon_messenger.dds", "icon_iconmessenger.dds",
    "icon_housing.dds", "icon_quest.dds", "icon_map.dds", "icon_style.dds",
    "icon_ability.dds", "icon_helperhelp.dds", "icon_helperfaq.dds", "icon_helpertip.dds",
    "icon_motion.dds", "icon_company.dds", "icon_couple.dds", "icon_status.dds",
    "icon_hunter_bag.tga", "icon_hunter_basefolder.tga", "icon_hunter_battlepass.tga", "icon_hunter_chest.tga", "icon_hunter_debug.tga", "icon_hunter_dpsmeter.tga", "icon_hunter_elementchanger.tga", "icon_hunter_ffa.tga", "icon_hunter_lastchats.tga", "icon_hunter_partyfinder.tga", "icon_hunter_petfilter.tga", "icon_hunter_privateshop.tga", "icon_hunter_recycle.tga", "icon_hunter_settings.tga", "icon_hunter_shopsearch.tga", "icon_hunter_teleporter.tga", "icon_hunter_wiki.tga"};
inline bool skinMenuIcon(std::string_view name) {
    if(name.size()==21 && name.starts_with("icon_cooltime_") && (name.ends_with(".dds") || name.ends_with(".tga"))) {
        const auto n=name.substr(14,3);if(std::all_of(n.begin(),n.end(),[](char c){return c>='0' && c<='9';}) &&
            (n[0]-'0')*100+(n[1]-'0')*10+n[2]-'0'<128)return true;
    }
    return std::find(skinMenuIcons.begin(),skinMenuIcons.end(),name)!=skinMenuIcons.end();
}
inline bool skinResource(std::string_view name) {
    std::string lower(name);
    for(auto& c:lower)if(c>='A' && c<='Z')c+=32;
    if(fixedWindowArt(lower) || lower=="wndnewcharacterwhite.tga" || lower=="wndnewcharacter01.tga" || lower=="wndchgelemitem.bmp" || lower=="wndelemitemblank.tga" || lower=="wndposttable.tga") return true;
    if(lower.starts_with("butitem") && lower.ends_with(".bmp") &&
       std::all_of(lower.begin(),lower.end()-4,[](char c){return (c>='a' && c<='z') || (c>='0' && c<='9');}))return true;
    if(lower.starts_with("butt") && (lower.ends_with(".bmp") || lower.ends_with(".tga")) &&
       std::all_of(lower.begin(),lower.end()-4,[](char c){return (c>='a' && c<='z') || (c>='0' && c<='9') || c=='_';}))return true;
    const auto numbered=[&](std::string_view prefix,std::string_view suffix) {
        if(!lower.starts_with(prefix) || !lower.ends_with(suffix))return false;
        const auto digits=std::string_view(lower).substr(prefix.size(),lower.size()-prefix.size()-suffix.size());
        return !digits.empty() && digits.size()<=3 && std::all_of(digits.begin(),digits.end(),[](char c){return c>='0' && c<='9';});
    };
    if(numbered("wndtile",".tga") || numbered("wndedittile",".tga") || numbered("wndtabtile",".bmp") || numbered("wndtooltiptile",".tga"))return true;
    constexpr std::array names={
        "wndinventorygarbage.dds","wndinventoryalign.tga",
        "buttwndexit.tga","buttwndhelp.tga","buttwndlock.tga","buttwndmax.tga","buttwndmin.tga","buttwndwnd.tga",
        "buttcheck.bmp","buttradio.bmp","buttvscrbar.bmp","buttvscrpbar.bmp","buttvscrup.tga","buttvscrdown.tga",
        "butthscrbar.bmp","butthscrpbar.bmp","butthscrleft.tga","butthscrright.tga",
        "butthscrpleft.bmp","butthscrpright.bmp","buttvscrpdown.bmp","buttvscrpup.bmp",
        "buttquicklistdn.tga","buttquicklistup.tga",
        "buttabort.tga","buttaccept.tga","buttapply.tga","buttback.tga","buttcancel.tga","buttcancel.bmp",
        "buttclose.tga","buttcreate.tga","buttdelete.tga","buttfinish.bmp","buttok.tga","buttok.bmp","buttyes.tga","buttno.tga","buttstart.bmp",
        "buttchat.bmp","buttchatchat.bmp","buttchatfilter.bmp","buttchatguild.bmp","buttchatlock.bmp",
        "buttchatshout.bmp","buttchatsystem.bmp","buttchattroupe.bmp","buttchatwhisper.bmp","wndbuttmacrochat.bmp",
        "buttteleporterwnd.tga",
        "buttnavleft.tga","buttnavzoomin.tga","buttnavzoomout.tga","buttminimise.tga",
        "horitaskbar.tga","verttaskbar.tga","wndtaskbar.bmp","wndtaskbar800.bmp","wndtaskbar1024.bmp","wndtaskbar1280.bmp",
        "wndtaskbar1360wide.bmp","wndtaskbar1400.bmp","wndtaskbar1440.bmp","wndtaskbar1440wide.bmp","wndtaskbar1600.bmp","wndtaskbar1680wide.bmp","wndtaskmenu.tga",
        "invleft.tga","invright.tga","invtop.tga","invbottom.tga",
        "invitemnormal.bmp","invitemselected.bmp","butitemmulti.bmp","buttsend.bmp","wndstatus.tga","wndstatus1.tga","wndstatus2.tga",
        "wndinventory.bmp","wndinventory.tga","wndinventory3d.tga","wndexinventory.tga",
        "texpshopbox.bmp",
        "wndchatedit00.tga","wndchatedit00_1.tga","wndchatedit01.tga","wndchatedit02.tga"};
    return std::find(names.begin(),names.end(),lower)!=names.end();
}
struct SkinImage {unsigned width=0,height=0;std::vector<std::uint32_t> pixels;};
inline bool legacyChatButton(std::string_view name) {
    return name.starts_with("buttchat") && name.ends_with(".bmp");
}
inline bool legacyTaskbar(std::string_view name) {
    return name=="horitaskbar.tga" || name=="verttaskbar.tga" || name.starts_with("wndtaskbar");
}
// Gold's later action panel is a different layout. Give the classic panel a
// dark, translucent surface while retaining its native geometry and slots.
inline std::uint32_t skinLegacySurface(std::uint32_t pixel,GameSkin skin) {
    const auto rgb=pixel&0xffffffu, alpha=pixel>>24;
    if(!alpha || rgb==0xff00ff)return pixel;
    const int r=(rgb>>16)&255,g=(rgb>>8)&255,b=rgb&255;
    const int chroma=std::max({r,g,b})-std::min({r,g,b});
    const float light=(r*.2126f+g*.7152f+b*.0722f)/255.f;
    const bool mint=skin==GameSkin::Mint;
    const auto surface=skinMix(mint ? 0x080e0c:0x0b0907,mint ? 0x22302a:0x211c14,light);
    const auto bevel=skinMix(mint ? 0x142a22:0x30271a,mint ? 0x79aa98:0xac925c,light);
    const float coverage=std::clamp((chroma-8)/28.f,0.f,1.f);
    const auto opacity=static_cast<unsigned>(std::lround(172+coverage*65));
    return ((alpha*opacity/255)<<24)|skinMix(surface,bevel,coverage);
}
// Some Gold clients still ship the classic blue chat buttons in BMP files.
// Keep their baked captions and states while tinting their colored chrome.
inline std::uint32_t skinLegacyButton(std::uint32_t pixel,GameSkin skin) {
    const auto rgb=pixel&0xffffffu, alpha=pixel&0xff000000u;
    if(!alpha || rgb==0xff00ff) return pixel;
    const int r=(rgb>>16)&255,g=(rgb>>8)&255,b=rgb&255;
    const int chroma=std::max({r,g,b})-std::min({r,g,b});
    const auto light=(r*.2126f+g*.7152f+b*.0722f)/255.f;
    const float amount=std::clamp((chroma-8)/28.f,0.f,1.f);
    const auto shadow=skin==GameSkin::Mint ? 0x111e1b : 0x1e1a13;
    const auto highlight=skin==GameSkin::Mint ? 0x91c8b7 : 0xc3a571;
    return alpha|skinMix(rgb,skinMix(shadow,highlight,light),amount);
}
// The Homesickness equipment textures use the same blue for the cell outline
// and its placeholder. Their role is determined by the native cell layout.
inline bool styleEquipmentSlots(SkinImage& image, std::string_view name, GameSkin skin) {
    if(skin!=GameSkin::Gold && skin!=GameSkin::Mint) return false;
    const auto w=image.width, h=image.height;
    const bool left=name=="invleft.tga" && w==47 && h==238;
    const bool right=name=="invright.tga" && w==45 && h==238;
    const bool top=name=="invtop.tga" && w==125 && h==24;
    const bool bottom=name=="invbottom.tga" && w==152 && h==32;
    const bool item=w==31 && h==31 && name=="invitemnormal.bmp";
    const bool selected=w==31 && h==31 && name=="invitemselected.bmp";
    if(!left && !right && !top && !bottom && !item && !selected) return false;

    const bool mint=skin==GameSkin::Mint;
    const auto surface=mint ? 0x121b19u : 0x191813u;
    const auto outline=mint ? 0x52736au : 0x736247u;
    const auto silhouette=mint ? 0x374b45u : 0x40382au;
    for(unsigned y=0;y<h;++y) for(unsigned x=0;x<w;++x) {
        auto& pixel=image.pixels[y*w+x];
        const unsigned alpha=pixel>>24;
        const auto rgb=pixel&0xffffffu;
        if(!alpha || rgb==0xff00ff) continue;
        const int r=(rgb>>16)&255, g=(rgb>>8)&255, b=rgb&255;
        if(item || selected) {
            const auto ink=selected ? (mint ? 0x85c7adu : 0xa2ad6cu) : outline;
            const float edge=selected ? std::clamp(float(g-r)/145,0.f,1.f)
                                      : std::clamp(float(r-b)/32,0.f,1.f);
            const auto opacity=148+static_cast<unsigned>(68*edge);
            pixel=((alpha*opacity/255)<<24)|skinMix(surface,ink,edge);
            continue;
        }
        const bool blue=b-r>30 && g-r>15;
        const auto row=y%48;
        const auto ringX=x>=76 ? (x-76)%25 : x%25;
        const bool edge=left ? x<2 || x>=w-2 || row<2 || row>=44 :
            right ? x<3 || x>=w-3 || row<3 || row>=43 :
            top ? y<2 || y>=h-2 || ringX<2 || ringX>=22 :
            y<2 || y>=h-2 || x%30<2 || x%30==29;
        if(blue && edge) {
            pixel=((alpha*216/255)<<24)|outline;
        } else if(blue) {
            // Blue on white is the old placeholder's coverage ramp.
            const float coverage=std::clamp(float(b-r)/73,0.f,1.f);
            pixel=((alpha*148/255)<<24)|skinMix(surface,silhouette,coverage);
        } else if(r>=212 && g>=212 && b>=212) {
            pixel=((alpha*148/255)<<24)|surface;
        }
    }
    return true;
}
// Additional client widgets have no historical Original/Gold counterpart. Their
// extensions retain the installed sprite layout and lettering. Original assets
// themselves never pass through this function.
inline std::uint32_t skinExtensionPixel(std::uint32_t pixel,GameSkin skin) {
    if(!(pixel>>24) || (pixel&0xffffffu)==0xff00ff || skin==GameSkin::Homesickness)return pixel;
    const unsigned alpha=pixel>>24;const int r=(pixel>>16)&255,g=(pixel>>8)&255,b=pixel&255;
    const float light=(r*.2126f+g*.7152f+b*.0722f)/255;
    const bool chrome=(b>r+12 && b>=g-8) || (r>b+15 && r>=g && g>b) || (b>r && b>g+5);
    const auto palette=skinPalette(skin);
    if(chrome) {
        if(light<.24f)return (alpha<<24)|(palette.ink&0xffffffu);
        const float amount=std::clamp((light-.24f)/.72f,0.f,1.f);
        const auto shadow=skin==GameSkin::Original ? 0xff784d3a:0xff443b25;
        return (alpha<<24)|(amount<.52f ? skinMix(shadow,palette.edge,amount/.52f):skinMix(palette.edge,palette.highlight,(amount-.52f)/.48f));
    }
    if(skin!=GameSkin::Original && std::max({r,g,b})-std::min({r,g,b})<20) {
        if(light>.88f)return ((alpha*179/255)<<24)|skinMix(0xff080c09,0xff161c14,(light-.88f)/.12f);
        if(light>.35f)return (alpha<<24)|skinMix(0xff20271e,0xff5d6250,std::clamp((light-.35f)/.53f,0.f,1.f));
        if(alpha>=192)return (alpha<<24)|(palette.ink&0xffffffu);
    }
    return pixel;
}
}
