#include <windows.h>
#include <winver.h>
#include <strsafe.h>
#include <cwchar>
#include "startup_worker.hpp"

namespace {
constexpr wchar_t LoaderIdentity[]=L"FTools.StartupLoader/1";
HMODULE loaderModule=nullptr,systemVersion=nullptr;
INIT_ONCE versionOnce=INIT_ONCE_STATIC_INIT;
BOOL CALLBACK loadSystemVersion(PINIT_ONCE,void*,void**) {
    wchar_t path[MAX_PATH]{};
    const auto length=GetSystemDirectoryW(path,MAX_PATH);
    if(!length || length>=MAX_PATH || FAILED(StringCchCatW(path,MAX_PATH,L"\\version.dll"))) return FALSE;
    systemVersion=LoadLibraryExW(path,nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
    return systemVersion!=nullptr;
}
DWORD WINAPI attach(void*) {
    wchar_t path[MAX_PATH]{};
    const auto length=GetModuleFileNameW(loaderModule,path,MAX_PATH);
    if(!length || length>=MAX_PATH) return ERROR_BAD_PATHNAME;
    auto* leaf=std::wcsrchr(path,L'\\');if(!leaf)return ERROR_BAD_PATHNAME;
    if(FAILED(StringCchCopyW(leaf+1,MAX_PATH-static_cast<size_t>(leaf+1-path),L"FTools.dll"))) return ERROR_BAD_PATHNAME;
    const auto library=LoadLibraryExW(path,nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(!library) return GetLastError();
    using Entry=DWORD(WINAPI*)(void*);
    const auto start=reinterpret_cast<Entry>(GetProcAddress(library,"FTools_AttachToGame"));
    const auto stop=reinterpret_cast<Entry>(GetProcAddress(library,"FTools_DetachFromGame"));
    if(!start || !stop) return ERROR_PROC_NOT_FOUND;
    return ftools::startup::attach(start,stop);
}
}
extern "C" DWORD WINAPI FTools_VerInstallFileA(DWORD flags,LPSTR source,LPSTR destination,LPSTR sourceDir,
    LPSTR destinationDir,LPSTR currentDir,LPSTR temporary,PUINT length) {
    if(!InitOnceExecuteOnce(&versionOnce,loadSystemVersion,nullptr,nullptr)) return VIF_CANNOTREADSRC;
    const auto method=reinterpret_cast<decltype(&VerInstallFileA)>(GetProcAddress(systemVersion,"VerInstallFileA"));
    return method ? method(flags,source,destination,sourceDir,destinationDir,currentDir,temporary,length) : VIF_CANNOTREADSRC;
}
extern "C" DWORD WINAPI FTools_VerInstallFileW(DWORD flags,LPWSTR source,LPWSTR destination,LPWSTR sourceDir,
    LPWSTR destinationDir,LPWSTR currentDir,LPWSTR temporary,PUINT length) {
    if(!InitOnceExecuteOnce(&versionOnce,loadSystemVersion,nullptr,nullptr)) return VIF_CANNOTREADSRC;
    const auto method=reinterpret_cast<decltype(&VerInstallFileW)>(GetProcAddress(systemVersion,"VerInstallFileW"));
    return method ? method(flags,source,destination,sourceDir,destinationDir,currentDir,temporary,length) : VIF_CANNOTREADSRC;
}
BOOL WINAPI DllMain(HINSTANCE module,DWORD reason,LPVOID) {
    if(reason==DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(module);loaderModule=module;
        if(ftools::startup::gameProcess()) {
            HMODULE pin=nullptr;
            if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,
                LoaderIdentity,&pin)) return FALSE;
            // Never wait here. The worker starts after DLL initialization has
            // released the loader lock; loading FTools and hooks happens there.
            if(const auto thread=CreateThread(nullptr,0,attach,nullptr,0,nullptr)) CloseHandle(thread);
        }
    }
    return TRUE;
}
