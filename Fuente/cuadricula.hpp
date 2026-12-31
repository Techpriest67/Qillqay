#pragma once
#include "tablas.hpp"

// One native input is reused for the active cell. Other cells are drawn using GDI.
namespace tablas{
enum Button{Above=1,Below,DropRow,Before,After,DropColumn,Minus,Plus,Back,Forward,Discard,Apply,DeleteGrid,ChooseSize};
enum Axis{Cell,Rows,Columns};
struct State{
    GridData model;
    int r=0,c=0,endRow=0,endCol=0;
    Axis selected=Cell;
    int first(bool row)const{return row?min(r,endRow):min(c,endCol);}
    int last(bool row)const{return row?max(r,endRow):max(c,endCol);}
    int count(bool row)const{return last(row)-first(row)+1;}
    void cell(int y,int x){
        r=endRow=clamp(y,0,model.rows()-1);c=endCol=clamp(x,0,model.cols()-1);selected=Cell;
    }
    bool transform(int id,int qty){
        bool row=id<=DropRow;
        int n=max(count(row),qty);
        int pos=first(row);
        bool remove=id==DropRow || id==DropColumn;
        if(remove){
            if(!model.remove(row,pos,n))return false;
            cell(row?pos:r,row?c:pos);
        }else{
            if(id==Below || id==After)pos=last(row)+1;
            if(!model.insert(row,pos,n))return false;
            cell(row?pos:r,row?c:pos);
            if(n>1){selected=row?Rows:Columns;if(row)endRow+=n-1;else endCol+=n-1;}
        }
        return true;
    }
};
inline wstring letter(int x){
    wstring s;
    do{s=wstring(1,wchar_t('A'+x%26))+s;x=x/26-1;}while(x>=0);
    return s;
}
struct MatrixEditor{
    HWND hwnd=nullptr,input=nullptr,amount=nullptr;
    HFONT titleFont=nullptr,bodyFont=nullptr;
    State state;
    vector<State> undo,redo;
    vector<std::pair<RECT,int>> buttons;
    bool existing=false,accepted=false,erase=false,editing=false,dragging=false,picker=false;
    int W=0,H=0,baseX=0,baseY=0,cellW=0,cellH=0,visibleRows=0,visibleCols=0,top=0,left=0;
    int hot=0,pickR=3,pickC=3;
    wstring hint;
    RECT matrix{};
    void refresh(){InvalidateRect(hwnd,nullptr,FALSE);}
    int quantity(){return clamp(int(GetDlgItemInt(hwnd,101,nullptr,FALSE)),1,maxRows);}
    void setAmount(int n){SetDlgItemInt(hwnd,101,clamp(n,1,maxRows),FALSE);}
    void push(vector<State>& list){
        auto limit=std::clamp(100000/(state.model.rows()*state.model.cols()),2,40);
        if(int(list.size())>=limit)list.erase(list.begin());
        list.push_back(state);
    }
    void snapshot(){push(undo);redo.clear();}
    void commit(bool keep=true){
        if(!editing)return;
        auto& cell=state.model.cells[state.r][state.c];
        wstring next=controlText(input);
        if(keep && cell!=next){snapshot();cell=std::move(next);}
        editing=false;ShowWindow(input,SW_HIDE);SetFocus(hwnd);
    }
    void dimensions(){
        RECT area{};GetClientRect(hwnd,&area);W=area.right;H=area.bottom;
        baseX=px(65);baseY=px(157);cellH=px(38);
        int room=max(px(170),W-baseX-px(22));
        visibleCols=max(1,min(state.model.cols(),room/px(138)));
        cellW=room/visibleCols;
        visibleRows=max(1,(H-px(94)-baseY)/cellH);
        left=clamp(left,0,max(0,state.model.cols()-visibleCols));
        top=clamp(top,0,max(0,state.model.rows()-visibleRows));
        for(bool row:{true,false}){
            SCROLLINFO si{};si.cbSize=sizeof(si);si.fMask=SIF_PAGE|SIF_RANGE|SIF_POS|SIF_DISABLENOSCROLL;
            si.nMax=(row?state.model.rows():state.model.cols())-1;
            si.nPage=row?visibleRows:visibleCols;si.nPos=row?top:left;
            SetScrollInfo(hwnd,row?SB_VERT:SB_HORZ,&si,TRUE);
        }
        MoveWindow(amount,W-px(102),px(23),px(39),px(21),TRUE);
        if(editing)placeInput();
        refresh();
    }
    RECT cellRect(int y,int x) const{
        int a=baseX+(x-left)*cellW,b=baseY+(y-top)*cellH;
        return {a,b,a+cellW,b+cellH};
    }
    void ensure(){
        dimensions();
        top=clamp(top,max(0,state.r-visibleRows+1),state.r);
        left=clamp(left,max(0,state.c-visibleCols+1),state.c);
        dimensions();
    }
    void placeInput(){
        auto r=cellRect(state.r,state.c);
        MoveWindow(input,r.left+px(6),r.top+px(8),cellW-px(12),cellH-px(14),TRUE);
    }
    void edit(int row,int col,bool select=true){
        commit();state.cell(row,col);setAmount(1);hint.clear();
        ensure();placeInput();SetWindowTextW(input,state.model.cells[state.r][state.c].c_str());
        editing=true;ShowWindow(input,SW_SHOWNA);SetFocus(input);
        send(input,EM_SETSEL,select?0:-1,-1);refresh();
    }
    void history(bool forward){
        auto& from=forward?redo:undo;auto& to=forward?undo:redo;
        if(from.empty())return;
        push(to);state=std::move(from.back());from.pop_back();setAmount(1);ensure();
    }
    void finish(bool ok){
        commit(ok);accepted=ok;DestroyWindow(hwnd);
    }
    void operate(int id){
        commit();hint.clear();SetFocus(hwnd);
        if(id==Discard){finish(false);return;}
        if(id==Apply){finish(true);return;}
        if(id==DeleteGrid){
            if(MessageBoxW(hwnd,tx(L"¿Quitar la tabla completa del documento? Puedes deshacerlo con Ctrl+Z.",L"Remove the whole table? You can undo with Ctrl+Z.",L"¿Llapan llikachasqata qichunkichu? Ctrl+Z nisqawan kutichiyta atinki."),L"Qillqay",MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)==IDYES){erase=true;finish(true);}
            return;
        }
        if(id==ChooseSize){picker=!picker;refresh();return;}
        picker=false;
        if(id==Minus || id==Plus){setAmount(quantity()+(id==Plus?1:-1));refresh();return;}
        if(id==Back || id==Forward){history(id==Forward);return;}
        if(id<Above || id>DropColumn)return;
        push(undo);
        if(!state.transform(id,quantity())){
            undo.pop_back();
            hint=(id==DropColumn || id==DropRow)?tx(L"Conserva una fila y una columna. Revisa la cantidad seleccionada.",L"Keep at least one row and column. Check the selected count.",L"Huk wachuta, huk saywatawan saqiy. Akllasqa yupayta qhaway."):tx(L"Máximo de 128 columnas, 4096 filas y 65 536 celdas.",L"Up to 128 columns, 4,096 rows and 65,536 cells.",L"128 saywakama, 4096 wachukama, 65 536 tawak’uchukama.");
        }else {redo.clear();setAmount(1);}
        ensure();
    }
    void step(int dr,int dc,bool tab){
        int y=state.r+dr,x=state.c+dc;
        if(tab){
            if(x>=state.model.cols()){x=0;++y;}
            if(x<0){x=state.model.cols()-1;--y;}
            if(y==state.model.rows()){
                commit();push(undo);
                if(!state.model.insert(true,y,1)){undo.pop_back();return;}
                redo.clear();
            }
        }
        if(y<0 || x<0 || y>=state.model.rows() || x>=state.model.cols())return;
        edit(y,x);
    }
    bool key(WPARAM k){
        bool ctrl=GetKeyState(VK_CONTROL)<0,shift=GetKeyState(VK_SHIFT)<0;
        if(k==VK_ESCAPE){
            if(picker){picker=false;refresh();}
            else if(editing){commit(false);refresh();}
            else finish(false);
            return true;
        }
        if(ctrl && k==VK_RETURN){finish(true);return true;}
        if(ctrl && k=='A' && (GetFocus()==input||GetFocus()==amount)){send(GetFocus(),EM_SETSEL,0,-1);return true;}
        if(GetFocus()==amount){
            if(k==VK_TAB || k==VK_RETURN){setAmount(quantity());SetFocus(hwnd);refresh();return true;}
            return false;
        }
        if(ctrl && (k=='Z'||k=='Y')){
            if(editing && k=='Z' && send(input,EM_CANUNDO))return false;
            operate(k=='Y'||shift?Forward:Back);return true;
        }
        if(k==VK_TAB){step(0,shift?-1:1,true);return true;}
        if(k==VK_RETURN || k==VK_F2){
            if(editing){if(state.r+1<state.model.rows())step(1,0,false);else{commit();refresh();}}
            else edit(state.r,state.c);
            return true;
        }
        if(k==VK_DOWN || k==VK_UP){step(k==VK_DOWN?1:-1,0,false);return true;}
        if(!editing && (k==VK_LEFT||k==VK_RIGHT)){step(0,k==VK_RIGHT?1:-1,false);return true;}
        if(!editing && k==VK_DELETE){
            if(state.selected==Rows)operate(DropRow);
            else if(state.selected==Columns)operate(DropColumn);
            else{snapshot();state.model.cells[state.r][state.c].clear();refresh();}
            return true;
        }
        if(!editing && !ctrl && k>=VK_SPACE && k<=VK_OEM_8 && k!=VK_SHIFT && k!=VK_CONTROL){
            edit(state.r,state.c);return false;
        }
        return false;
    }
    void scroll(bool row,int code,int n){
        commit();
        int& offset=row?top:left;int page=row?visibleRows:visibleCols;
        if(code==SB_THUMBTRACK || code==SB_THUMBPOSITION)offset=n;
        if(code==SB_LINEUP)--offset;
        if(code==SB_LINEDOWN)++offset;
        if(code==SB_PAGEUP)offset-=page;
        if(code==SB_PAGEDOWN)offset+=page;
        dimensions();
    }
    int hit(POINT p)const{
        for(auto& b:buttons)if(PtInRect(&b.first,p))return b.second;
        return 0;
    }
    bool onPicker(POINT p){
        if(!picker||!PtInRect(&matrix,p))return false;
        pickC=(p.x-matrix.left)/px(26)+1;pickR=(p.y-matrix.top)/px(23)+1;
        refresh();return true;
    }
    void pointer(POINT p,bool down,bool shift=false){
        auto& t=state.model;
        if(picker && onPicker(p)){
            if(down){snapshot();state.model=GridData::make(pickR,pickC);state.cell(0,0);picker=false;setAmount(1);ensure();}
            return;
        }
        if(!down && !dragging){
            auto next=hit(p);
            if(next!=hot){hot=next;refresh();}
            return;
        }
        if(down){
            int id=hit(p);
            if(id){operate(id);return;}
            if(picker){picker=false;refresh();return;}
            commit();SetFocus(hwnd);hint.clear();
        }
        int x=left+max(0,int(p.x-baseX))/cellW,y=top+max(0,int(p.y-baseY))/cellH;
        if(down && (x>=t.cols()||y>=t.rows()||y>=top+visibleRows||x>=left+visibleCols||
           p.x<px(20)||p.y<baseY-px(31)))return;
        if(down && p.x>=baseX && p.y>=baseY){edit(y,x);return;}
        if(down){
            Axis a=p.x<baseX?Rows:Columns;
            if(!shift||state.selected!=a)state.cell(a==Rows?y:state.r,a==Columns?x:state.c);
            state.selected=a;setAmount(1);dragging=true;SetCapture(hwnd);
        }
        if(dragging){
            if(state.selected==Rows)state.endRow=clamp(y,0,t.rows()-1);
            else state.endCol=clamp(x,0,t.cols()-1);
            refresh();
        }
    }

    void draw(){
        PAINTSTRUCT ps{};HDC dst=BeginPaint(hwnd,&ps);
        if(!W||!H){EndPaint(hwnd,&ps);return;}
        auto dc=CreateCompatibleDC(dst);auto bmp=CreateCompatibleBitmap(dst,W,H);auto old=SelectObject(dc,bmp);
        SetBkMode(dc,TRANSPARENT);rect(dc,{0,0,W,H},pal.bg);buttons.clear();
        auto& t=state.model;
        auto button=[&](int x,int y,int width,int id,const wstring& caption,bool primary=false,bool danger=false){
            RECT r{x,y,x+px(width),y+px(32)};
            auto tone=danger?(cfg.dark()?RGB(251,161,162):RGB(168,47,60)):pal.fg;
            auto solid=pal.bg;
            rect(dc,r,primary?pal.accent:hot==id?pal.soft:pal.code,9);
            label(dc,r,caption,regular,primary?solid:hot==id&&!danger?pal.accent:tone);
            buttons.push_back({r,id});
        };
        wstring size=to_wstring(t.rows())+(t.rows()==1?tx(L" fila",L" row",L" wachu"):tx(L" filas",L" rows",L" wachu"))+L"  ×  "+to_wstring(t.cols())+(t.cols()==1?tx(L" columna",L" column",L" saywa"):tx(L" columnas",L" columns",L" saywa"));
        label(dc,{px(22),px(10),px(254),px(53)},size,titleFont,pal.fg,DT_LEFT);
        if(!existing)button(px(253),px(16),100,ChooseSize,tx(L"Tamaño  ▾",L"Size  ▾",L"Sayay  ▾"));
        button(W-px(433),px(16),86,Back,tx(L"Deshacer",L"Undo",L"Kutichiy"));
        button(W-px(341),px(16),81,Forward,tx(L"Rehacer",L"Redo",L"Rurapay"));
        label(dc,{W-px(245),px(12),W-px(148),px(52)},tx(L"Cantidad",L"Count",L"Yupay"),regular,pal.muted);
        button(W-px(146),px(16),32,Minus,L"−");
        rect(dc,{W-px(110),px(16),W-px(55),px(48)},pal.code,7);
        button(W-px(51),px(16),30,Plus,L"+");
        rect(dc,{px(20),px(63),W-px(20),px(63)+1},pal.border);
        int y=px(77);
        label(dc,{px(22),y,px(69),y+px(32)},tx(L"Filas",L"Rows",L"Wachu"),heavy,pal.fg,DT_LEFT);
        button(px(72),y,83,Above,tx(L"↑ Arriba",L"↑ Above",L"↑ Hanay"));button(px(160),y,83,Below,tx(L"↓ Abajo",L"↓ Below",L"↓ Uray"));
        button(px(248),y,76,DropRow,tx(L"Quitar",L"Remove",L"Qichuy"),false,true);
        int x=W-px(462);
        label(dc,{x,y,x+px(94),y+px(32)},tx(L"Columnas",L"Columns",L"Saywa"),heavy,pal.fg,DT_LEFT);
        button(x+px(95),y,117,Before,tx(L"← Izquierda",L"← Left",L"← Lluq’i"));button(x+px(217),y,113,After,tx(L"Derecha →",L"Right →",L"Paña →"));
        button(x+px(335),y,105,DropColumn,tx(L"Quitar",L"Remove",L"Qichuy"),false,true);
        int endR=min(top+visibleRows,t.rows()),endC=min(left+visibleCols,t.cols());
        int firstR=state.first(true),lastR=state.last(true),firstC=state.first(false),lastC=state.last(false);
        bool rows=state.selected==Rows,cols=state.selected==Columns;
        rect(dc,{px(21),baseY-px(30),baseX+(endC-left)*cellW+1,baseY+(endR-top)*cellH+1},pal.border);
        rect(dc,{px(22),baseY-px(30)+1,baseX,baseY},pal.chrome);
        for(int i=left;i<endC;++i){
            auto box=cellRect(top,i);box.top=baseY-px(30)+1;box.bottom=baseY;box.left++;
            bool lit=!rows && i>=firstC&&i<=lastC;
            rect(dc,box,lit?pal.soft:pal.chrome);label(dc,box,letter(i),regular,lit?pal.accent:pal.muted);
        }
        for(int j=top;j<endR;++j){
            auto row=cellRect(j,left);row.left=px(22);row.right=baseX;row.top++;
            bool lit=!cols && j>=firstR&&j<=lastR;
            rect(dc,row,lit?pal.soft:pal.chrome);label(dc,row,to_wstring(j+1),regular,lit?pal.accent:pal.muted);
            for(int i=left;i<endC;++i){
                auto box=cellRect(j,i);box.left++;box.top++;
                bool mark=(rows && j>=firstR && j<=lastR)||(cols && i>=firstC&&i<=lastC);
                bool cursor=!cols && !rows && state.r==j&&state.c==i;
                if(cursor){
                    rect(dc,box,pal.accent);InflateRect(&box,-px(2),-px(2));
                }
                rect(dc,box,cursor&&editing?pal.code:mark?pal.soft:j?(j%2?pal.cellBg:pal.alternate):pal.headBg);
                if(cursor && editing)continue;
                box.left+=px(10);box.right-=px(8);
                label(dc,box,t.cells[j][i],j?bodyFont:heavy,j?pal.cellText:pal.headText,DT_LEFT);
            }
        }
        wstring footer=hint;
        if(footer.empty()){
            if(rows||cols){
                int n=state.count(rows);
                footer=to_wstring(n)+(rows?(n==1?tx(L" fila seleccionada",L" selected row",L" akllasqa wachu"):tx(L" filas seleccionadas",L" selected rows",L" akllasqa wachu")):(n==1?tx(L" columna seleccionada",L" selected column",L" akllasqa saywa"):tx(L" columnas seleccionadas",L" selected columns",L" akllasqa saywa")));
            }
            else footer=tx(L"Arrastra los números o las letras para seleccionar varias filas o columnas.",L"Drag across the numbers or letters to select multiple rows or columns.",L"Achkha wachuta utaq saywata akllanapaq yupaykunata utaq sananpakunata aysay.");
        }
        label(dc,{px(22),H-px(92),W-px(22),H-px(62)},footer,regular,pal.muted,DT_LEFT);
        rect(dc,{0,H-px(58),W,H},pal.chrome);
        if(existing)button(px(21),H-px(45),122,DeleteGrid,tx(L"Quitar tabla",L"Remove table",L"Qichuy"),false,true);
        label(dc,{existing?px(159):px(22),H-px(58),W-px(289),H},tx(L"Primera fila de encabezado  ·  Tab para avanzar",L"First row is the header  ·  Tab to advance",L"Ñawpaq wachuqa umalliqmi  ·  Tab qatiqman"),smallFont,pal.muted,DT_LEFT);
        button(W-px(270),H-px(45),100,Discard,tx(L"Cancelar",L"Cancel",L"Saqiy"));
        button(W-px(162),H-px(45),140,Apply,existing?tx(L"Aplicar cambios",L"Apply changes",L"Tikray"):tx(L"Insertar tabla",L"Insert table",L"Yapay"),true);
        if(picker){
            int a=px(255),b=px(92);
            matrix={a,b,a+px(26)*10,b+px(23)*8};
            RECT r{a-px(13),b-px(41),matrix.right+px(13),matrix.bottom+px(12)};
            rect(dc,r,pal.border,12);InflateRect(&r,-1,-1);rect(dc,r,pal.chrome,12);
            label(dc,{a,b-px(35),matrix.right,b-px(6)},to_wstring(pickR)+tx(L" filas × ",L" rows × ",L" wachu × ")+to_wstring(pickC)+tx(L" columnas",L" columns",L" saywa"),heavy,pal.accent,DT_LEFT);
            for(int j=0;j<8;++j)for(int i=0;i<10;++i){
                int u=a+i*px(26),v=b+j*px(23);
                RECT cell{u,v,u+px(23),v+px(20)};
                bool on=j<pickR && i<pickC;
                rect(dc,cell,on?pal.accent:pal.border,4);InflateRect(&cell,-1,-1);rect(dc,cell,on?pal.soft:pal.bg,4);
            }
        }
        BitBlt(dst,0,0,W,H,dc,0,0,SRCCOPY);
        SelectObject(dc,old);DeleteObject(bmp);DeleteDC(dc);EndPaint(hwnd,&ps);
    }
    static LRESULT CALLBACK handler(HWND w,UINT msg,WPARAM key,LPARAM p){
        auto* self=reinterpret_cast<MatrixEditor*>(GetWindowLongPtrW(w,GWLP_USERDATA));
        if(msg==WM_NCCREATE){
            self=static_cast<MatrixEditor*>(reinterpret_cast<CREATESTRUCTW*>(p)->lpCreateParams);
            SetWindowLongPtrW(w,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(self));self->hwnd=w;
        }
        if(!self)return DefWindowProcW(w,msg,key,p);
        auto& ui=*self;
        switch(msg){
        case WM_CREATE:{
            themes::frame(w,cfg.dark(),pal);
            ui.titleFont=font(19,L"Segoe UI",650);ui.bodyFont=font(15,L"Segoe UI");
            ui.input=CreateWindowExW(0,L"EDIT",L"",WS_CHILD|ES_AUTOHSCROLL,0,0,1,1,w,reinterpret_cast<HMENU>(100),instance,nullptr);
            ui.amount=CreateWindowExW(0,L"EDIT",L"1",WS_CHILD|WS_VISIBLE|ES_CENTER|ES_NUMBER,0,0,1,1,w,reinterpret_cast<HMENU>(101),instance,nullptr);
            send(ui.input,EM_SETLIMITTEXT,files::maxBytes);send(ui.amount,EM_SETLIMITTEXT,4);
            for(auto box:{ui.input,ui.amount}){send(box,WM_SETFONT,reinterpret_cast<WPARAM>(ui.bodyFont),TRUE);themes::control(box,cfg.dark());}
            themes::control(w,cfg.dark());
            return 0;
        }
        case WM_GETMINMAXINFO:reinterpret_cast<MINMAXINFO*>(p)->ptMinTrackSize={px(845),px(465)};return 0;
        case WM_SIZE:if(ui.amount && key!=SIZE_MINIMIZED)ui.dimensions();return 0;
        case WM_PAINT:ui.draw();return 0;
        case WM_ERASEBKGND:return 1;
        case WM_CTLCOLOREDIT:
            SetBkColor(reinterpret_cast<HDC>(key),pal.code);SetTextColor(reinterpret_cast<HDC>(key),pal.fg);
            return reinterpret_cast<LRESULT>(fieldBrush);
        case WM_LBUTTONDOWN:case WM_MOUSEMOVE:
            ui.pointer({GET_X_LPARAM(p),GET_Y_LPARAM(p)},msg==WM_LBUTTONDOWN,(key&MK_SHIFT)!=0);return 0;
        case WM_LBUTTONUP:ui.dragging=false;if(GetCapture()==w)ReleaseCapture();return 0;
        case WM_CAPTURECHANGED:ui.dragging=false;return 0;
        case WM_MOUSEWHEEL:ui.scroll(!(key&MK_SHIFT),GET_WHEEL_DELTA_WPARAM(key)>0?SB_LINEUP:SB_LINEDOWN,0);return 0;
        case WM_VSCROLL:case WM_HSCROLL:ui.scroll(msg==WM_VSCROLL,LOWORD(key),HIWORD(key));return 0;
        case WM_CLOSE:ui.finish(false);return 0;
        case WM_DESTROY:DeleteObject(ui.titleFont);DeleteObject(ui.bodyFont);return 0;
        }
        return DefWindowProcW(w,msg,key,p);
    }
    bool run(const Block& b){
        state.model=b.found?b.data:GridData::make();existing=b.found;state.cell(b.row,b.col);
        WNDCLASSW wc{};wc.lpfnWndProc=handler;wc.hInstance=instance;wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
        wc.lpszClassName=L"QillqayMatrixEditor";RegisterClassW(&wc);
        RECT owner{};GetWindowRect(win,&owner);
        MONITORINFO monitor{};monitor.cbSize=sizeof(monitor);GetMonitorInfoW(MonitorFromWindow(win,MONITOR_DEFAULTTONEAREST),&monitor);
        auto m=monitor.rcWork;
        int w=min(px(930),int(m.right-m.left)),h=min(px(570),int(m.bottom-m.top));
        int x=clamp((int(owner.left+owner.right)-w)/2,int(m.left),int(m.right)-w);
        int y=clamp((int(owner.top+owner.bottom)-h)/2,int(m.top),int(m.bottom)-h);
        if(!CreateWindowExW(WS_EX_DLGMODALFRAME,wc.lpszClassName,existing?tx(L"Editar tabla · Qillqay",L"Edit table · Qillqay",L"Llikachasqata tikray · Qillqay"):tx(L"Insertar tabla · Qillqay",L"Insert table · Qillqay",L"Llikachasqata yapay · Qillqay"),
            WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_THICKFRAME|WS_CLIPCHILDREN|WS_VSCROLL|WS_HSCROLL,
            x,y,w,h,win,nullptr,instance,this)){alert(tx(L"No se pudo abrir la tabla.",L"Could not open the table.",L"Manam llikachasqata kichayta atikunchu."));return false;}
        EnableWindow(win,FALSE);ensure();ShowWindow(hwnd,SW_SHOW);UpdateWindow(hwnd);SetFocus(hwnd);
        MSG msg{};
        while(IsWindow(hwnd)){
            int status=GetMessageW(&msg,nullptr,0,0);
            if(status<=0){if(status==0)PostQuitMessage(int(msg.wParam));break;}
            if(msg.message==WM_KEYDOWN && (msg.hwnd==hwnd || IsChild(hwnd,msg.hwnd)) && key(msg.wParam))continue;
            TranslateMessage(&msg);DispatchMessageW(&msg);
        }
        EnableWindow(win,TRUE);SetActiveWindow(win);SetFocus(surface());return accepted;
    }
};

inline void show(){
    if(doc().mode==Reader)return;
    remember();auto &d=doc();auto sel=d.sel;
    auto b=locate(d.raw,sel.a);
    if(b.invalid){alert(tx(L"La tabla no es rectangular o supera el límite de la cuadrícula. Comprueba las columnas en Fuente.",L"The table is uneven or too large. Check the columns in Raw.",L"Llikachasqaqa mana kuskachu utaq ancha hatunmi. Kikin qillqapi saywakunata qhaway."));return;}
    MatrixEditor ui;
    if(!ui.run(b))return;
    if(b.found && !ui.erase && b.data.cells==ui.state.model.cells && b.data.rules==ui.state.model.rules)return;
    auto change=b.found?Patch{b.raw,ui.erase?L"":ui.state.model.markdown()}:create(d.raw,{sel.b,sel.b},ui.state.model);
    int pos=change.range.a;
    if(!ui.erase){
        auto first=change.text.find('|');
        if(first!=wstring::npos)pos+=int(first)+2;
    }
    replaceRange(change.range,change.text,pos,pos);
}
}
