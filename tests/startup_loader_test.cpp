#include <windows.h>
#include <cassert>
#include <filesystem>
#include <iostream>
#include "startup_readiness.hpp"
int wmain(int argc,wchar_t** argv) {
    assert(argc==2);
    ftools::source::Sample sample;
    assert(!ftools::startupReady(ftools::source::Status::Waiting,sample));
    sample.characterId=42;sample.level=20;sample.xpForLevel=1000;sample.xpIntoLevel=10;
    assert(!ftools::startupReady(ftools::source::Status::Ok,sample)); // character selection/loading has no world HUD
    sample.hud={1920,1080,332,952,true};
    assert(ftools::startupReady(ftools::source::Status::Ok,sample));
    assert(!ftools::startupReady(ftools::source::Status::Unstable,sample));
    sample.characterId=0;assert(!ftools::startupReady(ftools::source::Status::Ok,sample));
    sample.characterId=42;sample.hud.leftBottom=100;
    assert(!ftools::startupReady(ftools::source::Status::Ok,sample));
    const auto path=std::filesystem::absolute(argv[1]);
    const auto loader=LoadLibraryExW(path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
    assert(loader);
    const auto kernel=GetModuleHandleW(L"kernelbase.dll");assert(kernel);
    const char* names[]={"GetFileVersionInfoA","GetFileVersionInfoByHandle","GetFileVersionInfoExA","GetFileVersionInfoExW",
        "GetFileVersionInfoSizeA","GetFileVersionInfoSizeExA","GetFileVersionInfoSizeExW","GetFileVersionInfoSizeW","GetFileVersionInfoW",
        "VerFindFileA","VerFindFileW","VerInstallFileA","VerInstallFileW","VerLanguageNameA","VerLanguageNameW","VerQueryValueA","VerQueryValueW"};
    for(unsigned i=0;i<17;++i) {
        const auto function=GetProcAddress(loader,names[i]);assert(function);
        assert(function==GetProcAddress(loader,MAKEINTRESOURCEA(i+1)));
        if(i!=11 && i!=12) assert(function==GetProcAddress(kernel,names[i]));
    }
    // Unsupported hosts merely receive version API forwarding, never FTools.
    assert(!GetModuleHandleW(L"FTools.dll"));
    FreeLibrary(loader);
    std::cout<<"Version forwarding, ordinals and unsupported-host isolation passed\n";
}
