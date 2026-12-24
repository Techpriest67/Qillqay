#pragma once
// A read-only reference, independent of tabs and of the user's document.
namespace quick {
struct Example {int command; LPCWSTR result; wstring source; LPCWSTR keys;};
inline vector<Example> examples(){
    auto text=tx(L"texto",L"text",L"qillqa");
    auto title=tx(L"Título",L"Heading",L"Uma suti");
    auto link=tx(L"Enlace",L"Link",L"Tinkina");
    auto image=tx(L"Imagen",L"Image",L"Rikch’ay");
    auto quote=tx(L"Cita",L"Quote",L"Rimay");
    auto list=tx(L"Elemento",L"Item",L"Raki");
    return {
        {Strong,tx(L"Negrita",L"Bold",L"Raku"),L"**"+wstring(text)+L"**",L"Ctrl+B"},
        {Emphasis,tx(L"Cursiva",L"Italic",L"Kinrasqa"),L"*"+wstring(text)+L"*",L"Ctrl+I"},
        {Cross,tx(L"Tachado",L"Strikethrough",L"Chakasqa"),L"~~"+wstring(text)+L"~~",L"Ctrl+Alt+U"},
        {Hyperlink,link,L"["+wstring(link)+L"](https://…)",L"Ctrl+K"},
        {Mono,tx(L"Código",L"Code",L"Código"),L"`"+wstring(text)+L"`",tx(L"Ctrl+Mayús+K",L"Ctrl+Shift+K",L"Ctrl+Shift+K")},
        {Picture,image,L"!["+wstring(image)+L"](foto.jpg)",tx(L"Ctrl+Mayús+I",L"Ctrl+Shift+I",L"Ctrl+Shift+I")},
        {Unordered,list,L"* "+wstring(list),L"Ctrl+L"},
        {Blockquote,quote,L"> "+wstring(quote),L"Ctrl+Q"},
        {HighlightText,tx(L"Resaltado",L"Highlight",L"K’anchaq"),L"=="+wstring(text)+L"==",tx(L"Ctrl+Mayús+H",L"Ctrl+Shift+H",L"Ctrl+Shift+H")},
        {H1,L"H1",L"# "+wstring(title),L"Ctrl+1"},
        {H2,L"H2",L"## "+wstring(title),L"Ctrl+2   /   Ctrl+H"},
        {H3,L"H3",L"### "+wstring(title),L"Ctrl+3   /   Ctrl+H ×2"}
    };
}
constexpr int width=638,height=510;
inline void draw(HDC dc,int scale){
    auto u=[&](int n){return MulDiv(n,scale,96);};
    auto face=[&](int n,int weight=400,bool italic=false,bool strike=false,bool under=false,bool code=false){
        return CreateFontW(-u(n),0,0,0,weight,italic,under,strike,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,
            CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,code?L"Consolas":L"Segoe UI");
    };
    auto normal=face(15),semibold=face(15,600),mono=face(15,400,false,false,false,true),footFont=face(13);
    SetBkMode(dc,TRANSPARENT);
    rect(dc,{0,0,u(width),u(height)},pal.bg);
    rect(dc,{0,0,u(width),u(43)},pal.chrome);
    auto cell=[&](int a,int b,int top,int bottom,const wstring& value,HFONT f,COLORREF ink){
        label(dc,{u(a),u(top),u(b),u(bottom)},value,f,ink,DT_LEFT);
    };
    cell(24,190,0,43,tx(L"Resultado",L"Result",L"Lluqsiq"),semibold,pal.fg);
    cell(209,430,0,43,L"Markdown",semibold,pal.fg);
    cell(446,626,0,43,tx(L"Atajo",L"Shortcut",L"Utqay ñan"),semibold,pal.fg);
    int y=43;
    for(auto& row:examples()){
        int id=row.command;
        bool heading=id==H1 || id==H2 || id==H3;
        HFONT custom=nullptr;
        if(heading || id==Emphasis || id==Hyperlink || id==Cross || id==Blockquote)
            custom=face(heading?24-3*(id-H1):15,heading?650:400,id==Emphasis || id==Blockquote,id==Cross,id==Hyperlink);
        auto f=custom?custom:id==Strong?semibold:id==Mono?mono:normal;
        COLORREF color=id==Hyperlink?pal.link:id==Blockquote?pal.quote:heading?pal.heading:pal.fg;
        if(id==Mono || id==HighlightText){
            auto old=SelectObject(dc,f);SIZE extent{};
            GetTextExtentPoint32W(dc,row.result,lstrlenW(row.result),&extent);SelectObject(dc,old);
            rect(dc,{u(20),u(y+6),u(28)+extent.cx,u(y+29)},id==Mono?pal.code:pal.highlightBg(),4);
            color=id==Mono?pal.syntax:pal.highlightInk();
        }
        wstring value=row.result;
        if(id==Unordered)value=L"•  "+value;
        if(id==Blockquote)rect(dc,{u(24),u(y+7),u(27),u(y+28)},pal.accent);
        if(id==Picture){
            int x=u(24),cy=u(y+17);
            auto pen=CreatePen(PS_SOLID,max(1,u(1)),pal.accent);
            auto prior=SelectObject(dc,pen);auto brush=SelectObject(dc,GetStockObject(NULL_BRUSH));
            RoundRect(dc,x,cy-u(7),x+u(19),cy+u(8),u(4),u(4));
            MoveToEx(dc,x+u(1),cy+u(5),nullptr);LineTo(dc,x+u(7),cy);LineTo(dc,x+u(10),cy+u(3));
            LineTo(dc,x+u(14),cy-u(1));LineTo(dc,x+u(18),cy+u(3));
            Ellipse(dc,x+u(4),cy-u(4),x+u(7),cy-u(1));
            SelectObject(dc,brush);SelectObject(dc,prior);DeleteObject(pen);
        }
        cell(id==Blockquote?36:id==Picture?51:24,195,y,y+35,value,f,color);
        cell(209,435,y,y+35,row.source,mono,pal.fg);
        cell(446,629,y,y+35,row.keys,normal,pal.muted);
        if(custom)DeleteObject(custom);
        y+=35;
    }
    rect(dc,{0,u(y),u(width),u(y)+1},pal.border);
    cell(24,620,y,height,tx(L"F1   Guía completa      ·      Esc   Cerrar",L"F1   Full guide      ·      Esc   Close",L"F1   Llapa yanapay      ·      Esc   Wichq’ay"),footFont,pal.muted);
    for(auto f:{normal,semibold,mono,footFont})DeleteObject(f);
}
#ifdef QILLQAY_VALIDAR
inline void (*checkDialog)(HWND)=nullptr;
#endif
inline INT_PTR CALLBACK proc(HWND w,UINT msg,WPARAM key,LPARAM){
    switch(msg){
    case WM_INITDIALOG:{
        MONITORINFO info{sizeof info};GetMonitorInfoW(MonitorFromWindow(win,MONITOR_DEFAULTTONEAREST),&info);
        auto a=info.rcWork;RECT parent{};GetWindowRect(win,&parent);
        int scale=min({dpi,MulDiv(a.right-a.left-36,96,width),MulDiv(a.bottom-a.top-px(72),96,height)});
        scale=max(48,scale);SetWindowLongPtrW(w,DWLP_USER,scale);
        RECT r{0,0,MulDiv(width,scale,96),MulDiv(height,scale,96)};
        winScale::adjust(&r,DWORD(GetWindowLongW(w,GWL_STYLE)),FALSE,DWORD(GetWindowLongW(w,GWL_EXSTYLE)),winScale::window(w));
        LONG ww=r.right-r.left,hh=r.bottom-r.top;
        SetWindowPos(w,nullptr,max(a.left,min(a.right-ww,(parent.left+parent.right-ww)/2)),
            max(a.top,min(a.bottom-hh,(parent.top+parent.bottom-hh)/2)),ww,hh,SWP_NOZORDER|SWP_NOACTIVATE);
        SetWindowTextW(w,tx(L"Guía rápida de Markdown",L"Markdown quick reference",L"Markdown yanapay"));
        themes::frame(w,cfg.dark(),pal);
#ifdef QILLQAY_VALIDAR
        if(checkDialog)checkDialog(w);
#endif
        return TRUE;
    }
    case WM_ERASEBKGND:return TRUE;
    case WM_PAINT:{PAINTSTRUCT ps{};auto dc=BeginPaint(w,&ps);draw(dc,int(GetWindowLongPtrW(w,DWLP_USER)));EndPaint(w,&ps);return TRUE;}
    case WM_HELP:EndDialog(w,2);return TRUE;
    case WM_COMMAND:if(LOWORD(key)==IDCANCEL || LOWORD(key)==IDOK){EndDialog(w,0);return TRUE;}break;
    case WM_CLOSE:EndDialog(w,0);return TRUE;
    }
    return FALSE;
}
inline bool show(){
    auto result=DialogBoxParamW(instance,MAKEINTRESOURCEW(201),win,proc,0);
    if(result==2)action(Guide);
    return result!=-1;
}
}
