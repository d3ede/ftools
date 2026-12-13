#include "mod_startup.hpp"
#include "startup_worker.hpp"
#include <ftools/game_host.h>

namespace {
DWORD WINAPI attachMod(void*) {
    return ftools::startup::attach(FTools_AttachToGame,FTools_DetachFromGame);
}
}
bool ftools::startModLoader(HINSTANCE module) {
    if(!startup::gameProcess()) return true;
    wchar_t file[32768]{};
    const auto size=GetModuleFileNameW(module,file,32768);
    if(!size || size>=32768) return false;
    auto* leaf=std::wcsrchr(file,L'\\'); if(!leaf) return true;
    *leaf=L'\0'; leaf=std::wcsrchr(file,L'\\');
    if(!leaf || _wcsicmp(leaf+1,L"mods")!=0) return true;
    HMODULE pinned=nullptr;
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,
        reinterpret_cast<LPCWSTR>(&attachMod),&pinned)) return false;
    // The thread starts after DLL initialization releases the loader lock.
    const auto worker=CreateThread(nullptr,0,attachMod,nullptr,0,nullptr);
    if(!worker) return false;
    CloseHandle(worker); return true;
}
