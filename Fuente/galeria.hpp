#pragma once

// The picker is a modal Windows dialog with native, keyboard-focusable buttons.
// Painting a sample never reformats the user's document.
namespace themes{
constexpr int dialogId=201,buttonBase=3200;
#ifdef QILLQAY_VALIDAR
// Let the integration tests exercise our dialog before it becomes visible.
inline void (*checkDialog)(HWND)=nullptr;
#endif
inline LPCWSTR displayName(int i){
    if(i==classicLight)return tx(L"Tawantinsuyu Claro",L"Tawantinsuyu Light",L"Tawantinsuyu K’anchay");
    if(i==classicDark)return tx(L"Tawantinsuyu Oscuro",L"Tawantinsuyu Dark",L"Tawantinsuyu Tuta");
    return i<size?catalog[i].name:cfg.entries[i].name.c_str();
}
struct Gallery {
    static constexpr int width=744,height=456,columns=4;
    HWND dialog=nullptr;
    int total()const{return height+(cfg.count()>size?62:0);}
    int unit=96,hot=-1;
    HFONT title=nullptr,caption=nullptr,sample=nullptr,tag=nullptr;
    HBRUSH background=nullptr;
    int dp(int n)const{return MulDiv(n,unit,96);}
    RECT bounds(int i)const{
        int x=20+(i%columns)*178,y=i<columns?47:220+(i/columns-1)*108;
        return {dp(x),dp(y),dp(x+168),dp(y+98)};
    }
    HFONT makeFont(int h,int weight,LPCWSTR face)const{
        return CreateFontW(-dp(h),0,0,0,weight,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,DEFAULT_PITCH,face);
    }
    void prepare(int scale){
        unit=scale;
        title=makeFont(16,600,L"Segoe UI");caption=makeFont(14,550,L"Segoe UI");
        sample=makeFont(27,650,L"Segoe UI");tag=makeFont(12,400,L"Segoe UI");
        background=CreateSolidBrush(pal.bg);
    }
    ~Gallery(){
        for(auto f:{title,caption,sample,tag})if(f)DeleteObject(f);
        if(background)DeleteObject(background);
    }
    void paintBase(HDC dc)const{
        SetBkMode(dc,TRANSPARENT);
        RECT r{0,0,dp(width),dp(total())};FillRect(dc,&r,background);
        for(int j=0;j<2;j++){
            int y=j?177:5;
            symbols::draw(dc,{dp(19),dp(y),dp(40),dp(y+40)},j?symbols::Icon::Moon:symbols::Icon::Sun,dp(16),pal.accent,pal.bg);
            auto name=j?tx(L"Oscuros",L"Dark",L"Tutayaq"):tx(L"Claros",L"Light",L"K’anchay");
            label(dc,{dp(48),dp(y),dp(230),dp(y+40)},name,title,pal.fg,DT_LEFT);
            if(!j){
                auto hint=tx(L"Elige un tema  ·  Esc para cancelar",L"Choose a theme  ·  Esc to cancel",L"Rikch’ayta akllay  ·  Esc lluqsinapaq");
                label(dc,{dp(231),dp(y),dp(724),dp(y+40)},hint,tag,pal.muted,DT_RIGHT);
            }
        }
        rect(dc,{dp(20),dp(164),dp(724),dp(164)+1},pal.border);
        if(cfg.count()>size){
            rect(dc,{dp(20),dp(451),dp(724),dp(451)+1},pal.border);
            label(dc,{dp(20),dp(455),dp(207),dp(509)},tx(L"Mis temas",L"My themes",L"Rikch’ayniykuna"),title,pal.fg,DT_LEFT);
        }
    }
    void tile(HDC dc,int i,RECT area,bool focused,bool pressed=false) const{
        SetBkMode(dc,TRANSPARENT);
        auto p=cfg.colors(i);
        const int x=area.left,y=area.top;
        const bool chosen=cfg.current==i;
        const bool focus=focused || i==hot || pressed;
        auto box=[&](int l,int t,int right,int b){return RECT{x+dp(l),y+dp(t),x+dp(right),y+dp(b)};};
        FillRect(dc,&area,background);
        rect(dc,area,focus||chosen?pal.accent:pal.border,12);
        auto inner=area;int edge=std::max(1,dp(focus||chosen?2:1));
        InflateRect(&inner,-edge,-edge);
        rect(dc,inner,p.bg,10);
        // Sample heading, body and inline accent. The swatches match actual
        // link, code and list-marker colors in the visual editor.
        label(dc,box(13,4,70,43),L"Aa",sample,p.heading,DT_LEFT);
        for(int n=0;n<3;n++){
            int a=105+17*n;
            rect(dc,box(a,17,a+11,28),n==0?p.accent:n==1?p.syntax:p.mark,12);
        }
        rect(dc,box(14,43,92,46),p.fg,3);
        rect(dc,box(97,43,150,46),p.accent,3);
        rect(dc,box(14,51,67,54),p.muted,3);
        rect(dc,box(72,51,115,54),p.muted,3);
        rect(dc,box(5,63,163,93),p.chrome,6);
        auto name=wstring(displayName(i))+(cfg.entries[i].edited()?L" ·":L"");
        auto line=box(12,61,160,94);
        SIZE text{};auto prev=SelectObject(dc,caption);
        GetTextExtentPoint32W(dc,name.c_str(),length(name),&text);
        SelectObject(dc,prev);
        label(dc,line,name,text.cx>line.right-line.left?tag:caption,p.fg,DT_LEFT);
        if(chosen)symbols::draw(dc,box(65,6,90,40),symbols::Icon::Check,dp(16),p.accent,p.bg);
        if(focused){auto ring=inner;InflateRect(&ring,-dp(3),-dp(3));DrawFocusRect(dc,&ring);}
    }
    void hover(int next){
        if(next==hot)return;
        int previous=hot;hot=next;
        for(auto i:{previous,hot})if(i>=0)InvalidateRect(GetDlgItem(dialog,buttonBase+i),nullptr,FALSE);
    }
    static LRESULT CALLBACK button(HWND w,UINT msg,WPARAM key,LPARAM l,UINT_PTR,DWORD_PTR ref){
        auto& self=*reinterpret_cast<Gallery*>(ref);int i=GetDlgCtrlID(w)-buttonBase;
        if(msg==WM_GETDLGCODE)return DefSubclassProc(w,msg,key,l)|DLGC_WANTARROWS;
        if(msg==WM_KEYDOWN){
            int change=key==VK_LEFT?-1:key==VK_RIGHT?1:key==VK_UP?-columns:key==VK_DOWN?columns:0;
            if(change){
                int next=(i+size+change)%size;
                SendMessageW(self.dialog,WM_NEXTDLGCTL,reinterpret_cast<WPARAM>(GetDlgItem(self.dialog,buttonBase+next)),TRUE);
                return 0;
            }
        }
        if(msg==WM_MOUSEMOVE && self.hot!=i){
            TRACKMOUSEEVENT track{sizeof track,TME_LEAVE,w,0};TrackMouseEvent(&track);self.hover(i);
        }
        if(msg==WM_MOUSELEAVE && self.hot==i)self.hover(-1);
        if(msg==WM_SETCURSOR){SetCursor(LoadCursorW(nullptr,IDC_HAND));return TRUE;}
        return DefSubclassProc(w,msg,key,l);
    }
    void init(HWND w){
        dialog=w;
        RECT r{};GetWindowRect(win,&r);
        MONITORINFO mi{sizeof mi};GetMonitorInfoW(MonitorFromWindow(win,MONITOR_DEFAULTTONEAREST),&mi);
        auto work=mi.rcWork;
        int scale=int(winScale::window(w));
        scale=min(scale,MulDiv(int(work.right-work.left)-40,96,width));
        scale=min(scale,MulDiv(int(work.bottom-work.top)-px(74),96,total()));
        prepare(max(64,scale));
        RECT outer{0,0,dp(width),dp(total())};
        winScale::adjust(&outer,DWORD(GetWindowLongPtrW(w,GWL_STYLE)),FALSE,DWORD(GetWindowLongPtrW(w,GWL_EXSTYLE)),winScale::window(w));
        int ww=outer.right-outer.left,hh=outer.bottom-outer.top;
        int x=max(int(work.left),min(int(work.right)-ww,(int(r.left+r.right)-ww)/2));
        int y=max(int(work.top),min(int(work.bottom)-hh,(int(r.top+r.bottom)-hh)/2));
        SetWindowPos(w,nullptr,x,y,ww,hh,SWP_NOZORDER|SWP_NOACTIVATE);
        SetWindowTextW(w,tx(L"Temas · Qillqay",L"Themes · Qillqay",L"Rikch’aykuna · Qillqay"));
        frame(w,cfg.dark(),pal);
        for(int i=0;i<size;i++){
            auto a=bounds(i);
            auto b=CreateWindowExW(0,L"BUTTON",displayName(i),WS_CHILD|WS_TABSTOP|WS_VISIBLE|BS_OWNERDRAW,
                a.left,a.top,a.right-a.left,a.bottom-a.top,w,reinterpret_cast<HMENU>(INT_PTR(buttonBase+i)),instance,nullptr);
            SetWindowSubclass(b,button,1,reinterpret_cast<DWORD_PTR>(this));
        }
        if(cfg.count()>size){
            auto list=CreateWindowExW(0,L"COMBOBOX",L"",WS_CHILD|WS_VISIBLE|WS_TABSTOP|CBS_DROPDOWNLIST|WS_VSCROLL,
                dp(214),dp(468),dp(370),dp(220),w,HMENU(3310),instance,nullptr);
            auto use=CreateWindowExW(0,L"BUTTON",tx(L"Usar tema",L"Use theme",L"Akllay"),WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_PUSHBUTTON,
                dp(596),dp(464),dp(128),dp(34),w,HMENU(3311),instance,nullptr);
            for(auto child:{list,use})send(child,WM_SETFONT,reinterpret_cast<WPARAM>(caption),TRUE);
            for(int i=size;i<cfg.count();++i)send(list,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(displayName(i)));
            send(list,CB_SETCURSEL,max(0,cfg.current-size));
        }
        SetFocus(GetDlgItem(w,cfg.current>=size?3310:buttonBase+cfg.current));
    }
    static INT_PTR CALLBACK proc(HWND w,UINT msg,WPARAM key,LPARAM l){
        auto self=reinterpret_cast<Gallery*>(GetWindowLongPtrW(w,DWLP_USER));
        if(msg==WM_INITDIALOG){
            self=reinterpret_cast<Gallery*>(l);
            SetWindowLongPtrW(w,DWLP_USER,l);self->init(w);
#ifdef QILLQAY_VALIDAR
            if(checkDialog)checkDialog(w);
#endif
            return FALSE;
        }
        if(!self)return FALSE;
        switch(msg){
        case WM_PAINT:{
            PAINTSTRUCT ps{};auto dc=BeginPaint(w,&ps);self->paintBase(dc);EndPaint(w,&ps);return TRUE;
        }
        case WM_ERASEBKGND:return TRUE;
        case WM_DRAWITEM:{
            const auto& d=*reinterpret_cast<DRAWITEMSTRUCT*>(l);int i=int(d.CtlID)-buttonBase;
            if(i<0||i>=size)return FALSE;
            self->tile(d.hDC,i,d.rcItem,(d.itemState&ODS_FOCUS) && !(d.itemState&ODS_NOFOCUSRECT),(d.itemState&ODS_SELECTED)!=0);
            return TRUE;
        }
        case WM_COMMAND:{
            int id=LOWORD(key);
            if(id==IDCANCEL){EndDialog(w,0);return TRUE;}
            if(id==IDOK)id=GetDlgCtrlID(GetFocus());
            if(id==3311 || (id==3310 && LOWORD(key)==IDOK)){
                int idx=int(send(GetDlgItem(w,3310),CB_GETCURSEL));
                if(idx>=0)EndDialog(w,size+idx+1);
                return TRUE;
            }
            if(id>=buttonBase && id<buttonBase+size && HIWORD(key)==BN_CLICKED){
                EndDialog(w,id-buttonBase+1);return TRUE;
            }
            return FALSE;
        }
        case WM_CLOSE:EndDialog(w,0);return TRUE;
        }
        return FALSE;
    }
};
inline int choose(){
    Gallery gallery;
    auto result=DialogBoxParamW(instance,MAKEINTRESOURCEW(dialogId),win,Gallery::proc,reinterpret_cast<LPARAM>(&gallery));
    if(result==-1)alert(tx(L"No se pudo abrir la galería de temas.",L"Unable to open themes.",L"Manam rikch’aykunata kichayta atikunchu."));
    return int(result)-1;
}
}
