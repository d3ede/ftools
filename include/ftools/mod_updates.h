#pragma once
#include <windows.h>
#include <stdint.h>

// flyff-modloader f2 optional update ABI v1. No loader implementation is linked.
// Contract: https://github.com/d3ede/flyff-modloader/blob/main/docs/UPDATES.md
#define FLYFF_MOD_UPDATE_ABI_V1 1u
typedef struct FlyffModUpdateInfoV1 {
    uint32_t size;
    uint32_t abi;
    uint64_t build;
    wchar_t manifestUrl[2048];
} FlyffModUpdateInfoV1;
typedef BOOL (WINAPI *FlyffModGetUpdateInfoV1)(FlyffModUpdateInfoV1* info);
#ifdef __cplusplus
static_assert(sizeof(FlyffModUpdateInfoV1)==4112,"Unexpected update ABI layout");
#endif
