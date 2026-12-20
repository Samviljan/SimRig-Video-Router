// SPDX-License-Identifier: GPL-3.0-only
// Windows-only smoke test: same-process loading, hidden configuration window,
// start/stop lifecycle and worker restart. It does not activate GPU capture.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <iostream>
#include <string>
#include <vector>
int wmain(int argc,wchar_t**argv){
    if(argc!=2)return 1;
    auto lib=LoadLibraryW(argv[1]);if(!lib){std::cerr<<"Load failed "<<GetLastError()<<"\n";return 2;}
    auto proc=[&](const char*n){auto f=GetProcAddress(lib,n);if(!f)f=GetProcAddress(lib,(std::string("_")+n).c_str());return f;};
    using Init=int(__cdecl*)();using Stop=void(__cdecl*)();using Read=int(__cdecl*)(wchar_t*,int);using Cmd=int(__cdecl*)(const wchar_t*,int);
    auto init=reinterpret_cast<Init>(proc("SVR_Initialize"));auto stop=reinterpret_cast<Stop>(proc("SVR_Shutdown"));
    auto read=reinterpret_cast<Read>(proc("SVR_GetState"));auto cmd=reinterpret_cast<Cmd>(proc("SVR_Command"));
    if(!init||!stop||!read||!cmd)return 3;
    std::vector<wchar_t> text(65536);
    for(int pass=0;pass<2;++pass){
        if(init()<0)return 4;
        bool ready=false;
        for(int i=0;i<100;++i){if(read(text.data(),static_cast<int>(text.size()))>0&&std::wstring(text.data()).rfind(L"SVR2\n",0)==0){ready=true;break;}Sleep(100);}
        if(!ready){std::wcerr<<L"Engine did not initialize: "<<text.data()<<L"\n";stop();return 5;}
        auto hwnd=FindWindowW(L"SVR_EmbeddedControl",nullptr);DWORD pid=0;GetWindowThreadProcessId(hwnd,&pid);
        if(!hwnd||IsWindowVisible(hwnd)||pid!=GetCurrentProcessId()){stop();return 6;}
        if(!cmd(L"OFFLINE",7)||!cmd(L"STOP",4)){stop();return 7;}
        stop();
        for(int i=0;i<100&&FindWindowW(L"SVR_EmbeddedControl",nullptr);++i)Sleep(100);
        if(FindWindowW(L"SVR_EmbeddedControl",nullptr))return 8;
        Sleep(500); // worker releases class registrations after destroying controller
    }
    std::cout<<"Embedded engine loaded in-process, hidden and restarted cleanly.\n";
    return 0;
}
