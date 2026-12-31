#pragma once
#include "transferencia.hpp"
namespace tabmove {
struct Slot {bool right;int index,x;};
inline bool tabId(int id){
    return (id>=TabStart && id<TabX) || (id>=RightTab && id<RightX);
}
inline Slot location(POINT screen){
    ScreenToClient(win,&screen);
    RECT r{};GetClientRect(win,&r);
    bool right=sidePane.open() && screen.x>=r.right/2;
    int count=sidePane.open()?int(groups[right].tabs.size()):int(docs.size());
    Slot result{right,count,right?int(r.right/2)+px(7):px(49)};
    for(const auto& h:hits){
        if(!tabId(h.id) || (h.id>=RightTab)!=right)continue;
        int i=h.id%1000;
        int position=sidePane.open()?groups[right].find(i):i;
        if(position<0 || position>=count)continue;
        if(screen.y<px(72) && screen.x<(h.r.left+h.r.right)/2)
            return {right,position,int(h.r.left)};
        result.x=h.r.right;
        if(screen.y<px(72))result.index=position+1;
    }
    return result;
}
inline int marker=-1;
inline void mark(int x){
    if(marker==x)return;
    RECT r{};GetClientRect(win,&r);r.bottom=px(42);
    marker=x;InvalidateRect(win,&r,FALSE);
}
inline void paintMarker(HDC dc){
    if(marker>=0 && !focusMode)rect(dc,{marker-px(2),px(3),marker+px(2),px(39)},pal.accent,px(3));
}
template<class T> inline int reorder(vector<T>& items,int at,int slot){
    int to=clamp(slot-int(slot>at),0,int(items.size())-1);
    if(to<at)std::rotate(items.begin()+to,items.begin()+at,items.begin()+at+1);
    if(to>at)std::rotate(items.begin()+at,items.begin()+at+1,items.begin()+to+1);
    return to;
}
inline void orderActive(int slot){
    if(sidePane.open()){
        auto& group=groups[sidePane.right];int at=group.find(active);
        if(at>=0)reorder(group.tabs,at,slot);
    }else active=reorder(docs,active,slot);
    invalidate();
}
inline void selectTab(int index,bool right){
    if(sidePane.open())activatePane(right);
    if(active!=index)switchTab(index);
    else SetFocus(surface());
}
inline void localDrop(int index,bool from,Slot slot){
    selectTab(index,from);
    if(sidePane.open() && from!=slot.right){
        settlePane();
        auto tab=groups[from].tabs[groups[from].find(index)];
        auto& dest=groups[slot.right];
        if(dest.find(index)<0)dest.tabs.push_back(tab);
        activatePane(slot.right);
        switchTab(index);
        orderActive(slot.index);
        // The other group now owns a view, so the close cannot discard data.
        closeTab(index,from);
        if(!sidePane.open())orderActive(slot.index);
    }else orderActive(slot.index);
    SetFocus(surface());
}
inline void positionNew(HWND w,POINT pt){
    MONITORINFO mon{sizeof mon};
    if(!GetMonitorInfoW(MonitorFromPoint(pt,MONITOR_DEFAULTTONEAREST),&mon))return;
    if(IsZoomed(w) || IsIconic(w))ShowWindow(w,SW_RESTORE);
    RECT r{};GetWindowRect(w,&r);auto a=mon.rcWork;
    LONG width=min(r.right-r.left,a.right-a.left),height=min(r.bottom-r.top,a.bottom-a.top);
    SetWindowPos(w,nullptr,clamp(pt.x-px(105),a.left,a.right-width),
                 clamp(pt.y-px(48),a.top,a.bottom-height),width,height,SWP_NOZORDER|SWP_NOACTIVATE);
}
inline LRESULT adopt(std::unique_ptr<Document> file,POINT drop){
    if(!file || busy || composing || !ready || active<0 || !IsWindowEnabled(win))return Failed;
    auto slot=location(drop);
    int match=-1;
    if(!file->path.empty())match=openIndex(file->path);
    else if(file->guide)for(int i=0;i<int(docs.size());++i)if(docs[i]->guide)match=i;
    if(match>=0){
        const auto& prior=*docs[match];
        // Never merge different versions, even if their paths match.
        if(prior.dirty || file->dirty || prior.raw!=file->raw || prior.disk!=file->disk ||
           prior.footer!=file->footer || !file->history.undo.empty() || !file->history.redo.empty())
            return Conflict;
        selectTab(match,slot.right);
    }else{
        if(docs.size()>=200)return Full;
        bool blank=docs.size()==1 && !sidePane.open() && doc().path.empty() && !doc().guide &&
            !doc().dirty && doc().raw.empty() && doc().history.undo.empty() && doc().history.redo.empty();
        if(sidePane.open()){
            activatePane(slot.right);
            groups[slot.right].rememberView({int(docs.size()),file->mode,file->sel,file->scroll});
        }
        if(blank){ready=false;docs.clear();active=-1;}
        auto incoming=file.get();
        addDoc(std::move(file));
        if(active<0 || &doc()!=incoming)return Failed;
        if(doc().dirty && !doc().path.empty() && cfg.autosave && !doc().blocked)arm(saveTimer,550);
    }
    orderActive(slot.index);
    if(waiting){
        waiting=false;KillTimer(win,startupTimer);RemovePropW(win,L"Qillqay.WaitingForTab");
        positionNew(win,drop);ShowWindow(win,SW_SHOWNORMAL);
    }else if(IsIconic(win))ShowWindow(win,SW_RESTORE);
    SetForegroundWindow(win);SetFocus(surface());
    return Accepted;
}
inline LRESULT receive(HWND source,LPARAM ticket){
    if(receiving || outgoing.target || busy || !ready || composing || !IsWindowEnabled(win))return Failed;
    receiving=true;
    LRESULT result=Failed;
    try{
        POINT drop{};auto file=unpack(source,ticket,drop);
        if(file)result=adopt(std::move(file),drop);
    }catch(...){result=Failed;}
    receiving=false;return result;
}
inline HWND spawn(){
    auto path=executable();if(path.empty())return nullptr;
    auto cmd=L"\""+path+L"\" --receive-tab";
    STARTUPINFOW startup{};startup.cb=sizeof startup;
    PROCESS_INFORMATION child{};
    if(!CreateProcessW(path.c_str(),cmd.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,
                       nullptr,nullptr,&startup,&child))return nullptr;
    CloseHandle(child.hThread);Handle process{child.hProcess};
    // A detached tab starts hidden, without a welcome page. Until it's ready
    // the original editor remains the sole owner of the document.
    auto until=GetTickCount64()+5000;
    do{
        HWND w=nullptr;
        while((w=FindWindowExW(nullptr,w,windowClass,nullptr))!=nullptr)
            if(owner(w)==child.dwProcessId && GetPropW(w,L"Qillqay.WaitingForTab"))return w;
    }while(WaitForSingleObject(process.value,10)==WAIT_TIMEOUT && GetTickCount64()<until);
    return nullptr;
}
inline bool transfer(int i,bool right,HWND target,POINT drop){
    if(busy || composing || receiving || outgoing.target || !ready || i<0 || i>=int(docs.size()))return false;
    if(!target && docs.size()==1 && !sidePane.open()){
        positionNew(win,drop);return true;
    }
    if(editedLine!=-1){KillTimer(win,paintTimer);finishTyping();}
    if(sidePane.open())settlePane();else remember();
    auto& file=*docs[i];
    if(writer && writer->target==&file)collectSave(true);
    auto mode=file.mode;auto sel=file.sel;auto scroll=file.scroll;
    if(sidePane.open()){
        int at=groups[right].find(i);if(at<0)return false;
        groups[right].tabs[at].restore();
    }
    LRESULT result=Failed;
    try{
        if(!target)target=spawn();
        if(target)result=transmit(target,file,drop);
    }catch(...){result=Failed;}
    file.mode=mode;file.sel=sel;file.scroll=scroll;
    if(result!=Accepted){
        if(result==Conflict)statusText=tx(L"Archivo ya abierto. Se conservan ambas pestañas.",
            L"Already open. Both tabs were kept.",L"Kichasqañam. Iskaynin raphim qhipan.");
        else if(result==Full)statusText=tx(L"La otra ventana ya tiene 200 documentos.",L"That window already has 200 documents.",L"Chay t’uqupi 200 qillqaña kachkan.");
        else statusText=tx(L"No se pudo mover la pestaña. Sigue aquí.",L"Could not move the tab. It is still here.",L"Manam raphita kuyuchiyta atikunchu. Kaypiraqmi kachkan.");
        invalidateFooter();return false;
    }
    // Acknowledgement is the only path that releases the original. A shared
    // split document moves as a unit, avoiding two independent autosaves.
    file.dirty=false;
    if(docs.size()==1 && !pdf::thread){
        DestroyWindow(win);return true;
    }
    if(sidePane.open() && groups[!right].find(i)>=0)closeTab(i,!right);
    closeTab(i,sidePane.open()?right:false);
    SetForegroundWindow(target);
    return true;
}
struct Drag {
    Document* file=nullptr;
    bool right=false,moving=false;
    POINT start{};
    HWND previewWindow=nullptr,target=nullptr;
};
inline Drag drag;
inline bool ignoreRelease=false;
inline void hint(HWND target,const POINT* pt){
    if(!target)return;
    if(target==win)mark(pt?location(*pt).x:-1);
    else PostMessageW(target,highlight,pt?1:0,pt?MAKELPARAM(pt->x,pt->y):0);
}
inline LRESULT CALLBACK previewProc(HWND w,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR){
    if(msg==WM_NCHITTEST)return HTTRANSPARENT;
    if(msg==WM_ERASEBKGND)return 1;
    if(msg==WM_PAINT){
        PAINTSTRUCT ps{};auto dc=BeginPaint(w,&ps);
        RECT r{};GetClientRect(w,&r);
        rect(dc,r,pal.chrome);
        rect(dc,{0,r.bottom-px(3),r.right,r.bottom},pal.accent);
        if(drag.file){
            auto name=drag.file->title();
            if(drag.file->dirty)name=L"● "+name;
            label(dc,{px(11),0,r.right-px(9),px(29)},name,regular,pal.fg,DT_LEFT);
            auto info=drag.target==win?tx(L"Mover aquí",L"Move here",L"Kayman kuyuchiy"):
                drag.target?tx(L"Mover a esta ventana",L"Move to this window",L"Kay t’uquman kuyuchiy"):
                            tx(L"Ventana independiente",L"Separate window",L"Sapaq t’uqu");
            label(dc,{px(11),px(26),r.right-px(9),r.bottom-px(5)},info,smallFont,pal.accent,DT_LEFT);
        }
        EndPaint(w,&ps);return 0;
    }
    return DefSubclassProc(w,msg,wp,lp);
}
inline void reset(bool cancel){
    auto old=drag;drag={};
    if(cancel && old.file)ignoreRelease=true;
    hint(old.target,nullptr);
    if(old.previewWindow)DestroyWindow(old.previewWindow);
    if(old.file && GetCapture()==win)ReleaseCapture();
    if(old.file){setHover(-1);SetCursor(LoadCursorW(nullptr,IDC_ARROW));}
}
inline bool press(POINT p){
    ignoreRelease=false;
    if(!ready || busy || composing || receiving || outgoing.target || focusMode)return false;
    int id=hitAt(p);if(!tabId(id))return false;
    int i=id%1000;
    if(i>=int(docs.size()))return false;
    drag={docs[i].get(),id>=RightTab,false,p};
    SetCapture(win);
    if(GetCapture()!=win){drag={};return false;}
    return true;
}
inline HWND targetAt(POINT screen){
    HWND top=GetAncestor(WindowFromPoint(screen),GA_ROOT);
    if(top==win){
        POINT p=screen;ScreenToClient(win,&p);
        // Pull down into the page to tear off a tab even when maximized.
        if(p.y>=px(72) && (!sidePane.open() || location(screen).right==drag.right))
            return nullptr;
    }
    return isEditor(top)?top:nullptr;
}
inline bool motion(POINT p){
    if(!drag.file)return false;
    if(!drag.moving){
        if(abs(p.x-drag.start.x)<winScale::metric(SM_CXDRAG,dpi) &&
           abs(p.y-drag.start.y)<winScale::metric(SM_CYDRAG,dpi))return true;
        drag.moving=true;
        send(tip,TTM_POP);
        drag.previewWindow=CreateWindowExW(WS_EX_LAYERED|WS_EX_TRANSPARENT|WS_EX_TOOLWINDOW|
            WS_EX_TOPMOST|WS_EX_NOACTIVATE,L"STATIC",L"",WS_POPUP,0,0,px(220),px(52),
            win,nullptr,instance,nullptr);
        if(drag.previewWindow){
            SetWindowSubclass(drag.previewWindow,previewProc,1,0);
            SetLayeredWindowAttributes(drag.previewWindow,0,238,LWA_ALPHA);
        }
    }
    ClientToScreen(win,&p);
    auto target=targetAt(p);
    if(target!=drag.target){
        hint(drag.target,nullptr);drag.target=target;
        if(drag.previewWindow)InvalidateRect(drag.previewWindow,nullptr,FALSE);
    }
    hint(target,&p);
    if(drag.previewWindow)SetWindowPos(drag.previewWindow,HWND_TOPMOST,p.x+px(14),p.y+px(16),
        0,0,SWP_NOSIZE|SWP_NOACTIVATE|SWP_SHOWWINDOW);
    SetCursor(LoadCursorW(nullptr,IDC_SIZEALL));return true;
}
inline bool release(POINT p){
    if(ignoreRelease){ignoreRelease=false;return true;}
    if(!drag.file)return false;
    auto old=drag;
    POINT screen=p;ClientToScreen(win,&screen);
    auto target=old.moving?targetAt(screen):win;
    reset(false);
    int i=0;while(i<int(docs.size()) && docs[i].get()!=old.file)++i;
    if(i==int(docs.size()) || busy || composing || !ready)return true;
    if(sidePane.open()?groups[old.right].find(i)<0:old.right)return true;
    if(!old.moving){
        int id=(old.right?RightTab:TabStart)+i;
        if(hitAt(p)==id)action(id);
    }else if(target==win)localDrop(i,old.right,location(screen));
    else transfer(i,old.right,target,screen);
    return true;
}
inline bool handleKey(WPARAM k){
    if(!drag.file)return false;
    if(k==VK_ESCAPE)reset(true);
    return true;
}
}
