#include "ui.hpp"
#include <imgui_internal.h>
#include <cassert>
#include <iostream>
#include <string>
using namespace ftools;
int main() {
    assert(std::string(tr(Language::English,Text::GameSkin))=="Game appearance (experimental)");
    assert(std::string(tr(Language::Russian,Text::GameSkin))=="Оформление игры (экспериментально)");
    assert(std::string(tr(Language::Russian,Text::Updates))=="Обновления");
    assert(std::string(tr(Language::English,Text::Damage))=="Damage");
    for(auto language:{Language::English,Language::Russian})for(auto size:{ImVec2{1280,800},ImVec2{800,600}}) {
        ImGui::CreateContext();auto& io=ImGui::GetIO();io.DisplaySize=size;io.DeltaTime=1.f/60;io.IniFilename=io.LogFilename=nullptr;
        io.BackendFlags|=ImGuiBackendFlags_RendererHasTextures;io.Fonts->AddFontDefault();
        Settings s;s.language=language;s.animations=false;s.damage.x=.4f;s.damage.y=.3f;
        UiState u;u.menu=true;u.page=4;u.menuSize={size.x-40,size.y-40};
        std::string log;
        const auto frame=[&](bool record=false){ImGui::NewFrame();if(record)ImGui::LogToBuffer();drawUi(s,u,io.DeltaTime);
            if(record){log=ImGui::GetCurrentContext()->LogBuffer.c_str();ImGui::LogFinish();}ImGui::Render();
            for(auto* t:ImGui::GetPlatformIO().Textures)if(t->Status==ImTextureStatus_WantCreate || t->Status==ImTextureStatus_WantUpdates){t->SetTexID(1);t->SetStatus(ImTextureStatus_OK);}};
        frame();frame();auto* menu=ImGui::FindWindowByName("###ftools-menu");ImGuiWindow* content=nullptr;
        for(auto* window:ImGui::GetCurrentContext()->Windows)if(window->Active && window->ParentWindow==menu)content=window;
        assert(content);const auto seed=content->IDStack.back();const auto combo=ImHashStr("###game-skin",0,seed);
        for(int i:{0,1,3,2}) {
            u.changed=false;u.saveSettingsNow=false;
            ImGui::ActivateItemByID(combo);frame();frame(true);
            assert(log.find(tr(language,Text::GameSkinOriginal))!=std::string::npos);
            auto* popup=ImGui::FindWindowByName("##Combo_00");assert(popup && popup->Active);
            const auto choice=ImHashStr("###skin",0,ImHashData(&i,sizeof i,popup->IDStack.back()));
            ImGui::ActivateItemByID(choice);frame();frame();
            const std::array skins{GameSkin::Original,GameSkin::Gold,GameSkin::Homesickness,GameSkin::Mint};
            assert(s.gameSkin==skins[i] && u.changed && u.saveSettingsNow);
            assert(s.language==language && s.damage.x==.4f && s.damage.y==.3f);
        }
        s.gameSkin=GameSkin::Mint;
        u.gameSkinAvailable=false;frame(true);assert(log.find(tr(language,Text::GameSkinUnavailable))!=std::string::npos);
        u.gameSkinAvailable=true;frame(true);assert(log.find(tr(language,Text::GameSkinWaiting))!=std::string::npos);
        u.gameSkinMatched=true;frame(true);assert(log.find(tr(language,Text::GameSkinWaiting))==std::string::npos);
        ImGui::DestroyContext();
    }
    std::cout<<"Game appearance EN/RU choices, immediate save, positions and unavailable/waiting states passed\n";
}
