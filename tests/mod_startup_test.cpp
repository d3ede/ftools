#include <windows.h>
#include <filesystem>
#include <iostream>

int main() {
    wchar_t file[32768]{};
    if(!GetModuleFileNameW(nullptr,file,32768)) return 1;
    const auto dll=std::filesystem::path(file).parent_path()/L"mods"/L"FTools.dll";
    wchar_t name[80]; wsprintfW(name,L"Local\\FTools.StartupFixture.%lu",GetCurrentProcessId());
    const auto event=CreateEventW(nullptr,TRUE,FALSE,name); if(!event) return 2;
    WNDCLASSW cls{}; cls.lpfnWndProc=DefWindowProcW; cls.hInstance=GetModuleHandleW(nullptr); cls.lpszClassName=L"FToolsModStartupFixture";
    if(!RegisterClassW(&cls)) return 3;
    const auto window=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,cls.lpszClassName,L"FTools mod startup test",
        WS_POPUP|WS_VISIBLE,-32000,-32000,160,160,nullptr,nullptr,cls.hInstance,nullptr);
    if(!window) return 4;
    const auto module=LoadLibraryExW(dll.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(!module || GetModuleHandleW(L"version.dll")) return 5;
    const auto status=WaitForSingleObject(event,10000);
    FreeLibrary(module);
    const bool pinned=GetModuleHandleW(L"FTools.dll")!=nullptr;
    DestroyWindow(window); CloseHandle(event);
    if(status!=WAIT_OBJECT_0 || !pinned) return 6;
    std::cout<<"Mod DLL self-starts without version.dll, retries readiness and remains loaded until exit\n";
}
