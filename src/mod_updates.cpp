#include <ftools/mod_updates.h>
#include "update_channel.hpp"
#include "version.hpp"
#include <algorithm>
#include <iterator>

// Queried on the loader worker after LoadLibrary, never from DllMain.
extern "C" BOOL WINAPI FlyffMod_GetUpdateInfo(FlyffModUpdateInfoV1* info) {
    if(!info || info->size!=sizeof(*info) || info->abi!=FLYFF_MOD_UPDATE_ABI_V1 || ftools::Unreleased)
        return FALSE;
    static_assert(std::size(ftools::ModloaderUpdateManifestUrl)<=std::size(FlyffModUpdateInfoV1{}.manifestUrl));
    info->build=ftools::ReleaseBuild;
    std::copy(std::begin(ftools::ModloaderUpdateManifestUrl),std::end(ftools::ModloaderUpdateManifestUrl),info->manifestUrl);
    return TRUE;
}
