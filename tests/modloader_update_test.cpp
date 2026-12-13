// Optional interoperability test compiled against an explicit loader checkout.
#include "updates.hpp"
#include "version.hpp"
#include "update_channel.hpp"
#include <cassert>
#include <fstream>
#include <iostream>

using namespace modloader;
using namespace modloader::updates;
namespace {
Bytes read(const fs::path& file) {
    std::ifstream input(file,std::ios::binary); assert(input);
    return {std::istreambuf_iterator<char>(input),{}};
}
void write(const fs::path& file,const Bytes& data) {
    fs::create_directories(file.parent_path());
    std::ofstream out(file,std::ios::binary); assert(out);
    out.write(reinterpret_cast<const char*>(data.data()),data.size()); assert(out);
}
}
int main(int argc,char** argv) {
    assert(argc==4);
    const auto dll=read(argv[1]),feed=read(argv[2]);
    const auto manifest=parseManifest(feed);
    assert(x86Dll(dll) && manifest.size==dll.size() && manifest.hash==sha256(dll));
    assert(manifest.build==ftools::ReleaseBuild);
    const auto label=std::string(ftools::Version);
    const std::string url="https://github.com/d3ede/ftools/releases/download/"+label+"/FTools-"+label+".dll";
    assert(manifest.url==std::wstring(url.begin(),url.end()));
    const auto module=LoadLibraryW(fs::absolute(argv[1]).c_str()); assert(module);
    const auto info=describe(module); FreeLibrary(module);
    assert(info.build==manifest.build && info.manifest==ftools::ModloaderUpdateManifestUrl);

    const auto root=fs::absolute(argv[3]),mod=root/L"mods"/L"FTools.dll",state=root/L"mods"/L".updates"/L"FTools.dll";
    assert(!fs::exists(root));
    // Model a preceding enrolled release with different bytes, without running it.
    auto old=dll; old.push_back(42); write(mod,old);
    const Bytes sentinel{'k','e','e','p'};
    for(auto name:{L"d3d9.dll",L"mods/FENB.dll",L"FENB.ini",L"user-data/settings.ini",L"mods/FTools-skins/gold/local.tga",L"mods/FTools-notices/LICENSE"})
        write(root/name,sentinel);
    unsigned calls=0;
    const Fetch fetch=[&](const std::wstring& target,size_t limit) {
        ++calls;
        if(target==info.manifest) {assert(limit>=feed.size()); return feed;}
        assert(target==manifest.url && limit==dll.size()); return dll;
    };
    {
        Updater updater(root,fetch); updater.enroll(mod,info); updater.run();
        assert(!updater.active() && !calls && !fs::exists(state));
    }
    write(root/L"flyff-modloader.updates",{});
    {
        Updater updater(root,fetch); assert(updater.active());
        updater.enroll(mod,info); updater.run();
        assert(calls==1 && !fs::exists(state/L"pending.ini")); // no same-build update
    }
    {
        Updater updater(root,fetch);
        updater.enroll(mod,{info.build-1,info.manifest}); updater.run();
        assert(calls==3 && read(mod)==old && read(state/L"candidate.bin")==dll);
    }
    write(root/L"mods/FTools.dll.updates-disabled",{});
    {Updater updater(root,fetch); updater.prepare(mod); assert(read(mod)==old);}
    fs::remove(root/L"mods/FTools.dll.updates-disabled");
    fs::remove(root/L"flyff-modloader.updates");
    {Updater updater(root,fetch); updater.prepare(mod); assert(read(mod)==old);}
    write(root/L"flyff-modloader.updates",{});
    {
        Updater updater(root,fetch); updater.prepare(mod);
        assert(read(mod)==dll && read(state/L"previous.dll")==old && !fs::exists(state/L"pending.ini"));
    }
    const auto installed=LoadLibraryW(mod.c_str()); assert(installed);
    assert(describe(installed).build==info.build); FreeLibrary(installed);
    for(auto name:{L"d3d9.dll",L"mods/FENB.dll",L"FENB.ini",L"user-data/settings.ini",L"mods/FTools-skins/gold/local.tga",L"mods/FTools-notices/LICENSE"})
        assert(read(root/name)==sentinel);
    std::cout<<"FTools DLL/feed with actual loader: enrollment, same-build skip, opt-outs, staging, restart replacement, backup and preserved files passed\n";
}
