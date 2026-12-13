// Included in ui.cpp's UI implementation namespace.
struct SettingsHintRequest {const char* text=nullptr;ImRect item;};
SettingsHintRequest settingsHintRequest;
void settingsHint(const char* label) {
    if(ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))settingsHintRequest={label,{ImGui::GetItemRectMin(),ImGui::GetItemRectMax()}};
}
void settingsHintExtend(const char* label) {
    if(settingsHintRequest.text==label)settingsHintRequest.item.Max.y=std::max(settingsHintRequest.item.Max.y,ImGui::GetCurrentWindow()->DC.CursorMaxPos.y);
}
void settingsHelp() {
    if(!settingsHintRequest.text || ImGui::IsPopupOpen("",ImGuiPopupFlags_AnyPopupId|ImGuiPopupFlags_AnyPopupLevel))return;
    auto* content=ImGui::GetCurrentWindow();
    const auto display=ImGui::GetIO().DisplaySize;
    const float padding=7*S,gap=8*S,left=content->InnerRect.Min.x+8*S;
    const float controlsLeft=content->InnerRect.Max.x-226*S;
    const float limit=std::min({320*S,display.x-2*padding,std::max(120*S,controlsLeft-left-8*S)});
    ImGui::PushFont(nullptr,16*S);
    const float width=std::min(limit,ImGui::CalcTextSize(settingsHintRequest.text).x+2*padding);
    const float height=ImGui::CalcTextSize(settingsHintRequest.text,nullptr,false,std::max(1.f,width-2*padding)).y+2*padding;
    ImVec2 position{std::clamp(ImGui::GetIO().MousePos.x+12*S,left,std::max(left,controlsLeft-gap-width)),settingsHintRequest.item.Max.y+gap};
    if(position.y+height>display.y-padding)position.y=settingsHintRequest.item.Min.y-gap-height;
    position.y=std::clamp(position.y,padding,std::max(padding,display.y-padding-height));
    position.x=std::clamp(position.x,padding,std::max(padding,display.x-padding-width));
    ImGui::SetNextWindowPos(position);ImGui::SetNextWindowSize({width,0});
    ImGui::SetNextWindowBgAlpha(.99f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{padding,padding});
    ImGui::BeginTooltip();ImGui::PushTextWrapPos(width-padding);
    ImGui::TextUnformatted(settingsHintRequest.text);
    ImGui::PopTextWrapPos();ImGui::EndTooltip();ImGui::PopStyleVar();ImGui::PopFont();
}
void settingsHeading(const Settings& s,Text label,bool first=false) {
    if(!first) ImGui::Dummy({0,8*S});
    ImGui::SetCursorPosX(ImGui::GetCursorPosX()+8*S);
    ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(Muted),"%s",T(s,label));
    ImGui::Dummy({0,3*S});
}
void settingsStatus(const Settings& s,Text label,bool active=false) {
    ImGui::SetCursorPosX(ImGui::GetCursorPosX()+8*S);
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX()+ImGui::GetContentRegionAvail().x-8*S);
    ImGui::TextColored(active ? ImGui::ColorConvertU32ToFloat4(Mint):ImVec4{.95f,.7f,.35f,1},"%s",T(s,label));
    ImGui::PopTextWrapPos();
}
bool settingsToggle(const Settings& s,const char* id,Text label,bool& value,Text tooltip) {
    const auto p=ImGui::GetCursorScreenPos();
    const float width=ImGui::GetContentRegionAvail().x,check=18*S,padding=8*S;
    const float labelWidth=std::max(1.f,width-check-3*padding);
    const auto labelSize=ImGui::CalcTextSize(T(s,label),nullptr,false,labelWidth);
    const float height=std::max(34*S,labelSize.y+12*S);
    auto* draw=ImGui::GetWindowDrawList();
    ImGui::PushID(id);
    ImGui::PushStyleColor(ImGuiCol_HeaderHovered,{.45f,.78f,.62f,.12f});
    ImGui::PushStyleColor(ImGuiCol_HeaderActive,{.45f,.78f,.62f,.20f});
    const bool changed=ImGui::Selectable("###toggle",false,ImGuiSelectableFlags_NoPadWithHalfSpacing,{width,height});
    ImGui::PopStyleColor(2);
    if(changed)value=!value;
    settingsHint(T(s,tooltip));
    draw->AddText(ImGui::GetFont(),ImGui::GetFontSize(),{p.x+padding,p.y+(height-labelSize.y)*.5f},ImGui::GetColorU32(ImGuiCol_Text),T(s,label),nullptr,labelWidth);
    const ImVec2 low{p.x+width-check-padding,p.y+(height-check)*.5f};
    ImGui::RenderFrame(low,{low.x+check,low.y+check},value ? color(Mint,.85f):ImGui::GetColorU32(ImGuiCol_FrameBg),false,2*S);
    if(value)ImGui::RenderCheckMark(draw,{low.x+3*S,low.y+3*S},color(IM_COL32(25,46,36,255)),check-6*S);
    ImGui::PopID();
    ImGui::SetCursorScreenPos(p);ImGui::Dummy({width,height});
    return changed;
}
// Position a field in a shared right column; wrap the label above it when needed.
void settingsField(const Settings& s,Text label,float requested=218) {
    const auto p=ImGui::GetCursorScreenPos();
    const float width=ImGui::GetContentRegionAvail().x-16*S;
    const float left=p.x+8*S;
    const float field=std::min(requested*S,width);
    if(ImGui::CalcTextSize(T(s,label)).x+field+18*S>width) {
        ImGui::SetCursorScreenPos({left,p.y});
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX()+width);ImGui::TextUnformatted(T(s,label));ImGui::PopTextWrapPos();
        ImGui::SetCursorScreenPos({left+std::max(0.f,width-field),ImGui::GetCursorScreenPos().y});
    } else {
        ImGui::SetCursorScreenPos({left,p.y+ImGui::GetStyle().FramePadding.y});ImGui::TextUnformatted(T(s,label));
        ImGui::SetCursorScreenPos({left+width-field,p.y});
    }
    ImGui::SetNextItemWidth(field);
}
void settingsFieldEnd() {ImGui::Dummy({0,6*S});}
// Retain native combo input, selection and popup identity; animate only its view.
bool settingsCombo(const Settings& s,const char* id,const char* preview,int items) {
    auto* parent=ImGui::GetCurrentWindow();
    const auto combo=parent->GetID(id),popup=ImHashStr("##ComboPopup",0,combo);
    const auto motionKey=ImHashStr("settings-combo-motion",0,combo);
    const auto frameKey=ImHashStr("settings-combo-frame",0,combo);
    auto* storage=&parent->StateStorage;
    const int frame=ImGui::GetFrameCount();
    float motion=storage->GetInt(frameKey,-2)==frame-1 ? storage->GetFloat(motionKey,0):0;
    const bool wasOpen=ImGui::IsPopupOpen(popup,ImGuiPopupFlags_None);
    motion=approach(motion,wasOpen ? 1.f:0.f,ImGui::GetIO().DeltaTime,s.animations);
    if(wasOpen && (ImGui::IsKeyPressed(ImGuiKey_UpArrow) || ImGui::IsKeyPressed(ImGuiKey_DownArrow) ||
        ImGui::IsKeyPressed(ImGuiKey_Home) || ImGui::IsKeyPressed(ImGuiKey_End)))motion=1;
    if(motion>.995f)motion=1;
    if(motion<.005f)motion=0;
    const auto position=ImGui::GetCursorScreenPos();
    const ImVec2 size{ImGui::CalcItemWidth(),ImGui::GetFrameHeight()};
    // Auto-fit owns the final size; allow its borders and pixel rounding too.
    const float fullHeight=items*(ImGui::GetTextLineHeight()+4*S)+16*S;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{8*S,6*S});
    ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize,0);
    ImGui::SetNextWindowSizeConstraints({0,0},{FLT_MAX,fullHeight*(s.animations ? std::max(.12f,motion):1.f)});
    ImGui::SetNextWindowBgAlpha(ImGui::GetStyle().Colors[ImGuiCol_PopupBg].w*(s.animations ? std::max(.35f,motion):1.f));
    const bool open=ImGui::BeginCombo(id,nullptr,ImGuiComboFlags_NoArrowButton);
    ImGui::PopStyleVar(2);
    if(open && !wasOpen)motion=approach(0,1,ImGui::GetIO().DeltaTime,s.animations);
    storage->SetFloat(motionKey,motion);storage->SetInt(frameKey,frame);
    const ImVec4 clip{position.x+8*S,position.y,position.x+size.x-30*S,position.y+size.y};
    parent->DrawList->AddText(ImGui::GetFont(),ImGui::GetFontSize(),{position.x+8*S,position.y+5*S},ImGui::GetColorU32(ImGuiCol_Text),preview,nullptr,0,&clip);
    const ImVec2 center{position.x+size.x-16*S,position.y+size.y*.5f};
    const float angle=motion*IM_PI,c=std::cos(angle),sn=std::sin(angle);
    const auto point=[&](float x,float y){return ImVec2{center.x+(x*c-y*sn)*S,center.y+(x*sn+y*c)*S};};
    parent->DrawList->AddTriangleFilled(point(-4,-2),point(4,-2),point(0,3),color(open ? Mint:Muted));
    if(open) {
        ImGui::GetCurrentWindow()->StateStorage.SetFloat(ImHashStr("settings-combo-progress"),motion);
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,{8*S,4*S});
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha,ImGui::GetStyle().Alpha*(s.animations ? std::max(.35f,motion):1.f));
    }
    return open;
}
void settingsComboEnd() {
    const float motion=ImGui::GetCurrentWindow()->StateStorage.GetFloat(ImHashStr("settings-combo-progress"),1);
    if(motion<1)ImGui::SetScrollY(0);
    ImGui::PopStyleVar(2);ImGui::EndCombo();
}
void settingsNavigation(const Settings& s,UiState& u,float width) {
    constexpr std::array labels{Text::Interface,Text::SettingsGame,Text::SettingsChat,Text::Updates};
    u.settingsTab=std::clamp(u.settingsTab,0,3);
    ImGui::PushFont(nullptr,18*S);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,{2*S,5*S});
    const auto origin=ImGui::GetCursorScreenPos();
    float x=origin.x,y=origin.y;
    for(int i=0;i<4;++i) {
        const auto label=T(s,labels[i]);const auto size=ImGui::CalcTextSize(label);
        if(x>origin.x && x+size.x>origin.x+width) {x=origin.x;y+=34*S;}
        ImGui::SetCursorScreenPos({x,y});
        ImGui::PushID("settings-tabs");ImGui::PushID(i);
        const auto stable=std::string(label)+"###tab";
        ImGui::PushStyleColor(ImGuiCol_Button,{0,0,0,0});
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered,{.20f,.32f,.26f,.25f});
        ImGui::PushStyleColor(ImGuiCol_Text,ImGui::ColorConvertU32ToFloat4(u.settingsTab==i ? Mint:Muted));
        if(ImGui::Button(stable.c_str(),{size.x+4*S,30*S}) && u.settingsTab!=i) {u.settingsTab=i;u.settingsTabChanged=true;}
        ImGui::PopStyleColor(3);
        if(u.settingsTab==i)ImGui::GetWindowDrawList()->AddLine({x,y+31*S},{x+size.x+4*S,y+31*S},color(Mint),2*S);
        ImGui::PopID();ImGui::PopID();
        x+=size.x+28*S;
    }
    ImGui::SetCursorScreenPos({origin.x,y+34*S});
    ImGui::PopStyleVar();
    ImGui::PopFont();
}
void settingsGame(Settings& s,UiState& u) {
    if(settingsToggle(s,"quick-cast",Text::QuickCast,s.quickCast,Text::QuickCastHint)) {u.changed=true;u.saveSettingsNow=true;}
    if(s.quickCast && u.quickCastUnavailable) {
        settingsStatus(s,Text::QuickCastUnavailable);
        settingsHintExtend(T(s,Text::QuickCastHint));
    }
    settingsHeading(s,Text::SettingsCamera);
    if(settingsToggle(s,"alternative-camera",Text::AlternativeCamera,s.alternativeCamera,Text::AlternativeCameraHint)) {u.changed=true;u.saveSettingsNow=true;}
    if(s.alternativeCamera) {
        settingsStatus(s,u.cameraStatus==CameraStatus::Active ? Text::AlternativeCameraActive:
        u.cameraStatus==CameraStatus::Initializing ? Text::AlternativeCameraInitializing:
        u.cameraStatus==CameraStatus::Unsupported ? Text::AlternativeCameraUnavailable:
        u.cameraStatus==CameraStatus::Error ? Text::AlternativeCameraError:Text::AlternativeCameraWaiting,u.cameraStatus==CameraStatus::Active);
        settingsHintExtend(T(s,Text::AlternativeCameraHint));
    }
    settingsHeading(s,Text::SettingsNotifications);
    u.changed|=settingsToggle(s,"hide-loot-notifications",Text::HideLootNotifications,s.hideLootNotifications,Text::HideLootNotificationsHint);
    u.changed|=settingsToggle(s,"online-gift-notifications",Text::OnlineGiftNotifications,s.onlineGiftNotifications,Text::OnlineGiftNotificationsHint);
    u.changed|=settingsToggle(s,"personal-item-frame",Text::PersonalItemFrame,s.personalItemFrame,Text::PersonalItemFrameHint);
    if(s.personalItemFrame && (u.personalItemFrameStatus==PersonalItemFrameStatus::Unsupported || u.personalItemFrameStatus==PersonalItemFrameStatus::Error)) {
        settingsStatus(s,Text::PersonalItemFrameUnavailable);
        settingsHintExtend(T(s,Text::PersonalItemFrameHint));
    }
    settingsHeading(s,Text::SettingsShops);
    u.changed|=settingsToggle(s,"mark-viewed-shops",Text::MarkViewedShops,s.markViewedShops,Text::MarkViewedShopsHint);
    ImGui::BeginDisabled(!s.markViewedShops);
    const float width=ImGui::GetContentRegionAvail().x;
    const float clearWidth=ImGui::CalcTextSize(T(s,Text::SettingsClearMarks)).x+20*S;
    const float minutesWidth=ImGui::CalcTextSize(T(s,Text::SettingsMinutes)).x;
    const float controls=76*S+minutesWidth+clearWidth+16*S;
    settingsField(s,Text::SettingsShopInterval,controls/S);
    ImGui::SetNextItemWidth(76*S);
    if(ImGui::InputInt("###shop-reset-minutes",&s.viewedShopResetMinutes,0,0)) {s.viewedShopResetMinutes=shopResetMinutes(s.viewedShopResetMinutes);u.changed=true;}
    settingsHint(T(s,Text::ShopResetIntervalHint));
    ImGui::SameLine(0,8*S);ImGui::TextUnformatted(T(s,Text::SettingsMinutes));
    ImGui::SameLine(0,8*S);
    if(button("reset-viewed-shops",T(s,Text::SettingsClearMarks),{std::min(clearWidth,width),26*S}))u.resetViewedShops=true;
    settingsHint(T(s,Text::ResetViewedShopsHint));
    ImGui::EndDisabled();
    settingsHintExtend(T(s,Text::MarkViewedShopsHint));
}
void settingsChat(Settings& s,UiState& u) {
    settingsHeading(s,Text::SettingsMessages,true);
    u.changed|=settingsToggle(s,"chat-timestamps",Text::ChatTimestamps,s.chatTimestamps,Text::ChatTimestampsHint);
    if(s.chatTimestamps && (u.chatTimestampStatus==ChatTimestampStatus::Unsupported || u.chatTimestampStatus==ChatTimestampStatus::Error))settingsStatus(s,Text::ChatTimestampsUnavailable);
    settingsHeading(s,Text::SettingsGuild);
    if(settingsToggle(s,"contrast-guild-chat",Text::ContrastGuildChat,s.contrastGuildChat,Text::ContrastGuildChatHint)) {u.changed=true;u.saveSettingsNow=true;}
    ImGui::BeginDisabled(!s.contrastGuildChat);
    constexpr std::array<Text,3> labels{Text::GuildChatMint,Text::GuildChatSky,Text::GuildChatGold};
    s.guildChatColor=guildChatPreset(s.guildChatColor);
    settingsField(s,Text::SettingsMessageColor);
    if(settingsCombo(s,"###guild-chat-color",T(s,labels[s.guildChatColor]),3)) {
        for(int i=0;i<3;++i) {
            ImGui::PushID(i);
            const auto label=std::string(T(s,labels[i]))+"###preset";
            if(ImGui::Selectable(label.c_str(),s.guildChatColor==i)) {s.guildChatColor=i;u.changed=true;u.saveSettingsNow=true;}
            if(s.guildChatColor==i)ImGui::SetItemDefaultFocus();
            ImGui::PopID();
        }
        settingsComboEnd();
    }
    settingsFieldEnd();
    const auto ink=GuildChatColors[s.guildChatColor];
    ImGui::SetCursorPosX(ImGui::GetCursorPosX()+8*S);
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX()+ImGui::GetContentRegionAvail().x-8*S);
    ImGui::TextColored({float((ink>>16)&255)/255,float((ink>>8)&255)/255,float(ink&255)/255,1},"%s",T(s,Text::GuildChatSample));
    ImGui::PopTextWrapPos();ImGui::EndDisabled();
    if(s.contrastGuildChat && u.guildChatStatus!=ChatTimestampStatus::Active && u.guildChatStatus!=ChatTimestampStatus::Off)
        settingsStatus(s,u.guildChatStatus==ChatTimestampStatus::Unsupported ? Text::GuildChatUnavailable:
            u.guildChatStatus==ChatTimestampStatus::Error ? Text::GuildChatError:Text::GuildChatWaiting);
    settingsHintExtend(T(s,Text::ContrastGuildChatHint));
}
void settingsUpdates(Settings& s,UiState& u) {
    settingsHeading(s,Text::InstalledVersion,true);
    ImGui::SetCursorPosX(ImGui::GetCursorPosX()+8*S);
    ImGui::TextUnformatted(Version.data());ImGui::Dummy({0,12*S});
    ImGui::SetCursorPosX(ImGui::GetCursorPosX()+8*S);
    if(button("open-updates",T(s,Text::OpenUpdates),{std::min(218*S,ImGui::GetContentRegionAvail().x-8*S),30*S}))u.openUpdates=true;
    settingsHint(T(s,Text::UpdateCheckOnlyHint));
    ImGui::Dummy({0,12*S});
    u.changed|=settingsToggle(s,"automatic-updates",Text::AutomaticUpdates,s.automaticUpdates,Text::AutomaticUpdatesHint);
}
