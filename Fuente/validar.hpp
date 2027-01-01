#pragma once
#include <psapi.h>
#include <richole.h>
static unsigned long long processTime(){
    FILETIME start{},end{},kernel{},user{};
    GetProcessTimes(GetCurrentProcess(),&start,&end,&kernel,&user);
    auto ticks=[](FILETIME f){return (static_cast<ULONGLONG>(f.dwHighDateTime)<<32)+f.dwLowDateTime;};
    return ticks(kernel)+ticks(user);
}
int measure(){
    if(!openFile(L"..\\Prueba.md"))return 1;
    cfg.autosave=false;doc().path.clear();
    selectRange(editor,{length(projection.text),length(projection.text)});
    ShowWindow(win,SW_SHOWNOACTIVATE);UpdateWindow(win);
    const wstring input=L"Una frase breve para medir el consumo al escribir en la vista visual. Dos palabras y una pregunta sobre el café de Perú.";
    auto t0=GetTickCount64();auto cpu=processTime();
    double ws=0,peak=0,priv=0;
    for(auto c:input){
        send(editor,WM_CHAR,c,1);
        MSG msg{};
        auto until=GetTickCount64()+100;
        while(GetTickCount64()<until){
            while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){
                if(msg.message==WM_QUIT)return 2;
                TranslateMessage(&msg);DispatchMessageW(&msg);
            }
            Sleep(8);
        }
        PROCESS_MEMORY_COUNTERS_EX m{};m.cb=sizeof(m);
        GetProcessMemoryInfo(GetCurrentProcess(),reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&m),sizeof m);
        ws+=m.WorkingSetSize/1048576.;peak=max(peak,m.WorkingSetSize/1048576.);priv+=m.PrivateUsage/1048576.;
    }
    double ms=(processTime()-cpu)/10000.,elapsed=double(GetTickCount64()-t0),n=double(input.size());
    if(doc().raw.size()<input.size() || doc().raw.substr(doc().raw.size()-input.size())!=input)return 3;
    printf("Edicion: %.0f caracteres, %.2f s, WS medio %.2f MiB, maximo %.2f MiB, privado %.2f MiB, CPU %.2f ms, %.4f%% total\n",
        n,elapsed/1000.,ws/n,peak,priv/n,ms,100.*ms/elapsed/GetActiveProcessorCount(ALL_PROCESSOR_GROUPS));
    return 0;
}
// Linked into the local test executable only. Uses its own in-process RichEdit controls.
#define VERIFY(test) do{++tests;if(!(test)){printf("FALLO validar.hpp:%d - %s\n",__LINE__,#test); for(auto c:doc().raw)printf("%04X ",int(c));printf("\nVista: ");for(auto c:richText(editor))printf("%04X ",int(c));printf("\n");fflush(stdout);return 1;}}while(false)
// Test-only rendering of our own controls, without activating a desktop window.
template<class Draw> static bool previewPng(const wchar_t* output,int W,int H,Draw draw){
    BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biPlanes=1;
    bi.bmiHeader.biBitCount=32;bi.bmiHeader.biWidth=W;bi.bmiHeader.biHeight=-H;
    void* pixels=nullptr;
    auto dc=CreateCompatibleDC(nullptr);
    auto bmp=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&pixels,nullptr,0);
    if(!bmp){DeleteDC(dc);return false;}
    auto old=SelectObject(dc,bmp);
    draw(dc);
    GdiFlush();
    if(!output){SelectObject(dc,old);DeleteObject(bmp);DeleteDC(dc);return true;}
    ComPtr<IWICImagingFactory> factory;ComPtr<IWICStream> stream;
    ComPtr<IWICBitmapEncoder> encoder;ComPtr<IWICBitmapFrameEncode> frame;
    WICPixelFormatGUID format=GUID_WICPixelFormat24bppBGR;
    ComPtr<IWICBitmap> image;
    bool ok=SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory))) &&
        SUCCEEDED(factory->CreateBitmapFromMemory(W,H,GUID_WICPixelFormat32bppBGR,W*4,W*H*4,static_cast<BYTE*>(pixels),&image)) &&
        SUCCEEDED(factory->CreateStream(&stream)) && SUCCEEDED(stream->InitializeFromFilename(output,GENERIC_WRITE)) &&
        SUCCEEDED(factory->CreateEncoder(GUID_ContainerFormatPng,nullptr,&encoder)) &&
        SUCCEEDED(encoder->Initialize(stream.Get(),WICBitmapEncoderNoCache)) &&
        SUCCEEDED(encoder->CreateNewFrame(&frame,nullptr)) && SUCCEEDED(frame->Initialize(nullptr)) &&
        SUCCEEDED(frame->SetSize(W,H)) && SUCCEEDED(frame->SetPixelFormat(&format)) &&
        SUCCEEDED(frame->WriteSource(image.Get(),nullptr)) && SUCCEEDED(frame->Commit()) && SUCCEEDED(encoder->Commit());
    SelectObject(dc,old);DeleteObject(bmp);DeleteDC(dc);return ok;
}
static bool previewThemes(const wchar_t* output){
    themes::Gallery g;g.prepare(96);
    return previewPng(output,themes::Gallery::width,themes::Gallery::height,[&](HDC dc){
        g.paintBase(dc);
        for(int i=0;i<themes::size;i++)g.tile(dc,i,g.bounds(i),false);
    });
}
static bool previewEditor(const wchar_t* output){
    RECT r{};ptr(editor,EM_GETRECT,0,&r);
    POINTL end{};send(editor,EM_POSFROMCHAR,reinterpret_cast<WPARAM>(&end),length(projection.text));
    int width=min(px(575),int(r.right-r.left+px(40))),height=end.y+px(44);
    return previewPng(output,width,height,[&](HDC dc){
        rect(dc,{0,0,width,height},pal.bg);
        SetViewportOrgEx(dc,px(22)-r.left,0,nullptr);
        send(editor,WM_PRINTCLIENT,reinterpret_cast<WPARAM>(dc),PRF_CLIENT|PRF_ERASEBKGND);
    });
}
// Paint our own RichEdit to memory and check both margins all the way to
// the last row. This catches stale stripes left by a previous palette.
static bool checkBackground(HWND control,const wchar_t* output){
    RECT area{},bounds{};GetClientRect(control,&bounds);ptr(control,EM_GETRECT,0,&area);
    int width=bounds.right,height=bounds.bottom;bool ok=true;
    if(width<=0 || height<=0 || area.bottom<height-1 || (GetWindowLongW(control,GWL_STYLE)&WS_HSCROLL))return false;
    auto draw=[&](HDC dc){
        rect(dc,{0,0,width,height},RGB(0,255,0));
        send(control,WM_PRINTCLIENT,reinterpret_cast<WPARAM>(dc),PRF_CLIENT|PRF_ERASEBKGND);
        tablas::paintGrid(control,dc);
        pictures::paint(control,dc);
        for(int x:{4,width-5})for(int y=0;y<height;++y){
            COLORREF pixel=GetPixel(dc,x,y);
            if(pixel!=pal.bg){
                printf("Background mismatch x=%d y=%d color=%lx expected=%lx\n",x,y,pixel,pal.bg);
                ok=false;break;
            }
        }
    };
    if(output && *output)return previewPng(output,width,height,draw) && ok;
    auto screen=GetDC(nullptr);
    auto dc=CreateCompatibleDC(screen);
    auto bitmap=CreateCompatibleBitmap(screen,width,height);
    auto prev=SelectObject(dc,bitmap);
    draw(dc);SelectObject(dc,prev);DeleteObject(bitmap);DeleteDC(dc);ReleaseDC(nullptr,screen);
    return ok;
}
// Run with QILLQAY_PERF set to a local Markdown file. Read only, isolated INI.
inline int perfTest(const wchar_t* path){
    std::string bytes;wstring body;files::Format fmt;
    if(!files::read(path,bytes)||!files::decode(bytes,body,fmt)||body.empty()||body.size()>visualLimit)return 2;
    cfg.autosave=false;
    if(GetEnvironmentVariableW(L"QILLQAY_PERF_4X",nullptr,0) && 4*(body.size()+1)<=visualLimit){
        body+=L"\n";body+=body;body+=body;
    }
    auto temp=files::full(L"perf-"+to_wstring(GetCurrentProcessId()));
    cfg.file=temp+L".ini";
    if(GetFileAttributesW(cfg.file.c_str())!=INVALID_FILE_ATTRIBUTES)return 3;
    SetWindowPos(win,nullptr,0,0,1920,1040,SWP_NOMOVE|SWP_NOACTIVATE|SWP_NOZORDER);
    auto elapsed=[](auto fn){
        LARGE_INTEGER t0,t1,hz;QueryPerformanceFrequency(&hz);QueryPerformanceCounter(&t0);
        fn();QueryPerformanceCounter(&t1);return double(t1.QuadPart-t0.QuadPart)*1000/hz.QuadPart;
    };
    auto run=[&](const char* label,auto fn){double ms=elapsed(fn);printf("%s %.2f ms\n",label,ms);fflush(stdout);};
    auto& d=doc();d.path=path;d.raw=body;d.sel={};d.dirty=false;
    cfg.select(themes::classicDark);cfg.select(themes::classicLight);appearance();
    printf("UTF16 %d, bytes %zu\n",length(body),bytes.size());
    run("visual",[&]{render();});
    printf("spans %zu, words %d\n",projection.spans.size(),d.words);
    run("parse x10",[&]{Projection tempView;for(int i=0;i<10;++i)tempView.parse(body);});
    for(int round=0;round<3;++round){
        run("theme",[&]{action(Theme);});
        run("markdown",[&]{action(ModeStart+Source);});
        run("split",[&]{action(ModeStart+Split);});
        run("reader",[&]{mode(Split);action(ModeStart+Reader);});
        run("visual",[&]{action(ModeStart+Visual);});
        run("idle repaint",[&]{render(false);});
        if(richText(editor)!=projection.text || d.raw!=body || d.dirty)return 4;
    }
    printf("style %08lx, exstyle %08lx\n",GetWindowLongW(editor,GWL_STYLE),GetWindowLongW(editor,GWL_EXSTYLE));
    run("idle current line",[&]{editedLine=0;finishTyping();});
    run("search open",[&]{action(Find);});action(HideFind);
    run("focus mode",[&]{action(Concentrate);});action(Concentrate);
    SetWindowLongPtrW(win,GWL_EXSTYLE,GetWindowLongPtrW(win,GWL_EXSTYLE)|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE);
    SetWindowPos(win,nullptr,-30000,-30000,1920,1040,SWP_NOACTIVATE|SWP_NOZORDER|SWP_SHOWWINDOW);
    for(int i=0;i<4;++i){
        send(editor,EM_LINESCROLL,0,i?5:46);
        run("theme incl. redraw",[&]{action(Theme);});
        wchar_t file[MAX_PATH]{};
        if(i<2 && GetEnvironmentVariableW(L"QILLQAY_TEST_SCREEN",file,MAX_PATH)){
            auto out=wstring(file)+(cfg.dark()?L"-dark.png":L"-light.png");
            if(!checkBackground(editor,out.c_str()))return 8;
        }else if(!checkBackground(editor,nullptr))return 8;
        if(i==1){
            mode(Source);mode(Split);
            if(!checkBackground(editor,nullptr)||!checkBackground(preview,nullptr)||richText(editor)!=body)return 9;
            mode(Split);if(richText(editor)!=body)return 10;
            mode(Reader);if(!checkBackground(preview,nullptr))return 11;
            mode(Visual);
        }
    }
    ShowWindow(win,SW_HIDE);
    if(GetEnvironmentVariableW(L"QILLQAY_PERF_UI",nullptr,0)){
        std::string fresh;
        DeleteFileW(cfg.file.c_str());
        return files::read(path,fresh)&&fresh==bytes&&d.raw==body&&!d.dirty?0:12;
    }
    auto pdf=temp+L".pdf";
    if(GetFileAttributesW(pdf.c_str())!=INVALID_FILE_ATTRIBUTES)return 5;
    run("PDF total",[&]{
        run("PDF dispatch",[&]{exportPdf(pdf);});
        if(!pdf::thread)return;
        run("theme during PDF",[&]{action(Theme);});
        DWORD result;
        while(!pdf::done(result))Sleep(5);
        printf("PDF result %lu\n",result);KillTimer(win,pdfTimer);
    });
    std::string data;
    for(int k=0;k<80 && !files::read(pdf,data);++k)Sleep(50);
    if(data.size()<1000 || data.find("%PDF-")!=0 || data.find("%%EOF")==std::string::npos)return 6;
    printf("PDF %zu bytes\n",data.size());
    if(!GetEnvironmentVariableW(L"QILLQAY_DEJAR_PDF",nullptr,0))DeleteFileW(pdf.c_str());
    DeleteFileW(cfg.file.c_str());
    if(!files::read(path,data)||data!=bytes||d.raw!=body||d.dirty)return 7;
    printf("Source and document unchanged.\n");
    return 0;
}
// Run this in a separate process before initializing OLE or creating windows.
// A distinct window station owns its own clipboard. Never empty WinSta0.
static HWINSTA isolated=nullptr;
static bool privateStation(){
    wchar_t actual[128]{};DWORD used=0;
    return isolated && GetUserObjectInformationW(GetProcessWindowStation(),UOI_NAME,actual,sizeof actual,&used) &&
        L"QillqayPaste-"+to_wstring(GetCurrentProcessId())==actual;
}
static DWORD WINAPI privatePasteThread(LPVOID desktop){
    if(!SetThreadDesktop(static_cast<HDESK>(desktop)) || !privateStation()){printf("Clipboard isolation: %lu\n",GetLastError());return 9;}
    return DWORD(wWinMain(GetModuleHandleW(nullptr),nullptr,nullptr,SW_HIDE));
}
static int isolateClipboard(){
    auto name=L"QillqayPaste-"+to_wstring(GetCurrentProcessId());
    isolated=CreateWindowStationW(name.c_str(),CWF_CREATE_ONLY,WINSTA_ALL_ACCESS,nullptr);
    if(!isolated || !SetProcessWindowStation(isolated)){printf("Private station: %lu\n",GetLastError());return 9;}
    auto desktop=CreateDesktopW(L"Paste",nullptr,nullptr,0,GENERIC_ALL,nullptr);
    if(!desktop){printf("Private desktop: %lu\n",GetLastError());return 9;}
    auto worker=CreateThread(nullptr,0,privatePasteThread,desktop,0,nullptr);
    if(!worker)return 9;
    DWORD status=9;
    if(WaitForSingleObject(worker,45000)==WAIT_OBJECT_0)GetExitCodeThread(worker,&status);
    CloseHandle(worker);
    return int(status);
}
static bool putTestClipboard(UINT format,const void* data,size_t n){
    if(!privateStation())return false;
    auto block=GlobalAlloc(GMEM_MOVEABLE,n);
    auto dst=block?GlobalLock(block):nullptr;
    if(!dst){if(block)GlobalFree(block);return false;}
    memcpy(dst,data,n);GlobalUnlock(block);
    if(!OpenClipboard(win)){GlobalFree(block);return false;}
    bool ok=EmptyClipboard() && SetClipboardData(format,block);
    CloseClipboard();if(!ok)GlobalFree(block);return ok;
}
// Runs on the isolated test desktop. Dismiss the native popup as soon
// as Windows reports its commands, without injecting global mouse input.
static LRESULT CALLBACK watchImageMenu(HWND w,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR value){
    if(msg==WM_INITMENUPOPUP){
        auto m=reinterpret_cast<HMENU>(wp);
        if(GetMenuState(m,150,MF_BYCOMMAND)!=UINT(-1) && GetMenuState(m,51,MF_BYCOMMAND)!=UINT(-1))
            ++*reinterpret_cast<int*>(value);
        EndMenu();
    }
    return DefSubclassProc(w,msg,wp,lp);
}
static int nativePictures(){
    int tests=0;cfg.autosave=false;uiLanguage=0;
    {
        VERIFY(privateStation());
        const wstring grid=L"| A | B |\n| --- | --- |\n| Before **bold** [link](https://example.org) after | Other |";
        auto first=int(grid.find(L"Before")),last=int(grid.find(L" | Other"));
        replaceRange({0,0},grid,first,last);
        send(editor,WM_COPY);
        VERIFY(OpenClipboard(win));
        auto block=GetClipboardData(CF_UNICODETEXT);
        auto content=static_cast<const wchar_t*>(GlobalLock(block));
        bool copied=content && wstring(content)==L"Before bold link after";
        if(content)GlobalUnlock(block);
        CloseClipboard();
        VERIFY(copied && doc().raw==grid);
        send(editor,WM_CUT);
        VERIFY(doc().raw==grid.substr(0,first)+grid.substr(last));
        action(Undo);VERIFY(doc().raw==grid);
        action(Undo);VERIFY(doc().raw.empty());
        printf("Formatted cell copy and cut on isolated clipboard OK\n");
    }
    const std::string page="Version:1.0\r\nSourceURL:https://example.org/doc/a\r\n<html><!--StartFragment-->"
        "<h2>Título &amp; datos</h2><p>Texto <strong>útil</strong> y <em>más</em> <a href='/b'>aquí</a>.</p>"
        "<script>bad()</script><ul><li>Uno</li><li>Dos</li></ul><!--EndFragment--></html>";
    VERIFY(putTestClipboard(webPaste::format(),page.c_str(),page.size()+1));
    send(editor,WM_PASTE);
    VERIFY(doc().raw==L"## Título & datos\n\nTexto **útil** y *más* [aquí](https://example.org/b).\n\n- Uno\n- Dos");
    action(Undo);VERIFY(doc().raw.empty());
    auto root=files::full(L"Pegar ñ "+to_wstring(GetCurrentProcessId()));
    auto path=root+L"\\Prueba de imagen.md";
    auto second=root+L"\\otra carpeta";
    VERIFY(CreateDirectoryW(root.c_str(),nullptr) && CreateDirectoryW(second.c_str(),nullptr));
    std::string ico;VERIFY(files::read(L"qillqay.ico",ico));
    auto sig=ico.find("\x89PNG");auto end=ico.find("IEND",sig);VERIFY(end!=std::string::npos);
    auto png=ico.substr(sig,end+8-sig);
    VERIFY(putTestClipboard(RegisterClipboardFormatW(L"PNG"),png.data(),png.size()));
    auto native=[](HWND w){
        GETTEXTEX g{1024,GT_RAWTEXT,1200,nullptr,nullptr};wchar_t buf[512]{};
        send(w,EM_GETTEXTEX,reinterpret_cast<WPARAM>(&g),reinterpret_cast<LPARAM>(buf));
        return int(std::count(buf,buf+512,wchar_t(0xFFFC)));
    };
    // A new profile embeds Ctrl+V even in an unsaved draft. Switching modes
    // before the first disk write must not change a pending attachment.
    cfg.file=root+L"\\paste.ini";
    VERIFY(cfg.embedOnPaste() && GetFileAttributesW(cfg.file.c_str())==INVALID_FILE_ATTRIBUTES);
    VERIFY(shortcut('V',true,false,false) && portable::hasImages(doc()) && doc().pictures.size()==1);
    auto key=doc().pictures.front().name;
    VERIFY(pictureId(key) && doc().raw==L"![Imagen]["+key+L"]\n" && doc().path.empty());
    VERIFY(native(editor)==1 && doc().raw.find(L"base64")==wstring::npos);
    action(Undo);VERIFY(doc().raw.empty() && !portable::hasImages(doc()));
    action(Redo);VERIFY(native(editor)==1 && portable::hasImages(doc()));
    action(PasteFolder);VERIFY(!cfg.embedOnPaste());
    auto draftFile=root+L"\\Nota nueva.md";
    VERIFY(files::save(draftFile,"",nullptr)==files::Ok);
    doc().path=draftFile;
    VERIFY(saveDoc(active) && !doc().dirty && doc().footer.find("]: data:image/png;base64,")!=std::string::npos);
    VERIFY(GetFileAttributesW((root+L"\\imagenes").c_str())==INVALID_FILE_ATTRIBUTES);
    action(Close);VERIFY(openFile(draftFile) && portable::hasImages(doc()) && *doc().pictures.front().bytes==png);
    mode(Source);
    auto& tail=sourceTail::panels[0];
    VERIFY(tail.owner==&doc() && tail.bytes(doc())==doc().footer && richText(editor)==doc().raw);
    VERIFY((GetWindowLongW(tail.text,GWL_STYLE)&ES_READONLY) && richText(tail.text).find(L"data:image/png;base64,")!=wstring::npos);
    mode(Reader);VERIFY(native(preview)==1 && !tail.owner);
    action(Close);VERIFY(DeleteFileW(draftFile.c_str()));
    // Paste in the middle of plain text. The image stays visible and
    // the two paragraph fragments survive undo without stray newlines.
    action(PasteEmbedded);
    replaceRange({0,0},L"AntesDespués",5,5);
    VERIFY(shortcut('V',true,false,false) && native(editor)==1);
    VERIFY(doc().raw.find(L"Antes\n![Imagen][")==0 && doc().raw.substr(doc().raw.size()-8)==L"\nDespués");
    action(Undo);VERIFY(doc().raw==L"AntesDespués" && doc().sel.a==5);
    action(Undo);VERIFY(doc().raw.empty());action(Close);
    action(PasteFolder);
    // Explicit folder mode retains the previous PNG workflow.
    VERIFY(shortcut('V',true,false,false) && doc().pictures.size()==1);
    auto name=doc().pictures.front().name,markup=doc().raw;
    VERIFY(markup==L"![Imagen]("+name+L")\n" && doc().path.empty());
    auto target=files::full(root+L"\\"+name);
    VERIFY(native(editor)==1 && richText(editor,true)==projection.text);
    action(Undo);VERIFY(doc().raw.empty() && doc().pictures.size()==1);
    action(Redo);VERIFY(doc().raw==markup && native(editor)==1);
    mode(Reader);VERIFY(native(preview)==1);
    VERIFY(shortcut('V',true,false,false) && doc().raw==markup);
    mode(Visual);
    selectRange(editor,{0,0});syncLive();VERIFY(richText(editor).find(L"![Imagen]")==0);
    selectRange(editor,{length(projection.text),length(projection.text)});syncLive();VERIFY(native(editor)==1);
    const wchar_t more[]=L"Fotografía de prueba";
    VERIFY(putTestClipboard(CF_UNICODETEXT,more,sizeof more));
    VERIFY(shortcut('V',true,false,false) && doc().raw==markup+more);
    VERIFY(native(editor)==1);
    action(Undo);VERIFY(doc().raw==markup && native(editor)==1);
    doc().path=path;
    // First save: first stage the PNG, then verify the document atomically.
    VERIFY(files::save(path,"",nullptr)==files::Ok);
    // A conflicting destination must leave no orphaned staged PNG.
    std::string unexpected="changed";
    VERIFY(images::saveDocument(doc(),path,"blocked",&unexpected)==files::Conflict);
    VERIFY(GetFileAttributesW(target.c_str())==INVALID_FILE_ATTRIBUTES && doc().pictures.front().bytes);
    VERIFY(saveDoc(active) && !doc().dirty && !doc().pictures.front().bytes);
    std::string saved;VERIFY(files::read(target,saved) && saved==png);
    VERIFY(files::read(path,saved) && saved.find("![Imagen](imagenes/qillqay-")==0);
    action(Close);VERIFY(openFile(path) && doc().raw==markup);
    mode(Reader);VERIFY(native(preview)==1);
    mode(Source);selectRange(editor,{length(doc().raw),length(doc().raw)});
    // Windows synthesizes CF_BITMAP from a 24-bit bottom-up DIB.
    BITMAPINFOHEADER head{};head.biSize=sizeof head;head.biWidth=4;head.biHeight=3;
    head.biPlanes=1;head.biBitCount=24;head.biCompression=BI_RGB;head.biSizeImage=36;
    vector<BYTE> dib(sizeof head+36,129);memcpy(dib.data(),&head,sizeof head);
    VERIFY(putTestClipboard(CF_DIB,dib.data(),dib.size()));
    send(editor,WM_PASTE);
    VERIFY(doc().pictures.size()==1 && doc().raw.find(markup)==0 && doc().raw.size()>markup.size());
    auto other=doc().pictures.front().name;VERIFY(other!=name);
    auto target2=files::full(root+L"\\"+other);
    mode(Reader);VERIFY(native(preview)==2);
    mode(Source);mode(Split);
    VERIFY(sidePane.open() && native(preview)==2);
    auto beforeThird=doc().raw;
    BITMAPV5HEADER v5{};v5.bV5Size=sizeof v5;v5.bV5Width=2;v5.bV5Height=-2;v5.bV5Planes=1;
    v5.bV5BitCount=32;v5.bV5Compression=BI_BITFIELDS;v5.bV5SizeImage=16;v5.bV5CSType=LCS_sRGB;
    v5.bV5RedMask=0xff0000;v5.bV5GreenMask=0x00ff00;v5.bV5BlueMask=0xff;v5.bV5AlphaMask=0xff000000;
    vector<BYTE> data(sizeof v5+16,255);memcpy(data.data(),&v5,sizeof v5);
    VERIFY(putTestClipboard(CF_DIBV5,data.data(),data.size()));
    selectRange(editor,{length(doc().raw),length(doc().raw)});
    VERIFY(shortcut(VK_INSERT,false,true,false) && doc().pictures.size()==2 && native(preview)==3);
    auto third=files::full(root+L"\\"+doc().pictures.back().name);
    action(Undo);VERIFY(doc().raw==beforeThird && native(preview)==2);mode(Split);
    DROPFILES drop{};drop.pFiles=sizeof drop;drop.fWide=TRUE;
    vector<BYTE> list(sizeof drop+2*(target.size()+2));
    memcpy(list.data(),&drop,sizeof drop);
    memcpy(list.data()+sizeof drop,target.data(),target.size()*sizeof(wchar_t));
    VERIFY(putTestClipboard(CF_HDROP,list.data(),list.size()));
    VERIFY(shortcut('V',true,false,false) && doc().pictures.size()==3 && *doc().pictures.back().bytes==png);
    action(Undo);VERIFY(doc().raw==beforeThird);
    VERIFY(!images::dimensions(4096,4096) && !images::dimensions(0,100));
    ComPtr<IWICImagingFactory> testFactory;
    VERIFY(SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&testFactory))));
    VERIFY(!images::validPng(testFactory.Get(),"bad png") && !images::validPng(testFactory.Get(),png.substr(0,32)));
    cfg.autosave=true;doc().changed=GetTickCount64()-3000;autosave();
    VERIFY(!doc().dirty && files::read(target2,saved) && saved.substr(1,3)=="PNG");
    VERIFY(GetFileAttributesW(third.c_str())==INVALID_FILE_ATTRIBUTES);
    auto copy=second+L"\\copia.md";
    VERIFY(files::read(path,saved) && images::saveDocument(doc(),copy,saved,nullptr)==files::Ok);
    auto moved=files::full(second+L"\\"+name),moved2=files::full(second+L"\\"+other);
    VERIFY(files::read(moved,saved) && saved==png && files::read(moved2,saved));
    action(Close);VERIFY(openFile(copy));mode(Reader);VERIFY(native(preview)==2);
    action(Close);
    VERIFY(DeleteFileW(target.c_str()) && DeleteFileW(target2.c_str()) && DeleteFileW(path.c_str()));
    VERIFY(DeleteFileW(moved.c_str()) && DeleteFileW(moved2.c_str()) && DeleteFileW(copy.c_str()));
    VERIFY(RemoveDirectoryW((root+L"\\imagenes").c_str()) && RemoveDirectoryW((second+L"\\imagenes").c_str()));
    // Export an actual Ctrl+V draft before its first disk save.
    auto one=second+L"\\una nota.md";
    VERIFY(putTestClipboard(RegisterClipboardFormatW(L"PNG"),png.data(),png.size()));
    VERIFY(shortcut('V',true,false,false) && native(editor)==1);
    portable::Copy portableDraft;
    VERIFY(portableDraft.build(doc())==portable::Result::Ok && writeCopy(portableDraft,one)==portable::Result::Ok);
    VERIFY(doc().dirty && doc().path.empty());
    action(Undo);action(Close);
    action(PasteEmbedded);VERIFY(cfg.embedOnPaste());
    VERIFY(openFile(one) && portable::hasImages(doc()) && doc().pictures.size()==1);
    mode(Reader);VERIFY(native(preview)==1);
    mode(Source);selectRange(editor,{length(doc().raw),length(doc().raw)});
    VERIFY(shortcut('V',true,false,false) && doc().pictures.size()==2 && saveDoc(active));
    action(Close);VERIFY(openFile(one) && portable::hasImages(doc()) && doc().pictures.size()==2);
    mode(Reader);VERIFY(native(preview)==2);
    // Switch to external in an already embedded file, then switch back before
    // autosave. Commit the new PNG and retain both embedded images.
    mode(Source);selectRange(editor,{length(doc().raw),length(doc().raw)});
    action(PasteFolder);
    VERIFY(!cfg.embedOnPaste() && !doc().dirty && shortcut('V',true,false,false));
    auto external=doc().pictures.back().name;
    auto externalFile=files::full(second+L"\\"+external);
    VERIFY(doc().pictures.back().mime.empty() && external.find(L"imagenes/")==0);
    action(PasteEmbedded);
    VERIFY(cfg.embedOnPaste() && GetFileAttributesW(externalFile.c_str())==INVALID_FILE_ATTRIBUTES);
    doc().changed=GetTickCount64()-3000;autosave();
    VERIFY(!doc().dirty && files::read(externalFile,saved) && saved==png);
    VERIFY(doc().disk.find("imagenes/qillqay-")!=std::string::npos && doc().footer.find(";base64,")!=std::string::npos);
    action(Close);VERIFY(openFile(one) && doc().pictures.size()==2);
    mode(Reader);VERIFY(native(preview)==3);
    mode(Source);selectRange(editor,{length(doc().raw),length(doc().raw)});
    VERIFY(putTestClipboard(CF_DIB,dib.data(),dib.size()));
    send(editor,WM_PASTE);VERIFY(doc().pictures.size()==3 && doc().pictures.back().mime=="image/png");
    auto mixed=doc().raw;
    action(Undo);VERIFY(!doc().dirty);action(Redo);VERIFY(doc().raw==mixed && doc().dirty);
    VERIFY(saveDoc(active) && files::read(externalFile,saved) && saved==png);
    action(Close);VERIFY(openFile(one) && doc().pictures.size()==3);
    mode(Reader);VERIFY(native(preview)==4);
    // Save As copies managed PNGs while keeping the image definitions in the .md.
    auto relocated=files::full(root+L"\\"+external);
    VERIFY(portable::encode(doc(),saved) && images::saveDocument(doc(),path,saved,nullptr)==files::Ok);
    VERIFY(files::read(relocated,saved) && saved==png);
    action(Close);VERIFY(openFile(path) && doc().pictures.size()==3);
    mode(Reader);VERIFY(native(preview)==4);
    action(Close);VERIFY(DeleteFileW(path.c_str()) && DeleteFileW(relocated.c_str()));
    VERIFY(DeleteFileW(one.c_str()) && DeleteFileW(externalFile.c_str()));
    VERIFY(RemoveDirectoryW((root+L"\\imagenes").c_str()) && RemoveDirectoryW((second+L"\\imagenes").c_str()));
    // A normal text-only file becomes self-contained using Ctrl+V and autosave.
    std::string initial="\xef\xbb\xbf# Nota\r\n";
    VERIFY(files::save(path,initial,nullptr)==files::Ok && openFile(path));
    mode(Source);selectRange(editor,{length(doc().raw),length(doc().raw)});
    VERIFY(shortcut('V',true,false,false) && portable::hasImages(doc()));
    doc().changed=GetTickCount64()-3000;autosave();
    VERIFY(!doc().dirty && files::read(path,saved) && saved.find(initial)==0 && saved.find(";base64,")!=std::string::npos);
    VERIFY(GetFileAttributesW((root+L"\\imagenes").c_str())==INVALID_FILE_ATTRIBUTES);
    action(Close);VERIFY(openFile(path) && portable::hasImages(doc()));
    mode(Reader);VERIFY(native(preview)==1);
    action(Close);VERIFY(DeleteFileW(path.c_str()));
    cfg.autosave=false;
    auto factory=testFactory.Get();
    auto decode=[&](const std::string& input,UINT width,UINT height,vector<BYTE>& result){
        ComPtr<IStream> stream;ComPtr<IWICBitmapDecoder> decoder;ComPtr<IWICBitmapFrameDecode> frame;
        stream.Attach(SHCreateMemStream(reinterpret_cast<const BYTE*>(input.data()),UINT(input.size())));
        ComPtr<IWICFormatConverter> convert;UINT cx=0,cy=0;
        result.resize(width*height*4);
        return stream && SUCCEEDED(factory->CreateDecoderFromStream(stream.Get(),nullptr,WICDecodeMetadataCacheOnDemand,&decoder)) &&
            SUCCEEDED(decoder->GetFrame(0,&frame)) && SUCCEEDED(frame->GetSize(&cx,&cy)) && cx==width && cy==height &&
            SUCCEEDED(factory->CreateFormatConverter(&convert)) &&
            SUCCEEDED(convert->Initialize(frame.Get(),GUID_WICPixelFormat32bppBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom)) &&
            SUCCEEDED(convert->CopyPixels(nullptr,width*4,UINT(result.size()),result.data()));
    };
    constexpr UINT wide=1920,tall=1080;
    vector<BYTE> pixels(wide*tall*4),result;
    unsigned seed=123;
    for(UINT y=0;y<tall;++y)for(UINT x=0;x<wide;++x){
        auto p=&pixels[(wide*y+x)*4];
        seed=seed*1664525+1013904223;
        auto noise=seed>>28;
        p[0]=BYTE(x/9+noise);p[1]=BYTE(y/5+noise);p[2]=BYTE((x+y)/13+noise);p[3]=255;
    }
    auto makePNG=[&](std::string& out){
        ComPtr<IWICBitmap> bitmap;
        return SUCCEEDED(factory->CreateBitmapFromMemory(wide,tall,GUID_WICPixelFormat32bppBGRA,
                         wide*4,UINT(pixels.size()),pixels.data(),&bitmap)) && images::encodeSource(factory,bitmap.Get(),true,out);
    };
    std::string original,balanced,compact;
    VERIFY(makePNG(original) && putTestClipboard(RegisterClipboardFormatW(L"PNG"),original.data(),original.size()));
    size_t sizes[3]{};
    for(int choice:{CompressOff,CompressBalanced,CompressCompact}){
        VERIFY(files::save(path,"",nullptr)==files::Ok && openFile(path));mode(Visual);
        action(choice);
        auto tick=GetTickCount64();
        VERIFY(shortcut('V',true,false,false) && doc().pictures.size()==1 && native(editor)==1);
        auto elapsed=GetTickCount64()-tick;
        if(choice==CompressBalanced){
            auto it=std::find_if(projection.spans.begin(),projection.spans.end(),[](const Span& f){return f.imageW>0;});
            VERIFY(it!=projection.spans.end());
            auto box=pictures::bounds(editor,*it);auto pos=MAKELPARAM(box.left+24,box.top+24);
            int menus=0;
            VERIFY(SetWindowSubclass(win,watchImageMenu,1,reinterpret_cast<DWORD_PTR>(&menus)));
            send(editor,WM_LBUTTONDOWN,MK_LBUTTON,pos);send(editor,WM_LBUTTONUP,0,pos);
            VERIFY(!menus && pictures::current(editor));
            send(editor,WM_RBUTTONDOWN,MK_RBUTTON,pos);send(editor,WM_RBUTTONUP,0,pos);
            VERIFY(menus==1 && !pictures::selected.pane);
            VERIFY(RemoveWindowSubclass(win,watchImageMenu,1));
        }
        auto bytes=*doc().pictures.front().bytes;
        if(choice==CompressOff)VERIFY(bytes==original);
        if(choice==CompressBalanced){
            balanced=bytes;
            VERIFY(images::jpeg(bytes) && bytes.size()<original.size() && decode(bytes,wide,tall,result));
            unsigned long long error=0;
            for(size_t i=0;i<pixels.size();++i)error+=abs(int(result[i])-pixels[i]);
            printf("Error medio RGB %.2f/255\n",double(error)/(wide*tall*3));
            VERIFY(error<wide*tall*3ull*6);
        }
        if(choice==CompressCompact){
            compact=bytes;
            VERIFY(images::jpeg(bytes) && bytes.size()<balanced.size() && decode(bytes,1600,900,result));
        }
        VERIFY(saveDoc(active) && files::read(path,saved));
        sizes[choice-CompressOff]=saved.size();
        printf("Perfil %d: imagen %zu, .md %zu bytes, Ctrl+V %llu ms\n",choice-CompressOff,bytes.size(),saved.size(),elapsed);
        action(Close);VERIFY(openFile(path) && *doc().pictures.front().bytes==bytes);
        mode(Reader);VERIFY(native(preview)==1);
        action(Close);VERIFY(DeleteFileW(path.c_str()));
    }
    VERIFY(sizes[0]>sizes[1] && sizes[1]>sizes[2]);
    action(CompressBalanced);action(PasteFolder);
    VERIFY(files::save(path,"",nullptr)==files::Ok && openFile(path));
    VERIFY(shortcut('V',true,false,false) && doc().pictures.size()==1);
    auto jpg=doc().pictures.front().name;
    auto originalFile=files::full(root+L"\\"+jpg),newFile=files::full(second+L"\\"+jpg);
    VERIFY(jpg.substr(jpg.size()-4)==L".jpg" && saveDoc(active) && files::read(originalFile,saved) && saved==balanced);
    action(Close);VERIFY(openFile(path) && images::saveDocument(doc(),copy,doc().disk,nullptr)==files::Ok);
    VERIFY(files::read(newFile,saved) && saved==balanced);
    action(Close);VERIFY(DeleteFileW(path.c_str()) && DeleteFileW(copy.c_str()) && DeleteFileW(originalFile.c_str()) && DeleteFileW(newFile.c_str()));
    VERIFY(RemoveDirectoryW((root+L"\\imagenes").c_str()) && RemoveDirectoryW((second+L"\\imagenes").c_str()));
    std::string candidate;
    VERIFY(images::fromBytes(factory,compact,Compression::Balanced,candidate) && candidate.size()<=compact.size());
    pixels[3]=64;
    VERIFY(makePNG(original) && images::fromBytes(factory,original,Compression::Balanced,candidate) &&
           !images::jpeg(candidate) && decode(candidate,wide,tall,result) && result==pixels);
    VERIFY(images::fromBytes(factory,original,Compression::Compact,candidate) && !images::jpeg(candidate) &&
           decode(candidate,1600,900,result) && result[3]<255);
    data[sizeof v5+3]=96;
    VERIFY(putTestClipboard(CF_DIBV5,data.data(),data.size()) &&
           images::clipboard(editor,candidate,Compression::Balanced)==images::Paste::Image &&
           decode(candidate,2,2,result) && result[3]==96);
    std::fill(pixels.begin(),pixels.begin()+pixels.size()/2,BYTE(255));
    VERIFY(makePNG(original) && images::fromBytes(factory,original,Compression::Balanced,candidate) &&
           !images::jpeg(candidate) && decode(candidate,wide,tall,result) && result==pixels);
    VERIFY(DeleteFileW(cfg.file.c_str()));
    VERIFY(RemoveDirectoryW(second.c_str()) && RemoveDirectoryW(root.c_str()));
    printf("Portapapeles aislado: %d verificaciones PNG, DIB, texto, vista, guardado y copia OK\n",tests);
    return 0;
}
static int testPortable(int& tests,const wstring& name,const wstring& png,const std::string& bytes,const wstring& imageText){
    // A shareable copy must still render after the original photo is deleted.
    {
        using R=portable::Result;
        const auto folder=name+L" portátil ñ";
        const auto only=folder+L"\\Ave común.md";
        VERIFY(CreateDirectoryW(folder.c_str(),nullptr));
        std::string onDisk;
        auto imageCount=[](HWND w){
            GETTEXTEX raw{1024,GT_RAWTEXT,1200,nullptr,nullptr};wchar_t buf[512]{};
            send(w,EM_GETTEXTEX,reinterpret_cast<WPARAM>(&raw),reinterpret_cast<LPARAM>(buf));
            return std::count(buf,buf+512,wchar_t(0xFFFC));
        };
        auto source=doc().raw;
        portable::Copy snapshot;
        VERIFY(snapshot.build(doc())==R::Ok && snapshot.paths.size()==1);
        VERIFY(snapshot.file.disk.find("]: data:image/png;base64,")!=std::string::npos);
        VERIFY(snapshot.file.disk.find(".png")==std::string::npos && snapshot.file.raw.size()<100);
        VERIFY(writeCopy(snapshot,only,[](const vector<wstring>&){return false;})==R::Cancelled);
        VERIFY(GetFileAttributesW(only.c_str())==INVALID_FILE_ATTRIBUTES);
        VERIFY(writeCopy(snapshot,only,[](const vector<wstring>& p){return p.size()==1;})==R::Ok);
        VERIFY(doc().raw==source && !portable::hasImages(doc()) && doc().dirty);
        VERIFY(DeleteFileW(png.c_str()));
        VERIFY(openFile(only) && portable::hasImages(doc()) && doc().pictures.size()==1 && *doc().pictures.front().bytes==bytes);
        VERIFY(doc().raw==snapshot.file.raw && doc().raw.find(L"base64")==wstring::npos);
        VERIFY(writeCopy(snapshot,only)==R::InUse);
        mode(Reader);VERIFY(imageCount(preview)==1 && richText(preview)==imageText);
        mode(Visual);selectRange(editor,{length(projection.text),length(projection.text)});syncLive();
        VERIFY(imageCount(editor)==1 && richText(editor,true)==projection.text);
        mode(Source);VERIFY(richText(editor)==snapshot.file.raw);
        auto initial=doc().raw;
        replaceRange({0,0},L"¡Árbol! 🌳\n");
        action(Undo);VERIFY(!doc().dirty && doc().raw==initial);
        action(Redo);VERIFY(doc().dirty && doc().raw.find(L"¡Árbol!")==0);
        doc().changed=GetTickCount64()-3000;cfg.autosave=true;autosave();
        VERIFY(!doc().dirty && files::read(only,onDisk) && onDisk.find("]: data:image/png;base64,")!=std::string::npos);
        action(Close);VERIFY(openFile(only) && portable::hasImages(doc()) && *doc().pictures.front().bytes==bytes);
        mode(Reader);VERIFY(displayed.images);
        mode(Source);replaceRange({0,length(doc().raw)},L"Sin fotos");
        VERIFY(saveDoc(active) && files::read(only,onDisk) && onDisk=="Sin fotos");
        action(Undo);VERIFY(saveDoc(active) && files::read(only,onDisk) && onDisk.find("base64,")!=std::string::npos);
        VERIFY(files::save(only,"otro editor",&onDisk)==files::Ok);
        replaceRange({0,0},L"Prueba");
        VERIFY(!saveDoc(active,false,true) && doc().blocked && doc().dirty && files::read(only,onDisk) && onDisk=="otro editor");
        doc().dirty=false;action(Close);VERIFY(doc().raw==source);
        VERIFY(DeleteFileW(only.c_str()) && RemoveDirectoryW(folder.c_str()));
        Document draft;draft.format.bom=true;draft.format.newline=L"\r\n";
        auto link=images::newName();
        draft.pictures.push_back({link,std::make_shared<std::string>(bytes),{}});
        draft.raw=L"## Cóndor 🦅\n![Ave]("+link+L") ![Otra]("+link+L")\n";
        draft.raw+=L"\x60![literal](no.png)\x60\n~~~\n![literal](no.png)\n~~~\n";
        portable::Copy twice;
        VERIFY(twice.build(draft)==R::Ok && twice.paths.empty() && twice.file.pictures.size()==1);
        VERIFY(twice.file.disk.find("imagenes/")==std::string::npos && twice.file.disk.find("![literal](no.png)")!=std::string::npos);
        Document reopened;reopened.disk=twice.file.disk;
        VERIFY(portable::decode(reopened) && portable::hasImages(reopened) && reopened.format.bom && reopened.format.newline==L"\r\n");
        VERIFY(portable::encode(reopened,onDisk) && onDisk==twice.file.disk);
        Document previous;
        auto prior=twice.file.disk;
        for(size_t i=0;(i=prior.find("[qillqay-",i))!=std::string::npos;++i)
            prior.replace(i,9,legacy::definition);
        previous.disk=prior;
        VERIFY(portable::decode(previous) && previous.pictures.size()==1 && *previous.pictures[0].bytes==bytes);
        Projection previousView;previousView.parse(previous.raw);
        VERIFY(std::count_if(previousView.spans.begin(),previousView.spans.end(),[](const Span& f){return f.style==Image;})==2);
        VERIFY(portable::encode(previous,onDisk) && onDisk==prior);
        Projection refs;refs.parse(reopened.raw);
        VERIFY(std::count_if(refs.spans.begin(),refs.spans.end(),[](const Span& s){return s.style==Image;})==2);
        portable::Copy again;
        VERIFY(again.build(reopened)==R::Ok && again.file.disk==twice.file.disk);
        // Invalid or unrelated tails must survive an ordinary save byte for byte.
        Document damaged;damaged.disk=twice.file.disk;
        damaged.disk[damaged.disk.find(";base64,")+8]='?';
        VERIFY(portable::decode(damaged) && !portable::hasImages(damaged) && damaged.pictures.empty());
        VERIFY(portable::encode(damaged,onDisk) && onDisk==damaged.disk);
        Document duplicate;duplicate.disk=twice.file.disk+twice.file.disk.substr(twice.file.disk.rfind("\r\n\r\n[")+4);
        VERIFY(portable::decode(duplicate) && !portable::hasImages(duplicate) && portable::encode(duplicate,onDisk) && onDisk==duplicate.disk);
        Document bad;
        bad.raw=L"![mal](https://invalid.example/a.png)";
        VERIFY(portable::Copy{}.build(bad)==R::Missing);
        bad.raw=L"![mal](<"+png+L">)";VERIFY(portable::Copy{}.build(bad)==R::Missing);
        bad.raw=L"![mal][referencia]";VERIFY(portable::Copy{}.build(bad)==R::Unsupported);
        bad.raw=L"texto sin foto";VERIFY(portable::Copy{}.build(bad)==R::Empty);
        bad.pictures=draft.pictures;
        bad.raw=L"![Ave [2]]("+link+L")";VERIFY(portable::Copy{}.build(bad)==R::Ok);
        bad.raw+=L"\n~~~\ntexto";VERIFY(portable::Copy{}.build(bad)==R::Unsupported);
        bad.raw=L"| ![Ave]("+link+L") |";VERIFY(portable::Copy{}.build(bad)==R::Unsupported);
        VERIFY(!portable::unpack("!!!!",onDisk) && !portable::unpack("A===",onDisk) && !portable::unpack("abc",onDisk));
        // A real bitmap whose Base64 alone would force a large document into Source.
        BITMAPFILEHEADER fh{};BITMAPINFOHEADER bi{};
        bi.biSize=sizeof bi;bi.biWidth=768;bi.biHeight=512;bi.biPlanes=1;bi.biBitCount=24;bi.biCompression=BI_RGB;
        fh.bfType=0x4d42;fh.bfOffBits=sizeof fh+sizeof bi;fh.bfSize=fh.bfOffBits+768*512*3;
        std::string bitmap(fh.bfSize,'Q');
        memcpy(bitmap.data(),&fh,sizeof fh);memcpy(bitmap.data()+sizeof fh,&bi,sizeof bi);
        Document large;auto second=images::newName();
        large.pictures={{link,std::make_shared<std::string>(bitmap),{}},{second,std::make_shared<std::string>(bytes),{}}};
        large.raw=L"Portátil\n![Grande]("+link+L")\n![Icono]("+second+L")";
        portable::Copy combined;
        VERIFY(combined.build(large)==R::Ok && combined.file.pictures.size()==2 && combined.file.disk.size()>visualLimit);
        VERIFY(combined.file.disk.find("image/bmp;base64,")!=std::string::npos);
        VERIFY(writeCopy(combined,only)==R::Write && CreateDirectoryW(folder.c_str(),nullptr));
        VERIFY(writeCopy(combined,only)==R::Ok && openFile(only));
        VERIFY(doc().mode==Visual && doc().raw.size()<140 && doc().pictures.size()==2 && imageCount(editor)==2);
        auto firstImage=[]()->Span{
            for(auto& f:projection.spans)if(f.style==Image && f.imageW)return f;
            return {};
        };
        auto pic=firstImage();
        printf("Image %d x %d, dpi %d, stored column %d vs now %d\n",pic.imageW,pic.imageH,dpi,projection.imageColumn,images::column(editor));
        VERIFY(pic.imageW==min(MulDiv(768,max(96,int(winScale::window(editor))),96),projection.imageColumn) && abs(pic.imageH*3-pic.imageW*2)<=2);
        VERIFY(pic.show.size()==1 && projection.text.find(L"Grande")==wstring::npos && projection.text.find(L"Icono")==wstring::npos);
        auto box=[](Span f){
            POINTL origin{};send(editor,EM_POSFROMCHAR,reinterpret_cast<WPARAM>(&origin),f.show.a);
            return RECT{origin.x,origin.y,origin.x+f.imageW,origin.y+f.imageH};
        };
        auto b=box(pic);
        POINT center{(b.left+b.right)/2,(b.top+b.bottom)/2};
        pictures::Hit info;
        printf("Foto bounds %ld,%ld %ldx%ld (column %d)\n",b.left,b.top,b.right-b.left,b.bottom-b.top,images::column(editor));
        VERIFY(pictures::hit(editor,center,info) && info.corner==-1);
        VERIFY(pictures::hit(editor,{b.right-4,center.y},info) && info.corner==-1);
        auto menu=pictures::sizes(50);
        VERIFY(GetMenuState(menu,51,MF_BYCOMMAND)&MF_CHECKED);DestroyMenu(menu);
        pictures::resize(pic,50);
        auto half=firstImage();
        // Percentages refer to the current column. The automatic image may
        // have needed a scrollbar that disappears once the image shrinks.
        printf("50%% image %d px, rendered column %d, current column %d\n",
               half.imageW,projection.imageColumn,images::column(editor));
        VERIFY(half.imageW>0 && abs(half.imageW*2-projection.imageColumn)<=1 &&
               projection.imageColumn==images::column(editor) && imagePercent(doc().raw,half)==50);
        VERIFY(doc().dirty && doc().raw.find(L"Grande|50%]")!=wstring::npos);
        auto resized=doc().raw;
        action(Undo);VERIFY(doc().raw==combined.file.raw && !doc().dirty && imageCount(editor)==2);
        action(Redo);VERIFY(doc().raw==resized && imageCount(editor)==2);
        for(int corner=0;corner<4;++corner){
            auto f=firstImage();b=box(f);
            auto middle=MAKELPARAM((b.left+b.right)/2,(b.top+b.bottom)/2);
            send(editor,WM_LBUTTONDOWN,MK_LBUTTON,middle);send(editor,WM_LBUTTONUP,0,middle);
            VERIFY(pictures::current(editor) && !pictures::drag.pane && doc().raw==resized);
            if(!corner && GetEnvironmentVariableW(L"QILLQAY_SPLIT_CAPTURE",nullptr,0))
                VERIFY(checkBackground(editor,L"esquinas.png"));
            auto p=pictures::vertex(b,corner);
            VERIFY(pictures::hit(editor,p,info) && info.corner==corner);
            auto from=MAKELPARAM(p.x,p.y);
            auto to=MAKELPARAM(p.x+(corner&1?1:-1)*f.imageW/2,p.y+(corner&2?1:-1)*f.imageH/2);
            for(int cancel=1;cancel>=0;--cancel){
                send(editor,WM_LBUTTONDOWN,MK_LBUTTON,from);
                VERIFY(GetCapture()==editor && pictures::drag.pane==editor);
                send(editor,WM_MOUSEMOVE,MK_LBUTTON,to);
                auto anchor=pictures::vertex(b,3-corner);
                auto fixed=pictures::vertex(pictures::drag.frame,3-corner);
                VERIFY(pictures::drag.percent==75 && doc().raw==resized && fixed.x==anchor.x && fixed.y==anchor.y);
                if(cancel){
                    VERIFY(shortcut(VK_ESCAPE,false,false,false) && !pictures::selected.pane && GetCapture()!=editor);
                    send(editor,WM_LBUTTONDOWN,MK_LBUTTON,middle);send(editor,WM_LBUTTONUP,0,middle);
                }else send(editor,WM_LBUTTONUP,0,to);
            }
            VERIFY(!pictures::drag.pane && pictures::current(editor) && doc().raw.find(L"Grande|75%]")!=wstring::npos);
            VERIFY(pictures::selected.span.imageW==firstImage().imageW);
            VERIFY(shortcut(VK_ESCAPE,false,false,false) && !pictures::current(editor));
            if(corner<3){action(Undo);VERIFY(doc().raw==resized);}
        }
        VERIFY(saveDoc(active) && files::read(only,onDisk));
        VERIFY(onDisk.substr(onDisk.rfind("\n\n[qillqay-"))==combined.file.disk.substr(combined.file.disk.rfind("\n\n[qillqay-")));
        action(Close);VERIFY(openFile(only) && imagePercent(doc().raw,firstImage())==75);
        mode(Split);
        VERIFY(firstImage().imageW<=images::column(editor) && imageCount(preview)==2);
        mode(Split);
        pictures::resize(firstImage(),0);
        VERIFY(doc().raw==combined.file.raw && imageCount(editor)==2);
        if(GetEnvironmentVariableW(L"QILLQAY_SPLIT_CAPTURE",nullptr,0))
            VERIFY(checkBackground(editor,L"foto-auto.png"));
        mode(Reader);VERIFY(imageCount(preview)==2 && *doc().pictures[0].bytes==bitmap && *doc().pictures[1].bytes==bytes);
        VERIFY(saveDoc(active) && files::read(only,onDisk) && onDisk==combined.file.disk);
        action(Close);VERIFY(DeleteFileW(only.c_str()) && RemoveDirectoryW(folder.c_str()));
        // Over 16 MiB of images. Keep a new edit made during an in-flight
        // save dirty, then save again before close and check the whole tail.
        VERIFY(CreateDirectoryW(folder.c_str(),nullptr));
        VERIFY(files::save(only,"",nullptr)==files::Ok && openFile(only));
        mode(Source);
        auto shared=std::make_shared<std::string>(bitmap);
        wstring album=L"Nota\n";
        for(int i=0;i<13;++i){
            auto id=portable::newId();
            doc().pictures.push_back({id,shared,{},"image/bmp"});
            album+=L"![Paisaje]["+id+L"]\n";
        }
        replaceRange({0,0},album);
        auto& panel=sourceTail::panels[0];
        VERIFY(panel.owner==&doc() && panel.bytes(doc()).size()>files::maxBytes);
        VERIFY(richText(panel.text).find(L"data:image/bmp;base64,")!=wstring::npos);
        VERIFY(richText(editor)==album && (GetWindowLongW(panel.text,GWL_STYLE)&ES_READONLY));
        VERIFY(panel.command(panel.next,&doc()) && panel.offset==sourceTail::chunk);
        auto part=panel.bytes(doc()).substr(panel.offset,sourceTail::chunk);
        VERIFY(richText(panel.text)==wstring(part.begin(),part.end()));
        VERIFY(panel.command(panel.back,&doc()) && !panel.offset);
        cfg.autosave=true;doc().changed=GetTickCount64()-3000;autosave();
        VERIFY(writer && writer->target==&doc());
        replaceRange({0,0},L"Después\n");
        collectSave(true);
        VERIFY(doc().dirty && !doc().blocked && doc().footer.size()>files::maxBytes && doc().disk.find("Nota")==0);
        const char* cache=doc().footer.data();
        doc().changed=GetTickCount64()-3000;autosave();
        VERIFY(writer && canClose(active) && !writer && !doc().dirty && doc().footer.data()==cache);
        VERIFY(files::matches(only,doc().disk,doc().footer));
        auto actual=doc().raw;
        action(Close);VERIFY(openFile(only) && doc().raw==actual && doc().pictures.size()==13);
        VERIFY(doc().mode==Visual && imageCount(editor)==13 && doc().raw.size()<1024);
        mode(Reader);VERIFY(imageCount(preview)==13);
        mode(Source);
        VERIFY(panel.owner==&doc() && panel.bytes(doc()).data()==doc().footer.data());
        // A change only in the footer must still be detected byte for byte.
        auto damagedTail=doc().footer;damagedTail[damagedTail.size()-8]='?';
        VERIFY(files::save(only,doc().disk,&doc().disk,damagedTail,doc().footer)==files::Ok);
        replaceRange({0,0},L"Otro texto\n");
        doc().changed=GetTickCount64()-3000;autosave();
        VERIFY(writer!=nullptr);collectSave(true);
        VERIFY(doc().blocked && doc().dirty && files::matches(only,doc().disk,damagedTail));
        doc().dirty=false;action(Close);
        VERIFY(DeleteFileW(only.c_str()) && RemoveDirectoryW(folder.c_str()));
        printf("Paneles, trece fotos, guardado en segundo plano y conflicto en Base64 OK.\n");
        auto big=std::make_shared<std::string>(images::maxPng,'Q');
        auto testId=portable::newId();
        Attachment extra{testId,big,{},"image/png"};
        auto markup=L"![Nueva]["+testId+L"]";
        VERIFY(portable::fits(combined.file,{0,0},markup,extra));
        combined.file.pictures[0].bytes=combined.file.pictures[1].bytes=big;
        VERIFY(portable::fits(combined.file,{0,0},markup,extra));
        for(int i=0;i<4;++i){
            auto id=portable::newId();
            combined.file.raw+=L"\n![Otra]["+id+L"]";
            combined.file.pictures.push_back({id,big,{},"image/png"});
        }
        VERIFY(!portable::fits(combined.file,{0,0},markup,extra));
        VERIFY(!portable::encode(combined.file,onDisk));
        big->push_back('x');VERIFY(!portable::append(onDisk,combined.file.pictures[0],"\n"));
        printf("Markdown portatil: imagenes independientes, BMP grande, lectura, edicion, limites y conflictos OK.\n");
    }
    return 0;
}
static int linkTests(int& tests){
    {
        using linkwindow::choose;
        using linkwindow::Windows;
        HWND a=win,b=surface(),third=GetDesktopWindow();
        const Windows one{{a,11,L"Old"}},many{{a,11,L"Old"},{b,11,L"Second"}};
        // The browser is already open. The launcher may be another process.
        VERIFY(linkwindow::receiver({},37)==37 && linkwindow::receiver(one,37)==11);
        VERIFY(linkwindow::receiver(many,37)==11);
        VERIFY(linkwindow::receiver({{a,11,L"One"},{b,12,L"Two"}},37)==0);
        auto section=wstring(L"file:///C:/Edit%20room/Review%20rehearsals.html#02");
        auto quoted=L"\""+section+L"\"";
        VERIFY(linkwindow::browserArgument(L"C:\\Apps\\Waterfox.exe",section,1)==L"-new-tab "+quoted);
        VERIFY(linkwindow::browserArgument(L"C:\\Apps\\Firefox.exe",section,2)==L"-new-window "+quoted);
        VERIFY(linkwindow::browserArgument(L"C:\\Apps\\Other.exe",section,1)==quoted);
        VERIFY(linkwindow::browserArgument(L"waterfox.exe",L"https://example.org",1).empty());
        VERIFY(linkwindow::browserArgument(L"waterfox.exe",L"C:\\notes.pdf",1).empty());
        VERIFY(!choose(one,{},0,true));
        VERIFY(!choose(one,one,0,false) && choose(one,one,0,true)==a);
        VERIFY(!choose(many,many,11,true));
        Windows sameTitle{{a,11,L"Rehearsal"}};
        VERIFY(choose(sameTitle,sameTitle,37,true)==a);
        VERIFY(linkwindow::browserUrl(section) && !linkwindow::browserUrl(L"C:\\notes.pdf"));
        Windows changed=many;
        changed.back().title=L"Rehearsal";
        VERIFY(choose(many,changed,11,false)==b);
        changed.front().title=L"Other";
        VERIFY(!choose(many,changed,0,true));
        changed.push_back({third,12,L"New"});
        VERIFY(choose(many,changed,12,false)==third);
        VERIFY(choose(one,many,0,false)==b);
        auto token=linkwindow::sequence.load();
        linkwindow::cancel();
        VERIFY(linkwindow::sequence.load()!=token);
    }
    auto root=files::full(L"ctrl-clic-"+to_wstring(GetCurrentProcessId()));
    auto source=root+L"\\origen.md",readme=root+L"\\LEEME.txt",second=root+L"\\Notas ñ.md";
    auto page=root+L"\\Local page.html",shortPage=root+L"\\Local alias.HTM";
    auto mark=wstring(L"[vinculo](https://example.org/watch?v=a(b)&id=42)\n\n[guía local](LEEME.txt) · [Calculator](Local%20page.html#cup)\n\n[Notas](Notas%20%C3%B1.md#otra-nota)\n\n[Volver](#ideas-al-margen)\n\n## Ideas al margen\n\n[Player](./Local%20page.html) [Alternate](<./Local alias.HTM>)\n");
    std::string data;
    VERIFY(files::encode(mark,data,{}) && CreateDirectoryW(root.c_str(),nullptr));
    VERIFY(files::save(source,data,nullptr)==files::Ok && files::save(readme,"Guia",nullptr)==files::Ok &&
           files::save(second,"# Otra nota\nContenido",nullptr)==files::Ok);
    VERIFY(files::save(page,"<title>Sample</title>",nullptr)==files::Ok && files::save(shortPage,"",nullptr)==files::Ok);
    VERIFY(links::type(page)==links::Type::External && links::type(shortPage)==links::Type::External);
    VERIFY(links::html(page) && links::html(shortPage) && !links::html(page+L".exe"));
    VERIFY(links::pageUrl(L"C:\\Día #1\\50%.html",L"?flavor=caf%C3%A9&n=2#taza fría")==
           L"file:///C:/D%C3%ADa%20%231/50%25.html?flavor=caf%C3%A9&n=2#taza%20fr%C3%ADa");
    VERIFY(links::pageUrl(L"C:\\index.htm",L"#one\" two\\")==
           L"file:///C:/index.htm#one%22%20two%5C");
    VERIFY(openFile(source));
    // Encode the machine-specific folder (it can have Unicode and spaces).
    auto localUrl=links::pageUrl(root,L"");
    links::follow(L"Local%20alias.HTM?mode=check&v=2#part%201");
    VERIFY(links::requested==localUrl+L"/Local%20alias.HTM?mode=check&v=2#part%201");
    links::follow(localUrl+L"/Local%20page.html#section");
    VERIFY(links::requested==localUrl+L"/Local%20page.html#section");
    VERIFY(links::type(page+L".exe")==links::Type::Unsupported && links::type(page+L".lnk")==links::Type::Unsupported);
    VERIFY(links::resolve(L"Notas%20%C3%B1.md",source)==second && links::resolve(L"LEEME.txt",L"").empty());
    VERIFY(links::resolve(L"file:///"+second,source)==second && links::resolve(L"file://host/a.pdf",source).empty());
    VERIFY(links::resolve(L"\\\\host\\share\\a.md",source).empty() && links::resolve(L"tel:123",source).empty());
    VERIFY(links::resolve(L"%00a.txt",source).empty() && links::resolve(L"abc.txt:run.exe",source).empty());
    VERIFY(links::destination(L"<Notas ñ.md> \"titulo\"")==L"Notas ñ.md" && links::destination(L"LEEME.txt \"Guía\"")==L"LEEME.txt");
    VERIFY(links::web(L"HTTP://example.org") && !links::web(L"javascript:alert(1)") && !links::web(L"https:///"));
    for(auto s:{L"a.exe",L"a.cmd",L"a.ps1",L"a.lnk",L"a.url",L"a.txt.bat",L"a.hta"})VERIFY(links::type(s)==links::Type::Unsupported);
    VERIFY(links::type(L"a.PdF")==links::Type::External && links::type(L"a.MD")==links::Type::Text);
    Document code;code.raw=L"~~~\n[test](bad.md)\n~~~\n`[code](bad.md)`\n";
    Projection formatted;formatted.parse(code.raw);
    for(auto mode:{Visual,Source,Reader})for(auto label:{L"test",L"code"})
        VERIFY(links::locate(code,mode,formatted,int((mode==Source?code.raw:formatted.text).find(label)),true).empty());
    auto where=[](HWND w,View label){
        auto text=richText(w);auto i=text.find(label);
        if(i==wstring::npos)return LPARAM(0);
        POINTL a{};send(w,EM_POSFROMCHAR,reinterpret_cast<WPARAM>(&a),LPARAM(i+1));
        return MAKELPARAM(a.x+1,a.y+6);
    };
    auto click=[&](HWND w,View label){
        auto p=where(w,label);
        send(w,WM_LBUTTONDOWN,MK_CONTROL|MK_LBUTTON,p);
        send(w,WM_LBUTTONUP,MK_CONTROL,p);
    };
    for(auto view:{Visual,Source,Reader}){
        mode(view);
        auto h=surface();
        auto p=where(h,L"vinculo");
        VERIFY(p && !links::hit(h,{GET_X_LPARAM(p),GET_Y_LPARAM(p)},true).empty());
        auto n=links::calls;
        send(h,WM_LBUTTONDOWN,MK_CONTROL|MK_LBUTTON,p);
        send(h,WM_LBUTTONUP,MK_CONTROL,MAKELPARAM(3,3));
        VERIFY(links::calls==n && GetCapture()!=h);
        click(h,L"vinculo");
        VERIFY(links::calls==n+1 && links::requested==L"https://example.org/watch?v=a(b)&id=42" && doc().raw==mark && !doc().dirty);
        send(h,WM_LBUTTONDOWN,MK_LBUTTON,p);send(h,WM_LBUTTONUP,0,p);
        VERIFY(links::calls==n+1 && doc().path==source);
        click(h,L"Player");VERIFY(links::calls==n+2 && links::requested==page && doc().path==source);
        click(h,L"Alternate");VERIFY(links::calls==n+3 && links::requested==shortPage && !doc().dirty);
        click(h,L"Calculator");
        VERIFY(links::calls==n+4 && links::requested==localUrl+L"/Local%20page.html#cup" && !doc().dirty);
        click(h,L"guía local");
        VERIFY(doc().path==readme && doc().raw==L"Guia");
        action(Close);VERIFY(doc().path==source);
    }
    mode(Visual);click(editor,L"Notas");
    VERIFY(doc().path==second && doc().sel.a==0);action(Close);
    click(editor,L"Volver");VERIFY(doc().sel.a>=int(mark.find(L"## Ideas")));
    // The anchor brought the last heading to the top. Make the first
    // paragraph visible again before sending real client coordinates.
    POINT origin{};
    ptr(editor,EM_SETSCROLLPOS,0,&origin);
    mode(Split);
    for(HWND w:{editor,preview}){
        ptr(w,EM_SETSCROLLPOS,0,&origin);
        auto p=where(w,L"vinculo");
        VERIFY(!links::hit(w,{GET_X_LPARAM(p),GET_Y_LPARAM(p)},true).empty());
    }
    auto n=links::calls;
    click(preview,L"vinculo");VERIFY(sidePane.right && links::calls==n+1);
    click(editor,L"vinculo");VERIFY(!sidePane.right && links::calls==n+2);
    mode(Split);VERIFY(!doc().dirty && doc().raw==mark);
    action(Close);VERIFY(docs.size()==1 && doc().raw.empty());
    VERIFY(DeleteFileW(page.c_str()) && DeleteFileW(shortPage.c_str()));
    VERIFY(DeleteFileW(readme.c_str()) && DeleteFileW(second.c_str()) && DeleteFileW(source.c_str()) && RemoveDirectoryW(root.c_str()));
    printf("Ctrl+clic: Visual, Fuente, Lectura, paneles, URL, anclas y archivos locales OK.\n");
    return 0;
}
static int testTabMove(int& tests){
    // Round trip the in-memory handoff, including data needed to save/undo
    // a pasted image and the original bytes used for conflict detection.
    Document src;
    src.path=L"C:\\Notas\\día.md";src.raw=L"Hola 🌿\n";
    src.dirty=true;src.blocked=true;src.mode=Source;src.sel={1,4};src.scroll={0,1234};
    src.disk="Hola";src.footer="\n\n[example]: data:";
    src.format.newline=L"\r\n";src.format.bom=true;src.format.endings={1,0,2};
    auto bytes=std::make_shared<std::string>("p\0ng",4);
    src.pictures.push_back({L"uno",bytes,L"imagenes","image/png"});
    src.pictures.push_back({L"dos",{},L"local",""});
    src.savedImages.push_back(L"uno");
    src.history.push({4,L"",L" 🌿\n",{4,4},{8,8}},false);
    src.history.push({8,L"",L"!",{8,8},{9,9}},false);
    src.raw+=L"!";Range cursor{};
    VERIFY(src.history.step(src.raw,cursor,false));
    POINT pt{-1080,53};tabmove::Archive count;count.document(src,pt);
    vector<unsigned char> data(count.pos);
    tabmove::Archive out{data.data(),data.size()};out.document(src,pt);
    POINT drop{};Document copy;
    tabmove::Archive in{data.data(),data.size(),0,true};in.document(copy,drop);
    VERIFY(in.pos==count.pos && out.pos==count.pos && pt.x==drop.x && pt.y==drop.y);
    VERIFY(src.path==copy.path && copy.dirty && copy.blocked && copy.mode==Source && copy.sel.a==1 && copy.sel.b==4 && copy.scroll.y==1234);
    VERIFY(src.raw==copy.raw && src.disk==copy.disk && src.footer==copy.footer && src.savedImages==copy.savedImages);
    VERIFY(copy.format.bom && copy.format.newline==src.format.newline && copy.format.endings==src.format.endings);
    VERIFY(copy.pictures.size()==2 && copy.pictures[0].bytes && *copy.pictures[0].bytes==*bytes && !copy.pictures[1].bytes && copy.pictures[1].folder==L"local");
    VERIFY(copy.history.step(copy.raw,cursor,true) && copy.raw==src.raw+L"!");
    VERIFY(copy.history.step(copy.raw,cursor,false) && copy.history.step(copy.raw,cursor,false) && copy.raw==L"Hola");
    bool rejected=false;
    try{Document bad;tabmove::Archive shortRead{data.data(),data.size()-1,0,true};shortRead.document(bad,pt);}
    catch(const tabmove::BadPayload&){rejected=true;}
    VERIFY(rejected && !tabmove::challenge(reinterpret_cast<WPARAM>(win),123));
    VERIFY(docs.size()==1 && !sidePane.open() && doc().raw.empty());
    auto one=&doc();action(New);auto two=&doc();action(New);auto three=&doc();
    tabmove::localDrop(0,false,{false,3,0});
    VERIFY(active==2 && &doc()==one && docs[0].get()==two && docs[1].get()==three);
    tabmove::localDrop(1,false,{false,0,0});
    VERIFY(active==0 && &doc()==three && docs[1].get()==two && docs[2].get()==one);
    mode(Split);
    tabmove::localDrop(1,false,{true,0,0});
    VERIFY(sidePane.open() && sidePane.right && &doc()==two && groups[1].find(1)==0 && groups[0].find(1)<0);
    tabmove::localDrop(1,true,{true,2,0});
    VERIFY(groups[1].find(1)==1 && groups[0].find(2)>=0);
    tabmove::localDrop(1,true,{false,0,0});
    VERIFY(!sidePane.right && groups[0].find(1)==0 && groups[1].find(1)<0);
    mode(Split);mode(Visual);replaceRange({0,0},L"Unsaved");
    auto saved=doc().raw;auto before=docs.size();
    VERIFY(!tabmove::transfer(active,false,win,{}) && docs.size()==before && doc().raw==saved && doc().dirty);
    action(Undo);VERIFY(doc().raw.empty() && !doc().dirty);
    action(Close);action(Close);action(Close);
    VERIFY(docs.size()==1 && !sidePane.open() && !doc().dirty && doc().raw.empty());
    printf("Tab move: reorder, split, rollback, attachments and history OK.\n");
    return 0;
}
static int testOpenFromWindows(int& tests){
    auto base=files::full(L"apertura-"+to_wstring(GetCurrentProcessId()));
    auto a=base+L" día.MD",b=base+L" B.markdown";
    VERIFY(shellopen::validPath(a) && shellopen::validPath(b));
    VERIFY(!shellopen::validPath(L"relativo.md") && !shellopen::validPath(a+L".exe"));
    VERIFY(GetFileAttributesW(a.c_str())==INVALID_FILE_ATTRIBUTES && GetFileAttributesW(b.c_str())==INVALID_FILE_ATTRIBUTES);
    VERIFY(files::save(a,"first",nullptr)==files::Ok && files::save(b,"second",nullptr)==files::Ok);
    bool automatic=cfg.autosave;cfg.autosave=false;
    HWND from=CreateWindowExW(0,L"STATIC",L"",0,0,0,0,0,HWND_MESSAGE,nullptr,instance,nullptr);
    VERIFY(from && SetPropW(from,shellopen::destination,win));
    COPYDATASTRUCT data{shellopen::selectOnly,DWORD((a.size()+1)*sizeof(wchar_t)),a.data()};
    auto request=[&](){return SendMessageW(win,WM_COPYDATA,reinterpret_cast<WPARAM>(from),reinterpret_cast<LPARAM>(&data));};
    VERIFY(!request());
    data.dwData=shellopen::selectOrAdd;
    --data.cbData;VERIFY(!request());++data.cbData;
    VERIFY(request() && request() && shellopen::pendingFiles.size()==1);
    shellopen::process();
    VERIFY(docs.size()==1 && doc().path==a && doc().raw==L"first");
    mode(Source);replaceRange({5,5},L" edited");
    auto first=&doc();
    mode(Split);action(PaneNext);
    VERIFY(sidePane.open() && sidePane.right);
    shellopen::showPath(b);
    VERIFY(docs.size()==2 && doc().path==b && sidePane.right && sidePane.index==0 && groups[0].find(1)<0);
    action(PaneNext);VERIFY(!sidePane.right && &doc()==first && doc().dirty && doc().raw==L"first edited");
    shellopen::showPath(b);
    VERIFY(sidePane.right && doc().path==b && groups[0].find(1)<0 && docs.size()==2);
    data.dwData=shellopen::selectOnly;VERIFY(request());shellopen::process();
    VERIFY(&doc()==first && doc().dirty && doc().raw==L"first edited" && docs.size()==2);
    mode(Split);mode(Source);action(Undo);
    VERIFY(!doc().dirty && doc().raw==L"first");
    action(Close);action(Close);VERIFY(docs.size()==1 && doc().path.empty());
    RemovePropW(from,shellopen::destination);DestroyWindow(from);
    VERIFY(DeleteFileW(a.c_str()) && DeleteFileW(b.c_str()));
    cfg.autosave=automatic;
    printf("Open from Windows: queue, paths, focus, panes, unsaved edits and undo OK.\n");
    return 0;
}
// Let the test window use the requested dimensions even on a small virtual
// display. The normal tracking limit depends on the monitor's work area.
static LRESULT CALLBACK tableTestSize(HWND h,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR){
    auto result=DefSubclassProc(h,msg,wp,lp);
    if(msg==WM_GETMINMAXINFO){
        auto& limits=reinterpret_cast<MINMAXINFO*>(lp)->ptMaxTrackSize;
        limits.x=max<LONG>(limits.x,px(1920));limits.y=max<LONG>(limits.y,px(920));
    }
    return result;
}
static int tableViews(int& tests){
    VERIFY(SetWindowSubclass(win,tableTestSize,1,0));
    Config saved=cfg;int lang=uiLanguage;
    RECT bounds{};GetWindowRect(win,&bounds);
    auto resize=[](int width,int height){
        SetWindowPos(win,nullptr,0,0,width,height,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
        send(win,WM_TIMER,imageTimer);
    };
    auto path=files::full(L"perfil-tablas-"+to_wstring(GetCurrentProcessId())+L".ini");
    VERIFY(GetFileAttributesW(path.c_str())==INVALID_FILE_ATTRIBUTES);
    cfg.read(path);cfg.autosave=false;
    VERIFY(!cfg.slideTables);
    resize(px(1080),px(920));
    mode(Visual);
    const wstring table=L"| Script | Version | A header which needs a second line |\n"
                        L"| --- | :---: | ---: |\n"
                        L"| [01 · A test script](#01--a-test-script) | Perú | An entire question about the final rehearsal should fit in this cell. |\n"
                        L"| A second script | B | LastCellWithAVeryLongUnbrokenWordIncludingAnAccentedLetterÁAndTheEnd |";
    wstring example=table+L"\n\n## 01 · A test script\n\n"+table;
    replaceRange({0,0},example,0,0);
    auto current=[](HWND w)->tablas::Sheet&{return tablas::layoutFor(w).sheets.front();};
    auto fit=[](HWND w){
        int ok=0;
        tablas::visibleSheets(w,[&](tablas::OnScreen& t){
            if(t.sheet.extent()!=tablas::widthFor(w) || t.track().bottom)return false;
            for(size_t j=t.first;j<t.end;++j){
                if(t.rowY(j+1)-t.rowY(j)<t.sheet.heights[j-t.first]-1)return false;
            }
            ++ok;return true;
        });
        return ok>0;
    };
    auto w=surface();
    VERIFY(tablas::layoutFor(w).sheets.size()==2 && fit(w));
    // Compare pixels' row coordinates at the first paint with the final
    // RichEdit positions. A resize timer or second paint would hide stale
    // rectangles. Exercise both a new width and a wide-to-wide resize.
    bool previouslyVisible=IsWindowVisible(win)!=FALSE;
    if(!previouslyVisible)
        SetWindowPos(win,nullptr,-30000,-30000,0,0,SWP_NOZORDER|SWP_NOACTIVATE|SWP_NOSIZE|SWP_SHOWWINDOW);
    auto firstFrame=[&](int width){
        auto control=surface();
        // Finish the previous mode's pending paint before watching the resize.
        // UpdateWindow can otherwise service that older frame synchronously
        // during SetWindowPos on a non-composited Windows Server desktop.
        UpdateWindow(control);
        auto prior=selection(control);
        tablas::watchedPane=control;
        tablas::paintedRows.clear();
        SetWindowPos(win,nullptr,0,0,px(width),px(920),SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
        UpdateWindow(control);
        tablas::watchedPane=nullptr;
        auto after=selection(control);
        RECT frame{};GetWindowRect(win,&frame);
        if(frame.right-frame.left!=px(width) || frame.bottom-frame.top!=px(920) ||
           tablas::resized(control) || prior.a!=after.a || prior.b!=after.b ||
           doc().raw!=example || !fit(control)){
            printf("Grid layout failed: requested %dx%d, actual %ldx%ld, pending %d, selection %d:%d -> %d:%d\n",
                   px(width),px(920),frame.right-frame.left,frame.bottom-frame.top,int(tablas::resized(control)),
                   int(prior.a),int(prior.b),int(after.a),int(after.b));
            return false;
        }
        vector<int> actual;
        tablas::visibleSheets(control,[&](tablas::OnScreen& t){
            for(size_t j=t.first;j<=t.end;++j)actual.push_back(t.rowY(j));
            return true;
        });
        if(!actual.empty() && actual==tablas::paintedRows)return true;
        printf("Grid first paint at %d, layout:",width);
        for(int y:actual)printf(" %d",y);
        printf(", painted:");
        for(int y:tablas::paintedRows)printf(" %d",y);
        printf("\n");
        return false;
    };
    for(int width:{1920,685,1040,1600,720,1080})VERIFY(firstFrame(width));
    mode(Reader);
    for(int width:{665,1920,1080})VERIFY(firstFrame(width));
    mode(Visual);
    if(!previouslyVisible){
        ShowWindow(win,SW_HIDE);
        SetWindowPos(win,nullptr,bounds.left,bounds.top,0,0,SWP_NOZORDER|SWP_NOACTIVATE|SWP_NOSIZE);
    }
    w=surface();
    int tall=current(w).heights.back();
    resize(px(675),px(920));
    VERIFY(fit(w) && current(w).heights.back()>tall);
    action(SlideTables);Config reloaded;reloaded.read(path);VERIFY(reloaded.slideTables);
    auto prefs=preferencesMenu();
    VERIFY((GetMenuState(prefs,SlideTables,MF_BYCOMMAND)&MF_CHECKED) && !(GetMenuState(prefs,WrapTables,MF_BYCOMMAND)&MF_CHECKED));
    DestroyMenu(prefs);
    VERIFY(current(w).heights.back()<tall && current(w).limit(tablas::widthFor(w))>0);
    RECT grip{},bar{};POINT link{};int bottom=0;
    tablas::visibleSheets(w,[&](tablas::OnScreen& t){
        grip=t.thumb();bar=t.track();
        link={t.area.left+px(18),t.rowY(t.first+2)+px(16)};bottom=t.rowY(t.end-1)+px(12);return false;
    });
    VERIFY(grip.right>grip.left && bar.bottom>bar.top);
    int y=(grip.top+grip.bottom)/2;
    send(w,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM((grip.left+grip.right)/2,y));
    send(w,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(bar.right-1,y));
    send(w,WM_LBUTTONUP,0,MAKELPARAM(bar.right-1,y));
    VERIFY(!tablas::slider.pane && current(w).offset==current(w).limit(tablas::widthFor(w)));
    VERIFY(tablas::layoutFor(w).sheets.back().offset==0);
    int index=tablas::cellAt(w,{bar.right-px(12),bottom},-1);VERIFY(index>=0);
    auto hit=tablas::locate(doc().raw,projection.caret(index));
    VERIFY(hit.found && hit.row==2 && hit.col==2);
    auto wheel=[](HWND pane,POINT pt,int delta){
        ClientToScreen(pane,&pt);
        send(surface(),WM_MOUSEWHEEL,MAKEWPARAM(MK_SHIFT,delta),MAKELPARAM(pt.x,pt.y));
    };
    wheel(w,link,20*WHEEL_DELTA);VERIFY(current(w).offset==0);
    POINT screen=link;ClientToScreen(w,&screen);
    send(w,WM_MOUSEHWHEEL,MAKEWPARAM(0,WHEEL_DELTA),MAKELPARAM(screen.x,screen.y));
    VERIFY(current(w).offset>0);wheel(w,link,WHEEL_DELTA);
    VERIFY(current(w).offset==0);
    auto anchor=links::hit(w,link,true);
    VERIFY(doc().raw.substr(anchor.a,anchor.size())==L"#01--a-test-script");
    send(w,WM_LBUTTONDOWN,MK_CONTROL|MK_LBUTTON,MAKELPARAM(link.x,link.y));
    send(w,WM_LBUTTONUP,MK_CONTROL,MAKELPARAM(link.x,link.y));
    VERIFY(lineStart(doc().raw,doc().sel.a)==int(example.find(L"## 01")));
    selectRange(w,{0,0});send(w,EM_SCROLLCARET);
    mode(Split);auto peer=sidePane.window();
    VERIFY(sidePane.open() && sidePane.mode==Reader && tablas::layoutFor(peer).sheets.size()==2);
    auto area=tablas::areaFor(peer);POINT point{area.left+px(12),area.top+px(12)};
    POINT before{},after{};ptr(peer,EM_GETSCROLLPOS,0,&before);
    wheel(peer,point,-WHEEL_DELTA);ptr(peer,EM_GETSCROLLPOS,0,&after);
    VERIFY(current(peer).offset>0 && current(surface()).offset==0 && before.y==after.y);
    action(WrapTables);
    VERIFY(fit(peer) && fit(surface()) && !current(peer).offset);
    reloaded.read(path);VERIFY(!reloaded.slideTables);
    mode(Split);mode(Reader);VERIFY(fit(surface()));
    mode(Source);VERIFY(richText(surface())==example && doc().raw==example);
    mode(Visual);action(Undo);VERIFY(doc().raw.empty());
    // Inline styling must not alter the editable Markdown or a link's raw target.
    const wstring rich=L"**Café** *cup* ~~old~~ ==new== \x60**raw**\x60 \\* [**Price**](a(b).md)";
    tablas::CellText styled(rich);
    VERIFY(styled.text()==L"Café cup old new **raw** * Price" && styled.links.size()==1);
    auto url=styled.links[0].target;
    VERIFY(rich.substr(url.a,url.size())==L"a(b).md" && styled.runs.front().flags==formato::Heavy);
    VERIFY(styled.runs.back().flags==formato::Heavy && styled.runs.back().target.a==url.a);
    for(auto flag:{formato::Slanted,formato::Crossed,formato::MonoFont,formato::Highlighted})
        VERIFY(std::any_of(styled.runs.begin(),styled.runs.end(),[&](const auto& run){return (run.flags&flag)!=0;}));
    VERIFY(tablas::CellText(L"***Both***").runs.front().flags==(formato::Heavy|formato::Slanted));
    VERIFY(tablas::CellText(L"Cost * 5 and **unfinished").text()==L"Cost * 5 and **unfinished");
    VERIFY(tablas::CellText(L"**S/9.90**").text()==L"S/9.90");
    VERIFY(tablas::CellText(L"one\\|two").text()==L"one|two");
    const wstring grid=L"| Name | Price |\n| --- | ---: |\n| **Café cup** | **S/9.90** |";
    const wstring headings=L"# First\n\n"+grid+L"\n\n## Second\n\n"+grid+L"\n\nPlain text.";
    Projection printed;printed.parse(headings);
    int tables=0;
    tablas::blocks(printed,[&](size_t first,size_t end,size_t){
        if(end-first==3 && printed.spans[first+1].target.a)++tables;
        return true;
    });
    VERIFY(tables==2);
    VERIFY(pdf::uri(L"javascript:alert(1)",L"",L"").empty());
    VERIFY(pdf::uri(L"https://example.org/path?q=a&b=b",L"",L"")=="https://example.org/path?q=a&b=b");
    resize(px(1080),px(920));action(WrapTables);
    replaceRange({0,0},headings,0,0);
    auto testPane=surface();
    bool wasVisible=IsWindowVisible(win)!=FALSE;
    auto originalStyle=GetWindowLongPtrW(win,GWL_EXSTYLE);
    if(!wasVisible){
        // A layered window keeps a readable backing surface off screen.
        SetWindowLongPtrW(win,GWL_EXSTYLE,originalStyle|WS_EX_LAYERED|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_TRANSPARENT);
        VERIFY(SetLayeredWindowAttributes(win,0,0,LWA_ALPHA));
        SetWindowPos(win,nullptr,-30000,-30000,0,0,SWP_NOZORDER|SWP_NOACTIVATE|SWP_NOSIZE|SWP_SHOWWINDOW);
    }
    UpdateWindow(win);
    // Establish a painted frame even for the off-screen validation window.
    RedrawWindow(testPane,nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW);
    VERIFY(!tablas::layoutFor(testPane).layoutPending);
    auto rows=[&](){
        vector<int> pos;
        tablas::visibleSheets(testPane,[&](tablas::OnScreen& t){
            pos.push_back(t.top);pos.push_back(t.bottom);return true;
        });
        return pos;
    };
    auto initial=rows();
    VERIFY(initial.size()==4);
    for(int i=0;i<12;++i){
        int raw=i%2?2:int(headings.find(L"Second"));
        int pos=projection.visible(raw);
        selectRange(testPane,{pos,pos});ValidateRect(testPane,nullptr);
        auto kept=tablas::gridsKept;
        syncLive();
        VERIFY(doc().raw==headings && rows()==initial && tablas::gridsKept==kept+2);
        VERIFY(projection.live.a==lineStart(headings,raw));
    }
    auto areaNow=tablas::areaFor(testPane);
    RECT dirtyGrid{areaNow.left,initial[0],areaNow.right,initial[1]};
    ValidateRect(testPane,nullptr);InvalidateRect(testPane,&dirtyGrid,FALSE);
    VERIFY(tablas::cleanGrids(testPane).size()==1);
    auto countBefore=tablas::gridsPainted;
    UpdateWindow(testPane);
    VERIFY(tablas::gridsPainted==countBefore+1);
    SetFocus(testPane);
    auto clickGrid=[&](POINT pt){
        auto loc=MAKELPARAM(pt.x,pt.y);
        send(testPane,WM_LBUTTONDOWN,MK_LBUTTON,loc);send(testPane,WM_LBUTTONUP,0,loc);
        remember();
    };
    auto r=tablas::areaFor(testPane);
    POINT blank{(r.left+r.right)/2+px(15),initial[1]-px(16)};
    auto price=int(headings.find(L"S/9.90"));
    auto firstPrice=tablas::cellHit(testPane,blank);
    VERIFY(firstPrice.index==projection.visible(price) && firstPrice.caret.x>r.right-px(120));
    clickGrid(blank);
    VERIFY(doc().sel.a==price && doc().sel.empty());
    clickGrid({0,blank.y});
    VERIFY(doc().sel.a==price && doc().sel.empty());
    if(GetFocus()==testPane){
        POINT pos{};VERIFY(GetCaretPos(&pos) && pos.x==firstPrice.caret.x && pos.y==firstPrice.caret.y);
        if(!wasVisible){
            // Read the existing surface, not WM_PRINTCLIENT (a fresh paint
            // would mask a leftover caret or a partial native selection).
            RedrawWindow(testPane,nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW);
            auto sample=[&](int y){
                auto dc=GetDC(testPane);auto color=GetPixel(dc,pos.x,pos.y+y);ReleaseDC(testPane,dc);
                return color;
            };
            VERIFY(HideCaret(testPane));
            auto clean=sample(2);
            VERIFY(ShowCaret(testPane));
            VERIFY(clean!=CLR_INVALID && sample(2)!=clean);
            for(int step=0;step<2;++step){
                RECT stripe{pos.x-2,pos.y+(step?5:-2),pos.x+4,pos.y+(step?10:px(32))};
                RedrawWindow(testPane,&stripe,nullptr,RDW_INVALIDATE|RDW_UPDATENOW);
                clickGrid({r.left+px(20),blank.y});
                VERIFY(doc().sel.a<price && sample(2)==clean);
                clickGrid(blank);VERIFY(doc().sel.a==price);
            }
            printf("Table caret erased after full and partial stripe updates OK\n");
        }
    }
    clickGrid({r.right-2,blank.y});
    VERIFY(doc().sel.a==price+6);
    send(testPane,WM_KEYDOWN,VK_RIGHT,1);remember();
    VERIFY(doc().sel.a==int(headings.find(L"\n\n##"))+1);
    clickGrid(blank);
    send(testPane,WM_KEYDOWN,VK_UP,1);remember();
    VERIFY(doc().sel.a==int(headings.find(L"Price")));
    send(testPane,WM_KEYDOWN,VK_DOWN,1);remember();
    VERIFY(doc().sel.a==price);
    send(testPane,WM_KEYDOWN,VK_LEFT,1);remember();
    VERIFY(doc().sel.a==int(headings.find(L"Café cup"))+8);
    send(testPane,WM_KEYDOWN,VK_RIGHT,1);remember();
    VERIFY(doc().sel.a==price);
    send(testPane,WM_KEYDOWN,VK_BACK,1);send(testPane,WM_CHAR,VK_BACK,1);
    VERIFY(doc().raw==headings);
    send(testPane,WM_CHAR,'7',1);finishTyping();
    auto changed=headings;changed.insert(price,1,'7');
    VERIFY(doc().raw==changed);
    action(Undo);VERIFY(doc().raw==headings);
    printf("Table caret at aligned text, key navigation and cell typing OK\n");
    // Shift selection and double-click operate on visible cell text.
    int cafe=int(headings.find(L"Café cup"));
    POINT word{r.left+px(20),blank.y};
    auto mouse=[&](UINT msg,POINT pt){
        send(testPane,msg,msg==WM_LBUTTONUP?0:MK_LBUTTON,MAKELPARAM(pt.x,pt.y));
    };
    clickGrid(word);mouse(WM_LBUTTONDBLCLK,word);mouse(WM_LBUTTONUP,word);
    auto chosen=[&](){return projection.map(selection(testPane));};
    VERIFY(chosen().a==cafe && chosen().b==cafe+4);
    VERIFY(tablas::extendCell(testPane,VK_RIGHT,true) && chosen().b==cafe+5);
    VERIFY(tablas::extendCell(testPane,VK_END,false) && chosen().b==cafe+8);
    VERIFY(tablas::extendCell(testPane,VK_LEFT,true) && chosen().b==cafe+5);
    clickGrid(word);action(SelectAll);
    VERIFY(chosen().a==cafe && chosen().b==cafe+8);
    action(SelectAll);VERIFY(chosen().a==0 && chosen().b==length(headings));
    const wstring wrapped=L"| A | B | C |\n| --- | --- | --- |\n| Left | Start **bold** and wrap over the next few lines. "
        L"Use a [link](https://example.org/) and keep the final words. End | Right |";
    replaceRange({0,length(headings)},wrapped,0,0);
    RedrawWindow(testPane,nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW);
    auto wrappedPoint=[&](int raw){
        POINT p{-1,-1};
        tablas::visibleSheets(testPane,[&](tablas::OnScreen& t){
            auto hit=tablas::locateCell(t,t.first+2,1,{},raw);
            p={hit.caret.x,hit.caret.y+2};return false;
        });
        return p;
    };
    int start=int(wrapped.find(L"bold")),end=int(wrapped.find(L" End"));
    auto a=wrappedPoint(start),b=wrappedPoint(end);
    VERIFY(a.x>0 && b.x>0 && a.y<b.y);
    clickGrid(a);send(testPane,WM_KEYDOWN,VK_DOWN,1);
    VERIFY(chosen().a>start && chosen().a<=end);
    VERIFY(tablas::extendCell(testPane,VK_UP,false));
    VERIFY(chosen().a<chosen().b && chosen().a>=int(wrapped.find(L"Start")));
    mouse(WM_LBUTTONDOWN,b);mouse(WM_LBUTTONUP,POINT{0,a.y});
    VERIFY(GetCapture()!=testPane && !tablas::dragPane && chosen().b==end && chosen().a<start);
    mouse(WM_LBUTTONDOWN,a);mouse(WM_MOUSEMOVE,b);UpdateWindow(testPane);
    VERIFY(chosen().a==start && chosen().b==end);
    if(!wasVisible){
        auto dc=GetDC(testPane);
        auto fill=GetPixel(dc,a.x+1,a.y),left=GetPixel(dc,r.left+px(6),a.y);
        auto right=GetPixel(dc,r.right-px(6),a.y);
        ReleaseDC(testPane,dc);
        VERIFY(fill==GetSysColor(COLOR_HIGHLIGHT) && left==pal.cellBg && right==pal.cellBg);
    }
    mouse(WM_LBUTTONUP,b);
    mouse(WM_LBUTTONDOWN,b);mouse(WM_MOUSEMOVE,a);mouse(WM_LBUTTONUP,a);
    VERIFY(chosen().a==start && chosen().b==end);
    mouse(WM_LBUTTONDOWN,a);mouse(WM_LBUTTONUP,POINT{r.right,b.y+px(100)});
    VERIFY(chosen().a==start && chosen().b==int(wrapped.find(L" | Right")));
    mouse(WM_LBUTTONDOWN,a);mouse(WM_LBUTTONUP,b);
    send(testPane,WM_CHAR,'X',1);finishTyping();
    VERIFY(doc().raw==wrapped.substr(0,start-2)+L"X"+wrapped.substr(end));
    action(Undo);VERIFY(doc().raw==wrapped);
    action(Undo);VERIFY(doc().raw==headings);
    printf("Cell drag, word selection, keyboard selection, inline replacement and undo OK\n");
    if(!wasVisible){
        ShowWindow(win,SW_HIDE);
        SetWindowLongPtrW(win,GWL_EXSTYLE,originalStyle);
        SetWindowPos(win,nullptr,bounds.left,bounds.top,0,0,SWP_NOZORDER|SWP_NOACTIVATE|SWP_NOSIZE);
    }
    mode(Source);VERIFY(richText(surface())==headings);
    mode(Visual);action(Undo);VERIFY(doc().raw.empty());
    // Mixed text, repeated destinations and wrapped labels must map to
    // exactly their own target. Gaps and other text must remain inert.
    const wstring mixed=L"[Alpha](https://example.org/a) and [Beta](https://example.org/b(2)) end";
    tablas::CellText cell(mixed);
    VERIFY(cell.text()==L"Alpha and Beta end" && cell.links.size()==2);
    VERIFY(tablas::CellText(L"\x60[code](url)\x60 \\[escaped](url) ![image](url)").links.empty());
    VERIFY(tablas::CellText(L"prefix [broken](url").links.empty());
    const wstring note=L"| Name | Link |\n| --- | --- |\n| **"+mixed+L"** | [*An unusually long label that needs several lines in this narrow column*](https://example.org/long) |";
    replaceRange({0,0},note,0,0);
    for(auto kind:{Visual,Reader}){
        mode(kind);
        for(bool horizontal:{false,true}){
            action(horizontal?SlideTables:WrapTables);
            auto pane=surface();
            int clicks=0,gaps=0,pieces=0;
            tablas::visibleSheets(pane,[&](tablas::OnScreen& t){
                auto row=t.first+2;
                auto dc=GetDC(pane);
                {
                    tablas::PaintFonts fonts(dc);
                    int step=fonts.choose(false);
                    vector<View> parts;
                    auto cells=tablas::cellsOf(t.file,t.view.spans[row]);
                    for(int c=0;c<2;++c){
                        if(c && horizontal)tablas::slide(pane,t.sheet,t.sheet.extent());
                        tablas::CellText value(cells[c]);
                        tablas::cellRuns(fonts,t,t.rowY(row),t.rowBottom(row),c,value,step,parts,[&](View part,RECT box,Range target,unsigned){
                            POINT p{(box.left+box.right)/2,(box.top+box.bottom)/2};
                            if(!PtInRect(&t.area,p))return;
                            auto actual=links::hit(pane,p,true);
                            if(target.empty()){
                                if(actual.empty())++gaps;
                                return;
                            }
                            auto n=links::calls;
                            send(pane,WM_LBUTTONDOWN,MK_CONTROL|MK_LBUTTON,MAKELPARAM(p.x,p.y));
                            send(pane,WM_LBUTTONUP,MK_CONTROL,MAKELPARAM(p.x,p.y));
                            auto dest=c?L"https://example.org/long":part==L"Alpha"?L"https://example.org/a":L"https://example.org/b(2)";
                            if(links::calls==n+1 && links::requested==dest && note.substr(actual.a,actual.size())==dest){
                                if(c)++pieces;else ++clicks;
                            }
                        });
                    }
                }
                ReleaseDC(pane,dc);return false;
            });
            VERIFY(clicks==2 && gaps==2 && (horizontal?pieces==1:pieces>=2));
        }
    }
    mode(Source);
    auto linkRange=links::locate(doc(),Source,projection,int(note.find(L"Beta")),true);
    VERIFY(note.substr(linkRange.a,linkRange.size())==L"https://example.org/b(2)");
    VERIFY(richText(surface())==note && doc().raw==note);
    mode(Visual);action(Undo);VERIFY(doc().raw.empty());
    VERIFY(DeleteFileW(path.c_str()));cfg=saved;uiLanguage=lang;
    VERIFY(RemoveWindowSubclass(win,tableTestSize,1));
    resize(bounds.right-bounds.left,bounds.bottom-bounds.top);render();
    printf("Tablas: ajuste, desplazamiento, enlaces, dos paneles y preferencias OK\n");
    return 0;
}
// Use the actual, selectable F1 text, including visible comment markers.
static wstring guideScript(){
    auto formats=quick::scriptFormats();
    auto visible=richText(surface());
    auto start=visible.find(formats.front().example),last=visible.find(formats.back().example,start);
    if(start==wstring::npos || last==wstring::npos)return {};
    return wstring(scriptTag)+L"\n"+visible.substr(start,last-start+wcslen(formats.back().example));
}
// Recreate the state before the first tab exists in an isolated test window.
static void resetTestTabs(){
    ready=false;active=-1;docs.clear();
}
// Cover first launch on a private profile, the actual toolbar hit targets,
// and read-only help. The popup is closed only in this validation process.
static int startupIcons(int& tests,bool capture){
    auto original=cfg;
    int lang=uiLanguage;
    auto ini=files::full(L"arranque-"+to_wstring(GetCurrentProcessId())+L".ini");
    VERIFY(GetFileAttributesW(ini.c_str())==INVALID_FILE_ATTRIBUTES);
    cfg=Config{};cfg.read(ini);uiLanguage=0;
    VERIFY(cfg.current==themes::classicDark);
    appearance();render();
    auto draft=[](){return !doc().guide && doc().mode==Visual && editable(surface()) &&
        doc().raw.empty() && !doc().dirty && !(GetWindowLongW(surface(),GWL_STYLE)&ES_READONLY);};
    auto guide=[](){return doc().guide && doc().mode==Reader && !editable(surface()) &&
        (GetWindowLongW(surface(),GWL_STYLE)&ES_READONLY);};
    auto click=[](int id){
        auto dc=CreateCompatibleDC(nullptr);drawChrome(dc,px(1500),px(680),true);DeleteDC(dc);
        for(const auto& hit:hits)if(hit.id==id){
            auto r=hit.r;
            POINT p{(r.left+r.right)/2,(r.top+r.bottom)/2};
            if(hitAt(p)!=id)return false;
            send(win,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(p.x,p.y));
            send(win,WM_LBUTTONUP,0,MAKELPARAM(p.x,p.y));return true;
        }
        return false;
    };
    // Each symbol has its own nonempty drawing even without any font.
    for(int n:{16,20,24,32}){
        vector<vector<BYTE>> seen;
        for(int i=0;i<int(symbols::Icon::Count);i++){
            symbols::Mask mask;
            VERIFY(mask.build(symbols::Icon(i),n));
            VERIFY(std::count_if(mask.alpha.begin(),mask.alpha.end(),[](BYTE v){return v>32;})>=n);
            VERIFY(std::find(seen.begin(),seen.end(),mask.alpha)==seen.end());
            seen.push_back(std::move(mask.alpha));
        }
    }
    VERIFY(docs.size()==1 && draft());
    quick::checkDialog=[](HWND h){PostMessageW(h,WM_CLOSE,0,0);};
    VERIFY(!initialTab(L"001") && draft() && welcomeDue(cfg.file,L"001"));
    resetTestTabs();
    VERIFY(initialTab(L"001") && docs.size()==1 && guide());
    VERIFY(pal.bg==themes::catalog[themes::classicDark].colors.bg);
    VERIFY(finishWelcome(L"001") && docs.size()==1 && guide());
    VERIFY(!welcomeDue(cfg.file,L"001"));
    resetTestTabs();
    VERIFY(!initialTab(L"001") && docs.size()==1 && draft() && doc().draft==1);
    quick::checkDialog=nullptr;
    if(capture){
        for(int scale:{96,120,144,192}){
            auto old=dpi;dpi=scale;fonts(true);
            for(int light:{0,1}){
                cfg.select(light?themes::classicLight:themes::classicDark);appearance();
                auto file=L"barra-"+to_wstring(scale)+(light?L"-clara.png":L"-oscura.png");
                VERIFY(previewPng(file.c_str(),px(1100),px(90),[](HDC dc){
                    rect(dc,{0,0,px(1100),px(90)},pal.bg);drawChrome(dc,px(1100),px(640),true);
                }));
            }
            dpi=old;fonts(true);
        }
    }
    action(Guide);VERIFY(guide());
    const auto help=doc().raw;
    for(auto kind:{Source,Visual}){
        mode(kind);VERIFY(guide() && doc().raw==help && !doc().dirty);
    }
    const int dictionary=spelling::selected;
    for(int language:{0,1,2}){
        changeLanguage(language,false);
        VERIFY(guide() && doc().pictures.size()==2 && doc().pictures[1].name==L"barra.png");
        VERIFY(spelling::selected==dictionary);
        HMENU root=menu();languageMenu(root);
        auto languages=GetSubMenu(root,0);
        wchar_t label[80]{};
        VERIFY(GetMenuStringW(languages,LangQu,label,80,MF_BYCOMMAND)>0);
        VERIFY(wstring(label)==L"Urin qichwa, hukllachasqa");
        VERIFY(bool(GetMenuState(languages,LangQu,MF_BYCOMMAND)&MF_CHECKED)==(language==2));
        DestroyMenu(root);
        // Translated headings and their handwritten F1 links must stay in sync.
        size_t linksFound=0;
        for(size_t pos=0;(pos=doc().raw.find(L"](#",pos))!=wstring::npos;){
            pos+=3;
            auto end=doc().raw.find(L')',pos);
            VERIFY(end!=wstring::npos && links::jumpToSlug(doc().raw.substr(pos,end-pos)));
            ++linksFound;
        }
        VERIFY(linksFound>=8);
        if(language==2){
            VERIFY(doc().raw.find(southernQuechuaName)!=wstring::npos);
            VERIFY(wstring(viewLabel(Reader))==L"Ñawinchay");
            if(capture)VERIFY(previewPng(L"barra-qu.png",px(1100),px(90),[](HDC dc){
                rect(dc,{0,0,px(1100),px(90)},pal.bg);drawChrome(dc,px(1100),px(640),true);
            }));
            if(capture)VERIFY(previewPng(L"guia-qu.png",quick::width,quick::height,[](HDC dc){quick::draw(dc,96);}));
        }
        // The last F1 section is reachable from the index. Its visible text
        // should paste as a real scene, without the guide's Markdown escaping.
        const wstring section=tx(L"Modo guion",L"Script mode",L"Guion qillqay");
        VERIFY(doc().raw.rfind(L"\n## ")==doc().raw.find(L"\n## "+section+L"\n"));
        const auto anchor=links::slug(section);
        VERIFY(doc().raw.find(L"](#"+anchor+L")")!=wstring::npos && links::jumpToSlug(anchor));
        auto example=guideScript();
        VERIFY(!example.empty());
        script::Plan plan(example);
        VERIFY(plan.scenes.size()==1 && plan.cast.size()==1 && plan.spokenWords>0);
        VERIFY(plan.rows.back().role==script::Cut && guide() && !doc().dirty);
        VERIFY(plan.goal==15 && plan.cast[0].name==L"IRENE" && plan.cast[0].card>=0);
        VERIFY(example.find(L"// [time] 15 s")!=wstring::npos && example.find(L"//[alt] ")!=wstring::npos);
        for(auto label:{tx(L"[ficha]",L"[profile]",L"[runamanta]"),tx(L"[nota]",L"[note]",L"[yuyarina]"),
                        tx(L"[revisión]",L"[rev]",L"[qhawapay]")})
            VERIFY(example.find(wstring(L"// ")+label+L" ")!=wstring::npos);
        for(auto role:{script::Card,script::Target,script::Note,script::Revision,script::Alternative})
            VERIFY(std::count_if(plan.rows.begin(),plan.rows.end(),[&](const auto& r){return r.role==role;})==1);
        auto alt=plan.index(int(example.find(L"//[alt] ")));
        VERIFY(alt>0 && plan.rows[alt].role==script::Alternative && plan.rows[alt-1].role==script::Speech);
        VERIFY(plan.sides(0).find(L"//")==wstring::npos);
        action(New);VERIFY(draft());
        replaceRange({0,0},example);
        script::jump(plan.rows[alt-1].a);
        VERIFY(shortcut('6',false,false,true));
        VERIFY(doc().raw.find(L"//[alt] "+wstring(plan.value(plan.rows[alt-1])))!=wstring::npos);
        action(Undo);VERIFY(doc().raw==example);
        action(Undo);VERIFY(doc().raw.empty() && !doc().dirty);
        action(Close);VERIFY(guide());
        action(Guide);
        VERIFY(std::count_if(projection.spans.begin(),projection.spans.end(),
            [](const Span& f){return f.style==Image && f.imageW>0;})==2);
        if(capture){
            auto file=L"leyenda-"+to_wstring(GetCurrentProcessId())+L"-"+to_wstring(language)+L".png";
            VERIFY(files::save(file,*doc().pictures[1].bytes,nullptr)==files::Ok);
            if(!language)VERIFY(checkBackground(surface(),L"ayuda-visual.png"));
        }
        VERIFY(click(New) && draft());action(Close);VERIFY(guide());
        VERIFY(shortcut('N',true,false,false) && draft());action(Close);VERIFY(guide());
    }
    mode(Split);
    for(int side:{0,1}){
        activatePane(side!=0);VERIFY(guide());
        VERIFY(click(PaneNew+side) && draft() && sidePane.right==(side!=0));
        mode(Source);
        VERIFY(click(PaneNew+side) && draft());
        action(Close);VERIFY(doc().mode==Source);
        action(Close);VERIFY(guide());
    }
    mode(Split);VERIFY(guide());action(Close);VERIFY(docs.size()==1 && draft());
    for(auto kind:{Source,Reader,Visual}){
        mode(kind);VERIFY(click(New) && draft());action(Close);VERIFY(doc().mode==kind);
    }
    quick::checkDialog=[](HWND h){HELPINFO info{};info.cbSize=sizeof info;ptr(h,WM_HELP,0,&info);};
    resetTestTabs();
    VERIFY(initialTab(L"002") && finishWelcome(L"002") && docs.size()==1 && guide());
    quick::checkDialog=nullptr;
    VERIFY(shortcut('N',true,false,false) && docs.size()==2 && draft() && doc().draft==1);
    action(Close);VERIFY(docs.size()==1 && guide());
    action(Close);VERIFY(docs.size()==1 && draft());
    VERIFY(DeleteFileW(ini.c_str()));
    uiLanguage=lang;cfg=original;appearance();render();
    printf("Inicio solo con ayuda, borrador en Visual, guiones en tres idiomas y pestanas OK.\n");
    return 0;
}
static int restoredTest(){
    int tests=0;
    VERIFY(docs.size()==3 && active==1 && sidePane.index==1 && sidePane.right);
    VERIFY(groups[0].find(0)==0 && groups[0].find(1)==1 && groups[1].find(2)==0 && groups[1].find(1)==1);
    VERIFY(sidePane.mode==Reader && doc().mode==Source && doc().sel.a==2 && doc().sel.b==5);
    VERIFY(richText(surface())==L"**draft**" && richText(sidePane.window())==L"draft");
    VERIFY(doc().dirty && doc().draft==7 && doc().history.undo.size()==1);
    VERIFY(doc().pictures.size()==1 && *doc().pictures.front().bytes=="test-image");
    VERIFY(docs[0]->path==L"test.md" && docs[0]->disk=="old" && docs[0]->blocked && docs[0]->raw==L"new");
    VERIFY(docs[2]->guide && docs[2]->mode==Reader);
    return 0;
}
static int restartTest(){
    int tests=0;
    auto keep=std::move(docs);int index=active;
    docs.clear();
    for(int i=0;i<3;++i)docs.push_back(std::make_unique<Document>());
    active=1;
    docs[0]->path=L"test.md";docs[0]->disk="old";docs[0]->raw=L"new";
    docs[0]->dirty=docs[0]->blocked=true;
    docs[2]->mode=Reader;docs[2]->guide=true;
    doc().raw=L"**draft**";doc().draft=7;doc().dirty=true;doc().mode=Source;doc().sel={2,5};
    doc().history.undo.push_back({0,L"",doc().raw,{0,0},{9,9}});
    doc().pictures.push_back({L"sample",std::make_shared<std::string>("test-image"),L"","image/png"});
    auto version=updates::rank(updates::current);
    updates::Install declined;
    VERIFY(updates::Install::callback(nullptr,TDN_BUTTON_CLICKED,IDCANCEL,0,reinterpret_cast<LONG_PTR>(&declined))==S_FALSE);
    declined.tick(nullptr);
    VERIFY(declined.step==updates::Step::Cancelled && !declined.installer.value && !declined.session.header && doc().dirty);
    restart::Transfer single;
    VERIFY(single.capture(version));
    restart::Workspace one;
    VERIFY(!restart::decode(single.view.data,single.header->size-1,one));
    VERIFY(restart::decode(single.view.data,single.header->size,one) && one.files.size()==3 && one.other==-1);
    groups[0].tabs={{0,Visual,{},{}},{1,Reader,{2,2},{}}};
    groups[1].tabs={{2,Reader,{},{}},{1,Source,{2,5},{}}};
    sidePane.index=1;sidePane.right=true;
    restart::Transfer moved;
    VERIFY(moved.capture(version));
    auto app=tabmove::executable();
    VERIFY(moved.launch(app));
    VERIFY(WaitForSingleObject(moved.child.value,30000)==WAIT_OBJECT_0);
    DWORD code=1;
    VERIFY(GetExitCodeProcess(moved.child.value,&code) && !code && moved.poll()==restart::accepted);
    restart::Transfer bad;
    VERIFY(bad.capture(version+1) && bad.launch(app));
    VERIFY(WaitForSingleObject(bad.child.value,30000)==WAIT_OBJECT_0 && bad.poll()==restart::aborted);
    VERIFY(doc().raw==L"**draft**" && doc().dirty && docs.size()==3);
    groups[0]={};groups[1]={};sidePane={};docs=std::move(keep);active=index;
    printf("In-memory restart, draft, history, image, conflict, split panes and rejected handoff OK.\n");
    return 0;
}
static int writingTests(int& tests){
    action(New);
    const wstring prose=L"Uno\n\nDos\n\n\n\nTres";
    replaceRange({0,0},prose,1,1);
    auto arrow=[](int key){send(editor,WM_KEYDOWN,key,1);return selection(editor).a;};
    VERIFY(arrow(VK_DOWN)==6);VERIFY(arrow(VK_UP)==1);
    selectRange(editor,{3,3});VERIFY(arrow(VK_RIGHT)==5);VERIFY(arrow(VK_LEFT)==3);
    selectRange(editor,{8,8});VERIFY(arrow(VK_RIGHT)==10);VERIFY(arrow(VK_RIGHT)==12);
    mode(Source);selectRange(editor,{3,3});VERIFY(arrow(VK_RIGHT)==4);mode(Visual);
    VERIFY(doc().raw==prose);
    // RichEdit keeps a directional selection even though EXGETSEL always
    // returns sorted offsets. Simulate modifiers only in this test thread.
    auto extend=[&](UINT key){
        BYTE initial[256]{},keys[256]{};
        if(!GetKeyboardState(initial))return Range{-1,-1};
        keys[VK_SHIFT]=keys[VK_LSHIFT]=keys[VK_CONTROL]=keys[VK_LCONTROL]=0x80;
        if(!SetKeyboardState(keys))return Range{-1,-1};
        send(editor,WM_KEYDOWN,key,1);
        SetKeyboardState(initial);
        send(win,liveSelection);
        return selection(editor);
    };
    for(auto m:{Visual,Source}){
        mode(m);
        const wstring words=L"uno dos tres cuatro cinco";
        replaceRange({0,length(doc().raw)},words,25,25);
        VERIFY(extend(VK_LEFT).a==20 && extend(VK_LEFT).a==13);
        send(win,WM_TIMER,paintTimer);send(win,WM_TIMER,spellTimer);
        VERIFY(deferredPaint && deferredSpell);
        auto r=extend(VK_LEFT);VERIFY(r.a==8 && r.b==25);
        r=extend(VK_RIGHT);VERIFY(r.a==13 && r.b==25);
        r=extend(VK_LEFT);VERIFY(r.a==8 && r.b==25);
        selectRange(editor,{0,0});send(win,liveSelection);
        VERIFY(!deferredPaint && !deferredSpell);
        VERIFY(extend(VK_RIGHT).b==4 && extend(VK_RIGHT).b==8);
        send(win,WM_TIMER,paintTimer);
        r=extend(VK_RIGHT);VERIFY(r.a==0 && r.b==13 && doc().raw==words);
    }
    mode(Visual);
    const wstring linked=L"uno [dos tres](https://example.org/path) **cuatro** cinco";
    replaceRange({0,length(doc().raw)},linked,0,0);
    for(int end:{4,8,13,20,25}){
        auto r=extend(VK_RIGHT);
        VERIFY(r.a==0 && r.b==end && projection.text==L"uno dos tres cuatro cinco");
    }
    VERIFY(doc().raw==linked);
    selectRange(editor,{25,25});send(win,liveSelection);
    for(int start:{20,13,8,4,0}){
        auto r=extend(VK_LEFT);
        VERIFY(r.a==start && r.b==25 && projection.text==L"uno dos tres cuatro cinco");
    }
    const wstring paragraphs=L"uno dos\n\ntres cuatro\n\ncinco seis";
    replaceRange({0,length(doc().raw)},paragraphs,32,32);
    auto group=extend(VK_UP);VERIFY(group.a==22 && group.b==32);
    send(win,WM_TIMER,paintTimer);
    group=extend(VK_UP);VERIFY(group.a==21 && group.b==32);
    group=extend(VK_UP);VERIFY(group.a==9 && group.b==32);
    group=extend(VK_DOWN);VERIFY(group.a==21 && group.b==32);
    VERIFY(doc().raw==paragraphs);
    printf("Ctrl+Shift+arrows: both directions, paragraphs, delayed formatting and links OK.\n");

    wstring body;for(int i=0;i<85;++i)body+=L"Palabra\n";
    replaceRange({0,length(doc().raw)},body,320,320);
    VERIFY(!shortcut(VK_F8,false,false,false));
    VERIFY(shortcut(VK_F11,false,false,false));
    auto normalMargin=[](){
        RECT box{};ptr(editor,EM_GETRECT,0,&box);
        return abs(box.top-px(34))<=1;
    };
    VERIFY(focusMode && areaY==0 && normalMargin());
    arrow(VK_DOWN);send(editor,WM_CHAR,'a',1);finishTyping();VERIFY(normalMargin());
    selectRange(editor,{0,0});send(editor,EM_SCROLLCARET);arrow(VK_DOWN);
    VERIFY(normalMargin() && send(editor,EM_GETFIRSTVISIBLELINE)==0);
    send(editor,WM_VSCROLL,SB_BOTTOM);VERIFY(normalMargin() && send(editor,EM_GETFIRSTVISIBLELINE)>0);
    send(editor,WM_VSCROLL,SB_TOP);VERIFY(normalMargin() && send(editor,EM_GETFIRSTVISIBLELINE)==0);
    int end=length(doc().raw);selectRange(editor,{end,end});send(editor,EM_SCROLLCARET);
    VERIFY(normalMargin() && send(editor,EM_GETFIRSTVISIBLELINE)>0);
    send(editor,WM_VSCROLL,SB_BOTTOM);
    RECT visible{};ptr(editor,EM_GETRECT,0,&visible);
    int bottom=tablas::lineY(editor,end);
    printf("Scroll room test top=%ld, bottom=%ld, last=%d\n",visible.top,visible.bottom,bottom);
    VERIFY(bottom>visible.top && bottom<visible.bottom*3/4);
    VERIFY(shortcut(VK_ESCAPE,false,false,false) && !focusMode && areaY>0);
    mode(Reader);auto beforeFocus=doc().raw;
    action(Concentrate);VERIFY(focusMode && !editable(surface()));
    action(Concentrate);VERIFY(!focusMode && doc().raw==beforeFocus);
    mode(Visual);
    {
        Document sample;auto path=files::full(L"Export-"+to_wstring(GetCurrentProcessId()));
        sample.path=path+L".md";
        sample.raw=L"# Prueba\n\n---\n\n**Hola** & <script> [web](https://example.org) [^1]\nLínea\n\n"
            L"| A | B |\n| --- | ---: |\n| X | 2 |\n\n- [x] Listo\n\n![Ícono|50%]("+files::name(path)+L".png)\n\n"
            L"[^1]: Café\n\n[bad](javascript:alert(1))";
        std::string ico;VERIFY(files::read(L"qillqay.ico",ico));
        auto sig=ico.find("\x89PNG");auto end=ico.find("IEND",sig);VERIFY(end!=std::string::npos);
        auto png=ico.substr(sig,end+8-sig);
        VERIFY(files::save(path+L".png",png,nullptr)==files::Ok);
        portable::Copy copy;
        auto result=htmlExport::Page{sample,copy}.build();
        VERIFY(result==portable::Result::Ok && copy.paths.size()==1);
        auto yes=[](const vector<wstring>& names){return names.size()==1;};
        VERIFY(writeCopy(copy,path+L".html",yes)==portable::Result::Ok);
        VERIFY(DeleteFileW((path+L".png").c_str()));
        std::string bytes;VERIFY(files::read(path+L".html",bytes));
        VERIFY(bytes==copy.file.disk && bytes.find("data:image/png;base64,iVBOR")!=std::string::npos);
        VERIFY(bytes.find("<strong>Hola</strong> &amp; &lt;script&gt;")!=std::string::npos);
        VERIFY(bytes.find("<hr>")!=std::string::npos);
        VERIFY(bytes.find("<table>")!=std::string::npos && bytes.find("</tbody></table>")!=std::string::npos);
        VERIFY(bytes.find("href=\"#fn-1\"")!=std::string::npos && bytes.find("href=\"#ref-1\"")!=std::string::npos);
        VERIFY(bytes.find("width:50%")!=std::string::npos && bytes.find("javascript:")==std::string::npos);
        auto bg=htmlExport::color(pal.bg);
        VERIFY(bytes.find("background:"+std::string(bg.begin(),bg.end()))!=std::string::npos);
        if(!GetEnvironmentVariableW(L"QILLQAY_KEEP_HTML",nullptr,0))VERIFY(DeleteFileW((path+L".html").c_str()));
        portable::Copy missing;auto missingResult=htmlExport::Page{sample,missing}.build();
        VERIFY(missingResult==portable::Result::Missing);
        sample.raw=L"# Heading\n\nOne\nTwo\n\n* there";
        portable::Copy clean,padded;
        auto cleanStatus=htmlExport::Page{sample,clean}.build();
        const wstring withSpace=sample.raw+wstring(180,L'\n')+L"\t\n  \n";
        sample.raw=withSpace;
        auto paddedStatus=htmlExport::Page{sample,padded}.build();
        VERIFY(cleanStatus==portable::Result::Ok && paddedStatus==portable::Result::Ok);
        VERIFY(clean.file.disk==padded.file.disk && sample.raw==withSpace);
        VERIFY(padded.file.disk.find("One<br>\nTwo")!=std::string::npos);
        VERIFY(padded.file.disk.find("<li>there</li>")!=std::string::npos);
        sample.raw=wstring(scriptTag)+L"\n# Title\n## INT. HALL\n### ANN\nHello\n//[alt] secret";
        portable::Copy scriptCopy;auto scriptResult=htmlExport::Page{sample,scriptCopy}.build();
        VERIFY(scriptResult==portable::Result::Ok && scriptCopy.file.disk.find("secret")==std::string::npos);
        VERIFY(scriptCopy.file.disk.find("class=\"speaker\"")!=std::string::npos);
    }
    // Exercise a Windows global memory block with UTF-8 byte offsets even
    // where creating a private clipboard station is unavailable.
    std::string header="Version:1.0\r\nStartFragment:0000000000\r\nEndFragment:0000000000\r\nSourceURL:https://example.org/índice\r\n<html>";
    std::string fragment="<h2>Título</h2><p>Texto <strong>útil</strong> <a href='/b'>aquí</a>.</p>";
    auto setOffset=[&](const char* field,int n){
        char value[12]{};sprintf_s(value,"%010d",n);header.replace(header.find(field)+strlen(field),10,value);
    };
    setOffset("StartFragment:",int(header.size()));setOffset("EndFragment:",int(header.size()+fragment.size()));
    auto bytes=header+fragment+"</html>";
    auto memory=GlobalAlloc(GMEM_MOVEABLE,bytes.size()+1);VERIFY(memory);
    auto dst=GlobalLock(memory);VERIFY(dst);memcpy(dst,bytes.c_str(),bytes.size()+1);GlobalUnlock(memory);
    auto data=webPaste::fromHandle(memory);GlobalFree(memory);
    selectRange(editor,{0,length(projection.text)});
    VERIFY(webPaste::insert(editor,data));
    VERIFY(doc().raw==L"## Título\n\nTexto **útil** [aquí](https://example.org/b).");
    action(Undo);VERIFY(doc().raw.size()==body.size()+1);
    auto web=[](std::string s){return webPaste::convert("<!--StartFragment-->"+s+"<!--EndFragment-->");};
    VERIFY(web("<table><tr><th>A</th><th>B</th></tr><tr><td>1</td><td>2</td></tr></table>")==L"| A | B |\n| --- | --- |\n| 1 | 2 |");
    VERIFY(web("<a href='javascript:bad'>hola</a><br>Adiós &#x1F600;")==L"hola\nAdiós 😀");
    VERIFY(web("<ol><li>A</li><li>B</li></ol>")==L"1. A\n2. B");
    VERIFY(web("<pre><code>a &lt; b\nc</code></pre>")==L"\x60\x60\x60\na < b\nc\n\x60\x60\x60");
    VERIFY(web("<blockquote>Uno</blockquote>")==L"> Uno");
    VERIFY(webPaste::convert("StartFragment:0000000046\r\nEndFragment:0000000055\r\n").empty());
    replaceRange({0,length(doc().raw)},L"Uno dos",7,7);
    VERIFY(shortcut('F',true,true,false));VERIFY(doc().raw==L"Uno dos[^1]\n\n[^1]: ");
    send(editor,WM_CHAR,'B',1);action(Footnote);VERIFY(doc().sel.a==11);
    selectRange(editor,{3,3});action(Footnote);
    VERIFY(doc().raw==L"Uno[^1] dos[^2]\n\n[^1]: \n[^2]: B");
    VERIFY(doc().sel.a==length(L"Uno[^1] dos[^2]\n\n[^1]: "));
    action(Undo);VERIFY(doc().raw==L"Uno dos[^1]\n\n[^1]: B");
    mode(Reader);VERIFY(projection.text==L"Uno dos[1]\n\n[1]: B");
    mode(Source);VERIFY(richText(editor)==doc().raw);
    replaceRange({0,length(doc().raw)},L"X\n\n~~~\n[^1]\n~~~\n\n[^2]",1,1);
    action(Footnote);VERIFY(doc().raw==L"X[^1]\n\n~~~\n[^1]\n~~~\n\n[^2]\n\n[^1]: ");
    doc().dirty=false;action(Close);return 0;
}
static int taskbarTests(int& tests){
    // A real .lnk in the test directory. Never query or write the live taskbar.
    using taskbar::Pin;
    const auto root=files::full(L"iconos-"+to_wstring(GetCurrentProcessId()));
    VERIFY(CreateDirectoryW(root.c_str(),nullptr));
    const auto pin=root+L"\\Qillqay.lnk";
    const auto exe=files::full(L"validar.exe");
    const auto icon=files::full(L"Mayusculas.dll");
    auto create=[&](const wstring& target,const wstring& source,int index,LPCWSTR args){
        ComPtr<IShellLinkW> link;ComPtr<IPersistFile> file;
        return SUCCEEDED(CoCreateInstance(CLSID_ShellLink,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&link))) &&
            SUCCEEDED(link.As(&file)) && SUCCEEDED(link->SetPath(target.c_str())) &&
            SUCCEEDED(link->SetDescription(L"Mi acceso")) && SUCCEEDED(link->SetArguments(args)) &&
            (source.empty() || SUCCEEDED(link->SetIconLocation(source.c_str(),index))) &&
            SUCCEEDED(file->Save(pin.c_str(),TRUE));
    };
    VERIFY(taskbar::migrate(pin,exe,icon)==Pin::skipped && GetFileAttributesW(pin.c_str())==INVALID_FILE_ATTRIBUTES);
    for(bool implicit:{false,true}){
        VERIFY(create(exe,implicit?L"":exe,0,L""));
        VERIFY(taskbar::migrate(pin,exe,icon)==Pin::changed);
        ComPtr<IShellLinkW> link;ComPtr<IPersistFile> file;
        VERIFY(SUCCEEDED(CoCreateInstance(CLSID_ShellLink,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&link))));
        VERIFY(SUCCEEDED(link.As(&file)) && SUCCEEDED(file->Load(pin.c_str(),STGM_READ)));
        wchar_t text[MAX_PATH]{};int index=-1;
        VERIFY(SUCCEEDED(link->GetDescription(text,MAX_PATH)) && !wcscmp(text,L"Mi acceso"));
        VERIFY(SUCCEEDED(link->GetPath(text,MAX_PATH,nullptr,SLGP_RAWPATH)) && taskbar::same(text,exe));
        VERIFY(SUCCEEDED(link->GetIconLocation(text,MAX_PATH,&index)) && taskbar::same(text,icon) && index==0);
        VERIFY(taskbar::migrate(pin,exe,icon)==Pin::current);
    }
    auto untouched=[&](){
        std::string before,after;
        return files::read(pin,before) && taskbar::migrate(pin,exe,icon)==Pin::skipped &&
               files::read(pin,after) && before==after;
    };
    VERIFY(create(icon,exe,0,L"") && untouched());
    VERIFY(create(exe,exe,1,L"") && untouched());
    VERIFY(create(exe,exe,0,L"notas.md") && untouched());
    VERIFY(create(exe,root+L"\\Otro.ico",0,L"") && untouched());
    VERIFY(DeleteFileW(pin.c_str()) && RemoveDirectoryW(root.c_str()));
    printf("Taskbar shortcut migration, properties, custom icons, opt-out and repeat updates OK.\n");
    return 0;
}
static int editingTests(int& tests){
    action(New);
    auto savedFile=cfg.file;
    auto dir=files::full(L"proof-"+to_wstring(GetCurrentProcessId()));
    VERIFY(CreateDirectoryW(dir.c_str(),nullptr));
    cfg.file=dir+L"\\test.ini";
    auto font=cfg.fontSize;
    replaceRange({0,0},L"Texto",5,5);
    auto height=[](HWND w){
        auto saved=selection(w);selectRange(w,{0,1});
        CHARFORMAT2W cf{};cf.cbSize=sizeof cf;
        ptr(w,EM_GETCHARFORMAT,SCF_SELECTION,&cf);selectRange(w,saved);return cf.yHeight;
    };
    for(auto m:{Visual,Source,Reader}){
        mode(m);auto w=surface();
        auto size=height(w);
        VERIFY(zoomPercent==100 && size==font*20);
        action(ZoomIn);
        VERIFY(zoomPercent==110 && height(w)>size && doc().raw==L"Texto" && cfg.fontSize==font);
        action(ZoomOut);action(ZoomOut);
        VERIFY(zoomPercent==90 && height(w)<size);
        action(ResetZoom);VERIFY(zoomPercent==100 && height(w)==size);
    }
    mode(Visual);mode(Split);action(ZoomIn);
    VERIFY(height(editor)>font*20 && height(preview)>font*20);
    action(ResetZoom);mode(Split);
    HDC dc=CreateCompatibleDC(nullptr);
    int width=px(650),h=px(360);
    drawChrome(dc,width,h,true);auto count=hits.size();
    drawChrome(dc,width,h,false);drawChrome(dc,width,h,false);DeleteDC(dc);
    if(GetEnvironmentVariableW(L"QILLQAY_SPLIT_CAPTURE",nullptr,0)){
        VERIFY(previewPng(L"zoom.png",width,px(30),[&](HDC target){
            rect(target,{0,0,width,px(30)},pal.bg);drawChrome(target,width,px(30),false);
        }));
    }
    VERIFY(hits.size()==count && hitAt({width-px(105),h-px(15)})==ZoomOut);
    VERIFY(hitAt({width-px(66),h-px(15)})==ResetZoom && hitAt({width-px(26),h-px(15)})==ZoomIn);
    selectRange(editor,{5,5});send(editor,WM_CHAR,'s',1);
    VERIFY(doc().raw==L"Textos" && editedLine==-1);
    action(Undo);action(Undo);VERIFY(doc().raw.empty());
    replaceRange({0,0},L"**Uno** y dos");
    send(editor,WM_CHAR,'s',1);
    VERIFY(doc().raw==L"**Uno** y doss" && editedLine==-1);
    action(Undo);action(Undo);VERIFY(doc().raw.empty());
    action(ZoomIn);
    VERIFY(images::extent(100,50,0,300,96).cx==110 && images::extent(100,50,0,300,96,true).cx==100);
    action(ResetZoom);
    for(int id:{Spanish,English}){
        if(!spelling::choose(id,false))continue;
        wstring typo=id==Spanish?L"escrivir":L"speling";
        wstring raw=L"**"+typo+L"** extra";
        replaceRange({0,0},raw,length(raw),length(raw));
        auto fix=spelling::atWord(editor,2);
        if(!fix.word.empty()){
            VERIFY(fix.word==typo && fix.source.a==2);
            auto m=textMenu::build(editor,fix);
            VERIFY(GetMenuState(m,spelling::addWord,MF_BYCOMMAND)==0);
            if(!fix.choices.empty())VERIFY(GetMenuState(m,spelling::firstSuggestion,MF_BYCOMMAND)==0);
            DestroyMenu(m);
            printf("Spelling %d: %zu suggestions",id,fix.choices.size());
            if(!fix.choices.empty())printf(", first: %ls",fix.choices.front().c_str());
            printf("\n");
            if(fix.choices.empty())fix.offer(L"corrected");
            selectRange(editor,{2,2});syncLive();
            VERIFY(fix.apply(spelling::firstSuggestion) && doc().raw==L"**"+fix.choices.front()+L"** extra");
            action(Undo);VERIFY(doc().raw==raw);
        }
        action(Undo);VERIFY(doc().raw.empty());
        wstring name=L"qillqayzzzzz";
        raw=wstring(scriptTag)+L"\n// [qillqayzzzzz] "+name+L"\n";
        replaceRange({0,0},raw,length(raw),length(raw));
        auto token=projection.text.find(name);
        VERIFY(token!=wstring::npos && spelling::atWord(editor,int(token)+1).word.empty());
        auto add=spelling::atWord(editor,int(projection.text.rfind(name))+2);
        VERIFY(add.word==name);
        auto n=doc().history.undo.size();
        VERIFY(add.apply(spelling::addWord) && doc().history.undo.size()==n && doc().raw==raw);
        VERIFY(spelling::personal.contains(L"QILLQAYZZZZZ") && spellingErrors(name).empty());
        auto path=spelling::personal.path;
        VERIFY(spelling::choose(NoSpell,false) && !spelling::personal.contains(name));
        VERIFY(spelling::choose(id,false) && spelling::personal.contains(name));
        VERIFY(spelling::atWord(editor,int(projection.text.rfind(name))+2).word.empty());
        mode(Reader);VERIFY(spelling::atWord(surface(),1).word.empty());mode(Visual);
        VERIFY(spelling::choose(NoSpell,false));VERIFY(DeleteFileW(path.c_str()));
        action(Undo);VERIFY(doc().raw.empty());
    }
    cfg.file=savedFile;VERIFY(RemoveDirectoryW(dir.c_str()));
    action(Close);
    printf("View zoom, plain typing, spelling menu, undo and personal dictionaries OK.\n");
    return 0;
}
static int activationClickTests(int& tests){
    // Wheel scrolling can leave the old caret off screen while another app
    // has focus. Deliver the activation message before the actual click.
    action(New);
    wstring sample;
    for(int i=0;i<120;++i)sample+=L"Follow the train to the next stop.\n";
    replaceRange({0,0},sample,3,3);
    for(auto view:{Visual,Source,Reader}){
        mode(view);auto w=surface();
        SetFocus(w);selectRange(w,{3,3});
        SetFocus(nullptr);
        send(w,WM_VSCROLL,SB_TOP);send(w,EM_LINESCROLL,0,50);
        auto first=send(w,EM_GETFIRSTVISIBLELINE);
        VERIFY(first>0);
        int target=int(send(w,EM_LINEINDEX,first+3))+7;
        POINTL p{};send(w,EM_POSFROMCHAR,WPARAM(&p),target);p.y+=2;
        VERIFY(ptr(w,EM_CHARFROMPOS,0,&p)==target);
        POINT before{};ptr(w,EM_GETSCROLLPOS,0,&before);
        VERIFY(send(w,WM_MOUSEACTIVATE,WPARAM(win),MAKELPARAM(HTCLIENT,WM_LBUTTONDOWN))==MA_ACTIVATE);
        send(win,WM_ACTIVATE,WA_CLICKACTIVE);
        LPARAM point=MAKELPARAM(p.x,p.y);
        send(w,WM_LBUTTONDOWN,MK_LBUTTON,point);send(w,WM_LBUTTONUP,0,point);
        auto r=selection(w);
        VERIFY(r.empty() && r.a==target);
        POINT after{};ptr(w,EM_GETSCROLLPOS,0,&after);
        VERIFY(after.y==before.y && doc().raw==sample);
        // Ignore the whole gutter, including its last pixel. Repeated
        // clicks must preserve both a caret and an existing selection.
        auto left=tablas::areaFor(w).left;
        VERIFY(left>0);
        for(auto keep:{Range{target,target},Range{target,target+3}}){
            selectRange(w,keep);
            for(auto x:{0L,left/2,left-1}){
                auto gutter=MAKELPARAM(x,p.y);
                for(auto msg:{WM_LBUTTONDOWN,WM_LBUTTONDBLCLK,WM_LBUTTONDOWN}){
                    send(w,msg,MK_LBUTTON,gutter);send(w,WM_LBUTTONUP,0,gutter);
                    auto held=selection(w);
                    VERIFY(held.a==keep.a && held.b==keep.b && GetCapture()!=w);
                }
            }
        }
        auto edge=MAKELPARAM(left,p.y);
        send(w,WM_LBUTTONDOWN,MK_LBUTTON,edge);send(w,WM_LBUTTONUP,0,edge);
        VERIFY(selection(w).empty() && selection(w).a==target-7);
        send(w,WM_LBUTTONDOWN,MK_LBUTTON,point);send(w,WM_LBUTTONUP,0,point);
        VERIFY(selection(w).empty() && selection(w).a==target);
        if(view!=Reader){
            send(w,WM_CHAR,L'X',1);
            VERIFY(doc().raw==wstring(sample).insert(target,1,L'X'));
            action(Undo);VERIFY(doc().raw==sample);
        }
    }
    mode(Visual);action(Undo);VERIFY(doc().raw.empty());action(Close);
    printf("Left margin ignores repeated clicks in Visual, Raw and Reading OK\n");
    return 0;
}
static int textMenuTests(int& tests){
    auto disabled=[](HMENU m,UINT id){
        UINT state=GetMenuState(m,id,MF_BYCOMMAND);
        return state!=UINT(-1) && (state&(MF_GRAYED|MF_DISABLED));
    };
    action(New);
    auto m=textMenu::build(surface());
    VERIFY(disabled(m,Undo) && disabled(m,Redo) && disabled(m,WM_CUT) && disabled(m,WM_COPY) && disabled(m,SelectAll));
    DestroyMenu(m);
    replaceRange({0,0},L"abc def");
    for(auto kind:{Visual,Source,Reader}){
        mode(kind);auto w=surface();
        selectRange(w,{0,3});
        m=textMenu::build(w);
        VERIFY(GetMenuState(m,WM_COPY,MF_BYCOMMAND)==0 && GetMenuState(m,Find,MF_BYCOMMAND)==0);
        if(kind==Reader){
            for(UINT id:{UINT(WM_CUT),UINT(WM_PASTE),UINT(Undo),UINT(Redo)})
                VERIFY(GetMenuState(m,id,MF_BYCOMMAND)==UINT(-1));
            textMenu::run(w,WM_CUT);textMenu::run(w,WM_PASTE);
            VERIFY(richText(w)==L"abc def" && doc().raw==L"abc def");
        }else{
            VERIFY(GetMenuState(m,WM_CUT,MF_BYCOMMAND)==0 && GetMenuState(m,Undo,MF_BYCOMMAND)==0);
            VERIFY(GetMenuState(m,WM_PASTE,MF_BYCOMMAND)!=UINT(-1));
        }
        DestroyMenu(m);
        textMenu::run(w,SelectAll);VERIFY(selection(w).size()==7);
    }
    mode(Visual);
    textMenu::run(surface(),Undo);VERIFY(doc().raw.empty());
    textMenu::run(surface(),Redo);VERIFY(doc().raw==L"abc def");
    textMenu::run(surface(),Undo);VERIFY(!doc().dirty);
    action(Close);
    return 0;
}
static int scriptWordTests(int& tests,bool samples){
    const wstring mark=wstring(scriptTag)+L"\n";
    VERIFY(cfg.readScriptWords()==defaultWords);
    auto prefs=preferencesMenu();
    VERIFY(GetMenuState(prefs,ScriptTags,MF_BYCOMMAND)!=UINT(-1));DestroyMenu(prefs);
    const auto retired=mark+L"// [target] 12 s\n// [meta] 11 s\n> [target] 10 s\n> [meta] 9 s";
    script::Plan old(retired);
    VERIFY(!old.goal && std::all_of(old.rows.begin(),old.rows.end(),[](auto& r){return r.role==script::Note;}));
    VERIFY(script::Plan(mark+L"// [time] 8 s\n// [target] 1 s\n// [meta] 2 s").goal==8);
    ScriptWords custom;
    VERIFY(makeScriptWords(L"target",L"otra",custom)==WordError::Reserved);
    VERIFY(makeScriptWords(L"reloj",L"Meta",custom)==WordError::Reserved);
    VERIFY(makeScriptWords(L"mi tiempo",L"alt",custom)==WordError::Invalid);
    VERIFY(makeScriptWords(L"",L"alt",custom)==WordError::Invalid);
    VERIFY(makeScriptWords(L"tiempo",L"TIEMPO",custom)==WordError::Duplicate);
    for(auto& token:commentTags)for(auto label:token.label){
        View name(label);
        VERIFY(makeScriptWords(L"time",name.substr(1,name.size()-2),custom)==WordError::Reserved);
    }
    VERIFY(makeScriptWords(L"duración",L"variante",custom)==WordError::None);
    for(int m:{0,1,2}){
        uiLanguage=m;
        VERIFY(manual(custom).find(L"// [duración] 15 s")!=wstring::npos);
        VERIFY(manual(custom).find(L"//[variante] ")!=wstring::npos);
        VERIFY(manual(custom).find(L"[target]")==wstring::npos && manual(custom).find(L"[meta]")==wstring::npos);
        for(const auto* names:{&defaultWords,static_cast<const ScriptWords*>(&custom)}){
            for(auto role:{CommentType::Target,CommentType::Alternate}){
                auto label=wstring(commentLabel(role,m,*names));
                auto raw=mark+L"// "+label+L" Test";
                VERIFY(scriptComment(View(raw).substr(mark.size()),*names).type==role);
                Projection view;view.parse(raw,{-1,-1},*names);
                VERIFY(view.text==label+L" Test" && std::is_sorted(view.source.begin(),view.source.end()));
                int pos=int(raw.find(L"Test"));
                VERIFY(view.right(view.visible(pos))==pos);
                view.parse(raw,{pos,pos},*names);
                VERIFY(view.text==raw.substr(mark.size()));
            }
        }
        if(!samples)continue;
        ScriptWords edited;
        auto dlg=CreateDialogParamW(instance,MAKEINTRESOURCEW(205),win,script::tags::proc,LPARAM(&edited));
        VERIFY(dlg && controlText(dlg)==scriptTagsLabel());
        RECT r{};GetClientRect(dlg,&r);
        auto path=L"Etiquetas"+to_wstring(m)+L".png";
        VERIFY(previewPng(path.c_str(),r.right,r.bottom,[&](HDC dc){
            RECT outer{};GetWindowRect(dlg,&outer);POINT origin{};ClientToScreen(dlg,&origin);
            rect(dc,r,pal.bg);SetViewportOrgEx(dc,outer.left-origin.x,outer.top-origin.y,nullptr);
            send(dlg,WM_PRINT,WPARAM(dc),PRF_CHILDREN|PRF_CLIENT|PRF_ERASEBKGND);
        }));
        DestroyWindow(dlg);
    }
    uiLanguage=0;
    action(New);mode(Visual);
    const auto text=mark+L"// [duración] 18 s\n// [time] 99 s\n### IRENE\nHola.";
    replaceRange({0,0},text);
    action(Guide);
    static int stage;static bool ok;
    stage=0;ok=true;
    script::tags::checkDialog=[](HWND h){
        auto save=GetDlgItem(h,IDOK);
        if(!stage){
            SetDlgItemTextW(h,101,L"meta");ok=ok && !IsWindowEnabled(save);
            SetDlgItemTextW(h,101,L"duración");SetDlgItemTextW(h,102,L"variante");
            ok=ok && controlText(GetDlgItem(h,111))==L"// [duración] 15 s";
            ok=ok && controlText(GetDlgItem(h,121))==L"//[variante] ¿Ya llegó?";
        }else{
            ok=ok && controlText(GetDlgItem(h,102))==L"variante";
            send(GetDlgItem(h,103),BM_CLICK);
            ok=ok && controlText(GetDlgItem(h,101))==L"time" && controlText(GetDlgItem(h,102))==L"alt";
        }
        ok=ok && IsWindowEnabled(save);
        if(stage!=1)PostMessageW(h,WM_COMMAND,IDOK,0);
        PostMessageW(h,WM_COMMAND,IDCANCEL,0);
    };
    action(ScriptTags);
    VERIFY(ok && cfg.scriptWords==custom && cfg.readScriptWords()==custom);
    VERIFY(doc().guide && guideScript().find(L"//[variante] ")!=wstring::npos);
    action(Close);VERIFY(doc().raw==text);
    Config reread;reread.read(cfg.file);VERIFY(reread.scriptWords==custom);
    uiLanguage=0;
    script::Plan p(text,cfg.scriptWords);
    VERIFY(p.goal==18 && p.rows[1].role==script::Note && script::report(p).find(L"18 s")!=wstring::npos);
    VERIFY(scriptComment(L"// [alt] Hola",custom).type==CommentType::Note);
    VERIFY(scriptComment(L"// [variante] Hola",custom).type==CommentType::Alternate);
    script::jump(length(text)-1);
    VERIFY(shortcut('5',false,false,true));
    auto blank=text+L"\n//[variante] ";
    VERIFY(doc().raw==blank && doc().sel.a==length(blank) && doc().sel.empty());
    VERIFY(shortcut('6',false,false,true) && doc().raw==blank);
    script::jump(length(text)-1);
    script::tools(9);
    VERIFY(doc().raw==blank && doc().sel.a==length(blank));
    for(auto c:View(L"Buenos días."))send(surface(),WM_CHAR,c,1);
    finishTyping();
    VERIFY(doc().raw==blank+L"Buenos días.");
    VERIFY(shortcut('6',false,false,true));
    VERIFY(doc().raw==text.substr(0,text.size()-5)+L"Buenos días.\n//[variante] Hola.");
    VERIFY(shortcut('6',false,false,true) && doc().raw==blank+L"Buenos días.");
    // Cycle a custom group from its last variant, preserving the spellings.
    const auto two=blank+L"Buenos días.\n// [variante] Buenas.";
    replaceRange({length(doc().raw),length(doc().raw)},L"\n// [variante] Buenas.");
    VERIFY(shortcut('6',false,false,true));
    VERIFY(doc().raw==text.substr(0,text.size()-5)+L"Buenos días.\n//[variante] Buenas.\n// [variante] Hola.");
    VERIFY(shortcut('6',false,false,true) && shortcut('6',false,false,true) && doc().raw==two);
    auto before=doc().raw;
    stage=1;script::tools(16);
    VERIFY(ok && cfg.scriptWords==custom && cfg.readScriptWords()==custom && doc().raw==before);
    stage=2;action(ScriptTags);script::tags::checkDialog=nullptr;
    VERIFY(ok && cfg.scriptWords==defaultWords && cfg.readScriptWords()==defaultWords);
    VERIFY(doc().raw==before && script::Plan(before,cfg.scriptWords).goal==99);
    VERIFY(scriptComment(L"// [variante] Hola",cfg.scriptWords).type==CommentType::Note);
    VERIFY(scriptComment(L"// [alt] Hola",cfg.scriptWords).type==CommentType::Alternate);
    while(!doc().history.undo.empty())action(Undo);
    VERIFY(doc().raw.empty() && !doc().dirty);action(Close);
    return 0;
}
static int scriptTests(int& tests,bool samples){
    auto old=uiLanguage;auto wasAuto=cfg.autosave;cfg.autosave=false;
    auto originalProfile=cfg.file;
    auto profile=files::full(L"script-guide-"+to_wstring(GetCurrentProcessId())+L".ini");
    VERIFY(GetFileAttributesW(profile.c_str())==INVALID_FILE_ATTRIBUTES);
    auto originalWords=cfg.scriptWords;
    cfg.file=profile;cfg.scriptWords=defaultWords;
    if(scriptWordTests(tests,samples))return 1;
    static int guides;
    static bool click,checked;
    guides=0;click=false;checked=true;
    quick::checkDialog=[](HWND h){
        auto box=GetDlgItem(h,quick::hideGuideId);
        if(box && IsWindowEnabled(box)){
            ++guides;
            checked=IsDlgButtonChecked(h,quick::hideGuideId)==BST_CHECKED;
            if(click)send(box,BM_CLICK);
        }
        PostMessageW(h,WM_CLOSE,0,0);
    };
    const wstring tag=wstring(scriptTag)+L"\n";
    const wstring sample=L"# El regreso\n\n## EXT. PARQUE - TARDE\n\nIrene abre el estuche.\n\nIRENE\n(en voz baja)\n¿Tú también lo oíste?\n\nLUIS\nPor eso he vuelto.\n";
    const wstring spot=L"# Anuncio\n\n// [time] 15 s\n\n| Plano | Imagen | Audio | Duración |\n| --- | --- | --- | ---: |\n"
        L"| 1 | Una estación | Un silbato | 5 s |\n| 2 | Llega el tren | Pasos | 10 s |\n";
    for(auto m:{0,1,2}){
        uiLanguage=m;
        VERIFY(wstring(viewLabel(Source))==(m==0?L"Fuente":m==1?L"Raw":L"Kikin qillqa"));
        for(auto marker:scriptTags){
            auto content=wstring(marker)+L"\n"+sample;
            script::Plan plan(content);
            VERIFY(plan.enabled && plan.scenes.size()==1 && plan.cast.size()==2 && plan.cast[0].words==4);
            VERIFY(plan.spokenWords==8 && plan.cast[1].scenes.count(0));
            script::Board scenes(plan,0);
            VERIFY(scenes.preview().find(L"también")!=wstring::npos && scenes.preview().find(L"vuelto")!=wstring::npos);
            VERIFY(plan.sides(0).find(L"==IRENE==")!=wstring::npos);
            Projection v;v.parse(content);VERIFY(v.text.find(L"qillqay:")==wstring::npos);
        }
        const wstring oldTags=tag+L"> [meta] 33 s\n> [ficha] IRENE · 2222\n> [nota] Antes\n> [rev] Cambio\n> [alt] Otra";
        script::Plan oldPlan(oldTags);
        VERIFY(oldPlan.goal==0 && oldPlan.rows[0].role==script::Note && oldPlan.cast.size()==1 && oldPlan.cast[0].card==1);
        Projection oldView;oldView.parse(oldTags);
        VERIFY(oldView.text==L"[meta] 33 s\n[ficha] IRENE · 2222\n[nota] Antes\n[rev] Cambio\n[alt] Otra");
        VERIFY(std::is_sorted(oldView.source.begin(),oldView.source.end()));
        VERIFY(script::Plan(tag+L"// [time] 11 s").goal==11);
        for(auto prefix:{L"//",L"// "})for(const auto& token:commentTags){
            for(auto label:token.label){
                auto raw=tag+prefix+label+L" Test";
                auto original=raw.substr(tag.size());
                VERIFY(scriptComment(original).type==token.type);
                Projection view;view.parse(raw);
                VERIFY(view.text==wstring(label)+L" Test");
                for(int i=0;i<length(view.text);++i)
                    VERIFY(view.source[i]==length(tag)+length(prefix)+i);
                int body=int(raw.find(L"Test"));
                VERIFY(view.visible(body)==int(view.text.find(L"Test")) && view.right(view.visible(body))==body);
                view.parse(raw,{body,body});
                VERIFY(view.text==original && view.right(0)==length(tag));
            }
        }
        auto end=length(tag)+5;
        oldView.parse(oldTags,{end,end});
        VERIFY(at(oldView.text,0,L"> [meta] 33 s\n") && oldView.right(0)==length(tag));
        const wstring arbitrary=L"[Draft] [MiXeD]\n[revision] [Ñawi]\n[REV] [scene-2]\n[alt] [time]";
        const wstring original=tag+L"//[Draft] [MiXeD]\n// [revision] [Ñawi]\n//[REV] [scene-2]\n[alt] [time]";
        Projection unchanged;unchanged.parse(original);
        VERIFY(unchanged.text==arbitrary);
        const wstring labels=tag+L"// [target] 33 s\n// [profile] IRENE · 2222\n// [nota] No imprimir\n// [custom] **literal**\n// Sin etiqueta\n// [rev] check\n// [alt] test";
        script::Plan model(labels);
        VERIFY(model.goal==0 && model.rows[0].role==script::Note && model.cast.size()==1 && model.cast[0].card==1 && model.spokenWords==0);
        VERIFY(model.rows.size()==7 && model.rows[5].role==script::Revision && model.rows[6].role==script::Alternative);
        for(auto& r:model.rows)VERIFY(script::internal(r.role));
        Projection comments;comments.parse(labels);
        VERIFY(comments.text==L"[target] 33 s\n[profile] IRENE · 2222\n[nota] No imprimir\n[custom] **literal**\nSin etiqueta\n[rev] check\n[alt] test");
        auto check=comments.text;skipCommentTags(check,0,labels,&comments);
        VERIFY(check.size()==comments.text.size() && check.find(L"[profile]")==wstring::npos && check.find(L"No imprimir")==comments.text.find(L"No imprimir"));
        check=labels;skipCommentTags(check,0,labels,nullptr);
        VERIFY(check.size()==labels.size() && check.find(L"[rev]")==wstring::npos && check.find(L"check")==labels.find(L"check"));
        wstring literal=L"// [nota] No imprimir\n//server/path\nhttps://example.com";
        comments.parse(literal);VERIFY(comments.text==literal);
        wstring code=tag+L"~~~\n// [target] 33 s\n~~~\n    // code\n//server/path\nhttps://example.com\n> [link](example.md)";
        script::Plan technical(code);
        VERIFY(!technical.goal && technical.cast.empty());
        for(auto& r:technical.rows)VERIFY(!script::internal(r.role));
        comments.parse(code);VERIFY(comments.text.find(L"// [target] 33 s")!=wstring::npos);
        auto menu=script::toolsMenu(model,0,true);
        for(auto& format:quick::scriptFormats()){
            wchar_t title[120]{};
            VERIFY(GetMenuStringW(menu,format.command,title,120,MF_BYCOMMAND)>0);
            VERIFY(title==wstring(format.name)+L"\t"+format.mark);
        }
        for(int removed:{8,11,12})VERIFY(GetMenuState(menu,removed,MF_BYCOMMAND)==UINT(-1));
        DestroyMenu(menu);
        if(samples){
            auto hook=quick::checkDialog;quick::checkDialog=nullptr;
            auto dlg=CreateDialogParamW(instance,MAKEINTRESOURCEW(201),win,quick::proc,1);
            auto box=GetDlgItem(dlg,quick::hideGuideId);
            VERIFY(box && controlText(box)==quick::hideGuideText());
            RECT r{},b{};GetClientRect(dlg,&r);GetWindowRect(box,&b);
            MapWindowPoints(nullptr,dlg,reinterpret_cast<POINT*>(&b),2);
            VERIFY(b.bottom<=r.bottom && b.right<=r.right);
            auto name=L"Formatos"+to_wstring(m)+L".png";
            VERIFY(previewPng(name.c_str(),r.right,r.bottom,[&](HDC dc){
                quick::drawScript(dc,-int(GetWindowLongPtrW(dlg,DWLP_USER)));
                int prior=SaveDC(dc);
                SetViewportOrgEx(dc,b.left,b.top,nullptr);
                send(box,WM_PRINT,WPARAM(dc),PRF_CLIENT|PRF_ERASEBKGND);
                RestoreDC(dc,prior);
            }));
            DestroyWindow(dlg);quick::checkDialog=hook;
            VERIFY(shortcut(VK_F1,false,false,false) && doc().guide && doc().mode==Reader);
            VERIFY(links::goToHeading(tx(L"Modo guion",L"Script mode",L"Guion qillqay")));
            Document example;example.raw=guideScript();
            auto filename=files::full(tx(L"Guion-ES.md",L"Script-EN.md",L"Guion-QU.md"));
            std::string bytes;
            VERIFY(!example.raw.empty() && portable::encode(example,bytes));
            VERIFY(files::save(filename,bytes,nullptr)==files::Ok);
            auto view=surface();GetClientRect(view,&r);
            auto helpName=L"Ayuda"+to_wstring(m)+L".png";
            VERIFY(previewPng(helpName.c_str(),r.right,r.bottom,[&](HDC dc){
                send(view,WM_PRINTCLIENT,WPARAM(dc),PRF_CLIENT|PRF_ERASEBKGND);
            }));
            action(Close);
        }
    }
    uiLanguage=0;
    auto commercial=tag+spot;script::Plan timed(commercial);
    VERIFY(timed.secondsAV==15 && timed.goal==15);
    action(New);mode(Visual);
    VERIFY(!cfg.hideScriptGuide());
    VERIFY(shortcut('G',false,false,true) && doc().raw==tag && guides==1 && !checked);
    click=true;
    VERIFY(shortcut(VK_F1,true,false,false) && guides==2 && !checked);
    Config opened;opened.file=profile;
    VERIFY(cfg.hideScriptGuide() && opened.hideScriptGuide());
    action(ScriptToggle);action(ScriptToggle);
    VERIFY(doc().raw==tag && guides==2);
    VERIFY(shortcut(VK_F1,true,false,false) && guides==3 && checked);
    VERIFY(!cfg.hideScriptGuide() && !opened.hideScriptGuide());
    click=false;
    action(ScriptToggle);action(ScriptToggle);
    VERIFY(doc().raw==tag && guides==4 && !checked);
    VERIFY(!shortcut('7',false,false,true) && !shortcut('8',false,false,true) && !shortcut('T',false,false,true));
    VERIFY(shortcut('1',false,false,true) && doc().raw==tag+L"## ");
    action(Undo);VERIFY(doc().raw==tag);
    replaceRange(doc().sel,L"Irene");
    VERIFY(shortcut('2',false,false,true) && doc().raw==tag+L"### IRENE");
    VERIFY(editorEnter(false) && shortcut('3',false,false,true) && doc().raw==tag+L"### IRENE\n()");
    replaceRange(doc().sel,L"en voz baja");
    VERIFY(editorEnter(false) && doc().raw==tag+L"### IRENE\n(en voz baja)\n");
    replaceRange(doc().sel,L"Hola.");
    VERIFY(editorEnter(false));
    replaceRange(doc().sel,L"corte a");
    VERIFY(shortcut('4',false,false,true) && doc().raw==tag+L"### IRENE\n(en voz baja)\nHola.\n\nCORTE A:");
    replaceRange(doc().sel,L"\n// [nota] No imprimir\n// [rev] Revisar la luz\n// [time] 18 s");
    VERIFY(script::Plan(doc().raw).goal==18);
    script::testAnswer=L"2222";
    script::tools(101);
    VERIFY(doc().raw.find(L"// [ficha] IRENE · 2222")!=wstring::npos);
    script::testAnswer=nullptr;
    auto beforeComment=doc().raw;
    replaceRange({length(doc().raw),length(doc().raw)},L"\n");
    for(auto ch:View(L"//[rev] Check [MiXeD]"))send(surface(),WM_CHAR,ch,1);
    finishTyping();
    VERIFY(doc().raw==beforeComment+L"\n//[rev] Check [MiXeD]");
    script::jump(length(tag));
    VERIFY(richText(surface()).find(L"[rev] Check [MiXeD]")!=wstring::npos);
    mode(Source);
    auto saved=doc().raw;
    for(int lang:{1,2,0}){
        changeLanguage(lang,false);
        mode(Source);VERIFY(richText(surface())==saved);
        mode(Reader);
        auto shown=richText(surface());
        VERIFY(shown.find(L"[nota] No imprimir")!=wstring::npos && shown.find(L"[ficha] IRENE")!=wstring::npos);
        VERIFY(shown.find(L"[rev] Check [MiXeD]")!=wstring::npos && shown.find(L"[rev] Revisar la luz")!=wstring::npos);
        VERIFY(shown.find(L"[time] 18 s")!=wstring::npos && doc().raw==saved);
        mode(Visual);
        VERIFY(richText(surface()).find(L"[rev] Check [MiXeD]")!=wstring::npos);
        script::testAnswer=L"3333";script::tools(101);script::testAnswer=nullptr;
        VERIFY(doc().raw.find(L"// [ficha] IRENE · 3333")!=wstring::npos);
        action(Undo);VERIFY(doc().raw==saved);
        auto list=script::peopleMenu(script::Plan(saved),true);
        VERIFY(GetMenuItemCount(list)==1 && GetMenuItemCount(GetSubMenu(list,0))==4);
        DestroyMenu(list);
    }
    mode(Reader);auto readOnly=doc().raw;
    VERIFY(shortcut('2',false,false,true) && doc().raw==readOnly);
    mode(Visual);
    while(!doc().history.undo.empty())action(Undo);
    VERIFY(doc().raw.empty());
    // Write actual Markdown one keystroke at a time in Visual. Do not
    // infer a scene from H3, or count the character's name as dialogue.
    action(ScriptToggle);
    auto writeKeys=[](View text){
        for(auto c:text)send(surface(),WM_CHAR,c,1);
        finishTyping();
    };
    writeKeys(L"# El regreso");VERIFY(editorEnter(false));
    writeKeys(L"## La estación");VERIFY(editorEnter(false));
    writeKeys(L"### Irene");VERIFY(editorEnter(false));
    writeKeys(L"Hola Luis.");VERIFY(editorEnter(false));
    writeKeys(L"### Luis");VERIFY(editorEnter(false));
    writeKeys(L"(en voz baja)");VERIFY(editorEnter(false));
    writeKeys(L"Hola Irene.");
    auto typed=tag+L"# El regreso\n## La estación\n### Irene\nHola Luis.\n\n### Luis\n(en voz baja)\nHola Irene.";
    VERIFY(doc().raw==typed);
    script::Plan direct(typed);
    VERIFY(direct.scenes.size()==1 && direct.cast.size()==2 && direct.spokenWords==4);
    VERIFY(direct.cast[0].name==L"IRENE" && direct.cast[1].scenes.count(0));
    VERIFY(direct.rows[2].role==script::Speaker && direct.rows[3].role==script::Speech);
    auto sides=direct.sides(0);script::Plan subset(sides);
    VERIFY(sides.find(L"### ==Irene==")!=wstring::npos && subset.scenes.size()==1 && subset.cast.size()==2 && subset.spokenWords==4);
    mode(Reader);VERIFY(richText(surface()).find(L"###")==wstring::npos && richText(surface()).find(L"Irene\nHola Luis.")!=wstring::npos);
    mode(Source);VERIFY(richText(surface())==typed);
    mode(Visual);
    auto previousScenes=tag+L"### ESCENA 1\n\nIRENE\nHola\n\n### INT. CASA - DÍA\n\n### Irene\nAdiós";
    script::Plan oldStyle(previousScenes);
    VERIFY(oldStyle.scenes.size()==2 && oldStyle.cast.size()==1 && oldStyle.cast[0].speeches==2);
    while(!doc().history.undo.empty())action(Undo);
    VERIFY(doc().raw.empty());
    replaceRange({0,0},sample);action(ScriptToggle);
    const auto initial=doc().raw;
    auto mark=scriptMark(initial);
    VERIFY(mark.present && mark.start==0 && initial==tag+sample);
    for(auto m:{Visual,Source,Reader,Visual,Reader,Source,Visual}){
        mode(m);auto visible=richText(surface());
        VERIFY(doc().raw==initial && (m==Source?visible==initial:visible.find(L"qillqay:")==wstring::npos));
    }
    auto patch=projection.change(initial,{0,length(projection.text)},L"");
    VERIFY(patch.range.a==mark.end);
    script::toggle();VERIFY(doc().raw==sample);
    action(Undo);VERIFY(doc().raw==initial);
    action(Undo);VERIFY(doc().raw==sample);
    action(Undo);VERIFY(doc().raw.empty());
    // A scrolled document must remain reachable through both reflows.
    wstring many;
    for(int i=0;i<24;++i)many+=sample;
    replaceRange({0,0},many,0,0);
    auto first=[](){return int(send(surface(),EM_GETFIRSTVISIBLELINE));};
    send(surface(),EM_LINESCROLL,0,46);
    VERIFY(first()>0);
    auto anchor=script::topCharacter(surface(),Visual,projection);
    action(ScriptToggle);
    VERIFY(first()>0 && abs(script::topCharacter(surface(),Visual,projection)-anchor-length(tag))<80);
    send(surface(),WM_VSCROLL,SB_TOP);
    VERIFY(first()==0 && doc().raw==tag+many);
    // Exercise the single-pane wheel path in both directions, respecting
    // the user's zero-lines and page-at-a-time settings.
    {
        RECT bounds{};GetWindowRect(surface(),&bounds);
        auto point=MAKELPARAM((bounds.left+bounds.right)/2,(bounds.top+bounds.bottom)/2);
        UINT lines=3;SystemParametersInfoW(SPI_GETWHEELSCROLLLINES,0,&lines,0);
        auto roll=[&](int delta){send(surface(),WM_MOUSEWHEEL,MAKEWPARAM(0,WORD(delta)),point);};
        auto y=[](){POINT pos{};ptr(surface(),EM_GETSCROLLPOS,0,&pos);return pos.y;};
        auto finish=[](){if(wheel::running())wheel::advance(wheel::milliseconds()+200);};
        const auto sel=selection(surface());
        roll(-WHEEL_DELTA);
        const bool animating=wheel::running();
        auto initial=y();
        if(animating){
            wheel::advance(wheel::milliseconds()+50);
            auto mid=y();finish();
            VERIFY(initial<mid && mid<y() && !wheel::running());
        }
        auto moved=y();
        VERIFY(lines?moved>0:moved==0);
        roll(WHEEL_DELTA);finish();
        VERIFY((lines?y()<moved:y()==0) && doc().raw==tag+many);
        if(animating){
            VERIFY(y()==0);
            for(int i=0;i<4;++i)roll(-WHEEL_DELTA/4);
            finish();VERIFY(y()==moved);
            roll(-WHEEL_DELTA);wheel::advance(wheel::milliseconds()+50);
            auto turning=y();roll(WHEEL_DELTA);finish();
            VERIFY(y()==turning-moved);
            roll(-WHEEL_DELTA);send(surface(),WM_VSCROLL,SB_TOP);
            VERIFY(!wheel::running() && y()==0);
            // RichEdit may update its height estimate on the first jump.
            send(surface(),WM_VSCROLL,SB_BOTTOM);
            send(surface(),WM_VSCROLL,SB_BOTTOM);
            auto limit=y();roll(-WHEEL_DELTA);finish();
            VERIFY(y()==limit && !wheel::running());
            send(surface(),WM_VSCROLL,SB_TOP);
            roll(-WHEEL_DELTA);action(New);
            VERIFY(!wheel::running() && doc().raw.empty() && y()==0);
            action(Close);
            VERIFY(doc().raw==tag+many && doc().mode==Visual);
            VERIFY(selection(surface()).a==sel.a && selection(surface()).b==sel.b);
        }
        send(surface(),WM_VSCROLL,SB_TOP);
    }
    send(surface(),EM_LINESCROLL,0,25);
    action(ScriptToggle);send(surface(),WM_VSCROLL,SB_TOP);
    VERIFY(first()==0 && doc().raw==many);
    // A script compresses blank lines. The old bottom can be outside the
    // new range when the vertical scrollbar vanishes entirely.
    RECT area{};ptr(surface(),EM_GETRECT,0,&area);
    wstring compact=L"Primera línea\n"+wstring(max(10L,(area.bottom-area.top)/px(17)),L'\n')+L"Última línea";
    mode(Source);send(surface(),WM_VSCROLL,SB_TOP);
    action(ScriptToggle);VERIFY(first()==0 && richText(surface())==tag+many);
    action(ScriptToggle);mode(Visual);
    replaceRange({0,length(many)},compact,0,0);
    send(surface(),WM_VSCROLL,SB_BOTTOM);
    VERIFY(first()>0);
    action(ScriptToggle);
    POINT pos{};ptr(surface(),EM_GETSCROLLPOS,0,&pos);
    VERIFY(first()==0 && pos.y==0 && doc().raw==tag+compact);
    mode(Source);VERIFY(richText(surface())==doc().raw);
    mode(Visual);VERIFY(first()==0);
    action(ScriptToggle);
    send(surface(),WM_VSCROLL,SB_BOTTOM);VERIFY(first()>0);
    action(Undo);VERIFY(first()==0 && doc().raw==tag+compact);
    action(Redo);
    replaceRange({0,length(compact)},L"Inicio\n\nFin");
    POINT stale{0,170};
    ptr(surface(),EM_SETSCROLLPOS,0,&stale);
    action(ScriptToggle);
    POINT actual{};ptr(surface(),EM_GETSCROLLPOS,0,&actual);
    VERIFY(first()==0 && actual.y==0 && doc().scroll.y==0);
    while(!doc().history.undo.empty())action(Undo);
    wstring normal=L"---\ntitle: Test\n---\n\n# A\n";
    replaceRange({0,0},normal);action(ScriptToggle);
    VERIFY(scriptMark(doc().raw).start==20 && richText(surface()).find(L"qillqay:")==wstring::npos);
    mode(Source);VERIFY(richText(surface())==doc().raw);
    int end=scriptMark(doc().raw).end;
    replaceRange({20,end},L"");
    VERIFY(doc().raw==normal && !scriptMark(doc().raw).present);
    action(Undo);mode(Visual);script::toggle();VERIFY(doc().raw==normal);
    replaceRange({0,length(doc().raw)},L"IRENE");action(ScriptToggle);
    VERIFY(editorEnter(false) && doc().raw.substr(scriptMark(doc().raw).end)==L"IRENE\n");
    replaceRange(doc().sel,L"Hola.");
    VERIFY(editorEnter(false) && doc().raw.substr(scriptMark(doc().raw).end)==L"IRENE\nHola.\n\n");
    auto begin=scriptMark(doc().raw).end;
    replaceRange({begin,length(doc().raw)},L"# El regreso\n// [time] 30 s\n\n## EXT. PARQUE - TARDE\n\nIrene abre el estuche.\n\n"
        L"### IRENE\n(en voz baja)\n¿Tú también lo oíste?\n\n### LUIS\nPor eso he vuelto.\n// [alt] Por eso estoy aquí.\n"
        L"\n// [ficha] LUIS · Ficha privada\n// [revisión] Revisar el sonido\n// [nota] No imprimir\n// Una nota libre\n\n"
        L"## INT. ESTACIÓN - NOCHE\n\nUn reloj se detiene.\n\n### IRENE\n¿A qué hora sale el tren?\n\n"
        L"### LUIS\nYa se ha ido.\n\nCORTE A NEGRO\n");
    auto body=doc().raw;script::Plan p(body);
    VERIFY(p.scenes.size()==2 && p.cast[1].card>=0);
    int idx=p.index(int(body.find(L"¿Tú")));
    const auto dialogueEnd=p.rows[idx].b;
    const wstring altPrefix=L"\n//[alt] ";
    for(auto m:{Visual,Source}){
        mode(m);script::jump(p.rows[idx].a+2);
        VERIFY(shortcut('5',false,false,true));
        VERIFY(doc().raw==body.substr(0,dialogueEnd)+altPrefix+body.substr(dialogueEnd));
        VERIFY(doc().sel.empty() && doc().sel.a==dialogueEnd+length(altPrefix));
        VERIFY(richText(surface()).find(L"//[alt] ")!=wstring::npos);
        const auto afterTag=doc().history.undo.size();
        writeKeys(L"¿Has oído eso?");
        VERIFY(doc().raw==body.substr(0,dialogueEnd)+altPrefix+L"¿Has oído eso?"+body.substr(dialogueEnd));
        VERIFY(shortcut('6',false,false,true));
        VERIFY(doc().raw.find(L"¿Has oído eso?\n//[alt] ¿Tú también lo oíste?")!=wstring::npos);
        // Native typing creates separate undo groups at word boundaries.
        auto edits=doc().history.undo.size()-afterTag;
        while(edits--)action(Undo);
        VERIFY(doc().raw==body.substr(0,dialogueEnd)+altPrefix+body.substr(dialogueEnd));
        action(Undo);VERIFY(doc().raw==body);
        action(Redo);VERIFY(doc().raw==body.substr(0,dialogueEnd)+altPrefix+body.substr(dialogueEnd));
        action(Undo);VERIFY(doc().raw==body);
    }
    // Alt+6 on a selected speech rotates only its consecutive nonempty
    // alternatives. Labels, blank drafts and unrelated notes stay in place.
    for(auto m:{Visual,Source}){
        mode(m);
        const wstring head=tag+L"### IRENE\n(en voz baja)\n";
        const wstring tail=L"\n// [nota] Corte\n//[alt] Aparte\n\n### LUIS\nAquí.\n//[alt] Allá.";
        auto scene=[&](View a,View b,View c){
            return head+wstring(a)+L"\n//[alt]\n// [alt] "+wstring(b)+L"\n> [alt] "+wstring(c)+tail;
        };
        const auto abc=scene(L"Primera.",L"Segunda frase.",L"¿Otra?");
        const auto bca=scene(L"Segunda frase.",L"¿Otra?",L"Primera.");
        const auto cab=scene(L"¿Otra?",L"Primera.",L"Segunda frase.");
        int start=length(head);
        replaceRange({0,length(body)},abc,start,start+length(L"Primera."));
        VERIFY(shortcut('6',false,false,true) && doc().raw==bca);
        VERIFY(doc().sel.a==start && doc().sel.b==start+length(L"Segunda frase."));
        VERIFY(shortcut('6',false,false,true) && doc().raw==cab);
        VERIFY(shortcut('6',false,false,true) && doc().raw==abc);
        action(Undo);VERIFY(doc().raw==cab);
        action(Redo);VERIFY(doc().raw==abc);
        script::jump(int(abc.find(L"¿Otra?"))+1);
        VERIFY(shortcut('6',false,false,true) && doc().raw==bca);
        VERIFY(doc().sel.empty() && doc().sel.a==start);
        VERIFY(shortcut('6',false,false,true) && doc().raw==cab);
        VERIFY(shortcut('6',false,false,true) && doc().raw==abc);
        script::jump(int(abc.find(L"Aparte")));
        VERIFY(shortcut('6',false,false,true) && doc().raw==abc);
        // One alternate, no trailing newline, caret on the active dialogue.
        script::jump(int(abc.find(L"Aquí.")));
        VERIFY(shortcut('6',false,false,true) && doc().raw==abc.substr(0,abc.find(L"Aquí."))+L"Allá.\n//[alt] Aquí.");
        VERIFY(shortcut('6',false,false,true) && doc().raw==abc);
        // Alt+5 still inserts a new draft even if a variant already exists.
        VERIFY(shortcut('5',false,false,true));
        VERIFY(doc().raw==abc.substr(0,abc.find(L"//[alt] Allá."))+L"//[alt] \n//[alt] Allá.");
        action(Undo);VERIFY(doc().raw==abc);
        replaceRange({0,length(abc)},body);
    }
    mode(Reader);script::jump(p.rows[idx].a);
    VERIFY(shortcut('5',false,false,true) && doc().raw==body);
    script::jump(int(body.find(L"Por eso he vuelto.")));
    VERIFY(shortcut('6',false,false,true) && doc().raw==body);
    mode(Visual);script::jump(p.rows[idx].a);
    VERIFY(scriptComment(L"//[alt] Frase").type==CommentType::Alternate);
    VERIFY(!scriptComment(L"//server/path"));
    VERIFY(script::moveScene(p,0,1) && doc().raw.find(L"ESTACIÓN")<doc().raw.find(L"PARQUE"));
    action(Undo);VERIFY(doc().raw==body);
    script::Plan copied(body);VERIFY(copied.sides(1).find(L"privada")==wstring::npos);
    if(samples){
        script::Board board(p,0);
        auto dialog=CreateDialogParamW(instance,MAKEINTRESOURCEW(203),win,script::boardProc,LPARAM(&board));
        VERIFY(dialog && SendDlgItemMessageW(dialog,101,LB_GETCOUNT,0,0)==2);
        VERIFY(!GetDlgItem(dialog,105));
        VERIFY(controlText(GetDlgItem(dialog,102)).find(L"vuelto")!=wstring::npos);
        DestroyWindow(dialog);
        auto path=files::full(L"Guion.md");
        std::string bytes;
        VERIFY(portable::encode(doc(),bytes) && files::save(path,bytes,nullptr)==files::Ok);
        action(New);VERIFY(openFile(path));
        VERIFY(doc().raw==body && scriptMark(doc().raw).present && richText(surface()).find(L"qillqay:")==wstring::npos);
        action(Close);
        if(doc().raw.empty())action(Close);
        VERIFY(doc().raw==body);
        auto paper=files::full(L"Guion.pdf");
        exportPdf(paper);
        VERIFY(pdf::thread && WaitForSingleObject(pdf::thread,60000)==WAIT_OBJECT_0);
        DWORD result;VERIFY(pdf::done(result));KillTimer(win,pdfTimer);
        VERIFY(result==pdf::Success && pdf::complete(paper));
        auto exportTest=[&](const wstring& name,const wstring& script){
            auto target=files::full(name);
            exportPdf(target,false,true,true,&script);
            if(!pdf::thread || WaitForSingleObject(pdf::thread,60000)!=WAIT_OBJECT_0)return false;
            DWORD status;bool done=pdf::done(status);KillTimer(win,pdfTimer);
            return done && status==pdf::Success && pdf::complete(target);
        };
        // Preview must be regenerated both when including and when removing
        // comments. Inspect the exact proof handed off to the PDF worker.
        auto review=tag+L"# El mirador\n\n## EXT. CERRO - TARDE\n\n### ANA\nSe ve el valle.\n"
            L"//[alt] Alternativa\n// [nota] Pausa breve\n// [rev] Revisar sonido\n"
            L"// [time] 15 s\n// [ficha] ANA · Guía\n// Solo equipo\n";
        auto sides=script::Plan(review).sides(0,true);
        VERIFY(sides.find(L"Alternativa")!=wstring::npos && scriptMark(sides).present);
        static int stage;
        static bool include;
        for(int pass=0;pass<2;++pass){
            stage=0;include=pass==1;
            pdf::Job job;
            job.title=L"El mirador";job.copy.raw=review;job.numbers=true;
            job.face=L"Courier New";job.size=12;job.colors=pal;
            pdf::checkOptions=[](HWND h){
                auto& v=*reinterpret_cast<pdf::Dialog*>(GetWindowLongPtrW(h,DWLP_USER));
                RECT last{},message{},save{};
                GetWindowRect(v.item(pdf::commentCheck),&last);GetWindowRect(v.item(pdf::status),&message);
                GetWindowRect(v.item(IDOK),&save);
                if(last.bottom>message.top || message.bottom>save.top ||
                   !(GetWindowLongW(v.item(pdf::commentCheck),GWL_STYLE)&WS_VISIBLE) || v.checked(pdf::commentCheck)){
                    EndDialog(h,IDCANCEL);return;
                }
                SetTimer(h,9,30000,[](HWND wnd,UINT,UINT_PTR,DWORD){EndDialog(wnd,IDCANCEL);});
                SetTimer(h,8,30,[](HWND wnd,UINT,UINT_PTR,DWORD){
                    auto& d=*reinterpret_cast<pdf::Dialog*>(GetWindowLongPtrW(wnd,DWLP_USER));
                    if(!d.ready || !d.image.w || !d.job.proof)return;
                    wstring words;
                    for(auto& page:d.job.proof->pages)for(auto& item:page)words+=item.text;
                    bool expected=stage%2==1;
                    for(auto key:{L"Alternativa",L"Pausa",L"Revisar",L"[time]",L"[ficha]",L"equipo"}){
                        if((words.find(key)!=wstring::npos)!=expected){EndDialog(wnd,IDCANCEL);return;}
                    }
                    if(words.find(L"valle")==wstring::npos || words.find(L"qillqay:")!=wstring::npos){
                        EndDialog(wnd,IDCANCEL);return;
                    }
                    if(stage<(include?1:2)){
                        ++stage;send(d.item(pdf::commentCheck),BM_CLICK);return;
                    }
                    send(wnd,WM_COMMAND,IDOK);
                });
            };
            auto accepted=pdf::options(job);pdf::checkOptions=nullptr;
            VERIFY(accepted && job.proof && job.includeComments==include && (stage==(include?1:2)));
            auto target=files::full(include?L"Con-comentarios.pdf":L"Sin-comentarios.pdf");
            job.path=target;
            VERIFY(pdf::start(std::make_unique<pdf::Job>(std::move(job))));
            VERIFY(WaitForSingleObject(pdf::thread,30000)==WAIT_OBJECT_0);
            DWORD code;VERIFY(pdf::done(code) && code==pdf::Success && pdf::complete(target));
        }
        printf("Script comments, preview and print opt-in OK.\n");
        {
            const wstring body=L"# Heading\n\nOne\nTwo\n\n* there";
            auto trailing=body+wstring(180,L'\n')+L" \n\t\n";
            auto layout=[](const wstring& source,pdf::Proof& proof){
                pdf::Job job;job.copy.raw=source;job.face=cfg.face;
                pdf::Content content;auto dc=content.measure(job.layout);
                if(!dc)return false;
                pdf::Pages pages(dc,job,proof,content);
                return pages.layout() && job.copy.raw==source && proof.pages.size()==1;
            };
            pdf::Proof clean,padded;
            VERIFY(layout(body,clean) && layout(trailing,padded));
            VERIFY(!clean.pages[0].empty() && clean.pages[0].size()==padded.pages[0].size());
            for(size_t i=0;i<clean.pages[0].size();++i){
                auto& a=clean.pages[0][i];auto& b=padded.pages[0][i];
                VERIFY(a.text==b.text && EqualRect(&a.r,&b.r));
            }
            VERIFY(exportTest(L"Fin.pdf",trailing));
        }
        VERIFY(exportTest(L"Separador.pdf",L"Antes\n\n---\n\nDespués"));
        VERIFY(exportTest(L"Versos.pdf",L"# La tarde\n\nLa luz se queda en la ventana.\nEl tren se aleja.\n\nDos hojas cruzan el andén.\nUna se queda."));
        VERIFY(exportTest(L"Personaje.pdf",copied.sides(1)));
        VERIFY(exportTest(L"Spot.pdf",commercial));
        wstring longText=body+L"\n## INT. CAFÉ - NOCHE\n\nLUIS\n(en voz baja)\n";
        for(int i=0;i<210;++i)longText+=L"Esta línea de diálogo cruza varias páginas. ";
        longText+=L"Última palabra.";
        VERIFY(exportTest(L"Largo.pdf",longText));
        mode(Reader);
        VERIFY(previewPng(L"Guion-barra.png",px(980),px(90),[&](HDC dc){
            rect(dc,{0,0,px(980),px(90)},pal.bg);drawChrome(dc,px(980),px(640),true);
        }));
        mode(Visual);
    }
    // The left pane in Visual and the right pane in Raw share a marker.
    mode(Split);
    if(!sidePane.right)activatePane(true);
    mode(Source);VERIFY(richText(surface())==body);
    VERIFY(richText(sidePane.window()).find(L"qillqay:")==wstring::npos);
    script::toggle();refreshOther();
    VERIFY(!scriptMark(doc().raw).present && richText(sidePane.window()).find(L"qillqay:")==wstring::npos);
    action(Undo);refreshOther();VERIFY(doc().raw==body && richText(surface())==body);
    mode(Split);mode(Visual);
    while(!doc().history.undo.empty())action(Undo);
    VERIFY(doc().raw.empty());action(Close);uiLanguage=old;cfg.autosave=wasAuto;
    quick::checkDialog=nullptr;
    cfg.file=originalProfile;cfg.scriptWords=originalWords;
    VERIFY(DeleteFileW(profile.c_str()));
    printf("Script mode, guide preferences, menu, legacy markers, shortcuts, scrolling, comments, dialogue and undo OK.\n");return 0;
}
int validate(){
    constexpr int monokai=themes::preset(L"monokai");
    if(!isolated && GetEnvironmentVariableW(L"QILLQAY_SCRIPT_SAMPLE",nullptr,0)){
        int tests=0;return scriptTests(tests,true);
    }
    // Optional read-only test: check points across a local HTML link in a
    // supplied note. links::external only records the URL in this build.
    if(GetEnvironmentVariableW(L"QILLQAY_LINK_HIT",nullptr,0)){
        wchar_t file[2048]{},url[2048]{};
        GetEnvironmentVariableW(L"QILLQAY_LINK_HIT",file,2048);
        GetEnvironmentVariableW(L"QILLQAY_LINK_EXPECT",url,2048);
        cfg.autosave=false;
        if(!openFile(file))return 2;
        Projection clean;clean.parse(doc().raw);
        int total=0,miss=0;
        for(auto f:clean.spans){
            if(f.style!=Link || f.inside.empty())continue;
            auto target=links::destination(doc().raw.substr(f.target.a,f.target.size()));
            auto tail=target.find_first_of(L"?#");
            if(tail==wstring::npos || !links::html(target.substr(0,tail)))continue;
            auto dest=links::pageUrl(links::resolve(target.substr(0,tail),file),target.substr(tail));
            if(dest!=url)continue;
            for(int width:{1100,1920,760,580}){
                SetWindowPos(win,nullptr,0,0,width,810,SWP_NOZORDER|SWP_NOACTIVATE);
                for(auto view:{Visual,Source,Reader}){
                    mode(view);auto w=surface();
                    auto at=[&](int raw){POINTL p{};auto pos=view==Source?raw:projection.visible(raw);send(w,EM_POSFROMCHAR,reinterpret_cast<WPARAM>(&p),pos);return p;};
                    auto first=at(f.inside.a);POINT scroll{};
                    ptr(w,EM_GETSCROLLPOS,0,&scroll);scroll.y=max(0L,scroll.y+first.y-180);
                    ptr(w,EM_SETSCROLLPOS,0,&scroll);
                    int count=0,bad=0;
                    for(int i=f.inside.a;i<f.inside.b;++i){
                        auto a=at(i),b=at(i+1);int advance=b.y==a.y && b.x>a.x?b.x-a.x:6;
                        for(int x:{1,advance/2,advance-1})for(int y:{3,10,16}){
                            auto spot=MAKELPARAM(a.x+x,a.y+y);
                            auto n=links::calls;
                            send(w,WM_LBUTTONDOWN,MK_CONTROL|MK_LBUTTON,spot);
                            send(w,WM_LBUTTONUP,MK_CONTROL,spot);
                            ++count;
                            if(links::calls!=n+1 || links::requested!=url){
                                if(bad<3)printf("miss at char %d x %d y %d calls %d\n",i-f.inside.a,x,y,links::calls-n);
                                ++bad;
                            }
                        }
                    }
                    printf("width %d mode %d samples %d misses %d\n",width,int(view),count,bad);fflush(stdout);
                    total+=count;miss+=bad;
                }
            }
        }
        printf("hits %d/%d\n",total-miss,total);
        return !total||miss?3:0;
    }
    if(GetEnvironmentVariableW(L"QILLQAY_PDF_SPEED",nullptr,0)){
        int tests=0;cfg=Config{};cfg.select(monokai);cfg.autosave=false;uiLanguage=0;appearance();
        VERIFY(openFile(files::full(L"sample.md")));
        pdf::Job sample;sample.colors=pal;sample.title=L"Sample";sample.themed=true;
        sample.copy.raw=doc().raw;sample.copy.path=doc().path;sample.copy.pictures=doc().pictures;
        sample.face=cfg.face;sample.size=cfg.fontSize;
        if(GetEnvironmentVariableW(L"QILLQAY_PDF_LONG",nullptr,0)){
            sample.copy.raw.clear();
            for(int i=0;i<10000;++i)sample.copy.raw+=L"One two **three** four five six seven eight nine ten.\n";
        }
        printf("PDF benchmark %zu UTF16 units\n",sample.copy.raw.size());
        pdf::checkOptions=[](HWND h){
            static int stage=0;
            static double visibleMs=-1;
            static LARGE_INTEGER started{},freq{};
            QueryPerformanceFrequency(&freq);QueryPerformanceCounter(&started);
            SetTimer(h,9,120000,[](HWND wnd,UINT,UINT_PTR,DWORD){EndDialog(wnd,IDCANCEL);});
            SetTimer(h,8,10,[](HWND wnd,UINT,UINT_PTR,DWORD){
                auto& v=*reinterpret_cast<pdf::Dialog*>(GetWindowLongPtrW(wnd,DWLP_USER));
                if(!v.visible || !v.image.w)return;
                if(visibleMs<0){
                    UpdateWindow(v.item(pdf::canvas));GdiFlush();
                    LARGE_INTEGER visible;QueryPerformanceCounter(&visible);
                    visibleMs=(visible.QuadPart-started.QuadPart)*1000.0/freq.QuadPart;
                }
                if(!v.ready)return;
                LARGE_INTEGER t;QueryPerformanceCounter(&t);
                printf("step %d %.1f ms page %d paper %d left %d total %.1f ms %d pages\n",stage,visibleMs,v.page,v.job.layout.paper,v.job.layout.margin[2],(t.QuadPart-started.QuadPart)*1000.0/freq.QuadPart,v.job.proof->marks.page);
                fflush(stdout);visibleMs=-1;
                QueryPerformanceCounter(&started);
                switch(stage++){
                case 0: SetDlgItemTextW(wnd,pdf::firstMargin+2,L"19");break;
                case 1: SetDlgItemTextW(wnd,pdf::firstMargin+2,L"21.5");break;
                case 2: SetDlgItemTextW(wnd,pdf::firstMargin,L"13");break;
                case 3: v.select(pdf::paperList,0);send(wnd,WM_COMMAND,MAKEWPARAM(pdf::paperList,CBN_SELCHANGE),0);break;
                case 4: v.select(pdf::paperList,4);send(wnd,WM_COMMAND,MAKEWPARAM(pdf::paperList,CBN_SELCHANGE),0);break;
                case 5: v.select(pdf::paperList,1);send(wnd,WM_COMMAND,MAKEWPARAM(pdf::paperList,CBN_SELCHANGE),0);break;
                case 6: v.select(pdf::orientationList,1);send(wnd,WM_COMMAND,MAKEWPARAM(pdf::orientationList,CBN_SELCHANGE),0);break;
                case 7: send(wnd,WM_COMMAND,pdf::next,0);break;
                case 8:
                    if(v.page!=2){EndDialog(wnd,IDCANCEL);return;}
                    SetDlgItemTextW(wnd,pdf::firstMargin,L"12");
                    v.tick();
                    for(int n=14;n<=32;++n)SetDlgItemTextW(wnd,pdf::firstMargin,to_wstring(n).c_str());
                    break;
                default:
                    if(v.page!=2 || v.job.layout.margin[0]!=320 || !v.job.proof ||
                       v.job.proof->pages.size()!=size_t(v.job.proof->marks.page)){
                        EndDialog(wnd,IDCANCEL);return;
                    }
                    send(wnd,WM_COMMAND,IDOK,0);
                }
            });
        };
        VERIFY(pdf::options(sample));pdf::checkOptions=nullptr;
        VERIFY(sample.layout.landscape && sample.layout.margin[2]==215);
        return 0;
    }
    if(GetEnvironmentVariableW(L"QILLQAY_PDF_GRID",nullptr,0)){
        int tests=0;cfg=Config{};cfg.select(monokai);cfg.autosave=false;uiLanguage=0;appearance();
        VERIFY(openFile(files::full(L"sample.md")));
        pdf::Job sample;sample.colors=pal;sample.title=L"Sample";
        sample.copy.raw=L"# Preview only\n\n"+doc().raw;
        sample.copy.path=doc().path;sample.copy.pictures=doc().pictures;
        sample.face=cfg.face;sample.size=cfg.fontSize;
        pdf::checkOptions=[](HWND h){
            static int stage=0;
            stage=0;
            SetTimer(h,9,60000,[](HWND wnd,UINT,UINT_PTR,DWORD){EndDialog(wnd,IDCANCEL);});
            SetTimer(h,8,80,[](HWND wnd,UINT,UINT_PTR,DWORD){
                auto& view=*reinterpret_cast<pdf::Dialog*>(GetWindowLongPtrW(wnd,DWLP_USER));
                if(!view.ready)return;
                if(!view.image.w || !view.job.proof || view.job.proof->marks.page<2){EndDialog(wnd,IDCANCEL);return;}
                RECT r{};GetClientRect(wnd,&r);
                auto file=L"export"+to_wstring(stage)+L".png";
                previewPng(file.c_str(),r.right,r.bottom,[&](HDC dc){
                    RECT outer{};GetWindowRect(wnd,&outer);POINT origin{};ClientToScreen(wnd,&origin);
                    SetViewportOrgEx(dc,outer.left-origin.x,outer.top-origin.y,nullptr);
                    send(wnd,WM_PRINT,reinterpret_cast<WPARAM>(dc),PRF_CHILDREN|PRF_CLIENT|PRF_ERASEBKGND);
                });
                printf("Preview %d: page %d of %d\n",stage,view.page,view.job.proof->marks.page);
                switch(stage++){
                case 0:
                    send(wnd,WM_COMMAND,pdf::next,0);
                    break;
                case 1:
                    if(view.page!=2){EndDialog(wnd,IDCANCEL);return;}
                    SetDlgItemTextW(wnd,pdf::firstMargin,L"350");
                    if(IsWindowEnabled(view.item(IDOK))){EndDialog(wnd,IDCANCEL);return;}
                    SetDlgItemTextW(wnd,pdf::firstMargin,L"23,5");
                    SetDlgItemTextW(wnd,pdf::firstMargin+1,L"15");
                    SetDlgItemTextW(wnd,pdf::firstMargin+2,L"35");
                    SetDlgItemTextW(wnd,pdf::firstMargin+3,L"9.5");
                    view.select(pdf::paperList,0);view.select(pdf::orientationList,1);
                    SendDlgItemMessageW(wnd,pdf::themeCheck,BM_CLICK,0,0);
                    SendDlgItemMessageW(wnd,pdf::numberCheck,BM_CLICK,0,0);
                    break;
                case 2:
                    if(view.page!=2){EndDialog(wnd,IDCANCEL);return;}
                    view.select(pdf::zoomList,1);
                    send(wnd,WM_COMMAND,MAKEWPARAM(pdf::zoomList,CBN_SELCHANGE),0);
                    break;
                default:
                    send(wnd,WM_COMMAND,IDOK,0);
                }
            });
        };
        VERIFY(pdf::options(sample));pdf::checkOptions=nullptr;
        VERIFY(sample.layout.paper==0 && sample.layout.landscape && sample.numbers && sample.themed);
        VERIFY(sample.layout.margin[0]==235 && sample.layout.margin[3]==95);
        VERIFY(sample.proof && sample.proof->marks.page>=2);
        sample.path=files::full(L"proof.pdf");
        cfg.file=files::full(L"pdf-"+to_wstring(GetCurrentProcessId())+L".ini");
        VERIFY(pdf::start(std::make_unique<pdf::Job>(std::move(sample))));
        VERIFY(WaitForSingleObject(pdf::thread,30000)==WAIT_OBJECT_0);
        DWORD proofResult;VERIFY(pdf::done(proofResult) && proofResult==pdf::Success);
        auto saved=pdf::Layout::load(cfg.file);
        VERIFY(saved.paper==0 && saved.landscape && saved.margin[0]==235 && saved.margin[2]==350);
        VERIFY(DeleteFileW(cfg.file.c_str()));cfg.file.clear();
        for(int i=0;i<4;++i){
            if(i==2){
                action(New);
                doc().raw=L"# Primera\n[Salta](#segunda) y [web](https://example.org/path?q=1&b=2) y [nota](./nota.md)\n\n"
                    L"| Lugar | Costo | Texto |\n|---|---:|:---:|\n";
                for(int row=0;row<72;++row)doc().raw+=L"| **Fila "+to_wstring(row)+
                    L"** | *S/19.95* | [Enlace que tiene que pasar a otra línea](https://example.org/test) |\n";
                doc().raw+=L"| Larga | uno | "+wstring(4200,L'X')+L" ENDLONG |\n\n# Segunda\n[Volver](#primera)\n";
                doc().path=files::full(L"stress.md");render();
            }
            if(i==3)userGuide(false);
            auto path=files::full(L"grid"+to_wstring(i)+L".pdf");
            exportPdf(path,i!=1,i!=1,i==2);
            VERIFY(pdf::thread && WaitForSingleObject(pdf::thread,60000)==WAIT_OBJECT_0);
            DWORD result;VERIFY(pdf::done(result));KillTimer(win,pdfTimer);
            printf("PDF %d status %lu\n",i,result);
            VERIFY(result==pdf::Success && pdf::complete(path));
        }
        return 0;
    }
    if(GetEnvironmentVariableW(L"QILLQAY_APARIENCIA",nullptr,0)){
        int tests=0;cfg=Config{};cfg.file=files::full(L"apariencia-test.ini");uiLanguage=0;
        VERIFY(GetFileAttributesW(cfg.file.c_str())==INVALID_FILE_ATTRIBUTES);
        cfg.select(monokai);appearance();render();
        themes::checkEditor=[](HWND h){
            auto s=reinterpret_cast<themes::Studio*>(GetWindowLongPtrW(h,DWLP_USER));
            RECT r{};GetClientRect(h,&r);
            previewPng(L"studio.png",r.right,r.bottom,[&](HDC dc){
                s->paint(dc);
                RECT outer{};GetWindowRect(h,&outer);POINT origin{};ClientToScreen(h,&origin);
                SetViewportOrgEx(dc,outer.left-origin.x,outer.top-origin.y,nullptr);
                send(h,WM_PRINT,reinterpret_cast<WPARAM>(dc),PRF_CHILDREN|PRF_CLIENT);
            });
            EndDialog(h,0);
        };
        action(EditTheme);themes::checkEditor=nullptr;
        VERIFY(doc().raw.empty() && cfg.current==monokai);
        quick::checkDialog=[](HWND h){PostMessageW(h,WM_CLOSE,0,0);};
        resetTestTabs();
        VERIFY(initialTab(L"100") && finishWelcome(L"100") && doc().guide && docs.size()==1);
        quick::checkDialog=nullptr;
        action(Guide);VERIFY(doc().guide && doc().mode==Reader);
        checkBackground(surface(),L"ayuda.png");
        printf("Guide %zu chars, %zu pictures\n",doc().raw.size(),doc().pictures.size());
        for(int j=0;j<2;j++){
            auto path=files::full(j?L"tema.pdf":L"blanco.pdf");
            VERIFY(GetFileAttributesW(path.c_str())==INVALID_FILE_ATTRIBUTES);
            exportPdf(path,j==1);
            VERIFY(pdf::thread && WaitForSingleObject(pdf::thread,30000)==WAIT_OBJECT_0);
            DWORD result;
            VERIFY(pdf::done(result) && result==pdf::Success);
            KillTimer(win,pdfTimer);VERIFY(pdf::complete(path));
        }
        VERIFY(DeleteFileW(cfg.file.c_str()));
        printf("UI and PDF sample OK.\n");return 0;
    }
    if(isolated)return nativePictures();
    if(GetEnvironmentVariableW(L"QILLQAY_LINK_SAMPLE",nullptr,0)){
        // Optional check using an isolated copy of a real note and its local files.
        int tests=0;
        VERIFY(openFile(L"..\\Prueba.md"));
        auto initial=doc().raw;auto path=doc().path;
        auto spans=projection.spans;
        int local=0,web=0;
        for(auto f:spans){
            if(f.style!=Link || f.inside.empty())continue;
            auto target=links::destination(initial.substr(f.target.a,f.target.size()));
            bool page=links::web(target);
            auto file=page?wstring{}:links::resolve(target,path);
            if(!page && links::type(file)!=links::Type::Text)continue;
            for(auto view:{Visual,Source,Reader}){
                mode(view);auto w=surface();
                int raw=f.inside.a+f.inside.size()/2;
                int pos=view==Source?raw:projection.visible(raw);
                POINTL p{};POINT scroll{};
                send(w,EM_POSFROMCHAR,reinterpret_cast<WPARAM>(&p),pos);
                ptr(w,EM_GETSCROLLPOS,0,&scroll);scroll.y=max(0L,scroll.y+p.y-180);
                ptr(w,EM_SETSCROLLPOS,0,&scroll);
                send(w,EM_POSFROMCHAR,reinterpret_cast<WPARAM>(&p),pos);
                auto point=MAKELPARAM(p.x+1,p.y+6);auto calls=links::calls;
                send(w,WM_LBUTTONDOWN,MK_LBUTTON|MK_CONTROL,point);
                send(w,WM_LBUTTONUP,MK_CONTROL,point);
                if(page){VERIFY(links::calls==calls+1 && links::requested==target);++web;}
                else{VERIFY(doc().path==file);action(Close);++local;}
                VERIFY(doc().path==path && doc().raw==initial && !doc().dirty);
            }
        }
        printf("Prueba.md: %d clics locales y %d destinos web verificados.\n",local,web);
        VERIFY(local && web);return 0;
    }
    if(GetEnvironmentVariableW(L"QILLQAY_IMAGE_SAMPLE",nullptr,0)){
        int tests=0;
        VERIFY(openFile(L"..\\Prueba.md") && portable::hasImages(doc()));
        for(auto span:projection.spans)if(span.style==Image && span.imageW){
            POINTL pos{};send(editor,EM_POSFROMCHAR,reinterpret_cast<WPARAM>(&pos),span.show.a);
            POINT scroll{0,max(0L,pos.y-160)};
            ptr(editor,EM_SETSCROLLPOS,0,&scroll);
            VERIFY(checkBackground(editor,L"prueba-ancho.png"));
            auto r=pictures::bounds(editor,span);
            auto clickPos=MAKELPARAM(r.left+20,r.top+20);
            send(editor,WM_LBUTTONDOWN,MK_LBUTTON,clickPos);send(editor,WM_LBUTTONUP,0,clickPos);
            VERIFY(pictures::current(editor) && checkBackground(editor,L"prueba-esquinas.png"));
            auto& input=*doc().pictures.front().bytes;
            ComPtr<IWICImagingFactory> imaging;
            VERIFY(SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&imaging))));
            for(auto option:{Compression::Balanced,Compression::Compact}){
                std::string result;
                VERIFY(images::fromBytes(imaging.Get(),input,option,result));
                printf("Muestra %d: %zu -> %zu bytes %s\n",int(option),input.size(),result.size(),images::jpeg(result)?"JPEG":"PNG");
            }
            pictures::resize(span,50);
            VERIFY(checkBackground(editor,L"prueba-medio.png"));
            action(Undo);VERIFY(!doc().dirty);
            return 0;
        }
        return 1;
    }
    wchar_t perfPath[32768]{};
    if(GetEnvironmentVariableW(L"QILLQAY_PERF",perfPath,32768))return perfTest(perfPath);
    if(GetEnvironmentVariableW(L"QILLQAY_MEDIR",nullptr,0))return measure();
    int tests=0;
    // Force the Windows 10 1507/1511 scale paths without changing any
    // machine-wide setting. Also exercise the real fallback for a null HWND.
    VERIFY(winScale::system()>0 && winScale::window(nullptr)==winScale::system());
    VERIFY(winScale::window(win)==UINT(dpi) && dpi>0);
    RECT frame{0,0,640,360};
    VERIFY(winScale::adjust(&frame,WS_OVERLAPPEDWINDOW,FALSE,0,dpi));
    VERIFY(frame.right-frame.left>=640 && frame.bottom-frame.top>=360);
    if(GetEnvironmentVariableW(L"QILLQAY_TEST_WIN10_RTM",nullptr,0)){
        const auto& f=winScale::api();
        VERIFY(!f.system && !f.window && !f.metric && !f.adjust);
        VERIFY(winScale::window(win)==winScale::system());
        RECT fallback{0,0,640,360};
        VERIFY(AdjustWindowRectEx(&fallback,WS_OVERLAPPEDWINDOW,FALSE,0));
        VERIFY(EqualRect(&frame,&fallback));
        for(int index:{SM_CXDRAG,SM_CYDRAG})
            VERIFY(winScale::metric(index,dpi)==GetSystemMetrics(index));
        printf("Windows 10 RTM simulated: system DPI, framing and drag thresholds OK.\n");
    }
    bool iconsOnly=GetEnvironmentVariableW(L"QILLQAY_ICON_TEST",nullptr,0)>0;
    if(startupIcons(tests,iconsOnly))return 1;
    if(iconsOnly)return 0;
    if(writingTests(tests))return 1;
    if(taskbarTests(tests))return 1;
    if(editingTests(tests))return 1;
    if(activationClickTests(tests))return 1;
    if(textMenuTests(tests))return 1;
    int originalLang=uiLanguage;
    {
        // Check RTF escaping, back-to-back newlines, tabs, non-BMP characters
        // and literal RTF. The editor must expose exactly the projected text.
        for(const auto& sample:{L"z",L"café\n",L"\n\n",L"# abc\n\n",L"\n\nfinal",L"**A**\n\nB\n\n\n",
            L"🌿 \t🦙 {\\rtf1\\b texto} ♯ ♭",L"\\par \\tab {\\object} \\field",L"## Título\n> cita\n- [ ] tarea"}){
            Projection test;test.parse(sample,{0,0});
            busy=true;send(editor,WM_SETREDRAW,FALSE);
            VERIFY(formato::stream(editor,test,pal,cfg.face,cfg.fontSize,7900));
            VERIFY(richText(editor)==test.text);
            send(editor,WM_SETREDRAW,TRUE);busy=false;
        }
        render();
    }
    if(GetEnvironmentVariableW(L"QILLQAY_GALERIA",nullptr,0)){
        VERIFY(previewThemes(L"Temas.png"));
    }
    {
        Config real=cfg;auto tmp=files::full(L"perfil-temas-"+to_wstring(GetCurrentProcessId())+L".ini");
        {
            Config fresh;fresh.read(tmp);
            VERIFY(fresh.current==themes::classicDark && fresh.dark());
            VERIFY(fresh.colors().bg==themes::hex(0x211B18));
            fresh.toggle();fresh.write();
            Config reopened;reopened.read(tmp);
            VERIFY(reopened.current==themes::classicLight && !reopened.dark());
            VERIFY(reopened.colors().bg==themes::hex(0xFFF9EC));
            VERIFY(DeleteFileW(tmp.c_str()));
        }
        for(bool dark:{false,true}){
            VERIFY(WritePrivateProfileStringW(L"Qillqay",L"Oscuro",dark?L"1":L"0",tmp.c_str()));
            Config legacyTheme;legacyTheme.read(tmp);
            VERIFY(legacyTheme.current==(dark?themes::classicDark:themes::classicLight));
            VERIFY(DeleteFileW(tmp.c_str()));
        }
        auto oldPath=tmp+L".prev",newPath=tmp+L".next";
        auto oldIni=std::string(legacy::section)+"\r\nIdioma=1\r\nPasteCompression=2\r\nTema="+legacy::dark+
                    "\r\n[Tema."+legacy::dark+"]\r\nAcento=98765\r\n";
        VERIFY(files::save(oldPath,oldIni,nullptr)==files::Ok);
        Config::importProfile(oldPath,newPath);Config migrated;migrated.read(newPath);
        VERIFY(uiLanguage==1 && migrated.compression()==Compression::Compact && migrated.current==themes::classicDark && migrated.colors().accent==98765);
        {
            VERIFY(!restartTest());
            using updates::rank;
            using updates::newest;
            Microsoft::WRL::Wrappers::RoInitializeWrapper runtime(RO_INIT_SINGLETHREADED);
            VERIFY(SUCCEEDED(runtime));
            VERIFY(migrated.autoUpdates());
            VERIFY(migrated.setUpdates(false) && !migrated.autoUpdates());
            Config reopened;reopened.read(newPath);
            VERIFY(!reopened.autoUpdates());
            VERIFY(reopened.setUpdates(true) && migrated.autoUpdates());
            VERIFY(updates::due(0,10) && !updates::due(100,1539) && updates::due(100,1540) && updates::due(200,100));
            VERIFY(rank(L"0.10.0")>rank(L"0.9.99") && rank(L"1.0.0")>rank(L"0.99999.99999"));
            for(auto invalid:{L"",L"1",L"0.01.2",L"2.3",L"0.25.0-rc1",L"X.Y.Z",L"1.2.3/",L"0.123456.0",L"1.2.3.4"})
                VERIFY(!rank(invalid));
            auto row=[](wstring v,wstring suffix,bool draft=false,wstring owner=L"OriginalOwner"){
                wstring base=L"https://github.com/"+owner+L"/Qillqay/releases/";
                wstring url=base+L"download/v"+v+L"/Qillqay-"+v+suffix;
                return L"{\"html_url\":\""+base+L"tag/v"+v+L"\",\"tag_name\":\"v"+v+L"\",\"draft\":"+(draft?L"true":L"false")+
                    L",\"prerelease\":true,\"published_at\":\"2026-01-01\",\"assets\":[{\"size\":500,\"state\":\"uploaded\",\"browser_download_url\":\""+url+L"\"}]}";
            };
            auto old=row(L"0.9.9",L"-Setup-x64.exe"), previewRow=row(L"0.10.0",L"-Setup-x64.exe");
            auto zip=row(L"0.10.0",L"-windows-x64.zip"),draft=row(L"1.0.0",L"-Setup-x64.exe",true);
            auto r=newest(L"["+draft+L","+previewRow+L","+old+L"]");
            VERIFY(r.number==rank(L"0.10.0") && !r.zip && r.preview);
            VERIFY(r.url()==L"https://github.com/OriginalOwner/Qillqay/releases/download/v0.10.0/Qillqay-0.10.0-Setup-x64.exe");
            auto renamed=row(L"0.11.0",L"-Setup-x64.exe",false,L"New-owner2");
            VERIFY(newest(L"["+old+L","+renamed+L"]").url()==L"https://github.com/New-owner2/Qillqay/releases/download/v0.11.0/Qillqay-0.11.0-Setup-x64.exe");
            auto mismatch=renamed;
            mismatch.replace(mismatch.rfind(L"New-owner2"),10,L"OriginalOwner");
            VERIFY(!newest(L"["+mismatch+L"]"));
            mismatch=renamed;mismatch.replace(mismatch.find(L"tag/v0.11.0"),11,L"tag/v0.12.0");
            VERIFY(!newest(L"["+mismatch+L"]"));
            for(auto owner:{L"",L"other/owner",L"user@host",L"-x",L"x--y",L"x-"})
                VERIFY(!newest(L"["+row(L"1.0.0",L"-Setup-x64.exe",false,owner)+L"]"));
            r=newest(L"["+old+L","+zip+L"]");VERIFY(r.zip && r.number==rank(L"0.10.0"));
            auto merged=zip.substr(0,zip.size()-2)+L","+previewRow.substr(previewRow.find(L"[")+1);
            r=newest(L"["+merged+L"]");VERIFY(r && !r.zip);
            VERIFY(!r.installable());
            updates::metadata(r,3,L"sha256:123");
            updates::metadata(r,3,L"sha256:"+wstring(64,L'x'));
            updates::metadata(r,updates::maxSetup+1,L"sha256:"+wstring(64,L'f'));
            VERIFY(!r.installable());
            const wstring hash=L"sha256:ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad";
            auto complete=previewRow;
            complete.replace(complete.find(L"500"),3,L"3,\"digest\":\""+hash+L"\"");
            auto exe=newest(L"["+complete+L"]");
            VERIFY(exe.installable() && exe.bytes==3 && integrity::matches("abc",exe.sha256));
            VERIFY(!integrity::matches("abd",exe.sha256) && !integrity::matches("ab",exe.sha256));
            VERIFY(updates::assetPath(L"https://release-assets.githubusercontent.com/github-production-release-asset/asset?x=123"));
            VERIFY(!updates::assetPath(L"http://release-assets.githubusercontent.com/a") &&
                   !updates::assetPath(L"https://release-assets.githubusercontent.com.example.org/a") &&
                   !updates::assetPath(L"https://release-assets.githubusercontent.com@elsewhere.com/a"));
            previewRow.replace(previewRow.rfind(L"github.com"),10,L"example.org");
            VERIFY(!newest(L"["+draft+L","+previewRow+L"]") && !newest(L"bad JSON") && !newest(L"{}"));
            auto blocked=old;blocked.replace(blocked.find(L"uploaded"),8,L"pending");
            VERIFY(!newest(L"["+blocked+L"]") && !newest(L"[]"));
            updates::running=true;updates::manual=false;updates::finish(0,LPARAM(rank(updates::current)));
            VERIFY(!updates::running && !updates::waiting);
            updates::running=true;updates::finish(0,0);
            VERIFY(!updates::running && !updates::waiting);
            printf("Qillqay update preference, frequency, JSON and download selection OK.\n");
        }
        VERIFY(welcomeDue(newPath,L"1") && !welcomeDue(newPath,L""));
        VERIFY(WritePrivateProfileStringW(L"Qillqay",L"GuiaVista",L"1",newPath.c_str()));
        VERIFY(!welcomeDue(newPath,L"1") && welcomeDue(newPath,L"2"));
        VERIFY(migrated.setCompression(Compression::Off));Config::importProfile(oldPath,newPath);
        VERIFY(migrated.compression()==Compression::Off && files::matches(oldPath,oldIni,{}));
        VERIFY(DeleteFileW(oldPath.c_str()) && DeleteFileW(newPath.c_str()));
        VERIFY(files::save(tmp,"[Qillqay]\r\nOscuro=1\r\nIdioma=2\r\nKikillan waqaychasqa=0\r\nAcento=123456\r\nPuntos=17\r\nFuente=Arial\r\n",nullptr)==files::Ok);
        cfg.read(tmp);VERIFY(cfg.dark() && cfg.current==themes::classicDark && cfg.colors().accent==123456);
        VERIFY(!cfg.autosave && cfg.fontSize==17 && cfg.face==L"Arial" && cfg.embedOnPaste());
        // First use without an INI or an opt-in dialog. No network is needed.
        {
            auto path=cfg.file;
            cfg.file=tmp+L".fresh";
            VERIFY(cfg.autoUpdates());
            updates::recordCheck();
            auto stamp=updates::lastAttempt;
            updates::lastAttempt=0;
            VERIFY(stamp && updates::lastCheck()==stamp);
            VERIFY(DeleteFileW(cfg.file.c_str()));
            updates::lastAttempt=stamp;
            VERIFY(!updates::due(updates::lastCheck(),updates::minutes()));
            updates::lastAttempt=0;
            cfg.file=path;
        }
        Config otherWindow;otherWindow.read(tmp);
        for(int lang=0;lang<3;++lang){
            uiLanguage=lang;
            auto prefs=preferencesMenu();
            VERIFY(GetMenuState(prefs,AutoUpdates,MF_BYCOMMAND)&MF_CHECKED);
            DestroyMenu(prefs);
            action(AutoUpdates);
            VERIFY(!otherWindow.autoUpdates());
            prefs=preferencesMenu();
            VERIFY(!(GetMenuState(prefs,AutoUpdates,MF_BYCOMMAND)&MF_CHECKED));
            DestroyMenu(prefs);
            VERIFY(otherWindow.setUpdates(true) && cfg.autoUpdates());
            prefs=preferencesMenu();
            VERIFY((GetMenuState(prefs,PasteEmbedded,MF_BYCOMMAND)&MF_CHECKED) &&
                   !(GetMenuState(prefs,PasteFolder,MF_BYCOMMAND)&MF_CHECKED));
            DestroyMenu(prefs);
            VERIFY(cfg.compression()==Compression::Balanced && cfg.openInTabs());
            for(int choice:{OpenInWindow,OpenInTab}){
                action(choice);prefs=preferencesMenu();
                int other=choice==OpenInWindow?OpenInTab:OpenInWindow;
                VERIFY((GetMenuState(prefs,choice,MF_BYCOMMAND)&MF_CHECKED) &&
                       !(GetMenuState(prefs,other,MF_BYCOMMAND)&MF_CHECKED));
                DestroyMenu(prefs);
                cfg.write();
                VERIFY(otherWindow.openInTabs()==(choice==OpenInTab));
            }
            for(int choice:{CompressOff,CompressCompact,CompressBalanced}){
                action(choice);prefs=preferencesMenu();
                VERIFY((GetMenuState(prefs,choice,MF_BYCOMMAND)&MF_CHECKED) &&
                       int(otherWindow.compression())==choice-CompressOff);
                DestroyMenu(prefs);
            }
            action(PasteFolder);VERIFY(!cfg.embedOnPaste() && !otherWindow.embedOnPaste());
            prefs=preferencesMenu();
            VERIFY(!(GetMenuState(prefs,PasteEmbedded,MF_BYCOMMAND)&MF_CHECKED) &&
                   (GetMenuState(prefs,PasteFolder,MF_BYCOMMAND)&MF_CHECKED));
            DestroyMenu(prefs);
            cfg.write();Config restored;restored.read(tmp);
            VERIFY(uiLanguage==lang && !restored.embedOnPaste() && !restored.autosave && restored.fontSize==17);
            action(PasteEmbedded);VERIFY(restored.embedOnPaste());
        }
        cfg.select(1);cfg.entries[cfg.current].value.p.fg=3456;uiLanguage=1;cfg.write();
        cfg.select(monokai);cfg.entries[cfg.current].value.p.bg=1234;cfg.write();
        Config check;check.read(tmp);
        VERIFY(check.current==monokai && check.dark() && uiLanguage==1 && !check.autosave && check.colors().bg==1234);
        check.toggle();VERIFY(check.current==1 && check.colors().fg==3456);
        check.select(themes::classicDark);VERIFY(check.colors().accent==123456);
        check.reset(check.current);check.write();cfg.read(tmp);
        VERIFY(!cfg.entries[cfg.current].edited() && cfg.colors().accent==themes::catalog[themes::classicDark].colors.accent);
        cfg.select(monokai);VERIFY(cfg.colors().bg==1234);
        WritePrivateProfileStringW(L"Qillqay",L"Tema",L"unknown",tmp.c_str());
        check.read(tmp);VERIFY(check.current==themes::classicDark);
        cfg=Config{};cfg.file=tmp;uiLanguage=0;appearance();
        auto text=L"# Título\n\nTexto [link](file) y \x60uno\x60\n- [ ] Item";
        replaceRange({0,0},text);
        int body=int(projection.text.find(L"Texto"));
        selectRange(editor,{body,body+4});syncLive();
        auto before=doc().raw;auto undo=doc().history.undo.size();
        auto textColor=[](int a){
            auto sel=selection(editor);selectRange(editor,{a,a+1});
            CHARFORMAT2W f{};f.cbSize=sizeof f;ptr(editor,EM_GETCHARFORMAT,SCF_SELECTION,&f);selectRange(editor,sel);
            return f.crTextColor;
        };
        for(int i=0;i<themes::size;i++){
            cfg.select(i);appearance();render(false);
            auto p=themes::catalog[i].colors;
            VERIFY(textColor(0)==p.heading);
            VERIFY(textColor(8)==p.fg);
            VERIFY(textColor(int(projection.text.find(L"link")))==p.link);
            VERIFY(textColor(int(projection.text.find(L"uno")))==p.syntax);
            VERIFY(textColor(int(projection.text.find(L"☐")))==p.mark);
            VERIFY(doc().raw==before && doc().history.undo.size()==undo);
            cfg.write();Config reloaded;reloaded.read(tmp);VERIFY(reloaded.current==i);
        }
        themes::checkDialog=[](HWND h){
            PostMessageW(h,WM_COMMAND,IDCANCEL,0);
            send(GetDlgItem(h,themes::buttonBase+themes::classicLight),BM_CLICK);
        };
        action(ThemeGallery);VERIFY(cfg.current==themes::classicLight);
        themes::checkDialog=[](HWND h){
            PostMessageW(h,WM_COMMAND,IDCANCEL,0);
            send(GetDlgItem(h,themes::buttonBase+themes::classicDark),BM_CLICK);
        };
        action(ThemeGallery);VERIFY(cfg.current==themes::classicDark);
        action(Theme);VERIFY(cfg.current==themes::classicLight);
        cfg.select(0);appearance();render(false);
        themes::checkDialog=[](HWND h){
            RECT area{};GetClientRect(h,&area);
            for(int i=0;i<themes::size;i++){
                auto w=GetDlgItem(h,themes::buttonBase+i);
                if(!w || controlText(w)!=themes::displayName(i)){EndDialog(h,-2);return;}
                RECT tile{};GetWindowRect(w,&tile);
                MapWindowPoints(nullptr,h,reinterpret_cast<POINT*>(&tile),2);
                if(tile.left<0 || tile.top<0 || tile.right>area.right || tile.bottom>area.bottom){
                    EndDialog(h,-2);return;
                }
            }
            // The button click ends the dialog itself. A queued cancel is a
            // fallback if Windows declines the click while initializing.
            PostMessageW(h,WM_COMMAND,IDCANCEL,0);
            send(GetDlgItem(h,themes::buttonBase+monokai),BM_CLICK);
        };
        action(ThemeGallery);
        VERIFY(cfg.current==monokai && pal.bg==themes::catalog[monokai].colors.bg && doc().raw==before);
        themes::checkDialog=[](HWND h){send(h,WM_COMMAND,IDCANCEL);};
        action(ThemeGallery);VERIFY(cfg.current==monokai);
        themes::checkDialog=nullptr;
        action(Theme);VERIFY(cfg.current==0);action(Theme);VERIFY(cfg.current==monokai);
        using Studio=themes::Studio;
        // Native controls, persistence, rollback and reset of both kinds of theme.
        themes::checkEditor=[](HWND h){
            auto s=reinterpret_cast<Studio*>(GetWindowLongPtrW(h,DWLP_USER));
            PostMessageW(h,WM_COMMAND,IDCANCEL,0);
            if(send(s->child(Studio::pick),CB_GETCURSEL)!=monokai)return;
            SetWindowTextW(s->child(Studio::hexBox),L"#XX");
            if(IsWindowEnabled(s->child(IDOK)))return;
            SetWindowTextW(s->child(Studio::hexBox),L"#123456");
            send(s->child(Studio::tab+1),BM_CLICK);
            SetWindowTextW(s->child(Studio::hexBox+1),L"CC8844");
            send(s->child(Studio::tab+2),BM_CLICK);
            SetWindowTextW(s->child(Studio::hexBox+2),L"#56789A");
            send(h,WM_COMMAND,IDOK);
        };
        action(EditTheme);
        VERIFY(cfg.current==monokai && pal.bg==themes::hex(0x123456) && pal.link==themes::hex(0xcc8844) &&
               pal.grid==themes::hex(0x56789a) && doc().raw==before && doc().history.undo.size()==undo);
        Config customCheck;customCheck.read(tmp);
        VERIFY(customCheck.entries[monokai].value==cfg.entries[monokai].value && customCheck.entries[monokai].edited());
        themes::checkEditor=[](HWND h){
            SetWindowTextW(GetDlgItem(h,Studio::hexBox),L"#ffffff");send(h,WM_COMMAND,IDCANCEL);
        };
        action(EditTheme);VERIFY(pal.bg==themes::hex(0x123456));
        themes::checkEditor=[](HWND h){
            PostMessageW(h,WM_COMMAND,IDCANCEL,0);
            send(GetDlgItem(h,Studio::add),BM_CLICK);
            SetWindowTextW(GetDlgItem(h,Studio::nameBox),L"Cielo • Ñawi 日");
            auto s=reinterpret_cast<Studio*>(GetWindowLongPtrW(h,DWLP_USER));
            s->draft.face=L"Georgia";s->draft.points=17;
            send(h,WM_COMMAND,IDOK);
        };
        action(EditTheme);themes::checkEditor=nullptr;
        VERIFY(cfg.current==themes::size && cfg.face==L"Georgia" && cfg.fontSize==17 && cfg.dark());
        customCheck.read(tmp);VERIFY(customCheck.current==cfg.current &&
               customCheck.entries.back().name==L"Cielo • Ñawi 日" && customCheck.fontSize==17 &&
               customCheck.entries.back().value==cfg.entries.back().value);
        action(Theme);VERIFY(!cfg.dark() && cfg.current==0);
        themes::checkDialog=[](HWND h){send(h,WM_COMMAND,3311);};
        action(ThemeGallery);themes::checkDialog=nullptr;
        VERIFY(cfg.current==themes::size);
        cfg.entries.back().value.p.fg=123;cfg.write();
        themes::checkEditor=[](HWND h){
            PostMessageW(h,WM_COMMAND,IDCANCEL,0);
            send(GetDlgItem(h,Studio::reset),BM_CLICK);send(h,WM_COMMAND,IDOK);
        };
        action(EditTheme);VERIFY(!cfg.entries.back().edited() && pal.fg==themes::catalog[monokai].colors.fg);
        cfg.select(monokai);action(EditTheme);themes::checkEditor=nullptr;
        customCheck.read(tmp);
        VERIFY(!customCheck.entries[monokai].edited() && pal.bg==themes::catalog[monokai].colors.bg &&
               customCheck.entries.back().value.p.bg==themes::hex(0x123456));
        VERIFY(doc().raw==before && doc().history.undo.size()==undo);
        ComPtr<IFileSaveDialog> saveDialog;
        VERIFY(SUCCEEDED(CoCreateInstance(CLSID_FileSaveDialog,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&saveDialog))));
        VERIFY(SUCCEEDED(pdf::configure(saveDialog.Get(),L"Test")));
        pdf::Job test;test.title=L"Sample";test.colors=pal;
        test.face=cfg.face;test.copy.raw=L"# Hello\n\n**Preview** [link](https://example.org)";
        int margin=0;
        VERIFY(pdf::parseMargin(L"17,5",margin) && margin==175);
        VERIFY(pdf::parseMargin(L"0",margin) && margin==0);
        VERIFY(!pdf::parseMargin(L"-1",margin) && !pdf::parseMargin(L"3.14",margin));
        VERIFY(!pdf::parseMargin(L".",margin) && !pdf::parseMargin(L"7a",margin));
        pdf::checkOptions=[](HWND h){
            if((GetWindowLongW(GetDlgItem(h,pdf::commentCheck),GWL_STYLE)&WS_VISIBLE) ||
               !IsDlgButtonChecked(h,pdf::linkCheck) || IsDlgButtonChecked(h,pdf::themeCheck)){
                EndDialog(h,IDCANCEL);return;
            }
            SendDlgItemMessageW(h,pdf::linkCheck,BM_CLICK,0,0);
            SendDlgItemMessageW(h,pdf::themeCheck,BM_CLICK,0,0);
            SendDlgItemMessageW(h,pdf::numberCheck,BM_CLICK,0,0);
            SetTimer(h,9,30000,[](HWND wnd,UINT,UINT_PTR,DWORD){EndDialog(wnd,IDCANCEL);});
            SetTimer(h,8,40,[](HWND wnd,UINT,UINT_PTR,DWORD){
                auto d=reinterpret_cast<pdf::Dialog*>(GetWindowLongPtrW(wnd,DWLP_USER));
                if(d->ready && d->image.w)send(wnd,WM_COMMAND,IDOK,0);
            });
        };
        VERIFY(pdf::options(test) && !test.keepLinks && test.themed && test.numbers);
        VERIFY(test.proof && test.proof->marks.page==1);
        VERIFY(test.proof->pages.size()==1 && !test.proof->pages.front().empty());
        test.proof.reset();
        pdf::checkOptions=[](HWND h){
            SetDlgItemTextW(h,pdf::firstMargin,L"999");
            SendDlgItemMessageW(h,pdf::resetMargins,BM_CLICK,0,0);
            auto d=reinterpret_cast<pdf::Dialog*>(GetWindowLongPtrW(h,DWLP_USER));
            pdf::Layout v;
            EndDialog(h,d->read(v) && v.margin[0]==170?IDCANCEL:IDOK);
        };
        VERIFY(!pdf::options(test));pdf::checkOptions=nullptr;
        printf("Theme editing, named presets, reset, PDF options OK.\n");
        VERIFY(doc().history.undo.size()==undo && doc().raw==before);
        action(Undo);VERIFY(doc().raw.empty());
        cfg=real;uiLanguage=originalLang;appearance();render();
        VERIFY(DeleteFileW(tmp.c_str()));
        printf("Galeria Win32, formatos, preferencias y migracion: OK\n");
    }
    for(int lang=0;lang<3;lang++){
        changeLanguage(lang,false);action(Guide);
        VERIFY(doc().guide && doc().mode==Reader && doc().raw.find(L"Ctrl+T")!=wstring::npos);
        VERIFY(doc().pictures.size()==2 && doc().pictures[0].bytes && !doc().pictures[0].bytes->empty());
        VERIFY(std::any_of(projection.spans.begin(),projection.spans.end(),[](const Span& f){return f.style==Image && f.imageW>0;}));
        VERIFY(std::count_if(projection.spans.begin(),projection.spans.end(),[](const Span& f){return f.style==Table;})==4);
        VERIFY(doc().raw.find(L"Ctrl+Enter")!=wstring::npos && doc().raw.find(L"F11")!=wstring::npos);
        VERIFY(doc().title()==(lang==0?L"Ayuda":lang==1?L"Help":L"Yanapay"));
        VERIFY(doc().raw.find(L"Ctrl +")!=wstring::npos && doc().raw.find(L"Ctrl+Shift+T")!=wstring::npos);
        VERIFY(doc().raw.find(L"Tawantinsuyu")!=wstring::npos);
        int anchors=0;
        for(size_t pos=0;(pos=doc().raw.find(L"](#",pos))!=wstring::npos;){
            pos+=3;auto end=doc().raw.find(L')',pos);
            VERIFY(end!=wstring::npos && links::goToHeading(doc().raw.substr(pos,end-pos)));
            ++anchors;
        }
        VERIFY(anchors==8);
        action(PluginGuide);
        VERIFY(doc().guide && selection(surface()).a==projection.visible(int(doc().raw.find(L"**Plugins**"))));
        action(Guide);VERIFY(doc().guide && selection(surface()).a==0);
        action(Close);
    }
    changeLanguage(originalLang,false);
    if(linkTests(tests))return 1;
    VERIFY(!plugins::pinned());
    auto type=[](const wstring& s){ptr(editor,EM_REPLACESEL,TRUE,s.c_str());};
    VERIFY(doc().raw.empty());
    {
        auto current=uiLanguage;
        for(int lang=0;lang<3;++lang){
            uiLanguage=lang;
            VERIFY(quick::examples().size()==12);
            quick::checkDialog=[](HWND w){PostMessageW(w,WM_CLOSE,0,0);};
            VERIFY(shortcut(VK_F1,true,false,false) && doc().raw.empty() && docs.size()==1);
            quick::checkDialog=nullptr;
            if(!lang && GetEnvironmentVariableW(L"QILLQAY_SPLIT_CAPTURE",nullptr,0))
                VERIFY(previewPng(L"guia.png",quick::width,quick::height,[](HDC dc){quick::draw(dc,96);}));
        }
        uiLanguage=current;
        Projection md;
        md.parse(L"==Lima== y `==literal==`\n===\n\\==prueba==");
        VERIFY(md.text==L"Lima y ==literal==\n===\n==prueba==" && md.spans.front().style==Highlight);
        VERIFY(formato::rtf(md,pal,cfg.face,13,7900).find("\\highlight10")!=std::string::npos);
        for(auto kind:{Source,Visual}){
            mode(kind);
            replaceRange({0,0},L"Lima",0,4);
            VERIFY(shortcut('H',true,true,false) && doc().raw==L"==Lima==");
            VERIFY(shortcut('H',true,true,false) && doc().raw==L"Lima");
            selectRange(surface(),{0,4});
            VERIFY(shortcut('U',true,false,true) && doc().raw==L"~~Lima~~");
            action(Undo);selectRange(surface(),{0,4});
            VERIFY(shortcut('K',true,true,false) && doc().raw==L"`Lima`");
            action(Undo);VERIFY(shortcut('L',true,false,false) && doc().raw==L"* Lima");
            VERIFY(shortcut('Q',true,false,false) && doc().raw==L"> Lima");
            VERIFY(shortcut('H',true,false,false) && doc().raw==L"## Lima");
            VERIFY(shortcut('H',true,false,false) && doc().raw==L"### Lima");
            VERIFY(shortcut('H',true,false,false) && doc().raw==L"Lima");
            replaceRange({0,4},L"==Lima==\nFin",3,3);
            if(kind==Visual)VERIFY(richText(surface())==doc().raw);
            mode(Reader);VERIFY(richText(surface())==L"Lima\nFin");
            selectRange(surface(),{0,3});CHARFORMAT2W style{};style.cbSize=sizeof(style);
            ptr(surface(),EM_GETCHARFORMAT,SCF_SELECTION,&style);
            VERIFY(style.crBackColor==pal.highlightBg() && style.crTextColor==pal.highlightInk());
            VERIFY(shortcut('H',true,true,false) && doc().raw==L"==Lima==\nFin");
            mode(Visual);replaceRange({0,length(doc().raw)},L"",0,0);
            doc().history=History{};doc().dirty=false;
        }
        printf("Guia Markdown, resaltado y combinaciones de teclado OK\n");
    }
    {
        // Exercise both RichEdit messages, including Shift on this test thread only.
        auto enter=[](bool shift=false){
            BYTE initial[256]{},keys[256]{};
            if(!GetKeyboardState(initial))return false;
            if(shift)keys[VK_SHIFT]=keys[VK_LSHIFT]=0x80;
            if(!SetKeyboardState(keys))return false;
            send(surface(),WM_KEYDOWN,VK_RETURN,1);
            send(surface(),WM_CHAR,'\r',1);
            bool ok=SetKeyboardState(initial)!=0;
            finishTyping();return ok;
        };
        auto place=[](const wstring& raw,int pos=-1){
            int i=pos<0?length(raw):pos;
            replaceRange({0,length(doc().raw)},raw,i,i);
        };
        VERIFY(doc().mode==Visual);
        place(L"Uno");
        VERIFY(enter() && doc().raw==L"Uno\n\n" && doc().sel.a==5);
        VERIFY(richText(editor)==doc().raw && selection(editor).a==5);
        action(Undo);VERIFY(doc().raw==L"Uno" && doc().sel.a==3);
        action(Redo);VERIFY(doc().raw==L"Uno\n\n");
        type(L"Dos");finishTyping();
        VERIFY(enter(true) && doc().raw==L"Uno\n\nDos\n" && doc().sel.a==9);
        type(L"Tres");finishTyping();
        VERIFY(doc().raw==L"Uno\n\nDos\nTres" && richText(editor)==doc().raw);
        // Check the displayed gap as well as the source, using the same
        // keyboard messages as the main loop after translation filtering.
        place(L"Primero");
        // This standalone keydown must not inherit Shift from the desktop.
        BYTE originalKeys[256]{},plainKeys[256]{};
        VERIFY(GetKeyboardState(originalKeys) && SetKeyboardState(plainKeys));
        send(editor,WM_KEYDOWN,VK_RETURN,1);
        VERIFY(SetKeyboardState(originalKeys));
        VERIFY(doc().raw==L"Primero\n\n");
        type(L"Segundo");finishTyping();
        VERIFY(enter(true));type(L"Tercero");finishTyping();
        auto topOf=[](int cp){
            POINTL p{};send(editor,EM_POSFROMCHAR,WPARAM(&p),cp);return p.y;
        };
        const auto paragraphGap=topOf(9)-topOf(0),lineGap=topOf(17)-topOf(9);
        VERIFY(lineGap>0 && paragraphGap>lineGap+lineGap/2);
        place(L"UnoDos",3);
        VERIFY(enter() && doc().raw==L"Uno\n\nDos" && doc().sel.a==5);
        action(Undo);VERIFY(enter(true) && doc().raw==L"Uno\nDos" && doc().sel.a==4);
        place(L"Uno --- Dos");selectRange(editor,{3,8});
        VERIFY(enter() && doc().raw==L"Uno\n\nDos");
        for(auto end:{L"**café**",L"[Lima](https://example.org)"}){
            wstring text=wstring(L"En ")+end;
            place(text);
            VERIFY(enter() && doc().raw==text+L"\n\n");
            action(Undo);VERIFY(enter(true) && doc().raw==text+L"\n");
        }
        place(L"---");type(L"x");finishTyping();
        VERIFY(projection.dividerCount==0 && doc().raw==L"---x");
        place(L"Antes\n\n");type(L"---");
        VERIFY(projection.dividerCount==1 && enter() && doc().raw==L"Antes\n\n---\n\n");
        VERIFY(topOf(12)-topOf(7)>lineGap+lineGap/2);
        action(Undo);VERIFY(enter(true) && doc().raw==L"Antes\n\n---\n");
        place(L"---\n\nMedio\n\n---");VERIFY(projection.dividerCount==2);
        VERIFY(enter() && doc().raw==L"---\n\nMedio\n\n---\n\n");
        place(L"## Focus mode\n\nFirst paragraph.\n\n---\n\nNext paragraph.\nOne line down.");
        action(Concentrate);
        for(auto m:{Visual,Reader,Source}){
            mode(m);auto pane=surface();auto box=tablas::areaFor(pane);
            RECT bounds{};GetClientRect(pane,&bounds);
            bool across=false;
            auto shot=m==Visual?L"rule-focus.png":m==Reader?L"rule-reader.png":L"rule-raw.png";
            if(!GetEnvironmentVariableW(L"QILLQAY_SPLIT_CAPTURE",nullptr,0))shot=nullptr;
            VERIFY(previewPng(shot,bounds.right,bounds.bottom,[&](HDC dc){
                send(pane,WM_PRINTCLIENT,WPARAM(dc),PRF_CLIENT|PRF_ERASEBKGND);
                for(int y=box.top;y<box.bottom;++y)
                    if(GetPixel(dc,box.left+px(4),y)==pal.muted && GetPixel(dc,box.right-px(4),y)==pal.muted)
                        across=true;
            }));
            VERIFY(across==(m!=Source));
        }
        mode(Visual);action(Concentrate);
        place(L"~~~\n---\n~~~",7);VERIFY(projection.dividerCount==0);
        VERIFY(enter() && doc().raw==L"~~~\n---\n\n~~~");
        place(L"---\ntitle: Uno\n---\n\nDos",14);
        VERIFY(projection.dividerCount==0);
        VERIFY(enter() && doc().raw==L"---\ntitle: Uno\n\n---\n\nDos");
        place(L"---\ntitle: Uno\n---\n\nDos");
        VERIFY(enter() && doc().raw==L"---\ntitle: Uno\n---\n\nDos\n\n");
        place(L"~~~\n- Uno\n~~~",9);
        VERIFY(enter() && doc().raw==L"~~~\n- Uno\n\n~~~");
        place(L"1. Uno");VERIFY(enter() && doc().raw==L"1. Uno\n2. ");
        place(L"- Uno");VERIFY(enter(true) && doc().raw==L"- Uno\n");
        place(L"");VERIFY(enter() && doc().raw==L"\n\n");
        VERIFY(enter() && doc().raw==L"\n\n\n\n");
        VERIFY(enter(true) && doc().raw==L"\n\n\n\n\n");
        place(L"## Encabezado");VERIFY(enter(true) && doc().raw==L"## Encabezado\n");
        place(L"## Encabezado");VERIFY(enter() && doc().raw==L"## Encabezado\n\n");
        for(wstring one:{L"* Uno",L"- [x] Uno",L"1. Uno"}){
            place(one);VERIFY(enter() && enter() && doc().raw==one+L"\n\n");
            type(L"Next");finishTyping();VERIFY(doc().raw==one+L"\n\nNext");
        }
        place(L"* ");VERIFY(enter() && doc().raw.empty());
        mode(Source);place(L"* Uno");VERIFY(enter() && enter() && doc().raw==L"* Uno\n");
        mode(Visual);
        // Check native metrics before paint. A screenshot after an overlay
        // cannot catch the large selection that RichEdit draws during input.
        auto normalEnd=[](HWND pane){
            PARAFORMAT2 pf{};pf.cbSize=sizeof pf;
            ptr(pane,EM_GETPARAFORMAT,0,&pf);
            return (pf.dwMask&PFM_SPACEAFTER) && pf.dySpaceAfter<=30;
        };
        place(L"");
        for(int i=0;i<20;++i){
            send(editor,WM_CHAR,'d',1);
            VERIFY(normalEnd(editor));
        }
        VERIFY(shortcut('A',true,false,false) && selection(editor).size()==20 && normalEnd(editor));
        POINTL start{};send(editor,EM_POSFROMCHAR,WPARAM(&start),0);
        auto point=MAKELPARAM(start.x+1,start.y+px(6));
        send(editor,WM_LBUTTONDOWN,MK_LBUTTON,point);send(editor,WM_LBUTTONUP,0,point);
        BYTE previousKeys[256]{},shiftKeys[256]{};
        VERIFY(GetKeyboardState(previousKeys));
        shiftKeys[VK_SHIFT]=0x80;VERIFY(SetKeyboardState(shiftKeys));
        bool stable=true;
        for(int i=1;i<=20;++i){
            POINTL p{};send(editor,EM_POSFROMCHAR,WPARAM(&p),i);
            auto to=MAKELPARAM(p.x,p.y+px(6));
            send(editor,WM_LBUTTONDOWN,MK_LBUTTON|MK_SHIFT,to);
            stable=stable && selection(editor).size()==i && normalEnd(editor);
            send(editor,WM_LBUTTONUP,MK_SHIFT,to);
        }
        VERIFY(SetKeyboardState(previousKeys));
        VERIFY(stable && doc().raw==wstring(20,L'd'));
        selectRange(editor,{0,0});
        send(editor,WM_LBUTTONDBLCLK,MK_LBUTTON,point);send(editor,WM_LBUTTONUP,0,point);
        VERIFY(selection(editor).size()==20 && normalEnd(editor));
        VERIFY(wheel::limits(editor).bottom==0);
        // Even without a native scrollbar, the wheel can lift the last
        // line into view. Reading the range must never reset that offset.
        auto bounds=tablas::areaFor(editor);
        int height=bounds.bottom-bounds.top;
        int step=MulDiv(30,dpi,1440)+MulDiv(viewPoints()*3,dpi,144);
        place(wstring(max(1,height*3/(4*step)),L'\n')+L"Done");
        auto limits=wheel::limits(editor);
        VERIFY(limits.normal==0 && limits.bottom>wheel::lineStep());
        auto offset=[](){POINT p{};ptr(editor,EM_GETSCROLLPOS,0,&p);return int(p.y);};
        send(editor,WM_VSCROLL,SB_BOTTOM);
        VERIFY(offset()==limits.bottom && wheel::limits(editor).bottom==limits.bottom && offset()==limits.bottom);
        send(editor,WM_VSCROLL,SB_LINEUP);VERIFY(offset()==limits.bottom-wheel::lineStep());
        send(editor,WM_VSCROLL,SB_TOP);VERIFY(offset()==0);
        // A scrollable margin is not part of the selection. Exercise the
        // actual RichEdit paint path at rest and after scrolling past EOF.
        for(int rows:{0,100}){
            wstring input=L"# Heading\n\n";
            for(int i=0;i<rows;++i)input+=L"Another line\n";
            input+=L"* there";
            place(input);
            for(auto m:{Visual,Reader}){
                mode(m);auto pane=surface();
                int n=length(projection.text);
                selectRange(pane,{n-5,rows?n-1:n});
                VERIFY(normalEnd(pane));
                send(pane,WM_VSCROLL,SB_BOTTOM);
                POINTL last{};send(pane,EM_POSFROMCHAR,WPARAM(&last),n-5);
                RECT client{};GetClientRect(pane,&client);
                bool ink=false,clear=true;
                int em=MulDiv(viewPoints(),dpi,72);
                VERIFY(last.y>=0 && last.y+3*em<client.bottom);
                VERIFY(previewPng(nullptr,client.right,client.bottom,[&](HDC dc){
                    rect(dc,client,pal.bg);
                    send(pane,WM_PRINTCLIENT,WPARAM(dc),PRF_CLIENT|PRF_ERASEBKGND);
                    for(int y=last.y;y<last.y+em;++y)
                        if(GetPixel(dc,last.x+1,y)!=pal.bg)ink=true;
                    for(int y=last.y+2*em;y<client.bottom;++y)
                        if(GetPixel(dc,last.x+1,y)!=pal.bg)clear=false;
                }));
                VERIFY(ink && clear && selection(pane).size()==(rows?4:5) && doc().raw==input);
            }
            mode(Visual);
        }
        printf("Last word selection in short and scrolled documents OK.\n");
        const wstring uneven=L"## Notes\nA\nB\n\n\n* One\n\n* Two\n\n---\nEnd"+wstring(32,L'\n');
        const wstring neat=L"## Notes\n\nA\nB\n\n* One\n* Two\n\n---\n\nEnd\n";
        place(uneven,int(uneven.find(L"End"))+1);
        auto history=doc().history.undo.size();
        auto keep=richText(editor);auto old=selection(editor);
        VERIFY(shortcut('8',true,true,false) && showMarks && richText(editor)==keep);
        VERIFY(doc().raw==uneven && selection(editor).a==old.a && history==doc().history.undo.size());
        VERIFY(shortcut('8',true,true,false) && !showMarks);
        static bool apply,previewOk;apply=false;previewOk=false;
        spacing::checkDialog=[](HWND dlg){
            HWND grid=GetDlgItem(dlg,101);
            wchar_t cell[64]{};
            ListView_GetItemText(grid,4,1,cell,64);
            previewOk=ListView_GetItemCount(grid)==5 && wstring(cell)==L"31" &&
                IsWindowEnabled(GetDlgItem(dlg,IDOK)) && !controlText(GetDlgItem(dlg,102)).empty();
            PostMessageW(dlg,WM_COMMAND,apply?IDOK:IDCANCEL,0);
        };
        int lang=uiLanguage;
        for(int l=0;l<3;l++){
            uiLanguage=l;previewOk=false;
            VERIFY(shortcut('N',true,true,false) && previewOk);
            VERIFY(doc().raw==uneven && history==doc().history.undo.size() && selection(editor).a==old.a);
            if(GetEnvironmentVariableW(L"QILLQAY_SPLIT_CAPTURE",nullptr,0)){
                spacing::Preview data(uneven);auto hook=spacing::checkDialog;spacing::checkDialog=nullptr;
                auto dlg=CreateDialogParamW(instance,MAKEINTRESOURCEW(206),win,spacing::previewProc,LPARAM(&data));
                VERIFY(dlg);
                RECT r{};GetClientRect(dlg,&r);
                auto file=L"normalize-"+to_wstring(l)+L".png";
                VERIFY(previewPng(file.c_str(),r.right,r.bottom,[&](HDC dc){
                    RECT outer{};GetWindowRect(dlg,&outer);POINT origin{};ClientToScreen(dlg,&origin);
                    rect(dc,r,pal.bg);SetViewportOrgEx(dc,outer.left-origin.x,outer.top-origin.y,nullptr);
                    send(dlg,WM_PRINT,WPARAM(dc),PRF_CHILDREN|PRF_CLIENT|PRF_ERASEBKGND);
                }));
                DestroyWindow(dlg);spacing::checkDialog=hook;
            }
        }
        uiLanguage=lang;apply=true;
        VERIFY(shortcut('N',true,true,false) && doc().raw==neat && doc().sel.a==int(neat.find(L"End"))+1);
        VERIFY(doc().history.undo.size()==history+1 && spacing::Plan(neat).edits.empty());
        action(Undo);VERIFY(doc().raw==uneven && selection(editor).a==old.a);
        action(Redo);VERIFY(doc().raw==neat);
        action(Undo);mode(Source);auto rawText=richText(surface());
        VERIFY(shortcut('N',true,true,false) && shortcut('8',true,true,false) && !showMarks);
        VERIFY(doc().raw==uneven && rawText==uneven && richText(surface())==rawText);
        mode(Reader);action(NormalizeSpacing);VERIFY(doc().raw==uneven);
        mode(Visual);spacing::checkDialog=nullptr;
        for(wstring sample:{L"---\ntitle: Q\n\n\nkey: value\n---\n\nText",
            L"~~~js\n## code\n---\n\n\nvalue\n~~~",L"    a\n\n\n    b",L"| A |\n| --- |\n| 2 |",
            L"line one  \nline two\nline three",L"<!-- Hidden\n\n\n## text\n-->",L"~~~\n\n\n",
            L"<!-- qillqay:guion -->\n## One\n### ANNA\nHello\n\n\n\n"})
            VERIFY(spacing::Plan(sample).edits.empty());
        place(L"## A\nBody\n\n* One\n* Two");
        auto noGap=topOf(2+2+1)-topOf(0);
        place(L"## A\n\nBody\n\n* One\n\n* Two");
        VERIFY(abs(topOf(6)-topOf(0)-noGap)<px(4));
        VERIFY(abs(topOf(19)-topOf(12)-lineGap)<px(4));
        printf("Spacing, compact lists, three preview languages, Cancel, Apply, undo/redo, marks and Raw OK.\n");
        mode(Source);place(L"Uno");VERIFY(enter() && doc().raw==L"Uno\n");
        mode(Visual);place(L"");
        doc().history=History{};doc().dirty=false;
        printf("Enter entre parrafos y Shift+Enter en Visual OK\n");
    }
    {
        for(int level=1;level<=6;++level){
            wstring heading=wstring(level,L'#')+L" 8. Next flavor";
            wstring prefixText=L"Un [enlace](https://example.org)\n";
            wstring initial=prefixText+L"\n"+heading+L"\nTexto";
            int pos=length(prefixText);
            replaceRange({0,0},initial,pos,pos);
            auto enter=[](){send(editor,WM_KEYDOWN,VK_RETURN,1);send(editor,WM_CHAR,'\r',1);};
            enter();remember();
            VERIFY(doc().raw==prefixText+L"\n\n\n"+heading+L"\nTexto" && doc().sel.a==pos+2);
            enter();send(editor,WM_CHAR,'X',1);finishTyping();
            VERIFY(doc().raw==prefixText+L"\n\n\n\nX\n"+heading+L"\nTexto");
            action(Undo);action(Undo);action(Undo);VERIFY(doc().raw==initial);
            int hpos=projection.visible(pos+1);selectRange(editor,{hpos,hpos});syncLive();
            enter();remember();
            VERIFY(doc().raw==prefixText+L"\n\n\n"+heading+L"\nTexto" && doc().sel.a==pos+1);
            action(Undo);action(Undo);VERIFY(doc().raw.empty());
        }
        const wstring marks=L"## Lima **verde**\n> [ave](foto.md) y *canto*\n- [ ] Salir\nFin";
        replaceRange({0,0},marks,3,3);
        VERIFY(richText(editor)==L"## Lima verde\n│ ave y canto\n☐ Salir\nFin");
        auto undo=doc().history.undo.size();
        auto oldWords=doc().words;
        auto moveTo=[](const wchar_t* word){
            int i=int(projection.text.find(word));selectRange(editor,{i,i});syncLive();
        };
        moveTo(L"ave");
        VERIFY(richText(editor)==L"Lima verde\n> [ave](foto.md) y canto\n☐ Salir\nFin");
        VERIFY(selection(editor).a==int(projection.text.find(L"ave")));
        moveTo(L" y ");
        VERIFY(richText(editor).find(L"> ave y canto")!=wstring::npos);
        moveTo(L"canto");
        VERIFY(richText(editor).find(L"> ave y *canto*")!=wstring::npos);
        moveTo(L"ave");
        VERIFY(richText(editor).find(L"> [ave](foto.md) y canto")!=wstring::npos);
        moveTo(L"Salir");
        VERIFY(richText(editor)==L"Lima verde\n│ ave y canto\n- [ ] Salir\nFin");
        moveTo(L"Fin");moveTo(L"verde");
        VERIFY(doc().raw==marks && doc().history.undo.size()==undo && projection.words()==oldWords);
        selectRange(editor,{0,1});type(L"");
        VERIFY(doc().raw==marks.substr(1));
        action(Undo);VERIFY(doc().raw==marks);
        moveTo(L"ave");int at=int(projection.text.find(L"foto.md"));
        selectRange(editor,{at,at+7});type(L"aves.md");
        VERIFY(doc().raw.find(L"[ave](aves.md)")!=wstring::npos && doc().mode==Visual);
        action(Undo);VERIFY(doc().raw==marks);
        // Ctrl+K starts in the empty label or after the selected label, in either view.
        for(auto view:{Visual,Source}){
            mode(view);
            const auto prefix=marks.substr(0,marks.size()-3);
            const int pos=int(richText(editor).find(L"Fin"));
            selectRange(editor,{pos,pos});
            VERIFY(shortcut('K',true,false,false) && doc().mode==view);
            VERIFY(doc().raw==prefix+L"[]()Fin" && selection(editor).empty());
            type(L"Lima");
            VERIFY(doc().raw==prefix+L"[Lima]()Fin");
            send(editor,WM_KEYDOWN,VK_RIGHT,1);send(editor,WM_KEYDOWN,VK_RIGHT,1);
            type(L"#lima");
            VERIFY(doc().raw==prefix+L"[Lima](#lima)Fin");
            action(Undo);action(Undo);action(Undo);VERIFY(doc().raw==marks);
            const int start=int(richText(editor).find(L"Fin"));
            selectRange(editor,{start,start+3});
            VERIFY(shortcut('K',true,false,false) && doc().mode==view);
            VERIFY(doc().raw==prefix+L"[Fin]()" && selection(editor).empty());
            type(L"lima.md");
            VERIFY(doc().raw==prefix+L"[Fin](lima.md)");
            action(Undo);action(Undo);VERIFY(doc().raw==marks);
            const int end=length(richText(editor));
            selectRange(editor,{end,end});
            type(L" [Web](https://example.org)");
            VERIFY(doc().raw==marks+L" [Web](https://example.org)");
            action(Undo);VERIFY(doc().raw==marks);
        }
        mode(Visual);
        moveTo(L"Fin");
        send(editor,WM_KEYDOWN,VK_LEFT,1);
        VERIFY(richText(editor)==L"Lima verde\n│ ave y canto\n- [ ] Salir\nFin");
        send(editor,WM_KEYDOWN,VK_RIGHT,1);
        VERIFY(richText(editor)==L"Lima verde\n│ ave y canto\n☐ Salir\nFin");
        VERIFY(doc().raw==marks && doc().history.undo.size()==undo);
        action(SelectAll);VERIFY(richText(editor)==marks);
        type(L"# Nuevo");VERIFY(doc().raw==L"# Nuevo");
        action(Undo);VERIFY(doc().raw==marks);action(Undo);VERIFY(doc().raw.empty());
        // Exercise native mouse/key messages instead of calling syncLive directly.
        const wstring original=L"# Parque de Lima\nEscuchamos **dos cantos** y un *silbido*.\n> ¿De dónde viene el sonido?\n- [ ] Revisar [audio](aves.wav)\nFinal";
        replaceRange({0,0},original,0,0);
        auto clickAt=[](int i){
            POINTL pt{};send(editor,EM_POSFROMCHAR,reinterpret_cast<WPARAM>(&pt),i);
            auto point=MAKELPARAM(pt.x+1,pt.y+3);
            send(editor,WM_LBUTTONDOWN,MK_LBUTTON,point);send(editor,WM_LBUTTONUP,0,point);
        };
        auto atWord=[](const wchar_t* word){return int(projection.text.find(word));};
        wchar_t file[MAX_PATH]{};
        bool capture=GetEnvironmentVariableW(L"QILLQAY_VISTA",file,MAX_PATH)>0;
        if(capture)VERIFY(previewEditor((wstring(file)+L"-titulo.png").c_str()));
        clickAt(atWord(L"dos")+1);
        if(capture)VERIFY(previewEditor((wstring(file)+L"-texto.png").c_str()));
        VERIFY(richText(editor)==L"Parque de Lima\nEscuchamos **dos cantos** y un silbido.\n│ ¿De dónde viene el sonido?\n☐ Revisar audio\nFinal");
        VERIFY(selection(editor).a==atWord(L"dos")+1);
        auto styleAt=[](int pos){
            auto r=selection(editor);
            selectRange(editor,{pos,pos+1});
            CHARFORMAT2W f{};f.cbSize=sizeof f;ptr(editor,EM_GETCHARFORMAT,SCF_SELECTION,&f);selectRange(editor,r);
            return f;
        };
        VERIFY(styleAt(atWord(L"**")).crTextColor==pal.muted);
        VERIFY((styleAt(atWord(L"dos")).dwEffects&CFE_BOLD)!=0);
        VERIFY((styleAt(atWord(L"silbido")).dwEffects&CFE_ITALIC)!=0);
        VERIFY(styleAt(atWord(L"Parque")).yHeight>cfg.fontSize*20);
        clickAt(atWord(L"Parque")+2);
        VERIFY(richText(editor).find(L"# Parque de Lima\nEscuchamos dos cantos y un silbido.")==0);
        VERIFY(selection(editor).a==atWord(L"Parque")+2);
        VERIFY(styleAt(0).crTextColor==pal.muted && styleAt(2).crTextColor==pal.heading);
        send(editor,WM_KEYDOWN,VK_HOME,1);send(editor,WM_CHAR,'#',1);
        VERIFY(doc().raw==L"#"+original);
        send(editor,WM_KEYDOWN,VK_DOWN,1);
        VERIFY(richText(editor).find(L"Parque de Lima\nEscuchamos dos cantos y un silbido.")==0);
        VERIFY(styleAt(0).yHeight==(cfg.fontSize+6)*20);
        send(editor,WM_KEYDOWN,VK_UP,1);
        VERIFY(richText(editor).find(L"## Parque")==0);
        action(Undo);VERIFY(doc().raw==original);
        clickAt(atWord(L"☐"));
        VERIFY(doc().raw.find(L"- [x] Revisar")!=wstring::npos);
        clickAt(atWord(L"[x]")+1);
        VERIFY(doc().raw==original);
        auto from=atWord(L"Parque")+2,to=atWord(L"silbido")+2;
        selectRange(editor,{from,to});syncLive();
        VERIFY(richText(editor).find(L"# Parque de Lima\nEscuchamos **dos cantos** y un *silbido*.")==0);
        VERIFY(selection(editor).a==atWord(L"Parque")+2 && selection(editor).b==atWord(L"silbido")+2);
        selectRange(editor,{0,0});syncLive();
        VERIFY(doc().raw==original);
        mode(Reader);VERIFY(richText(preview).find(L"Parque de Lima\nEscuchamos dos cantos")==0);
        mode(Visual);VERIFY(richText(editor).find(L"# Parque de Lima\nEscuchamos dos cantos")==0);
        action(Undo);action(Undo);action(Undo);
        VERIFY(doc().raw.empty());
        printf("Vista en vivo, edicion y navegacion Win32: OK\n");
    }
    {
        type(L"**Frase**");finishTyping();
        VERIFY(richText(editor)==L"Frase" && doc().raw==L"**Frase**");
        selectRange(editor,{1,1});syncLive();VERIFY(richText(editor)==doc().raw);
        selectRange(editor,{2,7});type(L"árbol");finishTyping();
        VERIFY(doc().raw==L"**árbol**" && selection(editor).a==7);
        mode(Source);selectRange(editor,{2,7});mode(Split);
        VERIFY(richText(editor)==doc().raw && richText(preview)==L"árbol" && selection(editor).a==2 && selection(editor).b==7);
        type(L"perú");finishTyping();refreshOther();
        VERIFY(doc().raw==L"**perú**" && richText(preview)==L"perú");
        mode(Split);VERIFY(richText(editor)==L"**perú**");
        action(Undo);action(Undo);action(Undo);VERIFY(doc().raw.empty());mode(Visual);
    }
    {
        // Reuse the native preview, then invalidate it by editing in each
        // writable mode. Switch immediately, before the debounce timer fires.
        type(L"# Lima\r\n**Aves** y [fauna](uno.md)");
        mode(Source);mode(Split);
        VERIFY(sidePane.open() && sidePane.mode==Reader && doc().mode==Source);
        VERIFY(richText(preview)==L"Lima\nAves y fauna");
        selectRange(editor,{2,6});mode(Split);mode(Reader);
        VERIFY(selection(preview).a==0 && selection(preview).b==4);
        mode(Source);mode(Split);
        VERIFY(selection(editor).a==2 && selection(editor).b==6);
        type(L"Surco");VERIFY(sidePane.stale);
        mode(Split);mode(Reader);VERIFY(richText(preview)==L"Surco\nAves y fauna");
        mode(Source);selectRange(editor,{2,7});type(L"Costa");
        mode(Reader);VERIFY(richText(preview)==L"Costa\nAves y fauna");
        mode(Visual);selectRange(editor,{2,7});type(L"Monte");
        mode(Reader);VERIFY(richText(preview)==L"Monte\nAves y fauna");
        mode(Visual);action(Undo);mode(Split);VERIFY(richText(preview)==L"Costa\nAves y fauna");
        mode(Split);mode(Reader);action(New);type(L"**Segunda**");mode(Reader);
        VERIFY(richText(preview)==L"Segunda");
        mode(Visual);action(Undo);action(Close);
        VERIFY(doc().mode==Reader && richText(preview)==L"Costa\nAves y fauna");
        mode(Visual);action(Undo);action(Undo);action(Undo);VERIFY(doc().raw.empty());
        auto verifyDoc=[](){
            remember();
            Projection oracle;oracle.parse(doc().raw,doc().sel);
            return projection.text==oracle.text && richText(editor)==oracle.text &&
                   projection.source==oracle.source && projection.words()==oracle.words();
        };
        type(L"**azul**\r\n- [ ] verde\r\n# Rojo");selectRange(editor,{1,1});syncLive();
        for(wchar_t ch:wstring(L"Árbol rojo ")){send(editor,WM_CHAR,ch,1);VERIFY(verifyDoc());}
        send(editor,WM_CHAR,VK_BACK,1);VERIFY(verifyDoc());
        type(L"uno\r\ndos");finishTyping();VERIFY(verifyDoc());
        action(SelectAll);type(L"~~~\r\n**texto**\r\n~~~\r\n# Fin");finishTyping();VERIFY(verifyDoc());
        selectRange(editor,{0,1});type(L" ");finishTyping();VERIFY(verifyDoc());
        action(SelectAll);type(L"");mode(Visual);
        VERIFY(doc().raw.empty());
        doc().history=History{};doc().dirty=false;
        printf("Cache, cambios de pestana e integridad tras edicion: OK\n");
    }
    {
        const wstring sample=L"## Título 🌿\n- [ ] Algo **azul**\n> [guía](aves.md)\n~~~\n# literal\n~~~\nLínea final\n"
                            +wstring(8192,L'a')+L"\n";
        replaceRange({0,0},sample,3,3);
        auto compare=[&](bool live){
            Projection ref;ref.parse(sample,live?doc().sel:Range{-1,-1});
            auto sel=selection(surface());
            return doc().raw==sample && projection.text==ref.text && projection.source==ref.source &&
                richText(surface())==ref.text && projection.words()==ref.words() &&
                sel.a==ref.visible(doc().sel.a) && sel.b==ref.visible(doc().sel.b) &&
                bool(GetWindowLongW(surface(),GWL_STYLE)&ES_READONLY)!=live;
        };
        auto count=doc().history.undo.size();
        mode(Source);mode(Reader);auto pane=preview;auto rawPane=editor;
        for(int k=0;k<4;++k){
            for(auto key:{L"Título",L"azul",L"guía",L"literal",L"Línea",L""}){
                int pos=*key?int(projection.text.find(key)):length(projection.text);
                VERIFY(pos>=0);
                selectRange(preview,{pos,pos+(*key?2:0)});
                mode(Visual);VERIFY(compare(true) && editor==pane && displayed.parkedSource);
                mode(Reader);VERIFY(compare(false) && preview==pane && displayed.source);
            }
        }
        VERIFY(doc().history.undo.size()==count);
        mode(Visual);mode(Source);
        VERIFY(editor==rawPane && richText(editor)==sample && displayed.source);
        VERIFY(displayed.clean && displayed.reusable() && preview==pane);
        mode(Split);VERIFY(richText(preview)==sidePane.view.text && richText(editor)==sample);
        mode(Split);mode(Reader);mode(Visual);mode(Source);
        VERIFY(displayed.clean && displayed.reusable() && preview==pane && richText(preview)==projection.text);
        VERIFY(richText(editor)==sample && !(GetWindowLongW(editor,GWL_STYLE)&ES_READONLY));
        mode(Reader);selectRange(preview,{0,18});mode(Visual);
        VERIFY(compare(true) && projection.live.b>lineEnd(sample,0));
        mode(Reader);VERIFY(compare(false));
        selectRange(preview,{0,0});mode(Visual);
        auto at=int(projection.text.find(L"Título"));
        selectRange(editor,{at,at});send(editor,WM_CHAR,L'X',1);
        VERIFY(!displayed.parkedSource && doc().raw==L"## X"+sample.substr(3));
        mode(Reader);VERIFY(richText(preview).find(L"XTítulo")==0);
        mode(Source);VERIFY(richText(editor)==doc().raw);
        action(Undo);VERIFY(doc().raw==sample);
        mode(Reader);mode(Visual);action(Undo);VERIFY(doc().raw.empty());
        doc().history=History{};doc().dirty=false;
        printf("Lectura y Visual: texto, seleccion, modo, historial y cache OK\n");
    }
    // Exercise every pair of modes and both independent RichEdit scroll bars.
    {
        auto pathA=files::full(L"panel-A-"+to_wstring(GetCurrentProcessId())+L".md");
        auto pathB=files::full(L"panel-B-"+to_wstring(GetCurrentProcessId())+L".md");
        std::string a="# Observaciones\n\n**Lima** y el canto de las aves.\n\n";
        for(int i=1;i<=160;++i)a+="Registro "+std::to_string(i)+"\n";
        std::string b="# Notas de campo\n\n- [ ] Revisar el audio\n- [x] Ordenar las fotos\n";
        VERIFY(files::save(pathA,a,nullptr)==files::Ok && files::save(pathB,b,nullptr)==files::Ok);
        VERIFY(openFile(pathA) && docs.size()==1);
        mode(Visual);mode(Split);
        VERIFY(sidePane.open() && sidePane.index==active && doc().mode==Visual && sidePane.mode==Reader);
        auto hasButton=[](int id){
            return std::any_of(hits.begin(),hits.end(),[&](const Hit& h){return h.id==id;});
        };
        auto toolbar=[&](int width){
            HDC dc=CreateCompatibleDC(nullptr);
            drawChrome(dc,width,px(640),true);DeleteDC(dc);
            for(size_t i=0;i<hits.size();++i){
                auto r=hits[i].r;
                bool zoom=hits[i].id==ZoomIn || hits[i].id==ZoomOut || hits[i].id==ResetZoom;
                if(zoom?(r.top<px(610) || r.bottom>px(640)):r.bottom>areaY)return false;
                if(r.left<0 || r.right>width || r.left>=r.right || r.top>=r.bottom)return false;
                if(hitAt({(r.left+r.right)/2,(r.top+r.bottom)/2})!=hits[i].id)return false;
                for(size_t j=0;j<i;++j){
                    RECT overlap{};
                    if(!IntersectRect(&overlap,&r,&hits[j].r))continue;
                    // A tab contains just its own close button.
                    if(hits[j].id<TabStart || hits[i].id!=hits[j].id+1000)return false;
                }
            }
            if(!hasButton(ModeStart+Split) || hasButton(PaneNext)!=sidePane.open())return false;
            if(sidePane.open()){
                bool compact=width<px(1010);
                for(int side=0;side<2;side++){
                    if(hasButton(ViewMenu+side)!=compact || !hasButton(PaneNew+side))return false;
                    for(auto v:{Visual,Source,Reader})
                        if(hasButton(PaneView+4*side+v)==compact)return false;
                }
            }else if(!hasButton(New) || !hasButton(ModeStart+Reader))return false;
            return true;
        };
        auto captureBar=[](const wchar_t* name,int width,bool light){
            if(!GetEnvironmentVariableW(L"QILLQAY_SPLIT_CAPTURE",nullptr,0))return true;
            auto prior=pal;
            if(light){auto theme=cfg;theme.select(themes::classicLight);pal=theme.colors();}
            bool ok=previewPng(name,width,px(90),[&](HDC dc){
                rect(dc,{0,0,width,px(90)},pal.bg);
                drawChrome(dc,width,px(640),true);
            });
            pal=prior;return ok;
        };
        VERIFY(areaY==px(90) && toolbar(px(1920)) && !hasButton(PanePick) && !hasButton(PanePick+1));
        // The arrow and key label must operate the same, single F6 button.
        for(int offset:{155,124}){
            int x=px(1920)-px(offset);
            VERIFY(hitAt({x,px(65)})==PaneNext);
            send(win,WM_LBUTTONUP,0,MAKELPARAM(x,px(65)));
            VERIFY(sidePane.right==(offset==155));
        }
        action(Find);
        VERIFY(toolbar(px(650)) && hasButton(ReplaceOne) && hasButton(ReplaceAll));
        action(PaneNext);
        VERIFY(doc().mode==Reader && toolbar(px(650)) && hasButton(Next) && !hasButton(ReplaceOne) && !hasButton(ReplaceAll));
        VERIFY(!(GetWindowLongW(replaceBox,GWL_STYLE)&WS_VISIBLE));
        action(PaneNext);
        VERIFY(GetWindowLongW(replaceBox,GWL_STYLE)&WS_VISIBLE);
        action(HideFind);VERIFY(areaY==px(90));
        auto matches=[](HWND w,Mode kind,const Document& file,Range where){
            Projection ref;
            if(kind!=Source)ref.parse(file.raw,kind==Visual?where:Range{-1,-1});
            return bool(GetWindowLongW(w,GWL_STYLE)&ES_READONLY)==(kind==Reader) &&
                richText(w)==(kind==Source?file.raw:ref.text);
        };
        for(auto l:{Visual,Source,Reader})for(auto r:{Reader,Source,Visual}){
            action(PaneView+l);action(PaneView+4+r);
            VERIFY(sidePane.right && sidePane.mode==l && doc().mode==r);
            VERIFY(matches(editor,l,doc(),sidePane.sel) && matches(preview,r,doc(),doc().sel));
            auto first=[](HWND w){return send(w,EM_GETFIRSTVISIBLELINE);};
            auto rightLine=first(preview);auto leftLine=first(editor);
            send(editor,EM_LINESCROLL,0,3);
            VERIFY(first(editor)>leftLine && first(preview)==rightLine);
            leftLine=first(editor);send(preview,EM_LINESCROLL,0,5);
            VERIFY(first(preview)>rightLine && first(editor)==leftLine);
            send(editor,EM_LINESCROLL,0,-500);send(preview,EM_LINESCROLL,0,-500);
            VERIFY(keyDown(VK_F6) && !sidePane.right && surface()==editor);
        }
        // A click in the inactive pane's margin must not change panes.
        auto margin=MAKELPARAM(tablas::areaFor(preview).left-1,px(38));
        send(preview,WM_LBUTTONDOWN,MK_LBUTTON,margin);send(preview,WM_LBUTTONUP,0,margin);
        VERIFY(!sidePane.right && surface()==editor);
        // Use real child messages as well as direct command dispatch. A
        // click selects the correct document even with the parent hidden.
        send(preview,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(px(54),px(38)));
        send(preview,WM_LBUTTONUP,0,MAKELPARAM(px(54),px(38)));
        VERIFY(sidePane.right && surface()==preview);
        send(editor,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(px(54),px(38)));
        send(editor,WM_LBUTTONUP,0,MAKELPARAM(px(54),px(38)));
        VERIFY(!sidePane.right && surface()==editor);
        action(PaneView+Visual);action(PaneView+4+Visual);
        selectRange(preview,{4,4});syncLive();
        auto rightCursor=selection(preview);
        send(preview,EM_LINESCROLL,0,40);
        auto savedFirst=send(preview,EM_GETFIRSTVISIBLELINE);
        action(PaneNext);
        selectRange(editor,{2,2});syncLive();
        send(editor,WM_CHAR,'X',1);
        VERIFY(sidePane.stale && doc().raw.find(L"# XObservaciones")==0);
        // Changing focus before the debounce timer must flush pending edits.
        action(PaneNext);VERIFY(!sidePane.stale && sidePane.right && selection(preview).a==rightCursor.a+1);
        VERIFY(send(preview,EM_GETFIRSTVISIBLELINE)==savedFirst && richText(preview).find(L"# XObservaciones")==0);
        send(preview,WM_CHAR,'Y',1);
        VERIFY(doc().raw.find(L"# XObYservaciones")==0);
        action(PaneNext);VERIFY(richText(editor).find(L"# XObYservaciones")==0);
        action(Undo);VERIFY(doc().raw.find(L"# XObservaciones")==0 && richText(preview).find(L"# XObservaciones")==0);
        action(Redo);VERIFY(doc().raw.find(L"# XObYservaciones")==0);
        action(PaneView+4+Source);
        selectRange(preview,{2,6});ptr(preview,EM_REPLACESEL,TRUE,L"C");
        send(win,WM_TIMER,peerTimer);VERIFY(!sidePane.stale && richText(editor).find(L"# Cservaciones")==0);
        action(PaneView+Reader);
        auto protectedText=doc().raw;send(editor,WM_CHAR,'!',1);action(Undo);
        VERIFY(doc().raw==protectedText && richText(editor).find(L"Cservaciones")==0);
        action(PaneView+4+Visual);
        VERIFY(openFile(pathB) && docs.size()==2 && doc().path==pathB && sidePane.file().path==pathA);
        VERIFY(richText(editor).find(L"Cservaciones")==0 && richText(preview).find(L"# Notas")==0);
        selectRange(preview,{2,2});send(preview,WM_CHAR,'Z',1);
        VERIFY(doc().raw.find(L"# ZNotas")==0 && sidePane.file().raw==protectedText && !sidePane.stale);
        action(PaneView+Visual);
        VERIFY(doc().path==pathA && doc().raw==protectedText && sidePane.file().path==pathB);
        action(PaneView+Source);
        selectRange(editor,{2,2});send(editor,WM_CHAR,'A',1);
        VERIFY(doc().raw.find(L"# ACservaciones")==0 && richText(preview).find(L"# ZNotas")==0);
        std::string savedA,savedB;
        cfg.autosave=true;
        doc().changed=sidePane.file().changed=GetTickCount64()-3000;autosave();
        VERIFY(!doc().dirty && !sidePane.file().dirty && files::read(pathA,savedA) && files::read(pathB,savedB));
        a.replace(2,2,"AC");b.insert(2,"Z");
        VERIFY(savedA==a && savedB==b);
        if(GetEnvironmentVariableW(L"QILLQAY_SPLIT_CAPTURE",nullptr,0)){
            RECT bounds{};GetClientRect(win,&bounds);
            VERIFY(previewPng(L"paneles.png",bounds.right,bounds.bottom,[&](HDC dc){
                rect(dc,bounds,pal.bg);drawChrome(dc,bounds.right,bounds.bottom,true);
                drawChrome(dc,bounds.right,bounds.bottom,false);
                for(auto w:{editor,preview}){
                    RECT c{};GetWindowRect(w,&c);MapWindowPoints(nullptr,win,reinterpret_cast<POINT*>(&c),2);
                    auto state=SaveDC(dc);SetViewportOrgEx(dc,c.left,c.top,nullptr);
                    send(w,WM_PRINTCLIENT,reinterpret_cast<WPARAM>(dc),PRF_CLIENT|PRF_ERASEBKGND);
                    RestoreDC(dc,state);
                }
                rect(dc,{bounds.right/2,areaY,bounds.right/2+1,areaY+areaH},pal.border);
            }));
        }
        // Dispatch mouse clicks through the real button rectangles. A close
        // on the opposite strip must leave the foreground tab and focus alone.
        auto clickTab=[](int id,UINT message=WM_LBUTTONUP,int width=0){
            RECT bounds{};GetClientRect(win,&bounds);
            if(!width)width=bounds.right;
            HDC dc=CreateCompatibleDC(nullptr);
            drawChrome(dc,width,bounds.bottom,true);DeleteDC(dc);
            for(const auto& h:hits)if(h.id==id){
                int x=(h.r.left+h.r.right)/2,y=(h.r.top+h.r.bottom)/2;
                if(hitAt({x,y})!=id || y>=px(42))return false;
                bool right=id==PaneNew+1 || id>=RightTab;
                if((x>=width/2)!=right || x>=width-px(155))return false;
                send(win,message,0,MAKELPARAM(x,y));return true;
            }
            return false;
        };
        int ia=openIndex(pathA),ib=openIndex(pathB);
        VERIFY(groups[0].tabs.size()==1 && groups[1].tabs.size()==2);
        selectRange(editor,{9,12});send(editor,EM_LINESCROLL,0,34);
        auto leftTop=send(editor,EM_GETFIRSTVISIBLELINE);
        VERIFY(leftTop>0 && clickTab(PaneNew+1,WM_LBUTTONUP,px(650)));
        VERIFY(sidePane.right && docs.size()==3 && groups[1].tabs.size()==3 && groups[0].tabs.size()==1);
        int blankRight=active;
        VERIFY(clickTab(PaneNew,WM_LBUTTONUP,px(650)));
        int blankLeft=active;
        VERIFY(!sidePane.right && blankLeft!=blankRight && sidePane.index==blankRight && groups[0].tabs.size()==2);
        VERIFY(doc().draft && sidePane.file().draft && doc().title()!=sidePane.file().title());
        VERIFY(toolbar(px(650)) && hasButton(PanePick) && hasButton(PanePick+1));
        int savedDpi=dpi,savedLang=uiLanguage;
        for(int scale:{96,120,144,192}){
            dpi=scale;areaY=px(90);
            for(int lang=0;lang<3;++lang){
                uiLanguage=lang;
                for(int w:{630,650,760,960,1009,1010,1080,1120,1280,1366,1440,1536,1920})
                    VERIFY(toolbar(px(w)));
            }
        }
        uiLanguage=savedLang;dpi=savedDpi;areaY=px(90);
        VERIFY(captureBar(L"estrecha.png",px(650),true));
        VERIFY(captureBar(L"ancha.png",px(1920),false));
        VERIFY(captureBar(L"clara.png",px(1280),true));
        mode(Visual);
        VERIFY(clickTab(TabStart+ia) && doc().mode==Source && selection(editor).a==9 && selection(editor).b==12);
        VERIFY(send(editor,EM_GETFIRSTVISIBLELINE)==leftTop && sidePane.index==blankRight);
        VERIFY(clickTab(RightTab+ib,WM_LBUTTONUP,px(1920)) && sidePane.right && sidePane.index==ia && doc().mode==Visual);
        cycleTab(false);VERIFY(active==blankRight && sidePane.index==ia);
        cycleTab(true);VERIFY(active==ib && sidePane.index==ia);
        VERIFY(clickTab(TabX+blankLeft) && docs.size()==3 && sidePane.right && active==ib);
        VERIFY(clickTab(RightTab+blankRight,WM_MBUTTONUP,px(1920)) && docs.size()==2 && active==ib);
        VERIFY(clickTab(RightTab+ia,WM_LBUTTONUP,px(1920)) && active==ia && sidePane.index==ia);
        mode(Source);selectRange(preview,{8,8});send(preview,EM_LINESCROLL,0,18);
        auto rightTop=send(preview,EM_GETFIRSTVISIBLELINE);
        switchTab(ib);
        action(PaneNext);selectRange(editor,{2,2});send(editor,WM_CHAR,'Q',1);
        VERIFY(doc().dirty && sidePane.index==ib && doc().raw.find(L"# QAC")==0);
        action(PaneNext);switchTab(ia);
        VERIFY(doc().mode==Source && selection(preview).a==9 && send(preview,EM_GETFIRSTVISIBLELINE)==rightTop);
        action(Close);
        VERIFY(sidePane.open() && sidePane.right && active==ib && sidePane.index==ia && sidePane.file().dirty);
        VERIFY(groups[1].find(ia)<0 && docs.size()==2);
        action(PaneNext);action(Undo);VERIFY(doc().raw==protectedText.substr(0,2)+L"A"+protectedText.substr(2));
        VERIFY(saveDoc(active));action(PaneNext);mode(Visual);
        VERIFY(openFile(pathA) && docs.size()==2 && active==sidePane.index);
        VERIFY(doc().mode==Visual && sidePane.mode==Source && doc().raw==sidePane.file().raw);
        mode(Split);VERIFY(!sidePane.open() && doc().path==pathA && docs.size()==2);
        VERIFY(groups[0].tabs.empty() && groups[1].tabs.empty());
        VERIFY(toolbar(px(630)) && toolbar(px(1080)) && !hasButton(PanePick));
        VERIFY(captureBar(L"simple.png",px(960),true));
        printf("Barras: geometria, F6, idioma, borradores y busqueda OK\n");
        mode(Split);action(PaneNext);switchTab(openIndex(pathB));VERIFY(doc().mode==Reader);
        action(New);VERIFY(doc().mode==Visual && docs.size()==3 && sidePane.file().path==pathA);
        action(Close);VERIFY(sidePane.open() && doc().path==pathB && doc().mode==Reader);
        // Close the selected tab of the inactive pane, then its last tab.
        VERIFY(clickTab(TabX+ia) && sidePane.right && active==ib && sidePane.index==ib && docs.size()==2);
        VERIFY(clickTab(TabX+ib) && !sidePane.open() && active==ib && docs.size()==2);
        mode(Split);action(PaneNext);action(Close);
        VERIFY(!sidePane.open() && active==ib && docs.size()==2);
        mode(Split);action(PaneNext);action(New);int onlyRight=active;
        closeTab(ib,true);
        VERIFY(sidePane.open() && active==onlyRight && groups[1].tabs.size()==1);
        action(Close);VERIFY(!sidePane.open() && docs.size()==2 && active==ib);
        // Erasing a unique file below the selected index reindexes both strips.
        splitTab(ia,false);
        VERIFY(sidePane.open() && active==ia && sidePane.index==ia && groups[1].tabs.size()==1);
        splitTab(ib,false);
        VERIFY(sidePane.right && active==ib && sidePane.index==ia && groups[1].tabs.size()==2);
        splitTab(ib,true);
        VERIFY(!sidePane.right && active==ib && sidePane.index==ib && groups[0].tabs.size()==2);
        closeTab(ia,true);closeTab(ia,false);
        VERIFY(sidePane.open() && active==0 && sidePane.index==0 && groups[0].find(0)==0 && groups[1].find(0)==0);
        mode(Split);
        VERIFY(!sidePane.open() && docs.size()==1 && doc().path==pathB);
        printf("Pestanas: dos barras, altas, cierre, foco, vistas, cursor e historial OK\n");
        action(Close);VERIFY(docs.size()==1 && doc().raw.empty());
        VERIFY(DeleteFileW(pathA.c_str()) && DeleteFileW(pathB.c_str()));
        printf("Paneles: 9 combinaciones, desplazamiento, cursores, historial y dos autoguardados OK\n");
    }
    if(testTabMove(tests))return 1;
    if(testOpenFromWindows(tests))return 1;
    if(tableViews(tests))return 1;
    tablas::State grid;
    grid.model=tablas::GridData::make(3,3);grid.model.cells[2][2]=L"Perú";
    grid.cell(1,1);grid.endRow=2;grid.selected=tablas::Rows;
    VERIFY(grid.transform(tablas::Below,1) && grid.model.rows()==5);
    VERIFY(grid.transform(tablas::DropRow,1) && grid.model.rows()==3);
    grid.cell(1,0);grid.endCol=1;grid.selected=tablas::Columns;
    VERIFY(grid.transform(tablas::After,1) && grid.model.cols()==5);
    VERIFY(grid.transform(tablas::DropColumn,1) && grid.model.cols()==3 && grid.model.cells[2][2]==L"Perú");
    auto table=grid.model.markdown();
    replaceRange({0,0},table);
    mode(Split);VERIFY(sidePane.open() && sidePane.mode==Reader && !sidePane.view.spans.empty());
    auto oldWidth=displayed.previewWidth();
    mode(Split);mode(Reader);VERIFY(displayed.tables && displayed.width>oldWidth);
    mode(Visual);
    VERIFY(tablas::locate(doc().raw,3).found);action(Undo);VERIFY(doc().raw.empty());
    action(Redo);VERIFY(doc().raw==table);
    action(Undo);VERIFY(doc().raw.empty());
    type(L"Café en Perú");
    VERIFY(doc().raw==L"Café en Perú");
    action(SelectAll);VERIFY(selection(editor).size()==12);
    action(Strong);
    VERIFY(doc().raw==L"**Café en Perú**" && richText(editor)==doc().raw);
    action(Undo);VERIFY(doc().raw==L"Café en Perú");
    action(Redo);VERIFY(doc().raw==L"**Café en Perú**");
    action(Strong);VERIFY(doc().raw==L"Café en Perú");
    action(H1);VERIFY(doc().raw==L"# Café en Perú");
    mode(Split);VERIFY(richText(editor)==doc().raw && richText(preview)==L"Café en Perú");
    mode(Split);mode(Reader);VERIFY((GetWindowLongW(preview,GWL_STYLE)&ES_READONLY)!=0);
    action(Strong);VERIFY(doc().raw==L"# Café en Perú");
    mode(Visual);
    VERIFY(richText(editor)==L"# Café en Perú");
    selectRange(editor,{14,14});send(editor,WM_KEYDOWN,VK_RETURN,1);send(editor,WM_CHAR,'\r',1);
    VERIFY(doc().raw==L"# Café en Perú\n\n");
    action(Todo);type(L"Leer");
    VERIFY(doc().raw==L"# Café en Perú\n\n- [ ] Leer");
    send(editor,WM_KEYDOWN,VK_RETURN,1);send(editor,WM_CHAR,'\r',1);
    VERIFY(doc().raw==L"# Café en Perú\n\n- [ ] Leer\n- [ ] ");
    send(editor,WM_KEYDOWN,VK_RETURN,1);send(editor,WM_CHAR,'\r',1);
    VERIFY(doc().raw==L"# Café en Perú\n\n- [ ] Leer\n\n");
    type(L"Uno, uno. Dos.");
    SetWindowTextW(findBox,L"uno");SetWindowTextW(replaceBox,L"tres");
    action(ReplaceAll);
    VERIFY(doc().raw==L"# Café en Perú\n\n- [ ] Leer\n\ntres, tres. Dos.");
    action(Undo);VERIFY(doc().raw.find(L"Uno, uno.")!=wstring::npos);
    wstring before=doc().raw;
    action(New);VERIFY(docs.size()==2 && doc().raw.empty());
    type(L"¡Hola!");switchTab(0);VERIFY(doc().raw==before);
    switchTab(1);VERIFY(richText(editor)==L"¡Hola!");
    action(Undo);VERIFY(!doc().dirty);action(Close);
    VERIFY(docs.size()==1 && doc().raw==before);
    mode(Source);action(SelectAll);type(L"# Texto\r\n\r\n**Hola** y [enlace](ejemplo.md)\r\n");
    VERIFY(doc().raw==L"# Texto\n\n**Hola** y [enlace](ejemplo.md)\n");
    mode(Visual);VERIFY(richText(editor)==L"Texto\n\nHola y enlace\n");
    selectRange(editor,{7,11});syncLive();
    VERIFY(richText(editor)==L"Texto\n\n**Hola** y enlace\n");
    VERIFY(selection(editor).a==9 && selection(editor).b==13);
    type(L"Adiós");
    VERIFY(doc().raw==L"# Texto\n\n**Adiós** y [enlace](ejemplo.md)\n");
    auto name=files::full(L"validar-"+to_wstring(GetCurrentProcessId()));
    wstring path=name+L".md";
    VERIFY(files::save(path,"",nullptr)==files::Ok);
    doc().path=path;doc().changed=GetTickCount64()-3000;cfg.autosave=true;autosave();
    VERIFY(!doc().dirty && !doc().blocked);
    std::string onDisk;
    VERIFY(files::read(path,onDisk) && onDisk=="# Texto\n\n**Adiós** y [enlace](ejemplo.md)\n");
    action(Close);VERIFY(openFile(path));VERIFY(richText(editor)==L"# Texto\n\nAdiós y enlace\n");
    selectRange(editor,{9,9});syncLive();
    VERIFY(!doc().dirty && doc().history.undo.empty() && projection.text.find(L"**Adiós**")!=wstring::npos);
    selectRange(editor,{0,0});syncLive();
    VERIFY(!doc().dirty && doc().history.undo.empty() && richText(editor).find(L"# Texto")==0);
    VERIFY(files::save(path,"externo",&onDisk)==files::Ok);
    type(L"nuevo");doc().changed=GetTickCount64()-3000;autosave();
    VERIFY(doc().blocked && doc().dirty && files::read(path,onDisk) && onDisk=="externo");
    VERIFY(DeleteFileW(path.c_str()));
    doc().path.clear();doc().blocked=false;
    mode(Source);action(SelectAll);insertPlain(editor,L"{\\rtf1 texto literal}");afterEdit();mode(Visual);
    VERIFY(richText(editor)==L"{\\rtf1 texto literal}");
    if(language(L"en-US")||language(L"en-GB")){
        ComPtr<IEnumSpellingError> errors;ComPtr<ISpellingError> error;
        VERIFY(SUCCEEDED(speller->Check(L"hello wrognnnn",&errors)) && errors && errors->Next(&error)==S_OK);
        spell();
        // Use fixed ranges so this works with different Windows dictionaries.
        auto original=doc().raw;
        selectRange(editor,{2,5});
        spellMarks.clear();
        for(int i=14;i>=0;--i)spellMarks.push_back({i,i+1});
        send(win,WM_TIMER,spellTimer);
        VERIFY(deferredSpell && spellMarks.size()==15);
        VERIFY(selection(editor).a==2 && selection(editor).b==5 && doc().raw==original);
        selectRange(editor,{2,2});
        VERIFY(!deferredSpell);
        SetCapture(editor);
        send(win,WM_TIMER,spellTimer);
        ReleaseCapture();
        VERIFY(spellMarks.size()==15);
        send(win,WM_TIMER,spellTimer);
        VERIFY(spellMarks.size()<15);
        spellMarks.push_back({0,1});
        send(win,WM_COMMAND,MAKEWPARAM(0,EN_VSCROLL),reinterpret_cast<LPARAM>(editor));
        VERIFY(spellMarks.empty());
        printf("Ingles de Windows: OK\n");
    }else printf("Ingles no instalado.\n");
    speller.Reset();spellLang.clear();
    if(language(L"es-ES")){
        VERIFY(spellLang==L"es-ES");spell();printf("Espanol de Windows: OK\n");
    }else if(spanish.start()){
        VERIFY(spanish.correct(L"árbol") && !spanish.correct(L"arblozzzz"));
        spell();printf("Espanol local Hunspell: OK\n");
    }else printf("Espanol no instalado.\n");
    spanish.reset();speller.Reset();spellLang.clear();
    wchar_t dictionaries[MAX_PATH]{};
    if(GetEnvironmentVariableW(L"QILLQAY_TEST_DICTIONARIES",dictionaries,MAX_PATH)){
        auto previous=cfg.file;
        cfg.file=wstring(dictionaries)+L"\\test.ini";
        for(auto option:{Collao,Unified,Chanka}){
            VERIFY(spelling::choose(option,false) && lexicon.ready() && !speller && spelling::selected==option);
            action(SelectAll);insertPlain(editor,L"Qillqay wasikunapi zzqqq");afterEdit();
            auto text=doc().raw;auto pos=selection(editor);
            spell();
            VERIFY(doc().raw==text && selection(editor).a==pos.a && selection(editor).b==pos.b);
            selectRange(editor,{21,22});
            CHARFORMAT2W cf{};cf.cbSize=sizeof cf;
            ptr(editor,EM_GETCHARFORMAT,SCF_SELECTION,&cf);
            VERIFY(cf.bUnderlineType==CFU_UNDERLINEWAVE);
            action(SelectAll);insertPlain(editor,L"Huasi");afterEdit();
            auto fix=spelling::atWord(editor,2);
            VERIFY(fix.word==L"Huasi" && !fix.choices.empty() && fix.choices.front()==L"Wasi");
            auto menu=textMenu::build(editor,fix);
            VERIFY(GetMenuState(menu,spelling::firstSuggestion,MF_BYCOMMAND)==0);
            DestroyMenu(menu);
            VERIFY(doc().raw==L"Huasi" && fix.apply(spelling::firstSuggestion));
            VERIFY(doc().raw==L"Wasi" && spelling::atWord(editor,2).word.empty());
            action(Undo);VERIFY(doc().raw==L"Huasi");
            if(option==Unified){
                action(SelectAll);insertPlain(editor,L"«Rimasharankin».");afterEdit();
                auto verb=spelling::atWord(editor,4);
                VERIFY(verb.word==L"Rimasharankin" && !verb.choices.empty() && verb.choices.front()==L"Rimachkarqankim");
                VERIFY(doc().raw==L"«Rimasharankin»." && verb.apply(spelling::firstSuggestion));
                VERIFY(doc().raw==L"«Rimachkarqankim»." && spelling::atWord(editor,4).word.empty());
                action(Undo);VERIFY(doc().raw==L"«Rimasharankin».");
                // Inspect the native red waves immediately after Enter, before
                // the next spelling timer. Exercise multiple lines and a scroll.
                auto waves=[](View word=L"zzqqq"){
                    HWND w=surface();
                    auto saved=selection(w);POINT scroll{};ptr(w,EM_GETSCROLLPOS,0,&scroll);
                    busy=true;send(w,WM_SETREDRAW,FALSE);
                    int count=0;
                    for(auto i=projection.text.find(word);i!=wstring::npos;i=projection.text.find(word,i+word.size())){
                        selectRange(w,{int(i),int(i+word.size())});
                        CHARFORMAT2W fmt{};fmt.cbSize=sizeof fmt;
                        ptr(w,EM_GETCHARFORMAT,SCF_SELECTION,&fmt);
                        if((fmt.dwEffects&CFE_UNDERLINE) && fmt.bUnderlineType==CFU_UNDERLINEWAVE && fmt.bUnderlineColor==6)++count;
                    }
                    selectRange(w,saved);ptr(w,EM_SETSCROLLPOS,0,&scroll);
                    send(w,WM_SETREDRAW,TRUE);busy=false;return count;
                };
                wstring sample;
                for(int i=0;i<60;++i)sample+=L"Wasi\n\n";
                sample+=L"**zzqqq** zzqqq zzqqq zzqqq zzqqq zzqqq zzqqq zzqqq\n\n"
                        L"zzqqq zzqqq zzqqq zzqqq zzqqq zzqqq zzqqq zzqqq.";
                replaceRange({0,length(doc().raw)},sample);
                spell();
                for(int i=0;i<16 && !spellMarks.empty();++i)paintSpelling();
                VERIFY(spellMarks.empty());
                int before=waves();
                VERIFY(before==16);
                VERIFY(editorEnter(false) && doc().raw==sample+L"\n\n");
                int after=waves();
                printf("Spelling waves at Enter: %d -> %d\n",before,after);
                VERIFY(after==before && selection(editor).a==length(projection.text));
                send(win,WM_TIMER,spellTimer);
                VERIFY(spellMarks.empty() && waves()==before && selection(editor).a==length(projection.text));
                action(Undo);VERIFY(doc().raw==sample && waves()==before);
                action(Redo);VERIFY(doc().raw==sample+L"\n\n" && waves()==before);
                int word=int(sample.rfind(L"zzqqq"));
                replaceRange({word,word+5},L"Wasi");
                VERIFY(waves()==before-1 && doc().raw.substr(word,4)==L"Wasi" && waves(L"Wasi")==0);
                send(editor,WM_CHAR,'!',1);finishTyping();
                VERIFY(waves()==before-1 && waves(L"Wasi")==0);
                selectRange(editor,{length(projection.text),length(projection.text)});
                VERIFY(editorEnter(true) && waves()==before-1);
                replaceRange({0,0},L"Wasi\n\n");
                VERIFY(waves()==before-1);
                mode(Reader);VERIFY(waves()==0);
                mode(Visual);VERIFY(waves()==before-1);
                VERIFY(spelling::choose(NoSpell,false));render(false);
                VERIFY(waves()==0 && doc().waves.empty());
                VERIFY(spelling::choose(Unified,false));
                wstring dense;
                for(int i=0;i<225;++i)dense+=L"zzqqq ";
                VERIFY(spellingErrors(dense).size()==225);
            }
        }
        VERIFY(spelling::choose(NoSpell,false) && !checking());
        cfg.file=previous;
        printf("Quechua spell checking in RichEdit: OK\n");
    }
    mode(Source);action(SelectAll);
    std::string ico;VERIFY(files::read(L"qillqay.ico",ico));
    auto sig=ico.find("\x89PNG");auto marker=ico.find("IEND",sig);
    VERIFY(sig!=std::string::npos && marker!=std::string::npos);
    auto png=name+L".png";
    VERIFY(files::save(png,ico.substr(sig,marker+8-sig),nullptr)==files::Ok);
    type(L"![Icono](<"+png+L">)\r\nFoto");
    mode(Reader);
    VERIFY(displayed.images && !displayed.reusable());
    auto imageText=richText(preview);
    printf("Imagen: %04X, longitud %zu, esperada %zu\n",int(imageText[0]),imageText.size(),projection.text.size());
    // EM_INSERTIMAGE stores a native image run, not an OLE object.
    GETTEXTEX g{1024,GT_RAWTEXT,1200,nullptr,nullptr};wchar_t rawImage[512]{};
    send(preview,EM_GETTEXTEX,reinterpret_cast<WPARAM>(&g),reinterpret_cast<LPARAM>(rawImage));
    printf("Representacion nativa de imagen: %04X\n",int(rawImage[0]));
    VERIFY(rawImage[0]==0xFFFC && imageText.size()==projection.text.size() && imageText.substr(1)==projection.text.substr(1));
    auto embedded=preview;
    mode(Visual);VERIFY(editor!=embedded && richText(editor,true)==projection.text);
    VERIFY(!(GetWindowLongW(editor,GWL_STYLE)&ES_READONLY));
    if(testPortable(tests,name,png,ico.substr(sig,marker+8-sig),imageText))return 1;
    VERIFY(images::pathFor(L"https://example.com/image.png",name).empty());
    VERIFY(images::pathFor(L"\\\\remoto\\carpeta\\imagen.png",name).empty());
    mode(Source);action(SelectAll);
    wstring pages=L"# Prueba de impresión\n\n**Texto de Qillqay** y café.\n";
    for(int i=0;i<75;++i)pages+=L"\nLínea "+to_wstring(i+1)+L" con tilde y eñe.";
    // Include a still-unsaved paste and a highlight in the PDF job snapshot.
    auto pageAsset=images::newName();
    doc().pictures.push_back({pageAsset,std::make_shared<std::string>(ico.substr(sig,marker+8-sig)),{}});
    pages+=L"\n==Prueba==\n![Foto]("+pageAsset+L")\n";
    type(pages);
    if(auto dc=CreateDCW(L"WINSPOOL",L"Microsoft Print to PDF",nullptr,nullptr)){
        DeleteDC(dc);
        auto pdf=name+L".pdf";
        VERIFY(GetFileAttributesW(pdf.c_str())==INVALID_FILE_ATTRIBUTES);
        auto original=doc().raw;
        exportPdf(pdf);
        VERIFY(pdf::thread!=nullptr);
        action(New);type(L"Seguir escribiendo");VERIFY(doc().raw==L"Seguir escribiendo");
        action(Undo);action(Close);
        VERIFY(doc().raw==original);
        VERIFY(WaitForSingleObject(pdf::thread,30000)==WAIT_OBJECT_0);
        DWORD result;
        VERIFY(pdf::done(result) && result==pdf::Success);KillTimer(win,pdfTimer);
        for(int k=0;k<60 && !files::read(pdf,onDisk);++k)Sleep(100);
        VERIFY(onDisk.size()>1000 && onDisk.substr(0,5)=="%PDF-" && onDisk.find("%%EOF")!=std::string::npos);
        printf("PDF generado: %zu bytes.\n",onDisk.size());
        if(!GetEnvironmentVariableW(L"QILLQAY_DEJAR_PDF",nullptr,0)){VERIFY(DeleteFileW(pdf.c_str()));}
    }
    if(scriptTests(tests,false))return 1;
    // Loading a plugin while the Markdown pane is parked must pin the
    // published handles. Plugins can keep them or subclass them directly.
    action(New);replaceRange({0,0},L"## Ave");
    auto shortEditor=editor;
    mode(Reader);VERIFY(preview!=shortEditor && richText(preview)==L"Ave");
    mode(Visual);VERIFY(editor==shortEditor && richText(editor)==L"## Ave");
    action(Undo);
    wstring padding=L"\n"+wstring(8192,L'a');
    replaceRange({0,0},L"## Ave"+padding,3,3);mode(Source);mode(Reader);mode(Visual);
    VERIFY(displayed.parkedSource);
    auto fixedEditor=editor,fixedPreview=preview;
    VERIFY(plugins::loadApproved(files::full(L"Mayusculas.dll")));
    VERIFY(!plugins::loadApproved(files::full(L"Mayusculas.dll")));
    VERIFY(plugins::pinned() && !displayed.parkedSource);
    for(auto m:{Source,Split,Reader,Visual,Reader,Visual}){
        if(sidePane.open())mode(Split);
        mode(m);VERIFY(editor==fixedEditor && preview==fixedPreview);
        VERIFY(richText(surface())==(m==Reader?L"Ave":L"## Ave")+padding);
    }
    action(Undo);VERIFY(doc().raw.empty());
    replaceRange({0,0},L"área Perú");selectRange(editor,{0,4});plugins::invoke(plugins::first);
    VERIFY(doc().raw==L"ÁREA Perú");
    action(Undo);VERIFY(doc().raw==L"área Perú");action(Undo);
    printf("%d pruebas de integracion Win32 correctas.\n",tests);return 0;
}
