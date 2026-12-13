#include "ui.hpp"
#include <imgui_internal.h>
#include <cassert>
#include <iostream>
using namespace ftools;
int main() {
    ImGui::CreateContext(); auto& io=ImGui::GetIO();
    io.DisplaySize={1280,800}; io.DeltaTime=1.f/60; io.IniFilename=nullptr; io.LogFilename=nullptr;
    io.BackendFlags|=ImGuiBackendFlags_RendererHasTextures; io.Fonts->AddFontDefault();
    Settings settings; settings.animations=false;
    UiState state; state.menu=true;
    auto frame=[&] {
        ImGui::NewFrame(); drawUi(settings,state,1.f/60); ImGui::Render();
        for(auto* texture:ImGui::GetPlatformIO().Textures) {
            if(texture->Status==ImTextureStatus_WantCreate || texture->Status==ImTextureStatus_WantUpdates) {
                texture->SetTexID(1); texture->SetStatus(ImTextureStatus_OK);
            } else if(texture->Status==ImTextureStatus_WantDestroy) texture->SetStatus(ImTextureStatus_Destroyed);
        }
    };
    auto popup=[&]() { return ImGui::FindWindowByName("###ftools-updates"); };
    auto escape=[&] { io.AddKeyEvent(ImGuiKey_Escape,true); frame(); io.AddKeyEvent(ImGuiKey_Escape,false); frame(); };
    for(auto language:{Language::English,Language::Russian}) for(auto size:{ImVec2{1280,800},ImVec2{640,480},ImVec2{384,320}}) {
        settings.language=language; io.DisplaySize=size;
        for(auto status:{UpdateState::Unconfigured,UpdateState::Idle,UpdateState::Checking,UpdateState::Current,UpdateState::Available,UpdateState::Failed,
            UpdateState::Downloading,UpdateState::Ready,UpdateState::Installing,UpdateState::Installed,UpdateState::RollbackReady,UpdateState::Restored}) {
            state.update={status,status==UpdateState::Failed ? UpdateError::Manifest : UpdateError::None,{}};
            if(status==UpdateState::Available || status==UpdateState::Current)
                state.update.release={"t10","https://example/archive.zip",std::string(64,'a'),std::string(1800,'x'),"Описание обновления. "+std::string(1800,'x'),1024};
            state.openUpdates=true; frame(); frame();
            assert(popup() && popup()->Active);
            auto* window=popup();
            assert(window->Pos.x>=0 && window->Pos.y>=0 && window->Pos.x+window->Size.x<=size.x && window->Pos.y+window->Size.y<=size.y);
            assert(!state.sessionCommand && !state.checkUpdates && !state.changed);
            ImGui::ActivateItemByID(ImHashStr("###control",0,window->GetID("check-updates")));
            frame();
            const bool busy=status==UpdateState::Checking || status==UpdateState::Downloading || status==UpdateState::Ready ||
                status==UpdateState::RollbackReady || status==UpdateState::Installing;
            assert(state.checkUpdates==(status!=UpdateState::Unconfigured && !busy));
            state.checkUpdates=false;
            escape(); assert(ImGui::GetCurrentContext()->OpenPopupStack.empty());
            frame(); assert(!popup()->Active); // a dismissed version never reopens every frame
        }
    }
    io.DisplaySize={1280,800}; state.update={}; state.openUpdates=true; frame(); frame();
    // Changing language keeps the same popup ID and does not change preferences.
    settings.language=Language::English; frame(); assert(popup()->Active);
    state.menu=false; frame(); frame(); assert(!popup()->Active);
    state.update.state=UpdateState::Available; state.update.release.version="t11"; frame();
    assert(!popup()->Active); // never interrupt gameplay with an update dialog
    state.menu=true; frame(); frame(); assert(popup()->Active);
    escape(); frame(); assert(!popup()->Active);
    state.update={UpdateState::Available,UpdateError::None,{}}; state.update.canInstall=true;
    state.openUpdates=true; frame(); frame();
    auto activate=[&](const char* id) { ImGui::ActivateItemByID(ImHashStr("###control",0,popup()->GetID(id))); frame(); };
    state.saveError=true; frame(); activate("download-update"); assert(!state.installUpdate);
    state.saveError=false; frame(); activate("download-update"); assert(state.installUpdate); state.installUpdate=false;
    state.update.state=UpdateState::Ready; frame(); frame(); activate("exit-for-update"); assert(state.exitForUpdate); state.exitForUpdate=false;
    state.update.state=UpdateState::Current; state.update.rollback=true; frame(); activate("rollback-update"); assert(state.rollbackUpdate);
    state.rollbackUpdate=false;
    for(auto language:{Language::English,Language::Russian}) {
        settings.language=language; state.update.modLayout=true; state.update.canInstall=false;
        state.update.state=UpdateState::Available; state.openUpdates=true; frame(); frame();
        activate("download-update"); activate("rollback-update");
        assert(!state.installUpdate && !state.rollbackUpdate);
        activate("check-updates"); assert(state.checkUpdates); state.checkUpdates=false;
        escape();
    }
    ImGui::DestroyContext();
    std::cout<<"Update dialog states, languages, viewport bounds, dismissal and gameplay isolation passed\n";
}
