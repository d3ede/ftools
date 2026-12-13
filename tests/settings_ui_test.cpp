#include "ui.hpp"
#include <imgui_internal.h>
#include <cassert>
#include <iostream>
#include <string>
using namespace ftools;
int main(int argc,char** argv) {
    assert(argc==2);
    for(auto language:{Language::English,Language::Russian})for(auto size:{ImVec2{840,520},ImVec2{620,470}}) {
        ImGui::CreateContext();auto& io=ImGui::GetIO();
        io.DisplaySize={1280,800};io.DeltaTime=1.f/60;io.IniFilename=io.LogFilename=nullptr;
        io.BackendFlags|=ImGuiBackendFlags_RendererHasTextures;
        io.ConfigFlags|=ImGuiConfigFlags_NavEnableKeyboard;
        assert(io.Fonts->AddFontFromFileTTF(argv[1],16));
        Settings s;s.language=language;s.animations=false;
        s.alternativeCamera=s.personalItemFrame=s.markViewedShops=s.chatTimestamps=s.contrastGuildChat=true;
        UiState u;u.menu=true;u.preview=true;u.page=4;u.menuSize=size;
        u.cameraStatus=CameraStatus::Active;u.guildChatStatus=ChatTimestampStatus::Active;
        auto frame=[&]{ImGui::NewFrame();drawUi(s,u,io.DeltaTime);ImGui::Render();
            for(auto* texture:ImGui::GetPlatformIO().Textures)
                if(texture->Status==ImTextureStatus_WantCreate || texture->Status==ImTextureStatus_WantUpdates) {texture->SetTexID(1);texture->SetStatus(ImTextureStatus_OK);}};
        frame();frame();
        auto* menu=ImGui::FindWindowByName("###ftools-menu");assert(menu);
        ImGuiWindow* content=nullptr;
        for(auto* w:ImGui::GetCurrentContext()->Windows)
            if(w->ParentWindow==menu && std::string_view(w->Name).find("content")!=std::string_view::npos)content=w;
        assert(content);
        const auto tabId=[&](int i){return ImHashStr("###tab",0,ImHashData(&i,sizeof i,ImHashStr("settings-tabs",0,menu->ID)));};
        for(int tab=0;tab<4;++tab) {
            ImGui::ActivateItemByID(tabId(tab));for(int i=0;i<4;++i)frame();assert(u.settingsTab==tab);
            if(content->ScrollMax.x>0)std::cerr<<"Horizontal overflow "<<static_cast<int>(language)<<" "<<size.x<<" tab "<<tab<<": "<<content->ScrollMax.x<<" content "<<content->ContentSize.x<<" inner "<<content->InnerRect.GetWidth()<<"\n";
            assert(content->ScrollMax.x==0);
            if(size.x==840)assert(content->ScrollMax.y==0);
            assert(!u.changed && s.language==language);
        }
        // Disabled dependent fields cannot trigger an action, even via navigation.
        ImGui::ActivateItemByID(tabId(1));frame();frame();
        ImGui::ActivateItemByID(ImHashStr("###toggle",0,content->GetID("quick-cast")));frame();
        assert(s.quickCast && u.changed && u.saveSettingsNow);
        u.changed=u.saveSettingsNow=false;
        s.markViewedShops=false;frame();
        const auto clear=ImHashStr("###control",0,content->GetID("reset-viewed-shops"));
        ImGui::ActivateItemByID(clear);frame();assert(!u.resetViewedShops);
        s.markViewedShops=true;frame();ImGui::ActivateItemByID(clear);frame();assert(u.resetViewedShops);
        // Scroll is reset when changing sections; language and values survive it.
        content->Scroll.y=80;ImGui::ActivateItemByID(tabId(2));frame();frame();assert(content->Scroll.y==0);
        s.contrastGuildChat=false;frame();ImGui::ActivateItemByID(content->GetID("###guild-chat-color"));frame();
        auto* popup=ImGui::FindWindowByName("##Combo_00");assert(!popup || !popup->Active);
        ImGui::ActivateItemByID(tabId(3));frame();frame();
        ImGui::ActivateItemByID(ImHashStr("###toggle",0,content->GetID("automatic-updates")));frame();
        assert(s.automaticUpdates && u.changed && s.language==language);
        // Opening grows the real native popup; disabling animations opens it at once.
        ImGui::ActivateItemByID(tabId(0));frame();frame();
        const auto languageCombo=content->GetID("###language");
        s.animations=true;ImGui::ActivateItemByID(languageCombo);frame();frame();
        auto* choices=ImGui::FindWindowByName("##Combo_00");assert(choices && choices->Active);
        const float initialHeight=choices->Size.y;
        for(int i=0;i<32;++i)frame();
        const float expandedHeight=choices->Size.y;
        assert(expandedHeight>initialHeight+4);
        assert(choices->WindowPadding.x>=8 && choices->WindowPadding.y>=6);
        assert(choices->ScrollMax.y==0);
        const auto expectedFocus=choices->GetID(language==Language::Russian ? "Русский###russian":"English###english");
        if(ImGui::GetCurrentContext()->NavId!=expectedFocus)std::cerr<<"Popup focus "<<static_cast<int>(language)<<" "<<size.x<<" expected "<<expectedFocus<<" actual "<<ImGui::GetCurrentContext()->NavId<<"\n";
        assert(ImGui::GetCurrentContext()->NavId==expectedFocus);
        io.AddKeyEvent(ImGuiKey_Escape,true);frame();io.AddKeyEvent(ImGuiKey_Escape,false);frame();
        assert(ImGui::GetCurrentContext()->OpenPopupStack.empty());
        s.animations=false;ImGui::ActivateItemByID(languageCombo);frame();frame();
        assert(choices->Active && choices->Size.y>=expandedHeight-1);
        ImGui::ActivateItemByID(choices->GetID(language==Language::Russian ? "English###english":"Русский###russian"));frame();frame();
        assert(s.language!=language && u.changed && u.settingsTab==0);
        // Help stays compact and near its owner, leaving the right-hand fields clear.
        s.contrastGuildChat=true;
        for(const auto& [page,name]:std::array<std::pair<int,const char*>,5>{{
            {1,"quick-cast"},{1,"alternative-camera"},{1,"hide-loot-notifications"},{1,"mark-viewed-shops"},{2,"contrast-guild-chat"}}}) {
            u.settingsTab=page;frame();frame();
            const auto target=ImHashStr("###toggle",0,content->GetID(name));
            bool hovered=false;float ownerY=0;
            for(float y=content->InnerRect.Min.y+2;y<content->InnerRect.Max.y;y+=4) {
                io.AddMousePosEvent(content->InnerRect.Min.x+12,y);frame();
                if(ImGui::GetCurrentContext()->HoveredId==target){hovered=true;ownerY=y;break;}
            }
            assert(hovered);const auto scroll=content->ScrollMax;
            for(int i=0;i<32;++i)frame();
            ImGuiWindow* help=nullptr;
            for(auto* w:ImGui::GetCurrentContext()->Windows)if(w->Active && (w->Flags&ImGuiWindowFlags_Tooltip))help=w;
            assert(help && help->Size.x<=321 && help->Size.y<=112);
            assert(help->Pos.y>ownerY && help->Pos.y-ownerY<120);
            assert(help->Rect().Max.x<=content->InnerRect.Max.x-226);
            assert(content->ScrollMax.x==scroll.x && content->ScrollMax.y==scroll.y);
            io.AddMousePosEvent(-100,-100);frame();
        }
        ImGui::DestroyContext();
    }
    std::cout<<"Settings EN/RU tabs, base/minimum layout, dependencies and saved values passed\n";
}
