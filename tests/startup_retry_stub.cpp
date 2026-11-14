#include <windows.h>
namespace { LONG calls=0,detaches=0; }
extern "C" __declspec(dllexport) DWORD WINAPI FTools_AttachToGame(void*) {
 if(InterlockedIncrement(&calls)<=2)return HRESULT_FROM_WIN32(ERROR_NOT_READY);
 if(detaches)return E_UNEXPECTED;
 wchar_t name[80]; wsprintfW(name,L"Local\\FTools.StartupFixture.%lu",GetCurrentProcessId());
 HANDLE event=OpenEventW(EVENT_MODIFY_STATE,FALSE,name);
 if(!event) return E_FAIL;
 SetEvent(event);CloseHandle(event);return S_OK;
}
extern "C" __declspec(dllexport) DWORD WINAPI FTools_DetachFromGame(void*) {InterlockedIncrement(&detaches);return S_OK;}
