#pragma once
#include <oleauto.h>
namespace script {
// Remember the first visible source character in each pane. Pixel offsets
// from the old layout can exceed RichEdit's new vertical range after reflow.
int topCharacter(HWND w,Mode m,const Projection& view){
    auto line=send(w,EM_GETFIRSTVISIBLELINE);
    int first=max(0,int(send(w,EM_LINEINDEX,line)));
    return m==Source?first:view.right(first);
}
void restoreTop(HWND w,Mode m,const Projection& view,int raw,POINT& scroll){
    int pos=m==Source?raw:view.visible(raw);
    int line=int(send(w,EM_EXLINEFROMCHAR,0,pos));
    send(w,WM_VSCROLL,SB_TOP);
    if(line>0){
        SCROLLINFO info{sizeof info,SIF_RANGE|SIF_PAGE};
        if(!GetScrollInfo(w,SB_VERT,&info) || !info.nPage || info.nMax-info.nMin+1>int(info.nPage))
            send(w,EM_LINESCROLL,0,line);
    }
    ptr(w,EM_GETSCROLLPOS,0,&scroll);
}
void toggle(){
    if(doc().guide || composing)return;
    if(doc().mode==Reader)mode(Visual);
    remember();auto& d=doc();auto mark=scriptMark(d.raw);
    bool shared=sidePane.open() && sidePane.index==active;
    if(shared)settlePane();
    auto first=topCharacter(surface(),d.mode,projection);
    auto other=shared?topCharacter(sidePane.window(),sidePane.mode,sidePane.view):0;
    wstring tag=mark.present?L"":wstring(scriptTag)+L"\n";
    auto move=[&](int i){
        return i<mark.start?i:max(i,mark.end)-mark.end+mark.start+length(tag);
    };
    pending=0;d.history.grouping=false;
    {
        FrameUpdate frame;
        applyChange({{mark.start,mark.end},tag},{move(d.sel.a),move(d.sel.b)},false,false);
        d.scroll={};
        if(shared)sidePane.scroll={};
        render(true,false);
        restoreTop(surface(),d.mode,projection,first?move(first):0,d.scroll);
        if(shared)restoreTop(sidePane.window(),sidePane.mode,sidePane.view,other?move(other):0,sidePane.scroll);
    }
    SetFocus(surface());
    if(!mark.present && !cfg.hideScriptGuide())quick::show(true);
}
namespace tags {
#ifdef QILLQAY_VALIDAR
inline void (*checkDialog)(HWND)=nullptr;
#endif
void populate(HWND dlg,const ScriptWords& words){
    auto field=[&](int id,const wstring& tag){
        SetDlgItemTextW(dlg,id,tag.substr(1,tag.size()-2).c_str());
    };
    field(101,words.time);field(102,words.alt);
}
bool validate(HWND dlg,ScriptWords& result){
    auto time=controlText(GetDlgItem(dlg,101)),alt=controlText(GetDlgItem(dlg,102));
    auto problem=makeScriptWords(trim(time),trim(alt),result);
    const wchar_t* hint=nullptr;
    switch(problem){
    case WordError::Invalid:
        hint=tx(L"Empieza con una letra. Máximo 32 caracteres sin espacios.",
                L"Start with a letter. Use up to 32 characters without spaces.",
                L"Qillqawan qallariy. 32 sananpakama, mana ch’usaqniyuq.");break;
    case WordError::Duplicate:
        hint=tx(L"Usa una palabra distinta para cada etiqueta.",L"Choose two different words.",L"Iskay hukniray simita akllay.");break;
    case WordError::Reserved:
        hint=tx(L"Etiqueta reservada. Elige otra palabra.",
                L"Reserved tag. Choose another word.",
                L"Kay unanchaqa akllasqañam. Huk simita akllay.");break;
    default:
        hint=tx(L"Se aplica a todos tus guiones en esta PC.",
                L"Applies to all scripts on this PC.",
                L"Kay PC nisqapi llapan guionkunapaqmi.");break;
    }
    bool ok=problem==WordError::None;
    SetDlgItemTextW(dlg,111,ok?(L"// "+result.time+L" 15 s").c_str():L"");
    SetDlgItemTextW(dlg,121,ok?(L"//"+result.alt+tx(L" ¿Ya llegó?",L" Is it here?",L" ¿Ñachu chayamun?")).c_str():L"");
    SetDlgItemTextW(dlg,130,hint);
    EnableWindow(GetDlgItem(dlg,IDOK),ok);
    return ok;
}
INT_PTR CALLBACK proc(HWND dlg,UINT msg,WPARAM wp,LPARAM lp){
    switch(msg){
    case WM_INITDIALOG:
        SetWindowLongPtrW(dlg,DWLP_USER,lp);
        themes::frame(dlg,cfg.dark(),pal);
        SetWindowTextW(dlg,scriptTagsLabel());
        SetDlgItemTextW(dlg,100,tx(L"Escribe una palabra por campo, sin corchetes.",
            L"Enter one word per field without brackets.",
            L"Sapa t’aqapi huk simita qillqay. Ama [ ] nisqata churaychu."));
        SetDlgItemTextW(dlg,110,tx(L"Duración objetivo",L"Target duration",L"Akllasqa pacha"));
        SetDlgItemTextW(dlg,120,tx(L"Diálogo alternativo",L"Alternate dialogue",L"Huk rimay"));
        SetDlgItemTextW(dlg,103,tx(L"Restablecer",L"Restore defaults",L"Kutichiy"));
        SetDlgItemTextW(dlg,IDOK,tx(L"Guardar",L"Save",L"Waqaychay"));
        SetDlgItemTextW(dlg,IDCANCEL,tx(L"Cancelar",L"Cancel",L"Saqiy"));
        for(int id:{101,102})send(GetDlgItem(dlg,id),EM_SETLIMITTEXT,ScriptWords::limit+1);
        populate(dlg,cfg.scriptWords);
#ifdef QILLQAY_VALIDAR
        if(checkDialog)checkDialog(dlg);
#endif
        return TRUE;
    case WM_CTLCOLORDLG:case WM_CTLCOLORSTATIC:case WM_CTLCOLOREDIT:{
        HDC dc=HDC(wp);
        int id=GetDlgCtrlID(HWND(lp));
        auto bg=msg==WM_CTLCOLOREDIT?pal.chrome:pal.bg;
        auto ink=id==111 || id==121?pal.accent:pal.fg;
        SetBkColor(dc,bg);SetTextColor(dc,ink);SetDCBrushColor(dc,bg);
        return INT_PTR(GetStockObject(DC_BRUSH));
    }
    case WM_COMMAND:{
        int id=LOWORD(wp);ScriptWords values;
        if((id==101 || id==102) && HIWORD(wp)==EN_CHANGE){validate(dlg,values);return TRUE;}
        if(id==103){populate(dlg,defaultWords);return TRUE;}
        if(id==IDCANCEL){EndDialog(dlg,IDCANCEL);return TRUE;}
        if(id==IDOK){
            if(!validate(dlg,values))return TRUE;
            if(!cfg.saveScriptWords(values)){
                SetDlgItemTextW(dlg,130,tx(L"No se pudieron guardar las etiquetas.",L"Could not save the tags.",L"Unanchakunata manam waqaychayta atikunchu."));
                return TRUE;
            }
            *reinterpret_cast<ScriptWords*>(GetWindowLongPtrW(dlg,DWLP_USER))=std::move(values);
            EndDialog(dlg,IDOK);return TRUE;
        }
        break;
    }
    case WM_CLOSE:EndDialog(dlg,IDCANCEL);return TRUE;
    }
    return FALSE;
}
}
void editWords(){
    ScriptWords chosen;
    if(DialogBoxParamW(instance,MAKEINTRESOURCEW(205),win,tags::proc,LPARAM(&chosen))==IDOK)
        applyScriptWords(chosen);
}
struct Input {LPCWSTR title;wstring value;};
#ifdef QILLQAY_VALIDAR
inline LPCWSTR testAnswer=nullptr;
#endif
INT_PTR CALLBACK inputProc(HWND dlg,UINT msg,WPARAM wp,LPARAM lp){
    if(msg==WM_INITDIALOG){
        SetWindowLongPtrW(dlg,DWLP_USER,lp);auto& data=*reinterpret_cast<Input*>(lp);
        themes::frame(dlg,cfg.dark(),pal);
        SetWindowTextW(dlg,data.title);SetDlgItemTextW(dlg,101,data.value.c_str());
        SetDlgItemTextW(dlg,IDOK,tx(L"Aceptar",L"OK",L"Chaskiy"));
        SetDlgItemTextW(dlg,IDCANCEL,tx(L"Cancelar",L"Cancel",L"Saqiy"));
#ifdef QILLQAY_VALIDAR
        if(testAnswer){
            SetDlgItemTextW(dlg,101,testAnswer);
            PostMessageW(dlg,WM_COMMAND,IDOK,0);
        }
#endif
        return TRUE;
    }
    if(msg!=WM_COMMAND)return FALSE;
    if(LOWORD(wp)==IDOK){
        auto& data=*reinterpret_cast<Input*>(GetWindowLongPtrW(dlg,DWLP_USER));
        int n=GetWindowTextLengthW(GetDlgItem(dlg,101));wstring text(n+1,0);
        GetDlgItemTextW(dlg,101,text.data(),n+1);text.resize(n);data.value=trim(text);
        if(data.value.empty()){MessageBeep(MB_ICONINFORMATION);return TRUE;}
    }else if(LOWORD(wp)!=IDCANCEL)return FALSE;
    EndDialog(dlg,LOWORD(wp));return TRUE;
}
bool prompt(LPCWSTR title,wstring& value){
    Input data{title,value};
    if(DialogBoxParamW(instance,MAKEINTRESOURCEW(204),win,inputProc,LPARAM(&data))!=IDOK)return false;
    value=std::move(data.value);return true;
}
void jump(int pos){
    doc().sel={pos,pos};render(true,true);SetFocus(surface());
}
void insertBlock(const Row& row,wstring line,bool separate=true){
    auto mark=scriptMark(doc().raw);
    int a=max(row.a,mark.end),b=max(row.b,mark.end);
    if(b>a)a=b;
    if(b!=row.a)line=(separate?L"\n\n":L"\n")+line;
    replaceRange({a,b},line);
}
bool complete(){
    if(doc().mode!=Visual || doc().guide)return false;
    remember();auto& d=doc();
    Plan p(d.raw,cfg.scriptWords);if(!p.enabled || d.sel.a<scriptMark(d.raw).end || !d.sel.empty())return false;
    auto r=p.rows[p.index(d.sel.a)];
    if(r.b!=d.sel.a || r.role==Shot || r.role==Plain || internal(r.role))return false;
    auto line=trim(p.value(r));
    bool cue=line==L"###" || at(line,0,L"### ");
    bool scene=line==L"##" || at(line,0,L"## ");
    if(cue || scene)line=trim(line.substr(cue?3:2));
    wstring prefixText=upper(line);
    if(prefixText.size()>80)return false;
    vector<wstring> options;
    auto add=[&](const wstring& s,bool place){
        if(options.size()<30 && upper(s).find(prefixText)==0)options.push_back(place?L"## "+s:L"### "+s+L"\n");
    };
    if(!scene)for(auto& who:p.cast)if(who.speeches>1 || who.name!=prefixText || who.card>=0)add(who.name,false);
    if(!cue)for(auto& place:p.places)add(place,true);
    if(options.empty() && !prefixText.empty())return false;
    HMENU list=menu();int i=10;
    for(auto& option:options)item(list,i++,wstring(trim(option)).c_str());
    if(!options.empty())divider(list);
    if(!scene)item(list,1,tx(L"Nuevo personaje…",L"New character…",L"Musuq runa…"));
    if(!cue)item(list,2,tx(L"Nueva escena…",L"New scene…",L"Musuq escena…"));
    POINT pt{};GetCaretPos(&pt);pt.y+=px(23);ClientToScreen(surface(),&pt);
    int chosen=TrackPopupMenu(list,TPM_RETURNCMD|TPM_RIGHTBUTTON,pt.x,pt.y,0,win,nullptr);DestroyMenu(list);
    if(!chosen)return true;
    wstring value=prefixText;
    if(chosen>=10)value=options[chosen-10];
    else{
        if(!prompt(chosen==1?tx(L"Personaje",L"Character",L"Runa"):tx(L"Escena",L"Scene",L"Escena"),value))return true;
        value=chosen==1?L"### "+upper(value)+L"\n":L"## "+upper(value);
    }
    replaceRange({r.a,r.b},value);return true;
}
// Speak plain text only, with the installed Windows voice. No network or SSML.
struct Narrator {
    ComPtr<IDispatch> voice;
    bool say(const wstring& text){
        if(!voice){
            CLSID cls{};
            if(FAILED(CLSIDFromProgID(L"SAPI.SpVoice",&cls)) ||
               FAILED(CoCreateInstance(cls,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(voice.GetAddressOf()))))return false;
        }
        wchar_t name[]=L"Speak";LPOLESTR method=name;DISPID id{};
        if(FAILED(voice->GetIDsOfNames(IID_NULL,&method,1,LOCALE_USER_DEFAULT,&id)))return false;
        VARIANT args[2]{};args[0].vt=VT_I4;args[0].lVal=1|2|16;
        args[1].vt=VT_BSTR;args[1].bstrVal=SysAllocString(text.c_str());
        DISPPARAMS params{args,nullptr,2,0};
        auto hr=voice->Invoke(id,IID_NULL,LOCALE_USER_DEFAULT,DISPATCH_METHOD,&params,nullptr,nullptr,nullptr);
        VariantClear(&args[1]);return SUCCEEDED(hr);
    }
    void stop(){if(voice){say(L"");voice.Reset();}}
    ~Narrator(){stop();}
};
wstring report(const Plan& p){
    wstring result=to_wstring(p.scenes.size())+tx(L" escenas",L" scenes",L" escena")+L"   ·   "+
        to_wstring(p.cast.size())+tx(L" personajes",L" characters",L" runa");
    if(p.secondsAV || p.goal){
        result+=L"   ·   "+to_wstring(p.secondsAV)+L" s";
        if(p.goal)result+=L" / "+to_wstring(p.goal)+L" s";
    }
    if(p.spokenWords)result+=L"   ·   "+to_wstring(p.spokenWords)+tx(L" palabras de diálogo",L" spoken words",L" rimasqa simi")+
        L"   ·   ≈ "+to_wstring((60LL*p.spokenWords+72)/145)+tx(L" s a 145 palabras/min",L" s at 145 words/min",L" s (145 simi/min)");
    return result;
}
// Move only adjacent scenes. Act headings, metadata and the script marker
// remain in place. One patch makes the entire move a single undo operation.
bool moveScene(const Plan& p,int i,int delta){
    int j=i+delta;
    if(i<0 || j<0 || max(i,j)>=int(p.scenes.size()))return false;
    auto& a=p.scenes[min(i,j)];auto& b=p.scenes[max(i,j)];
    if(a.end!=b.start)return false;
    wstring first(p.text.substr(a.start,a.end-a.start)),second(p.text.substr(b.start,b.end-b.start));
    if(second.back()!='\n')second+=L"\n\n";
    else if(!at(second,length(second)-2,L"\n\n"))second+=L'\n';
    int dest=a.start+(i<j?length(second):0);
    replaceRange({a.start,b.end},second+first,dest,dest);return true;
}
struct Board {
    const Plan& plan;
    int selected=0;
    Narrator narrator;
    explicit Board(const Plan& p,int current):plan(p),selected(max(0,current)){}
    wstring preview()const{
        auto scene=plan.scenes[selected];
        auto text=plan.text.substr(scene.start,scene.end-scene.start);
        Projection clean;clean.parse(wstring(scriptTag)+L"\n"+wstring(text),{-1,-1},cfg.scriptWords);
        wstring result;
        for(auto c:clean.text){if(c=='\n')result+='\r';result+=c;}
        return result;
    }
    void update(HWND dlg){
        narrator.stop();
        auto& scenes=plan.scenes;
        EnableWindow(GetDlgItem(dlg,103),doc().mode!=Reader && selected>0 && scenes[selected-1].end==scenes[selected].start);
        EnableWindow(GetDlgItem(dlg,104),doc().mode!=Reader && selected+1<int(scenes.size()) && scenes[selected].end==scenes[selected+1].start);
        SetDlgItemTextW(dlg,102,preview().c_str());
    }
    void init(HWND dlg){
        themes::frame(dlg,cfg.dark(),pal);
        SetWindowTextW(dlg,tx(L"Escenas",L"Scene cards",L"Escenakuna"));
        SetDlgItemTextW(dlg,100,report(plan).c_str());
        SetDlgItemTextW(dlg,IDOK,tx(L"Ir a escena",L"Go to scene",L"Riy"));
        SetDlgItemTextW(dlg,IDCANCEL,tx(L"Cerrar",L"Close",L"Wichq’ay"));
        SetDlgItemTextW(dlg,103,tx(L"↑ Subir",L"↑ Move up",L"↑ Wichay"));
        SetDlgItemTextW(dlg,104,tx(L"↓ Bajar",L"↓ Move down",L"↓ Uray"));
        SetDlgItemTextW(dlg,106,tx(L"Leer / Parar",L"Play / Stop",L"Uyariy / Sayay"));
        for(int i=0;i<int(plan.scenes.size());++i){
            wstring text=to_wstring(i+1)+L"   "+plan.scenes[i].name;
            SendDlgItemMessageW(dlg,101,LB_ADDSTRING,0,LPARAM(text.c_str()));
        }
        SendDlgItemMessageW(dlg,101,LB_SETCURSEL,selected,0);update(dlg);
    }
};
INT_PTR CALLBACK boardProc(HWND dlg,UINT msg,WPARAM wp,LPARAM lp){
    if(msg==WM_INITDIALOG){
        SetWindowLongPtrW(dlg,DWLP_USER,lp);reinterpret_cast<Board*>(lp)->init(dlg);return TRUE;
    }
    if(msg!=WM_COMMAND)return FALSE;
    auto* b=reinterpret_cast<Board*>(GetWindowLongPtrW(dlg,DWLP_USER));if(!b)return FALSE;
    int id=LOWORD(wp);
    if(id==101 && HIWORD(wp)==LBN_DBLCLK)id=IDOK;
    if(id==101 && HIWORD(wp)==LBN_SELCHANGE){
        int i=int(SendDlgItemMessageW(dlg,101,LB_GETCURSEL,0,0));
        if(i>=0 && i<int(b->plan.scenes.size())){b->selected=i;b->update(dlg);}
    }else if(id==106){
        if(b->narrator.voice){b->narrator.stop();}
        else if(!b->narrator.say(b->preview()))MessageBoxW(dlg,tx(L"No hay voz disponible.",L"No voice available.",L"Manam kunka kanchu."),L"Qillqay",MB_OK);
    }else if(id==IDOK || id==IDCANCEL || id==103 || id==104)EndDialog(dlg,id);
    else return FALSE;
    return TRUE;
}
void showBoard(const Plan& p,int scene){
    Board b(p,scene);
    if(p.scenes.empty()){alert(tx(L"Usa ## para marcar cada escena.",L"Start scenes with ##.",L"Escenata ## nisqawan qallariy."));return;}
    int result=int(DialogBoxParamW(instance,MAKEINTRESOURCEW(203),win,boardProc,LPARAM(&b)));
    int id=b.selected;
    if(result==IDOK)jump(p.scenes[id].start);
    else if(result==103 || result==104)moveScene(p,id,result==103?-1:1);
}
void insertAlternative(const Plan& p,int idx){
    const auto& row=p.rows[idx];
    if(row.role!=Speech)return;
    // Reuse a pending alternative without overwriting any dialogue.
    if(idx+1<int(p.rows.size()) && p.rows[idx+1].role==Alternative){
        const auto& next=p.rows[idx+1];
        auto line=p.value(next);
        auto comment=scriptComment(line,cfg.scriptWords);
        if(trim(line.substr(comment.body)).empty()){
            if(comment.tagEnd==length(line))replaceRange({next.b,next.b},L" ");
            else jump(next.b);
            SetFocus(surface());
            return;
        }
    }
    insertBlock(row,L"//"+cfg.scriptWords.alt+L" ",false);
    SetFocus(surface());
}
int dialogueIndex(const Plan& p,int idx){
    while(idx>0 && p.rows[idx].role==Alternative)--idx;
    return p.rows[idx].role==Speech?idx:-1;
}
void swapAlternative(const Plan& p,int idx){
    int start=dialogueIndex(p,idx);
    if(start<0)return;
    const auto& main=p.rows[start];
    // Rotate filled dialogue lines, keeping each tag, separator and empty draft in
    // its original slot. The order lives entirely in the Markdown.
    auto body=[&](const Row& row,int offset){
        auto line=p.value(row);
        auto words=trim(line.substr(offset));
        int a=row.a+int(words.data()-line.data());
        return Range{a,a+length(words)};
    };
    auto first=body(main,0);
    int end=first.b,nextLength=0;
    wstring rotated;
    for(int i=start+1;i<int(p.rows.size()) && p.rows[i].role==Alternative;++i){
        const auto& alt=p.rows[i];
        auto slot=body(alt,scriptComment(p.value(alt),cfg.scriptWords).body);
        if(slot.empty())continue;
        if(!nextLength)nextLength=slot.size();
        rotated+=p.text.substr(slot.a,slot.size());
        rotated+=p.text.substr(end,slot.a-end);
        end=slot.b;
    }
    if(!nextLength)return;
    rotated+=p.text.substr(first.a,first.size());
    // A single edit keeps Undo atomic and the selection on the active line.
    int caret=first.a;
    replaceRange({first.a,end},rotated,caret,doc().sel.empty()?caret:caret+nextLength);
}
HMENU peopleMenu(const Plan& p,bool edit){
    HMENU cast=menu();int i=0;
    for(auto& who:p.cast){
        if(i>=4000)break;
        HMENU person=menu();
        auto info=to_wstring(who.words)+tx(L" palabras",L" words",L" simi")+L" · "+
                  to_wstring(who.scenes.size())+tx(L" escenas",L" scenes",L" escena");
        item(person,1,info.c_str(),false,false);
        int id=100+3*i++;
        item(person,id,tx(L"PDF de sus escenas…",L"Export sides to PDF…",L"Escenankunata PDFman…"),false,who.speeches>0);
        item(person,id+1,tx(L"Ficha del personaje…",L"Character profile…",L"Runamanta…"),false,doc().mode!=Reader);
        item(person,id+2,tx(L"Insertar personaje",L"Insert cue",L"Runata yapay"),false,edit);
        submenu(cast,person,who.name.c_str());
    }
    return cast;
}
// Apply a format to an ordinary line. Keep other blocks and inline markup
// intact, especially case-sensitive link destinations and image references.
bool formatLine(int choice,const Plan& plan,const Row& row,Range sel){
    if(sel.a<row.a || sel.b>row.b || row.role==Plain || row.role==Shot || internal(row.role))return false;
    auto line=trim(plan.value(row));
    if(choice==4 || choice==5){
        if(at(line,0,L"### "))line=trim(line.substr(4));
        else if(at(line,0,L"## "))line=trim(line.substr(3));
        else if(at(line,0,L"# "))line=trim(line.substr(2));
        else if(heading(row.role) && choice==4)return false;
    }
    if(!line.empty() && row.role!=ActionLine && row.role!=Speech && row.role!=Speaker &&
       !((choice==4 || choice==5) && heading(row.role)))return false;
    if(line.find_first_of(L"[]<>*_~\x60\\")!=View::npos)return false;
    wstring result;
    int inside=0;
    switch(choice){
    case 4:result=L"## "+wstring(line);break;
    case 5:result=L"### "+upper(line);break;
    case 6:result=L"("+wstring(line)+L")";inside=line.empty()?1:0;break;
    case 7:
        if(line.empty())return false;
        result=upper(line);
        if(result.back()!=L':')result+=L':';
        break;
    default:return false;
    }
    if((choice==5 || choice==4) && row.actor>=0 && row.role==Speech)result=L"\n"+result;
    int caret=row.a+length(result)-inside;
    if(plan.value(row)!=result)replaceRange({row.a,row.b},result,caret,caret);
    return true;
}
HMENU toolsMenu(const Plan& p,int idx,bool edit){
    HMENU list=menu();
    item(list,2,report(p).c_str(),false,false);
    item(list,13,tx(L"Guía rápida de guion\tCtrl+F1",L"Script quick reference\tCtrl+F1",L"Guion yanapay\tCtrl+F1"));
    item(list,16,(wstring(scriptTagsLabel())+L"…").c_str());
    divider(list);
    item(list,3,tx(L"Escenas y orden…\tAlt+9",L"Scene cards and order…\tAlt+9",L"Escenakuna…\tAlt+9"));
    auto castTitle=tx(L"Personajes\tAlt+0",L"Characters\tAlt+0",L"Runakuna\tAlt+0");
    if(!p.cast.empty())submenu(list,peopleMenu(p,edit),castTitle);
    else item(list,14,castTitle,false,false);
    if(edit){
        divider(list);
        for(auto format:quick::scriptFormats()){
            auto text=wstring(format.name)+L"\t"+format.mark;
            item(list,format.command,text.c_str());
        }
        divider(list);
        int speech=dialogueIndex(p,idx);
        bool hasAlt=speech>=0 && speech+1<int(p.rows.size()) && p.rows[speech+1].role==Alternative;
        item(list,9,tx(L"Insertar variante\tAlt+5",L"Insert alternate line\tAlt+5",L"Huk rimayta yapay\tAlt+5"),false,p.rows[idx].role==Speech);
        item(list,10,tx(L"Siguiente variante\tAlt+6",L"Next alternate line\tAlt+6",L"Qatiq rimay\tAlt+6"),false,hasAlt);
    }
    return list;
}
void tools(int choice){
    remember();auto& d=doc();Plan p(d.raw,cfg.scriptWords);if(!p.enabled || d.guide)return;
    int idx=p.index(d.sel.a);auto& row=p.rows[idx];
    bool edit=d.mode!=Reader && d.sel.a>=scriptMark(d.raw).end;
    if(!choice)choice=popupAtButton(toolsMenu(p,idx,edit),ScriptTools);
    if(choice==14){
        if(p.cast.empty()){MessageBeep(MB_ICONINFORMATION);return;}
        choice=popupAtButton(peopleMenu(p,edit),ScriptTools);
    }
    if(!choice)return;
    if(choice==13){quick::show(true);return;}
    if(choice==16){editWords();return;}
    if(choice==3){showBoard(p,row.scene);return;}
    if(choice>=100){
        int actor=(choice-100)/3;
        if(actor>=int(p.cast.size()))return;
        auto& who=p.cast[actor];
        switch((choice-100)%3){
        case 0:{auto copy=p.sides(actor,true);exportPdf({},false,true,true,&copy);return;}
        case 1:{
            if(d.mode==Reader)return;
            wstring label=wstring(L"// ")+commentLabel(CommentType::Profile,uiLanguage)+L" "+who.name+L" · ",value;
            auto mark=scriptMark(d.raw);Range range{mark.end,mark.end};
            if(who.card>=0){
                auto& card=p.rows[who.card];
                range={card.a,card.b};
                auto line=p.value(card);auto sep=line.find(L" · ");
                // Editing a profile changes only its description, even when
                // the original uses a different language or an older prefix.
                if(sep!=View::npos){
                    label=line.substr(0,sep+3);value=line.substr(sep+3);
                }else label=wstring(line)+L" · ";
            }
            if(prompt(who.name.c_str(),value))replaceRange(range,label+value+(who.card<0?L"\n":L""));
            return;
        }
        case 2:if(edit)insertBlock(row,L"### "+who.name+L"\n");return;
        }
    }
    if(!edit)return;
    if(choice==15){action(H1);return;}
    if(choice>=4 && choice<=7 && formatLine(choice,p,row,d.sel))return;
    wstring value;
    switch(choice){
    case 4:
        if(prompt(tx(L"Escena",L"Scene",L"Escena"),value))insertBlock(row,L"## "+upper(value)+L"\n\n");
        break;
    case 5:
        if(prompt(tx(L"Personaje",L"Character",L"Runa"),value)){
            value=upper(value);
            if(speaker(value).empty()){alert(tx(L"Usa un nombre corto sin signos especiales.",L"Use a short name without special characters.",L"Pisi sutita churay, mana huk sananpayuq."));return;}
            insertBlock(row,L"### "+value+L"\n");
        }
        break;
    case 6:
        if(prompt(tx(L"Acotación",L"Direction",L"Imayna"),value))insertBlock(row,L"("+value+L")\n",false);
        break;
    case 7:
        value=tx(L"CORTE A:",L"CUT TO:",L"TIKRAY:");
        if(prompt(tx(L"Transición",L"Transition",L"Tikray"),value)){
            if(value.back()!=L':')value+=L':';
            insertBlock(row,upper(value)+L"\n\n");
        }
        break;
    case 9:insertAlternative(p,idx);break;
    case 10:swapAlternative(p,idx);break;
    }
}
}
