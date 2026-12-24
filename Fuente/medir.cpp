// External Win32 benchmarks for Qillqay. Run --images with one to seven pictures.
// Run in a fresh temporary directory with autosave enabled. Only the private copy
// is opened by the test instance. Do not change the original or the user's windows.
#include "archivos.hpp"
#include <psapi.h>
#include <winver.h>
#pragma comment(lib,"version.lib")
#include <cstdio>
#include <array>
#include <thread>
#include <atomic>
#include <cmath>
#include <stdexcept>
#include <chrono>
#include <numeric>
using namespace std;
using Clock=chrono::steady_clock;
double seconds(){return chrono::duration<double>(Clock::now().time_since_epoch()).count();}
void require(bool ok,const char* msg){if(!ok)throw runtime_error(msg);}
double ticks(FILETIME t){return ((uint64_t(t.dwHighDateTime)<<32)|t.dwLowDateTime)*1e-7;}
double cpu(HANDLE h){
    FILETIME a,b,k,u;
    require(GetProcessTimes(h,&a,&b,&k,&u)!=0,"GetProcessTimes");
    return ticks(k)+ticks(u);
}
// The SDK on the build PC predates PROCESS_MEMORY_COUNTERS_EX2.
struct Memory {PROCESS_MEMORY_COUNTERS_EX base{};SIZE_T privateWS{};ULONG64 sharedCommit{};};
struct Snapshot {double t,cpu,ws,priv,commit,peak;};
Snapshot sample(HANDLE h){
    Memory m{};m.base.cb=sizeof m;
    require(GetProcessMemoryInfo(h,reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&m),sizeof m)!=0,"GetProcessMemoryInfo");
    require(m.privateWS>0 && m.privateWS<=m.base.WorkingSetSize,"Need Windows 11 with EX2 counters");
    constexpr double unit=1048576.;
    return {seconds(),cpu(h),m.base.WorkingSetSize/unit,m.privateWS/unit,m.base.PrivateUsage/unit,m.base.PeakWorkingSetSize/unit};
}
int logical=0;
struct Run {
    HANDLE proc;
    vector<Snapshot> data;
    atomic<bool> stop=false;
    thread sampler;
    exception_ptr error;
    Run(HANDLE h):proc(h){
        data.reserve(4096);data.push_back(sample(proc));
        sampler=thread([this]{
            try{while(!stop){Sleep(25);if(!stop)data.push_back(sample(proc));}}
            catch(...){error=current_exception();}
        });
    }
    ~Run(){stop=true;if(sampler.joinable())sampler.join();}
    void finish(const char* label,int operations){
        auto end=sample(proc);
        stop=true;sampler.join();if(error)rethrow_exception(error);
        while(data.size()>1 && data.back().t>=end.t)data.pop_back();
        data.push_back(end);
        double last=data.front().t,dt=end.t-last,time=end.cpu-data.front().cpu;
        double ws=0,priv=0,commit=0,hi=0,hip=0,peakCpu=0;
        size_t from=0;
        for(size_t i=0;i<data.size();++i){
            auto& s=data[i];
            double d=s.t-last;last=s.t;
            ws+=d*s.ws;priv+=d*s.priv;commit+=d*s.commit;
            hi=max(hi,s.ws);hip=max(hip,s.priv);
            while(from+1<i && s.t-data[from+1].t>=1.)++from;
            if(s.t-data[from].t>=1.)peakCpu=max(peakCpu,100.*(s.cpu-data[from].cpu)/(s.t-data[from].t)/logical);
        }
        printf("%s seconds=%.3f n=%zu operations=%d cpu_ms=%.3f pct=%.4f max1s=%.4f ws_MiB=%.3f privws=%.3f commit=%.3f sampleHi=%.3f privHi=%.3f lifeHi=%.3f firstWS=%.3f lastWS=%.3f\n",
            label,dt,data.size(),operations,time*1000,100.*time/dt/logical,peakCpu,ws/dt,priv/dt,commit/dt,hi,hip,end.peak,data.front().ws,end.ws);
        fflush(stdout);
    }
};
void until(double target){
    auto delta=target-seconds();
    if(delta>0)this_thread::sleep_for(chrono::duration<double>(delta));
}
struct Child {
    PROCESS_INFORMATION pi{};
    HWND root{},edit{},reader{};
    bool twoRows=false;
    void detectToolbar(const wstring& exe){
        DWORD dummy=0;
        DWORD n=GetFileVersionInfoSizeW(exe.c_str(),&dummy);
        if(!n)return; // Early test builds had no VERSIONINFO.
        vector<BYTE> data(n);
        VS_FIXEDFILEINFO* version=nullptr;UINT size=0;
        if(GetFileVersionInfoW(exe.c_str(),0,n,data.data()) &&
           VerQueryValueW(data.data(),L"\\",reinterpret_cast<void**>(&version),&size) &&
           size>=sizeof(*version))twoRows=version->dwFileVersionMS>=MAKELONG(12,0);
    }
    DWORD_PTR send(HWND w,UINT msg,WPARAM wp=0,LPARAM lp=0){
        DWORD pid{};
        require(w && GetWindowThreadProcessId(w,&pid)==pi.dwThreadId && pid==pi.dwProcessId,"Unexpected test window");
        DWORD_PTR ret{};
        require(SendMessageTimeoutW(w,msg,wp,lp,SMTO_ABORTIFHUNG|SMTO_BLOCK,6000,&ret)!=0,"No reply from child");
        return ret;
    }
    void start(const wstring& exe,const wstring& file){
        detectToolbar(exe);
        auto cmd=L"\""+exe+L"\" \""+file+L"\"";
        STARTUPINFOW si{sizeof(si)};si.dwFlags=STARTF_USESHOWWINDOW;si.wShowWindow=SW_HIDE;
        require(CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,FALSE,0,nullptr,nullptr,&si,&pi)!=0,"CreateProcess");
        require(WaitForInputIdle(pi.hProcess,15000)==0,"Initial load");
        EnumThreadWindows(pi.dwThreadId,[](HWND w,LPARAM arg)->BOOL{
            wchar_t name[120]{};GetClassNameW(w,name,120);
            if(wcscmp(name,L"QillqayMarkdownWindow"))return TRUE;
            *reinterpret_cast<HWND*>(arg)=w;return FALSE;
        },reinterpret_cast<LPARAM>(&root));
        require(root!=nullptr,"No app window");
        for(HWND c=nullptr;(c=FindWindowExW(root,c,L"RICHEDIT50W",nullptr))!=nullptr;){
            if(GetWindowLongW(c,GWL_STYLE)&WS_VISIBLE)edit=c;else reader=c;
        }
        require(edit && reader,"Missing RichEdit controls");
        SetWindowLongPtrW(root,GWL_EXSTYLE,GetWindowLongPtrW(root,GWL_EXSTYLE)|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE);
        require(SetWindowPos(root,HWND_BOTTOM,-30000,-30000,1920,1040,SWP_NOACTIVATE|SWP_SHOWWINDOW)!=0,"Sizing");
        Sleep(600);
        printf("pid=%lu logical=%d dpi=%u text=%llu\n",pi.dwProcessId,logical,GetDpiForWindow(root),send(edit,WM_GETTEXTLENGTH));
        fflush(stdout);
    }
    void click(int mode){
        RECT r{};GetClientRect(root,&r);
        auto px=[&](int n){return MulDiv(n,int(GetDpiForWindow(root)),96);};
        // From 0.10 split is a workspace. Leave it before selecting a single
        // view. Earlier releases keep the old cycle and have no pane headers.
        if(mode!=2 && IsWindowVisible(edit) && IsWindowVisible(reader)){
            RECT pane{};GetWindowRect(edit,&pane);MapWindowPoints(nullptr,root,reinterpret_cast<POINT*>(&pane),2);
            if(twoRows || pane.top>=px(120))
                send(root,WM_LBUTTONUP,0,MAKELPARAM(r.right-px(twoRows?56:80),px(65)));
        }
        int centers[]={33,114,202,280};
        int edge[]={312,234,56,151};
        int x=twoRows?r.right-px(edge[mode]):r.right-px(330)+px(centers[mode]);
        send(root,WM_LBUTTONUP,0,MAKELPARAM(x,px(65)));
        if(mode==2 && IsWindowVisible(edit) && IsWindowVisible(reader)){
            RECT pane{};GetWindowRect(edit,&pane);MapWindowPoints(nullptr,root,reinterpret_cast<POINT*>(&pane),2);
            if(twoRows)send(root,WM_LBUTTONUP,0,MAKELPARAM(r.right/2-px(132),px(65)));
            else if(pane.top>=px(120)){
                // Choose Markdown on the left even when starting from Read.
                send(root,WM_LBUTTONUP,0,MAKELPARAM(r.right/2-px(118),pane.top-px(20)));
            }
        }
        // A control can now change role. Identify the visible pane by its
        // actual editability, then check the same visibility rules on both versions.
        if(mode==3 ? IsWindowVisible(edit) : !IsWindowVisible(edit))swap(edit,reader);
        if(mode==2 && (GetWindowLongW(edit,GWL_STYLE)&ES_READONLY))swap(edit,reader);
        require(bool(IsWindowVisible(edit))==(mode!=3) && bool(IsWindowVisible(reader))==(mode==2||mode==3),"Incorrect mode change");
        if(mode!=3)require(!(GetWindowLongW(edit,GWL_STYLE)&ES_READONLY),"Editor read-only");
        if(mode>=2)require(GetWindowLongW(reader,GWL_STYLE)&ES_READONLY,"Writable preview");
    }
    void close(){
        send(root,WM_CLOSE);
        require(WaitForSingleObject(pi.hProcess,5000)==WAIT_OBJECT_0,"Child did not finish");
    }
    ~Child(){
        if(pi.hProcess){
            if(WaitForSingleObject(pi.hProcess,0)==WAIT_TIMEOUT){
                // Only the process started by this benchmark, with the private scratch file.
                TerminateProcess(pi.hProcess,1);WaitForSingleObject(pi.hProcess,2000);
            }
            CloseHandle(pi.hThread);CloseHandle(pi.hProcess);
        }
    }
};
#include "comparar.hpp"
#include <wincrypt.h>
#pragma comment(lib,"crypt32.lib")

string imageFixture(int n){
    const int w=1920,h=1200;
    BITMAPFILEHEADER fh{};BITMAPINFOHEADER bi{};
    bi.biSize=sizeof bi;bi.biWidth=w;bi.biHeight=h;bi.biPlanes=1;bi.biBitCount=24;bi.biCompression=BI_RGB;
    fh.bfType=0x4d42;fh.bfOffBits=sizeof fh+sizeof bi;fh.bfSize=fh.bfOffBits+w*h*3;
    string bmp(fh.bfSize,0);
    memcpy(bmp.data(),&fh,sizeof fh);memcpy(bmp.data()+sizeof fh,&bi,sizeof bi);
    for(int y=0,i=fh.bfOffBits;y<h;y++)for(int x=0;x<w;x++){
        bmp[i++]=char(x%255);bmp[i++]=char(y%255);bmp[i++]=char((x+y)%255);
    }
    string result="# Fotos\n\n";
    auto id=[](int x){return "qillqay-00000000-0000-0000-0000-00000000000"+to_string(x);};
    for(int i=0;i<n;i++)result+="![Imagen]["+id(i)+"]\n";
    result+="Fin\n\n";
    result.reserve(result.size()+n*9250000);
    for(int i=0;i<n;i++){
        bmp[fh.bfOffBits]=char(i);
        result+="["+id(i)+"]: data:image/bmp;base64,";
        size_t start=result.size();
        DWORD size=DWORD(4*((bmp.size()+2)/3)+1);
        result.resize(start+size);
        require(CryptBinaryToStringA((BYTE*)bmp.data(),DWORD(bmp.size()),CRYPT_STRING_BASE64|CRYPT_STRING_NOCRLF,result.data()+start,&size),"base64");
        result[start+size]='\n';
    }
    return result;
}
// One 1920 x 1200 BMP yields 8.79 MiB of Base64. The v0.15 baseline
// can open one such image. Larger runs require v0.16 or newer.
int imageBenchmark(const wstring& exe,int n){
    require(n>=1 && n<=7,"Expected one to seven images");
    auto file=files::full(L"bench-"+to_wstring(GetCurrentProcessId())+L".md");
    auto input=imageFixture(n);double size=input.size()/1048576.;
    require(files::save(file,input,nullptr)==files::Ok,"fixture write");
    struct TempPhoto {
        wstring path;
        ~TempPhoto(){if(!path.empty())DeleteFileW(path.c_str());}
    } clean{file};
    string{}.swap(input);
    Child app;double start=seconds();app.start(exe,file);
    auto h=app.pi.hProcess;
    auto opened=sample(h);
    auto t=seconds();app.click(3);double read=seconds()-t;
    t=seconds();app.click(0);double edit=seconds()-t;
    app.send(app.edit,EM_SETSEL,0x7fffffff,0x7fffffff);
    app.send(app.edit,EM_SCROLLCARET);Sleep(200);
    double slowest=0,mean=0;
    for(int i=0;i<20;i++){
        t=seconds();app.send(app.edit,WM_CHAR,L'Z',1);auto delta=seconds()-t;
        slowest=max(slowest,delta);mean+=delta;
        Sleep(34);
    }
    t=seconds();double worst=0;
    while(seconds()-t<4.0){
        auto p=seconds();app.send(app.root,WM_NULL);worst=max(worst,seconds()-p);Sleep(8);
    }
    auto after=sample(h);Sleep(1050);auto idle=sample(h);
    app.close();
    string result;
    require(files::read(file,result,files::maxDocumentBytes),"saved");
    auto expected=imageFixture(n);expected.insert(expected.find("Fin\n")+3,string(20,'Z'));
    require(expected==result,"saved file mismatched");
    require(DeleteFileW(file.c_str()),"cleanup");clean.path.clear();
    printf("MiB=%.2f openCPU_ms=%.1f openWall_ms=%.1f ws_open=%.2f ws_end=%.2f peak=%.2f private=%.2f Reader_ms=%.1f Visual_ms=%.1f typeAvg_ms=%.3f typeMax_ms=%.3f autosaveProbeMax_ms=%.1f idleCPU=%.2f%% saved_OK\n",
     size,opened.cpu*1000,(opened.t-start-.6)*1000,opened.ws,after.ws,after.peak,after.priv,read*1000,edit*1000,mean*50,slowest*1000,worst*1000,100*(idle.cpu-after.cpu)/(idle.t-after.t)/logical);
    return 0;
}

int wmain(int argc,wchar_t** argv){
  try{
    require(argc>=3,"medir.exe Qillqay.exe document.md [short|burst|stress] or medir.exe Qillqay.exe --compare WORDS [long] [pair|panes|tabs]");
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    logical=int(GetActiveProcessorCount(ALL_PROCESSOR_GROUPS));
    const auto input=files::full(argv[2]),exe=files::full(argv[1]);
    require(!_wcsicmp(files::name(exe).c_str(),L"Qillqay.exe"),"Expected Qillqay.exe");
    if(!wcscmp(argv[2],L"--images") && argc==4)return imageBenchmark(exe,_wtoi(argv[3]));
    if(!wcscmp(argv[2],L"--compare") && argc>=4)
        return compareRelease(exe,_wtoi(argv[3]),argc>=5 && !wcscmp(argv[4],L"long"),argc>=5 && !wcscmp(argv[argc-1],L"pair"),
                              argc>=5 && (!wcscmp(argv[argc-1],L"panes") || !wcscmp(argv[argc-1],L"tabs")),
                              argc>=5 && !wcscmp(argv[argc-1],L"tabs"));
    const auto file=files::full(L"muestra-"+to_wstring(GetCurrentProcessId())+L".md");
    string before,after;wstring body;files::Format fmt;
    require(files::read(input,before)&&files::decode(before,body,fmt)&&!body.empty(),"Read input");
    require(files::save(file,before,nullptr)==files::Ok,"Create test copy");
    struct Cleanup{wstring file;~Cleanup(){if(!file.empty())DeleteFileW(file.c_str());}} cleanup{file};
    bool quick=argc>3 && !wcscmp(argv[3],L"short");
    bool burst=argc>3 && !wcscmp(argv[3],L"burst");
    bool stress=argc>3 && !wcscmp(argv[3],L"stress");
    auto checkDisk=[&](const wstring& expected){
        wstring actual;files::Format f;
        return files::read(file,after)&&files::decode(after,actual,f)&&actual==expected;
    };
    {
        Child app;app.start(exe,file);
        auto h=app.pi.hProcess;
        auto initial=app.send(app.edit,WM_GETTEXTLENGTH);
        require(initial>0 && initial<body.size(),"Not in visual mode");
        Sleep(quick?300:3500);
        auto idle=[&](const char* name,int ms){Run r(h);Sleep(quick?1200:ms);r.finish(name,0);};
        idle("idle",(burst||stress)?5000:20000);
        for(int block=0;block<(stress?5:1);++block){
            int count=quick?4:(burst||stress)?100:20;
            double interval=stress?.1:(quick||burst)?.25:1.;
            Run r(h);double t0=seconds();
            for(int i=0;i<count;++i){
                until(t0+i*interval);
                int mode=(i+1)%4;
                app.click(mode);
                auto size=app.send(mode==3?app.reader:app.edit,WM_GETTEXTLENGTH);
                require((mode==1||mode==2)?size>=body.size():size<=initial+10,"Wrong projected content");
            }
            until(t0+count*interval);r.finish(stress?"stress":burst?"views_4Hz":"views",count);
            if(stress){
                Sleep(500);
                auto state=sample(h);
                printf("after %d switches: ws=%.3f private=%.3f commit=%.3f GDI=%lu USER=%lu\n",
                      (block+1)*count,state.ws,state.priv,state.commit,GetGuiResources(h,GR_GDIOBJECTS),GetGuiResources(h,GR_USEROBJECTS));
                fflush(stdout);
            }
        }
        require(checkDisk(body),"Navigation modified the file");
        idle("idle_after_views",burst?5000:10000);
        if(!stress){
        app.send(app.edit,EM_SETSEL,0x7fffffff,0x7fffffff);
        app.send(app.edit,EM_SCROLLCARET);
        Sleep(350);
        wstring text=L"Las notas de la flauta suenan al amanecer. Probamos una frase con ritmo lento, una pausa y otra frase con más aire. ";
        text.resize(quick?8:100);
        {
            Run r(h);double t0=seconds();
            for(size_t i=0;i<text.size();i++){
                until(t0+(burst?double(i/5)+(i%5)*.1:i*.2));app.send(app.edit,WM_CHAR,text[i],1);
            }
            until(t0+text.size()*.2);r.finish(burst?"typing_bursts":"typing",int(text.size()));
        }
        Sleep(3400);
        require(checkDisk(body+text),"Autoguardado: the test copy does not match");
        idle("idle_after_typing",10000);
        }
        app.close();
    }
    require(files::read(input,after)&&before==after,"Original changed");
    require(DeleteFileW(file.c_str())!=0,"Test copy cleanup");cleanup.file.clear();
    puts("OK: states, typed text, autosave, closing, original bytes.");return 0;
  }catch(const exception& ex){fprintf(stderr,"TEST FAILED: %s (%lu)\n",ex.what(),GetLastError());return 1;}
}
