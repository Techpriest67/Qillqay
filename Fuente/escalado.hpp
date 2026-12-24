#pragma once
#include <windows.h>
#include <cstring>

// The Windows 10 RTM and 1511 loader resolves all regular imports before
// WinMain. Probe the optional 1607+ DPI functions once, on the UI thread.
// The manifest selects system scaling on systems without per-window DPI.
namespace winScale {
template<class T> T lookup(LPCSTR name){
    auto fn=GetProcAddress(GetModuleHandleW(L"user32.dll"),name);
    T p=nullptr;
    static_assert(sizeof p==sizeof fn);
    std::memcpy(&p,&fn,sizeof p);
    return p;
}
struct Functions {
    decltype(&GetDpiForSystem) system;
    decltype(&GetDpiForWindow) window;
    decltype(&GetSystemMetricsForDpi) metric;
    decltype(&AdjustWindowRectExForDpi) adjust;
};
inline const Functions& api(){
    static const Functions available={
        lookup<decltype(&GetDpiForSystem)>("GetDpiForSystem"),
        lookup<decltype(&GetDpiForWindow)>("GetDpiForWindow"),
        lookup<decltype(&GetSystemMetricsForDpi)>("GetSystemMetricsForDpi"),
        lookup<decltype(&AdjustWindowRectExForDpi)>("AdjustWindowRectExForDpi")
    };
#ifdef QILLQAY_VALIDAR
    static const Functions original{};
    static const bool legacy=GetEnvironmentVariableW(L"QILLQAY_TEST_WIN10_RTM",nullptr,0)>0;
    if(legacy)return original;
#endif
    return available;
}
inline UINT system(){
    if(auto fn=api().system)if(auto n=fn())return n;
    auto dc=GetDC(nullptr);
    int n=dc?GetDeviceCaps(dc,LOGPIXELSX):0;
    if(dc)ReleaseDC(nullptr,dc);
    return n>0?UINT(n):96u;
}
inline UINT window(HWND w){
    if(auto fn=api().window)if(auto n=fn(w))return n;
    return system();
}
inline int metric(int index,UINT scale){
    auto fn=api().metric;
    return fn?fn(index,scale):GetSystemMetrics(index);
}
inline BOOL adjust(RECT* r,DWORD style,BOOL menu,DWORD exStyle,UINT scale){
    if(auto fn=api().adjust){
        RECT copy=*r;
        if(fn(&copy,style,menu,exStyle,scale)){*r=copy;return TRUE;}
    }
    return AdjustWindowRectEx(r,style,menu,exStyle);
}
}
