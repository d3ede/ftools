#include "ui.hpp"
#include <imgui_internal.h>
#include <cassert>
#include <iostream>
#include <string_view>
using namespace ftools;
int main() {
    ImGui::CreateContext();auto& io=ImGui::GetIO();io.IniFilename=nullptr;io.LogFilename=nullptr;io.DeltaTime=1.f/60;
    io.BackendFlags|=ImGuiBackendFlags_RendererHasTextures;io.Fonts->AddFontDefault();
    Settings settings;settings.animations=false;UiState state;state.menu=true;state.page=7;
    auto frame=[&] {
        ImGui::NewFrame();drawUi(settings,state,1.f/60);ImGui::Render();
        for(auto* texture:ImGui::GetPlatformIO().Textures) {
            if(texture->Status==ImTextureStatus_WantCreate || texture->Status==ImTextureStatus_WantUpdates) {
                texture->SetTexID(1);texture->SetStatus(ImTextureStatus_OK);
            } else if(texture->Status==ImTextureStatus_WantDestroy) texture->SetStatus(ImTextureStatus_Destroyed);
        }
    };
    auto checkInput=[&] {
        const auto& context=*ImGui::GetCurrentContext();
        if(context.ActiveId && context.ActiveId==context.InputTextState.ID) {
            assert(std::string_view(context.InputTextState.TextA.Data)==formatCalculation(state.calculator.expression()));
            if(state.calculator.expression().size()<25) assert(context.InputTextState.Scroll.x==0);
        }
    };
    auto key=[&](ImGuiKey key) {io.AddKeyEvent(key,true);frame();io.AddKeyEvent(key,false);frame();frame();checkInput();};
    auto ctrl=[&](ImGuiKey shortcut) {io.AddKeyEvent(ImGuiMod_Ctrl,true);key(shortcut);io.AddKeyEvent(ImGuiMod_Ctrl,false);frame();};
    auto type=[&](const char* text) {io.AddInputCharactersUTF8(text);frame();frame();checkInput();};
    auto content=[&]() {
        auto* menu=ImGui::FindWindowByName("###ftools-menu");
        for(auto* window:ImGui::GetCurrentContext()->Windows)
            if(window->ParentWindow==menu && std::string_view(window->Name).find("content")!=std::string_view::npos && window->Active) return window;
        return static_cast<ImGuiWindow*>(nullptr);
    };
    auto button=[&](const char* name) {
        auto* window=content();assert(window);
        ImGui::ActivateItemByID(ImHashStr("###control",0,window->GetID(name)));frame();frame();frame();checkInput();
    };
    auto clickAdd=[&] {
        auto* window=content();assert(window);
        const auto area=window->WorkRect;
        const float width=std::min(420.f,area.GetWidth()),cell=(width-21)/4;
        const float height=std::clamp((area.GetHeight()-84-22-12-35)/6,30.f,48.f);
        io.AddMousePosEvent(area.Min.x+(area.GetWidth()-width)/2+3*(cell+7)+cell/2,
            area.Min.y+96+4*(height+7)+height/2);frame();
        assert(ImGui::GetHoveredID()==ImHashStr("###control",0,window->GetID("add")));
        io.AddMouseButtonEvent(0,true);frame();io.AddMouseButtonEvent(0,false);frame();frame();frame();checkInput();
    };
    for(auto language:{Language::English,Language::Russian}) {
        settings.language=language;io.DisplaySize={1280,800};state.menuSize={840,520};state.menuWasOpen=false;
        ImGui::ClearActiveID();state.calculator.clear();frame();frame();frame();
        assert(state.page==7 && ImGui::GetIO().WantTextInput);
        type("123");clickAdd();type("4");key(ImGuiKey_Enter);assert(state.calculator.expression()=="127");
        button("clear");type("123");key(ImGuiKey_LeftArrow);button("add");assert(state.calculator.expression()=="12+3");
        button("clear");
        type("4564");button("add");button("multiply");button("multiply");assert(state.calculator.expression()=="4564*");
        type("2");key(ImGuiKey_Enter);assert(state.calculator.expression()=="9128");
        button("clear");type("4564+");type("-");type("*");assert(state.calculator.expression()=="4564*");
        type("2");key(ImGuiKey_Enter);assert(state.calculator.expression()=="9128");
        button("clear");type("2 + - * / 4");assert(state.calculator.expression()=="2 / 4");
        key(ImGuiKey_Enter);assert(state.calculator.expression()=="0.5");
        button("clear");type("-2*(-3)");key(ImGuiKey_Enter);assert(state.calculator.expression()=="6");
        button("clear");
        type("2+3*4");assert(state.calculator.expression()=="2+3*4");key(ImGuiKey_Enter);assert(state.calculator.expression()=="14" && state.calculator.previous=="2+3*4 =");
        type("*2");key(ImGuiKey_Enter);assert(state.calculator.expression()=="28");
        type("7");assert(state.calculator.expression()=="7");key(ImGuiKey_Backspace);assert(state.calculator.expression().empty());
        type("200+10%");type("=");assert(state.calculator.expression()=="220");
        button("clear");type("(2+3)*4");key(ImGuiKey_Enter);assert(state.calculator.expression()=="20");
        button("clear");button("seven");button("multiply");button("three");button("equals");assert(state.calculator.expression()=="21");
        button("backspace");assert(state.calculator.expression()=="2");
        button("clear");type("1/0");key(ImGuiKey_Enter);assert(state.calculator.error==CalculationError::DivisionByZero);
        key(ImGuiKey_Backspace);type("2");key(ImGuiKey_Enter);assert(state.calculator.expression()=="0.5");
        button("clear");type("1,25+2,5");key(ImGuiKey_Enter);assert(state.calculator.expression()=="3.75");
        state.page=4;frame();state.page=7;frame();frame();assert(state.calculator.expression()=="3.75");
        state.menu=false;frame();state.menu=true;frame();frame();assert(state.calculator.expression()=="3.75");
        button("clear");type("2222222");assert(state.calculator.expression()=="2222222");
        assert(std::string_view(ImGui::GetInputTextState(ImGui::GetActiveID())->TextA.Data)=="2\u00a0222\u00a0222");
        key(ImGuiKey_Home);key(ImGuiKey_RightArrow);assert(state.calculator.cursor==1);
        key(ImGuiKey_RightArrow);assert(state.calculator.cursor==2);
        key(ImGuiKey_LeftArrow);assert(state.calculator.cursor==1);
        key(ImGuiKey_Delete);assert(state.calculator.expression()=="222222");
        ctrl(ImGuiKey_Z);assert(state.calculator.expression()=="2222222");
        ctrl(ImGuiKey_Y);assert(state.calculator.expression()=="222222");
        key(ImGuiKey_Backspace);assert(state.calculator.expression()=="22222");
        button("clear");type("1");type("000");
        ctrl(ImGuiKey_Z);assert(state.calculator.expression()=="1");
        ctrl(ImGuiKey_Y);assert(state.calculator.expression()=="1000");
        ctrl(ImGuiKey_A);type("1\u202f234\u00a0567.890123+1000");
        assert(state.calculator.expression()=="1234567.890123+1000");
        key(ImGuiKey_Enter);assert(state.calculator.expression()=="1235567.890123");
        type("5");assert(state.calculator.expression()=="5");
        button("clear");
        const std::string full(CalculationLimit,'1');
        type(full.c_str());assert(state.calculator.expression()==full);
        type("1");assert(state.calculator.expression()==full && state.calculator.error==CalculationError::Limit);
        key(ImGuiKey_Backspace);assert(state.calculator.expression().size()==CalculationLimit-1);
        button("clear");
        assert(!state.sessionCommand && !state.changed && state.farm.phase()==FarmPhase::Idle);
        for(auto size:{ImVec2{800,600},ImVec2{640,480},ImVec2{384,320}}) {
            io.DisplaySize=size;state.menuSize={size.x-20,size.y-20};state.menuWasOpen=false;frame();frame();
            auto* menu=ImGui::FindWindowByName("###ftools-menu");assert(menu && menu->Active && content());
            assert(menu->Pos.x>=0 && menu->Pos.y>=0 && menu->Pos.x+menu->Size.x<=size.x+.1f && menu->Pos.y+menu->Size.y<=size.y+.1f);
            assert(!state.sessionCommand && state.page==7);
        }
    }
    ImGui::DestroyContext();
    std::cout<<"Calculator keyboard, keypad, editing, errors, languages, persistence and viewport isolation passed\n";
}
