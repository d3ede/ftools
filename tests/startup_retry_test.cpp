#include <windows.h>
#include <winver.h>
#include <iostream>
int main() {
 wchar_t name[80];wsprintfW(name,L"Local\\FTools.StartupFixture.%lu",GetCurrentProcessId());
 HANDLE event=CreateEventW(nullptr,TRUE,FALSE,name);if(!event)return 1;
 WNDCLASSW cls{};cls.lpfnWndProc=DefWindowProcW;cls.hInstance=GetModuleHandleW(nullptr);cls.lpszClassName=L"FToolsStartupFixture";
 if(!RegisterClassW(&cls))return 2;
 HWND window=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,cls.lpszClassName,L"FTools startup test",WS_POPUP|WS_VISIBLE,-32000,-32000,160,160,nullptr,nullptr,cls.hInstance,nullptr);
 if(!window)return 3;
 wchar_t system[MAX_PATH];GetSystemDirectoryW(system,MAX_PATH);lstrcatW(system,L"\\kernelbase.dll");DWORD ignored=0;
 if(!GetFileVersionInfoSizeW(system,&ignored))return 4;
 const auto result=WaitForSingleObject(event,10000);
 DestroyWindow(window);CloseHandle(event);
 if(result!=WAIT_OBJECT_0 || !GetModuleHandleW(L"FTools.dll"))return 5;
 std::cout<<"Import-time startup retries not-ready responses without detaching and attaches after readiness\n";
}
