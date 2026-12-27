#pragma once
// Windows invokes the registered command once per selection. Send only
// absolute paths, never document contents or command lines, to another editor.
namespace shellopen {
constexpr wchar_t activated[]=L"Qillqay.ActiveTick.1";
constexpr wchar_t destination[]=L"Qillqay.OpenTarget.1";
constexpr ULONG_PTR selectOnly=0x514F5001,selectOrAdd=0x514F5002;
constexpr UINT processNext=WM_APP+74;
constexpr UINT_PTR retryTimer=81;
inline vector<wstring> pendingFiles;
inline bool opening=false;
inline bool markdown(const wstring& path){
    auto dot=path.find_last_of(L'.');
    return dot!=wstring::npos && (!_wcsicmp(path.c_str()+dot,L".md") ||
                                  !_wcsicmp(path.c_str()+dot,L".markdown"));
}
inline bool validPath(const wstring& path){
    if(path.size()<4 || path.size()>=32768 || !markdown(path))return false;
    bool drive=((path[0]>=L'a' && path[0]<=L'z') || (path[0]>=L'A' && path[0]<=L'Z')) &&
                path[1]==L':' && path[2]==L'\\';
    return drive || (path[0]==L'\\' && path[1]==L'\\' && path[2]!=L'.');
}
inline bool queued(const wstring& path){
    for(const auto& other:pendingFiles)if(!_wcsicmp(path.c_str(),other.c_str()))return true;
    return false;
}
inline LRESULT accept(HWND from,const COPYDATASTRUCT* data){
    if(!data || (data->dwData!=selectOnly && data->dwData!=selectOrAdd) ||
       !data->lpData || data->cbData<2*sizeof(wchar_t) || data->cbData>32768*sizeof(wchar_t) ||
       data->cbData%sizeof(wchar_t) || !from || GetPropW(from,destination)!=win ||
       !tabmove::sameProgram(from) || tabmove::waiting || !IsWindowEnabled(win))return FALSE;
    const auto text=static_cast<const wchar_t*>(data->lpData);
    const size_t n=data->cbData/sizeof(wchar_t)-1;
    if(text[n] || wmemchr(text,0,n))return FALSE;
    wstring path(text,n);
    if(!validPath(path))return FALSE;
    if(queued(path))return TRUE;
    if(pendingFiles.size()>=200)return FALSE;
    if(openIndex(path)<0 && (data->dwData==selectOnly || docs.size()+pendingFiles.size()>=200))return FALSE;
    // The copy-data buffer expires at return. Defer all disk I/O, alerts,
    // and changes to the editor until the main message loop regains control.
    pendingFiles.push_back(std::move(path));
    if(pendingFiles.size()==1 && !opening && !PostMessageW(win,processNext,0,0)){
        pendingFiles.pop_back();return FALSE;
    }
    return TRUE;
}
inline void showPath(const wstring& path){
    int existing=openIndex(path);
    if(existing>=0){
        // Focus an existing view in its own pane without duplicating it.
        if(sidePane.open() && groups[sidePane.right].find(existing)<0 &&
           groups[!sidePane.right].find(existing)>=0)activatePane(!sidePane.right);
        if(existing!=active)switchTab(existing);
        recent::update(path);
    }else openFile(path);
    SetFocus(surface());
}
inline void process(){
    KillTimer(win,retryTimer);
    if(opening || pendingFiles.empty())return;
    if(!ready || busy || composing || !IsWindowEnabled(win) || tabmove::receiving ||
       tabmove::outgoing.target || GetCapture()){
        arm(retryTimer,100);return;
    }
    opening=true;
    if(IsIconic(win))ShowWindow(win,SW_RESTORE);
    SetForegroundWindow(win);
    // Opening a file may pump incoming messages and grow the vector.
    auto path=pendingFiles.front();
    showPath(path);
    pendingFiles.erase(pendingFiles.begin());
    opening=false;
    if(!pendingFiles.empty() && !PostMessageW(win,processNext,0,0))arm(retryTimer,100);
}
struct Candidate { HWND handle; ULONG_PTR tick; };
inline BOOL CALLBACK collect(HWND w,LPARAM context){
    if(!IsWindowVisible(w) || !IsWindowEnabled(w) || !tabmove::isEditor(w) ||
       GetPropW(w,L"Qillqay.WaitingForTab"))return TRUE;
    auto tick=reinterpret_cast<ULONG_PTR>(GetPropW(w,activated));
    if(tick && tabmove::peer(w))reinterpret_cast<vector<Candidate>*>(context)->push_back({w,tick});
    return TRUE;
}
// Serialize discovery through the first window's initialization when
// Explorer starts multiple processes simultaneously on a cold launch.
struct Startup {
    HANDLE gate=nullptr;
    void release(){
        if(gate){ReleaseMutex(gate);CloseHandle(gate);gate=nullptr;}
    }
    ~Startup(){release();}
    void route(vector<wstring>& files){
        if(files.empty() || !cfg.openInTabs() ||
           !std::any_of(files.begin(),files.end(),markdown))return;
        gate=CreateMutexW(nullptr,FALSE,L"Local\\Qillqay.OpenFiles.1");
        if(gate){
            DWORD wait=WaitForSingleObject(gate,5000);
            if(wait!=WAIT_OBJECT_0 && wait!=WAIT_ABANDONED){CloseHandle(gate);gate=nullptr;}
        }
        vector<Candidate> targets;
        EnumWindows(collect,reinterpret_cast<LPARAM>(&targets));
        if(targets.empty())return;
        std::stable_sort(targets.begin(),targets.end(),[](const Candidate& a,const Candidate& b){
            return a.tick>b.tick;
        });
        HWND sender=CreateWindowExW(0,L"STATIC",L"",0,0,0,0,0,HWND_MESSAGE,nullptr,instance,nullptr);
        if(!sender)return;
        auto forward=[&](const wstring& file){
            if(!markdown(file))return false;
            auto path=files::full(file);
            if(!validPath(path))return false;
            // Prefer an existing copy, even in a background window. With
            // one editor a single request can do both jobs.
            for(auto command:{selectOnly,selectOrAdd}){
                if(command==selectOnly && targets.size()==1)continue;
                COPYDATASTRUCT data{command,DWORD((path.size()+1)*sizeof(wchar_t)),path.data()};
                for(auto& candidate:targets){
                    HWND target=candidate.handle;
                    if(!target || !SetPropW(sender,destination,target))continue;
                    DWORD_PTR accepted=0;
                    AllowSetForegroundWindow(tabmove::owner(target));
                    auto ok=SendMessageTimeoutW(target,WM_COPYDATA,reinterpret_cast<WPARAM>(sender),
                        reinterpret_cast<LPARAM>(&data),SMTO_ABORTIFHUNG|SMTO_BLOCK|SMTO_ERRORONEXIT,2000,&accepted);
                    RemovePropW(sender,destination);
                    if(ok && accepted)return true;
                    if(!ok)candidate.handle=nullptr;
                }
            }
            return false;
        };
        files.erase(std::remove_if(files.begin(),files.end(),forward),files.end());
        DestroyWindow(sender);
    }
};
} // namespace shellopen
