#include "ui.hpp"
#include <imgui_internal.h>
#include <cassert>
#include <cstring>
#include <iostream>
using namespace ftools;
int main() {
    ImGui::CreateContext();auto& io=ImGui::GetIO();
    io.IniFilename=nullptr;io.LogFilename=nullptr;io.DisplaySize={1280,800};io.DeltaTime=1.f/60;
    io.BackendFlags|=ImGuiBackendFlags_RendererHasTextures;io.Fonts->AddFontDefault();
    Settings settings;settings.animations=false;UiState state;state.menu=true;state.page=13;
    auto catalog=std::make_shared<AppearanceCatalog>();catalog->status=AppearanceStatus::Ready;catalog->revision=1;
    for(int slot=0;slot<7;++slot) for(int i=0;i<300;++i) {
        const auto name=std::string("Costume ")+std::to_string(slot)+" "+std::to_string(i);
        catalog->items.push_back({static_cast<std::uint32_t>(1000+slot*300+i),slot,-1,name,"",tradeFold(name)});
    }
    state.appearance.catalog=catalog;state.appearance.gender=0;
    ImVec2 firstRow{};
    unsigned icons=0;state.resolveItem=[&](std::uint64_t id,std::string_view){++icons;if(id==1000) firstRow=ImGui::GetCursorScreenPos();return UiState::ItemVisual{};};
    auto frame=[&] {
        icons=0;ImGui::NewFrame();drawUi(settings,state,1.f/60);ImGui::Render();
        assert(icons<60); // clipped rows, never the whole catalog
        for(auto* t:ImGui::GetPlatformIO().Textures) if(t->Status==ImTextureStatus_WantCreate || t->Status==ImTextureStatus_WantUpdates) {
            t->SetTexID(1);t->SetStatus(ImTextureStatus_OK);
        }
    };
    auto content=[&] {
        auto* menu=ImGui::FindWindowByName("###ftools-menu");
        for(auto* w:ImGui::GetCurrentContext()->Windows) if(w->Active && w->ParentWindow==menu) return w;
        return static_cast<ImGuiWindow*>(nullptr);
    };
    auto activate=[&](const char* id) {
        auto* w=content();assert(w);ImGui::ClearActiveID();ImGui::ActivateItemByID(ImHashStr("###control",0,w->GetID(id)));frame();frame();
    };
    for(auto language:{Language::English,Language::Russian}) {
        settings.language=language;state.menuSize={900,650};frame();frame();
        for(int slot=0;slot<7;++slot) {
            state.appearance.slot=slot;state.appearance.dirty=true;frame();frame();assert(state.appearance.visible.size()==300);
            settings.appearance.items[slot]=catalog->items[slot*300].id;state.changed=false;
            activate("appearance-reset-part");assert(!settings.appearance.items[slot] && state.changed);
        }
        settings.appearance.items.fill(1000);activate("appearance-reset-all");
        assert(std::ranges::all_of(settings.appearance.items,[](auto id){return id==0;}));
        state.appearance.slot=0;state.appearance.dirty=true;frame();frame();
        assert(firstRow.x>0 && firstRow.y>0);ImGui::ClearActiveID();
        io.AddMousePosEvent(firstRow.x+60,firstRow.y+14);frame();
        io.AddMouseButtonEvent(0,true);frame();io.AddMouseButtonEvent(0,false);frame();
        assert(settings.appearance.items[0]==1000);
        auto* window=content();const auto checkbox=window->GetID("###appearance-enable");
        ImGui::ActivateItemByID(checkbox);frame();frame();assert(settings.appearance.enabled);
        for(auto applied:{AppearanceApply::Off,AppearanceApply::Waiting,AppearanceApply::Applied,AppearanceApply::Unsupported,AppearanceApply::Error}) {
            state.appearance.applied=applied;frame();frame();
        }
        for(auto status:{AppearanceStatus::Loading,AppearanceStatus::Error,AppearanceStatus::Unavailable,AppearanceStatus::Ready}) {
            catalog->status=status;++catalog->revision;frame();frame();
        }
        for(auto size:{ImVec2{1280,800},ImVec2{640,480},ImVec2{384,320}}) {
            io.DisplaySize=size;frame();frame();
            auto* menu=ImGui::FindWindowByName("###ftools-menu");assert(menu && menu->Active);
            assert(menu->Pos.x>=-.1f && menu->Pos.y>=-.1f && menu->Pos.x+menu->Size.x<=size.x+.1f && menu->Pos.y+menu->Size.y<=size.y+.1f);
            assert(settings.language==language);
        }
        io.DisplaySize={1280,800};settings.appearance.enabled=false;
    }
    ImGui::DestroyContext();std::cout<<"Appearance EN/RU slots, resets, status states, clipped icons and viewport bounds passed\n";
}
