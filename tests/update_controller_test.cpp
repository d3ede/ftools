#include "updater.hpp"
#include <cassert>
#include <chrono>
#include <fstream>
#include <iostream>
#include <windows.h>
int wmain(int argc,wchar_t** argv) {
    if(argc!=2) return 1;
    const auto root=std::filesystem::absolute(argv[1]);
    const auto backup=root/L"FTools-update"/L"rollback"/L"FTools.dll";
    if(!std::filesystem::exists(backup) || std::filesystem::file_size(root/L"FTools.dll")!=std::filesystem::file_size(backup)+1) return 2;
    ftools::Updater updater;
    updater.enableInstallation(root,true);
    updater.poll(); if(!updater.status().rollback) return 3;
    updater.rollback(ftools::Language::Russian);
    const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(15);
    bool waiting=false;
    while(std::chrono::steady_clock::now()<deadline) {
        updater.poll(); if(updater.status().state==ftools::UpdateState::Failed) return 4;
        std::ifstream state(root/L"FTools-update"/L"state.txt");
        std::string phase,version,operation; std::getline(state,phase); std::getline(state,version); std::getline(state,operation);
        state.close();
        if(phase=="RollbackReady" && operation.starts_with(std::to_string(GetCurrentProcessId())+"-")) { waiting=true; break; }
        Sleep(20);
    }
    if(!waiting) return 5;
    // The real PowerShell child must wait for this process before changing files.
    Sleep(100);
    if(std::filesystem::file_size(root/L"FTools.dll")!=std::filesystem::file_size(backup)+1) return 6;
    std::ifstream script(root/L"FTools-update"/L"worker.ps1",std::ios::binary); char bom[3]{}; script.read(bom,3);
    if(std::string(bom,3)!="\xef\xbb\xbf") return 7;
    std::cout<<"Controller started the real worker and retained the running owner's DLLs\n";
}
