#include "ui.hpp"
#include <imgui_internal.h>
#include <string_view>
#include <cassert>
#include <iostream>

using namespace ftools;
int main() {
    ImGui::CreateContext();
    auto& io=ImGui::GetIO();
    io.DisplaySize={1280,800}; io.DeltaTime=1.f/60;
    io.IniFilename=nullptr; io.LogFilename=nullptr;
    io.BackendFlags|=ImGuiBackendFlags_RendererHasTextures;
    io.Fonts->AddFontDefault();
    Settings settings; settings.animations=false;
    UiState state; state.menu=true;
    auto frame=[&] {
        ImGui::NewFrame(); drawUi(settings,state,1.f/60); ImGui::Render();
        // No GPU is needed for input/state assertions. Acknowledge atlas uploads.
        for(auto* texture:ImGui::GetPlatformIO().Textures) {
            if(texture->Status==ImTextureStatus_WantCreate || texture->Status==ImTextureStatus_WantUpdates) {
                texture->SetTexID(1); texture->SetStatus(ImTextureStatus_OK);
            } else if(texture->Status==ImTextureStatus_WantDestroy) texture->SetStatus(ImTextureStatus_Destroyed);
        }
    };
    assert(state.placement.begin(settings));
    state.placement.move(0,{.1f,.25f}); state.placement.move(1,{.7f,.6f});
    frame(); frame();
    const auto saved=OverlayPosition{settings.damage.x,settings.damage.y};
    const auto box=state.overlays[0];
    // Drag the body rather than the header, with no Alt key.
    io.AddMousePosEvent(box.min.x+40,box.min.y+50); io.AddMouseButtonEvent(0,true); frame();
    io.AddMousePosEvent(box.min.x+100,box.min.y+90); frame();
    assert(state.placement.position(0,settings.damage).x>.1f);
    assert((OverlayPosition{settings.damage.x,settings.damage.y}==saved));
    // Explicit Cancel/F10 cancellation can occur while the mouse is still held down.
    state.placement.cancel(); frame();
    io.AddMousePosEvent(box.min.x+140,box.min.y+120); frame();
    assert((OverlayPosition{settings.damage.x,settings.damage.y}==saved));
    assert(!state.changed && !state.saveSettingsNow);
    io.AddMouseButtonEvent(0,false); frame();
    // Merely opening the menu never enables widget dragging.
    state.menu=true; frame();
    const auto menuBox=state.overlays[0];
    io.AddMousePosEvent(menuBox.min.x+40,menuBox.min.y+10); frame();
    io.AddMouseButtonEvent(0,true); frame();
    io.AddMousePosEvent(menuBox.min.x+100,menuBox.min.y+40); frame();
    assert(!state.interactive && !state.changed);
    assert((OverlayPosition{settings.damage.x,settings.damage.y}==saved));
    io.AddMouseButtonEvent(0,false); frame();
    // The same input path outside placement still supports normal Alt dragging.
    state.menu=false; frame();
    const auto normal=state.overlays[0];
    io.AddKeyEvent(ImGuiKey_LeftAlt,true);
    io.AddKeyEvent(ImGuiMod_Alt,true);
    io.AddMousePosEvent(normal.min.x+40,normal.min.y+10); frame();
    io.AddMouseButtonEvent(0,true); frame();
    io.AddMousePosEvent(normal.min.x+100,normal.min.y+40); frame();
    assert(settings.damage.x>saved.x && state.changed);
    io.AddMouseButtonEvent(0,false); io.AddKeyEvent(ImGuiKey_LeftAlt,false); io.AddKeyEvent(ImGuiMod_Alt,false); frame();
    // Both arrows accept an ordinary first click with no menu, placement or Alt.
    state.menu=false; state.changed=false;
    for(int index=0;index<2;++index) {
        frame(); const auto arrow=state.overlayControls[index];
        auto& expanded=index==0 ? settings.damage.expanded : settings.experience.expanded;
        const bool before=expanded;
        io.AddMousePosEvent((arrow.min.x+arrow.max.x)*.5f,(arrow.min.y+arrow.max.y)*.5f);
        io.AddMouseButtonEvent(0,true); frame();
        io.AddMouseButtonEvent(0,false); frame();
        assert(expanded!=before && state.changed);
        frame();
        const auto collapsed=state.overlays[index];
        assert(collapsed.max.y-collapsed.min.y<35);
        io.AddMouseButtonEvent(0,true); frame();
        io.AddMouseButtonEvent(0,false); frame(); frame();
        assert(expanded==before);
        assert(state.overlays[index].max.y-state.overlays[index].min.y>100);
    }
    // Aligned manual widgets follow the actual animated damage height.
    settings.damage.x=settings.experience.x=.05f; settings.damage.y=.15f;
    settings.experience.y=.15f+198/io.DisplaySize.y; settings.autoLeft=false;
    settings.damage.expanded=true; frame(); frame();
    const float expandedFarmTop=state.overlays[1].min.y;
    settings.damage.expanded=false; frame(); frame();
    assert(std::abs(expandedFarmTop-state.overlays[1].min.y-209)<.01f);
    const float collapsedFarmTop=state.overlays[1].min.y;
    assert(state.placement.begin(settings));
    state.placement.move(0,state.effectiveLeft[0]);state.placement.move(1,state.effectiveLeft[1]);frame();frame();
    auto* toolbar=ImGui::FindWindowByName("###arrange");assert(toolbar);
    assert(toolbar->Pos.y>=64 && toolbar->Pos.y<100);
    assert(std::abs(toolbar->Pos.x+toolbar->Size.x*.5f-io.DisplaySize.x*.5f)<1);
    assert(state.placement.apply(settings,state.damageReduction,state.stackTolerance));frame();frame();
    assert(std::abs(state.overlays[1].min.y-collapsedFarmTop)<.01f);
    settings.damage.expanded=true;frame();frame();assert(std::abs(state.overlays[1].min.y-expandedFarmTop)<.01f);
    // The menu reset applies immediately; it never enters placement.
    state.menu=true;state.page=3;settings.language=Language::Russian;
    settings.bodyOpacity=.37f;settings.damage.opacity=.63f;settings.experience.visible=false;
    frame();frame();
    auto* menu=ImGui::FindWindowByName("###ftools-menu");ImGuiWindow* content=nullptr;
    for(auto* window:ImGui::GetCurrentContext()->Windows)
        if(window->ParentWindow==menu && std::string_view(window->Name).find("content")!=std::string_view::npos) content=window;
    assert(content);
    const auto resetId=ImHashStr("###control",0,content->GetID("positions"));
    ImGui::ActivateItemByID(resetId);frame();
    assert(!state.placement.active() && state.menu && state.saveSettingsNow && state.changed);
    assert(settings.autoLeft && settings.damage.x==Settings{}.damage.x && settings.loot.x==1 && settings.loot.y==1);
    assert(settings.language==Language::Russian && settings.bodyOpacity==.37f && settings.damage.opacity==.63f && !settings.experience.visible);
    state.page=4;state.menuSize={1100,650};state.menuPosition={10,10};frame();frame();
    menu=ImGui::FindWindowByName("###ftools-menu");content=nullptr;
    for(auto* window:ImGui::GetCurrentContext()->Windows)
        if(window->ParentWindow==menu && std::string_view(window->Name).find("content")!=std::string_view::npos) content=window;
    assert(content);
    ImGui::ActivateItemByID(ImHashStr("###control",0,content->GetID("window-size")));frame();frame();
    assert(state.menuSize.x==840 && state.menuSize.y==520);
    assert(state.menuPosition.x==220 && state.menuPosition.y==140);
    assert(settings.language==Language::Russian && settings.bodyOpacity==.37f && settings.damage.opacity==.63f);
    for(auto language:{Language::English,Language::Russian}) {
        settings.language=language;state.settingsTab=1;state.page=4;state.menuSize={1100,650};frame();frame();
        content=nullptr;
        for(auto* window:ImGui::GetCurrentContext()->Windows)
            if(window->ParentWindow==menu && std::string_view(window->Name).find("content")!=std::string_view::npos) content=window;
        assert(content);
        const auto id=ImHashStr("###toggle",0,content->GetID("hide-loot-notifications"));
        ImGui::ActivateItemByID(id);frame();
        assert(settings.hideLootNotifications && state.changed && settings.language==language);
        state.changed=false;
        ImGui::ActivateItemByID(id);frame();
        assert(!settings.hideLootNotifications && state.changed && settings.language==language);
        state.changed=false;
        state.settingsTab=2;frame();frame();
        const auto timestamp=ImHashStr("###toggle",0,content->GetID("chat-timestamps"));
        ImGui::ActivateItemByID(timestamp);frame();
        assert(settings.chatTimestamps && state.changed && settings.language==language);
        for(auto status:{ChatTimestampStatus::Error,ChatTimestampStatus::Unsupported}){state.chatTimestampStatus=status;frame();}
        state.changed=false;
        ImGui::ActivateItemByID(timestamp);frame();
        assert(!settings.chatTimestamps && state.changed && settings.language==language);
        state.changed=false;
        const auto guild=ImHashStr("###toggle",0,content->GetID("contrast-guild-chat"));
        ImGui::ActivateItemByID(guild);frame();
        assert(settings.contrastGuildChat && state.changed && state.saveSettingsNow && settings.language==language);
        for(auto status:{ChatTimestampStatus::Active,ChatTimestampStatus::Waiting,ChatTimestampStatus::Error,ChatTimestampStatus::Unsupported}) {
            state.guildChatStatus=status;frame();
        }
        for(int preset=0;preset<3;++preset) {
            ImGui::ActivateItemByID(content->GetID("###guild-chat-color"));frame();frame();
            auto* choices=ImGui::FindWindowByName("##Combo_00");assert(choices && choices->Active);
            state.changed=false;state.saveSettingsNow=false;
            ImGui::ActivateItemByID(ImHashStr("###preset",0,choices->GetID(preset)));frame();
            assert(settings.guildChatColor==preset && state.changed && state.saveSettingsNow && settings.language==language);
        }
        settings.guildChatColor=2;state.changed=false;
        ImGui::ActivateItemByID(guild);frame();
        assert(!settings.contrastGuildChat && state.changed && settings.guildChatColor==2 && settings.language==language);
        state.changed=false;
        state.settingsTab=1;frame();frame();
        const auto gift=ImHashStr("###toggle",0,content->GetID("online-gift-notifications"));
        ImGui::ActivateItemByID(gift);frame();
        assert(settings.onlineGiftNotifications && state.changed && settings.language==language);
        state.changed=false;
        ImGui::ActivateItemByID(gift);frame();
        assert(!settings.onlineGiftNotifications && state.changed && settings.language==language);
        state.changed=false;
        const auto personalItems=ImHashStr("###toggle",0,content->GetID("personal-item-frame"));
        ImGui::ActivateItemByID(personalItems);frame();
        assert(settings.personalItemFrame && state.changed && settings.language==language);
        for(auto status:{PersonalItemFrameStatus::Error,PersonalItemFrameStatus::Unsupported,PersonalItemFrameStatus::Active}) {
            state.personalItemFrameStatus=status;frame();
        }
        state.changed=false;
        ImGui::ActivateItemByID(personalItems);frame();
        assert(!settings.personalItemFrame && state.changed && settings.language==language);
        state.changed=false;
        const auto shops=ImHashStr("###toggle",0,content->GetID("mark-viewed-shops"));
        const auto clear=ImHashStr("###control",0,content->GetID("reset-viewed-shops"));
        ImGui::ActivateItemByID(clear);frame();
        assert(!state.resetViewedShops);
        ImGui::ActivateItemByID(shops);frame();frame();
        assert(settings.markViewedShops && state.changed && settings.language==language);
        ImGui::ActivateItemByID(clear);frame();
        assert(state.resetViewedShops && settings.markViewedShops);
        ImGui::ActivateItemByID(shops);frame();frame();
        assert(!settings.markViewedShops);
        state.resetViewedShops=false;
        state.changed=false;
    }
    // The new farm row and expanded details fit without colliding with the timer.
    state.menu=false;settings.autoLeft=true;settings.experience.visible=true;
    settings.experience.expanded=true;settings.timer.visible=true;
    assert(state.farm.start(0,0));
    state.farmDetails=false;frame();frame();
    assert(std::abs(state.overlays[1].max.y-state.overlays[1].min.y-214)<.01f);
    state.farmDetails=true;frame();frame();
    assert(std::abs(state.overlays[1].max.y-state.overlays[1].min.y-262)<.01f);
    assert(state.overlays[3].max.y<=state.overlays[1].min.y || state.overlays[3].min.y>=state.overlays[1].max.y);
    ImGui::DestroyContext();
    std::cout<<"Full-body placement drag, held-drag cancellation and normal Alt drag passed\n";
}
