#pragma once
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shldisp.h>
#include <exdisp.h>
#include <wrl/client.h>
#include <string>

namespace taskbar {
using Microsoft::WRL::ComPtr;
using std::wstring;

inline bool same(const wchar_t* a,const wstring& b){
    return CompareStringOrdinal(a,-1,b.c_str(),-1,TRUE)==CSTR_EQUAL;
}

// Do not resolve a moved target, create a pin, or replace a customized shortcut.
enum class Pin { skipped, current, changed, failed };
inline Pin migrate(const wstring& path,const wstring& exe,const wstring& icon){
    WIN32_FILE_ATTRIBUTE_DATA before{};
    if(!GetFileAttributesExW(path.c_str(),GetFileExInfoStandard,&before) ||
       (before.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_READONLY)) ||
       GetFileAttributesW(icon.c_str())==INVALID_FILE_ATTRIBUTES)return Pin::skipped;
    ComPtr<IShellLinkW> link;
    ComPtr<IPersistFile> file;
    if(FAILED(CoCreateInstance(CLSID_ShellLink,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&link))) ||
       FAILED(link.As(&file)) || FAILED(file->Load(path.c_str(),STGM_READ)))return Pin::failed;
    wchar_t target[MAX_PATH]{},args[MAX_PATH]{},old[MAX_PATH]{};
    int index=0;
    if(link->GetPath(target,MAX_PATH,nullptr,SLGP_RAWPATH)!=S_OK || !same(target,exe) ||
       FAILED(link->GetArguments(args,MAX_PATH)) || *args ||
       FAILED(link->GetIconLocation(old,MAX_PATH,&index)) || index!=0)return Pin::skipped;
    if(same(old,icon))return Pin::current;
    if(*old && !same(old,exe))return Pin::skipped;

    // Only the icon field changes. Leave the pin order and shell properties intact.
    WIN32_FILE_ATTRIBUTE_DATA now{};
    if(!GetFileAttributesExW(path.c_str(),GetFileExInfoStandard,&now) ||
       now.dwFileAttributes!=before.dwFileAttributes ||
       CompareFileTime(&before.ftLastWriteTime,&now.ftLastWriteTime)!=0)return Pin::skipped;
    if(FAILED(link->SetIconLocation(icon.c_str(),0)) || FAILED(file->Save(nullptr,TRUE)))return Pin::failed;
    return Pin::changed;
}

inline void notify(const wstring& pin,const wstring& exe,const wstring& icon){
    for(auto path:{exe.c_str(),icon.c_str()}){
        SHFILEINFOW info{};
        if(SHGetFileInfoW(path,0,&info,sizeof(info),SHGFI_SYSICONINDEX))
            SHUpdateImageW(path,0,0,info.iIcon);
    }
    SHChangeNotify(SHCNE_UPDATEITEM,SHCNF_PATHW|SHCNF_FLUSH,pin.c_str(),nullptr);
    if(auto tray=FindWindowW(L"Shell_TrayWnd",nullptr)){
        DWORD_PTR ignored{};
        SendMessageTimeoutW(tray,WM_SETTINGCHANGE,0,reinterpret_cast<LPARAM>(L"TraySettings"),
                            SMTO_ABORTIFHUNG|SMTO_BLOCK,250,&ignored);
    }
}

// Setup runs as administrator, possibly under a different account. Ask the
// interactive desktop to run the fixed command as its owner, with no UI.
inline bool dispatch(const wstring& exe){
    ComPtr<IShellWindows> windows;
    ComPtr<IDispatch> desktop,viewObject,application;
    ComPtr<IServiceProvider> services;
    ComPtr<IShellBrowser> browser;
    ComPtr<IShellView> view;
    ComPtr<IShellFolderViewDual> folder;
    ComPtr<IShellDispatch2> shell;
    VARIANT where{},empty{};
    where.vt=VT_I4;where.lVal=CSIDL_DESKTOP;
    long hwnd=0;
    if(FAILED(CoCreateInstance(CLSID_ShellWindows,nullptr,CLSCTX_LOCAL_SERVER,IID_PPV_ARGS(&windows))) ||
       windows->FindWindowSW(&where,&empty,SWC_DESKTOP,&hwnd,SWFO_NEEDDISPATCH,&desktop)!=S_OK ||
       !desktop || FAILED(desktop.As(&services)) ||
       FAILED(services->QueryService(SID_STopLevelBrowser,IID_PPV_ARGS(&browser))) ||
       FAILED(browser->QueryActiveShellView(&view)) ||
       FAILED(view->GetItemObject(SVGIO_BACKGROUND,IID_PPV_ARGS(&viewObject))) ||
       FAILED(viewObject.As(&folder)) || FAILED(folder->get_Application(&application)) ||
       !application || FAILED(application.As(&shell)))return false;
    BSTR file=SysAllocString(exe.c_str());
    VARIANT args{},show{};
    args.vt=VT_BSTR;args.bstrVal=SysAllocString(L"--refresh-taskbar-icon-user");
    show.vt=VT_I4;show.lVal=SW_HIDE;
    bool ok=file && args.bstrVal && SUCCEEDED(shell->ShellExecute(file,args,empty,empty,show));
    SysFreeString(file);VariantClear(&args);
    return ok;
}

enum class Trigger { setup, desktop, startup };
inline bool refresh(Trigger trigger) noexcept {
    try{
        const auto exe=updates::folder(FOLDERID_ProgramFilesX64)+L"\\Qillqay\\Qillqay.exe";
        wchar_t path[MAX_PATH]{};
        auto length=GetModuleFileNameW(nullptr,path,MAX_PATH);
        if(!length || length>=MAX_PATH || !same(path,exe))return false;
        TOKEN_ELEVATION elevation{};
        DWORD bytes=0;
        if(!GetTokenInformation(GetCurrentProcessToken(),TokenElevation,&elevation,sizeof(elevation),&bytes))return false;
        if(elevation.TokenIsElevated)return trigger==Trigger::setup && dispatch(exe);
        auto pinned=updates::folder(FOLDERID_UserPinned);
        if(pinned.empty())return false;
        auto pin=pinned+L"\\TaskBar\\Qillqay.lnk";
        auto icon=files::dir(exe)+L"Qillqay-Tawantinsuyu.ico";
        auto result=migrate(pin,exe,icon);
        if(result==Pin::changed || (trigger!=Trigger::startup && result==Pin::current))notify(pin,exe,icon);
        return result!=Pin::failed;
    }catch(...){return false;}
}
}
