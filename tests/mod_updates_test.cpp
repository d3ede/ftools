#include <ftools/mod_updates.h>
#include "update_channel.hpp"
#include "version.hpp"
#include <cassert>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <string_view>

int main(int argc,char** argv) {
    assert(argc==2);
    const auto module=LoadLibraryW(std::filesystem::absolute(argv[1]).c_str());
    assert(module);
    const auto describe=reinterpret_cast<FlyffModGetUpdateInfoV1>(GetProcAddress(module,"FlyffMod_GetUpdateInfo"));
    assert(describe && !describe(nullptr));
    FlyffModUpdateInfoV1 info{};
    info.size=sizeof(info); info.abi=FLYFF_MOD_UPDATE_ABI_V1;
    auto invalid=info; --invalid.size; auto before=invalid;
    assert(!describe(&invalid) && !std::memcmp(&before,&invalid,sizeof(invalid)));
    invalid=info; ++invalid.abi; before=invalid;
    assert(!describe(&invalid) && !std::memcmp(&before,&invalid,sizeof(invalid)));
    assert(describe(&info)==!ftools::Unreleased);
    if(!ftools::Unreleased) {
        assert(info.size==sizeof(info) && info.abi==FLYFF_MOD_UPDATE_ABI_V1);
        assert(info.build==ftools::ReleaseBuild);
        assert(std::wstring_view(info.manifestUrl)==ftools::ModloaderUpdateManifestUrl);
    }
    FreeLibrary(module);
    std::cout<<"Actual DLL modloader update export, ABI rejection, release counter and endpoint passed\n";
}
