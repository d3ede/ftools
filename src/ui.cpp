#include "ui.hpp"
#include "layout.hpp"
#include "version.hpp"
#include "currency.hpp"
#include "guild_chat.hpp"
#include <imgui_internal.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <ctime>

namespace ftools {
namespace {
constexpr ImU32 Mint = IM_COL32(163, 237, 211, 255);
constexpr ImU32 White = IM_COL32(231, 237, 235, 255);
constexpr ImU32 Muted = IM_COL32(157, 171, 164, 255);
constexpr ImU32 DamageInk = IM_COL32(246, 137, 126, 255);
constexpr ImU32 DpsInk = IM_COL32(245, 177, 112, 255);
constexpr ImU32 IncomingInk = IM_COL32(241, 119, 119, 255);
constexpr ImU32 CriticalInk = IM_COL32(241, 205, 122, 255);
constexpr ImU32 BlockInk = IM_COL32(132, 189, 232, 255);
constexpr float DamageBodyHeight = 209;
constexpr float ExperienceBodyHeight = 185;
constexpr ImU32 Border = IM_COL32(58, 64, 71, 255);
constexpr const char* Dash = "—";
float S = 1;
const char* T(const Settings& s, Text text) { return tr(s.language, text); }
ImU32 color(ImU32 value, float alpha = 1) {
    auto c = ImGui::ColorConvertU32ToFloat4(value);
    c.w *= alpha * ImGui::GetStyle().Alpha;
    return ImGui::ColorConvertFloat4ToU32(c);
}
void text(ImDrawList* d, ImVec2 p, const char* label, float size = 16, ImU32 ink = White) {
    d->AddText(ImGui::GetFont(), size*S, p, color(ink), label);
}
void hint(const char* label) {
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort)) {
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{10*S,8*S});
        ImGui::BeginTooltip();
        ImGui::PushTextWrapPos(310*S);
        ImGui::TextUnformatted(label);
        ImGui::PopTextWrapPos();
        ImGui::EndTooltip();
        ImGui::PopStyleVar();
    }
}
bool button(const char* id, const char* label, ImVec2 size, bool accent = false) {
    ImGui::PushID(id);
    if (accent) {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(.14f,.27f,.21f,1));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(.19f,.35f,.28f,1));
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(.73f,.95f,.85f,1));
    }
    const auto stableLabel=std::string(label)+"###control";
    bool hit = ImGui::Button(stableLabel.c_str(), size);
    if (accent) ImGui::PopStyleColor(3);
    ImGui::PopID();
    return hit;
}
std::string number(double value, bool compact = false, Language language = Language::English) {
    char b[64];
    if (compact && value >= 1000000000) std::snprintf(b, sizeof b, "%.2f%s", value/1000000000,tr(language,Text::Billion));
    else if (compact && value >= 1000000) std::snprintf(b, sizeof b, "%.2f%s", value/1000000,tr(language,Text::Million));
    else if (compact && value >= 1000) std::snprintf(b, sizeof b, "%.2f%s", value/1000,tr(language,Text::Thousand));
    else std::snprintf(b, sizeof b, "%.0f", value);
    return b;
}
std::string duration(double seconds) {
    const auto t = static_cast<unsigned long long>(std::clamp(seconds, 0., 359999.));
    char b[40];
    std::snprintf(b,sizeof b,"%02llu:%02llu:%02llu",t/3600,(t/60)%60,t%60);
    return b;
}
double dps(const UiState& u) { return u.liveCombat.view().dps; }
double xpHour(const UiState& u) { return u.statistics.view().experiencePerHour; }
bool known(const UiState& u,uint32_t field) { return u.hasData && (u.knownFields&field)==field; }
bool liveKnown(const UiState& u,uint32_t fields) {return u.liveAvailable && (u.liveFields&fields)==fields;}
std::string retained(bool available,uint32_t knownFields,uint32_t field,double amount,const std::string& formatted) {
    if(!available) return Dash;
    const bool complete=(knownFields&field)==field;
    return complete || amount>0 ? formatted : Dash;
}
std::string retained(const UiState& u,uint32_t field,double amount,const std::string& formatted) {
    return retained(u.hasData,u.knownFields,field,amount,formatted);
}
std::string mobsToLevel(const UiState& u) {
    if(!u.hasData || !liveKnown(u,FarmExperience|FarmKills|FarmTarget)) return Dash;
    const auto count=u.mobEstimate.remainingMobs();
    return count ? "≈ "+grouped(*count) : Dash;
}
enum class SessionIcon { Play, Pause, Stop };
bool sessionButton(const char* id,const char* label,ImVec2 size,SessionIcon icon,bool accent=false) {
    const bool pressed=button(id,"",size,accent);
    const auto low=ImGui::GetItemRectMin(), high=ImGui::GetItemRectMax();
    const float symbol=10*S, gap=7*S, padding=10*S;
    const auto measured=ImGui::CalcTextSize(label);
    const float room=std::max(0.f,high.x-low.x-2*padding-symbol-gap);
    const float font=ImGui::GetFontSize()*std::min(1.f,room/std::max(1.f,measured.x));
    const bool showLabel=font>=10*S;
    const auto labelSize=showLabel ? ImGui::GetFont()->CalcTextSizeA(font,10000,0,label) : ImVec2{};
    const float group=symbol+(showLabel ? gap+labelSize.x : 0);
    const float x=low.x+(high.x-low.x-group)*.5f, y=(low.y+high.y)*.5f;
    auto* draw=ImGui::GetWindowDrawList();
    const auto ink=color(accent ? Mint : White);
    if(icon==SessionIcon::Pause) {
        draw->AddRectFilled({x,y-symbol*.5f},{x+3*S,y+symbol*.5f},ink);
        draw->AddRectFilled({x+7*S,y-symbol*.5f},{x+symbol,y+symbol*.5f},ink);
    } else if(icon==SessionIcon::Stop) draw->AddRectFilled({x,y-symbol*.5f},{x+symbol,y+symbol*.5f},ink);
    else draw->AddTriangleFilled({x,y-symbol*.6f},{x+symbol,y},{x,y+symbol*.6f},ink);
    if(showLabel) draw->AddText(ImGui::GetFont(),font,{x+symbol+gap,y-labelSize.y*.5f},ink,label);
    hint(label);
    return pressed;
}
void sessionControls(const Settings& s,UiState& u,bool compact=false,float reserved=0) {
    const float available=std::max(1.f,ImGui::GetContentRegionAvail().x-reserved);
    const float height=(compact ? 28.f : 32.f)*S;
    if(u.farm.phase()==FarmPhase::Idle) {
        const char* label=T(s,Text::StartFarm);
        const float width=std::min(available,std::max((compact ? 112.f : 135.f)*S,ImGui::CalcTextSize(label).x+41*S));
        if(sessionButton("start-farm",label,{width,height},SessionIcon::Play,true)) u.sessionCommand=FTOOLS_SESSION_START;
    } else {
        const bool paused=u.farm.phase()==FarmPhase::Paused;
        // Reserve the longest translated state so pausing does not resize the pair.
        const float label=std::max({ImGui::CalcTextSize(T(s,Text::Pause)).x,
            ImGui::CalcTextSize(T(s,Text::Resume)).x,ImGui::CalcTextSize(T(s,Text::FinishFarm)).x});
        const float desired=std::max((compact ? 112.f : 135.f)*S,label+41*S);
        const float width=std::min(available,desired);
        const bool sideBySide=width*2+ImGui::GetStyle().ItemSpacing.x<=available;
        const float left=ImGui::GetCursorPosX();
        if(sessionButton("pause-farm",T(s,paused ? Text::Resume : Text::Pause),{width,height},paused ? SessionIcon::Play : SessionIcon::Pause))
            u.sessionCommand=paused ? FTOOLS_SESSION_RESUME : FTOOLS_SESSION_PAUSE;
        if(sideBySide) ImGui::SameLine();
        else ImGui::SetCursorPosX(left);
        if(sessionButton("finish-farm",T(s,Text::FinishFarm),{width,height},SessionIcon::Stop)) u.sessionCommand=FTOOLS_SESSION_STOP;
    }
}
std::string percentage(double value,bool available) {
    if(!available) return Dash;
    char b[32]; std::snprintf(b,sizeof b,"%.1f %%",value);
    return b;
}
std::string outcomePercentage(double low,double high,bool available) {
    if(!available) return Dash;
    if(high<=low) return percentage(low,true);
    char b[64];
    std::snprintf(b,sizeof b,"%.1f–%.1f %%",std::floor(low*10)/10,std::ceil(high*10)/10);
    return b;
}
std::string outcomeCount(uint64_t count,uint64_t unknown,double low,double high,bool available) {
    if(!available) return Dash;
    auto value=grouped(count);
    if(unknown) value+="–"+grouped(count+unknown);
    return value+"  ("+outcomePercentage(low,high,true)+")";
}
std::string netPenya(uint64_t received,uint64_t spent) {
    return std::string(received>=spent ? "" : "−")+grouped(received>=spent ? received-spent : spent-received);
}
std::string eta(const Settings& s,const UiState& u) {
    const auto& view=u.statistics.view();
    if(!u.hasData || !liveKnown(u,FTOOLS_HAS_EXPERIENCE|FTOOLS_HAS_LEVEL_TARGET) || view.etaState==EtaState::Unknown) return Dash;
    if(view.etaState==EtaState::Learning) return T(s,Text::Estimating);
    if(view.etaState==EtaState::Idle) return T(s,Text::NoPace);
    if(view.etaSeconds>=86400) return "~ "+number(std::ceil(view.etaSeconds/86400))+" "+T(s,Text::Days);
    return "~ "+duration(view.etaSeconds);
}
void section(const char* label) {
    auto p=ImGui::GetCursorScreenPos();
    const float width=std::max(0.f,ImGui::GetContentRegionAvail().x-12*S);
    text(ImGui::GetWindowDrawList(),p,label,16,Muted);
    ImGui::GetWindowDrawList()->AddLine({p.x,p.y+25*S},{p.x+width,p.y+25*S},color(Border,.65f));
    ImGui::Dummy({width,35*S});
}
void row(const char* label, const char* value, ImU32 ink=White) {
    auto p=ImGui::GetCursorScreenPos();
    auto* d=ImGui::GetWindowDrawList();
    const float width=std::max(0.f,ImGui::GetContentRegionAvail().x-12*S);
    auto labelSize=ImGui::GetFont()->CalcTextSizeA(16*S,10000,0,label);
    float valueFont=18*S;
    auto valueSize=ImGui::GetFont()->CalcTextSizeA(valueFont,10000,0,value);
    const bool stacked=labelSize.x+valueSize.x+16*S>width;
    if(valueSize.x>width) {
        valueFont=std::max(12*S,valueFont*width/valueSize.x);
        valueSize=ImGui::GetFont()->CalcTextSizeA(valueFont,10000,0,value);
    }
    text(d,p,label,16,Muted);
    d->AddText(ImGui::GetFont(),valueFont,{p.x+std::max(0.f,width-valueSize.x),p.y+(stacked ? 23*S : -S)},color(std::strcmp(value,Dash)==0 ? Muted : ink),value);
    ImGui::Dummy({width,(stacked ? 48.f : 29.f)*S});
}
bool toggle(const Settings& s, const char* id, Text label, bool& value, Text tooltip = Text::Count) {
    ImGui::PushID(id);
    const auto stableLabel=std::string(T(s,label))+"###toggle";
    bool changed = ImGui::Checkbox(stableLabel.c_str(), &value);
    if(tooltip != Text::Count) hint(T(s,tooltip));
    ImGui::PopID();
    return changed;
}
void hudText(ImDrawList* d, ImVec2 p, const char* value, float size, ImU32 ink=White) {
    d->AddText(ImGui::GetFont(),size*S,{p.x+S,p.y+S},color(IM_COL32(0,0,0,210)),value);
    text(d,p,value,size,ink);
}
void lootCoinIcon(ImDrawList* draw,ImVec2 p,float alpha,float size);
void currencyIcon(ImDrawList* d, ImVec2 p, bool perin, const UiState& u,bool coins=false,float digitSize=14) {
    auto texture=perin ? u.perinIcon : coins ? u.lootPenyaIcon : u.penyaIcon;
    if(texture) {
        ImVec2 extent{16*S,16*S};
        if(!perin && !coins) {
            // The native bag is 19x20. Center it on the visible digit bounds,
            // keeping the same fixed currency column at every UI scale.
            extent={13*S*19/20,13*S};
            const auto* digit=ImGui::GetFont()->GetFontBaked(digitSize*S)->FindGlyph('0');
            p.x=std::round(p.x+(16*S-extent.x)*.5f);
            p.y=std::round(p.y+(digit->Y0+digit->Y1-extent.y)*.5f);
        }
        d->AddImage(texture,p,{p.x+extent.x,p.y+extent.y},{0,0},{1,1},color(IM_COL32_WHITE));
    }
    else if(coins && !perin) lootCoinIcon(d,p,1,16*S);
    else {
        // Original vector fallback, not a redistributed game texture.
        d->AddCircleFilled({p.x+8*S,p.y+8*S},7*S,color(IM_COL32(174,123,40,255)),16);
        d->AddCircle({p.x+8*S,p.y+8*S},5.1f*S,color(IM_COL32(248,211,116,255)),16,1.3f*S);
        if(perin) {
            d->AddLine({p.x+5*S,p.y+4*S},{p.x+5*S,p.y+12*S},color(IM_COL32(255,233,162,255)),1.4f*S);
            d->AddLine({p.x+5*S,p.y+4*S},{p.x+10*S,p.y+4*S},color(IM_COL32(255,233,162,255)),1.4f*S);
        }
    }
}
void money(ImDrawList* d,float right,float y,uint64_t amount,const Settings& s,const UiState& u,bool plus,ImU32 ink=IM_COL32(241,205,122,255),bool minus=false,bool coins=false,float fontSize=14) {
    const auto value=splitCurrency(amount);
    const bool converted=s.convertCurrency && value.perin>0;
    auto penya=compactCurrency(converted ? value.penya : amount);
    auto perin=converted ? compactCurrency(value.perin) : std::string();
    auto measure=[fontSize](const std::string& v) { return ImGui::GetFont()->CalcTextSizeA(fontSize*S,10000,0,v.c_str()).x; };
    if(plus) (converted ? perin : penya).insert(0,minus ? "−" : "+");
    // Fixed icon columns: changing digit counts only moves the text's left edge.
    const float penyaIconX=right-16*S;
    hudText(d,{penyaIconX-6*S-measure(penya),y},penya.c_str(),fontSize,ink);
    currencyIcon(d,{penyaIconX,y},false,u,coins,fontSize);
    if(converted) {
        const float perinIconX=right-50*S-measure("99.99kk");
        hudText(d,{perinIconX-6*S-measure(perin),y},perin.c_str(),fontSize,ink);
        currencyIcon(d,{perinIconX,y},true,u,false,fontSize);
    }
}
void moneyRow(const Settings& s,const UiState& u) {
    if(!u.hasData || (!known(u,FarmMoney|FarmMoneySpent) && !u.snapshot.penya && !u.farm.totals().penyaSpent)) { row(T(s,Text::TotalPenya),Dash); return; }
    auto p=ImGui::GetCursorScreenPos();
    const float width=ImGui::GetContentRegionAvail().x;
    text(ImGui::GetWindowDrawList(),p,T(s,Text::TotalPenya),16,Muted);
    const auto spent=u.farm.totals().penyaSpent;
    const bool loss=spent>u.snapshot.penya;
    money(ImGui::GetWindowDrawList(),p.x+width-8*S,p.y-S,loss ? spent-u.snapshot.penya : u.snapshot.penya-spent,s,u,loss,
        loss ? IncomingInk : White,loss,false,18);
    ImGui::Dummy({width,29*S});
    hint(T(s,Text::WalletDebitsHint));
}
float timerChipWidth(const Settings& s,const UiState& u);
std::string xpPercentage(double percent) {
    char value[64]; std::snprintf(value,sizeof value,percent>0 && percent<.01 ? "%.4f %%" : "%.3f %%",percent);
    return value;
}
std::string latestXp(const Settings& s,const UiState& u) {
    const auto& xp=u.lastExperience;
    if(!xp.available) return Dash;
    const auto sign=xp.gain ? "+" : "−";
    if(xp.percentKnown && std::isfinite(xp.percent) && xp.percent>=0) {
        if(xp.amount && xp.percent<.0001) return std::string(sign)+T(s,Text::XpBelowPrecision);
        return std::string(sign)+xpPercentage(xp.percent);
    }
    return std::string(sign)+grouped(xp.amount);
}
void manualLeft(Settings& s,const UiState& u) {
    if(!s.autoLeft) return;
    if(s.damage.visible) { s.damage.x=u.effectiveLeft[0].x; s.damage.y=u.effectiveLeft[0].y; }
    if(s.experience.visible) { s.experience.x=u.effectiveLeft[1].x; s.experience.y=u.effectiveLeft[1].y; }
    if(s.timer.visible) { s.timer.x=u.effectiveTimer.x; s.timer.y=u.effectiveTimer.y; }
    s.autoLeft=false;
    if(farmFollowsDamage(s,u.stackTolerance)) s.experience.y=std::min(1.f,s.experience.y+u.damageReduction);
}
void resetPlacement(const Settings& s,UiState& u) {
    u.placement.reset();
    u.placement.move(0,u.autoLayout.positions[0]);
    u.placement.move(1,u.autoLayout.positions[1]);
    u.placement.move(4,{Settings{}.bosses.x,u.autoLayout.positions[0].y});
    {
        auto point=u.autoLayout.positions[2]; point.x+=timerChipWidth(s,u)/(2*ImGui::GetIO().DisplaySize.x);
        u.placement.move(3,point);
    }
}
void beginPlacement(const Settings& s,UiState& u) {
    if(!u.placement.begin(s)) return;
    if(s.damage.visible) u.placement.move(0,u.effectiveLeft[0]);
    if(s.experience.visible) u.placement.move(1,u.effectiveLeft[1]);
    if(s.autoLeft && s.timer.visible) u.placement.move(3,u.effectiveTimer);
    if(s.bossesFollowDamage)u.placement.move(4,{s.bosses.x,u.effectiveLeft[0].y});
}
void overlay(Settings& s, UiState& u, OverlaySettings& o, bool damage, float dt) {
    const int index = damage ? 0 : 1;
    const bool arranging=u.placement.active();
    u.overlays[index] = {};
    u.overlayControls[index] = {};
    if(!damage) u.farmDetailsControl={};
    if(!o.visible && !arranging) return;
    if(!arranging && o.opacity<=0) return;
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    auto& expansion = damage ? u.damageExpand : u.experienceExpand;
    expansion = approach(expansion,o.expanded ? 1.f : 0.f,dt,s.animations);
    float width = std::min(286*S,display.x-16);
    float height = (29+(damage ? DamageBodyHeight : ExperienceBodyHeight+48*u.farmDetailsFade)*expansion)*S;
    height = std::min(height,display.y-16);
    const bool automatic=s.autoLeft && !arranging;
    if(automatic) {
        height=std::min(height,u.autoLayout.heights[index]);
        if(height<29*S) return;
    }
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha,ImGui::GetStyle().Alpha*(arranging ? std::max(.5f,o.opacity) : o.opacity));
    u.placement.constrain(index,display.x,display.y,width,height);
    auto desired=u.placement.position(index,o);
    if(!damage && !arranging && !automatic && farmFollowsDamage(s,u.stackTolerance)) {
        const float gap=std::max(8*S,(s.experience.y-s.damage.y)*display.y-(29+DamageBodyHeight)*S);
        desired.y=(u.overlays[0].max.y+gap)/display.y;
    }
    const auto coordinates=automatic ? u.autoLayout.positions[index] : fitOverlayPosition(desired,display.x,display.y,width,height);
    u.effectiveLeft[index]=coordinates;
    ImVec2 position{coordinates.x*display.x,coordinates.y*display.y};
    ImGui::SetNextWindowPos(position);
    ImGui::SetNextWindowSize({width,height});
    ImGui::SetNextWindowBgAlpha(0);
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings |
        ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoScrollbar |
        ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoBringToFrontOnFocus;
    // Passive bodies must not obstruct another widget's arrow. A small, always
    // hit-testable control window is drawn separately after all overlay bodies.
    if(!u.interactive && !u.overlayMouseCapture) flags |= ImGuiWindowFlags_NoInputs;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{0,0});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize,0);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding,0);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize,{0,0});
    ImGui::Begin(damage ? "###damage-overlay" : "###experience-overlay",nullptr,flags);
    // A held drag must not survive Save/Cancel/Escape into normal Alt-dragging.
    ImGui::PushID(arranging ? "placement" : "normal");
    auto* d = ImGui::GetWindowDrawList();
    auto p = ImGui::GetWindowPos();
    u.overlays[index] = {p,{p.x+width,p.y+height}};
    if(arranging) {
        const bool hovered=ImGui::IsWindowHovered();
        d->AddRectFilled(p,{p.x+width,p.y+height},color(IM_COL32(16,27,22,80)));
        d->AddRect({p.x+.5f,p.y+.5f},{p.x+width-.5f,p.y+height-.5f},color(Mint,hovered ? .9f : .45f));
    }
    // Background alpha is independent of text and icons. Placement adds a frame.
    d->AddRectFilled(p,{p.x+width,p.y+29*S},color(IM_COL32(15,21,19,255),arranging ? std::max(.45f,s.opacity) : s.opacity));
    d->AddRectFilled({p.x,p.y+29*S},{p.x+width,p.y+height},color(IM_COL32(15,21,19,255),s.bodyOpacity));
    d->AddRectFilled(p,{p.x+2*S,p.y+29*S},color(Mint,.8f));
    hudText(d,{p.x+11*S,p.y+7*S},T(s,damage ? Text::Damage : Text::Farm),14);
    ImGui::SetCursorPos({3*S,0});
    ImGui::BeginDisabled(!u.interactive);
    ImGui::InvisibleButton("drag",{width-(arranging ? 6.f : damage ? 34.f : 63.f)*S,arranging ? height : 29*S});
    if(u.interactive && ImGui::IsItemActive() && ImGui::IsMouseDragging(0)) {
        auto delta = ImGui::GetIO().MouseDelta;
        const auto moved=fitOverlayPosition({(p.x+delta.x)/display.x,(p.y+delta.y)/display.y},display.x,display.y,width,height);
        if(arranging) u.placement.move(index,moved);
        else {
            manualLeft(s,u); o.x=moved.x; o.y=moved.y;
            if(!damage && farmFollowsDamage(s,u.stackTolerance)) o.y=std::min(1.f,o.y+u.damageReduction);
            u.changed=true;
        }
    }
    ImGui::EndDisabled();
    hint(T(s,arranging ? Text::PlacementHint : Text::MoveHint));
    if(!arranging) {
        u.overlayControls[index]={{p.x+width-29*S,p.y},{p.x+width,p.y+29*S}};
        if(!damage && o.expanded) {
            u.farmDetailsControl={{p.x+width-58*S,p.y},{p.x+width-29*S,p.y+29*S}};
            for(int offset:{-4,0,4}) d->AddCircleFilled({p.x+width-44*S+offset*S,p.y+14*S},S,color(u.farmDetails ? Mint : Muted));
        }
    }
    const float cy = p.y+14*S, cx = p.x+width-15*S;
    float dir = 1-2*expansion;
    if(arranging) {
        for(int x:{-2,2}) for(int y:{-3,3}) d->AddCircleFilled({cx+x*S,cy+y*S},S,color(Mint));
    } else {
        d->AddLine({cx-4*S,cy-2*S*dir},{cx,cy+2*S*dir},color(Mint),1.6f*S);
        d->AddLine({cx,cy+2*S*dir},{cx+4*S,cy-2*S*dir},color(Mint),1.6f*S);
    }
    auto hudRow=[&](Text label,const std::string& value,float rowIndex,ImU32 ink=White) {
        float y=p.y+(39+rowIndex*24)*S;
        hudText(d,{p.x+10*S,y},T(s,label),14);
        auto measured=ImGui::GetFont()->CalcTextSizeA(14*S,10000,0,value.c_str());
        hudText(d,{p.x+width-10*S-measured.x,y},value.c_str(),14,value==Dash ? Muted : ink);
    };
    d->PushClipRect({p.x,p.y+29*S},{p.x+width,p.y+height},true);
    if(damage) {
        const auto& recent=u.liveCombat.view();
        hudRow(Text::Dps,liveKnown(u,FarmDamage) ? number(dps(u),true,s.language) : Dash,0,DpsInk);
        hudRow(Text::Damage,u.lastHitKnown ? compactCurrency(u.lastHitDamage) : Dash,1,DamageInk);
        ImGui::SetCursorPos({10*S,60*S}); ImGui::Dummy({width-20*S,24*S}); hint(T(s,Text::LastHitHint));
        hudRow(Text::MobDamage,u.mobDamageKnown ? compactCurrency(u.mobDamage) : Dash,2,DamageInk);
        ImGui::SetCursorPos({10*S,84*S}); ImGui::Dummy({width-20*S,24*S}); hint(T(s,Text::MobDamageHint));
        hudRow(Text::OverlayTotalDamage,retained(u,FarmDamage,u.snapshot.damage,number(u.snapshot.damage,true,s.language)),3,DamageInk);
        hudRow(Text::HitRate,percentage(recent.hitPercent,recent.accuracyAvailable),4,Mint);
        hudRow(Text::OverlayBlocked,outcomePercentage(recent.blockPercent,recent.blockMaxPercent,recent.blockAvailable),5,BlockInk);
        ImGui::SetCursorPos({10*S,156*S}); ImGui::Dummy({width-20*S,24*S}); hint(T(s,Text::OutgoingBlockHint));
        hudRow(Text::MissRate,percentage(recent.missPercent,recent.accuracyAvailable),6,IncomingInk);
        hudRow(Text::Critical,outcomePercentage(recent.criticalPercent,recent.criticalMaxPercent,recent.criticalAvailable),7,CriticalInk);
    } else {
        hudRow(Text::Xp,latestXp(s,u),0,u.lastExperience.gain ? IM_COL32(104,204,242,255) : IM_COL32(239,145,145,255));
        ImGui::SetCursorPos({10*S,36*S}); ImGui::Dummy({width-20*S,24*S}); hint(T(s,Text::LatestXpHint));
        const bool percentTotal=known(u,FarmXpPercent) || u.snapshot.experiencePercent>0;
        auto total=percentTotal ?
            retained(u,FarmXpPercent,u.snapshot.experiencePercent,xpPercentage(u.snapshot.experiencePercent)) :
            retained(u,FarmExperience,u.snapshot.experience,number(u.snapshot.experience));
        hudRow(Text::TotalExperience,total,1,IM_COL32(166,203,235,255));
        ImGui::SetCursorPos({10*S,60*S}); ImGui::Dummy({width-20*S,24*S});
        const auto rawTotal=known(u,FarmExperience) || (u.hasData && u.snapshot.experience>0) ? number(u.snapshot.experience) : std::string(Dash);
        hint((std::string(T(s,Text::TotalExperience))+": "+rawTotal).c_str());
        constexpr float shift=24;
        hudText(d,{p.x+10*S,p.y+(63+shift)*S},T(s,Text::Coins),14);
        if(u.lastPenya.available) money(d,p.x+width-10*S,p.y+(63+shift)*S,u.lastPenya.amount,s,u,true,
            u.lastPenya.gain ? IM_COL32(72,230,125,255) : IM_COL32(239,145,145,255),!u.lastPenya.gain,true);
        else hudRow(Text::Coins,Dash,2);
        ImGui::SetCursorPos({10*S,(60+shift)*S}); ImGui::Dummy({width-20*S,24*S});
        hint((std::string(T(s,Text::LatestPenyaHint))+"\n"+(u.lastPenya.available ? std::string(u.lastPenya.gain ? "+" : "−")+grouped(u.lastPenya.amount) : Dash)).c_str());
        hudText(d,{p.x+10*S,p.y+(87+shift)*S},T(s,Text::TotalPenya),14);
        const auto spent=u.farm.totals().penyaSpent;
        if(u.hasData && (known(u,FarmMoney|FarmMoneySpent) || u.snapshot.penya || spent)) {
            const bool loss=spent>u.snapshot.penya;
            money(d,p.x+width-10*S,p.y+(87+shift)*S,loss ? spent-u.snapshot.penya : u.snapshot.penya-spent,s,u,loss,
                loss ? IM_COL32(239,145,145,255) : IM_COL32(241,205,122,255),loss,false);
        } else hudRow(Text::TotalPenya,Dash,3);
        ImGui::SetCursorPos({10*S,(84+shift)*S}); ImGui::Dummy({width-20*S,24*S});
        hint((std::string(T(s,Text::WalletDebitsHint))+"\n"+netPenya(u.snapshot.penya,spent)).c_str());
        hudRow(Text::KilledMobs,retained(u,FarmKills,u.killedMobs,grouped(u.killedMobs)),4);
        hudRow(Text::MobsToLevel,mobsToLevel(u),5,IM_COL32(166,203,235,255));
        ImGui::SetCursorPos({10*S,156*S}); ImGui::Dummy({width-20*S,24*S}); hint(T(s,Text::MobsToLevelHint));
        hudRow(Text::NextLevel,eta(s,u),6,Mint);
        if(u.farmDetailsFade>.02f) {
            ImGui::PushStyleVar(ImGuiStyleVar_Alpha,ImGui::GetStyle().Alpha*u.farmDetailsFade);
            hudRow(Text::ExperienceWithoutBonuses,Dash,7);
            ImGui::SetCursorPos({10*S,204*S}); ImGui::Dummy({width-20*S,24*S});
            hint(T(s,Text::ExperienceBonusesUnknown));
            hudRow(Text::PenyaHour,u.hasData && liveKnown(u,FarmMoney) ? "≈ "+number(u.statistics.view().penyaPerHour,true,s.language) : Dash,8);
            ImGui::PopStyleVar();
        }
    }
    d->PopClipRect();
    if(arranging && !o.visible) {
        const char* status=T(s,Text::Hidden);
        auto statusSize=ImGui::GetFont()->CalcTextSizeA(10*S,10000,0,status);
        hudText(d,{p.x+width-(damage || !o.expanded ? 38 : 67)*S-statusSize.x,p.y+9*S},status,10,Muted);
    }
    ImGui::PopID();
    ImGui::End();
    ImGui::PopStyleVar(5);
}
std::string timerText(const UiState& u) {
    return duration(u.farm.seconds());
}
struct TimerMetrics { float digit=0,colon=0; float width() const {return digit*6+colon*2;} };
TimerMetrics timerMetrics(float size) {
    auto* font=ImGui::GetFont()->GetFontBaked(size);
    TimerMetrics result;
    for(char c='0';c<='9';++c) result.digit=std::max(result.digit,font->FindGlyph(c)->AdvanceX);
    result.colon=font->FindGlyph(':')->AdvanceX;
    return result;
}
float timerChipWidth(const Settings& s,const UiState& u) {
    float width=68*S+timerMetrics(18*S).width(); // fixed clock/time chip + gap + square session control
    if(u.placement.active() && !s.timer.visible) width+=ImGui::GetFont()->CalcTextSizeA(10*S,10000,0,T(s,Text::Hidden)).x+6*S;
    return std::min(width,ImGui::GetIO().DisplaySize.x-16);
}
void timerOverlay(Settings& s,UiState& u) {
    auto& o=s.timer; const bool arranging=u.placement.active();
    u.overlays[3]={}; u.overlayControls[3]={};
    if((!o.visible || o.opacity<=0 || (u.farm.phase()==FarmPhase::Idle && u.farm.seconds()==0)) && !arranging) return;
    const auto display=ImGui::GetIO().DisplaySize;
    const float width=timerChipWidth(s,u);
    const float scale=std::min(S,width/(68+timerMetrics(18*S).width()/S));
    float height=std::min(28*scale,display.y-16);
    const bool automatic=s.autoLeft && !arranging;
    if(automatic) { height=std::min(height,u.autoLayout.heights[2]); if(height<24*S) return; }
    u.placement.constrain(3,display.x,display.y,width,height,OverlayAnchor::TopCenter);
    const auto point=automatic ? OverlayPosition{u.autoLayout.positions[2].x+width/(2*display.x),u.autoLayout.positions[2].y} :
        fitOverlayPosition(u.placement.position(3,o),display.x,display.y,width,height,OverlayAnchor::TopCenter);
    u.effectiveTimer=point;
    const ImVec2 p{point.x*display.x-width*.5f,point.y*display.y};
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha,ImGui::GetStyle().Alpha*(arranging ? std::max(.5f,o.opacity) : o.opacity));
    ImGui::SetNextWindowPos(p); ImGui::SetNextWindowSize({width,height}); ImGui::SetNextWindowBgAlpha(0);
    auto flags=ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoMove|
        ImGuiWindowFlags_NoNav|ImGuiWindowFlags_NoScrollbar|ImGuiWindowFlags_NoScrollWithMouse|ImGuiWindowFlags_NoFocusOnAppearing|ImGuiWindowFlags_NoBringToFrontOnFocus;
    if(!u.interactive) flags|=ImGuiWindowFlags_NoInputs;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{0,0});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize,0); ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding,0);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize,{0,0});
    ImGui::Begin("###timer-overlay",nullptr,flags); ImGui::PushID(arranging ? "placement" : "normal");
    auto* draw=ImGui::GetWindowDrawList(); u.overlays[3]={p,{p.x+width,p.y+height}};
    const float gap=4*scale,side=height,chip=width-gap-side;
    const Rect control{{p.x+width-side,p.y},{p.x+width,p.y+height}};
    draw->AddRectFilled(p,{p.x+chip,p.y+height},color(IM_COL32(18,25,22,255),arranging ? std::max(.4f,s.opacity*.72f) : s.opacity*.72f),4*scale);
    draw->AddRect(p,{p.x+chip,p.y+height},color(arranging ? Mint : Border,arranging ? .5f : .2f),4*scale);
    const ImVec2 clock{std::round(p.x+14*scale),std::round(p.y+height*.5f)};
    draw->AddCircle(clock,5.5f*scale,color(Muted),18,1.1f*scale);
    draw->AddLine(clock,{clock.x,clock.y-3*scale},color(Muted),1.1f*scale);
    draw->AddLine(clock,{clock.x+2.5f*scale,clock.y+scale},color(Muted),1.1f*scale);
    const auto value=timerText(u);
    auto* baked=ImGui::GetFont()->GetFontBaked(18*scale);
    const auto metrics=timerMetrics(18*scale);
    float x=p.x+27*scale;
    for(char c:value) {
        const auto glyph=*baked->FindGlyph(c);
        const float slot=c==':' ? metrics.colon : metrics.digit;
        const char label[]{c,0};
        const ImVec2 at{std::round(x+(slot-glyph.X1-glyph.X0)*.5f),std::round(clock.y-(glyph.Y0+glyph.Y1)*.5f)};
        draw->AddText(ImGui::GetFont(),18*scale,{at.x+scale,at.y+scale},color(IM_COL32(0,0,0,180)),label);
        draw->AddText(ImGui::GetFont(),18*scale,at,color(u.farm.phase()==FarmPhase::Running ? White : Muted),label);
        x+=slot;
    }
    if(arranging && !o.visible) hudText(draw,{x+6*scale,clock.y-7*scale},T(s,Text::Hidden),10*scale/S,Muted);
    const bool running=u.farm.phase()==FarmPhase::Running,paused=u.farm.phase()==FarmPhase::Paused;
    const bool enabled=(running || paused) && !arranging;
    const bool hovered=enabled && ImGui::IsMouseHoveringRect(control.min,control.max);
    draw->AddRectFilled(control.min,control.max,color(IM_COL32(32,49,40,255),enabled ? (hovered ? .98f : .9f) : .4f),4*scale);
    draw->AddRect(control.min,control.max,color(Border,enabled ? .7f : .3f),4*scale);
    const auto ink=color(enabled ? Mint : Muted,enabled ? 1.f : .4f);
    const float cx=std::round((control.min.x+control.max.x)*.5f),cy=clock.y;
    if(paused) draw->AddTriangleFilled({cx-3*scale,cy-5*scale},{cx+5*scale,cy},{cx-3*scale,cy+5*scale},ink);
    else if(running) {
        const float bar=std::max(1.f,std::round(2*scale)),left=std::round(cx-3*scale),top=std::round(cy-4*scale);
        draw->AddRectFilled({left,top},{left+bar,top+8*scale},ink);
        draw->AddRectFilled({left+4*scale,top},{left+4*scale+bar,top+8*scale},ink);
    } else draw->AddRectFilled({cx-3*scale,cy-3*scale},{cx+3*scale,cy+3*scale},ink);
    if(enabled) u.overlayControls[3]=control;
    ImGui::SetCursorPos({0,0}); ImGui::InvisibleButton("drag",{width,height});
    if(u.interactive && ImGui::IsItemActive() && ImGui::IsMouseDragging(0)) {
        const auto delta=ImGui::GetIO().MouseDelta;
        const auto moved=fitOverlayPosition({point.x+delta.x/display.x,point.y+delta.y/display.y},display.x,display.y,width,height,OverlayAnchor::TopCenter);
        if(arranging) u.placement.move(3,moved);
        else { manualLeft(s,u); o.x=moved.x; o.y=moved.y; u.changed=true; }
    }
    hint(T(s,arranging ? Text::PlacementHint : Text::TimerHint));
    ImGui::PopID(); ImGui::End(); ImGui::PopStyleVar(5);
    if(enabled) {
        ImGui::SetNextWindowPos(control.min);ImGui::SetNextWindowSize({side,side});
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha,ImGui::GetStyle().Alpha*o.opacity);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{0,0});
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize,0);ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize,{0,0});
        ImGui::Begin("###timer-session-control",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoSavedSettings|
            ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoNav|ImGuiWindowFlags_NoBackground|ImGuiWindowFlags_NoScrollbar|
            ImGuiWindowFlags_NoScrollWithMouse|ImGuiWindowFlags_NoFocusOnAppearing|ImGuiWindowFlags_NoBringToFrontOnFocus);
        ImGui::BringWindowToDisplayFront(ImGui::GetCurrentWindow());
        if(ImGui::InvisibleButton("session",{side,side})) u.sessionCommand=paused ? FTOOLS_SESSION_RESUME : FTOOLS_SESSION_PAUSE;
        hint(T(s,paused ? Text::Resume : Text::Pause));
        ImGui::End();ImGui::PopStyleVar(4);
    }
}
UiState::ItemVisual itemVisual(const UiState& u,uint64_t id,const std::array<char,128>& fallback,std::string_view icon={}) {
    if(icon.empty() && validLootName(fallback) && safeItemIcon(fallback.data())) icon=fallback.data();
    return u.resolveItem ? u.resolveItem(id,icon) : UiState::ItemVisual{};
}
std::string itemName(const Settings& s,const UiState::ItemVisual& visual,uint64_t id,const std::array<char,128>& fallback) {
    if(validLootName(visual.name) && visual.name[0] && !assetFilename(visual.name.data())) return visual.name.data();
    if(validLootName(fallback) && fallback[0] && !assetFilename(fallback.data())) return fallback.data();
    return std::string(T(s,Text::ItemUnknown))+std::to_string(id);
}
void itemIcon(ImDrawList* draw,ImVec2 p,float size,ImTextureID texture,float alpha=1) {
    if(texture) draw->AddImage(texture,p,{p.x+size,p.y+size},{0,0},{1,1},color(IM_COL32_WHITE,alpha));
    else {
        draw->AddRect({p.x+3*S,p.y+3*S},{p.x+size-3*S,p.y+size-3*S},color(Muted,alpha*.65f));
        draw->AddLine({p.x+3*S,p.y+3*S},{p.x+size-3*S,p.y+size-3*S},color(Muted,alpha*.4f));
    }
}
void lootCoinIcon(ImDrawList* draw,ImVec2 p,float alpha,float size) {
    // Original, compact coin stacks; Farm keeps the client's currency artwork.
    const float S=size/24;
    auto stack=[&](float x,float y,int count) {
        for(int i=0;i<count;++i) {
            const ImVec2 center{p.x+x*S,p.y+(y-i*2.6f)*S};
            draw->AddEllipseFilled({center.x,center.y+2*S},{5*S,2.1f*S},color(IM_COL32(137,80,19,255),alpha),0,16);
            draw->AddRectFilled({center.x-5*S,center.y},{center.x+5*S,center.y+2*S},color(IM_COL32(209,144,38,255),alpha));
            draw->AddEllipseFilled(center,{5*S,2.1f*S},color(IM_COL32(255,213,95,255),alpha),0,16);
            draw->AddEllipse(center,{3.3f*S,1.3f*S},color(IM_COL32(184,119,25,255),alpha),0,16,.7f*S);
        }
    };
    stack(7,16,2); stack(15,13,3); stack(18,19,1);
}
std::string clippedLabel(const std::string& label,float width,float font) {
    if(width<=0) return {};
    if(ImGui::GetFont()->CalcTextSizeA(font,10000,0,label.c_str()).x<=width) return label;
    const float dots=ImGui::GetFont()->CalcTextSizeA(font,10000,0,"…").x;
    if(width<=dots) return {};
    const char* end=label.c_str();
    ImGui::GetFont()->CalcTextSizeA(font,width-dots,0,label.c_str(),nullptr,&end);
    return std::string(label.c_str(),end)+"…";
}
void lootOverlay(Settings& s,UiState& u,float dt) {
    auto& o=s.loot;
    const bool arranging=u.placement.active();
    u.overlays[2]={};
    u.overlayControls[2]={};
    if(!o.visible && !arranging) return;
    if(!arranging && o.opacity<=0) return;
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha,ImGui::GetStyle().Alpha*(arranging ? std::max(.5f,o.opacity) : o.opacity));
    const auto display=ImGui::GetIO().DisplaySize;
    const float width=std::min(286*S,display.x-16),rowHeight=32*S,headerHeight=29*S;
    const float maxHeight=std::min(headerHeight+(o.expanded ? 9 : 5)*rowHeight,display.y-16);
    const size_t slots=static_cast<size_t>(std::max(0.f,std::floor((maxHeight-headerHeight)/rowHeight)));
    const size_t count=std::min(slots,u.lootFeed.size());
    auto desired=u.placement.position(2,o);
    // Default anchor leaves room for the client's bottom-right menu button.
    if(desired.x==1 && desired.y==1) {
        desired.x=(display.x-32*S)/display.x;
        if(arranging) u.placement.move(2,desired);
    }
    u.placement.constrain(2,display.x,display.y,width,maxHeight,OverlayAnchor::BottomRight);
    const auto anchor=fitOverlayPosition(arranging ? u.placement.position(2,o) : desired,display.x,display.y,width,maxHeight,OverlayAnchor::BottomRight);
    const float height=arranging ? maxHeight : headerHeight+count*rowHeight;
    ImVec2 position{anchor.x*display.x-width,anchor.y*display.y-height};
    const ImVec2 header{position.x,anchor.y*display.y-headerHeight};
    const Rect control{{header.x+width-29*S,header.y},{header.x+width,header.y+headerHeight}};
    ImGuiWindowFlags flags=ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoMove|
        ImGuiWindowFlags_NoNav|ImGuiWindowFlags_NoScrollbar|ImGuiWindowFlags_NoScrollWithMouse|ImGuiWindowFlags_NoFocusOnAppearing|ImGuiWindowFlags_NoBringToFrontOnFocus;
    if(!u.interactive && !u.overlayMouseCapture) flags|=ImGuiWindowFlags_NoInputs;
    ImGui::SetNextWindowPos(position); ImGui::SetNextWindowSize({width,height}); ImGui::SetNextWindowBgAlpha(0);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{0,0});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize,0);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding,0);
    ImGui::Begin("###loot-overlay",nullptr,flags);
    ImGui::PushID(arranging ? "placement" : "normal");
    auto* draw=ImGui::GetWindowDrawList();
    u.overlays[2]={position,{position.x+width,position.y+height}};
    if(!arranging) u.overlayControls[2]=control;
    if(arranging) {
        draw->AddRectFilled(position,{position.x+width,position.y+height},color(IM_COL32(16,27,22,80)));
        draw->AddRect(position,{position.x+width,position.y+height},color(Mint,ImGui::IsWindowHovered() ? .9f : .45f));
    }
    draw->AddRectFilled(header,{header.x+width,header.y+headerHeight},color(IM_COL32(15,21,19,255),arranging ? std::max(.45f,s.opacity) : s.opacity));
    draw->AddRectFilled(position,{position.x+width,header.y},color(IM_COL32(15,21,19,255),s.bodyOpacity));
    draw->AddRectFilled(header,{header.x+2*S,header.y+headerHeight},color(Mint,.8f));
    hudText(draw,{header.x+11*S,header.y+7*S},T(s,Text::Loot),14);
    if(arranging && !o.visible) hudText(draw,{header.x+width-74*S,header.y+9*S},T(s,Text::Hidden),10,Muted);
    ImGui::SetCursorScreenPos(arranging ? ImVec2{position.x+3*S,position.y} : ImVec2{header.x+3*S,header.y});
    ImGui::BeginDisabled(!u.interactive);
    ImGui::InvisibleButton("drag",{width-(arranging ? 6.f : 34.f)*S,arranging ? height : headerHeight});
    if(u.interactive && ImGui::IsItemActive() && ImGui::IsMouseDragging(0)) {
        const auto delta=ImGui::GetIO().MouseDelta;
        const auto moved=fitOverlayPosition({anchor.x+delta.x/display.x,anchor.y+delta.y/display.y},display.x,display.y,width,maxHeight,OverlayAnchor::BottomRight);
        if(arranging) u.placement.move(2,moved);
        else { o.x=moved.x; o.y=moved.y; u.changed=true; }
    }
    hint(T(s,arranging ? Text::PlacementHint : Text::FeedHint));
    ImGui::EndDisabled();
    const float cx=header.x+width-15*S,cy=header.y+14*S;
    if(arranging) {
        for(int x:{-2,2}) for(int y:{-3,3}) draw->AddCircleFilled({cx+x*S,cy+y*S},S,color(Mint));
    } else {
        const float direction=o.expanded ? 1.f : -1.f;
        draw->AddLine({cx-4*S,cy-2*S*direction},{cx,cy+2*S*direction},color(Mint),1.6f*S);
        draw->AddLine({cx,cy+2*S*direction},{cx+4*S,cy-2*S*direction},color(Mint),1.6f*S);
    }
    if(!count && arranging) hudText(draw,{position.x+11*S,header.y-27*S},T(s,u.feedError ? Text::FeedError : Text::FeedEmpty),14,Muted);
    draw->PushClipRect(position,{position.x+width,header.y},true);
    for(size_t i=0;i<count;++i) {
        const auto index=u.lootFeed.size()-count+i;
        const auto& entry=u.lootFeed[index]; const auto& change=entry.change;
        auto& motion=u.lootMotion[entry.token%u.lootMotion.size()];
        const float target=(count-i)*rowHeight;
        if(motion.token!=entry.token) motion={entry.token,target-8*S};
        motion.offset=approach(motion.offset,target,dt,s.animations);
        const float y=header.y-motion.offset;
        const float alpha=u.lootFeed.alpha(index,s.animations);
        const auto ink=change.gain ? IM_COL32(139,228,175,255) : IM_COL32(239,145,145,255);
        const bool coins=change.kind==LootChangeKind::Penya;
        const auto visual=coins ? UiState::ItemVisual{} : itemVisual(u,change.itemId,change.name,change.icon.data());
        const auto name=coins ? std::string(T(s,Text::Coins)) : itemName(s,visual,change.itemId,change.name);
        const auto icon=coins ? u.lootPenyaIcon : visual.icon;
        if(coins && icon) itemIcon(draw,{position.x+10*S,y+5*S},20*S,icon,alpha);
        else if(coins) lootCoinIcon(draw,{position.x+8*S,y+3*S},alpha,24*S);
        else itemIcon(draw,{position.x+8*S,y+3*S},24*S,icon,alpha);
        const auto amount=std::string(change.gain ? "+" : "−")+grouped(change.amount);
        const float amountWidth=ImGui::GetFont()->CalcTextSizeA(14*S,10000,0,amount.c_str()).x;
        const auto label=clippedLabel(name,width-54*S-amountWidth,14*S);
        draw->AddText(ImGui::GetFont(),14*S,{position.x+39*S,y+7*S},color(White,alpha),label.c_str());
        draw->AddText(ImGui::GetFont(),14*S,{position.x+width-10*S-amountWidth,y+7*S},color(ink,alpha),amount.c_str());
        ImGui::SetCursorScreenPos({position.x+3*S,y}); ImGui::Dummy({width-6*S,rowHeight});
        hint((name+"  "+amount).c_str());
    }
    draw->PopClipRect(); ImGui::PopID(); ImGui::End(); ImGui::PopStyleVar(4);
}
std::string bossOverlayTitle(const Settings& s,const UiState& u) {
    std::string title=T(s,Text::BossRespawns);const auto channel=u.respawns.currentChannel();
    if(channel.known()) {char text[64];std::snprintf(text,sizeof text,T(s,Text::BossChannel),channel.number);title+=" · ";title+=text;}
    return title;
}
Text bossOverlayEmptyText(const UiState& u) {
    if(!u.respawnResources)return Text::BossResourcesMissing;
    return u.respawns.currentChannel().known()?Text::BossEmpty:Text::BossChannelWaiting;
}
float bossOverlayWidth(const Settings& s,const UiState& u) {
    const auto measure=[](const char* value,float size){return ImGui::GetFont()->CalcTextSizeA(size*S,10000,0,value).x;};
    float width=std::max(286*S,measure(bossOverlayTitle(s,u).c_str(),14)+48*S);
    const float minimum=width;
    if(s.bosses.expanded || u.bossExpand>0 || u.placement.active()) {
        const float rowHeight=34*S;
        const float maxBody=std::max(rowHeight,std::min(272*S,ImGui::GetIO().DisplaySize.y-80*S));
        const float scrollbar=u.respawns.entries.size()*rowHeight>maxBody ? ImGui::GetStyle().ScrollbarSize:0;
        const float padding=(s.bossesIcons ? 34*S:0)+34*S+scrollbar;
        for(const auto& entry:u.respawns.entries) {
            const auto time=respawnTime(entry.dueMs,u.respawnNowMs);
            const float timer=std::max(measure(time.c_str(),13),measure(T(s,Text::BossReady),13));
            width=std::max(width,measure(entry.name.c_str(),13)+timer+padding);
        }
        if(u.respawns.entries.empty())width=std::max(width,measure(T(s,bossOverlayEmptyText(u)),12)+20*S);
    }
    if(!u.placement.active())width=minimum+(width-minimum)*u.bossExpand;
    return std::ceil(std::min(width,ImGui::GetIO().DisplaySize.x-16));
}
void bossOverlay(Settings& s,UiState& u,float dt) {
    constexpr int index=4;auto& o=s.bosses;const bool arranging=u.placement.active();
    u.overlays[index]={};u.overlayControls[index]={};
    u.bossHeaderControl={};u.bossScrollbarControl={};u.bossScrollArea={};
    if((!o.visible || o.opacity<=0) && !arranging)return;
    if(u.respawns.entries.empty() && !arranging && !u.menu)return;
    const auto display=ImGui::GetIO().DisplaySize;
    u.bossExpand=arranging?1.f:approach(u.bossExpand,o.expanded?1.f:0.f,dt,s.animations);
    if(u.bossExpand<.001f)u.bossExpand=0;else if(u.bossExpand>.999f)u.bossExpand=1;
    const float width=bossOverlayWidth(s,u);
    const float body=std::max(34*S,std::min(float(u.respawns.entries.size())*34*S,std::min(272*S,display.y-80*S)))*u.bossExpand;
    const float height=29*S+body;
    auto desired=u.placement.position(index,o);
    if(s.bossesFollowDamage && !arranging)desired.y=u.effectiveLeft[0].y;
    u.placement.constrain(index,display.x,display.y,width,height,OverlayAnchor::TopRight);
    const auto anchor=fitOverlayPosition(desired,display.x,display.y,width,height,OverlayAnchor::TopRight);
    ImGui::SetNextWindowPos({anchor.x*display.x-width,anchor.y*display.y});ImGui::SetNextWindowSize({width,height});ImGui::SetNextWindowBgAlpha(0);
    auto flags=ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoMove|
        ImGuiWindowFlags_NoNav|ImGuiWindowFlags_NoScrollbar|ImGuiWindowFlags_NoScrollWithMouse|
        ImGuiWindowFlags_NoFocusOnAppearing|ImGuiWindowFlags_NoBringToFrontOnFocus;
    // Keep input flags stable so the first press on the header or scrollbar works.
    // The host routes ordinary clicks only to those controls, and wheels to the list.
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha,ImGui::GetStyle().Alpha*(arranging ? std::max(.5f,o.opacity):o.opacity));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{0,0});ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize,0);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize,{0,0});
    ImGui::Begin("###boss-overlay",nullptr,flags);ImGui::PushID(arranging ? "placement":"normal");
    const auto p=ImGui::GetWindowPos();
    auto* draw=ImGui::GetWindowDrawList();u.overlays[index]={p,{p.x+width,p.y+height}};
    draw->AddRectFilled(p,{p.x+width,p.y+29*S},color(IM_COL32(15,21,19,255),arranging ? std::max(.45f,s.opacity):s.opacity));
    draw->AddRectFilled({p.x,p.y+29*S},{p.x+width,p.y+height},color(IM_COL32(15,21,19,255),s.bodyOpacity));
    draw->AddRectFilled(p,{p.x+2*S,p.y+29*S},color(Mint,.8f));
    hudText(draw,{p.x+11*S,p.y+7*S},bossOverlayTitle(s,u).c_str(),14);
    const float cx=p.x+width-15*S,cy=p.y+14*S,dir=o.expanded ? -1.f:1.f;
    if(arranging)draw->AddRect(p,{p.x+width,p.y+height},color(Mint,.6f));
    else {
        draw->AddLine({cx-4*S,cy-2*S*dir},{cx,cy+2*S*dir},color(Mint),1.6f*S);
        draw->AddLine({cx,cy+2*S*dir},{cx+4*S,cy-2*S*dir},color(Mint),1.6f*S);
        u.overlayControls[index]={{p.x+width-29*S,p.y},{p.x+width,p.y+29*S}};
    }
    if(!arranging)u.bossHeaderControl={{p.x+3*S,p.y},{p.x+width-31*S,p.y+29*S}};
    ImGui::SetCursorPos({3*S,0});
    ImGui::InvisibleButton("drag",{width-34*S,arranging ? height:29*S});
    if(ImGui::IsItemActive() && ImGui::IsMouseDragging(0)) {
        const auto delta=ImGui::GetIO().MouseDelta;
        const auto moved=fitOverlayPosition({anchor.x+delta.x/display.x,anchor.y+delta.y/display.y},display.x,display.y,width,height,OverlayAnchor::TopRight);
        if(arranging)u.placement.move(index,moved);
        else {o.x=moved.x;o.y=moved.y;s.bossesFollowDamage=false;u.changed=true;}
    }
    hint(T(s,arranging ? Text::PlacementHint:Text::BossControlsHint));
    if(body>0 && !arranging) {
        ImGui::SetCursorPos({0,29*S});
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,{ImGui::GetStyle().ItemSpacing.x,0});
        ImGui::BeginChild("rows",{width,body},ImGuiChildFlags_None,ImGuiWindowFlags_NoBackground|ImGuiWindowFlags_NoNav);
        const auto* rows=ImGui::GetCurrentWindow();
        if(rows->ScrollMax.y>0)u.bossScrollArea={rows->Pos,{rows->Pos.x+rows->Size.x,rows->Pos.y+rows->Size.y}};
        if(rows->ScrollbarY) {
            const auto bar=ImGui::GetWindowScrollbarRect(ImGui::GetCurrentWindow(),ImGuiAxis_Y);
            u.bossScrollbarControl={bar.Min,bar.Max};
        }
        if(u.respawns.entries.empty()) {
            hudText(ImGui::GetWindowDrawList(),{p.x+10*S,p.y+39*S},T(s,bossOverlayEmptyText(u)),12,Muted);
        }
        for(std::size_t i=0;i<u.respawns.entries.size();++i) {
            const auto& entry=u.respawns.entries[i];const auto row=ImGui::GetCursorScreenPos();
            if(ImGui::IsRectVisible({width,34*S})) {
                auto* d=ImGui::GetWindowDrawList();float x=row.x+10*S;
                if(s.bossesIcons) {
                    const auto icon=u.resolveMonsterIcon ? u.resolveMonsterIcon(entry.icon):0;
                    if(icon)d->AddImage(icon,{x,row.y+4*S},{x+26*S,row.y+30*S},{0,0},{1,1},color(IM_COL32_WHITE));
                    else d->AddCircle({x+13*S,row.y+17*S},8*S,color(Mint,.7f),12,1.5f*S);
                    x+=34*S;
                }
                const bool ready=entry.dueMs<=u.respawnNowMs;
                const auto time=ready ? std::string(T(s,Text::BossReady)):respawnTime(entry.dueMs,u.respawnNowMs);
                const auto tw=ImGui::GetFont()->CalcTextSizeA(13*S,10000,0,time.c_str()).x;
                const float right=row.x+ImGui::GetContentRegionAvail().x-10*S;
                d->PushClipRect({x,row.y},{std::max(x,right-tw-12*S),row.y+34*S},true);
                hudText(d,{x,row.y+10*S},entry.name.c_str(),13);d->PopClipRect();
                hudText(d,{right-tw,row.y+10*S},time.c_str(),13,ready ? Mint:White);
            }
            ImGui::PushID(static_cast<int>(i));ImGui::InvisibleButton("boss",{std::max(1.f,ImGui::GetContentRegionAvail().x),34*S});
            if(u.interactive && ImGui::IsItemHovered()) {ImGui::BeginTooltip();ImGui::TextUnformatted(entry.name.c_str());ImGui::TextUnformatted(respawnTime(entry.dueMs,u.respawnNowMs).c_str());ImGui::EndTooltip();}
            ImGui::PopID();
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();
    } else if(arranging)hudText(draw,{p.x+10*S,p.y+39*S},T(s,Text::BossEmpty),12,Muted);
    ImGui::PopID();ImGui::End();ImGui::PopStyleVar(4);
}
void overlayControls(const Settings& s,UiState& u,OverlaySettings& overlay,int index,bool details=false) {
    const auto& area=details ? u.farmDetailsControl : u.overlayControls[index];
    if(u.placement.active() || area.max.x<=area.min.x || area.max.y<=area.min.y) return;
    // Keep this window's input flags stable between frames so the very first
    // pointer-down is handled, including when move/down arrive in one frame.
    const auto id=details ? std::string("###farm-details-control") : std::string("###overlay-control-")+std::to_string(index);
    ImGui::SetNextWindowPos(area.min); ImGui::SetNextWindowSize({area.max.x-area.min.x,area.max.y-area.min.y});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{0,0});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize,0);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize,{0,0});
    ImGui::Begin(id.c_str(),nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoSavedSettings|
        ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoNav|ImGuiWindowFlags_NoBackground|
        ImGuiWindowFlags_NoScrollbar|ImGuiWindowFlags_NoScrollWithMouse|ImGuiWindowFlags_NoFocusOnAppearing|
        ImGuiWindowFlags_NoBringToFrontOnFocus);
    // Bodies can move forward in ImGui's display order after Alt interaction.
    // Keep their small controls above them without changing keyboard focus.
    ImGui::BringWindowToDisplayFront(ImGui::GetCurrentWindow());
    if(ImGui::InvisibleButton("expand",{area.max.x-area.min.x,area.max.y-area.min.y})) {
        if(details) u.farmDetails=!u.farmDetails;
        else { overlay.expanded=!overlay.expanded; u.changed=true; }
    }
    hint(T(s,details ? (u.farmDetails ? Text::HideFarmDetails : Text::ShowFarmDetails) : (overlay.expanded ? Text::Collapse : Text::Expand)));
    ImGui::End(); ImGui::PopStyleVar(3);
}

template<class Left,class Right>
void columns(const char* id,Left left,Right right) {
    const bool split=ImGui::GetContentRegionAvail().x>=540*S;
    if(ImGui::BeginTable(id,split ? 2 : 1,ImGuiTableFlags_SizingStretchSame|ImGuiTableFlags_NoSavedSettings)) {
        ImGui::TableNextColumn(); left();
        ImGui::TableNextColumn(); right();
        ImGui::EndTable();
    }
}
std::string countRatio(uint64_t count,uint64_t attempts,bool hasCount,bool hasAttempts) {
    if(!hasCount) return Dash;
    auto value=grouped(count);
    if(hasAttempts && attempts) value+="  ("+percentage(100.*static_cast<double>(count)/attempts,true)+")";
    return value;
}
void incomingRows(const Settings& s,uint32_t fields,uint64_t damage,uint64_t hits,uint64_t attempts,uint64_t dodges,uint64_t blocks) {
    auto has=[&](uint32_t field) { return (fields&field)==field; };
    row(T(s,Text::IncomingDamage),has(FarmIncomingDamage) ? grouped(damage).c_str() : Dash,IncomingInk);
    row(T(s,Text::IncomingHits),has(FarmIncomingHits) ? grouped(hits).c_str() : Dash);
    row(T(s,Text::IncomingAttempts),has(FarmIncomingAttempts) ? grouped(attempts).c_str() : Dash);
    row(T(s,Text::Dodges),countRatio(dodges,attempts,has(FarmDodges),has(FarmIncomingAttempts)).c_str());
    row(T(s,Text::Blocks),countRatio(blocks,attempts,has(FarmBlocks),has(FarmIncomingAttempts)).c_str());
}
void lootTable(const Settings& s,const UiState& u,uint32_t fields,const std::array<FarmLootItem,128>& items,uint32_t count,
               uint32_t limit=128) {
    if(!count) {
        ImGui::TextDisabled("%s",T(s,fields&FarmLoot ? Text::NoLoot : Text::NoData));
        return;
    }
    if(ImGui::BeginTable("loot-items",2,ImGuiTableFlags_BordersInnerH|ImGuiTableFlags_SizingStretchProp|ImGuiTableFlags_NoSavedSettings)) {
        struct Entry {uint32_t index;std::string name;std::wstring key;};
        std::array<Entry,128> ordered{};
        const auto size=std::min(count,static_cast<uint32_t>(items.size()));
        for(uint32_t i=0;i<size;++i) {
            const auto& item=items[i];auto& entry=ordered[i];entry.index=i;
            const auto metadata=u.describeItem ? u.describeItem(item.itemId) : UiState::ItemVisual{};
            entry.name=itemName(s,metadata,item.itemId,item.name);
            const int length=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,entry.name.data(),static_cast<int>(entry.name.size()),nullptr,0);
            if(length>0) {entry.key.resize(length);MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,entry.name.data(),static_cast<int>(entry.name.size()),entry.key.data(),length);}
        }
        std::sort(ordered.begin(),ordered.begin()+size,[&](const auto& a,const auto& b) {
            const int result=CompareStringEx(s.language==Language::Russian?L"ru-RU":L"en-US",NORM_IGNORECASE|SORT_DIGITSASNUMBERS,a.key.c_str(),-1,b.key.c_str(),-1,nullptr,nullptr,0);
            if(result && result!=CSTR_EQUAL)return result==CSTR_LESS_THAN;
            if(!result && a.name!=b.name)return a.name<b.name;
            if(items[a.index].itemId!=items[b.index].itemId)return items[a.index].itemId<items[b.index].itemId;
            return a.index<b.index;
        });
        ImGui::TableSetupColumn(T(s,Text::Item),ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn(T(s,Text::Quantity),ImGuiTableColumnFlags_WidthFixed,132*S);
        ImGui::TableHeadersRow();
        for(uint32_t i=0;i<std::min(size,limit);++i) {
            const auto& item=items[ordered[i].index];
            ImGui::TableNextRow(0,29*S); ImGui::TableNextColumn();
            const auto visual=ImGui::IsRectVisible({24*S,24*S}) ? itemVisual(u,item.itemId,item.name) : UiState::ItemVisual{};
            const auto& name=ordered[i].name;
            itemIcon(ImGui::GetWindowDrawList(),ImGui::GetCursorScreenPos(),24*S,visual.icon);
            ImGui::Dummy({24*S,24*S}); ImGui::SameLine(0,7*S);
            ImGui::TextWrapped("%s",name.c_str());
            const auto id="#"+std::to_string(item.itemId); hint(id.c_str());
            ImGui::TableNextColumn();
            const auto quantity=grouped(item.quantity);
            const float available=ImGui::GetContentRegionAvail().x;
            const float measured=ImGui::CalcTextSize(quantity.c_str()).x;
            const float font=18*S*std::min(1.f,available/std::max(1.f,measured));
            auto p=ImGui::GetCursorScreenPos();
            p.x+=std::max(0.f,available-std::min(measured,available));
            ImGui::GetWindowDrawList()->AddText(ImGui::GetFont(),font,p,color(White),quantity.c_str());
            ImGui::Dummy({available,22*S}); hint(quantity.c_str());
        }
        ImGui::EndTable();
    }
}
size_t farmListLimit(const Settings& s,const char* id,size_t count,size_t previewCount) {
    if(count<=previewCount) return count;
    auto* storage=ImGui::GetStateStorage();
    const auto key=ImGui::GetID(id);
    bool expanded=storage->GetBool(key);
    const auto label=expanded ? std::string(T(s,Text::ShowFewer)) :
        std::string(T(s,Text::ShowAll))+" ("+std::to_string(count)+")";
    if(button(id,label.c_str(),{0,26*S})) {
        expanded=!expanded;
        storage->SetBool(key,expanded);
    }
    return expanded ? count : previewCount;
}
void farmDamage(const Settings& s,const UiState& u) {
    columns("combat-columns",[&] {
        section(T(s,Text::RecentCombat)); hint(T(s,Text::RecentHint));
        row(T(s,Text::Dps),liveKnown(u,FarmDamage) ? number(dps(u),true,s.language).c_str() : Dash,DpsInk);
        const auto& recent=u.liveCombat.view();
        row(T(s,Text::HitRate),outcomeCount(recent.hits,0,recent.hitPercent,recent.hitPercent,recent.accuracyAvailable).c_str(),Mint); hint(T(s,Text::AccuracyHint));
        row(T(s,Text::MissRate),outcomeCount(recent.misses,0,recent.missPercent,recent.missPercent,recent.accuracyAvailable).c_str(),IncomingInk); hint(T(s,Text::AccuracyHint));
        row(T(s,Text::Critical),outcomeCount(recent.criticalHits,recent.unknownOutcomeHits,recent.criticalPercent,recent.criticalMaxPercent,recent.criticalAvailable).c_str(),CriticalInk); hint(T(s,Text::CriticalHint));
        row(T(s,Text::OutgoingBlocks),outcomeCount(recent.blockedHits,recent.unknownOutcomeHits,recent.blockPercent,recent.blockMaxPercent,recent.blockAvailable).c_str(),CriticalInk); hint(T(s,Text::OutgoingBlockHint));
        if(recent.unknownOutcomeHits) {
            row(T(s,Text::UnclassifiedHits),grouped(recent.unknownOutcomeHits).c_str()); hint(T(s,Text::OutcomeRangeHint));
        }
    },[&] {
        section(T(s,Text::Incoming)); hint(T(s,Text::IncomingHint));
        const auto& total=u.farm.totals();
        incomingRows(s,total.knownFields,total.incomingDamage,total.incomingHits,total.incomingAttempts,total.dodges,total.blocks);
    });
    section(T(s,Text::Outgoing));
    columns("outgoing-columns",[&] {
        row(T(s,Text::TotalDamage),retained(u,FarmDamage,u.snapshot.damage,number(u.snapshot.damage,true,s.language)).c_str(),DamageInk);
        row(T(s,Text::Hits),retained(u,FarmHits,u.snapshot.hits,grouped(u.snapshot.hits)).c_str());
    },[&] {
        row(T(s,Text::PeakHit),retained(u,FarmPeak,u.farm.totals().peakHit,number(u.farm.totals().peakHit)).c_str(),CriticalInk);
    });
}
void farmExperience(const Settings& s,const UiState& u) {
    columns("experience-columns",[&] {
        row(T(s,Text::ExperienceHour),u.hasData && liveKnown(u,FarmExperience) ? number(xpHour(u),true,s.language).c_str() : Dash);
        row(T(s,Text::Received),retained(u,FarmExperience,u.snapshot.experience,number(u.snapshot.experience)).c_str());
        row(T(s,Text::NextLevel),eta(s,u).c_str()); hint(T(s,Text::EtaHint));
        row(T(s,Text::Progress),known(u,FarmProgress) ? percentage(u.snapshot.levelProgress*100,true).c_str() : Dash);
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,{0,0});
        ImGui::ProgressBar(known(u,FarmProgress) ? static_cast<float>(u.snapshot.levelProgress) : 0,{-1,4*S},"");
        ImGui::PopStyleVar();
    },[&] {
        row(T(s,Text::KilledMobs),retained(u,FarmKills,u.killedMobs,grouped(u.killedMobs)).c_str());
        row(T(s,Text::MobsToLevel),mobsToLevel(u).c_str()); hint(T(s,Text::MobsToLevelHint));
        moneyRow(s,u);
        row(T(s,Text::PenyaHour),u.hasData && liveKnown(u,FarmMoney) ? number(u.statistics.view().penyaPerHour,true,s.language).c_str() : Dash);
    });
}
void farmLoot(const Settings& s,const UiState& u) {
    const auto& total=u.farm.totals();
    const auto limit=farmListLimit(s,"farm-loot-limit",total.lootItems,5);
    lootTable(s,u,total.knownFields,total.loot,total.lootItems,static_cast<uint32_t>(limit));
}
struct OptionPageText { Text empty,unavailable,storageError,shareHint; };
template<class Statistics,std::size_t Count,std::size_t Tiers>
void optionPage(const Settings& s,const UiState& u,const Statistics& stats,bool available,bool storageError,
    const std::array<Text,Count>& propertyText,const std::array<OptionBonus<Tiers>,Count>& bonuses,OptionPageText labelsText) {
    if(storageError) {
        ImGui::PushStyleColor(ImGuiCol_Text,ImGui::ColorConvertU32ToFloat4(CriticalInk));
        ImGui::TextWrapped("%s",T(s,labelsText.storageError));
        ImGui::PopStyleColor();
    }
    if(!stats.total) {
        if(!storageError)
            ImGui::TextDisabled("%s",T(s,available ? labelsText.empty : labelsText.unavailable));
        return;
    }
    constexpr float tileWidth=64, tileHeight=44;
    const auto columnsFor=[&](float width) {
        const float spacing=ImGui::GetStyle().ItemSpacing.x;
        return static_cast<std::size_t>(std::max(1.f,std::floor((width+spacing)/(tileWidth*S+spacing))));
    };
    const auto columns=columnsFor(ImGui::GetContentRegionAvail().x);
    const auto rows=(stats.itemCount+columns-1)/columns;
    const float itemHeight=std::min<std::size_t>(rows,2)*(tileHeight*S+ImGui::GetStyle().ItemSpacing.y);
    if(ImGui::BeginChild("option-items",{0,itemHeight},ImGuiChildFlags_None)) {
        const auto visibleColumns=columnsFor(ImGui::GetContentRegionAvail().x);
        for(std::size_t i=0;i<stats.itemCount;++i) {
            if(i%visibleColumns) ImGui::SameLine();
            const auto& item=stats.items[i];
            ImGui::PushID(static_cast<int>(item.id));
            const auto p=ImGui::GetCursorScreenPos();
            auto* draw=ImGui::GetWindowDrawList();
            draw->AddRectFilled({p.x,p.y+4*S},{p.x+41*S,p.y+tileHeight*S},color(Border,.30f),5*S);
            const auto visual=ImGui::IsRectVisible({tileWidth*S,tileHeight*S}) ? itemVisual(u,item.id,{}) : UiState::ItemVisual{};
            itemIcon(draw,{p.x+4*S,p.y+7*S},33*S,visual.icon);
            const auto count=grouped(item.count);
            auto* font=ImGui::GetFont();
            const float measured=font->CalcTextSizeA(12*S,FLT_MAX,0,count.c_str()).x;
            const float size=12*S*std::min(1.f,(tileWidth-12)*S/std::max(1.f,measured));
            const float width=font->CalcTextSizeA(size,FLT_MAX,0,count.c_str()).x+10*S;
            const float left=p.x+std::min(29*S,tileWidth*S-width);
            draw->AddRectFilled({left,p.y},{left+width,p.y+17*S},color(IM_COL32(38,66,53,255)),5*S);
            draw->AddText(font,size,{left+5*S,p.y+(17*S-size)*.5f},color(Mint),count.c_str());
            ImGui::InvisibleButton("option-item",{tileWidth*S,tileHeight*S});
            const auto tooltip=itemName(s,visual,item.id,{})+" · "+count;
            hint(tooltip.c_str());
            ImGui::PopID();
        }
    }
    ImGui::EndChild();
    ImGui::TextDisabled(T(s,Text::TouchTotal),grouped(stats.total).c_str());
    if(stats.itemLimitReached) {
        ImGui::SameLine();
        ImGui::TextDisabled("%s",T(s,Text::TouchItemLimit));
    }
    ImGui::Separator();

    std::array<std::size_t,Count> properties{};
    std::array<std::string_view,Count> labels{};
    for(std::size_t i=0;i<properties.size();++i) {
        properties[i]=i;
        labels[i]=T(s,propertyText[i]);
    }
    const auto lower=[](unsigned char ch) { return ch>='A' && ch<='Z' ? ch+('a'-'A') : ch; };
    std::sort(properties.begin(),properties.end(),[&](auto a,auto b) {
        return std::lexicographical_compare(labels[a].begin(),labels[a].end(),labels[b].begin(),labels[b].end(),
            [&](char x,char y) { return lower(x)<lower(y); });
    });
    if(ImGui::BeginTable("option-rolls",3,ImGuiTableFlags_BordersInnerH|ImGuiTableFlags_NoSavedSettings)) {
        ImGui::TableSetupColumn(T(s,Text::TouchProperty),ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn(T(s,Text::TouchCount),ImGuiTableColumnFlags_WidthFixed,73*S);
        ImGui::TableSetupColumn(T(s,Text::TouchShare),ImGuiTableColumnFlags_WidthFixed,76*S);
        ImGui::TableNextRow(ImGuiTableRowFlags_Headers);
        for(int i=0;i<3;++i) {
            ImGui::TableSetColumnIndex(i);
            ImGui::TableHeader(ImGui::TableGetColumnName(i));
            if(i==2) hint(T(s,labelsText.shareHint));
        }
        for(const auto property:properties) {
            const auto& rolls=stats.rolls[property];
            if(std::none_of(rolls.begin(),rolls.end(),[](auto count) { return count!=0; })) continue;
            ImGui::PushID(static_cast<int>(property));
            ImGui::TableNextRow(0,25*S);
            ImGui::TableSetColumnIndex(0);
            if(ImGui::TreeNodeEx("bonus",ImGuiTreeNodeFlags_SpanAllColumns|ImGuiTreeNodeFlags_NoTreePushOnOpen,
                "%s",labels[property].data())) {
                const auto& bonus=bonuses[property];
                for(std::size_t tier=0;tier<rolls.size();++tier) {
                    const auto count=rolls[tier];
                    if(!count) continue;
                    ImGui::TableNextRow(0,22*S);
                    ImGui::TableSetColumnIndex(0);
                    ImGui::Indent(20*S);
                    ImGui::Text("+%d%s",bonus.values[tier],bonus.percent ? "%" : "");
                    ImGui::Unindent(20*S);
                    ImGui::TableSetColumnIndex(1);
                    ImGui::TextUnformatted(grouped(count).c_str());
                    ImGui::TableSetColumnIndex(2);
                    const double share=100.0*static_cast<double>(count)/static_cast<double>(stats.bonusTotal);
                    char percent[24];
                    std::snprintf(percent,sizeof percent,"%.2f",std::max(share,0.01));
                    auto* end=percent+std::strlen(percent);
                    while(end[-1]=='0') --end;
                    if(end[-1]=='.') --end;
                    *end=0;
                    if(s.language==Language::Russian) if(auto* dot=std::strchr(percent,'.')) *dot=',';
                    ImGui::TextDisabled("%s%s%%",share<0.01 ? "<" : "",percent);
                }
            }
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
}
void touchPage(const Settings& s,const UiState& u) {
    constexpr auto labels=[] {
        std::array<Text,TouchPropertyCount> result{};
        for(std::size_t i=0;i<result.size();++i)
            result[i]=static_cast<Text>(static_cast<std::size_t>(Text::TouchStrength)+i);
        return result;
    }();
    optionPage(s,u,u.touches,u.touchesAvailable,u.touchStorageError,labels,TouchBonuses,
        {Text::NoTouches,Text::TouchesUnavailable,Text::TouchStorageError,Text::TouchShareHint});
}
void drawTouchNotices(const Settings& s,const TouchNotices& notices,ImVec2 display) {
    const auto entries=notices.entries();
    if(entries.empty()) return;
    constexpr std::array tierColors{IM_COL32(249,247,237,255),IM_COL32(129,214,255,255),IM_COL32(255,216,112,255)};
    auto* draw=ImGui::GetForegroundDrawList();
    auto* font=ImGui::GetFont();
    const float center=std::floor(display.x*.5f);
    const float edge=std::max(1.f,std::round(1.25f*S));
    const auto caption=[&](const char* value,float top,float size,ImU32 ink,float alpha) {
        auto width=font->CalcTextSizeA(size,FLT_MAX,0,value).x;
        size*=std::min(1.f,(display.x-24*S)/std::max(1.f,width));
        width=font->CalcTextSizeA(size,FLT_MAX,0,value).x;
        const float left=std::floor(center-width*.5f);
        const auto outline=color(IM_COL32(19,13,9,242),alpha);
        for(const auto offset:std::array<ImVec2,8>{{{-edge,-edge},{0,-edge},{edge,-edge},{-edge,0},
            {edge,0},{-edge,edge},{0,edge},{edge,edge}}})
            draw->AddText(font,size,{left+offset.x,top+offset.y},outline,value);
        draw->AddText(font,size,{left,top},color(ink,alpha),value);
        return width;
    };

    float y=std::floor(display.y*.16f);
    const float headingAlpha=notices.alpha(entries.back(),s.animations);
    const float headingWidth=caption(T(s,Text::GoddessTouch),y,16*S,IM_COL32(255,232,181,255),headingAlpha);
    const float gap=headingWidth*.5f+10*S;
    for(const float side:{-1.f,1.f}) {
        const float x=center+side*gap,mid=y+7.5f*S;
        const auto ornament=color(IM_COL32(227,178,94,255),headingAlpha);
        draw->AddQuadFilled({x,mid-3*S},{x+2.5f*S,mid},{x,mid+3*S},{x-2.5f*S,mid},ornament);
    }
    y+=22*S;
    for(auto it=entries.rbegin();it!=entries.rend();++it) {
        const auto property=static_cast<std::size_t>(it->roll.property);
        const auto& bonus=TouchBonuses[property];
        const auto label=static_cast<Text>(static_cast<std::size_t>(Text::TouchStrength)+property);
        char result[160];
        std::snprintf(result,sizeof result,"%s +%d%s",T(s,label),bonus.values[it->roll.tier],bonus.percent ? "%" : "");
        caption(result,y,27*S,tierColors[it->roll.tier],notices.alpha(*it,s.animations));
        y+=32*S;
    }
}
void awakeningPage(const Settings& s,const UiState& u) {
    constexpr std::array labels{Text::TouchStrength,Text::TouchDexterity,Text::TouchIntelligence,Text::TouchStamina,
        Text::TouchCriticalChance,Text::TouchCriticalDamage,Text::TouchSpeed,Text::TouchAttackSpeed,Text::AwakeningDefense,
        Text::AwakeningAttack,Text::AwakeningMaxHealth,Text::TouchMaxMana,Text::AwakeningMaxFocus,Text::TouchCastSpeed};
    optionPage(s,u,u.awakenings,u.awakeningsAvailable,u.awakeningStorageError,labels,AwakeningBonuses,
        {Text::NoAwakenings,Text::AwakeningsUnavailable,Text::AwakeningStorageError,Text::AwakeningShareHint});
}
void farmHistory(const Settings& s,UiState& u) {
    if(u.historyError) {
        ImGui::TextWrapped("%s",T(s,Text::HistoryError));
        if(button("retry-history",T(s,Text::Retry),{130*S,32*S})) u.retryHistory=true;
        ImGui::Spacing();
    }
    if(u.history.empty()) { ImGui::TextDisabled("%s",T(s,Text::NoHistory)); return; }
    const auto limit=farmListLimit(s,"farm-history-limit",std::min(u.history.size(),HistoryLimit),4);
    for(auto record=u.history.rbegin(),end=record+limit;record!=end;++record) {
        char date[64]{};
        const auto seconds=record->startedMs/1000;
        if(seconds<=static_cast<uint64_t>(std::numeric_limits<std::time_t>::max())) {
            const auto time=static_cast<std::time_t>(seconds);
            if(const auto* local=std::localtime(&time))
                std::strftime(date,sizeof date,s.language==Language::Russian ? "%d.%m.%Y %H:%M" : "%Y-%m-%d %H:%M",local);
        }
        const auto title=std::string(*date ? date : Dash)+"  ·  "+duration(record->activeSeconds)+
            "###farm-"+std::to_string(record->startedMs)+"-"+std::to_string(record->endedMs);
        ImGui::PushID(title.c_str());
        if(ImGui::CollapsingHeader(title.c_str())) {
            const auto fields=record->capabilities;
            row(T(s,Text::Stopwatch),duration(record->activeSeconds).c_str());
            const bool saved=(fields&FarmDataAvailable)!=0;
            row(T(s,Text::HistoryExperience),retained(saved,fields,FarmExperience,record->experience,number(record->experience)).c_str(),IM_COL32(166,203,235,255));
            row(T(s,Text::HistoryExperiencePercent),retained(saved,fields,FarmXpPercent,record->experiencePercent,xpPercentage(record->experiencePercent)).c_str(),IM_COL32(166,203,235,255));
            row(T(s,Text::HistoryPenya),retained(saved,fields,FarmMoney,record->penya,grouped(record->penya)).c_str(),Mint);
            row(T(s,Text::HistoryPenyaSpent),retained(saved,fields,FarmMoneySpent,record->penyaSpent,grouped(record->penyaSpent)).c_str(),IncomingInk);
            const bool netKnown=saved && (fields&(FarmMoney|FarmMoneySpent))==(FarmMoney|FarmMoneySpent);
            row(T(s,Text::NetPenya),netKnown ? netPenya(record->penya,record->penyaSpent).c_str() : Dash,record->penyaSpent>record->penya ? IncomingInk : White);
            hint(T(s,Text::WalletDebitsHint));
            row(T(s,Text::TotalDamage),retained(saved,fields,FarmDamage,record->damage,number(record->damage,true,s.language)).c_str(),DamageInk);
            row(T(s,Text::KilledMobs),retained(saved,fields,FarmKills,record->killedMobs,grouped(record->killedMobs)).c_str());
            row(T(s,Text::PeakHit),retained(saved,fields,FarmPeak,record->peakHit,number(record->peakHit)).c_str(),CriticalInk);
            section(T(s,Text::Incoming)); hint(T(s,Text::IncomingHint));
            incomingRows(s,fields,record->incomingDamage,record->incomingHits,record->incomingAttempts,record->dodges,record->blocks);
            section(T(s,Text::Loot));
            lootTable(s,u,fields,record->loot,record->lootItems);
        }
        ImGui::PopID();
    }
}
constexpr std::array FarmSections{Text::Experience,Text::Damage,Text::Loot,Text::History};
Text farmNavigation(const Settings& s,float width,bool wrapped) {
    Text jump=Text::Count;
    const int perRow=wrapped ? 2 : 4;
    const float gap=ImGui::GetStyle().ItemSpacing.x;
    const float buttonWidth=std::max(1.f,(width-gap*(perRow-1))/perRow);
    const float left=ImGui::GetCursorPosX();
    ImGui::PushFont(nullptr,15*S);
    for(size_t i=0;i<FarmSections.size();++i) {
        if(i%perRow) ImGui::SameLine();
        else ImGui::SetCursorPosX(left);
        ImGui::PushID(static_cast<int>(FarmSections[i]));
        if(button("farm-jump",T(s,FarmSections[i]),{buttonWidth,25*S})) jump=FarmSections[i];
        ImGui::PopID();
    }
    ImGui::PopFont();
    return jump;
}
void farmPage(const Settings& s,UiState& u,Text jump) {
    for(const auto title:FarmSections) {
        if(title!=FarmSections.front()) ImGui::Dummy({0,8*S});
        if(jump==title)
            ImGui::SetScrollFromPosY(ImGui::GetCursorScreenPos().y-ImGui::GetWindowPos().y,0);
        section(T(s,title));
        switch(title) {
        case Text::Experience: farmExperience(s,u); break;
        case Text::Damage: farmDamage(s,u); break;
        case Text::Loot: farmLoot(s,u); break;
        case Text::History: farmHistory(s,u); break;
        default: break;
        }
    }
}
void overlayOption(const Settings& s,UiState& u,const char* id,Text label,OverlaySettings& overlay,Text tooltip) {
    const float right=ImGui::GetWindowPos().x+ImGui::GetWindowContentRegionMax().x;
    u.changed|=toggle(s,id,label,overlay.visible,tooltip);
    const float slider=128*S;
    if(ImGui::GetItemRectMax().x+12*S+slider<=right) ImGui::SameLine(ImGui::GetWindowContentRegionMax().x-slider);
    ImGui::SetNextItemWidth(std::min(slider,ImGui::GetContentRegionAvail().x));
    float percent=overlay.opacity*100;
    ImGui::PushID(id);
    if(ImGui::SliderFloat("###widget-opacity",&percent,0,100,"%.0f %%")) { overlay.opacity=percent*.01f; u.changed=true; }
    hint(T(s,Text::WidgetOpacityHint)); ImGui::PopID(); ImGui::Spacing();
}
void overlayPage(Settings& s, UiState& u) {
    overlayOption(s,u,"damage-visible",Text::OverlayDamage,s.damage,Text::OverlayHint);
    overlayOption(s,u,"xp-visible",Text::OverlayExperience,s.experience,Text::OverlayHint);
    overlayOption(s,u,"loot-visible",Text::OverlayLoot,s.loot,Text::FeedHint);
    overlayOption(s,u,"timer-visible",Text::OverlayTimer,s.timer,Text::OverlayHint);
    overlayOption(s,u,"bosses-visible",Text::BossRespawns,s.bosses,Text::BossRespawnsHint);
    u.changed|=toggle(s,"bosses-align",Text::BossFollowDamage,s.bossesFollowDamage,Text::BossFollowDamageHint);
    u.changed|=toggle(s,"bosses-icons",Text::BossIcons,s.bossesIcons,Text::BossRespawnsHint);
    u.changed|=toggle(s,"bosses-expired",Text::BossHideExpired,s.bossesHideExpired,Text::BossHideExpiredHint);
    if(button("clear-bosses",T(s,Text::BossClear),{std::min(245*S,ImGui::GetContentRegionAvail().x),30*S}))u.clearRespawns=true;
    if(!u.respawnResources)ImGui::TextWrapped("%s",T(s,Text::BossResourcesMissing));
    bool automatic=s.autoLeft;
    if(toggle(s,"auto-left",Text::AutoLeft,automatic,Text::AutoLeftHint)) {
        if(!automatic) manualLeft(s,u); else s.autoLeft=true;
        u.changed=true;
    }
    ImGui::Spacing(); ImGui::Spacing();
    if(button("arrange",T(s,Text::EditOverlays),{std::min(245*S,ImGui::GetContentRegionAvail().x),34*S},true)) beginPlacement(s,u);
    ImGui::Spacing();
    ImGui::TextColored(ImVec4(.54f,.66f,.61f,1),"%s",T(s,Text::MoveHint));
    ImGui::Spacing();
    if(button("positions",T(s,Text::ResetPositions),{std::min(245*S,ImGui::GetContentRegionAvail().x),32*S})) {
        const Settings defaults;
        auto reset=[](OverlaySettings& widget,const OverlaySettings& base){widget.x=base.x;widget.y=base.y;};
        reset(s.damage,defaults.damage); reset(s.experience,defaults.experience);
        reset(s.loot,defaults.loot); reset(s.timer,defaults.timer);
        reset(s.bosses,defaults.bosses);s.bossesFollowDamage=true;
        s.autoLeft=defaults.autoLeft; u.changed=true; u.saveSettingsNow=true;
    }
    hint(T(s,Text::ResetPositionsNowHint));
    section(T(s,Text::Appearance));
    ImGui::TextUnformatted(T(s,Text::Background));
    ImGui::SetNextItemWidth(-1);
    u.changed |= ImGui::SliderFloat("###opacity",&s.opacity,0,1,"%.2f");
    hint(T(s,Text::OpacityHint));
    ImGui::Spacing();
    ImGui::TextUnformatted(T(s,Text::StatsBackground));
    ImGui::SetNextItemWidth(-1);
    u.changed |= ImGui::SliderFloat("###body-opacity",&s.bodyOpacity,0,1,"%.2f");
    hint(T(s,Text::StatsBackgroundHint));
    ImGui::Spacing();
    u.changed |= toggle(s,"convert-currency",Text::ConvertCurrency,s.convertCurrency,Text::ConvertHint);
}
void leashMap(const Settings& s,const UiState& u,float extent) {
    const auto summary=summarize(u.leash,s.leash.radius);
    const auto origin=ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("leash-map",{extent,extent});hint(T(s,Text::LeashMapHint));
    auto* draw=ImGui::GetWindowDrawList();
    const ImVec2 center{origin.x+extent*.5f,origin.y+extent*.5f};
    draw->AddCircleFilled(center,extent*.5f,color(IM_COL32(20,30,26,210)),64);
    draw->PushClipRect(origin,{origin.x+extent,origin.y+extent},true);
    float range=s.leash.radius*1.25f;
    for(std::size_t i=0;i<u.leash.count;++i) if(u.leash.mobs[i].observed) {
        range=std::max(range,distance(u.leash.player,u.leash.mobs[i].position)*1.15f);
        if(u.leash.mobs[i].anchorKnown)range=std::max(range,(distance(u.leash.player,u.leash.mobs[i].anchor)+s.leash.radius)*1.08f);
    }
    const float scale=extent/(2*range);
    auto point=[&](LeashPoint p){return ImVec2{center.x+(p.x-u.leash.player.x)*scale,center.y-(p.z-u.leash.player.z)*scale};};
    draw->AddLine({origin.x,center.y},{origin.x+extent,center.y},color(Border,.5f));
    draw->AddLine({center.x,origin.y},{center.x,origin.y+extent},color(Border,.5f));
    if(summary.known) {
        const auto region=leashRegion(u.leash,s.leash.radius);
        std::array<ImVec2,192> polygon{};
        for(std::size_t i=0;i<region.count;++i) polygon[i]=point(region.points[i]);
        if(region.count>=3) {
            const auto ink=summary.unanchored || u.leash.incomplete || u.leash.positionGap?CriticalInk:Mint;
            draw->AddConvexPolyFilled(polygon.data(),static_cast<int>(region.count),color(ink,.10f));
            draw->AddPolyline(polygon.data(),static_cast<int>(region.count),color(ink,.7f),ImDrawFlags_Closed,1.2f*S);
        }
    }
    for(std::size_t i=0;i<u.leash.count;++i) {
            if(!u.leash.mobs[i].observed)continue;
            const auto p=point(u.leash.mobs[i].position);
            const bool limiting=summary.known && s.leash.highlight && i==summary.limiting;
            const auto ink=!u.leash.mobs[i].anchorKnown?CriticalInk:limiting?IncomingInk:Muted;
            const float size=limiting ? 4*S : 2.5f*S;
            if(limiting) draw->AddLine(center,p,color(ink,.55f),S);
            if(u.leash.mobs[i].anchorKnown)draw->AddRectFilled({p.x-size,p.y-size},{p.x+size,p.y+size},color(ink));
            else draw->AddRect({p.x-size,p.y-size},{p.x+size,p.y+size},color(ink),0,0,S);
    }
    if(u.leash.facingKnown && valid(u.leash.facing)) {
        const ImVec2 f{u.leash.facing.x,-u.leash.facing.z},side{-f.y,f.x};
        const ImVec2 tip{center.x+f.x*9*S,center.y+f.y*9*S},left{center.x-f.x*5*S+side.x*5*S,center.y-f.y*5*S+side.y*5*S},right{center.x-f.x*5*S-side.x*5*S,center.y-f.y*5*S-side.y*5*S};
        draw->AddTriangleFilled(tip,left,right,color(White));draw->AddTriangle(tip,left,right,color(IM_COL32(21,44,34,255)),1.5f*S);
    } else {draw->AddCircleFilled(center,3.5f*S,color(White),12);draw->AddCircle(center,6*S,color(White,.45f),16,S);}
    draw->PopClipRect();
}
// Compact cards share the regular palette and keep details in hover hints.
void packInk(ImVec2 p,ImVec2 size,const char* label,float fontSize=15,ImU32 ink=White,bool centered=true) {
    auto* font=ImGui::GetFont();float pixels=fontSize*S;
    const float measured=font->CalcTextSizeA(pixels,FLT_MAX,0,label).x;
    if(measured>size.x) pixels*=std::max(.75f,size.x/std::max(1.f,measured));
    const auto extent=font->CalcTextSizeA(pixels,FLT_MAX,0,label);
    ImGui::GetWindowDrawList()->AddText(font,pixels,{std::round(p.x+(centered?(size.x-extent.x)*.5f:0)),std::round(p.y+(size.y-extent.y)*.5f)},color(ink),label);
}
bool packSwitch(const Settings& s,UiState& u,const char* id,Text label,bool& value,Text tooltip=Text::Count,bool leading=false) {
    ImGui::PushID(id);const auto p=ImGui::GetCursorScreenPos();const float available=ImGui::GetContentRegionAvail().x;
    const float labelWidth=ImGui::GetFont()->CalcTextSizeA(15*S,FLT_MAX,0,T(s,label)).x;
    const float w=leading?std::min(available,labelWidth+48*S):available;
    const bool clicked=ImGui::InvisibleButton("###toggle",{w,28*S},ImGuiButtonFlags_EnableNav);
    packInk({p.x+(leading?44*S:0),p.y},{std::max(1.f,w-(leading?44:46)*S),28*S},T(s,label),15,White,false);
    auto* draw=ImGui::GetWindowDrawList();const float right=leading?p.x+33*S:p.x+w-3*S;
    draw->AddRectFilled({right-30*S,p.y+6*S},{right,p.y+22*S},color(value?IM_COL32(74,129,103,255):IM_COL32(43,51,45,255)),8*S);
    draw->AddCircleFilled({right-(value?8:22)*S,p.y+14*S},5.5f*S,color(value?Mint:Muted));
    if(tooltip!=Text::Count)hint(T(s,tooltip));
    if(clicked){value=!value;u.changed=true;}ImGui::PopID();return clicked;
}
bool packButton(const char* id,const char* label,ImVec2 size) {
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding,4*S);ImGui::PushStyleColor(ImGuiCol_Text,{0,0,0,0});
    const bool clicked=button(id,"",size);ImGui::PopStyleColor();
    packInk(ImGui::GetItemRectMin(),ImGui::GetItemRectSize(),label,14);ImGui::PopStyleVar();return clicked;
}
bool packCard(const char* id,ImVec2 size) {
    ImGui::PushStyleColor(ImGuiCol_ChildBg,{.118f,.126f,.114f,1});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{14*S,10*S});ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding,6*S);
    const bool visible=ImGui::BeginChild(id,size,ImGuiChildFlags_Borders|ImGuiChildFlags_AlwaysUseWindowPadding,ImGuiWindowFlags_NoScrollbar|ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleVar(2);ImGui::PopStyleColor();return visible;
}
void packHeading(const Settings& s,Text title,bool eye=false) {
    const auto p=ImGui::GetCursorScreenPos();const float w=ImGui::GetContentRegionAvail().x;auto* d=ImGui::GetWindowDrawList();
    d->AddRectFilled(p,{p.x+26*S,p.y+26*S},color(IM_COL32(39,48,41,255)),5*S);
    const ImVec2 c{p.x+13*S,p.y+13*S};d->AddCircle(c,(eye?6:5)*S,color(Mint),20,1.2f*S);
    if(eye)d->AddCircleFilled(c,2*S,color(Mint));
    else {d->AddLine({c.x-8*S,c.y},{c.x+8*S,c.y},color(Mint),S);d->AddLine({c.x,c.y-8*S},{c.x,c.y+8*S},color(Mint),S);}
    packInk({p.x+34*S,p.y},{std::max(1.f,w-68*S),26*S},T(s,title),17);
    ImGui::Dummy({w,29*S});ImGui::Separator();
}
void leashPage(Settings& s,UiState& u) {
    ImGui::PushFont(nullptr,16*S);ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,{8*S,4*S});
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,{8*S,3*S});
    const float width=ImGui::GetContentRegionAvail().x,gap=12*S;
    packSwitch(s,u,"leash-enabled",Text::LeashEnable,s.leash.enabled,Text::LeashHint,true);
    ImGui::Dummy({0,4*S});
    const bool columns=width>=510*S;const float cardWidth=columns?(width-gap)*.5f:width;
    auto slider=[&](const char* id,Text label,float& value,float low,float high,const char* format,Text tip=Text::Count) {
        ImGui::PushID(id);const auto p=ImGui::GetCursorScreenPos();const float w=ImGui::GetContentRegionAvail().x;
        packInk(p,{w,20*S},T(s,label),14,Muted,false);ImGui::Dummy({w,20*S});
        if(tip!=Text::Count)hint(T(s,tip));
        ImGui::SetNextItemWidth(-1);u.changed|=ImGui::SliderFloat("##value",&value,low,high,format,ImGuiSliderFlags_AlwaysClamp);
        if(tip!=Text::Count)hint(T(s,tip));ImGui::PopID();
    };
    if(packCard("##pack-pursuit",{cardWidth,242*S})) {
        packHeading(s,Text::LeashPursuit);
        slider("leash-radius",Text::LeashRadius,s.leash.radius,10,500,"%.0f",Text::LeashRadiusHint);
        s.leash.warning=std::min(s.leash.warning,s.leash.radius);
        slider("leash-warning",Text::LeashWarning,s.leash.warning,1,s.leash.radius,"%.0f");
        slider("leash-retention",Text::LeashRetention,s.leash.retention,5,120,"%.0f",Text::LeashRetentionHint);
        if(packSwitch(s,u,"leash-follow",Text::LeashFollowHits,s.leash.followHits,Text::LeashFollowHint))u.clearLeash=true;
    }ImGui::EndChild();
    if(columns)ImGui::SameLine(0,gap);else ImGui::Dummy({0,4*S});
    if(packCard("##pack-display",{cardWidth,242*S})) {
        packHeading(s,Text::LeashDisplay,true);
        packSwitch(s,u,"leash-indicator",Text::LeashIndicator,s.leash.indicator);
        packSwitch(s,u,"leash-map-visible",Text::LeashMap,s.leash.map,Text::LeashMapHint);
        packSwitch(s,u,"leash-world",Text::LeashWorld,s.leash.worldBoundary,Text::LeashWorldHint);
        packSwitch(s,u,"leash-highlight",Text::LeashHighlight,s.leash.highlight);
        packSwitch(s,u,"leash-warning-only",Text::LeashWarningOnly,s.leash.warningOnly);
        if(packButton("pack-customize",T(s,Text::LeashCustomize),{-1,28*S}))ImGui::OpenPopup("##pack-view");
        const auto display=ImGui::GetIO().DisplaySize;
        ImGui::SetNextWindowPos({display.x*.5f,display.y*.5f},ImGuiCond_Appearing,{.5f,.5f});
        ImGui::SetNextWindowSize({std::min(340*S,display.x-24),0});
        ImGui::SetNextWindowSizeConstraints({0,0},{display.x-24,display.y-24});
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{14*S,12*S});
        if(ImGui::BeginPopup("##pack-view")) {
            ImGui::TextUnformatted(T(s,Text::LeashCustomize));ImGui::Separator();
            if(s.leash.worldBoundary) {
                slider("leash-world-width",Text::LeashSurfaceWidth,s.leash.worldWidth,.15f,3,"%.2f");
                slider("leash-world-glow",Text::LeashSurfaceGlow,s.leash.worldGlow,0,1,"%.2f");
                packSwitch(s,u,"leash-world-pulse",Text::LeashSurfacePulse,s.leash.worldPulse);
                ImGui::Separator();
            }
            packSwitch(s,u,"leash-right",Text::LeashAutoRight,s.leash.autoRight);
            packSwitch(s,u,"leash-returning",Text::LeashForgetReturning,s.leash.forgetReturning,Text::LeashForgetReturningHint);
            slider("leash-size",Text::LeashMapSize,s.leash.mapSize,120,300,"%.0f");
            slider("leash-opacity",Text::LeashOpacity,s.leash.opacity,.1f,1,"%.2f");
            ImGui::BeginDisabled(s.leash.autoRight);slider("leash-x",Text::LeashPositionX,s.leash.x,0,1,"%.2f");ImGui::EndDisabled();
            slider("leash-y",Text::LeashPositionY,s.leash.y,0,1,"%.2f");
            if(packButton("pack-view-close",T(s,Text::Close),{-1,28*S}))ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }ImGui::PopStyleVar();
    }ImGui::EndChild();
    ImGui::Dummy({0,5*S});
    if(packCard("##pack-status",{width,67*S})) {
        const auto summary=summarize(u.leash,s.leash.radius);const auto p=ImGui::GetCursorScreenPos();
        const float w=ImGui::GetContentRegionAvail().x;char count[64];std::snprintf(count,sizeof count,"%s: %zu",T(s,Text::LeashTracking),u.leash.count);
        packInk(p,{w*.5f,22*S},count,15,White,false);
        if(summary.known) {
            char value[80];std::snprintf(value,sizeof value,"~ %.1f %s",summary.remaining,T(s,Text::LeashUnits));
            packInk({p.x+w*.5f,p.y},{w*.5f,22*S},value,17,summary.unanchored || u.leash.incomplete || u.leash.positionGap?CriticalInk:summary.remaining<=s.leash.warning?IncomingInk:Mint);
            packInk({p.x+w*.5f,p.y+24*S},{w*.5f,18*S},T(s,Text::LeashRemaining),12,Muted);
        }
        const Text status=!u.leash.available?Text::LeashUnavailable:!summary.known?Text::LeashWaiting:u.leash.incomplete || u.leash.positionGap?Text::LeashIncomplete:Text::LeashHint;
        if(summary.unanchored){char note[96];std::snprintf(note,sizeof note,T(s,Text::LeashUnknownAnchors),summary.unanchored);packInk({p.x,p.y+24*S},{w*.5f,18*S},note,12,CriticalInk,false);ImGui::SetCursorScreenPos({p.x,p.y+24*S});ImGui::InvisibleButton("##pack-unknown-info",{w*.5f,18*S});hint(T(s,Text::LeashUnknownHint));}
        else if(status!=Text::LeashHint)packInk({p.x,p.y+24*S},{w*(summary.known?.5f:1.f),18*S},T(s,status),12,Muted,false);
        else if(s.leash.worldBoundary && !u.leashProjection.available)packInk({p.x,p.y+24*S},{w*.5f,18*S},T(s,Text::LeashProjectionMissing),12,Muted,false);
    }ImGui::EndChild();
    ImGui::Dummy({0,4*S});const float buttonWidth=(width-gap)*.5f;
    if(packButton("leash-clear",T(s,Text::LeashClear),{buttonWidth,30*S}))u.clearLeash=true;
    ImGui::SameLine(0,gap);
    if(packButton("leash-defaults",T(s,Text::LeashReset),{buttonWidth,30*S})){s.leash={};u.clearLeash=true;u.changed=true;}
    ImGui::PopStyleVar(2);ImGui::PopFont();
}
void leashOverlay(const Settings& s,const UiState& u) {
    if(!s.leash.enabled || (!s.leash.indicator && !s.leash.map) || u.placement.active())return;
    const auto summary=summarize(u.leash,s.leash.radius);const bool partial=summary.unanchored || u.leash.incomplete || u.leash.positionGap;
    if(s.leash.warningOnly && (!u.leash.count || (summary.known && !partial && summary.remaining>s.leash.warning)))return;
    const auto display=ImGui::GetIO().DisplaySize;
    float content=std::floor(std::min(s.leash.mapSize*S,display.x-16-24*S));
    const bool map=s.leash.map && u.leash.count>0;
    const bool bar=s.leash.indicator && summary.known;
    char note[128]{};
    if(!u.leash.available)std::snprintf(note,sizeof note,"%s",T(s,Text::LeashUnavailable));
    else if(summary.unanchored)std::snprintf(note,sizeof note,T(s,Text::LeashUnknownAnchors),summary.unanchored);
    else if(u.leash.incomplete || u.leash.positionGap)std::snprintf(note,sizeof note,"%s",T(s,Text::LeashIncomplete));
    else if(!u.leash.count)std::snprintf(note,sizeof note,"%s",T(s,Text::LeashWaiting));
    else if(s.leash.worldBoundary && !u.leashProjection.available)std::snprintf(note,sizeof note,"%s",T(s,Text::LeashProjectionMissing));
    else if(s.leash.worldBoundary && (!u.leashGround.available || (u.leashGround.incomplete && !u.leashGround.count)))std::snprintf(note,sizeof note,"%s",T(s,Text::LeashTerrainMissing));
    else if(s.leash.worldBoundary && u.leashGround.incomplete)std::snprintf(note,sizeof note,"%s",T(s,Text::LeashGroundGaps));
    else if(s.leash.worldBoundary && !u.leashSurfaceReady)std::snprintf(note,sizeof note,"%s",T(s,Text::LeashSurfaceMissing));
    else if(s.leash.worldBoundary && !u.leashGround.count)std::snprintf(note,sizeof note,"%s",T(s,Text::LeashNoArea));
    else if(summary.known && summary.remaining<0)std::snprintf(note,sizeof note,"%s",T(s,Text::LeashOutside));
    const bool distanceRow=!note[0] && summary.known;
    auto noteHeight=[&](){return note[0]?ImGui::GetFont()->CalcTextSizeA(12*S,FLT_MAX,std::max(1.f,content),note).y+5*S:distanceRow?20*S:0;};
    float base=20*S+22*S+22*S+(bar?8*S:0)+noteHeight()+(map?7*S:0);
    if(map){content=std::floor(std::min(content,std::max(40*S,display.y-16-base)));base=20*S+22*S+22*S+(bar?8*S:0)+noteHeight()+7*S;}
    const float width=std::floor(content+24*S),height=std::min(display.y-16,base+(map?content:0));
    ImGui::SetNextWindowPos({keepOnScreen(s.leash.autoRight?display.x-width-8:s.leash.x*display.x,width,display.x,8),keepOnScreen(s.leash.y*display.y,height,display.y,8)});
    ImGui::SetNextWindowSize({width,height});ImGui::SetNextWindowBgAlpha(s.leash.opacity);
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha,s.leash.opacity);ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{12*S,10*S});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize,0);ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding,7*S);
    ImGui::Begin("###leash-overlay",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoInputs|ImGuiWindowFlags_NoFocusOnAppearing|ImGuiWindowFlags_NoBringToFrontOnFocus);
    auto p=ImGui::GetCursorScreenPos();packInk(p,{content,19*S},T(s,Text::Leash),15,White,false);ImGui::Dummy({content,19*S});
    p=ImGui::GetCursorScreenPos();char count[64],value[64];std::snprintf(count,sizeof count,"%s: %zu",T(s,Text::LeashTracking),u.leash.count);
    const auto ink=partial?CriticalInk:summary.known && summary.remaining<=s.leash.warning?IncomingInk:Mint;
    if(summary.known)std::snprintf(value,sizeof value,"~ %.1f %s",summary.remaining,T(s,Text::LeashUnits));
    else std::snprintf(value,sizeof value,"%s",Dash);
    packInk(p,{content*.5f,19*S},count,12,Muted,false);
    if(s.leash.indicator){const float valueWidth=std::min(content*.5f,ImGui::GetFont()->CalcTextSizeA(13*S,FLT_MAX,0,value).x);packInk({p.x+content-valueWidth,p.y},{valueWidth,19*S},value,13,ink,false);}
    ImGui::Dummy({content,19*S});
    if(bar){ImGui::PushStyleColor(ImGuiCol_PlotHistogram,ImGui::ColorConvertU32ToFloat4(ink));ImGui::ProgressBar(std::clamp(summary.remaining/s.leash.radius,0.f,1.f),{content,5*S},"");ImGui::PopStyleColor();}
    if(map){ImGui::Dummy({0,S});leashMap(s,u,content);}
    if(note[0]){ImGui::PushFont(nullptr,12*S);ImGui::PushStyleColor(ImGuiCol_Text,ImGui::ColorConvertU32ToFloat4(partial?CriticalInk:Muted));ImGui::TextWrapped("%s",note);ImGui::PopStyleColor();ImGui::PopFont();}
    else if(distanceRow) {
        p=ImGui::GetCursorScreenPos();char distanceValue[64];std::snprintf(distanceValue,sizeof distanceValue,"%.0f %s",distance(u.leash.player,u.leash.mobs[summary.limiting].position),T(s,Text::LeashUnits));
        const float valueWidth=std::min(content*.4f,ImGui::GetFont()->CalcTextSizeA(11*S,FLT_MAX,0,distanceValue).x);
        packInk(p,{content-valueWidth-6*S,17*S},T(s,Text::LeashLimiting),11,Muted,false);packInk({p.x+content-valueWidth,p.y},{valueWidth,17*S},distanceValue,11,Muted,false);ImGui::Dummy({content,17*S});
    }
    ImGui::End();ImGui::PopStyleVar(4);
}
#include "settings_ui.inl"
void settingsPage(Settings& s, UiState& u) {
    settingsHintRequest={};
    ImGui::PushFont(nullptr,18*S);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,{8*S,5*S});
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,{8*S,0});
    if(u.settingsTab==1) settingsGame(s,u);
    else if(u.settingsTab==2) settingsChat(s,u);
    else if(u.settingsTab==3) settingsUpdates(s,u);
    else {
    settingsHeading(s,Text::SettingsWindow,true);
    settingsField(s,Text::LanguageLabel);
    if(settingsCombo(s,"###language",T(s,s.language==Language::English ? Text::English : Text::Russian),2)) {
        if(ImGui::Selectable("English###english",s.language==Language::English)) {s.language=Language::English;u.changed=true;}
        if(s.language==Language::English)ImGui::SetItemDefaultFocus();
        if(ImGui::Selectable("Русский###russian",s.language==Language::Russian)) {s.language=Language::Russian;u.changed=true;}
        if(s.language==Language::Russian)ImGui::SetItemDefaultFocus();
        settingsComboEnd();
    }
    settingsFieldEnd();
    settingsField(s,Text::Scale);
    u.changed|=ImGui::SliderFloat("###scale",&s.scale,.8f,1.4f,"%.2f");
    ImGui::Dummy({0,4*S});
    const auto resetWidth=std::min(ImGui::CalcTextSize(T(s,Text::ResetWindowSize)).x+16*S,ImGui::GetContentRegionAvail().x);
    ImGui::SetCursorPosX(ImGui::GetCursorPosX()+ImGui::GetContentRegionAvail().x-resetWidth-8*S);
    if(button("window-size",T(s,Text::ResetWindowSize),{resetWidth,28*S}))u.restoreMenuSize=true;
    settingsHint(T(s,Text::ResetWindowSizeHint));
    settingsHeading(s,Text::SettingsAppearance);
    u.changed|=settingsToggle(s,"animate",Text::Animation,s.animations,Text::AnimationHint);
    u.changed|=settingsToggle(s,"cursor",Text::Cursor,s.cursor,Text::CursorHint);
    settingsField(s,Text::GameSkin);
    constexpr std::array skinChoices{GameSkin::Original,GameSkin::Gold,GameSkin::Homesickness,GameSkin::Mint};
    constexpr std::array skinLabels{Text::GameSkinOriginal,Text::GameSkinGold,Text::GameSkinHomesickness,Text::GameSkinMint};
    s.gameSkin=validGameSkin(static_cast<int>(s.gameSkin));
    auto skinLabel=Text::GameSkinHomesickness;
    for(unsigned i=0;i<skinChoices.size();++i)if(s.gameSkin==skinChoices[i])skinLabel=skinLabels[i];
    if(settingsCombo(s,"###game-skin",T(s,skinLabel),4)) {
        for(unsigned i=0;i<skinChoices.size();++i) {
            ImGui::PushID(static_cast<int>(i));
            const auto label=std::string(T(s,skinLabels[i]))+"###skin";
            if(ImGui::Selectable(label.c_str(),s.gameSkin==skinChoices[i])) {
                s.gameSkin=skinChoices[i];u.changed=true;u.saveSettingsNow=true;
            }
            if(s.gameSkin==skinChoices[i])ImGui::SetItemDefaultFocus();
            ImGui::PopID();
        }
        settingsComboEnd();
    }
    settingsHint(T(s,Text::GameSkinHint));
    if(s.gameSkin!=GameSkin::Homesickness && !u.preview && (!u.gameSkinAvailable || !u.gameSkinMatched)) {
        settingsStatus(s,u.gameSkinAvailable ? Text::GameSkinWaiting:Text::GameSkinUnavailable);
        settingsHintExtend(T(s,Text::GameSkinHint));
    }
    settingsFieldEnd();
    }
    if(!u.openUpdates)settingsHelp();
    ImGui::PopStyleVar(2);
    ImGui::PopFont();
}
void updateDialog(const Settings& s,UiState& u) {
    const bool ready=u.update.state==UpdateState::Ready || u.update.state==UpdateState::RollbackReady;
    const auto notice=(ready ? "ready-" : "available-")+u.update.release.version;
    if(u.menu && !u.placement.active() && (ready || u.update.state==UpdateState::Available) && u.notifiedUpdate!=notice) {
        u.notifiedUpdate=notice; u.openUpdates=true;
    }
    if(u.openUpdates && u.menu && !u.placement.active()) {
        ImGui::OpenPopup("###ftools-updates"); u.openUpdates=false;
    }
    const auto display=ImGui::GetIO().DisplaySize;
    const float width=std::min(460*S,display.x-24);
    ImGui::SetNextWindowPos({display.x*.5f,display.y*.5f},ImGuiCond_Always,{.5f,.5f});
    ImGui::SetNextWindowSize({width,0});
    ImGui::SetNextWindowSizeConstraints({width,0},{width,display.y-24});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{22*S,18*S});
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,{8*S,10*S});
    ImGui::PushFont(nullptr,16*S);
    const auto title=std::string(T(s,Text::Updates))+"###ftools-updates";
    if(ImGui::BeginPopupModal(title.c_str(),nullptr,ImGuiWindowFlags_NoTitleBar|ImGuiWindowFlags_NoMove|
        ImGuiWindowFlags_AlwaysAutoResize|ImGuiWindowFlags_NoSavedSettings)) {
        if(!u.menu || u.placement.active() || ImGui::IsKeyPressed(ImGuiKey_Escape)) ImGui::CloseCurrentPopup();
        const auto origin=ImGui::GetWindowPos();
        ImGui::GetWindowDrawList()->AddRectFilled(origin,{origin.x+width,origin.y+2*S},color(Mint));
        if(u.logo) { ImGui::Image(u.logo,{102*S,102*S*500/1600}); ImGui::SameLine(0,18*S); }
        ImGui::AlignTextToFramePadding();
        ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(Mint),"%s",T(s,Text::Updates));
        ImGui::Separator();
        Text message=Text::UpdateIdle;
        switch(u.update.state) {
        case UpdateState::Unconfigured: message=Text::UpdateUnconfigured; break;
        case UpdateState::Checking: message=Text::UpdateChecking; break;
        case UpdateState::Current: message=Text::UpdateCurrent; break;
        case UpdateState::Available: message=Text::UpdateAvailable; break;
        case UpdateState::Downloading: message=Text::UpdateDownloading; break;
        case UpdateState::Ready: message=Text::UpdateReady; break;
        case UpdateState::RollbackReady: message=Text::UpdateRollbackReady; break;
        case UpdateState::Installing: message=Text::UpdateInstalling; break;
        case UpdateState::Installed: message=Text::UpdateInstalled; break;
        case UpdateState::Restored: message=Text::UpdateRestored; break;
        case UpdateState::Failed:
            message=u.update.error==UpdateError::Install ? Text::UpdateInstallError : u.update.error==UpdateError::Manifest ? Text::UpdateManifestError :
                u.update.error==UpdateError::Response ? Text::UpdateResponseError : Text::UpdateNetworkError;
            break;
        default: break;
        }
        ImGui::TextWrapped("%s",T(s,message));
        row(T(s,Text::InstalledVersion),Version.data());
        if(!u.update.release.version.empty()) row(T(s,Text::LatestVersion),u.update.release.version.c_str());
        const auto& notes=s.language==Language::Russian ? u.update.release.notesRu : u.update.release.notesEn;
        if(!notes.empty()) {
            section(T(s,Text::ReleaseNotes));
            ImGui::BeginChild("release-notes",{0,std::min(100*S,display.y*.2f)},ImGuiChildFlags_None);
            ImGui::PushTextWrapPos(0); ImGui::TextUnformatted(notes.c_str()); ImGui::PopTextWrapPos();
            ImGui::EndChild();
        }
        ImGui::Separator();
        ImGui::PushStyleColor(ImGuiCol_Text,ImGui::ColorConvertU32ToFloat4(Muted));
        ImGui::TextWrapped("%s",T(s,u.update.modLayout ? Text::ModUpdateHint : Text::UpdateFoundation));
        ImGui::PopStyleColor();
        const bool busy=u.update.state==UpdateState::Checking || u.update.state==UpdateState::Downloading || ready || u.update.state==UpdateState::Installing;
        const bool saveFailure=u.saveError || u.historyError || u.checkpointError;
        if(saveFailure) ImGui::TextWrapped("%s",T(s,Text::UpdateSaveFirst));
        if(u.update.canInstall && u.update.state==UpdateState::Available) {
            ImGui::BeginDisabled(saveFailure);
            if(button("download-update",T(s,Text::DownloadUpdate),{-1,32*S},true)) u.installUpdate=true;
            ImGui::EndDisabled();
        }
        if(ready && u.update.canInstall) {
            ImGui::BeginDisabled(saveFailure);
            if(button("exit-for-update",T(s,Text::CloseForUpdate),{-1,32*S},true)) u.exitForUpdate=true;
            ImGui::EndDisabled();
        }
        ImGui::BeginDisabled(u.update.state==UpdateState::Unconfigured || busy);
        if(button("check-updates",T(s,Text::CheckUpdates),{-1,32*S},true)) u.checkUpdates=true;
        ImGui::EndDisabled();
        hint(T(s,Text::UpdateCheckOnlyHint));
        if(u.update.rollback && u.update.canInstall && !busy) {
            ImGui::BeginDisabled(saveFailure);
            if(button("rollback-update",T(s,Text::RestoreUpdate),{-1,30*S})) u.rollbackUpdate=true;
            ImGui::EndDisabled();
        }
        if(button("close-updates",T(s,u.update.state==UpdateState::Available ? Text::Later : Text::Close),{-1,30*S})) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    ImGui::PopFont(); ImGui::PopStyleVar(2);
}
int calculatorDisplayPosition(std::string_view display,int cursor) {
    std::size_t at=0;
    for(;cursor>0 && at<display.size();++at) {
        if(display.substr(at).starts_with(CalculationSeparator)) at+=CalculationSeparator.size();
        --cursor;
    }
    return static_cast<int>(at);
}
int calculatorInput(ImGuiInputTextCallbackData* data) {
    auto& c=*static_cast<Calculator*>(data->UserData);
    if(data->EventFlag==ImGuiInputTextFlags_CallbackCharFilter) {
        auto& ch=data->EventChar;
        if(ch=='=') {c.keyboardEquals=true;return 1;}
        if(ch==',' ) ch='.';
        if(ch==0x00d7) ch='*';if(ch==0x00f7) ch='/';if(ch==0x2212) ch='-';
        if(ch==0x202f) ch=0x00a0;
        return (ch>='0' && ch<='9') || ch=='.' || ch=='+' || ch=='-' || ch=='*' || ch=='/' ||
            ch=='%' || ch=='(' || ch==')' || ch=='e' || ch=='E' || ch==' ' || ch==0x00a0 ? 0 : 1;
    }
    const std::string_view display(data->Buf,static_cast<std::size_t>(data->BufTextLen));
    std::string raw(display);
    int cursor=data->CursorPos,start=data->SelectionStart,end=data->SelectionEnd;
    const auto erase=[&](int index,int count) {
        raw.erase(index,count);
        for(auto* pos:{&cursor,&start,&end}) *pos-=std::clamp(*pos-index,0,count);
    };
    for(auto at=raw.find(CalculationSeparator);at!=std::string::npos;at=raw.find(CalculationSeparator,at))
        erase(static_cast<int>(at),static_cast<int>(CalculationSeparator.size()));

    if(data->EventFlag==ImGuiInputTextFlags_CallbackEdit) {
        const auto old=c.expression();
        if(c.evaluated && raw.size()>old.size() && raw.starts_with(old)) {
            const char next=raw[old.size()];
            if(calculationDigit(next) || next=='.' || next=='(') erase(0,static_cast<int>(old.size()));
        }
        if(raw==old && c.selectionStart==c.selectionEnd && display.size()<formatCalculation(old).size() &&
           ImGui::IsKeyPressed(ImGuiKey_Delete) && cursor<static_cast<int>(raw.size())) {
            // Delete at a group boundary consumes the next digit.
            erase(cursor,1);
        }
        for(int i=0;i<static_cast<int>(raw.size());++i) if(calculationOperator(raw[i])) {
            const auto first=static_cast<int>(precedingCalculationOperator(raw,i));
            if(first<i) {erase(first,i-first);i=first;}
        }
        if(raw.size()<=CalculationLimit) c.keyboardEdit(std::move(raw));
        else {c.error=CalculationError::Limit;cursor=c.cursor;start=c.selectionStart;end=c.selectionEnd;}
    } else if(!c.placeCursor) {
        const bool undo=ImGui::Shortcut(ImGuiMod_Ctrl|ImGuiKey_Z,ImGuiInputFlags_Repeat,data->ID);
        const bool redo=ImGui::Shortcut(ImGuiMod_Ctrl|ImGuiKey_Y,ImGuiInputFlags_Repeat,data->ID) ||
            ImGui::Shortcut(ImGuiMod_Ctrl|ImGuiMod_Shift|ImGuiKey_Z,ImGuiInputFlags_Repeat,data->ID);
        if((undo || redo) && c.restoreEdit(redo)) c.placeCursor=true;

        // Both sides of a separator map to the same raw position. Skip it on Right Arrow.
        const auto before=calculatorDisplayPosition(display,c.cursor);
        if(cursor==c.cursor && data->CursorPos>before && ImGui::IsKeyPressed(ImGuiKey_RightArrow) &&
           (c.selectionStart==c.selectionEnd || ImGui::GetIO().KeyShift)) {
            if(data->SelectionStart==data->CursorPos) ++start;
            if(data->SelectionEnd==data->CursorPos) ++end;
            ++cursor;
        }
    }
    if(c.placeCursor) {
        cursor=start=end=c.cursor;
        c.placeCursor=false;
    }
    const auto formatted=formatCalculation(c.expression());
    if(display!=formatted) {
        std::memcpy(data->Buf,formatted.c_str(),formatted.size()+1);
        data->BufTextLen=static_cast<int>(formatted.size());
        data->BufDirty=true;
    }
    c.cursor=cursor;c.selectionStart=start;c.selectionEnd=end;
    data->CursorPos=calculatorDisplayPosition(formatted,cursor);
    data->SelectionStart=calculatorDisplayPosition(formatted,start);
    data->SelectionEnd=calculatorDisplayPosition(formatted,end);
    return 0;
}
void calculatorPage(const Settings& s,UiState& u) {
    auto& c=u.calculator;
    const auto available=ImGui::GetContentRegionAvail();
    const float width=std::min(420*S,available.x),gap=7*S,displayHeight=84*S;
    const float keyHeight=std::clamp((available.y-displayHeight-22*S-12*S-gap*5)/6,30*S,48*S);
    const auto cursor=ImGui::GetCursorScreenPos();
    const ImVec2 p{cursor.x+std::max(0.f,(available.x-width)*.5f),cursor.y};
    auto* draw=ImGui::GetWindowDrawList();
    const ImVec2 displayEnd{p.x+width,p.y+displayHeight};
    draw->AddRectFilled(p,displayEnd,color(IM_COL32(22,33,28,255)),14*S);
    draw->AddRect(p,displayEnd,color(Border,.8f),14*S);
    const auto formatted=formatCalculation(c.expression());
    constexpr auto displayCapacity=CalculationLimit+(CalculationLimit/3)*CalculationSeparator.size();
    std::array<char,displayCapacity+CalculationSeparator.size()+1> display{};
    std::copy(formatted.begin(),formatted.end(),display.begin());
    const auto measured=ImGui::GetFont()->CalcTextSizeA(28*S,10000,0,formatted.empty() ? "0" : display.data());
    const float inputSize=std::clamp(28*S*(width-32*S)/std::max(1.f,measured.x),18*S,28*S);
    const float inputWidth=std::min(width-28*S,std::max(8*S,measured.x*(inputSize/(28*S))+6*S));
    ImGui::SetCursorScreenPos({p.x+width-14*S-inputWidth,p.y+displayHeight-inputSize-13*S});
    ImGui::PushStyleColor(ImGuiCol_FrameBg,ImVec4(0,0,0,0));
    ImGui::PushStyleColor(ImGuiCol_NavCursor,ImVec4(0,0,0,0));
    ImGui::PushStyleColor(ImGuiCol_Text,ImGui::ColorConvertU32ToFloat4(c.evaluated ? Mint : White));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,{0,0});
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize,0);
    ImGui::PushFont(nullptr,inputSize);ImGui::SetNextItemWidth(inputWidth);
    if(measured.x*(inputSize/(28*S))<width-32*S)
        if(auto* input=ImGui::GetInputTextState(ImGui::GetID("###calculator-expression"))) input->Scroll.x=0;
    if(!u.calculatorWasOpen || c.focus) {ImGui::SetKeyboardFocusHere();c.focus=false;}
    const bool enter=ImGui::InputTextWithHint("###calculator-expression","0",display.data(),display.size(),
        ImGuiInputTextFlags_EnterReturnsTrue|ImGuiInputTextFlags_CallbackCharFilter|ImGuiInputTextFlags_NoUndoRedo|
        ImGuiInputTextFlags_CallbackEdit|ImGuiInputTextFlags_CallbackAlways,calculatorInput,&c);
    if(ImGui::IsMouseClicked(ImGuiMouseButton_Left) && ImGui::IsMouseHoveringRect(p,displayEnd) && !ImGui::IsItemHovered()) {
        c.cursor=c.selectionStart=c.selectionEnd=static_cast<int>(c.expression().size());c.focus=c.placeCursor=true;
    }
    ImGui::PopFont();ImGui::PopStyleVar(2);ImGui::PopStyleColor(3);
    if(enter || c.keyboardEquals) {c.keyboardEquals=false;c.equals();ImGui::ClearActiveID();}
    const auto preview=calculate(c.expression());
    if(c.error==CalculationError::None) {
        std::string detail=c.evaluated ? formatCalculation(c.previous) : std::string{};
        if(!c.evaluated && !c.expression().empty() && preview.error==CalculationError::None) {
            const auto result=calculationNumber(preview.value);
            if(result!=c.expression()) detail="= "+formatCalculation(result);
        }
        const auto measure=ImGui::GetFont()->CalcTextSizeA(13*S,10000,0,detail.c_str());
        draw->PushClipRect({p.x+14*S,p.y+8*S},{p.x+width-14*S,p.y+29*S},true);
        text(draw,{p.x+width-14*S-measure.x,p.y+10*S},detail.c_str(),13,Muted);draw->PopClipRect();
    } else {
        const auto error=c.error==CalculationError::DivisionByZero ? Text::CalculatorDivisionError :
            c.error==CalculationError::Range ? Text::CalculatorRangeError : c.error==CalculationError::Limit ?
            Text::CalculatorLimitError : Text::CalculatorExpressionError;
        ImGui::SetCursorScreenPos({p.x+14*S,p.y+8*S});ImGui::PushFont(nullptr,12*S);
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX()+width-28*S);
        ImGui::TextColored(ImVec4(.94f,.57f,.57f,1),"%s",T(s,error));
        ImGui::PopTextWrapPos();ImGui::PopFont();
    }
    const float top=p.y+displayHeight+12*S,cell=(width-gap*3)/4;
    struct Key {const char* id;const char* label;const char* input;};
    constexpr Key keys[]{
        {"clear","C",""},{"open","(","("},{"close",")",")"},{"backspace","",""},
        {"seven","7","7"},{"eight","8","8"},{"nine","9","9"},{"divide","÷","/"},
        {"four","4","4"},{"five","5","5"},{"six","6","6"},{"multiply","×","*"},
        {"one","1","1"},{"two","2","2"},{"three","3","3"},{"subtract","−","-"},
        {"percent","%","%"},{"zero","0","0"},{"decimal",".","."},{"add","+","+"}};
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding,6*S);
    for(unsigned i=0;i<std::size(keys);++i) {
        const auto& key=keys[i];
        ImGui::SetCursorScreenPos({p.x+(i%4)*(cell+gap),top+(i/4)*(keyHeight+gap)});
        const bool action=i<4 || i%4==3 || i==16;
        ImGui::PushStyleColor(ImGuiCol_Button,action ? ImVec4(.16f,.23f,.20f,1) : ImVec4(.13f,.18f,.16f,1));
        ImGui::PushStyleColor(ImGuiCol_Text,action ? ImGui::ColorConvertU32ToFloat4(Mint) : ImGui::ColorConvertU32ToFloat4(White));
        ImGui::PushFont(nullptr,21*S);
        const bool operation=i>=4 && i%4==3;
        const bool pressed=button(key.id,operation ? "" : key.label,{cell,keyHeight});
        ImGui::PopFont();ImGui::PopStyleColor(2);
        if(operation) {
            const auto min=ImGui::GetItemRectMin(),max=ImGui::GetItemRectMax();
            const float cx=(min.x+max.x)*.5f,cy=(min.y+max.y)*.5f,r=5*S;
            if(i==11) {
                draw->AddLine({cx-r,cy-r},{cx+r,cy+r},color(Mint),1.7f*S);
                draw->AddLine({cx-r,cy+r},{cx+r,cy-r},color(Mint),1.7f*S);
            } else {
                draw->AddLine({cx-r,cy},{cx+r,cy},color(Mint),1.7f*S);
                if(i==19) draw->AddLine({cx,cy-r},{cx,cy+r},color(Mint),1.7f*S);
                if(i==7) {draw->AddCircleFilled({cx,cy-r},1.25f*S,color(Mint));draw->AddCircleFilled({cx,cy+r},1.25f*S,color(Mint));}
            }
        }
        if(i==3) {
            const auto min=ImGui::GetItemRectMin(),max=ImGui::GetItemRectMax();
            const float cx=(min.x+max.x)*.5f,cy=(min.y+max.y)*.5f;
            ImVec2 points[]{{cx-10*S,cy},{cx-4*S,cy-7*S},{cx+10*S,cy-7*S},{cx+10*S,cy+7*S},{cx-4*S,cy+7*S}};
            draw->AddPolyline(points,5,color(Mint),ImDrawFlags_Closed,1.4f*S);
            draw->AddLine({cx-2*S,cy-3*S},{cx+4*S,cy+3*S},color(Mint),1.3f*S);
            draw->AddLine({cx-2*S,cy+3*S},{cx+4*S,cy-3*S},color(Mint),1.3f*S);
        }
        if(i==0) hint(T(s,Text::CalculatorClear));
        else if(i==3) hint(T(s,Text::CalculatorBackspace));
        else if(i==16) hint(T(s,Text::CalculatorPercent));
        if(pressed) {if(i==0)c.clear();else if(i==3)c.backspace();else c.insert(key.input);ImGui::ClearActiveID();}
    }
    ImGui::SetCursorScreenPos({p.x,top+5*(keyHeight+gap)});ImGui::PushFont(nullptr,23*S);
    if(button("equals","",{width,keyHeight},true)) {c.equals();ImGui::ClearActiveID();}
    const auto equalsMin=ImGui::GetItemRectMin(),equalsMax=ImGui::GetItemRectMax();
    const float eqx=(equalsMin.x+equalsMax.x)*.5f,eqy=(equalsMin.y+equalsMax.y)*.5f;
    draw->AddLine({eqx-6*S,eqy-2.5f*S},{eqx+6*S,eqy-2.5f*S},color(Mint),1.8f*S);
    draw->AddLine({eqx-6*S,eqy+2.5f*S},{eqx+6*S,eqy+2.5f*S},color(Mint),1.8f*S);
    ImGui::PopFont();hint(T(s,Text::CalculatorEquals));ImGui::PopStyleVar();
}
constexpr Text AppearanceLabels[]={Text::AppearanceCape,Text::AppearanceMask,Text::AppearanceWings,
    Text::AppearanceHead,Text::AppearanceBody,Text::AppearanceHands,Text::AppearanceFeet,Text::AppearanceWeapon};
bool appearanceAction(const Settings& s,const char* id,Text label,int kind,bool active=false) {
    const bool clicked=button(id,"",{27*S,27*S},active);const auto p=ImGui::GetItemRectMin();
    auto* d=ImGui::GetWindowDrawList();const auto ink=color(active ? Mint:Muted);const ImVec2 c{p.x+13.5f*S,p.y+13.5f*S};
    if(kind==0) {d->AddLine({c.x-4*S,c.y-4*S},{c.x+4*S,c.y+4*S},ink,1.5f*S);d->AddLine({c.x+4*S,c.y-4*S},{c.x-4*S,c.y+4*S},ink,1.5f*S);}
    else if(kind==1) {d->PathArcTo(c,6*S,.2f,2*IM_PI-.5f,20);d->PathStroke(ink,0,1.5f*S);d->AddTriangleFilled({c.x+6*S,c.y-1*S},{c.x+1*S,c.y-2*S},{c.x+5*S,c.y-6*S},ink);}
    else {d->AddCircle({c.x,c.y-3*S},3*S,ink,16,1.4f*S);d->PathArcTo({c.x,c.y+6*S},5*S,IM_PI,2*IM_PI,16);d->PathStroke(ink,0,1.4f*S);}
    hint(T(s,label));return clicked;
}
void appearancePage(Settings& s,UiState& u) {
    auto& a=u.appearance;auto& options=s.appearance;
    if(u.menu && !a.previewWasOpen)a.previewRotation=0;
    a.previewWasOpen=u.menu;
    const auto previous=options;
    const float width=ImGui::GetContentRegionAvail().x;const bool wide=width>=460*S;
    const float dollWidth=std::min(220*S,width),dollHeight=275*S;
    auto selectedItem=[&](int slot)->const AppearanceItem* {
        if(a.catalog && options.items[slot]) for(const auto& item:a.catalog->items) if(item.id==options.items[slot]) return &item;
        return nullptr;
    };
    auto equipment=[&] {
        u.changed|=ImGui::Checkbox((std::string(T(s,Text::AppearanceEnabled))+"###appearance-enable").c_str(),&options.enabled);
        hint(T(s,Text::AppearanceHint));
        ImGui::SameLine(std::max(105*S,dollWidth-27*S));
        if(appearanceAction(s,"appearance-reset-all",Text::AppearanceResetAll,1)) {options.items={};options.weaponGlow={};u.changed=true;}
        if(options.enabled && (a.applied==AppearanceApply::Waiting || a.applied==AppearanceApply::Error || a.applied==AppearanceApply::Unsupported)) {
            ImGui::SameLine(110*S);ImGui::TextColored({.95f,.7f,.35f,1},"!");
            hint(T(s,a.applied==AppearanceApply::Error ? Text::AppearanceApplyError:a.applied==AppearanceApply::Unsupported ? Text::AppearanceUnsupported:Text::AppearanceWaiting));
        }
        const auto origin=ImGui::GetCursorScreenPos();auto* d=ImGui::GetWindowDrawList();
        const float tile=46*S,gap=8*S;
        const float previewHeight=4*(tile+gap)-gap;
        a.previewRequested=ImGui::IsRectVisible(origin,{origin.x+dollWidth,origin.y+previewHeight});
        a.previewWidth=static_cast<int>(std::ceil(dollWidth));a.previewHeight=static_cast<int>(std::ceil(previewHeight));
        if(a.previewTexture) d->AddImage(static_cast<ImTextureID>(a.previewTexture),origin,{origin.x+dollWidth,origin.y+previewHeight},{0,0},{1,1},color(IM_COL32_WHITE));
        ImGui::SetCursorScreenPos({origin.x+tile+4*S,origin.y});
        ImGui::InvisibleButton("###appearance-model",{std::max(1.f,dollWidth-2*tile-8*S),previewHeight});
        if(ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left))
            a.previewRotation=std::remainder(a.previewRotation-ImGui::GetIO().MouseDelta.x*.7f,360.f);
        if(ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))a.previewRotation=0;
        hint(T(s,a.previewStatus==AppearancePreviewStatus::Ready ? Text::AppearanceRotate:
            a.previewStatus==AppearancePreviewStatus::Unsupported ? Text::AppearancePreviewUnavailable:
            a.previewStatus==AppearancePreviewStatus::Error ? Text::AppearancePreviewError:Text::AppearanceWaiting));
        // Fashion pieces keep the game's right-hand order; accessories sit on the left.
        constexpr std::array<int,8> rows={0,1,3,0,1,2,3,2};
        for(int slot=0;slot<static_cast<int>(AppearanceParts.size());++slot) {
            const ImVec2 p{slot<3 || slot==AppearanceWeaponSlot ? origin.x:origin.x+dollWidth-tile,origin.y+rows[slot]*(tile+gap)};
            ImGui::SetCursorScreenPos(p);ImGui::PushID(slot);
            const bool clicked=ImGui::InvisibleButton("###appearance-slot",{tile,tile});
            const bool hover=ImGui::IsItemHovered();
            if(clicked) {a.slot=slot;a.dirty=true;}
            if(hover && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) {options.items[slot]=0;u.changed=true;}
            d->AddRectFilled(p,{p.x+tile,p.y+tile},color(Mint,a.slot==slot ? .11f:hover ? .07f:.025f),4*S);
            d->AddRect(p,{p.x+tile,p.y+tile},color(a.slot==slot ? Mint:Border),4*S,0,(a.slot==slot ? 1.6f:1)*S);
            const auto* item=selectedItem(slot);ImTextureID image=0;
            if(item && u.resolveItem) image=u.resolveItem(item->id,item->icon).icon;
            if(image) d->AddImage(image,{p.x+4*S,p.y+4*S},{p.x+tile-4*S,p.y+tile-4*S},{0,0},{1,1},color(IM_COL32_WHITE));
            else if(u.appearanceSlotIcon) {
                if(const auto placeholder=u.appearanceSlotIcon(slot))
                    d->AddImage(placeholder,{p.x+5*S,p.y+5*S},{p.x+tile-5*S,p.y+tile-5*S},{0,0},{1,1},color(IM_COL32_WHITE,a.slot==slot ? .85f:.55f));
            }
            if(hover) {ImGui::BeginTooltip();ImGui::TextUnformatted(T(s,AppearanceLabels[slot]));
                ImGui::PushTextWrapPos(300*S);ImGui::TextUnformatted(item ? item->name.c_str():T(s,Text::AppearanceOriginal));
                ImGui::TextDisabled("%s",T(s,Text::AppearanceSlotHint));
                if(slot==AppearanceWeaponSlot)ImGui::TextUnformatted(T(s,Text::AppearanceWeaponHint));
                ImGui::PopTextWrapPos();ImGui::EndTooltip();}
            ImGui::PopID();
        }
        ImGui::SetCursorScreenPos({origin.x,origin.y+4*(tile+gap)});ImGui::Dummy({dollWidth,1});
    };
    auto catalog=[&] {
        ImGui::AlignTextToFramePadding();ImGui::TextUnformatted(T(s,AppearanceLabels[a.slot]));
        const float actions=3*27*S+2*ImGui::GetStyle().ItemSpacing.x;
        ImGui::SameLine(std::max(65*S,ImGui::GetContentRegionAvail().x-actions));
        if(appearanceAction(s,"appearance-reset-part",Text::AppearanceResetPart,0)) {options.items[a.slot]=0;u.changed=true;}
        ImGui::SameLine();
        if(appearanceAction(s,"appearance-compatible",Text::AppearanceCompatible,2,a.compatibleOnly)) {a.compatibleOnly=!a.compatibleOnly;a.dirty=true;}
        ImGui::SameLine();if(appearanceAction(s,"appearance-reload",Text::AppearanceReload,1)) a.reload=true;
        if(a.slot==AppearanceWeaponSlot) {
            constexpr std::array glowNames={Text::AppearanceGlowNative,Text::AppearanceGlowFire,Text::AppearanceGlowWater,
                Text::AppearanceGlowWind,Text::AppearanceGlowLightning,Text::AppearanceGlowEarth};
            ImGui::TextUnformatted(T(s,Text::AppearanceGlow));hint(T(s,Text::AppearanceGlowHint));
            ImGui::SetNextItemWidth(-1);
            const auto element=std::clamp(options.weaponGlow.element,0,5);
            if(ImGui::BeginCombo("###appearance-glow-element",T(s,glowNames[element]))) {
                for(int i=0;i<static_cast<int>(glowNames.size());++i) {
                    ImGui::PushID(i);
                    if(ImGui::Selectable(T(s,glowNames[i]),element==i)){options.weaponGlow.element=i;u.changed=true;}
                    if(element==i)ImGui::SetItemDefaultFocus();
                    ImGui::PopID();
                }
                ImGui::EndCombo();
            }
            hint(T(s,Text::AppearanceGlowHint));
            ImGui::BeginDisabled(!options.weaponGlow.active());
            ImGui::TextUnformatted(T(s,Text::AppearanceGlowLevel));ImGui::SetNextItemWidth(-1);
            u.changed|=ImGui::SliderInt("###appearance-glow-level",&options.weaponGlow.level,1,20,"+%d",ImGuiSliderFlags_AlwaysClamp);
            hint(T(s,Text::AppearanceGlowHint));ImGui::EndDisabled();
        }
        ImGui::SetNextItemWidth(-1);a.dirty|=ImGui::InputTextWithHint("###appearance-search",T(s,Text::AppearanceSearchShort),a.search.data(),a.search.size());
        if(!a.catalog || a.catalog->status==AppearanceStatus::Unavailable || a.catalog->status==AppearanceStatus::Error) {
            ImGui::TextDisabled("%s",T(s,Text::AppearanceNoData));hint(T(s,a.catalog && a.catalog->status==AppearanceStatus::Error ? Text::AppearanceError:Text::AppearanceUnavailable));return;
        }
        if(a.catalog->status==AppearanceStatus::Loading) {ImGui::ProgressBar(a.catalog->total ? float(a.catalog->scanned)/a.catalog->total:0,{-1,3*S},"");
            if(ImGui::IsItemHovered()) {ImGui::BeginTooltip();ImGui::Text(T(s,Text::AppearanceLoading),a.catalog->scanned,a.catalog->total);ImGui::EndTooltip();}}
        a.filter();
        if(a.visible.empty()) {ImGui::TextDisabled("%s",T(s,Text::AppearanceNoMatches));return;}
        const float tile=48*S,gap=6*S;
        ImGui::BeginChild("appearance-grid",{0,std::max(120*S,ImGui::GetContentRegionAvail().y)},ImGuiChildFlags_None);
        const int columns=std::clamp(int((ImGui::GetContentRegionAvail().x+gap)/(tile+gap)),1,12);
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,{gap,gap});
        ImGuiListClipper clipper;clipper.Begin(static_cast<int>((a.visible.size()+columns-1)/columns),tile+gap);
        while(clipper.Step()) for(int row=clipper.DisplayStart;row<clipper.DisplayEnd;++row) for(int col=0;col<columns;++col) {
            const auto index=static_cast<std::size_t>(row*columns+col);if(index>=a.visible.size()) break;
            if(col) ImGui::SameLine();const auto& item=a.catalog->items[a.visible[index]];
            ImGui::PushID(static_cast<int>(item.id));const auto p=ImGui::GetCursorScreenPos();
            ImTextureID image=0;if(u.resolveItem && ImGui::IsRectVisible({tile,tile})) image=u.resolveItem(item.id,item.icon).icon;
            const bool incompatible=a.gender>=0 && item.gender>=0 && item.gender!=a.gender;
            ImGui::BeginDisabled(incompatible);
            if(ImGui::InvisibleButton("###appearance-item",{tile,tile})) {options.items[a.slot]=item.id;u.changed=true;}
            const bool hover=ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled),chosen=options.items[a.slot]==item.id;
            auto* d=ImGui::GetWindowDrawList();d->AddRectFilled(p,{p.x+tile,p.y+tile},color(Mint,chosen ? .13f:hover ? .07f:.025f),3*S);
            d->AddRect(p,{p.x+tile,p.y+tile},color(chosen ? Mint:Border),3*S,0,(chosen ? 1.7f:1)*S);
            if(image) d->AddImage(image,{p.x+4*S,p.y+4*S},{p.x+tile-4*S,p.y+tile-4*S},{0,0},{1,1},color(IM_COL32_WHITE,incompatible ? .35f:1));
            else if(u.appearanceSlotIcon) {
                if(const auto placeholder=u.appearanceSlotIcon(item.slot))
                    d->AddImage(placeholder,{p.x+7*S,p.y+7*S},{p.x+tile-7*S,p.y+tile-7*S},{0,0},{1,1},color(IM_COL32_WHITE,incompatible ? .25f:.55f));
            }
            ImGui::EndDisabled();
            if(hover) {ImGui::BeginTooltip();ImGui::PushTextWrapPos(310*S);ImGui::TextUnformatted(item.name.c_str());
                ImGui::TextDisabled("%s: %u",T(s,Text::AppearanceId),item.id);
                ImGui::TextDisabled("%s",T(s,item.gender==0 ? Text::TradeMale:item.gender==1 ? Text::TradeFemale:Text::TradeAny));
                ImGui::PopTextWrapPos();ImGui::EndTooltip();}
            ImGui::PopID();
        }
        ImGui::PopStyleVar();ImGui::EndChild();
    };
    if(wide && ImGui::BeginTable("appearance-layout",2,ImGuiTableFlags_SizingStretchProp)) {
        ImGui::TableSetupColumn("equipment",ImGuiTableColumnFlags_WidthFixed,dollWidth);ImGui::TableSetupColumn("catalog");ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);equipment();ImGui::TableSetColumnIndex(1);catalog();ImGui::EndTable();
    } else if(!wide) {const float x=ImGui::GetCursorPosX();ImGui::SetCursorPosX(x+(width-dollWidth)*.5f);
        ImGui::BeginChild("appearance-equipment",{dollWidth,dollHeight},ImGuiChildFlags_None,ImGuiWindowFlags_NoScrollbar|ImGuiWindowFlags_NoScrollWithMouse);
        equipment();ImGui::EndChild();catalog();}
    if(options!=previous)u.saveSettingsNow=true;
}
void tradeStar(ImDrawList* draw,ImVec2 center,float radius,ImU32 ink) {
    ImVec2 points[10];for(int i=0;i<10;++i) {const float a=i*IM_PI/5-IM_PI/2,r=radius*(i%2 ? .44f:1.f);
        points[i]={center.x+std::cos(a)*r,center.y+std::sin(a)*r};}
    draw->AddPolyline(points,10,ink,ImDrawFlags_Closed,1.2f*S);
}
bool tradeIcon(const char* id,const char* tooltip,int kind,bool active=false) {
    const bool clicked=button(id,"",{27*S,27*S},active);const auto p=ImGui::GetItemRectMin();
    auto* d=ImGui::GetWindowDrawList();const auto ink=color(active ? Mint:Muted);const ImVec2 c{p.x+13.5f*S,p.y+13.5f*S};
    if(kind==0) {d->PathArcTo(c,6*S,.4f,5.5f,20);d->PathStroke(ink,0,1.4f*S);d->AddTriangleFilled({c.x+6*S,c.y-7*S},{c.x+6*S,c.y-1*S},{c.x+1*S,c.y-4*S},ink);}
    else if(kind==1) {d->AddLine({c.x-4*S,c.y-4*S},{c.x+4*S,c.y+4*S},ink,1.4f*S);d->AddLine({c.x+4*S,c.y-4*S},{c.x-4*S,c.y+4*S},ink,1.4f*S);}
    else if(kind==2) {const ImVec2 q[]={{c.x-7*S,c.y-6*S},{c.x+7*S,c.y-6*S},{c.x+2*S,c.y},{c.x+2*S,c.y+5*S},{c.x-2*S,c.y+7*S},{c.x-2*S,c.y}};d->AddPolyline(q,6,ink,ImDrawFlags_Closed,1.3f*S);}
    else tradeStar(d,c,8*S,ink);
    hint(tooltip);return clicked;
}
void tradeItemTooltip(const Settings& s,const TradeTooltip& tooltip) {
    if(!tooltip.available) {hint(T(s,Text::TradeTooltipUnavailable));return;}
    struct Chunk {ImVec2 at;std::string_view text;ImU32 color;};std::vector<Chunk> chunks;
    const float fontSize=14*S,width=std::max(100.f,std::min(440*S,ImGui::GetIO().DisplaySize.x-32));
    auto* font=ImGui::GetFont();float x=0,y=0;const float line=fontSize+2*S;
    for(const auto& span:tooltip.spans) {
        const auto ink=IM_COL32((span.color>>16)&255,(span.color>>8)&255,span.color&255,255);
        for(std::size_t at=0;at<span.text.size();) {
            if(span.text[at]=='\n') {x=0;y+=line;++at;continue;}
            auto end=at+1;const bool space=span.text[at]==' ';
            while(end<span.text.size() && span.text[end]!='\n' && (span.text[end]==' ')==space)++end;
            const auto begin=span.text.data()+at,finish=span.text.data()+end;
            const float measured=font->CalcTextSizeA(fontSize,FLT_MAX,0,begin,finish).x;
            if(x+measured>width && x>0) {x=0;y+=line;if(space){at=end;continue;}}
            if(measured<=width) {chunks.push_back({{x,y},{begin,end-at},ink});x+=measured;}
            else for(auto* p=begin;p<finish;) {
                unsigned cp=0;const int n=ImTextCharFromUtf8(&cp,p,finish);if(n<=0)break;
                const float w=font->CalcTextSizeA(fontSize,FLT_MAX,0,p,p+n).x;
                if(x+w>width && x>0){x=0;y+=line;}
                chunks.push_back({{x,y},{p,static_cast<std::size_t>(n)},ink});x+=w;p+=n;
            }
            at=end;
        }
    }
    ImGui::PushStyleColor(ImGuiCol_PopupBg,{.94f,.96f,.95f,.99f});
    ImGui::PushStyleColor(ImGuiCol_Border,{.45f,.56f,.50f,1});ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{9*S,8*S});
    ImGui::BeginTooltip();
    const float height=y+line,maxHeight=std::max(40.f,ImGui::GetIO().DisplaySize.y-40*S);
    ImGui::BeginChild("trade-full-tooltip",{width,std::min(height,maxHeight)},ImGuiChildFlags_None);
    const auto p=ImGui::GetCursorScreenPos();auto* draw=ImGui::GetWindowDrawList();
    for(const auto& chunk:chunks)draw->AddText(font,fontSize,{p.x+chunk.at.x,p.y+chunk.at.y},chunk.color,chunk.text.data(),chunk.text.data()+chunk.text.size());
    ImGui::Dummy({width,height});ImGui::EndChild();ImGui::EndTooltip();ImGui::PopStyleVar();ImGui::PopStyleColor(2);
}
bool tradeAction(const char* id,const char* label,ImVec2 size) {
    const bool clicked=button(id,"",size);
    const auto a=ImGui::GetItemRectMin(),b=ImGui::GetItemRectMax();
    auto* font=ImGui::GetFont();auto* baked=ImGui::GetFontBaked();
    float low=FLT_MAX,high=-FLT_MAX;
    for(auto* at=label;*at;) {
        unsigned cp=0;const int n=ImTextCharFromUtf8(&cp,at,nullptr);if(n<=0)break;at+=n;
        if(const auto* glyph=baked->FindGlyph(static_cast<ImWchar>(cp));glyph && glyph->Visible){low=std::min(low,glyph->Y0);high=std::max(high,glyph->Y1);}
    }
    if(low==FLT_MAX){low=0;high=ImGui::GetFontSize();}
    const auto extent=ImGui::CalcTextSize(label);
    const ImVec4 clip{a.x,a.y,b.x,b.y};
    ImGui::GetWindowDrawList()->AddText(font,ImGui::GetFontSize(),
        {std::round((a.x+b.x-extent.x)*.5f),std::round((a.y+b.y-low-high)*.5f)},ImGui::GetColorU32(ImGuiCol_Text),label,nullptr,0,&clip);
    return clicked;
}
void tradePage(const Settings& s,UiState& u) {
    auto& t=u.trade;auto& f=t.filter;bool resetFilters=false;
    ImGui::PushFont(nullptr,16*S);ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,{6*S,3*S});
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,{5*S,3*S});ImGui::PushStyleVar(ImGuiStyleVar_CellPadding,{5*S,3*S});
    auto drawPage=[&] {
    ImGui::BeginDisabled(t.loading || (!u.preview && t.snapshot.status==TradeStatus::Unavailable));
    if(tradeIcon("trade-refresh",T(s,Text::TradeRefresh),0))t.refresh=true;
    ImGui::EndDisabled();ImGui::SameLine();
    ImGui::SetNextItemWidth(std::max(40.f,ImGui::GetContentRegionAvail().x-3*(27*S+ImGui::GetStyle().ItemSpacing.x)));
    t.dirty|=ImGui::InputTextWithHint("###trade-name",T(s,Text::TradeName),f.name.data(),f.name.size());hint(T(s,Text::TradeNameHint));
    ImGui::SameLine();
    const bool filters=f.seller[0] || f.shop[0] || f.minLevel!=1 || f.maxLevel!=200 || f.minQuantity!=1 ||
        f.minPrice || f.maxPrice || f.gender!=-1 || f.job!=-1 || f.totalPrice;
    if(tradeIcon("trade-filter-button",T(s,Text::TradeFilters),2,filters))ImGui::OpenPopup("trade-filters-popup");
    ImGui::SameLine();if(tradeIcon("trade-favorites",T(s,Text::TradeFavorites),3,f.favoritesOnly)){f.favoritesOnly=!f.favoritesOnly;t.dirty=true;}
    ImGui::SameLine();if(tradeIcon("trade-reset",T(s,Text::TradeReset),1))resetFilters=true;
    ImGui::SetNextWindowSizeConstraints({std::min(350*S,ImGui::GetIO().DisplaySize.x-20),0},
        {std::min(490*S,ImGui::GetIO().DisplaySize.x-20),std::max(100.f,ImGui::GetIO().DisplaySize.y-40)});
    if(ImGui::BeginPopup("trade-filters-popup")) {
        ImGui::TextUnformatted(T(s,Text::TradeFilters));ImGui::Separator();
        const int columns=ImGui::GetWindowSize().x<340*S ? 1:2;
        if(ImGui::BeginTable("trade-filter-grid",columns,ImGuiTableFlags_SizingStretchSame)) {
            auto field=[&](Text label) {ImGui::TableNextColumn();ImGui::TextUnformatted(T(s,label));ImGui::SetNextItemWidth(-1);};
            field(Text::TradeSeller);t.dirty|=ImGui::InputText("###trade-seller",f.seller.data(),f.seller.size());
            field(Text::TradeShop);t.dirty|=ImGui::InputText("###trade-shop",f.shop.data(),f.shop.size());
            field(Text::TradeMinLevel);t.dirty|=ImGui::InputInt("###trade-min-level",&f.minLevel,0);
            field(Text::TradeMaxLevel);t.dirty|=ImGui::InputInt("###trade-max-level",&f.maxLevel,0);
            field(Text::TradeMinPricePenya);t.dirty|=ImGui::InputScalar("###trade-min-price",ImGuiDataType_U64,&f.minPrice);
            field(Text::TradeMaxPricePenya);t.dirty|=ImGui::InputScalar("###trade-max-price",ImGuiDataType_U64,&f.maxPrice);
            field(Text::TradeMinQuantity);t.dirty|=ImGui::InputInt("###trade-quantity",&f.minQuantity,0);
            field(Text::TradeGender);const Text genders[]={Text::TradeAny,Text::TradeMale,Text::TradeFemale};
            if(ImGui::BeginCombo("###trade-gender",T(s,genders[f.gender+1]))) {
                for(int i=-1;i<2;++i)if(ImGui::Selectable(T(s,genders[i+1]),f.gender==i)){f.gender=i;t.dirty=true;}
                ImGui::EndCombo();
            }
            field(Text::TradeClass);const auto job=f.job>=0 ? t.snapshot.jobs[f.job].c_str():T(s,Text::TradeAny);
            if(ImGui::BeginCombo("###trade-job",job)) {
                if(ImGui::Selectable(T(s,Text::TradeAny),f.job==-1)){f.job=-1;t.dirty=true;}
                for(int i=0;i<40;++i)if(!t.snapshot.jobs[i].empty()){ImGui::PushID(i);
                    if(ImGui::Selectable(t.snapshot.jobs[i].c_str(),f.job==i)){f.job=i;t.dirty=true;}ImGui::PopID();}
                ImGui::EndCombo();
            }
            ImGui::EndTable();
        }
        f.minLevel=std::clamp(f.minLevel,1,200);f.maxLevel=std::clamp(f.maxLevel,1,200);f.minQuantity=std::clamp(f.minQuantity,1,32767);
        t.dirty|=ImGui::Checkbox((std::string(T(s,Text::TradePriceMode))+"###trade-price-mode").c_str(),&f.totalPrice);
        ImGui::TextWrapped("%s",T(s,Text::TradeCurrencyHint));
        ImGui::BeginDisabled(u.preview || t.snapshot.status==TradeStatus::Unavailable);
        if(button("trade-original",T(s,Text::TradeOriginal),{0,24*S}))t.openNative=true;
        ImGui::EndDisabled();hint(T(s,Text::TradeOriginalHint));ImGui::EndPopup();
    }
    if(resetFilters){f={};t.dirty=true;}
    if(t.loading)ImGui::TextDisabled("%s",T(s,Text::TradeLoading));
    else if(t.actionError)ImGui::TextWrapped("%s",T(s,Text::TradeActionError));
    else if(t.requestedAt>0 && t.updatedAt<t.requestedAt)ImGui::TextWrapped("%s",T(s,Text::TradeTimeout));
    if(t.snapshot.status!=TradeStatus::Ready){ImGui::TextWrapped("%s",T(s,t.snapshot.status==TradeStatus::Closed ? Text::TradeClosed:
        t.snapshot.status==TradeStatus::Error ? Text::TradeReadError:Text::TradeUnavailable));return;}
    t.rebuild();const bool pending=t.loading || (t.requestedAt>0 && t.updatedAt<t.requestedAt);
    const auto penyaCurrency=itemVisual(u,TradePenyaItem,{}).icon;
    const auto perinCurrency=itemVisual(u,TradePerinItem,{}).icon;
    auto copy=[&](const TradeOffer& o){const auto value=o.name+" | "+o.seller+" | "+o.shop+" | "+T(s,Text::Quantity)+": "+std::to_string(o.quantity)+
        " | "+T(s,Text::Perin)+": "+grouped(o.perin)+" | "+T(s,Text::Coins)+": "+grouped(o.price);ImGui::SetClipboardText(value.c_str());};
    constexpr Text headers[]={Text::TradeFavorite,Text::Item,Text::TradeUnitPrice,Text::TradeQuantityShort,Text::TradeLevelShort,Text::TradeSeller,Text::TradeShop,Text::TradeTotalPrice};
    constexpr int ids[]={0,1,6,3,2,4,5,7};const bool compact=ImGui::GetContentRegionAvail().x<570*S;
    const float widths[]={28,180,112,48,50,80,110,120};
    const auto flags=ImGuiTableFlags_Sortable|ImGuiTableFlags_SortMulti|ImGuiTableFlags_Resizable|ImGuiTableFlags_Reorderable|
        ImGuiTableFlags_Hideable|ImGuiTableFlags_RowBg|ImGuiTableFlags_ScrollY|ImGuiTableFlags_BordersInnerH|
        (compact ? ImGuiTableFlags_ScrollX|ImGuiTableFlags_SizingFixedFit:ImGuiTableFlags_SizingStretchProp);
    const float gap=ImGui::GetStyle().ItemSpacing.x;
    const float whisperWidth=ImGui::CalcTextSize(T(s,Text::TradeWhisper)).x+20*S;
    const float copyWidth=ImGui::CalcTextSize(T(s,Text::TradeCopy)).x+20*S;
    const float actionsWidth=whisperWidth+gap+copyWidth;
    const bool stackActions=ImGui::GetContentRegionAvail().x<actionsWidth;
    char count[96]{};std::snprintf(count,sizeof count,T(s,Text::TradeCount),t.visible.size(),t.snapshot.offers.size());
    const bool countInline=ImGui::GetContentRegionAvail().x>=actionsWidth+gap+ImGui::CalcTextSize(count).x;
    const float actionHeight=36*S;
    const float footer=(t.hasSelection ? actionHeight+(stackActions ? actionHeight+ImGui::GetStyle().ItemSpacing.y:0)+(!countInline ? ImGui::GetTextLineHeightWithSpacing():0):ImGui::GetTextLineHeight())+gap;
    if(t.visible.empty())ImGui::TextWrapped("%s",T(s,Text::TradeEmpty));
    if(ImGui::BeginTable("trade-results-v2",8,flags,{0,std::max(65*S,ImGui::GetContentRegionAvail().y-footer)})) {
        ImGui::TableSetupScrollFreeze(compact ? 0:2,1);
        for(int i=0;i<8;++i){ImGuiTableColumnFlags column=compact || i==0 || i==2 || i==3 || i==4 || i==7 ? ImGuiTableColumnFlags_WidthFixed:ImGuiTableColumnFlags_WidthStretch;
            if(i==2)column|=ImGuiTableColumnFlags_DefaultSort;
            if(i==4 || i==7)column|=ImGuiTableColumnFlags_DefaultHide;
            ImGui::TableSetupColumn((std::string(T(s,headers[i]))+"###trade-col-"+std::to_string(i)).c_str(),column,
                (column&ImGuiTableColumnFlags_WidthFixed) ? widths[i]*S:(i==1 ? 2.6f:i==6 ? 1.6f:1.f),static_cast<ImGuiID>(ids[i]));}
        ImGui::TableNextRow(ImGuiTableRowFlags_Headers,23*S);
        for(int i=0;i<8;++i)if(ImGui::TableSetColumnIndex(i)) {
            const auto* label=i==0 ? "":T(s,headers[i]);
            const auto width=ImGui::GetContentRegionAvail().x;
            ImGui::SetCursorPosX(ImGui::GetCursorPosX()+std::max(0.f,(width-ImGui::CalcTextSize(label).x)*.5f));
            ImGui::TableHeader(label);if(i==0){const auto r=ImGui::GetItemRectMin(),v=ImGui::GetItemRectMax();tradeStar(ImGui::GetWindowDrawList(),{(r.x+v.x)*.5f,(r.y+v.y)*.5f},6*S,color(Muted));hint(T(s,Text::TradeFavorite));}
        }
        if(auto* specs=ImGui::TableGetSortSpecs();specs && specs->SpecsDirty){t.sorting.clear();
            for(int i=0;i<specs->SpecsCount;++i)t.sorting.push_back({static_cast<TradeColumn>(specs->Specs[i].ColumnUserID),specs->Specs[i].SortDirection==ImGuiSortDirection_Descending});
            specs->SpecsDirty=false;t.dirty=true;t.rebuild();}
        auto centered=[&](const std::string& value){ImGui::SetCursorPosX(ImGui::GetCursorPosX()+std::max(0.f,(ImGui::GetContentRegionAvail().x-ImGui::CalcTextSize(value.c_str()).x)*.5f));ImGui::TextUnformatted(value.c_str());};
        auto price=[&](const TradeOffer& o,bool total){
            if(total && o.totalOverflow()){centered(Dash);hint(T(s,Text::TradeAmountOverflow));return;}
            const auto quantity=total ? static_cast<unsigned>(o.quantity):1u;
            const std::uint64_t perin=std::uint64_t(o.perin)*quantity,penya=o.price*quantity;
            auto a=grouped(perin),b=grouped(penya);const float image=16*S,gap=3*S;
            float width=0;if(perin)width+=image+gap+ImGui::CalcTextSize(a.c_str()).x;
            if(penya || !perin)width+=(perin ? 7*S:0)+image+gap+ImGui::CalcTextSize(b.c_str()).x;
            if(width>ImGui::GetContentRegionAvail().x){a=compactCurrency(perin);b=compactCurrency(penya);width=0;
                if(perin)width+=image+gap+ImGui::CalcTextSize(a.c_str()).x;
                if(penya || !perin)width+=(perin ? 7*S:0)+image+gap+ImGui::CalcTextSize(b.c_str()).x;}
            auto p=ImGui::GetCursorScreenPos();p.x+=std::max(0.f,(ImGui::GetContentRegionAvail().x-width)*.5f);
            auto* d=ImGui::GetWindowDrawList();
            auto part=[&](const std::string& label,ImTextureID icon,bool perin){
                if(icon)d->AddImage(icon,{p.x,p.y+2*S},{p.x+image,p.y+image+2*S},{0,0},{1,1},color(IM_COL32_WHITE));
                else if(perin){const ImVec2 gem[]={{p.x+8*S,p.y+2*S},{p.x+14*S,p.y+7*S},{p.x+12*S,p.y+15*S},{p.x+3*S,p.y+14*S},{p.x+2*S,p.y+8*S}};
                    d->AddConvexPolyFilled(gem,5,color(IM_COL32(105,190,236,255)));d->AddPolyline(gem,5,color(IM_COL32(177,225,255,255)),ImDrawFlags_Closed,S);}
                else for(int i=0;i<2;++i){const ImVec2 at{p.x+(6+i*3)*S,p.y+(11-i*4)*S};d->AddEllipseFilled(at,{5*S,3*S},color(IM_COL32(226,174,48,255)));d->AddEllipse(at,{5*S,3*S},color(IM_COL32(255,225,120,255)),0,12,S);}
                p.x+=image+gap;d->AddText(p,color(White),label.c_str());p.x+=ImGui::CalcTextSize(label.c_str()).x;
            };
            if(perin){part(a,perinCurrency,true);if(penya)p.x+=7*S;}
            if(penya || !perin)part(b,penyaCurrency,false);
            ImGui::Dummy({ImGui::GetContentRegionAvail().x,22*S});
            const auto value=grouped(total ? o.total():o.unitValue());hint((value+" "+T(s,Text::Coins)).c_str());
        };
        ImGuiListClipper clipper;clipper.Begin(static_cast<int>(t.visible.size()),29*S);
        while(clipper.Step())for(int row=clipper.DisplayStart;row<clipper.DisplayEnd;++row){const auto index=t.visible[row];const auto& o=t.snapshot.offers[index];
            ImGui::PushID(static_cast<int>(index));ImGui::TableNextRow(ImGuiTableRowFlags_None,29*S);
            if(ImGui::TableSetColumnIndex(0)){const auto p=ImGui::GetCursorScreenPos();const float width=ImGui::GetContentRegionAvail().x;
                if(ImGui::InvisibleButton("trade-favorite",{width,22*S}))t.toggleFavorite(o);
                tradeStar(ImGui::GetWindowDrawList(),{p.x+width*.5f,p.y+11*S},7*S,color(t.favorite(o) ? Mint:Muted));hint(T(s,Text::TradeFavorite));}
            if(ImGui::TableSetColumnIndex(1)){const auto p=ImGui::GetCursorScreenPos();const float width=ImGui::GetContentRegionAvail().x;
                if(ImGui::Selectable("###trade-select",t.hasSelection && t.selected==o,ImGuiSelectableFlags_AllowDoubleClick,{width,22*S})){
                    t.selected=o;t.hasSelection=true;if(ImGui::IsMouseDoubleClicked(0) && !pending && !u.preview)t.whisper=true;}
                const bool hover=ImGui::IsItemHovered();const auto visual=itemVisual(u,o.item,{});
                const ImVec2 at=p;itemIcon(ImGui::GetWindowDrawList(),at,22*S,visual.icon);
                ImGui::RenderTextEllipsis(ImGui::GetWindowDrawList(),{at.x+26*S,at.y+2*S},{p.x+width,p.y+22*S},p.x+width,o.name.c_str(),nullptr,nullptr);
                if(hover && ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort)){
                    if(t.tooltipIndex!=index || t.tooltipGeneration!=t.snapshot.generation || (!t.tooltip.available && ImGui::GetTime()>=t.tooltipRetry)){
                        t.tooltipIndex=index;t.tooltipGeneration=t.snapshot.generation;t.tooltipRetry=ImGui::GetTime()+1;
                        t.tooltip=u.resolveTradeTooltip ? u.resolveTradeTooltip(o,index,t.snapshot.generation):TradeTooltip{};
                    }
                    tradeItemTooltip(s,t.tooltip);
                }
                if(ImGui::BeginPopupContextItem("trade-row-menu")){
                    t.selected=o;t.hasSelection=true;ImGui::BeginDisabled(pending || u.preview);
                    if(ImGui::MenuItem(T(s,Text::TradeWhisper)))t.whisper=true;ImGui::EndDisabled();
                    if(ImGui::MenuItem(T(s,Text::TradeCopy)))copy(o);
                    ImGui::BeginDisabled(u.preview);if(ImGui::MenuItem(T(s,Text::TradeOriginal)))t.openNative=true;ImGui::EndDisabled();ImGui::EndPopup();}
            }
            if(ImGui::TableSetColumnIndex(2))price(o,false);
            if(ImGui::TableSetColumnIndex(3))centered(std::to_string(o.quantity));
            if(ImGui::TableSetColumnIndex(4))centered(std::to_string(o.level));
            if(ImGui::TableSetColumnIndex(5))centered(o.seller);
            if(ImGui::TableSetColumnIndex(6)){centered(o.shop);hint(o.shop.c_str());}
            if(ImGui::TableSetColumnIndex(7))price(o,true);
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    if(t.hasSelection){
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding,0);
        ImGui::BeginDisabled(pending || u.preview);
        if(tradeAction("trade-whisper",T(s,Text::TradeWhisper),{whisperWidth,actionHeight}))t.whisper=true;
        ImGui::EndDisabled();
        if(!stackActions)ImGui::SameLine();
        if(tradeAction("trade-copy",T(s,Text::TradeCopy),{copyWidth,actionHeight}))copy(t.selected);
        ImGui::PopStyleVar();
        if(countInline)ImGui::SameLine();
    }
    ImGui::TextDisabled(T(s,Text::TradeCount),t.visible.size(),t.snapshot.offers.size());
    if(ImGui::IsItemHovered()){ImGui::BeginTooltip();ImGui::TextWrapped("%s",T(s,Text::TradeSortHint));
        ImGui::TextWrapped("%s",T(s,Text::TradeSessionHint));if(t.updatedAt>=0)ImGui::Text(T(s,Text::TradeAge),std::max(0.,t.clock-t.updatedAt));ImGui::EndTooltip();}
    };drawPage();ImGui::PopStyleVar(3);ImGui::PopFont();
}
void icon(ImDrawList* d, ImVec2 p, int index, ImU32 ink) {
    const float x=p.x,y=p.y;
    if(index==0) {
        for(int i=0;i<4;++i) d->AddRect({x+(i%2)*10*S,y+(i/2)*10*S},{x+(i%2)*10*S+6*S,y+(i/2)*10*S+6*S},ink,1*S,0,1.3f*S);
    } else if(index==1) {
        d->AddLine({x,y+16*S},{x+5*S,y+6*S},ink,2*S);
        d->AddLine({x+5*S,y+6*S},{x+10*S,y+11*S},ink,2*S);
        d->AddLine({x+10*S,y+11*S},{x+17*S,y},ink,2*S);
    } else if(index==2) {
        d->AddCircle({x+8*S,y+8*S},8*S,ink,20,1.5f*S);
        d->AddLine({x+3*S,y+8*S},{x+8*S,y+3*S},ink,1.5f*S);
        d->AddLine({x+8*S,y+3*S},{x+13*S,y+8*S},ink,1.5f*S);
        d->AddLine({x+8*S,y+3*S},{x+8*S,y+14*S},ink,1.5f*S);
    } else if(index==12) {
        d->AddCircle({x+4.7f*S,y+4.7f*S},4*S,ink,20,1.25f*S);
        d->AddLine({x+8*S,y+8*S},{x+13*S,y+13*S},ink,1.4f*S);
    } else if(index==3) {
        d->AddRect({x,y},{x+17*S,y+13*S},ink,2*S,0,1.5f*S);
        d->AddRect({x+7*S,y+6*S},{x+21*S,y+18*S},ink,2*S,0,1.5f*S);
    } else if(index==4) {
        for(int i=0;i<3;++i) {
            float yy=y+(i*7+1)*S,xx=x+(i==1 ? 12 : 5)*S;
            d->AddLine({x,yy},{x+18*S,yy},ink,1.3f*S);
            d->AddCircleFilled({xx,yy},2.5f*S,ink);
        }
    } else if(index==5) {
        d->AddCircle({x+8*S,y+8*S},8*S,ink,20,1.4f*S);
        d->AddLine({x+8*S,y+3*S},{x+8*S,y+8*S},ink,1.5f*S);
        d->AddLine({x+8*S,y+8*S},{x+12*S,y+10*S},ink,1.5f*S);
    } else if(index==8) {
        d->AddCircle({x+9*S,y+9*S},8*S,ink,20,1.3f*S);
        d->AddCircleFilled({x+9*S,y+9*S},2*S,ink);
        d->AddLine({x+9*S,y+9*S},{x+17*S,y+2*S},ink,1.5f*S);
    } else if(index==9) {
        const ImVec2 points[]={{x+9*S,y},{x+11.5f*S,y+6.5f*S},{x+18*S,y+9*S},
            {x+11.5f*S,y+11.5f*S},{x+9*S,y+18*S},{x+6.5f*S,y+11.5f*S},
            {x,y+9*S},{x+6.5f*S,y+6.5f*S}};
        d->AddPolyline(points,8,ink,1.3f*S,ImDrawFlags_Closed);
    } else if(index==11) {
        d->AddLine({x+9*S,y+2*S},{x+9*S,y+17*S},ink,1.5f*S);
        d->AddLine({x+9*S,y+2*S},{x+3*S,y+8*S},ink,1.5f*S);
        d->AddLine({x+9*S,y+2*S},{x+15*S,y+8*S},ink,1.5f*S);
        d->AddLine({x+3*S,y+14*S},{x+3*S,y+17*S},ink,1.5f*S);
        d->AddLine({x+15*S,y+14*S},{x+15*S,y+17*S},ink,1.5f*S);
    } else if(index==7) {
        d->AddRect({x+2*S,y},{x+17*S,y+20*S},ink,2*S,0,1.4f*S);
        d->AddLine({x+5*S,y+6*S},{x+14*S,y+6*S},ink,1.3f*S);
        for(int i=0;i<6;++i) d->AddCircleFilled({x+(6+(i%2)*7)*S,y+(11+(i/2)*3)*S},S,ink);
    } else {
        d->AddRect({x+1*S,y+4*S},{x+17*S,y+17*S},ink,0,0,1.4f*S);
        d->AddLine({x+1*S,y+4*S},{x+8*S,y},ink,1.4f*S);
        d->AddLine({x+8*S,y},{x+17*S,y+4*S},ink,1.4f*S);
        d->AddLine({x+9*S,y+8*S},{x+9*S,y+15*S},ink,1.4f*S);
    }
}
}
void style() {
    auto& s=ImGui::GetStyle();
    s=ImGuiStyle{};
    s.WindowRounding=2; s.ChildRounding=0; s.FrameRounding=2; s.PopupRounding=2;
    s.WindowBorderSize=0; s.FrameBorderSize=0; s.PopupBorderSize=1;
    s.WindowPadding={16,16}; s.FramePadding={9,4}; s.ItemSpacing={8,3}; s.CellPadding={10,3};
    s.ScrollbarSize=6; s.GrabMinSize=12; s.GrabRounding=2;
    s.Colors[ImGuiCol_Text]={.90f,.95f,.93f,1};
    s.Colors[ImGuiCol_TextDisabled]={.40f,.52f,.47f,1};
    s.Colors[ImGuiCol_WindowBg]={35.f/255,38.f/255,43.f/255,1};
    s.Colors[ImGuiCol_ChildBg]={0,0,0,0};
    s.Colors[ImGuiCol_PopupBg]={30.f/255,33.f/255,38.f/255,.99f};
    s.Colors[ImGuiCol_Border]={58.f/255,64.f/255,71.f/255,1};
    s.Colors[ImGuiCol_FrameBg]={46.f/255,51.f/255,57.f/255,1};
    s.Colors[ImGuiCol_FrameBgHovered]={.15f,.24f,.20f,1};
    s.Colors[ImGuiCol_FrameBgActive]={.18f,.30f,.24f,1};
    s.Colors[ImGuiCol_CheckboxSelectedBg]={.13f,.25f,.20f,1};
    s.Colors[ImGuiCol_Button]={52.f/255,57.f/255,64.f/255,1};
    s.Colors[ImGuiCol_ButtonHovered]={.18f,.31f,.25f,1};
    s.Colors[ImGuiCol_ButtonActive]={.24f,.40f,.32f,1};
    s.Colors[ImGuiCol_Header]={48.f/255,53.f/255,59.f/255,1};
    s.Colors[ImGuiCol_HeaderHovered]={.20f,.36f,.29f,1};
    s.Colors[ImGuiCol_HeaderActive]={.25f,.44f,.34f,1};
    s.Colors[ImGuiCol_CheckMark]={.65f,.93f,.82f,1};
    s.Colors[ImGuiCol_SliderGrab]={.55f,.82f,.70f,1};
    s.Colors[ImGuiCol_SliderGrabActive]={.72f,1,.87f,1};
    s.Colors[ImGuiCol_PlotHistogram]={.55f,.84f,.71f,1};
    s.Colors[ImGuiCol_ScrollbarBg]={0,0,0,0};
    s.Colors[ImGuiCol_ScrollbarGrab]={.19f,.31f,.25f,1};
    s.Colors[ImGuiCol_NavCursor]={.65f,.93f,.82f,1};
    s.Colors[ImGuiCol_ResizeGrip]={.65f,.93f,.82f,.12f};
    s.Colors[ImGuiCol_ResizeGripHovered]={.65f,.93f,.82f,.35f};
    s.Colors[ImGuiCol_ResizeGripActive]={.65f,.93f,.82f,.65f};
    s.Colors[ImGuiCol_TextSelectedBg]={.40f,.75f,.60f,.25f};
    s.Colors[ImGuiCol_TableHeaderBg]={37.f/255,42.f/255,48.f/255,1};
    s.Colors[ImGuiCol_TableBorderLight]={53.f/255,59.f/255,66.f/255,1};
    s.Colors[ImGuiCol_ModalWindowDimBg]={0,.02f,.01f,.55f};
}
void drawUi(Settings& s, UiState& u, float dt) {
    u.appearance.previewRequested=false;
    if(!u.menu || u.page!=13)u.appearance.previewWasOpen=false;
    const auto display=ImGui::GetIO().DisplaySize;
    if(display.x<64 || display.y<64) return;
    const auto& gift=u.onlineGiftOutline;
    if(s.onlineGiftNotifications && gift.max.x>gift.min.x && gift.max.y>gift.min.y &&
       gift.min.x>=0 && gift.min.y>=0 && gift.max.x<=display.x && gift.max.y<=display.y) {
        const ImVec2 low{gift.min.x-2,gift.min.y-2},high{gift.max.x+2,gift.max.y+2};
        auto* draw=ImGui::GetForegroundDrawList();
        draw->AddRect(low,high,IM_COL32(9,24,17,230),5.f,4.f);
        draw->AddRect(low,high,Mint,5.f,2.f);
    }
    auto fit=layout(display.x,display.y,s.scale);
    S=fit.scale;
    style(); ImGui::GetStyle().ScaleAllSizes(S);
    ImGui::PushFont(nullptr,18*S);
    drawTouchNotices(s,u.touchNotices,display);
    u.interactive=u.placement.active() || ImGui::GetIO().KeyAlt;
    u.stackTolerance=12*S/display.x;
    u.farmDetailsFade=approach(u.farmDetailsFade,u.farmDetails ? 1.f : 0.f,dt,s.animations);
    const bool arranging=u.placement.active();
    u.autoLayout=autoLeftLayout(display.x,display.y,S,{(29+DamageBodyHeight*u.damageExpand)*S,(29+(ExperienceBodyHeight+48*u.farmDetailsFade)*u.experienceExpand)*S,28*S},
        {arranging || (s.damage.visible && s.damage.opacity>0),arranging || (s.experience.visible && s.experience.opacity>0),
         arranging || (s.timer.visible && s.timer.opacity>0 && (u.farm.phase()!=FarmPhase::Idle || u.farm.seconds()>0))},u.hud);
    if(s.autoLeft && !u.placement.active()) {
        u.effectiveTimer=u.autoLayout.positions[2]; u.effectiveTimer.x+=timerChipWidth(s,u)/(2*display.x);
    }
    if(s.autoLeft && !u.placement.active()) u.effectiveLeft={u.autoLayout.positions[0],u.autoLayout.positions[1]};
    for(auto& gain:u.gains) gain.age+=dt;
    overlay(s,u,s.damage,true,dt);
    u.damageReduction=u.overlays[0].max.y>u.overlays[0].min.y ? std::max(0.f,(29+DamageBodyHeight)*S-(u.overlays[0].max.y-u.overlays[0].min.y))/display.y : 0;
    overlay(s,u,s.experience,false,dt);
    lootOverlay(s,u,dt);
    timerOverlay(s,u);
    bossOverlay(s,u,dt);
    leashOverlay(s,u);
    overlayControls(s,u,s.bosses,4);
    overlayControls(s,u,s.damage,0);
    overlayControls(s,u,s.experience,1);
    overlayControls(s,u,s.experience,1,true);
    overlayControls(s,u,s.loot,2);
    u.menuFade=approach(u.menuFade,u.menu && !u.placement.active() ? 1.f : 0.f,dt,s.animations);
    if(u.placement.active()) {
        ImGui::SetNextWindowPos({display.x*.5f,72*std::max(1.f,S)},ImGuiCond_Always,{.5f,0});
        ImGui::SetNextWindowSize({std::min(530*S,display.x-16),0});
        ImGui::SetNextWindowBgAlpha(.94f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{12*S,10*S});
        ImGui::PushFont(nullptr,16*S);
        ImGui::Begin("###arrange",nullptr,ImGuiWindowFlags_AlwaysAutoResize|ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoMove);
        ImGui::TextWrapped("%s",T(s,Text::PlacementHint));
        ImGui::Spacing();
        const float room=ImGui::GetContentRegionAvail().x,gap=ImGui::GetStyle().ItemSpacing.x;
        const float required=std::max({ImGui::CalcTextSize(T(s,Text::SavePositions)).x,
            ImGui::CalcTextSize(T(s,Text::Cancel)).x,ImGui::CalcTextSize(T(s,Text::ResetPositions)).x})+2*ImGui::GetStyle().FramePadding.x;
        const bool oneRow=room>=required*3+gap*2;
        const float actionWidth=oneRow ? (room-gap*2)/3 : (room-gap)/2;
        if(button("save-positions",T(s,Text::SavePositions),{actionWidth,28*S},true)) {
            u.placement.apply(s,u.damageReduction,u.stackTolerance); u.saveSettingsNow=true; u.menu=true;
        }
        ImGui::SameLine();
        if(button("cancel-positions",T(s,Text::Cancel),{actionWidth,28*S})) { u.placement.cancel(); u.menu=true; }
        if(oneRow) ImGui::SameLine();
        if(button("reset-positions",T(s,Text::ResetPositions),{oneRow ? actionWidth : room,28*S})) resetPlacement(s,u);
        hint(T(s,Text::PlacementResetHint));
        ImGui::End();
        ImGui::PopFont(); ImGui::PopStyleVar();
    }
    if(u.menuFade>.005f && !u.placement.active()) {
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha,u.menuFade);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{0,0});
        if(u.menuSize.x==0) u.menuSize={std::min(840*S,fit.width),std::min(520*S,fit.height)};
        u.menuSize.x=std::min(u.menuSize.x,display.x-20);
        u.menuSize.y=std::min(u.menuSize.y,display.y-20);
        const bool opened=u.menu && !u.placement.active();
        if(opened && !u.menuWasOpen) u.menuPosition={(display.x-u.menuSize.x)*.5f,(display.y-u.menuSize.y)*.5f};
        u.menuPosition={keepOnScreen(u.menuPosition.x,u.menuSize.x,display.x,10),keepOnScreen(u.menuPosition.y,u.menuSize.y,display.y,10)};
        ImGui::SetNextWindowSize(u.menuSize);
        ImGui::SetNextWindowPos(u.menuPosition);
        ImGui::SetNextWindowSizeConstraints({std::min(620*S,display.x-20),std::min(470*S,display.y-20)},
                                          {std::max(1.f,display.x-u.menuPosition.x-10),std::max(1.f,display.y-u.menuPosition.y-10)});
        ImGuiWindowFlags flags=ImGuiWindowFlags_NoTitleBar|ImGuiWindowFlags_NoSavedSettings|
            ImGuiWindowFlags_NoScrollbar|ImGuiWindowFlags_NoScrollWithMouse|ImGuiWindowFlags_NoMove;
        if(!u.menu || u.placement.active()) flags|=ImGuiWindowFlags_NoInputs;
        ImGui::Begin("###ftools-menu",nullptr,flags);
        ImGui::BringWindowToDisplayFront(ImGui::GetCurrentWindow());
        auto p=ImGui::GetWindowPos(), size=ImGui::GetWindowSize();
        u.menuSize=size;
        bool narrow=size.x/S<720;
        float nav=narrow ? 46*S : 132*S;
        auto* d=ImGui::GetWindowDrawList();
        d->AddRectFilled(p,{p.x+nav,p.y+size.y},color(IM_COL32(28,31,35,255)),2*S,ImDrawFlags_RoundCornersLeft);
        d->AddLine({p.x+nav,p.y+16*S},{p.x+nav,p.y+size.y-16*S},color(Border,.55f));
        if(u.logo) {
            // The compact sidebar uses the emblem from the same horizontal artwork.
            const float width=(narrow ? 36.f : 116.f)*S;
            const float height=(narrow ? 36.f*500/544 : 116.f*500/1600)*S;
            ImVec2 origin{p.x+(nav-width)*.5f,p.y+16*S};
            d->AddImage(u.logo,origin,{origin.x+width,origin.y+height},{0,0},{narrow ? .34f : 1.f,1},color(IM_COL32_WHITE));
        } else if(narrow) text(d,{p.x+16*S,p.y+20*S},"F",21,Mint);
        else {
            text(d,{p.x+17*S,p.y+20*S},"FTools",23,Mint);
        }
        struct MenuLink { int page; Text label; };
        constexpr MenuLink links[]={{0,Text::FarmShort},{12,Text::TradeNav},{9,Text::Touches},{11,Text::Awakenings},{8,Text::Leash},
            {13,Text::AppearanceNav},{3,Text::Overlays},{7,Text::Calculator},{4,Text::Settings}};
        constexpr auto pageCount=static_cast<int>(std::size(links));
        if(std::ranges::none_of(links,[&](MenuLink link) { return link.page==u.page; })) u.page=0;
        const float navStep=std::min(36*S,(size.y-125*S)/pageCount);
        const float navHeight=std::min(30*S,navStep-3*S);
        Text pageTitle=links[0].label;
        for(int position=0;position<pageCount;++position) {
            const auto [i,label]=links[position];
            ImVec2 q{p.x+8*S,p.y+69*S+position*navStep};
            ImGui::SetCursorScreenPos(q);
            ImGui::PushID(i);
            bool selected=u.page==i;
            bool clicked=ImGui::InvisibleButton("nav",{nav-16*S,navHeight});
            bool hovered=ImGui::IsItemHovered();
            auto id=ImGui::GetID("hover");
            auto* storage=ImGui::GetStateStorage();
            float glow=approach(storage->GetFloat(id,0),hovered ? 1.f : 0.f,dt,s.animations);
            storage->SetFloat(id,glow);
            if(glow>.01f) d->AddRectFilled(q,{q.x+nav-16*S,q.y+navHeight},color(Mint,glow*.04f));
            if(selected) d->AddRectFilled({p.x,q.y+7*S},{p.x+2*S,q.y+23*S},color(Mint));
            const ImU32 navInk=selected ? Mint:Muted;
            if(narrow && i==13) {
                const auto* compact=T(s,Text::AppearanceNavShort);
                const auto extent=ImGui::GetFont()->CalcTextSizeA(10*S,10000,0,compact);
                text(d,{q.x+(nav-16*S-extent.x)*.5f,q.y+(navHeight-extent.y)*.5f},compact,10,navInk);
            } else if(narrow) icon(d,{q.x+(i==12 ? 8:6)*S,q.y+(i==12 ? (navHeight/S-14)*.5f:6)*S},i,color(navInk));
            else {
                const int firstVertex=d->VtxBuffer.Size;
                text(d,{q.x+10*S,q.y+5*S},T(s,label),16,navInk);
                if(i==12) {
                    const auto extent=ImGui::GetFont()->CalcTextSizeA(16*S,10000,0,T(s,label));
                    float top=q.y+5*S,bottom=top+16*S;
                    if(d->VtxBuffer.Size>firstVertex) {
                        top=bottom=d->VtxBuffer[firstVertex].pos.y;
                        for(int v=firstVertex;v<d->VtxBuffer.Size;++v) {
                            top=std::min(top,d->VtxBuffer[v].pos.y);bottom=std::max(bottom,d->VtxBuffer[v].pos.y);
                        }
                    }
                    icon(d,{q.x+10*S+extent.x+5*S,(top+bottom)*.5f-7*S},i,color(navInk));
                }
            }
            if(narrow) hint(T(s,label));
            if(clicked) u.page=i;
            if(u.page==i) pageTitle=i==12 ? Text::TradeSearch:i==13 ? Text::AppearanceTab:label;
            ImGui::PopID();
        }
        const char* versionLabel=T(s,Text::VersionLabel);
        const float versionLabelSize=narrow ? 10.f : 11.f;
        const auto versionLabelWidth=ImGui::GetFont()->CalcTextSizeA(versionLabelSize*S,10000,0,versionLabel).x;
        if(narrow) {
            text(d,{p.x+(nav-versionLabelWidth)*.5f,p.y+size.y-43*S},versionLabel,versionLabelSize,Muted);
            text(d,{p.x+16*S,p.y+size.y-28*S},Version.data(),12,White);
        } else {
            text(d,{p.x+16*S,p.y+size.y-27*S},versionLabel,versionLabelSize,Muted);
            text(d,{p.x+16*S+versionLabelWidth+4*S,p.y+size.y-28*S},Version.data(),12,White);
        }
        ImGui::SetCursorPos({8*S,size.y-48*S});
        const float updateWidth=narrow ? nav-16*S : versionLabelWidth+24*S;
        if(ImGui::InvisibleButton("open-updates-footer",{updateWidth,40*S})) u.openUpdates=true;
        hint(T(s,Text::OpenUpdates));
        if(u.update.state==UpdateState::Available)
            d->AddCircleFilled({p.x+nav-9*S,p.y+size.y-23*S},2.5f*S,color(Mint));
        const char* credit=T(s,Text::AuthorCredit);
        const auto creditWidth=ImGui::GetFont()->CalcTextSizeA(12*S,10000,0,credit).x;
        const float creditLeft=narrow ? nav+20*S : nav-16*S-creditWidth;
        const auto nameOffset=std::string_view(credit).rfind(' ');
        const char* nickname=nameOffset==std::string_view::npos ? credit : credit+nameOffset+1;
        const auto prefixWidth=ImGui::GetFont()->CalcTextSizeA(12*S,10000,0,credit,nickname).x;
        const ImVec2 creditPos{p.x+creditLeft,p.y+size.y-28*S};
        d->AddText(ImGui::GetFont(),12*S,creditPos,color(Muted),credit,nickname);
        text(d,{creditPos.x+prefixWidth,creditPos.y},nickname,12,IM_COL32(196,222,209,255));
        float left=nav+20*S;
        ImGui::SetCursorPos({left,10*S});
        ImGui::InvisibleButton("move-menu",{size.x-left-55*S,37*S});
        if(ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0)) u.restoreMenuSize=true;
        hint(T(s,Text::MoveWindowHint));
        if(ImGui::IsItemActive() && ImGui::IsMouseDragging(0)) {
            const auto delta=ImGui::GetIO().MouseDelta;
            u.menuPosition={keepOnScreen(p.x+delta.x,size.x,display.x,10),keepOnScreen(p.y+delta.y,size.y,display.y,10)};
        }
        text(d,{p.x+left,p.y+20*S},T(s,pageTitle),21);
        ImGui::SetCursorPos({size.x-44*S,15*S});
        if(ImGui::InvisibleButton("close",{28*S,28*S})) u.menu=false;
        hint(T(s,Text::Close));
        float cx=p.x+size.x-30*S,cy=p.y+29*S;
        d->AddLine({cx-4*S,cy-4*S},{cx+4*S,cy+4*S},color(Muted),1.6f*S);
        d->AddLine({cx+4*S,cy-4*S},{cx-4*S,cy+4*S},color(Muted),1.6f*S);
        const float contentWidth=size.x-left-22*S;
        ImGui::SetCursorPos({left,56*S});
        float header=56.f;
        Text jump=Text::Count;
        if(u.page==0) {
            const auto timer=duration(u.farm.seconds());
            const auto timerWidth=ImGui::GetFont()->CalcTextSizeA(18*S,10000,0,timer.c_str()).x;
            ImGui::PushFont(nullptr,16*S);
            sessionControls(s,u,true,timerWidth+34*S);
            ImGui::PopFont();
            text(d,{p.x+size.x-22*S-timerWidth,p.y+61*S},timer.c_str(),18);
            ImGui::SetCursorPosX(left);
            jump=farmNavigation(s,std::max(1.f,contentWidth),contentWidth<250*S);
            header=ImGui::GetCursorPosY()/S+3;
        }
        if(u.page==4) {
            settingsNavigation(s,u,contentWidth);
            header=ImGui::GetCursorPosY()/S;
        }
        d->AddLine({p.x+left,p.y+header*S},{p.x+size.x-22*S,p.y+header*S},color(Border,.7f));
        ImGui::SetCursorPos({left,(header+10)*S});
        ImGui::PushID(u.page);
        ImGui::BeginChild("content",{contentWidth,std::max(1.f,size.y-(header+46)*S)},ImGuiChildFlags_None);
        if(u.page==4 && u.settingsTabChanged) {ImGui::SetScrollY(0);u.settingsTabChanged=false;}
        switch(u.page) {
        case 0: farmPage(s,u,jump); break;
        case 3: overlayPage(s,u); break;
        case 4: settingsPage(s,u); break;
        case 7: calculatorPage(s,u); break;
        case 8: leashPage(s,u); break;
        case 9: touchPage(s,u); break;
        case 11: awakeningPage(s,u); break;
        case 12: tradePage(s,u); break;
        case 13: appearancePage(s,u); break;
        }
        ImGui::EndChild();
        ImGui::PopID();
        const bool error=u.saveError || u.historyError || u.checkpointError;
        Text status=Text::Count;
        if(u.historyError) status=Text::HistoryErrorShort;
        else if(u.checkpointError) status=Text::CheckpointError;
        else if(u.saveError) status=Text::SavedError;
        else if(u.sourceState==SourceState::Waiting) status=Text::WaitingCharacter;
        else if(u.sourceState==SourceState::Unsupported) status=Text::UnsupportedClient;
        else if(u.sourceState==SourceState::Error) status=Text::ReadError;
        else if(u.feedError) status=Text::FeedError;
        else if(s.autoLeft && u.autoLayout.limited) status=Text::AutoFitHint;
        const float statusLeft=std::max(left,creditLeft+creditWidth+16*S);
        if(status!=Text::Count) text(d,{p.x+statusLeft,p.y+size.y-24*S},T(s,status),12,error ? IM_COL32(242,174,149,255) : Muted);
        if(error) {
            ImGui::SetCursorPos({size.x-117*S,size.y-38*S});
            if(button("retry",T(s,Text::Retry),{95*S,30*S})) {
                if(u.historyError) u.retryHistory=true;
                if(u.checkpointError) u.retryCheckpoint=true;
                if(u.saveError) u.changed=true;
            }
        }
        ImGui::End();
        ImGui::PopStyleVar(2);
    }
    updateDialog(s,u);
    // Popups remain above the explicitly ordered menu and overlay controls.
    for(const auto& popup:ImGui::GetCurrentContext()->OpenPopupStack)
        if(popup.Window && popup.Window->Active) ImGui::BringWindowToDisplayFront(popup.Window);
    if(u.restoreMenuSize) {
        u.menuSize={std::min(840*S,fit.width),std::min(520*S,fit.height)};
        u.menuPosition={(display.x-u.menuSize.x)*.5f,(display.y-u.menuSize.y)*.5f};
        u.restoreMenuSize=false;
    }
    u.menuWasOpen=u.menu && !u.placement.active();
    u.calculatorWasOpen=u.menuWasOpen && u.page==7;
    ImGui::PopFont();
}
void addGain(UiState& state,bool coins,double amount) {
    if(amount<=0) return;
    for(size_t i=state.gains.size()-1;i>0;--i) state.gains[i]=state.gains[i-1];
    state.gains[0]={coins,amount,0};
}
void drawCursor(float scale) {
    auto mouse=ImGui::GetIO().MousePos;
    if(!ImGui::IsMousePosValid()) return;
    // Same four-point pointer silhouette requested by the owner; independent mint styling.
    ImVec2 p[4]={{0,0},{19,8},{11,11},{8,18}};
    for(auto& point:p) { point.x=std::floor(mouse.x)+point.x*scale; point.y=std::floor(mouse.y)+point.y*scale; }
    auto* d=ImGui::GetForegroundDrawList();
    ImVec2 shadow[4];
    for(int i=0;i<4;++i) shadow[i]={p[i].x+1.5f*scale,p[i].y+2*scale};
    d->AddConcavePolyFilled(shadow,4,IM_COL32(0,8,5,120));
    d->AddConcavePolyFilled(p,4,IM_COL32(201,255,233,255));
    d->AddPolyline(p,4,IM_COL32(67,145,117,255),ImDrawFlags_Closed,1.2f*scale);
}
}
