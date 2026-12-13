#pragma once
#include <windows.h>
namespace ftools {
// DllMain entry: start only when Neuz.exe loads this module directly from mods/.
bool startModLoader(HINSTANCE module);
}
