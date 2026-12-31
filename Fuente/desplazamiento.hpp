#pragma once

// Animate RichEdit's actual pixel offset. Text, hit testing, the scrollbar
// and table overlays all use that same position, including between notches.
namespace wheel {
double milliseconds(){
    static const double scale=[](){
        LARGE_INTEGER f;QueryPerformanceFrequency(&f);return 1000.0/f.QuadPart;
    }();
    LARGE_INTEGER t;QueryPerformanceCounter(&t);return t.QuadPart*scale;
}
struct Step {
    double start;
    double pixels;
};
struct Motion {
    HWND pane=nullptr;
    double target=0;
    int last=0;
    vector<Step> steps;
    void clear(){steps.clear();pane=nullptr;}
};
Motion panes[2];
HANDLE timer=nullptr;
bool running(){return panes[0].pane || panes[1].pane;}
void cancel(){
    if(!running())return;
    for(auto& m:panes)m.clear();
    CancelWaitableTimer(timer);
}
void close(){
    cancel();
    if(timer){CloseHandle(timer);timer=nullptr;}
}

// A standard WM_TIMER has too few ticks for a high-refresh monitor. Wake only
// during a gesture, without changing the system clock resolution.
bool begin(){
    if(running())return true;
    if(!timer){
        constexpr DWORD highResolution=0x2; // CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
        timer=CreateWaitableTimerExW(nullptr,nullptr,highResolution,TIMER_MODIFY_STATE|SYNCHRONIZE);
        if(!timer)timer=CreateWaitableTimerW(nullptr,FALSE,nullptr);
        if(!timer)return false;
    }
    HDC dc=GetDC(win);
    int hz=dc?GetDeviceCaps(dc,VREFRESH):0;
    if(dc)ReleaseDC(win,dc);
    int ms=1000/clamp(hz,60,240);
    LARGE_INTEGER due{};due.QuadPart=-10000LL*ms;
    if(!SetWaitableTimer(timer,&due,ms,nullptr,nullptr,FALSE))return false;
    // A wheel message sent from another window can arrive during GetMessage.
    PostMessageW(win,WM_NULL,0,0);
    return true;
}
void frame(Motion& m,double now){
    POINT pos{};ptr(m.pane,EM_GETSCROLLPOS,0,&pos);
    if(pos.y!=m.last){m.clear();return;}
    // Independent curves let nearby notches overlap without resetting the
    // speed of the previous one. A late frame catches up using elapsed time.
    double y=m.target;
    auto done=std::remove_if(m.steps.begin(),m.steps.end(),[&](const Step& s){
        double t=(now-s.start)/120.0;
        if(t>=1)return true;
        y-=s.pixels*(1-t)*(1-t)*(1+t);
        return false;
    });
    m.steps.erase(done,m.steps.end());
    int next=int(y+0.5);
    if(next!=m.last){
        pos.y=m.last=next;
        ptr(m.pane,EM_SETSCROLLPOS,0,&pos);
    }
    if(m.steps.empty())m.clear();
}
void advance(double now){
    for(auto& m:panes)if(m.pane)frame(m,now);
    if(!running() && timer)CancelWaitableTimer(timer);
}
// RichEdit can scroll by pixels beyond the scrollbar's usual bottom.
// Extend only the wheel's range. Paragraph spacing is part of the native
// selection rectangle and must never be used to create scrolling room.
struct Limits {
    int page=0,normal=0,bottom=0;
};
int lineStep(){return MulDiv(viewPoints()*4,dpi,72*3);}
Limits limits(HWND w,bool jumpToEnd=false){
    if(busy || !ready || active<0)return {};
    bool other=sidePane.open() && w==sidePane.window();
    bool room=(other?sidePane.mode!=Source:visual()) &&
              !scriptMark(other?sidePane.file().raw:doc().raw).present;
    // A fresh stream may have only an estimated range. Resolve the last
    // line for an explicit bottom jump, never for each animated frame.
    POINTL last{};
    bool hasBar=(GetWindowLongW(w,GWL_STYLE)&WS_VSCROLL)!=0;
    if(room && (jumpToEnd || !hasBar))
        send(w,EM_POSFROMCHAR,WPARAM(&last),length(other?sidePane.view.text:projection.text));
    int page=0,height=0;
    SCROLLINFO info{sizeof info,SIF_RANGE|SIF_PAGE};
    if(hasBar && GetScrollInfo(w,SB_VERT,&info) && info.nPage){
        page=int(info.nPage);height=info.nMax;
    }else{
        if(!room)return {};
        // A hidden scrollbar retains the previous tab's range. Use the
        // last line's document position instead. EM_REQUESTRESIZE would
        // reset the scroll offset for documents shorter than one page.
        RECT r{};ptr(w,EM_GETRECT,0,&r);
        page=r.bottom-r.top;
        POINT pos{};ptr(w,EM_GETSCROLLPOS,0,&pos);
        height=min(page,int(last.y+pos.y-r.top)+lineStep());
    }
    if(page<=0)return {};
    return {page,max(0,height-page),max(0,height-(room?page/2:page))};
}
// Native steps clamp to the scrollbar thumb, which would jump back half
// a page on the first upward notch. Use pixels only in the extra range.
bool endScroll(HWND w,int code,int count=1){
    if(code!=SB_BOTTOM && code!=SB_LINEUP && code!=SB_LINEDOWN &&
       code!=SB_PAGEUP && code!=SB_PAGEDOWN)return false;
    auto limit=limits(w,code==SB_BOTTOM);
    if(limit.bottom==limit.normal)return false;
    POINT pos{};ptr(w,EM_GETSCROLLPOS,0,&pos);
    int y=limit.bottom;
    if(code!=SB_BOTTOM){
        int step=code==SB_PAGEUP || code==SB_PAGEDOWN?limit.page:lineStep();
        int delta=(code==SB_LINEUP || code==SB_PAGEUP?-count:count)*step;
        if(pos.y<=limit.normal && pos.y+delta<=limit.normal)return false;
        y=clamp(int(pos.y)+delta,0,limit.bottom);
    }
    if(pos.y!=y){
        pos.y=y;ptr(w,EM_SETSCROLLPOS,0,&pos);
        if(editable(w) && checking())scheduleSpell(400);
    }
    return true;
}
bool scroll(HWND w,int delta,UINT lines){
    BOOL animate=FALSE;
    if(!SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&animate,0) || !animate)return false;
    int bottom=limits(w).bottom;
    if(bottom<=0)return false;
    POINT pos{};ptr(w,EM_GETSCROLLPOS,0,&pos);
    auto& m=panes[w==preview];
    // Use body text metrics so headings, blank lines and tall table rows
    // don't change wheel speed. Retain fractional high-resolution deltas.
    double pixels=-double(delta)*min(lines,100u)*lineStep()/WHEEL_DELTA;
    bool restart=m.steps.empty() || m.pane!=w || m.last!=pos.y || m.steps.back().pixels*pixels<0;
    double from=restart?pos.y:m.target;
    double target=clamp(from+pixels,0.0,double(bottom));
    if(from==target){
        if(restart){m.clear();if(!running() && timer)CancelWaitableTimer(timer);}
        return true;
    }
    if(!begin())return false;
    if(restart){m.clear();m.pane=w;m.last=pos.y;}
    auto now=milliseconds();
    m.target=target;
    // Give the first tick immediate feedback. Combine further high-frequency
    // input at the next frame instead of repainting for every mouse packet.
    m.steps.push_back({restart?now-4.0:now,target-from});
    if(restart)frame(m,now);
    if(editable(w) && checking())scheduleSpell(400);
    return true;
}

// Keep the regular input queue responsive and use the original blocking
// loop when idle. No background thread touches the editor.
BOOL nextMessage(MSG& msg){
    while(running()){
        auto result=MsgWaitForMultipleObjectsEx(1,&timer,INFINITE,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
        if(result==WAIT_OBJECT_0)advance(milliseconds());
        else if(result==WAIT_FAILED){cancel();break;}
        if(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE))return msg.message!=WM_QUIT;
    }
    return GetMessageW(&msg,nullptr,0,0);
}
}
