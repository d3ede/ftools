#include "ui.hpp"
#include <imgui_internal.h>
#include <cassert>
#include <cstring>
#include <iostream>
#include <string_view>
using namespace ftools;
void farmNavigation() {
    ImGui::CreateContext();
    auto& io=ImGui::GetIO();
    io.DisplaySize={1024,700};io.DeltaTime=1.f/60;io.IniFilename=nullptr;io.LogFilename=nullptr;
    io.BackendFlags|=ImGuiBackendFlags_RendererHasTextures;io.Fonts->AddFontDefault();
    Settings settings;settings.animations=false;
    UiState state;state.menu=true;
    FarmRecord record;
    record.capabilities=FarmDataAvailable|FarmLoot;
    record.lootItems=8;
    for(uint32_t i=0;i<record.lootItems;++i) record.loot[i]={i+1,1};
    assert(state.farm.restore(record,FarmPhase::Running,0));
    for(uint64_t i=1;i<=8;++i) {
        record.startedMs=i*1000;record.endedMs=(i+1)*1000;
        state.history.push_back(record);
    }
    auto frame=[&] {
        ImGui::NewFrame();drawUi(settings,state,1.f/60);ImGui::Render();
        for(auto* texture:ImGui::GetPlatformIO().Textures)
            if(texture->Status==ImTextureStatus_WantCreate || texture->Status==ImTextureStatus_WantUpdates) {
                texture->SetTexID(1);texture->SetStatus(ImTextureStatus_OK);
            }
    };
    frame();frame();
    auto* menu=ImGui::FindWindowByName("###ftools-menu");
    ImGuiWindow* content=nullptr;
    for(auto* window:ImGui::GetCurrentContext()->Windows)
        if(window->Active && window->ParentWindow==menu) content=window;
    assert(content);
    auto activate=[&](ImGuiID scope) {
        ImGui::ActivateItemByID(ImHashStr("###control",0,scope));frame();frame();
    };
    auto jump=[&](Text section) {activate(ImHashStr("farm-jump",0,menu->GetID(static_cast<int>(section))));};
    for(auto language:{Language::English,Language::Russian}) {
        settings.language=language;frame();
        jump(Text::Damage);const auto damageScroll=content->Scroll.y;assert(damageScroll>0);
        jump(Text::Loot);const auto lootScroll=content->Scroll.y;assert(lootScroll>damageScroll);
        const auto compact=content->ScrollMax.y;
        activate(content->GetID("farm-loot-limit"));assert(content->ScrollMax.y>compact);
        activate(content->GetID("farm-loot-limit"));assert(content->ScrollMax.y==compact);
        jump(Text::History);assert(content->Scroll.y>lootScroll);
        activate(content->GetID("farm-history-limit"));assert(content->ScrollMax.y>compact);
        activate(content->GetID("farm-history-limit"));assert(content->ScrollMax.y==compact);
        jump(Text::Experience);assert(content->Scroll.y==0);
        assert(state.sessionCommand==0 && state.farm.phase()==FarmPhase::Running);
    }
    ImGui::DestroyContext();
}
void timerControls() {
    for(auto language:{Language::English,Language::Russian}) for(float scale:{.8f,1.f,1.3f}) {
        ImGui::CreateContext();auto& io=ImGui::GetIO();
        io.DisplaySize={1280,800};io.DeltaTime=1.f/60;io.IniFilename=nullptr;io.LogFilename=nullptr;
        io.BackendFlags|=ImGuiBackendFlags_RendererHasTextures;io.Fonts->AddFontDefault();
        Settings settings;settings.language=language;settings.scale=scale;settings.animations=false;settings.autoLeft=false;
        settings.damage.visible=settings.experience.visible=settings.loot.visible=false;
        settings.timer.x=.96f;settings.timer.y=.85f;
        UiState state;
        auto frame=[&] {
            ImGui::NewFrame();drawUi(settings,state,1.f/60);ImGui::Render();
            for(auto* texture:ImGui::GetPlatformIO().Textures) {
                if(texture->Status==ImTextureStatus_WantCreate || texture->Status==ImTextureStatus_WantUpdates) {
                    texture->SetTexID(1);texture->SetStatus(ImTextureStatus_OK);
                } else if(texture->Status==ImTextureStatus_WantDestroy) texture->SetStatus(ImTextureStatus_Destroyed);
            }
        };
        frame();frame();assert(state.overlays[3].max.x==0 && state.overlayControls[3].max.x==0);
        assert(state.farm.start(0,1) && state.farm.advance(405));frame();frame();
        const auto box=state.overlays[3],control=state.overlayControls[3];
        assert(control.max.x>control.min.x && !state.interactive);
        assert(std::abs((control.max.x-control.min.x)-(control.max.y-control.min.y))<.01f);
        auto same=[](Rect a,Rect b) {return std::abs(a.min.x-b.min.x)<.01f && std::abs(a.max.x-b.max.x)<.01f &&
            std::abs(a.min.y-b.min.y)<.01f && std::abs(a.max.y-b.max.y)<.01f;};
        for(double time:{406.,599.,600.,3599.,3600.,359999.,999999.}) {
            assert(state.farm.advance(time));frame();
            assert(same(box,state.overlays[3]) && same(control,state.overlayControls[3]));
            auto* window=ImGui::FindWindowByName("###timer-overlay");assert(window);
            float top=10000,bottom=-10000;
            for(auto& vertex:window->DrawList->VtxBuffer) if(vertex.col==IM_COL32(231,237,235,255)) {
                top=std::min(top,vertex.pos.y);bottom=std::max(bottom,vertex.pos.y);
            }
            assert(bottom>top && std::abs((top+bottom-box.min.y-box.max.y)*.5f)<=1.f);
        }
        auto click=[&] {
            io.AddMousePosEvent((control.min.x+control.max.x)*.5f,(control.min.y+control.max.y)*.5f);
            io.AddMouseButtonEvent(0,true);frame();io.AddMouseButtonEvent(0,false);frame();
        };
        click();assert(state.sessionCommand==FTOOLS_SESSION_PAUSE);
        state.sessionCommand=0;assert(state.farm.pause(999999));frame();frame();
        assert(same(box,state.overlays[3]) && same(control,state.overlayControls[3]));
        click();assert(state.sessionCommand==FTOOLS_SESSION_RESUME);
        state.sessionCommand=0;assert(state.farm.resume(999999));frame();
        settings.timer.opacity=0;frame();click();assert(!state.sessionCommand && state.overlayControls[3].max.x==0);
        settings.timer.opacity=1;assert(state.placement.begin(settings));frame();frame();
        click();assert(!state.sessionCommand && state.overlayControls[3].max.x==0);state.placement.cancel();
        assert(state.farm.stop(1000000,2));frame();frame();click();assert(!state.sessionCommand && state.overlayControls[3].max.x==0);
        io.DisplaySize={96,128};frame();const auto narrow=state.overlays[3];
        assert(narrow.min.x>=0 && narrow.max.x<=io.DisplaySize.x && narrow.max.y<=io.DisplaySize.y);
        ImGui::DestroyContext();
    }
}
int main() {
    farmNavigation();
    ImGui::CreateContext(); auto& io=ImGui::GetIO();
    io.DisplaySize={1280,800}; io.DeltaTime=1.f/60; io.IniFilename=nullptr; io.LogFilename=nullptr;
    io.BackendFlags|=ImGuiBackendFlags_RendererHasTextures; io.Fonts->AddFontDefault();
    Settings settings; settings.animations=false;
    UiState state;
    state.resolveItem=[](uint64_t id,std::string_view icon) {
        if(id!=42) return UiState::ItemVisual{};
        assert(icon=="test.dds");
        return UiState::ItemVisual{{},2};
    };
    auto frame=[&] {
        ImGui::NewFrame(); drawUi(settings,state,1.f/60); ImGui::Render();
        for(auto* texture:ImGui::GetPlatformIO().Textures) {
            if(texture->Status==ImTextureStatus_WantCreate || texture->Status==ImTextureStatus_WantUpdates) {
                texture->SetTexID(1); texture->SetStatus(ImTextureStatus_OK);
            } else if(texture->Status==ImTextureStatus_WantDestroy) texture->SetStatus(ImTextureStatus_Destroyed);
        }
    };
    LootChange change; change.itemId=42; change.amount=1; change.sequence=1;
    std::strcpy(change.icon.data(),"test.dds");
    assert(state.lootFeed.push(0,change));
    change.sequence=2; change.gain=false; assert(state.lootFeed.push(1,change));
    state.lootFeed.advance(2); frame(); frame();
    const auto* loot=ImGui::FindWindowByName("###loot-overlay");assert(loot);
    const auto hasIcon=std::any_of(loot->DrawList->CmdBuffer.begin(),loot->DrawList->CmdBuffer.end(),[](const ImDrawCmd& draw) {
        return draw.GetTexID()==2 && draw.ElemCount!=0;
    });
    assert(hasIcon);
    const auto bottom=state.overlays[2].max.y;
    assert(std::abs(bottom-(io.DisplaySize.y-8))<.01f);
    assert(std::abs(state.overlays[2].max.x-(io.DisplaySize.x-32))<.01f);
    assert(std::abs(state.overlayControls[2].max.y-bottom)<.01f); // header/arrow stay at the bottom
    const auto oldest=state.lootFeed[0].token,newest=state.lootFeed[1].token;
    assert(state.lootMotion[oldest%32].offset>state.lootMotion[newest%32].offset);
    change.sequence=3; change.itemId=57; change.gain=true;
    assert(state.lootFeed.push(3,change)); frame();
    assert(state.overlays[2].max.y==bottom); // grow upward without moving the bottom anchor
    const auto arrow=state.overlayControls[2];
    io.AddMousePosEvent((arrow.min.x+arrow.max.x)*.5f,(arrow.min.y+arrow.max.y)*.5f);
    io.AddMouseButtonEvent(0,true); frame(); io.AddMouseButtonEvent(0,false); frame();
    assert(settings.loot.expanded); // first ordinary click, with no Alt and no menu
    assert(!state.sessionCommand);
    // Session XP stays in the compact overlay, including recorded partial totals.
    // Six visible glyphs in "0.200 %"; an appended asterisk would add four vertices.
    state.hasData=true;state.snapshot.experiencePercent=.2;state.snapshot.penya=4280000;state.killedMobs=12;
    for(auto language:{Language::English,Language::Russian}) for(bool detailed:{false,true}) {
        settings.language=language;state.farmDetails=detailed;frame();frame();
        auto* farm=ImGui::FindWindowByName("###experience-overlay");assert(farm);
        unsigned vertices=0,moneyVertices=0,killVertices=0;
        for(const auto& vertex:farm->DrawList->VtxBuffer) if(vertex.col==IM_COL32(166,203,235,255)) {
            ++vertices;assert(vertex.pos.y>=farm->Pos.y+60 && vertex.pos.y<farm->Pos.y+84);
        }
        for(const auto& vertex:farm->DrawList->VtxBuffer) {
            if(vertex.col==IM_COL32(241,205,122,255)) ++moneyVertices;
            if(vertex.col==IM_COL32(231,237,235,255) && vertex.pos.x>farm->Pos.x+143 &&
                vertex.pos.y>=farm->Pos.y+132 && vertex.pos.y<farm->Pos.y+156) ++killVertices;
        }
        assert(vertices==24 && moneyVertices==24 && killVertices==8);
    }
    state.hasData=false;state.snapshot.experiencePercent=0;state.snapshot.penya=0;state.killedMobs=0;
    state.farmDetails=false;settings.language=Language::English;frame();frame();
    // Farm details have their own first-click control, independent of collapse.
    const auto baseFarmHeight=state.overlays[1].max.y-state.overlays[1].min.y;
    const auto details=state.farmDetailsControl;
    assert(details.max.x>details.min.x && !state.interactive);
    io.AddMousePosEvent((details.min.x+details.max.x)*.5f,(details.min.y+details.max.y)*.5f);
    io.AddMouseButtonEvent(0,true); frame(); io.AddMouseButtonEvent(0,false); frame(); frame();
    assert(state.farmDetails && settings.experience.expanded && !state.sessionCommand);
    assert(state.overlays[1].max.y-state.overlays[1].min.y>baseFarmHeight+20);
    io.AddMouseButtonEvent(0,true); frame(); io.AddMouseButtonEvent(0,false); frame(); frame();
    assert(!state.farmDetails && settings.experience.expanded);
    // Alt enables body input. A body raised by earlier interaction must not
    // cover its independent header controls, or their tooltip/click is lost.
    ImGui::BringWindowToDisplayFront(ImGui::FindWindowByName("###experience-overlay"));
    io.AddKeyEvent(ImGuiKey_LeftAlt,true); io.AddKeyEvent(ImGuiMod_Alt,true);
    frame(); frame();
    assert(ImGui::GetCurrentContext()->HoveredWindow==ImGui::FindWindowByName("###farm-details-control"));
    io.AddMouseButtonEvent(0,true); frame(); io.AddMouseButtonEvent(0,false); frame();
    assert(state.farmDetails);
    state.menu=true; frame(); frame();
    assert(ImGui::FindWindowDisplayIndex(ImGui::FindWindowByName("###ftools-menu"))>
           ImGui::FindWindowDisplayIndex(ImGui::FindWindowByName("###farm-details-control")));
    // Ordering the menu must not bury its language popup on the next frame.
    state.page=4; frame();
    auto* context=ImGui::GetCurrentContext(); auto* menu=ImGui::FindWindowByName("###ftools-menu");
    ImGuiWindow* content=nullptr;
    for(auto* window:context->Windows)
        if(window->ParentWindow==menu && std::string_view(window->Name).find("content")!=std::string_view::npos) content=window;
    assert(content);
    io.AddMousePosEvent(content->Pos.x+65,content->Pos.y+72); frame();
    io.AddMouseButtonEvent(0,true); frame(); io.AddMouseButtonEvent(0,false); frame(); frame();
    assert(!context->OpenPopupStack.empty());
    auto* popup=context->OpenPopupStack.back().Window;
    assert(popup && ImGui::FindWindowDisplayIndex(popup)>ImGui::FindWindowDisplayIndex(menu));
    io.AddKeyEvent(ImGuiKey_Escape,true); frame(); io.AddKeyEvent(ImGuiKey_Escape,false); frame();
    state.menu=false; state.farmDetails=false;
    io.AddKeyEvent(ImGuiKey_LeftAlt,false); io.AddKeyEvent(ImGuiMod_Alt,false); frame();
    assert(state.placement.begin(settings)); frame(); frame();
    const auto saved=OverlayPosition{settings.loot.x,settings.loot.y};
    const auto box=state.overlays[2];
    io.AddMousePosEvent(box.min.x+35,box.max.y-20); io.AddMouseButtonEvent(0,true); frame();
    io.AddMousePosEvent(box.min.x+50,box.max.y-60); frame();
    assert(state.placement.position(2,settings.loot).y<saved.y);
    assert(settings.loot.y==saved.y);
    state.placement.cancel(); frame();
    io.AddMousePosEvent(box.min.x+70,box.max.y-80); frame();
    assert(settings.loot.y==saved.y && settings.loot.x==saved.x);
    io.AddMouseButtonEvent(0,false); frame();
    state.menu=false;
    assert(state.farm.start(0,1) && state.farm.advance(42) && state.farm.pause(42));
    frame(); assert(state.overlays[3].max.x>state.overlays[3].min.x);
    assert(state.farm.advance(100)); frame(); assert(state.farm.seconds()==42);
    settings.timer.visible=false; frame(); assert(state.overlays[3].max.x==0);
    settings.loot.opacity=0; frame(); assert(state.overlays[2].max.x==0 && state.overlayControls[2].max.x==0);
    state.placement.begin(settings); frame(); assert(state.overlays[2].max.x>state.overlays[2].min.x);
    assert(state.farmDetailsControl.max.x==0);
    state.placement.cancel();
    settings.experience.opacity=0; frame(); assert(state.farmDetailsControl.max.x==0);
    ImGui::DestroyContext();
    timerControls();
    std::cout<<"Bottom-anchored upward feed, ordinary expand click, placement cancellation and paused timer passed\n";
}
