#include <windows.h>
#include <winver.h>
#include <strsafe.h>
#include <cwchar>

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
bool targetProcess() {
    wchar_t path[MAX_PATH]{};
    const auto length=GetModuleFileNameW(nullptr,path,MAX_PATH);
    if(!length || length>=MAX_PATH) return false;
    const auto* leaf=std::wcsrchr(path,L'\\');
    return _wcsicmp(leaf ? leaf+1 : path,L"Neuz.exe")==0;
}
BOOL CALLBACK findWindow(HWND window,LPARAM found) {
    DWORD pid=0;GetWindowThreadProcessId(window,&pid);
    RECT area{};
    if(pid==GetCurrentProcessId() && IsWindowVisible(window) && !GetWindow(window,GW_OWNER) &&
       GetClientRect(window,&area) && area.right>=128 && area.bottom>=128) {
        *reinterpret_cast<bool*>(found)=true;return FALSE;
    }
    return TRUE;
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
    ULONGLONG deadline=0;
    for(;;) {
        bool visible=false;EnumWindows(findWindow,reinterpret_cast<LPARAM>(&visible));
        if(!visible) { deadline=0;Sleep(500);continue; }
        const auto status=static_cast<HRESULT>(start(nullptr));
        if(SUCCEEDED(status)) return 0;
        // Login can take any amount of time. No graphics hooks or probe device
        // exist while the native host reports that the world is not ready.
        if(status==HRESULT_FROM_WIN32(ERROR_NOT_READY)) { deadline=0;Sleep(1500);continue; }
        stop(nullptr);
        if(status!=HRESULT_FROM_WIN32(ERROR_TIMEOUT)) return static_cast<DWORD>(status);
        if(!deadline) deadline=GetTickCount64()+120000;
        if(GetTickCount64()>=deadline) return ERROR_TIMEOUT;
        Sleep(500);
    }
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
        if(targetProcess()) {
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
