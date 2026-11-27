#include "ui.hpp"
#include <imgui_internal.h>
#include <cassert>
#include <iostream>
using namespace ftools;
int main() {
    ImGui::CreateContext();auto& io=ImGui::GetIO();
    io.IniFilename=nullptr;io.LogFilename=nullptr;io.DisplaySize={1280,800};io.DeltaTime=1.f/60;
    io.BackendFlags|=ImGuiBackendFlags_RendererHasTextures;io.Fonts->AddFontDefault();
    Settings settings;settings.animations=false;UiState state;state.menu=true;state.page=12;
    auto& t=state.trade;t.snapshot.status=TradeStatus::Ready;t.snapshot.character=1;t.snapshot.world=1;
    for(int i=0;i<300;++i) t.snapshot.offers.push_back({1,static_cast<std::uint32_t>(i+1),i%2 ? "Scroll":"Ticket","Seller","Shop",static_cast<std::uint64_t>(1000+i),i+1,1,-1,0});
    auto frame=[&] {
        ImGui::NewFrame();drawUi(settings,state,1.f/60);ImGui::Render();
        for(auto* texture:ImGui::GetPlatformIO().Textures) if(texture->Status==ImTextureStatus_WantCreate || texture->Status==ImTextureStatus_WantUpdates) {
            texture->SetTexID(1);texture->SetStatus(ImTextureStatus_OK);
        }
    };
    auto content=[&] {
        auto* menu=ImGui::FindWindowByName("###ftools-menu");
        for(auto* w:ImGui::GetCurrentContext()->Windows) if(w->Active && w->ParentWindow==menu)return w;
        return static_cast<ImGuiWindow*>(nullptr);
    };
    auto activate=[&](const char* id) {
        auto* w=content();assert(w);ImGui::ClearActiveID();ImGui::ActivateItemByID(ImHashStr("###control",0,w->GetID(id)));frame();frame();
    };
    for(auto language:{Language::English,Language::Russian}) {
        settings.language=language;io.DisplaySize={1280,800};state.menuSize={900,650};frame();frame();
        assert(state.page==12 && t.visible.size()==300);
        auto* table=ImGui::TableFindByID(content()->GetID("trade-results-v2"));assert(table);
        assert(table->OuterRect.GetHeight()>content()->Size.y*.75f);
        unsigned tooltipCalls=0;
        state.resolveTradeTooltip=[&](const TradeOffer& offer,std::size_t index,std::uint64_t generation) {
            assert(index<t.snapshot.offers.size() && t.snapshot.offers[index]==offer && generation==t.snapshot.generation);++tooltipCalls;
            return TradeTooltip{{{"Helmet\n",0xff008000},{"Defense 344 ~ 346\nRequired level: 105\nSet bonus (4/4): HP +15%\nSTR +1",0xff0000ff}},true};
        };
        io.AddMousePosEvent((table->Columns[1].WorkMinX+table->Columns[1].WorkMaxX)*.5f,table->InnerRect.Min.y+36);
        for(int i=0;i<40;++i)frame();
        assert(tooltipCalls==1 && t.tooltip.available);
        io.AddMousePosEvent(-100,-100);frame();
        activate("trade-filter-button");
        bool popup=false;for(auto* w:ImGui::GetCurrentContext()->Windows)if(w->Active && (w->Flags&ImGuiWindowFlags_Popup))popup=true;
        assert(popup);io.AddKeyEvent(ImGuiKey_Escape,true);frame();io.AddKeyEvent(ImGuiKey_Escape,false);frame();frame();
        auto* w=content();assert(w);
        ImGui::ActivateItemByID(w->GetID("###trade-name"));frame();frame();
        io.AddInputCharactersUTF8("Scroll");frame();frame();assert(t.visible.size()==150);
        activate("trade-reset");assert(t.visible.size()==300 && t.filter.name[0]==0);
        activate("trade-refresh");assert(t.refresh);t.refresh=false;
        t.selected=t.snapshot.offers[0];t.hasSelection=true;
        activate("trade-whisper");assert(t.whisper);t.whisper=false;
        t.loading=true;activate("trade-whisper");assert(!t.whisper);t.loading=false;
        state.page=0;frame();state.page=12;frame();assert(t.hasSelection && t.visible.size()==300);
        for(auto size:{ImVec2{1280,800},ImVec2{800,600},ImVec2{640,480},ImVec2{384,320}}) {
            io.DisplaySize=size;state.menuSize={size.x-20,size.y-20};state.menuWasOpen=false;frame();frame();
            auto* menu=ImGui::FindWindowByName("###ftools-menu");assert(menu && menu->Active);
            assert(menu->Pos.x>=0 && menu->Pos.y>=0 && menu->Pos.x+menu->Size.x<=size.x+.1f && menu->Pos.y+menu->Size.y<=size.y+.1f);
            assert(!state.sessionCommand && !state.changed);
        }
        for(auto status:{TradeStatus::Closed,TradeStatus::Unavailable,TradeStatus::Error}) {t.snapshot.status=status;frame();frame();}
        t.snapshot.status=TradeStatus::Ready;t.dirty=true;t.tooltipIndex=TradeLimit;t.hasSelection=false;
    }
    ImGui::DestroyContext();std::cout<<"Trade EN/RU navigation, input, filters, refresh, seller actions, pending isolation and viewport bounds passed\n";
}
