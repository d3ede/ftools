#include "mod_startup.hpp"
BOOL WINAPI DllMain(HINSTANCE module,DWORD reason,LPVOID) {
    if(reason==DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(module);
        return ftools::startModLoader(module) ? TRUE : FALSE;
    }
    return TRUE;
}
