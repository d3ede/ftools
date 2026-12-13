#include "ui.hpp"
#include <imgui_internal.h>
#include <cassert>
#include <cstring>
#include <map>
#include <iostream>
using namespace ftools;
int main() {
    ImGui::CreateContext();auto& io=ImGui::GetIO();
    io.IniFilename=nullptr;io.LogFilename=nullptr;io.DisplaySize={1280,800};io.DeltaTime=1.f/60;
    io.BackendFlags|=ImGuiBackendFlags_RendererHasTextures;io.Fonts->AddFontDefault();
    Settings settings;settings.animations=false;UiState state;state.menu=true;state.page=13;
    auto catalog=std::make_shared<AppearanceCatalog>();catalog->status=AppearanceStatus::Ready;catalog->revision=1;
    for(int slot=0;slot<8;++slot) for(int i=0;i<300;++i) {
        const auto name=std::string("Costume ")+std::to_string(slot)+" "+std::to_string(i);
        catalog->items.push_back({static_cast<std::uint32_t>(1000+slot*300+i),slot,-1,name,"",tradeFold(name)});
    }
    state.appearance.catalog=catalog;state.appearance.gender=0;
    state.appearanceSlotIcon=[](unsigned slot){assert(slot<8);return ImTextureID{0x8888};};
    std::map<std::uint64_t,ImVec2> tiles;std::array<ImVec2,8> slots{};
    unsigned icons=0;state.resolveItem=[&](std::uint64_t id,std::string_view){
        ++icons;
        if(std::strstr(ImGui::GetCurrentWindow()->Name,"appearance-grid")) tiles[id]=ImGui::GetCursorScreenPos();
        else slots[(id-1000)/300]=ImGui::GetItemRectMin();
        UiState::ItemVisual image;
        image.icon=std::strstr(ImGui::GetCurrentWindow()->Name,"appearance-grid") ? 0x7778:0x7777;
        return image;
    };
    auto frame=[&] {
        icons=0;tiles.clear();ImGui::NewFrame();drawUi(settings,state,1.f/60);ImGui::Render();
        assert(icons<200); // clipped rows, never the whole catalog
        for(auto* t:ImGui::GetPlatformIO().Textures) if(t->Status==ImTextureStatus_WantCreate || t->Status==ImTextureStatus_WantUpdates) {
            t->SetTexID(1);t->SetStatus(ImTextureStatus_OK);
        }
    };
    auto content=[&] {
        auto* menu=ImGui::FindWindowByName("###ftools-menu");
        for(auto* w:ImGui::GetCurrentContext()->Windows) if(w->Active && w->ParentWindow==menu) return w;
        return static_cast<ImGuiWindow*>(nullptr);
    };
    auto seed=[&] {auto* w=content();assert(w);auto* table=ImGui::TableFindByID(w->GetID("appearance-layout"));return table ? table->ID:w->IDStack.back();};
    auto activate=[&](const char* id) {
        ImGui::ClearActiveID();ImGui::ActivateItemByID(ImHashStr("###control",0,ImHashStr(id,0,seed())));frame();frame();
    };
    for(auto language:{Language::English,Language::Russian}) {
        settings.language=language;state.menuSize={900,650};frame();frame();
        auto click=[&](ImVec2 p,int mouse=0) {
            io.AddMousePosEvent(p.x+23,p.y+23);frame();io.AddMouseButtonEvent(mouse,true);frame();io.AddMouseButtonEvent(mouse,false);frame();
        };
        for(int slot=0;slot<8;++slot) settings.appearance.items[slot]=1000+slot*300;
        frame();frame();
        settings.animations=true;state.menu=false;frame();
        bool fadingSlot=false;
        for(auto* list:ImGui::GetDrawData()->CmdLists)for(const auto& command:list->CmdBuffer)if(command.GetTexID()==0x7777) {
            fadingSlot=true;
            for(unsigned index=0;index<command.ElemCount;++index) {
                const auto alpha=list->VtxBuffer[list->IdxBuffer[command.IdxOffset+index]+command.VtxOffset].col>>24;
                assert(alpha>0 && alpha<255);
            }
        }
        assert(fadingSlot);settings.animations=false;state.menu=true;frame();frame();
        for(int slot=0;slot<8;++slot) {
            assert(slots[slot].x>0);click(slots[slot]);assert(state.appearance.slot==slot);assert(state.appearance.visible.size()==300);
            state.changed=false;activate("appearance-reset-part");assert(!settings.appearance.items[slot] && state.changed);
            settings.appearance.items[slot]=1000+slot*300;frame();frame();
        }
        click(slots[0],1);assert(!settings.appearance.items[0]);
        state.appearance.slot=AppearanceWeaponSlot;state.appearance.dirty=true;frame();frame();
        for(int element=1;element<=5;++element) {
            ImGui::ActivateItemByID(ImHashStr("###appearance-glow-element",0,seed()));frame();frame();
            ImGuiWindow* popup=nullptr;
            for(auto* window:ImGui::GetCurrentContext()->Windows)if(window->Active && (window->Flags&ImGuiWindowFlags_Popup))popup=window;
            assert(popup);
            const auto start=popup->DC.CursorStartPos;
            const float row=(popup->DC.CursorPosPrevLine.y-start.y)/5;
            io.AddMousePosEvent(start.x+20,start.y+element*row+popup->DC.PrevLineSize.y*.5f);
            frame();io.AddMouseButtonEvent(0,true);frame();io.AddMouseButtonEvent(0,false);frame();
            assert(settings.appearance.weaponGlow.element==element && state.saveSettingsNow);
        }
        const auto slider=ImHashStr("###appearance-glow-level",0,seed());
        ImGui::ActivateItemByID(slider);ImGui::GetCurrentContext()->NavNextActivateFlags=ImGuiActivateFlags_PreferInput;
        frame();frame();assert(ImGui::GetCurrentContext()->TempInputId==slider);
        io.AddKeyEvent(ImGuiMod_Ctrl,true);io.AddKeyEvent(ImGuiKey_A,true);frame();
        io.AddKeyEvent(ImGuiKey_A,false);io.AddKeyEvent(ImGuiMod_Ctrl,false);io.AddInputCharactersUTF8("20");frame();
        io.AddKeyEvent(ImGuiKey_Enter,true);frame();io.AddKeyEvent(ImGuiKey_Enter,false);frame();
        assert(settings.appearance.weaponGlow.level==20);
        activate("appearance-reset-all");assert(std::ranges::all_of(settings.appearance.items,[](auto id){return id==0;}));
        assert(settings.appearance.weaponGlow==AppearanceGlow{});
        bool hasGameSlot=false;for(auto* list:ImGui::GetDrawData()->CmdLists)for(const auto& command:list->CmdBuffer)
            if(command.GetTexID()==0x8888)hasGameSlot=true;
        assert(hasGameSlot);
        state.appearance.slot=0;state.appearance.dirty=true;frame();frame();
        state.saveSettingsNow=false;
        assert(tiles.contains(1000));click(tiles.at(1000));assert(settings.appearance.items[0]==1000 && state.saveSettingsNow);
        ImGuiWindow* grid=nullptr;for(auto* w:ImGui::GetCurrentContext()->Windows) if(w->Active && std::strstr(w->Name,"appearance-grid")) grid=w;
        assert(grid && grid->ScrollMax.y>0);ImGui::SetScrollY(grid,grid->ScrollMax.y);frame();frame();assert(!tiles.contains(1000));
        ImGui::SetScrollY(grid,0);frame();frame();io.AddMousePosEvent(-100,-100);
        assert(state.appearance.previewRequested && state.appearance.previewWidth>0 && state.appearance.previewHeight>0);
        state.appearance.previewTexture=0x1234;frame();bool hasModelImage=false;
        for(auto* list:ImGui::GetDrawData()->CmdLists) for(const auto& command:list->CmdBuffer)
            if(command.GetTexID()==0x1234)hasModelImage=true;
        assert(hasModelImage);state.appearance.previewTexture=0;
        auto* w=content();auto* table=ImGui::TableFindByID(w->GetID("appearance-layout"));assert(table);
        // The center owns rotation input while all eight equipment cells keep theirs.
        const ImVec2 center{(slots[0].x+slots[3].x+46)*.5f,slots[0].y+90};
        io.AddMousePosEvent(center.x,center.y);frame();io.AddMouseButtonEvent(0,true);frame();
        io.AddMousePosEvent(center.x+20,center.y);frame();io.AddMouseButtonEvent(0,false);frame();assert(state.appearance.previewRotation<0);
        state.menu=false;frame();state.menu=true;frame();frame();assert(state.appearance.previewRotation==0);
        state.appearance.previewRotation=45;state.page=0;frame();state.page=13;frame();frame();assert(state.appearance.previewRotation==0);
        io.AddMousePosEvent(-100,-100);
        const auto checkbox=ImHashStr("###appearance-enable",0,seed());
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
    ImGui::DestroyContext();std::cout<<"Appearance EN/RU equipment slots, square tiles, mouse selection, right-click reset, scroll clipping and viewport bounds passed\n";
}
