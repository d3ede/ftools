#include "ui.hpp"
#include <imgui_internal.h>
#include <cassert>
#include <iostream>
#include <string_view>
using namespace ftools;
int main() {
    ImGui::CreateContext();auto& io=ImGui::GetIO();io.IniFilename=nullptr;io.LogFilename=nullptr;io.DeltaTime=1.f/60;
    io.BackendFlags|=ImGuiBackendFlags_RendererHasTextures;io.Fonts->AddFontDefault();
    Settings settings;settings.animations=false;UiState state;state.menu=true;state.page=8;
    auto frame=[&] {
        ImGui::NewFrame();drawUi(settings,state,1.f/60);ImGui::Render();
        for(auto* texture:ImGui::GetPlatformIO().Textures) {
            if(texture->Status==ImTextureStatus_WantCreate || texture->Status==ImTextureStatus_WantUpdates) {texture->SetTexID(1);texture->SetStatus(ImTextureStatus_OK);}
            else if(texture->Status==ImTextureStatus_WantDestroy) {texture->SetTexID(0);texture->SetStatus(ImTextureStatus_Destroyed);}
        }
    };
    for(auto language:{Language::English,Language::Russian}) {
        settings.language=language;
        for(auto size:{ImVec2{1280,800},ImVec2{640,480},ImVec2{384,320}}) {
            io.DisplaySize=size;state.menuSize={840,520};state.menuWasOpen=false;frame();frame();
            assert(state.page==8 && !state.sessionCommand && state.farm.phase()==FarmPhase::Idle);
            ImGuiWindow* content=nullptr;
            for(auto* window:ImGui::GetCurrentContext()->Windows)
                if(window->Active && window->ParentWindow && std::string_view(window->ParentWindow->Name)=="###ftools-menu") content=window;
            assert(content);
            const auto toggle=ImHashStr("###toggle",0,content->GetID("leash-enabled"));
            ImGui::ActivateItemByID(toggle);frame();frame();assert(settings.leash.enabled && state.changed);
            state.leash.available=true;state.leash.count=2;
            state.leash.mobs[0]={1,1,{0,0},{115,0},0,true};state.leash.mobs[1]={2,2,{20,0},{60,0},0,true};
            settings.leash.x=1;settings.leash.y=1;frame();frame();
            auto* overlay=ImGui::FindWindowByName("###leash-overlay");assert(overlay && overlay->Active);
            assert((overlay->Flags&ImGuiWindowFlags_NoInputs)==ImGuiWindowFlags_NoInputs);
            assert(std::abs(overlay->Pos.x+overlay->Size.x-(size.x-8))<.1f);
            assert(overlay->Pos.x>=0 && overlay->Pos.y>=0 && overlay->Pos.x+overlay->Size.x<=size.x+.1f && overlay->Pos.y+overlay->Size.y<=size.y+.1f);
            settings.leash.warningOnly=true;state.leash.mobs[0].position={0,0};frame();frame();assert(!overlay->Active);
            state.leash.mobs[0].position={140,0};frame();frame();assert(overlay->Active);
            state.leash.incomplete=true;frame();assert(!state.sessionCommand && settings.language==language);
            settings.leash={};state.leash={};
        }
    }
    ImGui::DestroyContext();std::cout<<"Pulling tab, controls, passive overlay, warning filter and EN/RU viewport bounds passed\n";
}
