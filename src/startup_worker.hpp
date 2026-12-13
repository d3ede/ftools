#pragma once
#include <windows.h>
#include <cwchar>

namespace ftools::startup {
using Entry = DWORD (WINAPI*)(void*);
inline bool gameProcess() {
    wchar_t file[32768]{};
    const auto size=GetModuleFileNameW(nullptr,file,32768);
    if(!size || size>=32768) return false;
    const auto* leaf=std::wcsrchr(file,L'\\');
    return _wcsicmp(leaf ? leaf+1 : file,L"Neuz.exe")==0;
}
inline BOOL CALLBACK findWindow(HWND window,LPARAM found) {
    DWORD pid=0; GetWindowThreadProcessId(window,&pid);
    RECT area{};
    if(pid==GetCurrentProcessId() && IsWindowVisible(window) && !GetWindow(window,GW_OWNER) &&
       GetClientRect(window,&area) && area.right>=128 && area.bottom>=128) {
        *reinterpret_cast<bool*>(found)=true; return FALSE;
    }
    return TRUE;
}
// Used by the legacy loader and the self-starting mod. Never run under loader lock.
inline DWORD attach(Entry start,Entry stop) {
    ULONGLONG deadline=0;
    for(;;) {
        bool visible=false; EnumWindows(findWindow,reinterpret_cast<LPARAM>(&visible));
        if(!visible) { deadline=0; Sleep(500); continue; }
        const auto status=static_cast<HRESULT>(start(nullptr));
        if(SUCCEEDED(status) || status==HRESULT_FROM_WIN32(ERROR_ALREADY_INITIALIZED)) return 0;
        // Login may take any amount of time. Do not detach on not-ready responses.
        if(status==HRESULT_FROM_WIN32(ERROR_NOT_READY)) { deadline=0; Sleep(1500); continue; }
        stop(nullptr);
        if(status!=HRESULT_FROM_WIN32(ERROR_TIMEOUT)) return static_cast<DWORD>(status);
        if(!deadline) deadline=GetTickCount64()+120000;
        if(GetTickCount64()>=deadline) return ERROR_TIMEOUT;
        Sleep(500);
    }
}
}
