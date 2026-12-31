#pragma once
#include "ventana_enlace.hpp"
#include "destinos.hpp"
// Destinations are resolved only after a deliberate Ctrl+click. Hovering
// never opens a file, checks the network or reparses the whole document.
namespace links {
#ifdef QILLQAY_VALIDAR
inline wstring requested;
inline int calls=0;
#endif
inline void external(const wstring& target){
#ifdef QILLQAY_VALIDAR
    requested=target;++calls;
#else
    linkwindow::open(target);
#endif
}
inline void openFailed(){
    alert(tx(L"Windows no pudo abrir este vínculo. Revisa la dirección y la aplicación predeterminada.",
                 L"Windows could not open the link. Check the address and default app.",
                 L"Windows manam t’inkinata kichayta atinchu. Ñanninta, imawan kichanaykitapas qhaway."));
}
inline bool jumpToSlug(View key){
    auto& d=doc();View raw=d.raw;
    wchar_t fence=0;
    for(int a=0;a<length(raw);){
        int b=lineEnd(raw,a);
        auto line=raw.substr(a,b-a);
        if((at(line,0,L"\x60\x60\x60") || at(line,0,L"~~~")) && (!fence || fence==line[0]))fence=fence?0:line[0];
        auto p=prefix(line);
        if(!fence && p.type>=Heading && p.type<=6 && slug(line.substr(p.size))==key){
            int pos=visual()?projection.visible(a):a;
            auto w=surface();selectRange(w,{pos,pos});send(w,EM_SCROLLCARET);
            // Place the heading near the top, so the section below is readable.
            POINTL atChar{};POINT scroll{};RECT area{};
            send(w,EM_POSFROMCHAR,reinterpret_cast<WPARAM>(&atChar),pos);
            ptr(w,EM_GETRECT,0,&area);ptr(w,EM_GETSCROLLPOS,0,&scroll);
            scroll.y=max(0L,scroll.y+atChar.y-area.top);
            ptr(w,EM_SETSCROLLPOS,0,&scroll);remember();return true;
        }
        a=b+1;
    }
    return false;
}
inline bool goToHeading(View name){
    auto key=slug(name);if(key.empty())return false;
    if(jumpToSlug(key))return true;
    // Some Markdown generators keep both spaces around removed punctuation.
    // Only fold repeated dashes when there is no exact matching heading.
    auto end=std::unique(key.begin(),key.end(),[](wchar_t a,wchar_t b){return a=='-' && b=='-';});
    if(end==key.end())return false;
    key.erase(end,key.end());return jumpToSlug(key);
}
inline void follow(wstring target){
    target=destination(std::move(target));
    if(web(target)){external(target);return;}
    auto split=target.find_first_of(L"?#");
    auto suffix=split==wstring::npos?wstring{}:target.substr(split);
    if(split!=wstring::npos)target.resize(split);
    if(!target.empty() || suffix.empty() || suffix.front()!='#'){
        auto path=resolve(target,doc().path);
        if(!suffix.empty() && suffix.front()=='?' && !html(path))path.clear();
        auto kind=type(path);
        if(path.empty()){
            bool relative=!target.empty() && target.find(L':')==wstring::npos &&
                          target.front()!='/' && target.front()!='\\';
            if(relative && doc().path.empty())
                alert(tx(L"Guarda la nota para abrir enlaces relativos a su carpeta.",
                         L"Save the note first so Qillqay can resolve links relative to its folder.",
                         L"Ñawpaqta qillqaykita waqaychay, chay wayaqapi t’inkinakunata kichanaykipaq."));
            else
                alert(tx(L"Enlace no válido o no compatible. Revisa la dirección HTTP o HTTPS o la ruta del archivo local.",
                         L"Invalid or unsupported link. Check the HTTP or HTTPS address or the local file path.",
                         L"Mana allin t’inkina. HTTP, HTTPS utaq qillqapa ñanninta qhaway."));
            return;
        }
        if(kind==Type::Unsupported){
            alert(tx(L"Qillqay no abre este tipo de archivo.\n",L"Qillqay cannot open this file type.\n",
                     L"Qillqayqa manam kay rikch’aq qillqata kichayta atinchu.\n")+files::name(path));return;
        }
        auto attrs=GetFileAttributesW(path.c_str());
        if(attrs==INVALID_FILE_ATTRIBUTES || (attrs&FILE_ATTRIBUTE_DIRECTORY)){
            alert(tx(L"No se encontró el archivo.\n",L"File not found.\n",L"Manam qillqa tarisqachu.\n")+path);return;
        }
        if(kind==Type::External){
            if(!suffix.empty() && html(path)){
                auto url=pageUrl(path,suffix);
                if(url.empty()){openFailed();return;}
                external(url);
            }else external(path);
            return;
        }
        if(!openFile(path) || _wcsicmp(doc().path.c_str(),path.c_str()))return;
    }
    auto anchor=suffix.empty()?wstring{}:decode(View(suffix).substr(1));
    if(!anchor.empty() && !goToHeading(anchor))
        alert(tx(L"No se encontró ese título.",L"Heading not found.",L"Manam uma suti tarisqachu."));
}
// In source view parse just the selected row. Check its fence context only
// on activation so mouse motion stays independent of document length.
inline bool fenced(View text,int end){
    wchar_t marker=0;
    for(int a=0;a<end;a=lineEnd(text,a)+1){
        if((at(text,a,L"\x60\x60\x60") || at(text,a,L"~~~")) && (!marker || text[a]==marker))marker=marker?0:text[a];
    }
    return marker!=0;
}
inline Range locate(const Document& file,Mode mode,const Projection& p,int index,bool click){
    auto& raw=file.raw;
    const bool source=mode==Source;
    if(index<0 || index>=length(source?raw:p.text))return {};
    int pos=source?index:p.right(index);
    if(pos<0 || pos>=length(raw))return {};
    int row=lineStart(raw,pos),end=lineEnd(raw,pos);
    if(source){
        if(end-row>16384)return {};
        Projection local;auto line=View(raw).substr(row,end-row);
        if(line.size()>1 && line.front()=='|' && line.back()=='|')
            local.inlineText(line,0,length(line));
        else local.parse(line);
        for(auto& f:local.spans)if(f.style==Link && row+f.raw.a<=pos && pos<row+f.raw.b){
            if(click && fenced(raw,row))return {};
            return {row+f.target.a,row+f.target.b};
        }
    }else{
        for(size_t i=p.firstSpan(row);i<p.spans.size() && p.spans[i].raw.a<=end;++i){
            auto& f=p.spans[i];
            if(f.style==Link && f.raw.a<=pos && pos<f.raw.b && f.target.b<=length(raw))return f.target;
        }
    }
    return {};
}
inline Range hit(HWND w,POINT pt,bool click){
    if(!ready || busy || composing || active<0)return {};
    bool other=sidePane.open() && sidePane.window()==w;
    if((!other && w!=surface()) || (other && sidePane.stale))return {};
    auto& file=other?sidePane.file():doc();
    auto mode=other?sidePane.mode:file.mode;
    auto& view=other?sidePane.view:projection;
    RECT rc{};ptr(w,EM_GETRECT,0,&rc);if(!PtInRect(&rc,pt))return {};
    if(mode!=Source){
        auto cell=tablas::cellHit(w,pt);
        if(cell.index>=0)return cell.target;
    }
    POINTL where{pt.x,pt.y};
    int i=int(ptr(w,EM_CHARFROMPOS,0,&where));
    const auto size=length(mode==Source?file.raw:view.text);
    if(i<0 || i>size)return {};
    // RichEdit returns a caret boundary, sometimes the character just
    // after the one under the mouse. Reject empty margins and blank rows.
    auto position=[&](int ch){
        POINTL p{};send(w,EM_POSFROMCHAR,reinterpret_cast<WPARAM>(&p),ch);return p;
    };
    auto a=position(i);
    if(i>0 && (i==size || a.x>pt.x || a.y>pt.y))a=position(--i);
    if(i>=size || pt.x<a.x || pt.y<a.y)return {};
    auto b=position(i+1);
    int em=MulDiv(viewPoints(),dpi,72);
    int width=b.y==a.y && b.x>a.x?int(b.x-a.x):em;
    if(pt.x>=a.x+width || pt.y>=a.y+em*2)return {};
    return locate(file,mode,view,i,click);
}
struct Press {HWND pane=nullptr; const Document* file=nullptr; Range range{}; wstring target;};
inline Press press;
inline bool mouse(HWND w,UINT msg,WPARAM wp,LPARAM lp){
    if(msg==WM_SETCURSOR && LOWORD(lp)==HTCLIENT && GetKeyState(VK_CONTROL)<0){
        POINT p{};GetCursorPos(&p);ScreenToClient(w,&p);
        if(!hit(w,p,false).empty()){SetCursor(LoadCursorW(nullptr,IDC_HAND));return true;}
    }
    if(press.pane==w){
        if(msg==WM_CAPTURECHANGED || msg==WM_KILLFOCUS || msg==WM_CANCELMODE || (msg==WM_KEYDOWN && wp==VK_ESCAPE)){
            press={};if(GetCapture()==w)ReleaseCapture();return false;
        }
        if(msg==WM_LBUTTONUP){
            auto held=std::move(press);press={};
            if(GetCapture()==w)ReleaseCapture();
            if(w==surface() && held.file==&doc()){
                auto r=hit(w,{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)},true);
                if(r.a==held.range.a && r.b==held.range.b && doc().raw.compare(r.a,r.size(),held.target)==0)
                    follow(std::move(held.target));
            }
            return true;
        }
    }
    if((msg!=WM_LBUTTONDOWN && msg!=WM_LBUTTONDBLCLK) || !(wp&MK_CONTROL) || w!=surface())return false;
    auto r=hit(w,{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)},true);
    if(r.empty())return false;
    pictures::clear();
    press={w,&doc(),r,doc().raw.substr(r.a,r.size())};
    SetCapture(w);SetCursor(LoadCursorW(nullptr,IDC_HAND));return true;
}
}
