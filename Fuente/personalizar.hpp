#pragma once
namespace themes {
#ifdef QILLQAY_VALIDAR
inline void (*checkEditor)(HWND)=nullptr;
#endif
inline LPCWSTR captionFor(int i){
    const LPCWSTR names[]={
        tx(L"Fondo de página",L"Page",L"Raphi"),
        tx(L"Texto",L"Text",L"Qillqa"),
        tx(L"Barras",L"Bars",L"Ñit’inakuna"),
        tx(L"Texto secundario",L"Secondary text",L"Yanapaq qillqa"),
        tx(L"Bordes",L"Borders",L"Patakuna"),
        tx(L"Acento",L"Accent",L"Sumaq llimp’i"),
        tx(L"Control activo",L"Active control",L"Akllasqa"),
        tx(L"Al pasar el ratón",L"Hover",L"Ñit’ina patanpi"),
        tx(L"Títulos",L"Headings",L"Uma sutikuna"),
        tx(L"Enlaces",L"Links",L"T’inkinakuna"),
        tx(L"Citas",L"Quotes",L"Hukpa rimasqan"),
        tx(L"Viñetas y tareas",L"Bullets and tasks",L"Ch’ikukuna, ruranakuna"),
        tx(L"Fondo de código",L"Code background",L"Código ukhun"),
        tx(L"Código",L"Code",L"Código"),
        tx(L"Fondo resaltado",L"Highlight fill",L"K’anchachisqapa ukhun"),
        tx(L"Texto resaltado",L"Highlight text",L"K’anchachisqa qillqa"),
        tx(L"Encabezado",L"Header fill",L"Uma ukhun"),
        tx(L"Texto de cabecera",L"Header text",L"Uma qillqa"),
        tx(L"Cuadrícula",L"Grid",L"Siq’ikuna"),
        tx(L"Texto de celda",L"Cell text",L"Tawak’uchupi qillqa"),
        tx(L"Filas impares",L"Odd rows",L"Ch’ulla wachukuna"),
        tx(L"Filas pares",L"Even rows",L"Masa wachukuna")
    };
    static_assert(std::size(names)==fieldCount);
    return names[i];
}
struct Studio {
    enum {pick=3400,add,reset,removeTheme,nameBox,kind,fontButton,inheritFont,tab=3410,chip=3420,hexBox=3430};
    static constexpr int width=884,height=582;
    HWND dlg=nullptr;
    int scale=96,index=0,page=0;
    bool creating=false,loading=false;
    Style draft{},start{};
    Palette ui=catalog[cfg.dark()?classicDark:classicLight].colors;
    HFONT normal=nullptr,medium=nullptr,hintFont=nullptr,mono=nullptr;
    HBRUSH field=nullptr;
    ~Studio(){for(auto f:{normal,medium,hintFont,mono})if(f)DeleteObject(f);if(field)DeleteObject(field);}
    int u(int n)const{return MulDiv(n,scale,96);}
    RECT box(int x,int y,int w,int h)const{return {u(x),u(y),u(x+w),u(y+h)};}
    HWND child(int id)const{return GetDlgItem(dlg,id);}
    HFONT font(int n,int weight=400,LPCWSTR face=L"Segoe UI",bool italic=false,bool under=false){
        return CreateFontW(-u(n),0,0,0,weight,italic,under,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,DEFAULT_PITCH,face);
    }
    HWND make(int id,LPCWSTR cls,LPCWSTR caption,DWORD style,int x,int y,int w,int h,HFONT f){
        RECT r=box(x,y,w,h);
        HWND control=CreateWindowExW(0,cls,caption,style|WS_CHILD|WS_VISIBLE|WS_TABSTOP,
            r.left,r.top,r.right-r.left,r.bottom-r.top,dlg,reinterpret_cast<HMENU>(INT_PTR(id)),instance,nullptr);
        send(control,WM_SETFONT,reinterpret_cast<WPARAM>(f),TRUE);
        return control;
    }
    void button(int id,LPCWSTR caption,int x,int y,int w,int h=34){
        make(id,L"BUTTON",caption,BS_OWNERDRAW,x,y,w,h,normal);
    }
    int slot(int i)const{return page*8+i;}
    COLORREF& color(int i){return draft.p.*fields[slot(i)];}
    void refreshFont(){
        wstring text=draft.points?draft.face:cfg.baseFace;
        text+=L"   "+to_wstring(draft.points?draft.points:cfg.baseSize)+L" pt";
        SetWindowTextW(child(fontButton),text.c_str());
        EnableWindow(child(inheritFont),draft.points!=0);
    }
    void updated(){
        bool good=true;
        for(int i=0;i<8 && slot(i)<fieldCount;i++){
            COLORREF rgb;
            if(!parseRgb(controlText(child(hexBox+i)),rgb))good=false;
            else color(i)=rgb;
            InvalidateRect(child(chip+i),nullptr,FALSE);
        }
        EnableWindow(child(IDOK),good);
        EnableWindow(child(reset),!good || !(draft==(creating?start:cfg.entries[index].original)));
        InvalidateRect(dlg,nullptr,FALSE);
    }
    void reload(){
        loading=true;
        for(int i=0;i<8;i++){
            bool valid=slot(i)<fieldCount;
            ShowWindow(child(chip+i),valid?SW_SHOW:SW_HIDE);
            ShowWindow(child(hexBox+i),valid?SW_SHOW:SW_HIDE);
            if(!valid)continue;
            SetWindowTextW(child(chip+i),captionFor(slot(i)));
            SetWindowTextW(child(hexBox+i),rgbText(color(i)).c_str());
        }
        for(int i=0;i<3;++i)InvalidateRect(child(tab+i),nullptr,FALSE);
        send(child(kind),CB_SETCURSEL,draft.dark?1:0);
        InvalidateRect(child(pick),nullptr,FALSE);
        refreshFont();loading=false;updated();
    }
    void choose(int i,bool fresh=false){
        index=i;creating=fresh;
        if(!fresh)draft=cfg.entries[i].value;
        start=draft;
        loading=true;
        send(child(pick),CB_SETCURSEL,i);
        bool personal=fresh || i>=size;
        EnableWindow(child(nameBox),personal);EnableWindow(child(kind),personal);
        EnableWindow(child(removeTheme),!fresh && i>=size);
        EnableWindow(child(add),!fresh);
        SetWindowTextW(child(nameBox),fresh?L"":displayName(i));
        SetWindowTextW(child(IDOK),fresh?tx(L"Crear y usar",L"Create and use",L"Ruray, akllay"):
            tx(L"Guardar y usar",L"Save and use",L"Waqaychay, akllay"));
        reload();
        if(fresh)SetFocus(child(nameBox));
    }
    // The native list handles keyboard navigation, accessibility and popups.
    // Draw its collapsed face with the same palette as the rest of the editor.
    static LRESULT CALLBACK combo(HWND w,UINT msg,WPARAM key,LPARAM arg,UINT_PTR,DWORD_PTR ref){
        auto& s=*reinterpret_cast<Studio*>(ref);
        if(msg==WM_ERASEBKGND)return TRUE;
        if(msg==WM_PAINT || msg==WM_PRINT || msg==WM_PRINTCLIENT){
            PAINTSTRUCT ps{};
            HDC dc=msg==WM_PAINT?BeginPaint(w,&ps):reinterpret_cast<HDC>(key);
            int state=SaveDC(dc);SetBkMode(dc,TRANSPARENT);
            RECT r{};GetClientRect(w,&r);
            rect(dc,r,GetFocus()==w?s.ui.accent:s.ui.border,5);
            InflateRect(&r,-1,-1);rect(dc,r,s.ui.code,4);
            int index=int(send(w,CB_GETCURSEL));
            if(index>=0){
                wchar_t value[192]{};send(w,CB_GETLBTEXT,index,reinterpret_cast<LPARAM>(value));
                auto text=r;text.left+=s.u(9);text.right-=s.u(27);
                label(dc,text,value,s.normal,IsWindowEnabled(w)?s.ui.fg:s.ui.muted,DT_LEFT);
            }
            if(IsWindowEnabled(w)){
                r.left=r.right-s.u(27);label(dc,r,L"▾",s.normal,s.ui.muted);
            }
            RestoreDC(dc,state);
            if(msg==WM_PAINT)EndPaint(w,&ps);
            return 0;
        }
        auto handled=DefSubclassProc(w,msg,key,arg);
        if(msg==WM_SETFOCUS || msg==WM_KILLFOCUS || msg==CB_SETCURSEL ||
           msg==WM_KEYUP || msg==WM_ENABLE || msg==WM_LBUTTONUP)InvalidateRect(w,nullptr,FALSE);
        return handled;
    }
    void init(HWND h){
        dlg=h;RECT r{};GetWindowRect(win,&r);
        MONITORINFO mi{sizeof mi};GetMonitorInfoW(MonitorFromWindow(win,MONITOR_DEFAULTTONEAREST),&mi);
        auto work=mi.rcWork;
        scale=max(48,min({int(winScale::window(h)),MulDiv(work.right-work.left-38,96,width),MulDiv(work.bottom-work.top-px(72),96,height)}));
        RECT outer=box(0,0,width,height);
        winScale::adjust(&outer,DWORD(GetWindowLongPtrW(h,GWL_STYLE)),FALSE,DWORD(GetWindowLongPtrW(h,GWL_EXSTYLE)),winScale::window(h));
        int ww=outer.right-outer.left,hh=outer.bottom-outer.top;
        SetWindowPos(h,nullptr,max(int(work.left),min(int(work.right)-ww,(int(r.left+r.right)-ww)/2)),
            max(int(work.top),min(int(work.bottom)-hh,(int(r.top+r.bottom)-hh)/2)),ww,hh,SWP_NOZORDER|SWP_NOACTIVATE);
        SetWindowTextW(h,tx(L"Personalizar tema",L"Customize theme",L"Rikch’ayta tikray"));
        frame(h,cfg.dark(),ui);
        normal=font(14);medium=font(15,600);hintFont=font(13);mono=font(15,400,L"Consolas");
        field=CreateSolidBrush(ui.code);
        constexpr DWORD list=CBS_DROPDOWNLIST|WS_VSCROLL|CBS_HASSTRINGS|CBS_OWNERDRAWFIXED;
        HWND options=make(pick,L"COMBOBOX",L"",list,24,25,300,285,normal);
        for(int i=0;i<cfg.count();i++){
            auto title=wstring(displayName(i))+(cfg.entries[i].edited()?tx(L"  ·  Editado",L"  ·  Edited",L"  ·  Tikrasqa"):L"");
            send(options,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(title.c_str()));
        }
        button(add,tx(L"+   Nuevo tema",L"+   New theme",L"+   Musuq"),338,19,149);
        button(reset,tx(L"Restablecer",L"Reset",L"Kutichiy"),594,19,139);
        button(removeTheme,tx(L"Eliminar",L"Delete",L"Qichuy"),745,19,115);
        auto name=make(nameBox,L"EDIT",L"",ES_AUTOHSCROLL,34,105,248,22,normal);
        send(name,EM_SETLIMITTEXT,48);
        ptr(name,EM_SETCUEBANNER,TRUE,tx(L"Nombre del nuevo tema",L"New theme name",L"Musuq rikch’aypa sutin"));
        HWND mode=make(kind,L"COMBOBOX",L"",list,305,104,132,128,normal);
        for(auto item:{tx(L"Claro",L"Light",L"K’anchay"),tx(L"Oscuro",L"Dark",L"Tuta")})
            send(mode,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(item));
        for(auto ctl:{mode,options})SetWindowSubclass(ctl,combo,1,reinterpret_cast<DWORD_PTR>(this));
        button(tab,tx(L"Interfaz",L"Interface",L"Rikch’ay"),24,149,133);
        button(tab+1,tx(L"Texto",L"Text",L"Qillqa"),164,149,133);
        button(tab+2,tx(L"Tablas",L"Tables",L"Llikachasqakuna"),304,149,133);
        for(int i=0;i<8;i++){
            int x=24+i%2*214,y=198+i/2*58;
            button(chip+i,L"",x,y+4,42,42);
            auto value=make(hexBox+i,L"EDIT",L"",ES_AUTOHSCROLL,x+60,y+23,126,21,mono);
            send(value,EM_SETLIMITTEXT,7);
        }
        button(fontButton,L"",24,464,266,36);
        button(inheritFont,tx(L"Usar general",L"Use default",L"Ñawpaq"),300,464,137,36);
        button(IDCANCEL,tx(L"Cancelar",L"Cancel",L"Saqiy"),560,531,118,34);
        button(IDOK,L"",688,531,172,34);
        choose(cfg.current);SetFocus(options);
    }
    void sample(HDC dc){
        auto& p=draft.p;
        auto family=draft.points?draft.face.c_str():cfg.baseFace.c_str();
        int pts=std::clamp((draft.points?draft.points:cfg.baseSize)+2,11,21);
        auto body=font(pts,400,family),heading=font(pts+8,650,family),quote=font(pts,400,family,true);
        auto link=font(pts,400,family,false,true);
        auto text=[&](int x,int y,int width_,int h,LPCWSTR str,HFONT f,COLORREF c){label(dc,box(x,y,width_,h),str,f,c,DT_LEFT);};
        rect(dc,box(462,104,398,396),ui.border,12);
        rect(dc,box(463,105,396,394),p.bg,11);
        rect(dc,box(464,106,394,44),p.chrome,9);
        rect(dc,box(475,113,113,30),p.soft,7);
        text(485,113,95,30,tx(L"Notas.md",L"Notes.md",L"Qillqa.md"),normal,p.accent);
        text(608,113,135,30,tx(L"Borrador",L"Draft",L"Qallariy qillqa"),normal,p.muted);
        rect(dc,box(815,113,30,30),p.hover,7);text(824,113,19,30,L"+",medium,p.fg);
        rect(dc,box(464,149,394,1),p.border);
        text(485,163,353,40,tx(L"Una mañana en Lima",L"A morning in Lima",L"Lima llaqtapi tutamanta"),heading,p.heading);
        text(485,206,350,30,tx(L"El sol asoma entre los cerros.",L"The sun rises over the hills.",L"Urqukunamanta inti lluqsimun."),body,p.fg);
        text(485,239,22,28,L"•",body,p.mark);
        text(505,239,333,28,tx(L"Ver el recorrido",L"See the route",L"Ñanta qhaway"),link,p.link);
        text(485,270,350,28,tx(L"«Caminemos sin prisa»",L"“Let’s take our time”",L"«Allillamanta purisun»"),quote,p.quote);
        rect(dc,box(485,308,102,28),p.code,5);text(494,308,87,28,L"07:30 am",mono,p.syntax);
        rect(dc,box(600,308,125,28),p.lightBg,5);
        text(608,308,112,28,tx(L"Salida",L"Departure",L"Lluqsiy"),normal,p.lightInk);
        rect(dc,box(485,359,350,109),p.grid);
        for(int j=0;j<3;j++){
            auto tone=j?p.cellText:p.headText;
            for(int k=0;k<2;++k){
                int x=486+200*k,y=360+36*j;
                rect(dc,box(x,y,k?148:199,35),j==0?p.headBg:j==1?p.cellBg:p.alternate);
                text(x+10,y,k?128:170,35,j==0?(k?tx(L"Hora",L"Time",L"Pacha"):tx(L"Lugar",L"Place",L"K’iti")):
                    j==1?(k?L"07:30":L"Miraflores"):(k?L"09:00":L"Barranco"),j?normal:medium,tone);
            }
        }
        for(auto f:{body,heading,quote,link})DeleteObject(f);
    }
    void paint(HDC dc){
        SetBkMode(dc,TRANSPARENT);
        rect(dc,box(0,0,width,height),ui.bg);
        rect(dc,box(0,0,width,70),ui.chrome);
        rect(dc,box(0,69,width,1),ui.border);
        rect(dc,box(0,515,width,1),ui.border);
        auto text=[&](int x,int y,int w,LPCWSTR str){label(dc,box(x,y,w,24),str,hintFont,ui.muted,DT_LEFT);};
        text(24,74,260,tx(L"Nombre",L"Name",L"Suti"));
        text(305,74,132,tx(L"Modo",L"Mode",L"Rikch’ay"));
        rect(dc,box(24,99,268,34),ui.code,7);
        if(!IsWindowEnabled(child(nameBox)))rect(dc,box(24,99,268,34),ui.chrome,7);
        text(462,74,390,tx(L"Vista previa",L"Preview",L"Ñawpaq qhaway"));
        for(int i=0;i<8 && slot(i)<fieldCount;i++){
            int x=24+i%2*214,y=198+i/2*58;
            text(x+53,y-3,143,captionFor(slot(i)));
            COLORREF rgb;
            rect(dc,box(x+53,y+20,144,26),parseRgb(controlText(child(hexBox+i)),rgb)?ui.code:RGB(191,80,80),6);
        }
        text(24,435,380,tx(L"Fuente y tamaño",L"Font and size",L"Qillqa rikch’ay, sayay"));
        if(!IsWindowEnabled(child(IDOK)))text(24,537,502,tx(L"Usa seis dígitos hexadecimales, como #FA8072.",L"Enter six hex digits, e.g. #FA8072.",L"Kay hina qillqay #FA8072."));
        else {
            auto& p=draft.p;
            auto luma=[](COLORREF c){return int(GetRValue(c))*3+int(GetGValue(c))*6+int(GetBValue(c));};
            bool warn=abs(luma(p.fg)-luma(p.bg))<650 || abs(luma(p.headText)-luma(p.headBg))<480;
            text(24,537,514,warn?tx(L"Contraste bajo. Revisa la vista previa.",L"Low contrast. Check the preview.",L"Llimp’ikunaqa ancha rikch’akuqmi. Ñawpaqta qhaway."):
                tx(L"Elige una muestra o escribe su color en hexadecimal.",L"Pick a swatch or enter a hex color.",L"Llimp’ita akllay utaq yupanta qillqay."));
        }
        sample(dc);
    }
    void draw(const DRAWITEMSTRUCT& d){
        int id=int(d.CtlID);
        bool disabled=d.itemState&ODS_DISABLED,selected=d.itemState&ODS_SELECTED;
        bool primary=id==IDOK && !disabled,chosen=id==tab+page;
        auto dc=d.hDC;auto area=d.rcItem;
        SetBkMode(dc,TRANSPARENT);
        if(d.CtlType==ODT_COMBOBOX){
            rect(dc,area,selected?ui.soft:ui.code);
            if(d.itemID==UINT(-1))return;
            wchar_t text[192]{};
            send(d.hwndItem,CB_GETLBTEXT,d.itemID,reinterpret_cast<LPARAM>(text));
            area.left+=u(6);label(dc,area,text,normal,selected?ui.accent:ui.fg,DT_LEFT);
            return;
        }
        rect(dc,area,id==add || id==reset || id==removeTheme?ui.chrome:ui.bg);
        bool swatch=id>=chip && id<chip+8;
        rect(dc,area,chosen||selected?ui.accent:ui.border,8);
        InflateRect(&area,-1,-1);
        if(swatch && slot(id-chip)<fieldCount)rect(dc,area,color(id-chip),7);
        else{
            rect(dc,area,primary?ui.accent:(chosen||selected)?ui.soft:disabled?ui.chrome:ui.code,7);
            label(dc,area,controlText(d.hwndItem),primary?medium:normal,primary?ui.bg:disabled?ui.muted:chosen?ui.accent:ui.fg);
        }
        if(d.itemState&ODS_FOCUS){InflateRect(&area,-3,-3);DrawFocusRect(dc,&area);}
    }
    bool unsaved(){
        return creating || !(draft==start) || (index>=size && controlText(child(nameBox))!=cfg.entries[index].name);
    }
    void commit(){
        if(!IsWindowEnabled(child(IDOK)))return;
        auto name=controlText(child(nameBox));
        auto first=name.find_first_not_of(L" \t");
        name=first==wstring::npos?wstring{}:name.substr(first,name.find_last_not_of(L" \t")-first+1);
        if(creating || index>=size){
            bool taken=name.empty() || std::any_of(name.begin(),name.end(),[](wchar_t ch){return iswcntrl(ch)!=0;});
            for(int i=0;i<cfg.count();i++)if((creating || i!=index) && !_wcsicmp(name.c_str(),displayName(i)))taken=true;
            if(taken){
                MessageBoxW(dlg,tx(L"Escribe un nombre único.",L"Enter a unique name.",L"Huk sapan sutita qillqay."),L"Qillqay",MB_ICONINFORMATION);
                SetFocus(child(nameBox));return;
            }
        }
        auto candidate=static_cast<const Preferences&>(cfg);
        if(creating)candidate.create(name,draft);
        else{
            auto& target=candidate.entries[index];
            if(index>=size)target.name=name;
            target.value=draft;
            candidate.select(index);
        }
        CreateDirectoryW(files::dir(cfg.file).c_str(),nullptr);
        if(!candidate.saveThemes(cfg.file.c_str())){
            MessageBoxW(dlg,tx(L"No se pudo guardar el tema.",L"Could not save the theme.",L"Manam rikch’ayta waqaychayta atikunchu."),L"Qillqay",MB_ICONERROR);return;
        }
        static_cast<Preferences&>(cfg)=std::move(candidate);EndDialog(dlg,1);
    }
    void command(int id,int notification){
        if(loading)return;
        if(id==IDCANCEL){EndDialog(dlg,0);return;}
        if(id==IDOK){commit();return;}
        if(id==pick && notification==CBN_SELCHANGE){
            int next=int(send(child(pick),CB_GETCURSEL));if(next<0)return;
            if(unsaved() && MessageBoxW(dlg,tx(L"¿Descartar los cambios sin guardar?",L"Discard unsaved changes?",L"¿Mana waqaychasqata saqinkichu?"),L"Qillqay",MB_YESNO|MB_DEFBUTTON2)!=IDYES)
                send(child(pick),CB_SETCURSEL,index);
            else choose(next);
        }else if(id==kind && notification==CBN_SELCHANGE){
            draft.dark=send(child(kind),CB_GETCURSEL)==1;InvalidateRect(child(kind),nullptr,FALSE);updated();
        }else if(id==reset){
            draft=creating?start:cfg.entries[index].original;
            reload();
        }else if(id==removeTheme && index>=size && !creating){
            if(MessageBoxW(dlg,tx(L"¿Eliminar este tema personal?",L"Delete this custom theme?",L"¿Kay rikch’ayta qichunkichu?"),displayName(index),MB_YESNO|MB_DEFBUTTON2)!=IDYES)return;
            if(!WritePrivateProfileStringW(L"Paletas1",cfg.entries[index].id.c_str(),nullptr,cfg.file.c_str())){
                MessageBeep(MB_ICONERROR);return;
            }
            cfg.erasePersonal(index);EndDialog(dlg,1);
        }else if(id>=hexBox && id<hexBox+8 && notification==EN_CHANGE)updated();
        else if(id>=chip && id<chip+8 && slot(id-chip)<fieldCount){
            static COLORREF customs[16]{};
            CHOOSECOLORW c{};c.lStructSize=sizeof c;c.hwndOwner=dlg;c.lpCustColors=customs;
            c.Flags=CC_RGBINIT|CC_FULLOPEN;c.rgbResult=color(id-chip);
            if(ChooseColorW(&c))SetWindowTextW(child(hexBox+id-chip),rgbText(c.rgbResult).c_str());
        }else if((id>=tab && id<tab+3) || id==add){
            if(!IsWindowEnabled(child(IDOK))){MessageBeep(MB_ICONWARNING);return;}
            if(id==add)choose(index,true);
            else{page=id-tab;reload();}
        }else if(id==inheritFont){
            draft.face.clear();draft.points=0;refreshFont();updated();
        }else if(id==fontButton){
            LOGFONTW lf{};wcscpy_s(lf.lfFaceName,(draft.points?draft.face:cfg.baseFace).c_str());
            lf.lfHeight=-MulDiv(draft.points?draft.points:cfg.baseSize,int(winScale::window(dlg)),72);
            CHOOSEFONTW c{};c.lStructSize=sizeof c;c.hwndOwner=dlg;c.lpLogFont=&lf;
            c.Flags=CF_SCREENFONTS|CF_INITTOLOGFONTSTRUCT|CF_FORCEFONTEXIST|CF_LIMITSIZE|CF_NOSCRIPTSEL|CF_NOSTYLESEL;
            c.nSizeMin=8;c.nSizeMax=36;
            if(ChooseFontW(&c)){draft.face=lf.lfFaceName;draft.points=clamp(c.iPointSize/10,8,36);refreshFont();updated();}
        }
    }
    static INT_PTR CALLBACK proc(HWND h,UINT msg,WPARAM wp,LPARAM lp){
        auto s=reinterpret_cast<Studio*>(GetWindowLongPtrW(h,DWLP_USER));
        if(msg==WM_INITDIALOG){
            s=reinterpret_cast<Studio*>(lp);SetWindowLongPtrW(h,DWLP_USER,lp);s->init(h);
#ifdef QILLQAY_VALIDAR
            if(checkEditor)checkEditor(h);
#endif
            return FALSE;
        }
        if(!s)return FALSE;
        switch(msg){
        case WM_ERASEBKGND:return TRUE;
        case WM_PAINT:{
            PAINTSTRUCT ps{};auto dc=BeginPaint(h,&ps);s->paint(dc);EndPaint(h,&ps);return TRUE;
        }
        case WM_CTLCOLORSTATIC:case WM_CTLCOLOREDIT:case WM_CTLCOLORLISTBOX:{
            auto dc=reinterpret_cast<HDC>(wp);SetBkColor(dc,s->ui.code);SetTextColor(dc,s->ui.fg);
            return reinterpret_cast<INT_PTR>(s->field);
        }
        case WM_MEASUREITEM:reinterpret_cast<MEASUREITEMSTRUCT*>(lp)->itemHeight=s->u(21);return TRUE;
        case WM_DRAWITEM:s->draw(*reinterpret_cast<DRAWITEMSTRUCT*>(lp));return TRUE;
        case WM_COMMAND:s->command(LOWORD(wp),HIWORD(wp));return TRUE;
        case WM_CLOSE:EndDialog(h,0);return TRUE;
        }
        return FALSE;
    }
};
inline bool edit(){
    Studio studio;
    return DialogBoxParamW(instance,MAKEINTRESOURCEW(dialogId),win,Studio::proc,reinterpret_cast<LPARAM>(&studio))==1;
}
}
