#pragma once
#include <atomic>
#include <process.h>
#include <shlwapi.h>
#pragma comment(lib,"shlwapi.lib")

// Only called for a destination already accepted by links::follow.
// Windows still chooses the handler. Browsers often forward the request
// to another process, then exit without creating a window of their own.
namespace linkwindow {
constexpr UINT failed=WM_APP+75,activate=WM_APP+76;
inline std::atomic<ULONG_PTR> sequence{0};
inline void cancel(){++sequence;}
struct Request {
    HWND editor;
    ULONG_PTR id;
    wstring target;
    bool current()const{
        return sequence==id && GetForegroundWindow()==editor && IsWindowEnabled(editor);
    }
};
inline wstring handler(const wstring& target){
    bool url=target.find(L"://")!=wstring::npos;
    auto sep=url?target.find(L':'):target.rfind(L'.');
    if(sep==wstring::npos)return {};
    auto key=url?target.substr(0,sep):target.substr(sep);
    // Generated file URLs carry a page's query or fragment. Use the same
    // browser Windows has registered for web links, without changing defaults.
    if(key==L"file")key=L"https";
    wchar_t exe[32768]{};DWORD len=_countof(exe);
    auto flags=url?ASSOCF_IS_PROTOCOL:ASSOCF_NONE;
    if(AssocQueryStringW(flags,ASSOCSTR_EXECUTABLE,key.c_str(),L"open",exe,&len)!=S_OK)return {};
    // A shared shell host doesn't identify the destination window.
    auto name=files::name(exe);
    for(auto host:{L"explorer.exe",L"rundll32.exe",L"ApplicationFrameHost.exe",L"OpenWith.exe"})
        if(!_wcsicmp(name.c_str(),host))return {};
    return exe;
}
struct Window {HWND handle;DWORD pid;wstring title;};
using Windows=vector<Window>;
struct Search {
    const wstring& exe;
    DWORD launched;
    Windows found{};
    bool matches(DWORD pid)const{
        if(!pid || pid==GetCurrentProcessId())return false;
        if(pid==launched)return true;
        if(exe.empty())return false;
        HANDLE process=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
        if(!process)return false;
        wchar_t name[32768];DWORD len=_countof(name);
        bool same=QueryFullProcessImageNameW(process,0,name,&len) && !_wcsicmp(name,exe.c_str());
        CloseHandle(process);
        return same;
    }
    static BOOL CALLBACK visit(HWND w,LPARAM data){
        if(!IsWindowVisible(w) || GetWindow(w,GW_OWNER) ||
           (GetWindowLongPtrW(w,GWL_EXSTYLE)&(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE)))return TRUE;
        auto& search=*reinterpret_cast<Search*>(data);
        DWORD pid=0;GetWindowThreadProcessId(w,&pid);
        if(!search.matches(pid))return TRUE;
        DWORD hidden=0;
        if(SUCCEEDED(DwmGetWindowAttribute(w,DWMWA_CLOAKED,&hidden,sizeof hidden)) && hidden)return TRUE;
        wchar_t title[512]{};GetWindowTextW(w,title,_countof(title));
        try{search.found.push_back({w,pid,title});}catch(...){return FALSE;}
        return TRUE;
    }
    Windows collect(){
        if(launched || !exe.empty())EnumWindows(visit,reinterpret_cast<LPARAM>(this));
        return std::move(found);
    }
};
// Prefer a new window or the one whose active tab changed. If the browser
// already had several windows, never guess between unchanged ones.
inline HWND choose(const Windows& before,const Windows& now,DWORD launched,bool settled){
    HWND changed=nullptr;
    int count=0;
    for(const auto& w:now){
        // A launcher may return the PID of an existing multi-window browser.
        auto prior=std::find_if(before.begin(),before.end(),[&](const Window& old){
            return w.handle==old.handle && w.pid==old.pid;
        });
        if(prior==before.end() && launched && w.pid==launched)return w.handle;
        if(prior==before.end() || prior->title!=w.title){changed=w.handle;++count;}
    }
    if(count==1)return changed;
    return settled && now.size()==1?now.front().handle:nullptr;
}
// A new process returned by ShellExecute can just be a short-lived
// messenger. Grant permission to the process that owns the browser UI.
// A second AllowSetForegroundWindow call for a different PID revokes it.
inline DWORD receiver(const Windows& before,DWORD launched){
    if(before.empty())return launched;
    auto pid=before.front().pid;
    for(const auto& w:before)if(w.pid!=pid)return 0;
    return pid;
}
inline bool browserUrl(const wstring& target){
    return target.compare(0,8,L"file:///")==0 || !_wcsnicmp(target.c_str(),L"https://",8) ||
           !_wcsnicmp(target.c_str(),L"http://",7);
}
// Execute on the same input thread that received the Ctrl+click.
// Never attach input queues, simulate keys or change the system focus policy.
inline void activateWindow(ULONG_PTR id,HWND target){
    if(sequence!=id || GetForegroundWindow()!=win || !IsWindowEnabled(win) ||
       !IsWindow(target) || !IsWindowVisible(target))return;
    DWORD pid=0;GetWindowThreadProcessId(target,&pid);
    if(!pid || pid==GetCurrentProcessId())return;
    if(IsIconic(target))ShowWindowAsync(target,SW_RESTORE);
    if(!IsWindowEnabled(target)){
        auto popup=GetLastActivePopup(target);
        if(!popup || !IsWindowVisible(popup) || !IsWindowEnabled(popup))return;
        target=popup;
    }
    if(sequence==id && GetForegroundWindow()==win)SetForegroundWindow(target);
}
inline void bringForward(const Request& click,const wstring& exe,const Windows& before,DWORD pid){
    if(!pid && exe.empty())return;
    if(before.empty() && pid && click.current())AllowSetForegroundWindow(pid);
    // The URL was already handed off. With one existing browser we know
    // where to direct focus, even if two different anchors share a title.
    const bool single=browserUrl(click.target) && before.size()==1;
    for(int attempt=0;attempt<19;++attempt){
        if(attempt)Sleep(attempt<6?45:150);
        if(sequence!=click.id || !IsWindow(click.editor))break;
        if(!click.current())continue;
        auto now=Search{exe,pid}.collect();
        auto w=choose(before,now,pid,single || attempt>=6);
        if(!w || !click.current())continue;
        // Setting foreground across input queues can be asynchronous.
        // A successful request alone does not mean the window came forward.
        if(!PostMessageW(click.editor,activate,click.id,reinterpret_cast<LPARAM>(w)))break;
    }
}
inline wstring browserArgument(const wstring& exe,const wstring& target,size_t windows){
    if(exe.empty() || target.compare(0,8,L"file:///")!=0)return {};
    auto name=files::name(exe);
    wstring argument;
    if(!_wcsicmp(name.c_str(),L"waterfox.exe") || !_wcsicmp(name.c_str(),L"firefox.exe")){
        // With several windows, a new one is unambiguous even if all the
        // rehearsals use the same <title>. Never pick a random old window.
        argument=windows>1?L"-new-window ":L"-new-tab ";
    }
    return argument+L"\""+target+L"\"";
}
inline bool launch(const Request& click){
    auto exe=handler(click.target);
    Windows before;
    if(click.current()){
        before=Search{exe,0}.collect();
        DWORD destination=receiver(before,0);
        if(destination && click.current())AllowSetForegroundWindow(destination);
    }
    SHELLEXECUTEINFOW info{};info.cbSize=sizeof info;info.hwnd=click.editor;
    // Complete the shell handoff on this STA, never on the typing thread.
    info.fMask=SEE_MASK_FLAG_NO_UI|SEE_MASK_NOASYNC|SEE_MASK_NOCLOSEPROCESS;
    info.lpVerb=L"open";info.lpFile=click.target.c_str();info.nShow=SW_SHOWNORMAL;
    // The file association can turn a file: URL back into a bare path,
    // discarding #section. Pass the encoded URL as a single browser argument.
    auto argument=browserArgument(exe,click.target,before.size());
    if(!argument.empty()){
        info.lpFile=exe.c_str();
        info.lpParameters=argument.c_str();
    }
    if(!ShellExecuteExW(&info)){
        if(argument.empty())return false;
        // Some packaged browsers support only activation through the shell.
        info.lpFile=click.target.c_str();info.lpParameters=nullptr;
        if(!ShellExecuteExW(&info))return false;
    }
    tabmove::Handle process{info.hProcess};
    auto pid=info.hProcess?GetProcessId(info.hProcess):0;
    try{bringForward(click,exe,before,pid);}catch(...){/* Windows already accepted the request. */}
    return true;
}
inline unsigned __stdcall run(void* data){
    std::unique_ptr<Request> click(static_cast<Request*>(data));
    bool ok=false;
    if(SUCCEEDED(OleInitialize(nullptr))){
        try{ok=launch(*click);}catch(...){ok=false;}
        OleUninitialize();
    }
    if(!ok)PostMessageW(click->editor,failed,click->id,0);
    return 0;
}
inline void open(const wstring& target){
    auto id=++sequence;
    auto* click=new Request{win,id,target};
    auto thread=reinterpret_cast<HANDLE>(_beginthreadex(nullptr,0,run,click,0,nullptr));
    if(thread)CloseHandle(thread);
    else{delete click;PostMessageW(win,failed,id,0);}
}
}
