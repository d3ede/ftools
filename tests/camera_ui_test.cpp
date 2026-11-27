#include "ui.hpp"
#include <imgui_internal.h>
#include <cassert>
#include <iostream>
using namespace ftools;
int main() {
    for(auto language:{Language::English,Language::Russian})for(auto size:{ImVec2{1280,800},ImVec2{800,600}}) {
        ImGui::CreateContext();auto& io=ImGui::GetIO();
        io.DisplaySize=size;io.DeltaTime=1.f/60;io.IniFilename=io.LogFilename=nullptr;
        io.BackendFlags|=ImGuiBackendFlags_RendererHasTextures;io.Fonts->AddFontDefault();
        Settings s;s.language=language;s.animations=false;
        UiState u;u.menu=true;u.page=4;u.menuSize={size.x-40,size.y-40};
        auto frame=[&]{ImGui::NewFrame();drawUi(s,u,io.DeltaTime);ImGui::Render();
            for(auto* t:ImGui::GetPlatformIO().Textures)if(t->Status==ImTextureStatus_WantCreate || t->Status==ImTextureStatus_WantUpdates){t->SetTexID(1);t->SetStatus(ImTextureStatus_OK);}};
        frame();frame();auto* menu=ImGui::FindWindowByName("###ftools-menu");ImGuiWindow* content=nullptr;
        for(auto* w:ImGui::GetCurrentContext()->Windows)if(w->Active && w->ParentWindow==menu)content=w;
        assert(content);
        const auto id=ImHashStr("###toggle",0,ImHashStr("alternative-camera",0,content->IDStack.back()));
        ImGui::ActivateItemByID(id);frame();frame();assert(s.alternativeCamera && u.changed && u.saveSettingsNow && s.language==language);
        for(auto status:{CameraStatus::Waiting,CameraStatus::Unsupported,CameraStatus::Error,CameraStatus::Active}) {
            u.cameraStatus=status;frame();frame();assert(ImGui::GetDrawData()->TotalVtxCount>0);
        }
        u.saveSettingsNow=false;ImGui::ActivateItemByID(id);frame();frame();assert(!s.alternativeCamera && u.saveSettingsNow);
        ImGui::DestroyContext();
    }
    std::cout<<"Alternative camera EN/RU settings input and status states passed\n";
}
