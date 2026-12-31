#pragma once
namespace pdf {
constexpr int themeCheck=181,linkCheck=182,numberCheck=183,canvas=184,
    paperList=187,orientationList=188,firstMargin=189,resetMargins=193,
    previous=194,next=195,counter=196,zoomList=197,status=198,commentCheck=199;
constexpr UINT previewTick=WM_APP+53;
#ifdef QILLQAY_VALIDAR
inline void (*checkOptions)(HWND)=nullptr;
#endif

// Rasterize only the selected page. Coordinates, fonts and clips come
// directly from the printer layout. No printer job or PDF file until Save.
struct ImagePage {
    int w=0,h=0;
    std::shared_ptr<void> bitmap;
    void* pixels=nullptr;
    BITMAPINFO info{};
    void load(const Proof& proof,int page){
        int width=proof.width,height=proof.marks.height;
        int longest=max(width,height);
        int cx=MulDiv(width,1900,longest),cy=MulDiv(height,1900,longest);
        auto& header=info.bmiHeader;
        header.biSize=sizeof header;header.biWidth=cx;header.biHeight=-cy;
        header.biPlanes=1;header.biBitCount=32;header.biCompression=BI_RGB;
        bitmap.reset(CreateDIBSection(nullptr,&info,DIB_RGB_COLORS,&pixels,nullptr,0),DeleteObject);
        if(!bitmap)return;
        struct DC{HDC handle=CreateCompatibleDC(nullptr);~DC(){if(handle)DeleteDC(handle);}} device;
        auto dc=device.handle;
        if(!dc || !SelectObject(dc,bitmap.get()))return;
        SetMapMode(dc,MM_ANISOTROPIC);
        SetWindowExtEx(dc,width,height,nullptr);SetViewportExtEx(dc,cx,cy,nullptr);
        rect(dc,{0,0,width,height},proof.colors.bg);
        if(proof.paint(dc,page-1,true)){GdiFlush();w=cx;h=cy;}
    }
    void draw(HDC dc,RECT area)const{
        if(!w || !h)return;
        SetStretchBltMode(dc,HALFTONE);SetBrushOrgEx(dc,0,0,nullptr);
        StretchDIBits(dc,area.left,area.top,area.right-area.left,area.bottom-area.top,
            0,0,w,h,pixels,&info,DIB_RGB_COLORS,SRCCOPY);
    }
};
// One worker at a time, holding a stable snapshot until the UI has joined it.
struct Task {
    const Job& job;
    Content& content;
    HWND window;
    int page;
    std::shared_ptr<Proof> proof;
    std::atomic_bool stop{false},frame{false};
    std::atomic_int progress{0};
    ImagePage image;
    Result result=Failed;
    Task(const Job& source,Content& cache,HWND wnd,int index):
        job(source),content(cache),window(wnd),page(index),proof(source.proof){}
    // Publish the bitmap exactly once. Pagination can then run ahead
    // without the UI touching the partially built page list.
    void publish(const Proof& sheet){
        image.load(sheet,page);
        frame.store(true,std::memory_order_release);
        PostMessageW(window,previewTick,0,0);
    }
    void prepare(){
        bool rendered=false;
        if(!proof){
            auto dc=content.measure(job.layout);
            if(!dc){result=NoPrinter;return;}
            auto sheet=std::make_shared<Proof>();
            Pages pages(dc,job,*sheet,content,&stop,&progress);
            pages.onPage=[&](const Proof& partial){
                if(partial.marks.page==page){publish(partial);rendered=true;}
            };
            if(!pages.layout())return;
            proof=std::move(sheet);
        }
        if(stop)return;
        if(!rendered){
            page=clamp(page,1,proof->marks.page);
            publish(*proof);
        }
        result=Success;
    }
    static unsigned __stdcall work(void* opaque){
        auto& task=*static_cast<Task*>(opaque);
        if(SUCCEEDED(CoInitializeEx(nullptr,COINIT_MULTITHREADED))){
            try{task.prepare();}catch(...){task.result=Failed;}
            CoUninitialize();
        }
        PostMessageW(task.window,previewTick,0,0);
        return task.result;
    }
};

struct Dialog {
    Job& job;
    Content content;
    HWND h=nullptr;
    HFONT bold=nullptr;
    HANDLE worker=nullptr;
    std::unique_ptr<Task> task;
    ImagePage image;
    int page=1,zoom=0,shown=0;
    bool visible=false;
    bool scriptOptions=false;
    bool closing=false,initializing=true,pending=false,ready=false;
    ULONGLONG requested=0;
    POINT pan{},cursor{};
    int scale(int n)const{return MulDiv(n,winScale::window(h),96);}
    HWND item(int id)const{return GetDlgItem(h,id);}
    void text(int id,const wstring& s)const{SetDlgItemTextW(h,id,s.c_str());}
    void enable(int id,bool on)const{EnableWindow(item(id),on);}
    void update()const{InvalidateRect(item(canvas),nullptr,FALSE);}
    int selection(int id)const{return int(SendDlgItemMessageW(h,id,CB_GETCURSEL,0,0));}
    void add(int id,const wstring& s)const{SendDlgItemMessageW(h,id,CB_ADDSTRING,0,LPARAM(s.c_str()));}
    void select(int id,int i)const{SendDlgItemMessageW(h,id,CB_SETCURSEL,i,0);}
    bool checked(int id)const{return IsDlgButtonChecked(h,id)==BST_CHECKED;}
    void margins(const Layout& v){
        bool before=initializing;initializing=true;
        for(int i=0;i<4;++i)text(firstMargin+i,mm(v.margin[i]));
        initializing=before;
    }
    void arrange(){
        RECT r{};GetClientRect(h,&r);
        int w=r.right,b=r.bottom,side=scale(304),pad=scale(20),x=w-side+pad,c=side-2*pad;
        int bar=scale(54),left=w-side;
        auto place=[&](int id,int a,int y,int width,int height){
            MoveWindow(item(id),a,y,width,height,TRUE);
        };
        place(canvas,0,0,left,b-bar);
        int mid=left/2;
        place(previous,mid-scale(88),b-scale(41),scale(37),scale(28));
        place(counter,mid-scale(51),b-scale(41),scale(102),scale(28));
        place(next,mid+scale(51),b-scale(41),scale(37),scale(28));
        place(zoomList,left-scale(114),b-scale(39),scale(98),scale(144));
        // Use the extra height as breathing room, keeping controls grouped.
        int gap=clamp((b-scale(scriptOptions?523:494))/7,-scale(8),scale(16));
        int y=scale(12)+gap;
        place(185,x,y,c,scale(26));y+=scale(34)+gap;
        for(int i=0;i<2;++i){
            place(101+i,x,y,c,scale(19));y+=scale(22);
            place(paperList+i,x,y,c,scale(206));y+=scale(31)+gap/2;
        }
        y+=gap;
        place(103,x,y,c-scale(102),scale(26));
        place(resetMargins,x+c-scale(96),y,scale(96),scale(26));y+=scale(29);
        int col=(c-scale(14))/2;
        for(int i=0;i<4;++i){
            int a=x+(i%2)*(col+scale(14)),at=y+i/2*scale(52);
            place(104+i,a,at,col,scale(19));
            place(firstMargin+i,a,at+scale(20),col,scale(25));
        }
        y+=scale(112)+gap;
        place(108,x,y,c,2);y+=scale(12)+gap;
        int row=scale(scriptOptions && b<scale(500)?24:29);
        for(int id:{themeCheck,linkCheck,numberCheck,commentCheck}){
            if(id==commentCheck && !scriptOptions)continue;
            place(id,x,y,c,row-1);y+=row;
        }
        y+=scale(4);
        place(status,x,y,c,max(scale(32),b-bar-y));
        place(IDOK,x,b-scale(44),col,scale(32));
        place(IDCANCEL,x+c-col,b-scale(44),col,scale(32));
        update();
    }
    void init(HWND window){
        h=window;
        scriptOptions=scriptMark(job.copy.raw).present;
        ShowWindow(item(commentCheck),scriptOptions?SW_SHOWNA:SW_HIDE);
        text(commentCheck,tx(L"Incluir comentarios",L"Include comments",L"Yuyarinakunata yapay"));
        // This opt-in belongs to this export only.
        if(job.includeComments)job.proof.reset();
        job.includeComments=false;
        CheckDlgButton(h,commentCheck,BST_UNCHECKED);
        SetWindowTextW(h,tx(L"Exportar a PDF",L"Export PDF",L"PDF lluqsichiy"));
        text(185,job.title+L".pdf");
        text(101,tx(L"Tamaño de página",L"Page size",L"Raphipa sayaynin"));
        text(102,tx(L"Orientación",L"Orientation",L"Raphipa churaynin"));
        text(103,tx(L"Márgenes (mm)",L"Margins (mm)",L"Patakuna (mm)"));
        text(104,tx(L"Superior",L"Top",L"Hanay"));
        text(105,tx(L"Inferior",L"Bottom",L"Uray"));
        text(106,tx(L"Izquierdo",L"Left",L"Lluq’i"));
        text(107,tx(L"Derecho",L"Right",L"Paña"));
        text(resetMargins,tx(L"Restablecer",L"Reset",L"Kutichiy"));
        text(themeCheck,wstring(tx(L"Usar tema · ",L"Use theme · ",L"Rikch’ay · "))+themes::displayName(cfg.current));
        text(linkCheck,tx(L"Conservar hipervínculos",L"Keep hyperlinks",L"T’inkinakunata waqaychay"));
        text(numberCheck,tx(L"Numerar páginas",L"Number pages",L"Raphikunata yupay"));
        text(IDOK,tx(L"Guardar en…",L"Save to…",L"Waqaychay…"));
        text(IDCANCEL,tx(L"Cancelar",L"Cancel",L"Saqiy"));
        for(const auto& p:papers){
            wstring name=p.id==DMPAPER_LETTER?tx(L"Carta",L"Letter",L"Carta"):p.name;
            add(paperList,name+L"    "+mm(p.w)+L" × "+mm(p.h)+L" mm");
        }
        add(orientationList,tx(L"Vertical",L"Portrait",L"Sayasqa"));
        add(orientationList,tx(L"Horizontal",L"Landscape",L"Sirisqa"));
        add(zoomList,tx(L"Ajustar",L"Fit page",L"Tupachiy"));
        for(int z:{100,150,200})add(zoomList,to_wstring(z)+L" %");
        select(zoomList,0);
        select(paperList,job.layout.paper);select(orientationList,job.layout.landscape?1:0);
        for(int i=0;i<4;++i)SendDlgItemMessageW(h,firstMargin+i,EM_SETLIMITTEXT,12,0);
        margins(job.layout);
        CheckDlgButton(h,linkCheck,job.keepLinks?BST_CHECKED:BST_UNCHECKED);
        CheckDlgButton(h,themeCheck,job.themed?BST_CHECKED:BST_UNCHECKED);
        CheckDlgButton(h,numberCheck,job.numbers?BST_CHECKED:BST_UNCHECKED);
        LOGFONTW lf{};
        if(GetObjectW(reinterpret_cast<HFONT>(SendMessageW(h,WM_GETFONT,0,0)),sizeof lf,&lf)){
            lf.lfWeight=FW_SEMIBOLD;bold=CreateFontIndirectW(&lf);
            if(bold)for(int id:{185,101,102,103,counter,previous,next})
                SendDlgItemMessageW(h,id,WM_SETFONT,WPARAM(bold),TRUE);
        }
        MONITORINFO info{};info.cbSize=sizeof(info);
        GetMonitorInfoW(MonitorFromWindow(win,MONITOR_DEFAULTTONEAREST),&info);
        auto& area=info.rcWork;
        int w=min(scale(1160),int(area.right-area.left)-scale(16));
        int b=min(scale(870),int(area.bottom-area.top)-scale(10));
        SetWindowPos(h,nullptr,(area.left+area.right-w)/2,(area.top+area.bottom-b)/2,w,b,SWP_NOZORDER);
        arrange();initializing=false;
        schedule();
    }
    bool read(Layout& v)const{
        v.paper=selection(paperList);
        v.landscape=selection(orientationList)==1;
        for(int i=0;i<4;++i){
            wchar_t value[16]{};
            GetDlgItemTextW(h,firstMargin+i,value,16);
            if(!parseMargin(value,v.margin[i]))return false;
        }
        return v.valid();
    }
    void controls(){
        int count=job.proof?job.proof->marks.page:0;
        enable(IDOK,ready && !closing);
        enable(previous,ready && page>1);
        enable(next,ready && page<count);
        enable(zoomList,image.w>0);
        text(counter,ready?to_wstring(page)+L" / "+to_wstring(count):L"…");
        update();
    }
    void schedule(){
        if(initializing || closing)return;
        if(task)task->stop=true;
        Layout v;
        bool valid=read(v);
        ready=visible=false;pending=valid;
        pan=zoom?POINT{100000,100000}:POINT{};
        requested=GetTickCount64();
        if(valid)text(status,image.w?L"":tx(L"Preparando vista previa…",L"Preparing preview…",L"Raphita wakichichkan…"));
        else text(status,tx(L"Revisa los márgenes. Deja al menos 30 × 55 mm para el texto.",
            L"Check the margins. Leave at least 30 × 55 mm for text.",
            L"Patakunata qhaway. Qillqapaq 30 × 55 mm nisqallatapas saqiy."));
        enable(IDOK,false);
        if(!image.w)controls();
        if(!valid){
            enable(previous,false);enable(next,false);
            text(counter,L"—");
        }
        if(pending || worker){
            SetTimer(h,1,16,nullptr);
            if(!worker)PostMessageW(h,previewTick,0,0);
        }
    }
    void navigate(int delta){
        if(!ready || !job.proof || page+delta<1 || page+delta>job.proof->marks.page)return;
        page+=delta;schedule();
    }
    void cancel(){
        if(!worker){EndDialog(h,IDCANCEL);return;}
        closing=true;pending=false;task->stop=true;enable(IDCANCEL,false);
        text(status,tx(L"Cancelando…",L"Cancelling…",L"Sayachichkan…"));
    }
    void tick(DWORD wait=0){
        if(worker){
            bool finished=WaitForSingleObject(worker,wait)==WAIT_OBJECT_0;
            if(!task->stop && task->frame.exchange(false,std::memory_order_acquire)){
                image=std::move(task->image);
                page=task->page;visible=image.w>0;
                if(!finished){
                    text(counter,to_wstring(page)+L" / …");
                    text(status,L"");update();
                }
            }
            if(!finished){
                int n=task->progress;
                if(!task->stop && n>shown && GetTickCount64()-requested>100){
                    shown=n;text(status,wstring(tx(L"Calculando páginas… ",L"Counting pages… ",L"Raphikunata yupachkan… "))+to_wstring(n));
                }
                return;
            }
            CloseHandle(worker);worker=nullptr;
            if(closing){EndDialog(h,IDCANCEL);return;}
            if(!task->stop){
                job.proof=std::move(task->proof);
                ready=bool(job.proof);page=task->page;
                if(!visible)image={};
                if(!ready){image={};visible=false;}
                if(!ready)text(status,task->result==NoPrinter?
                    tx(L"Comprueba Microsoft Print to PDF y el tamaño de página.",L"Check Microsoft Print to PDF and the paper size.",L"Microsoft Print to PDF, raphi sayayta qhaway."):
                    tx(L"No se pudo generar el PDF.",L"Could not generate the PDF.",L"Manam PDFta ruwayta atikunchu."));
                else if(!image.w)text(status,tx(L"Vista previa no disponible. Puedes guardar el PDF.",L"Preview unavailable. You can still save the PDF.",L"Manam rikuchiyta atikunchu. PDFta waqaychay."));
                else if(job.numbers && job.layout.margin[1]<90)text(status,tx(L"Se reservan 9 mm para la numeración.",L"Page numbers reserve 9 mm at the bottom.",L"Raphikunata yupanapaq uranpi 9 mm saqikun."));
                else text(status,L"");
                controls();
            }
            task.reset();
        }
        if(!pending){KillTimer(h,1);return;}
        pending=false;
        Layout v;
        if(!read(v)){schedule();return;}
        if(job.proof && (job.layout.paper!=v.paper || job.layout.landscape!=v.landscape ||
            !std::equal(v.margin,v.margin+4,job.layout.margin) ||
            job.themed!=checked(themeCheck) || job.numbers!=checked(numberCheck) ||
            job.includeComments!=(scriptOptions && checked(commentCheck))))job.proof.reset();
        job.includeComments=scriptOptions && checked(commentCheck);
        job.layout=v;job.themed=checked(themeCheck);job.numbers=checked(numberCheck);
        // Collect regions even if the user toggles links after viewing a page.
        job.keepLinks=true;
        shown=0;task=std::make_unique<Task>(job,content,h,page);
        worker=reinterpret_cast<HANDLE>(_beginthreadex(nullptr,0,Task::work,task.get(),0,nullptr));
        if(!worker){
            task.reset();KillTimer(h,1);
            text(status,tx(L"No se pudo iniciar la vista previa.",L"Could not start the preview.",L"Manam qallariyta atikunchu."));
        }
    }
    void draw(DRAWITEMSTRUCT& o){
        int w=o.rcItem.right,b=o.rcItem.bottom;
        if(w<1 || b<1)return;
        auto dc=o.hDC;
        auto old=SaveDC(dc);
        if(image.w && image.h){
            int a=w-2*scale(18),c=b-2*scale(18);
            if(zoom){
                a=MulDiv(job.layout.width(),winScale::window(h)*(zoom+1),508);
                c=MulDiv(a,image.h,image.w);
            }else if(MulDiv(a,image.h,image.w)>c)a=MulDiv(c,image.w,image.h);
            else c=MulDiv(a,image.h,image.w);
            int mx=max(0,(a-w)/2+scale(18)),my=max(0,(c-b)/2+scale(18));
            pan.x=clamp<int>(pan.x,-mx,mx);pan.y=clamp<int>(pan.y,-my,my);
            int x=(w-a)/2+pan.x,y=(b-c)/2+pan.y;
            int border=SaveDC(dc);
            ExcludeClipRect(dc,x,y,x+a,y+c);
            rect(dc,o.rcItem,RGB(54,57,64));
            rect(dc,{x-1,y-1,x+a+2,y+c+3},RGB(28,30,34));
            RestoreDC(dc,border);
            image.draw(dc,{x,y,x+a,y+c});
        }else{
            rect(dc,o.rcItem,RGB(54,57,64));
            wchar_t value[180]{};GetDlgItemTextW(h,status,value,180);SetBkMode(dc,TRANSPARENT);
            label(dc,o.rcItem,value,bold,RGB(238,239,240));
        }
        RestoreDC(dc,old);
    }
    bool command(int id,int event){
        if(initializing || closing)return false;
        if(id==IDCANCEL){cancel();return true;}
        if(id==IDOK){
            if(ready){
                job.keepLinks=checked(linkCheck);
                EndDialog(h,IDOK);
            }
            return true;
        }
        if(id==previous || id==next){navigate(id==previous?-1:1);return true;}
        if(id==zoomList && event==CBN_SELCHANGE){
            zoom=selection(id);pan=zoom?POINT{100000,100000}:POINT{};update();return true;
        }
        if(id==resetMargins){margins(Layout{});schedule();return true;}
        if((id==paperList || id==orientationList) && event==CBN_SELCHANGE){schedule();return true;}
        if(id>=firstMargin && id<firstMargin+4 && event==EN_CHANGE){schedule();return true;}
        if((id==themeCheck || id==numberCheck || id==commentCheck) && event==BN_CLICKED){schedule();return true;}
        return false;
    }
    ~Dialog(){
        if(worker){
            task->stop=true;
            WaitForSingleObject(worker,INFINITE);
            CloseHandle(worker);
        }
        if(bold)DeleteObject(bold);
    }
};
inline LRESULT CALLBACK canvasProc(HWND,UINT,WPARAM,LPARAM,UINT_PTR,DWORD_PTR);
inline INT_PTR CALLBACK optionsProc(HWND h,UINT m,WPARAM key,LPARAM lp){
    auto d=reinterpret_cast<Dialog*>(GetWindowLongPtrW(h,DWLP_USER));
    if(m==WM_INITDIALOG){
        d=reinterpret_cast<Dialog*>(lp);SetWindowLongPtrW(h,DWLP_USER,lp);
        d->init(h);
        SetWindowSubclass(d->item(canvas),canvasProc,1,DWORD_PTR(d));
#ifdef QILLQAY_VALIDAR
        if(checkOptions)checkOptions(h);
#endif
        return TRUE;
    }
    if(!d)return FALSE;
    switch(m){
    case WM_GETMINMAXINFO:{
        auto info=reinterpret_cast<MINMAXINFO*>(lp);
        info->ptMinTrackSize={d->scale(760),d->scale(490)};
        return TRUE;
    }
    case WM_SIZE:if(key!=SIZE_MINIMIZED)d->arrange();return TRUE;
    case WM_DRAWITEM:if(key==canvas){d->draw(*reinterpret_cast<DRAWITEMSTRUCT*>(lp));return TRUE;}break;
    case WM_CLOSE:d->cancel();return TRUE;
    case WM_COMMAND:return d->command(LOWORD(key),HIWORD(key));
    case previewTick:d->tick(1);return TRUE;
    case WM_TIMER:if(key==1){d->tick();return TRUE;}break;
    case WM_MOUSEWHEEL:{
        POINT p{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};RECT r{};
        GetWindowRect(d->item(canvas),&r);
        if(!PtInRect(&r,p))break;
        int dir=GET_WHEEL_DELTA_WPARAM(key)>0?-1:1;
        if(d->zoom){d->pan.y-=dir*d->scale(90);d->update();}
        else d->navigate(dir);
        return TRUE;
    }
    case WM_SETCURSOR:
        if(HWND(key)==d->item(canvas) && d->zoom){SetCursor(LoadCursorW(nullptr,IDC_HAND));return TRUE;}
        break;
    }
    return FALSE;
}
inline LRESULT CALLBACK canvasProc(HWND h,UINT m,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR data){
    auto& d=*reinterpret_cast<Dialog*>(data);
    POINT p{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
    if(m==WM_LBUTTONDOWN && d.zoom){SetCapture(h);d.cursor=p;return 0;}
    if(m==WM_MOUSEMOVE && GetCapture()==h){
        d.pan.x+=p.x-d.cursor.x;d.pan.y+=p.y-d.cursor.y;d.cursor=p;d.update();return 0;
    }
    if(m==WM_LBUTTONUP && GetCapture()==h){ReleaseCapture();return 0;}
    if(m==WM_NCDESTROY)RemoveWindowSubclass(h,canvasProc,1);
    return DefSubclassProc(h,m,wp,lp);
}
inline bool options(Job& job){
    Dialog d{job};
    return DialogBoxParamW(instance,MAKEINTRESOURCEW(202),win,optionsProc,reinterpret_cast<LPARAM>(&d))==IDOK;
}
}
