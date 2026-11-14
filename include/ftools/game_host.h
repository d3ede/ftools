#pragma once
#include "api.h"
// Explicit developer/native-host entry points, outside the Windows loader lock.
// Null argument only. Return an HRESULT encoded in DWORD. They are compatible
// with a Windows thread entry point; normal embedding hosts need not call them.
FTOOLS_API DWORD WINAPI FTools_AttachToGame(void* reserved);
FTOOLS_API DWORD WINAPI FTools_DetachFromGame(void* reserved);
