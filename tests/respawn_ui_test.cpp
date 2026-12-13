#include "ui.hpp"
#include "mouse_ownership.hpp"
#include <imgui_internal.h>
#include <cassert>
#include <iostream>

int main() {
    using namespace ftools;ImGui::CreateContext();auto& io=ImGui::GetIO();io.IniFilename=io.LogFilename=nullptr;
    io.DisplaySize={1280,800};io.DeltaTime=1.f/60;io.BackendFlags|=ImGuiBackendFlags_RendererHasTextures;io.Fonts->AddFontDefault();
    Settings s;s.animations=false;UiState u;u.respawnResources=true;u.respawnNowMs=1000;
    const auto frame=[&] {
        ImGui::NewFrame();drawUi(s,u,io.DeltaTime);ImGui::Render();
        for(auto* t:ImGui::GetPlatformIO().Textures)if(t->Status==ImTextureStatus_WantCreate || t->Status==ImTextureStatus_WantUpdates){t->SetTexID(1);t->SetStatus(ImTextureStatus_OK);}
    };
    const auto width=[&]{return u.overlays[4].max.x-u.overlays[4].min.x;};
    const auto rows=[&]() {
        const auto* parent=ImGui::FindWindowByName("###boss-overlay");
        for(auto* child:ImGui::GetCurrentContext()->Windows)if(child->Active && child->ParentWindow==parent)return child;
        return static_cast<ImGuiWindow*>(nullptr);
    };
    for(auto language:{Language::English,Language::Russian}) {
        u.respawns={};u.menu=true;s.language=language;frame();frame();
        assert(width()==u.overlays[0].max.x-u.overlays[0].min.x);u.menu=false;
        u.respawns={};u.respawnNowMs=1000;
        assert(u.respawns.add({{1,23,1,10,10,1000},"Boss",{},2101,0}));
        s.language=language;frame();frame();
        const float singleHeight=u.overlays[4].max.y-u.overlays[4].min.y;
        auto respawned=u.respawns.entries.front();respawned.death.actor=900;
        respawned.death.atMs=respawned.dueMs-13000;u.respawnNowMs=respawned.death.atMs;
        assert(u.respawns.add(respawned));frame();frame();
        assert(u.respawns.entries.size()==1 && u.overlays[4].max.y-u.overlays[4].min.y==singleHeight);
        const float compact=width(),right=u.overlays[4].max.x;
        assert(compact==u.overlays[0].max.x-u.overlays[0].min.x);
        assert(u.respawns.add({{2,1182,1,10,10,1000},"Chief",{},26100,0}));
        u.respawns.entries[0].name="Ancient Guardian of the Forgotten Kingdom and its Gates";
        frame();frame();const float expanded=width();assert(expanded>compact && u.overlays[4].max.x==right);
        auto* parent=ImGui::FindWindowByName("###boss-overlay");
        for(auto* child:ImGui::GetCurrentContext()->Windows)if(child->Active && child->ParentWindow==parent)assert(!child->ScrollbarY);
        auto* font=ImGui::GetFont();
        const float name=font->CalcTextSizeA(13,10000,0,u.respawns.entries[0].name.c_str()).x;
        const auto time=respawnTime(u.respawns.entries[0].dueMs,u.respawnNowMs);
        const float timer=font->CalcTextSizeA(13,10000,0,time.c_str()).x;
        assert(expanded>=name+timer+66);
        s.bossesIcons=false;frame();frame();assert(width()<expanded);s.bossesIcons=true;
        u.respawns.entries[0].name="Boss";frame();frame();assert(width()==compact);
        for(unsigned i=3;i<=16;++i)assert(u.respawns.add({{i,23+i,1,10,10,1000},"A very long giant monster name / Вождь Бубон",{},2100+i,0}));
        s.language=language;frame();frame();
        const auto box=u.overlays[4];assert(box.min.x>io.DisplaySize.x/2 && box.max.x<=io.DisplaySize.x);
        assert(std::abs(box.min.y-u.overlays[0].min.y)<.01f);assert(box.max.y<=io.DisplaySize.y);
        // The native host routes wheels over a scrollable list, but leaves ordinary
        // row clicks and wheel zoom outside it with the game.
        auto* list=rows();assert(list && list->ScrollMax.y>0 && list->ScrollbarY && !u.interactive);
        const ImVec2 rowPoint{list->Pos.x+50,list->Pos.y+25};
        assert(!u.overlayInputAt(rowPoint.x,rowPoint.y,false));
        assert(u.overlayInputAt(rowPoint.x,rowPoint.y,false,true));
        io.AddMousePosEvent(rowPoint.x,rowPoint.y);frame();
        const float initialScroll=list->Scroll.y;
        io.AddMouseWheelEvent(0,-2);frame();frame();assert(list->Scroll.y>initialScroll);
        const float scrolled=list->Scroll.y;
        io.AddMousePosEvent(5,5);frame();
        assert(!u.overlayInputAt(5,5,false,true));frame();assert(list->Scroll.y==scrolled);
        // A move and first press can arrive together; no hover/Alt warm-up.
        ImGui::SetScrollY(list,0);frame();frame();
        const auto bar=u.bossScrollbarControl;
        const ImVec2 thumb{(bar.min.x+bar.max.x)*.5f,bar.min.y+12};
        MouseOwnership mouse;
        assert(mouse.press(1,u.overlayInputAt(thumb.x,thumb.y,false)));
        u.overlayMouseCapture=mouse.captured();io.AddMousePosEvent(thumb.x,thumb.y);io.AddMouseButtonEvent(0,true);frame();
        io.AddMousePosEvent(thumb.x,bar.max.y-12);frame();frame();assert(list->Scroll.y>0);
        assert(mouse.pointer(u.overlayInputAt(5,5,false)));
        io.AddMousePosEvent(5,5);frame();
        assert(mouse.release(1));u.overlayMouseCapture=mouse.captured();io.AddMouseButtonEvent(0,false);frame();
        assert(!mouse.captured());
        // Crossing the scrollbar cannot steal a drag that began in the game.
        assert(!mouse.press(1,false));assert(!mouse.pointer(u.overlayInputAt(thumb.x,thumb.y,false)));
        assert(!mouse.release(1));
        // The boss header also moves without Alt and retains ownership off-header.
        const auto header=u.bossHeaderControl;const ImVec2 grip{header.min.x+30,(header.min.y+header.max.y)*.5f};
        const auto original=u.overlays[4];u.changed=false;
        assert(mouse.press(1,u.overlayInputAt(grip.x,grip.y,false)));
        u.overlayMouseCapture=mouse.captured();io.AddMousePosEvent(grip.x,grip.y);io.AddMouseButtonEvent(0,true);frame();
        io.AddMousePosEvent(grip.x-80,grip.y+40);frame();frame();
        assert(u.changed && !s.bossesFollowDamage && u.overlays[4].min.x<original.min.x);
        assert(mouse.release(1));u.overlayMouseCapture=false;io.AddMouseButtonEvent(0,false);frame();
        s.bosses=Settings{}.bosses;s.bossesFollowDamage=true;frame();frame();
        assert(!u.overlayInputAt(u.overlays[0].min.x+20,u.overlays[0].min.y+14,false));
        assert(u.overlayInputAt(u.overlays[0].min.x+20,u.overlays[0].min.y+14,true));
        const auto arrow=u.overlayControls[4];io.AddMousePosEvent((arrow.min.x+arrow.max.x)/2,(arrow.min.y+arrow.max.y)/2);
        frame();io.AddMouseButtonEvent(0,true);frame();io.AddMouseButtonEvent(0,false);frame();frame();
        assert(!s.bosses.expanded && u.overlays[4].max.y-u.overlays[4].min.y<30);
        assert(width()==compact);
        assert(u.bossScrollArea.max.x==0 && u.bossScrollbarControl.max.x==0);
        io.AddMouseButtonEvent(0,true);frame();io.AddMouseButtonEvent(0,false);frame();assert(s.bosses.expanded);
        u.menu=true;u.page=3;frame();frame();
        u.menu=false;frame();
    }
    s.bosses.visible=false;frame();assert(u.overlays[4].max.x==0);
    assert(u.bossHeaderControl.max.x==0 && u.bossScrollArea.max.x==0 && u.bossScrollbarControl.max.x==0);
    assert(u.placement.begin(s));frame();assert(u.overlays[4].max.x>0);u.placement.move(4,{.8f,.3f});
    assert(u.placement.apply(s) && !s.bossesFollowDamage && s.bosses.x==.8f && s.bosses.y==.3f);
    s.bosses.visible=true;s.bosses.expanded=true;s.scale=1.4f;io.DisplaySize={384,320};frame();frame();
    assert(u.overlays[4].min.x>=0 && u.overlays[4].max.x<=384 && u.overlays[4].min.y>=0 && u.overlays[4].max.y<=320);
    u.respawns.entries[0].name=std::string(256,'W');frame();frame();assert(width()==368);
    assert(u.overlays[4].min.x>=0 && u.overlays[4].max.x<=384);
    s.bosses.opacity=0;frame();assert(u.overlays[4].max.x==0);
    s.bosses.opacity=.4f;s.bosses.visible=true;s.bosses.expanded=true;s.bossesIcons=true;
    u.resolveMonsterIcon=[](const MonsterIcon&){return ImTextureID{0x7441};};frame();frame();
    bool portrait=false;
    for(auto* list:ImGui::GetDrawData()->CmdLists)for(const auto& command:list->CmdBuffer)if(command.GetTexID()==0x7441){
        portrait=command.ElemCount>0;
        for(unsigned n=0;n<command.ElemCount;++n){const auto alpha=list->VtxBuffer[list->IdxBuffer[command.IdxOffset+n]+command.VtxOffset].col>>24;
            assert(alpha>0 && alpha<=103);}
    }
    assert(portrait);
    io.DisplaySize={1280,800};s.scale=1;s.bosses.opacity=1;s.animations=true;s.bosses.expanded=true;
    u.respawns.entries.resize(1);u.respawns.entries[0].name="Boss";u.bossExpand=1;frame();
    const auto height=[&]{return u.overlays[4].max.y-u.overlays[4].min.y;};
    const float full=height();s.bosses.expanded=false;frame();const float first=height();
    assert(first>29 && first<full);frame();assert(height()<first && height()>29);
    for(int n=0;n<60;++n)frame();assert(height()==29);
    s.bosses.expanded=true;frame();assert(height()>29 && height()<full);
    s.animations=false;frame();assert(height()==full);s.bosses.expanded=false;frame();assert(height()==29);
    s.bosses.expanded=true;u.respawns.channel({1,1,1});u.respawns.entries.clear();
    auto channelEntry=RespawnEntry{{1,23,1,10,10,1000,{1,1,1}},"Boss",{},2100,0};assert(u.respawns.add(channelEntry));
    for(auto language:{Language::English,Language::Russian}) {
        s.language=language;u.menu=false;frame();frame();assert(width()>=286 && u.overlays[4].max.x<=io.DisplaySize.x);
        u.respawns.channel({1,2,2});frame();assert(u.overlays[4].max.x==0);
        u.respawns.channel({1,1,1});frame();assert(u.overlays[4].max.x>0 && u.respawns.entries.size()==1);
    }
    ImGui::DestroyContext();std::cout<<"Boss overlay adaptive widths, EN/RU bounds, alignment, collapse, visibility and placement passed\n";
}
