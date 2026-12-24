#pragma once
// A rendered picture occupies exactly one RichEdit character. Never replace
// the binary data on resize: edit only the width hint in the Markdown.
namespace pictures {
struct Hit {
    Span span{};
    RECT box{};
    int corner=-1; // TL, TR, BL, BR
};
struct Selection {
    HWND pane=nullptr;
    const Document* file=nullptr;
    Span span{};
};
inline Selection selected;
inline RECT bounds(HWND w,const Span& span){
    POINTL start{};send(w,EM_POSFROMCHAR,reinterpret_cast<WPARAM>(&start),span.show.a);
    return {start.x,start.y,start.x+span.imageW,start.y+span.imageH};
}
inline POINT vertex(RECT r,int i){
    return {i&1?r.right:r.left,i&2?r.bottom:r.top};
}
inline bool current(HWND w){
    return selected.pane==w && editable(w) && selected.file==&doc() && doc().mode==Visual && ready && !busy;
}
inline int cornerAt(RECT r,POINT pt,int radius){
    int nearest=-1;
    for(int i=0;i<4;++i){
        auto p=vertex(r,i);
        int distance=int(max(abs(pt.x-p.x),abs(pt.y-p.y)));
        if(distance<=radius){nearest=i;radius=distance-1;}
    }
    return nearest;
}
inline bool hit(HWND w,POINT point,Hit& found){
    if(!projection.imageColumn || !editable(w) || doc().mode!=Visual || !ready || composing || busy)return false;
    if(current(w)){
        RECT r=bounds(w,selected.span);
        int corner=cornerAt(r,point,px(9));
        if(corner>=0){found={selected.span,r,corner};return true;}
    }
    POINTL location{point.x,point.y};
    int i=int(ptr(w,EM_CHARFROMPOS,0,&location));
    auto& text=projection.text;
    if(i<0 || i>length(text) || ((i==length(text) || text[i]!=L'▧') && (!i || text[i-1]!=L'▧')))return false;
    for(auto& span:projection.spans){
        if(span.style!=Image || !span.imageW || i<span.show.a || i>span.show.b)continue;
        RECT r=bounds(w,span);
        if(!PtInRect(&r,point))continue;
        found={span,r,cornerAt(r,point,px(9))};
        return true;
    }
    return false;
}
inline void resize(const Span& span,int percent){
    auto& d=doc();
    if(d.mode!=Visual || span.raw.b>length(d.raw) || imagePercent(d.raw,span)==percent)return;
    remember();
    auto patch=resizedImage(d.raw,span,percent);
    auto next=d.sel;
    moveCaret(next,patch.range,length(patch.text));
    d.history.grouping=false;
    applyChange(std::move(patch),next,false,false);
    render(true,false);
}
inline HMENU sizes(int percent){
    auto m=menu();
    item(m,0,tx(L"Ancho de imagen",L"Image width",L"Rikch’aypa anchun"),false,false);
    item(m,1,tx(L"Automático",L"Automatic",L"Kikillan"));
    for(int value:{25,50,75,100})item(m,1+value,(to_wstring(value)+L" %").c_str());
    if(percent && percent%25)item(m,1+percent,(to_wstring(percent)+L" %").c_str());
    CheckMenuRadioItem(m,1,101,1+percent,MF_BYCOMMAND);
    divider(m);
    item(m,150,tx(L"Editar Markdown",L"Edit Markdown",L"Markdown tikray"));
    return m;
}
inline void popup(HWND w,const Span& span,POINT pt){
    auto& d=doc();
    auto m=sizes(imagePercent(d.raw,span));
    ClientToScreen(w,&pt);
    auto choice=TrackPopupMenu(m,TPM_RETURNCMD|TPM_RIGHTBUTTON,pt.x,pt.y,0,win,nullptr);
    DestroyMenu(m);
    if(!choice || active<0 || &doc()!=&d || w!=surface() || d.mode!=Visual)return;
    if(choice==150){
        remember();d.sel={span.inside.a,span.inside.a};render(true,true);
    }else if(choice<=101)resize(span,choice-1);
}
struct Drag {
    HWND pane=nullptr;
    Hit start{};
    POINT mouse{};
    int percent=0;
    RECT frame{};
};
inline Drag drag;
inline bool clear(){
    HWND w=selected.pane;
    if(!w)return false;
    selected={};
    bool captured=drag.pane && GetCapture()==w;
    drag={};
    if(captured)ReleaseCapture();
    InvalidateRect(w,nullptr,FALSE);
    return true;
}
inline void paint(HWND w,HDC dc){
    if(!current(w))return;
    RECT r=drag.percent?drag.frame:bounds(w,selected.span);
    auto border=CreateSolidBrush(pal.accent);
    FrameRect(dc,&r,border);
    int radius=max(4,px(5));
    for(int i=0;i<4;++i){
        auto p=vertex(r,i);
        RECT grip{p.x-radius,p.y-radius,p.x+radius+1,p.y+radius+1};
        FillRect(dc,&grip,border);InflateRect(&grip,-px(2),-px(2));
        FillRect(dc,&grip,GetSysColorBrush(COLOR_WINDOW));
    }
    DeleteObject(border);
    if(drag.percent){
        RECT badge{r.right-px(68),max(0L,r.top)+px(9),r.right-px(9),max(0L,r.top)+px(35)};
        rect(dc,badge,pal.bg,5);SetBkMode(dc,TRANSPARENT);
        label(dc,badge,to_wstring(drag.percent)+L" %",smallFont,pal.accent);
    }
}
inline void draw(HWND w){
    if(selected.pane!=w)return;
    HDC dc=GetDC(w);
    if(dc){paint(w,dc);ReleaseDC(w,dc);}
}
inline void cursor(int corner){
    SetCursor(LoadCursorW(nullptr,corner<0?IDC_HAND:(corner==0 || corner==3?IDC_SIZENWSE:IDC_SIZENESW)));
}
inline void update(HWND w,POINT p){
    auto& start=drag.start;
    int dx=(p.x-drag.mouse.x)*(start.corner&1?1:-1);
    int dy=(p.y-drag.mouse.y)*(start.corner&2?1:-1);
    if(max(abs(dx),abs(dy))<=px(2) && !drag.percent)return;
    // Project motion onto the diagonal. Anchor the opposite corner during preview.
    double x=start.span.imageW,y=start.span.imageH;
    double scale=1.0+(dx*x+dy*y)/(x*x+y*y);
    int width=images::column(w);
    int percent=clamp(int(x*scale*100/width+0.5),10,100);
    if(percent==drag.percent)return;
    drag.percent=percent;
    auto& r=drag.frame;
    r=start.box;
    int scaled=MulDiv(width,percent,100);
    int height=MulDiv(start.span.imageH,scaled,start.span.imageW);
    if(start.corner&1)r.right=r.left+scaled;else r.left=r.right-scaled;
    if(start.corner&2)r.bottom=r.top+height;else r.top=r.bottom-height;
    InvalidateRect(w,nullptr,FALSE);
}
inline bool mouse(HWND w,UINT msg,WPARAM wp,LPARAM lp){
    if(selected.pane==w){
        if(msg==WM_KILLFOCUS || msg==WM_CANCELMODE || msg==WM_PASTE || msg==WM_CHAR ||
           (msg==WM_CAPTURECHANGED && drag.pane)){clear();return false;}
        if(msg==WM_KEYDOWN){clear();return wp==VK_ESCAPE;}
    }
    POINT point{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
    if(drag.pane==w){
        if(msg==WM_MOUSEWHEEL || msg==WM_RBUTTONDOWN || msg==WM_RBUTTONUP)return true;
        if(msg==WM_SETCURSOR){cursor(drag.start.corner);return true;}
        if(msg==WM_MOUSEMOVE || msg==WM_LBUTTONUP){
            if(!current(w)){clear();return true;}
            update(w,point);
            if(msg==WM_LBUTTONUP){
                auto done=drag;drag={};
                if(GetCapture()==w)ReleaseCapture();
                if(done.percent && current(w)){
                    const auto file=selected.file;
                    resize(done.start.span,done.percent);
                    // Reacquire the span after parsing. Keep the handles for
                    // small follow-up adjustments without an extra click.
                    if(editable(w) && &doc()==file && doc().mode==Visual)
                        for(const auto& span:projection.spans)
                            if(span.style==Image && span.imageW && span.raw.a==done.start.span.raw.a){
                                selected={w,file,span};break;
                            }
                }
                InvalidateRect(w,nullptr,FALSE);
            }
            return true;
        }
    }
    if(msg==WM_LBUTTONUP && current(w))return true;
    if(msg!=WM_SETCURSOR && msg!=WM_LBUTTONDOWN && msg!=WM_LBUTTONDBLCLK && msg!=WM_RBUTTONDOWN && msg!=WM_RBUTTONUP)return false;
    if(msg==WM_SETCURSOR){
        if(LOWORD(lp)!=HTCLIENT)return false;
        GetCursorPos(&point);ScreenToClient(w,&point);
    }
    Hit target;
    if(!hit(w,point,target)){
        if(msg==WM_LBUTTONDOWN || msg==WM_RBUTTONDOWN)clear();
        return false;
    }
    if(msg==WM_SETCURSOR){cursor(target.corner);return true;}
    SetFocus(w);
    if(msg==WM_RBUTTONUP){clear();popup(w,target.span,point);return true;}
    selected={w,&doc(),target.span};
    InvalidateRect(w,nullptr,FALSE);
    if(msg==WM_LBUTTONDOWN && target.corner>=0){
        drag={w,target,point,0,{}};
        SetCapture(w);cursor(target.corner);
    }
    return true;
}
}
