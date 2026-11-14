#include "sources/client_source.hpp"
#include <windows.h>
#include <tlhelp32.h>
#include <filesystem>
#include <iostream>
#include <cwchar>

namespace {
struct Handle{HANDLE value=nullptr;~Handle(){if(value && value!=INVALID_HANDLE_VALUE)CloseHandle(value);}};
std::uintptr_t remoteModule(DWORD pid,const wchar_t* name,bool fullPath=false) {
    Handle snapshot;snapshot.value=CreateToolhelp32Snapshot(TH32CS_SNAPMODULE|TH32CS_SNAPMODULE32,pid);
    if(snapshot.value==INVALID_HANDLE_VALUE)return 0;
    MODULEENTRY32W entry{};entry.dwSize=sizeof entry;
    if(Module32FirstW(snapshot.value,&entry))do{
        if(!_wcsicmp(fullPath?entry.szExePath:entry.szModule,name))return reinterpret_cast<std::uintptr_t>(entry.modBaseAddr);
    }while(Module32NextW(snapshot.value,&entry));
    return 0;
}
std::uintptr_t systemFunction(DWORD pid,const char* name) {
    auto function=GetProcAddress(GetModuleHandleW(L"kernel32.dll"),name);
    HMODULE module=nullptr;
    if(!function || !GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCWSTR>(function),&module))return 0;
    wchar_t path[32768]{};GetModuleFileNameW(module,path,32768);
    const auto remote=remoteModule(pid,std::filesystem::path(path).filename().c_str());
    return remote?remote+reinterpret_cast<std::uintptr_t>(function)-reinterpret_cast<std::uintptr_t>(module):0;
}
bool call(HANDLE process,std::uintptr_t address,void* argument,DWORD& result) {
    if(!address)return false;
    Handle thread;thread.value=CreateRemoteThread(process,nullptr,0,reinterpret_cast<LPTHREAD_START_ROUTINE>(address),argument,0,nullptr);
    return thread.value && WaitForSingleObject(thread.value,15000)==WAIT_OBJECT_0 && GetExitCodeThread(thread.value,&result);
}
}
int wmain(int argc,wchar_t** argv) {
    if(argc!=4)return 2;
    const bool attach=std::wcscmp(argv[1],L"attach")==0;
    if(!attach && std::wcscmp(argv[1],L"detach")!=0)return 2;
    wchar_t* end=nullptr;const DWORD pid=std::wcstoul(argv[2],&end,10);if(!pid || !end || *end)return 2;
    const auto path=std::filesystem::absolute(argv[3]).lexically_normal();
    auto module=remoteModule(pid,path.c_str(),true);
    if(attach) {
        ftools::source::Reader guard;
        if(guard.connect(pid)!=ftools::source::Status::Ok)return 4;
    } else if(!module)return 5;
    Handle process;
    process.value=OpenProcess(PROCESS_CREATE_THREAD|PROCESS_QUERY_INFORMATION|PROCESS_VM_READ|PROCESS_VM_WRITE|PROCESS_VM_OPERATION,FALSE,pid);
    if(!process.value)return 6;
    DWORD result=0;
    if(attach && !module) {
        const auto bytes=(path.native().size()+1)*sizeof(wchar_t);
        void* remote=VirtualAllocEx(process.value,nullptr,bytes,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE);if(!remote)return 7;
        SIZE_T written=0;
        if(!WriteProcessMemory(process.value,remote,path.c_str(),bytes,&written) || written!=bytes) {
            VirtualFreeEx(process.value,remote,0,MEM_RELEASE);return 8;
        }
        if(!call(process.value,systemFunction(pid,"LoadLibraryW"),remote,result))return 9;
        VirtualFreeEx(process.value,remote,0,MEM_RELEASE);
        if(!result)return 10;
        module=result;
    }
    const auto local=LoadLibraryExW(path.c_str(),nullptr,DONT_RESOLVE_DLL_REFERENCES);if(!local)return 11;
    const auto function=GetProcAddress(local,attach?"FTools_AttachToGame":"FTools_DetachFromGame");
    const auto rva=reinterpret_cast<std::uintptr_t>(function)-reinterpret_cast<std::uintptr_t>(local);FreeLibrary(local);
    if(!function || !call(process.value,module+rva,nullptr,result))return 12;
    // The DLL pins itself before installing native hooks. Detach restores the
    // functions but retains code/trampolines until game exit for in-flight calls.
    std::cout<<"{\"hresult\":"<<result<<"}\n";
    return FAILED(static_cast<HRESULT>(result))?14:0;
}
