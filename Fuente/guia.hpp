#pragma once
#include <array>
// A read-only reference, independent of tabs and of the user's document.
namespace quick {
struct Example {int command; LPCWSTR result; wstring source; LPCWSTR keys;};
inline vector<Example> examples(){
    auto text=tx(L"texto",L"text",L"qillqa");
    auto title=tx(L"Título",L"Heading",L"Uma suti");
    auto link=tx(L"Enlace",L"Link",L"T’inkina");
    auto image=tx(L"Imagen",L"Image",L"Siq’i");
    auto quote=tx(L"Cita",L"Quote",L"Hukpa rimasqan");
    auto list=tx(L"Elemento",L"Item",L"Raki");
    return {
        {Strong,tx(L"Negrita",L"Bold",L"Rakhu"),L"**"+wstring(text)+L"**",L"Ctrl+B"},
        {Emphasis,tx(L"Cursiva",L"Italic",L"Kinrasqa"),L"*"+wstring(text)+L"*",L"Ctrl+I"},
        {Cross,tx(L"Tachado",L"Strikethrough",L"Chakasqa"),L"~~"+wstring(text)+L"~~",L"Ctrl+Alt+U"},
        {Hyperlink,link,L"["+wstring(link)+L"](https://…)",L"Ctrl+K"},
        {Mono,tx(L"Código",L"Code",L"Código"),L"`"+wstring(text)+L"`",tx(L"Ctrl+Mayús+K",L"Ctrl+Shift+K",L"Ctrl+Shift+K")},
        {Picture,image,L"!["+wstring(image)+L"](foto.jpg)",tx(L"Ctrl+Mayús+I",L"Ctrl+Shift+I",L"Ctrl+Shift+I")},
        {Unordered,list,L"* "+wstring(list),L"Ctrl+L"},
        {Blockquote,quote,L"> "+wstring(quote),L"Ctrl+Q"},
        {HighlightText,tx(L"Resaltado",L"Highlight",L"K’anchachiy"),L"=="+wstring(text)+L"==",tx(L"Ctrl+Mayús+H",L"Ctrl+Shift+H",L"Ctrl+Shift+H")},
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
    cell(446,626,0,43,tx(L"Atajo",L"Shortcut",L"Utqhay ñan"),semibold,pal.fg);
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
    cell(24,620,y,height,tx(L"F1   Guía completa      ·      Esc   Cerrar",L"F1   Full guide      ·      Esc   Close",L"F1   Llapan yanapay      ·      Esc   Wichq’ay"),footFont,pal.muted);
    for(auto f:{normal,semibold,mono,footFont})DeleteObject(f);
}
constexpr int scriptWidth=706,scriptRows=8,scriptFooter=41+32*scriptRows+4;
constexpr int scriptHeight=scriptFooter+106,hideGuideId=101;
inline LPCWSTR hideGuideText(){
    return tx(L"No volver a mostrar esta ventana",L"Prevent this window from appearing again",L"Ama kay t’uquta yapamanta rikuchiychu");
}
// The dropdown and quick reference share the same labels and syntax.
struct ScriptFormat {int command; LPCWSTR name,example,mark;};
inline std::array<ScriptFormat,5> scriptFormats(){
    return {{
        {15,tx(L"Título",L"Title",L"Suti"),tx(L"# El regreso",L"# The Return",L"# Kutiy"),L"#"},
        {4,tx(L"Escena",L"Scene",L"Escena"),tx(L"## INT. ESTACIÓN - DÍA",L"## INT. STATION - DAY",L"## INT. TREN SAYANA - P’UNCHAW"),L"##"},
        {5,tx(L"Personaje",L"Character",L"Runa"),L"### IRENE",L"###"},
        {6,tx(L"Acotación",L"Direction",L"Imayna"),tx(L"(en voz baja)",L"(quietly)",L"(pisi kunkawan)"),L"(…)"},
        {7,tx(L"Transición",L"Transition",L"Tikray"),tx(L"CORTE A:",L"CUT TO:",L"TIKRAY:"),tx(L"MAYÚS. + :",L"CAPS + :",L"ABC + :")}
    }};
}
inline void drawScript(HDC dc,int scale){
    auto u=[&](int n){return MulDiv(n,scale,96);};
    auto face=[&](int n,int weight=400,bool mono=false,bool italic=false){
        return CreateFontW(-u(n),0,0,0,weight,italic,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,
            CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,mono?L"Courier New":L"Segoe UI");
    };
    auto bodyFont=face(15),bold=face(15,600),mono=face(15,400,true),strong=face(15,700,true);
    auto italic=face(15,400,true,true),footerFont=face(13);
    SetBkMode(dc,TRANSPARENT);
    rect(dc,{0,0,u(scriptWidth),u(scriptHeight)},pal.bg);
    rect(dc,{0,0,u(scriptWidth),u(41)},pal.chrome);
    auto cell=[&](int a,int b,int top,int bottom,LPCWSTR value,HFONT f,COLORREF ink){
        label(dc,{u(a),u(top),u(b),u(bottom)},value,f,ink,DT_LEFT);
    };
    cell(22,180,0,41,tx(L"Formato",L"Format",L"Sumaqchay"),bold,pal.fg);
    cell(186,570,0,41,tx(L"Ejemplo o función",L"Example or action",L"Kay hinata"),bold,pal.fg);
    cell(580,700,0,41,tx(L"Marca o tecla",L"Mark or key",L"Unancha"),bold,pal.fg);
    int y=41;
    auto row=[&](LPCWSTR name,LPCWSTR sample,LPCWSTR key,HFONT font,COLORREF color){
        cell(22,180,y,y+32,name,bodyFont,pal.fg);
        cell(186,575,y,y+32,sample,font,color);
        cell(580,700,y,y+32,key,bodyFont,pal.muted);
        y+=32;
    };
    auto rule=[&](){rect(dc,{u(22),u(y),u(scriptWidth-22),u(y)+1},pal.border);y+=4;};
    for(auto f:scriptFormats()){
        auto font=f.command==6?italic:f.command==7?mono:strong;
        auto ink=f.command==5?pal.accent:f.command==6?pal.quote:f.command==7?pal.fg:pal.heading;
        row(f.name,f.example,f.mark,font,ink);
    }
    rule();
    row(tx(L"Diálogo",L"Dialogue",L"Rimay"),tx(L"Tras el nombre o la acotación",L"After a name or direction",L"Sutipa utaq imayna nisqapa qhipanpi"),L"Enter",bodyFont,pal.fg);
    row(tx(L"Completar",L"Complete",L"Hunt’achiy"),tx(L"Personajes y lugares en Visual",L"Names and locations in Visual",L"Rikuypi runakunapa, k’itikunapa sutin"),L"Tab",bodyFont,pal.fg);
    row(tx(L"Comentario",L"Comment",L"Yuyarina"),tx(L"// Pausa breve",L"// Short pause",L"// Pisi suyay"),L"//",mono,pal.quote);
    rect(dc,{0,u(y),u(scriptWidth),u(y)+1},pal.border);
    cell(22,690,y+3,y+33,tx(L"Editar en modo normal puede alterar el formato. Fuente muestra todas las marcas del .md.",
        L"Editing in normal mode can change formatting. Raw shows every marker in the .md file.",
        L"Guionmanta lluqsispaqa qillqapa rikch’aynin tikrakunman. Kikin qillqapi llapan unanchakunata qhaway."),footerFont,pal.fg);
    rect(dc,{0,u(y+69),u(scriptWidth),u(scriptHeight)},pal.chrome);
    cell(22,690,y+69,scriptHeight,tx(L"Alt+G   Modo guion      ·      Ctrl+F1   Esta guía      ·      F1   Ayuda      ·      Esc   Cerrar",
        L"Alt+G   Script mode      ·      Ctrl+F1   This guide      ·      F1   Help      ·      Esc   Close",
        L"Alt+G   Guion      ·      Ctrl+F1   Kay yanapay      ·      F1   Yanapay      ·      Esc   Wichq’ay"),footerFont,pal.muted);
    for(auto f:{bodyFont,bold,mono,strong,italic,footerFont})DeleteObject(f);
}
#ifdef QILLQAY_VALIDAR
inline void (*checkDialog)(HWND)=nullptr;
#endif
inline INT_PTR CALLBACK proc(HWND w,UINT msg,WPARAM key,LPARAM scriptGuide){
    switch(msg){
    case WM_INITDIALOG:{
        int wide=scriptGuide?scriptWidth:width,high=scriptGuide?scriptHeight:height;
        MONITORINFO info{sizeof info};GetMonitorInfoW(MonitorFromWindow(win,MONITOR_DEFAULTTONEAREST),&info);
        auto a=info.rcWork;RECT parent{};GetWindowRect(win,&parent);
        int scale=min({dpi,MulDiv(a.right-a.left-36,96,wide),MulDiv(a.bottom-a.top-px(72),96,high)});
        scale=max(48,scale);SetWindowLongPtrW(w,DWLP_USER,scriptGuide?-scale:scale);
        RECT r{0,0,MulDiv(wide,scale,96),MulDiv(high,scale,96)};
        winScale::adjust(&r,DWORD(GetWindowLongW(w,GWL_STYLE)),FALSE,DWORD(GetWindowLongW(w,GWL_EXSTYLE)),winScale::window(w));
        LONG ww=r.right-r.left,hh=r.bottom-r.top;
        SetWindowPos(w,nullptr,max(a.left,min(a.right-ww,(parent.left+parent.right-ww)/2)),
            max(a.top,min(a.bottom-hh,(parent.top+parent.bottom-hh)/2)),ww,hh,SWP_NOZORDER|SWP_NOACTIVATE);
        SetWindowTextW(w,scriptGuide?tx(L"Guía rápida de guion",L"Script quick reference",L"Guion yanapay"):
            tx(L"Guía rápida de Markdown",L"Markdown quick reference",L"Markdown yanapay"));
        themes::frame(w,cfg.dark(),pal);
        if(scriptGuide){
            auto u=[&](int n){return MulDiv(n,scale,96);};
            auto box=CreateWindowExW(0,L"BUTTON",hideGuideText(),WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_AUTOCHECKBOX,
                u(22),u(scriptFooter+32),u(390),u(29),w,HMENU(INT_PTR(hideGuideId)),instance,nullptr);
            if(box){
                SetWindowTheme(box,L"",L"");
                auto font=CreateFontW(-u(14),0,0,0,400,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,
                    CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
                send(box,WM_SETFONT,WPARAM(font),FALSE);
                CheckDlgButton(w,hideGuideId,cfg.hideScriptGuide()?BST_CHECKED:BST_UNCHECKED);
            }
        }
#ifdef QILLQAY_VALIDAR
        if(checkDialog)checkDialog(w);
#endif
        return TRUE;
    }
    case WM_ERASEBKGND:return TRUE;
    case WM_PAINT:{PAINTSTRUCT ps{};auto dc=BeginPaint(w,&ps);
        int scale=int(GetWindowLongPtrW(w,DWLP_USER));
        if(scale<0)drawScript(dc,-scale);else draw(dc,scale);
        EndPaint(w,&ps);return TRUE;}
    case WM_HELP:EndDialog(w,2);return TRUE;
    case WM_CTLCOLORSTATIC:case WM_CTLCOLORBTN:{
        auto dc=HDC(key);SetTextColor(dc,pal.fg);SetBkColor(dc,pal.bg);SetDCBrushColor(dc,pal.bg);
        return INT_PTR(GetStockObject(DC_BRUSH));
    }
    case WM_COMMAND:
        if(LOWORD(key)==hideGuideId && HIWORD(key)==BN_CLICKED && GetDlgItem(w,hideGuideId)){
            auto hide=IsDlgButtonChecked(w,hideGuideId)==BST_CHECKED;
            if(!cfg.setHideScriptGuide(hide)){
                CheckDlgButton(w,hideGuideId,cfg.hideScriptGuide()?BST_CHECKED:BST_UNCHECKED);
                MessageBoxW(w,tx(L"No se pudo guardar la preferencia.",L"Could not save this preference.",
                    L"Manam akllasqaykita waqaychayta atikunchu."),L"Qillqay",MB_ICONWARNING);
            }
            return TRUE;
        }
        if(LOWORD(key)==IDCANCEL || LOWORD(key)==IDOK){EndDialog(w,0);return TRUE;}
        break;
    case WM_DESTROY:
        if(auto box=GetDlgItem(w,hideGuideId)){
            auto font=HFONT(send(box,WM_GETFONT));send(box,WM_SETFONT,0,FALSE);
            if(font)DeleteObject(font);
        }
        break;
    case WM_CLOSE:EndDialog(w,0);return TRUE;
    }
    return FALSE;
}
inline bool show(bool scriptGuide){
    auto result=DialogBoxParamW(instance,MAKEINTRESOURCEW(201),win,proc,scriptGuide);
    if(result==2)action(Guide);
    return result!=-1;
}
}
