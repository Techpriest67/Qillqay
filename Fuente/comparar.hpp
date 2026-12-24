#pragma once
// Built only into medir.exe. Exercise both releases from an independent process.
// Synthetic data is produced at runtime and removed when the child closes.
#include "markdown.hpp"
#include <clocale>
static int compareRelease(const wstring& exe,int words,bool extended,bool pairOnly,bool panes,bool testTabs){
    require(words>=100 && words<=100000 && words%100==0,"Word count must be a multiple of 100, up to 100000");
    setlocale(LC_CTYPE,".UTF8");
    wstring block=LR"md(## Un día en la costa

El sol baja al mar y da luz a la roca. Una **ave** se posa en la valla y mira al cielo.
Al pie de la montaña hay un árbol con una flor amarilla. Dos aves van de rama en rama y luego regresan al parque.

- En la *arena* se ve la marca de un pie y la de un ala.
- El agua sube y se va con el sol al caer la tarde.

De vuelta en casa oigo el audio y escribo una observación en la [guía](#). Mañana vuelvo con mis amigos al parque.

)md";
    if(extended){
        auto a=block.find(L"Al pie"),b=block.find(L"De vuelta");
        block.replace(a,b-a,LR"md(Observamos pequeñas mariposas amarillas alrededor del sendero. Aparecieron golondrinas, colibríes, hormigas, escarabajos, libélulas y abejas buscando alimento entre plantas nativas.
- Compartimos varias *grabaciones* interesantes mientras estudiamos detalles importantes del paisaje urbano.
- Regresamos caminando hacia nuestro punto inicial para conversar sobre nuestras próximas salidas.

)md");
        auto n=md::countWords(block);
        while(n++<100)block+=L"observación ";
        block+=L"\n\n";
    }
    wstring original;
    for(int i=0;i<words/100;i++)original+=block;
    md::Projection clean;clean.parse(original);
    require(clean.words()==words && md::countWords(original)==words,"Generated word count");
    string bytes;files::Format fmt;
    require(files::encode(original,bytes,fmt),"UTF8");
    auto name=files::full(L"carga-"+to_wstring(GetCurrentProcessId())+L".md");
    require(files::save(name,bytes,nullptr)==files::Ok,"Scratch file");
    struct Cleanup{wstring file;~Cleanup(){DeleteFileW(file.c_str());}} cleanup{name};
    printf("DOC words=%d units=%zu spans=%zu extended=%d\n",words,original.size(),clean.spans.size(),extended);
    Child app;app.start(exe,name);
    auto h=app.pi.hProcess;
    auto size=[&](HWND w){return app.send(w,WM_GETTEXTLENGTH);};
    if(size(app.edit)>=original.size()){
        require(extended && size(app.edit)==original.size()+size_t(std::count(original.begin(),original.end(),L'\n')),"Unexpected source length");
        printf("Source-only at this size. Visual measurements unavailable.\n");
        app.close();return 0;
    }
    auto metrics=[&](const char* label,auto fn,int count){
        double start=seconds(),used=cpu(h);
        vector<double> times;
        for(int i=0;i<count;i++){
            auto t=seconds();fn(i);times.push_back(1000*(seconds()-t));
        }
        double cpuMs=1000*(cpu(h)-used);
        sort(times.begin(),times.end());
        printf("%s n=%d wall=%.2f cpu=%.3f avg=%.3f p50=%.3f p95=%.3f\n",label,count,(seconds()-start)*1000,cpuMs,
          accumulate(times.begin(),times.end(),0.)/count,times[count/2],times[size_t(ceil(count*.95))-1]);
        fflush(stdout);
    };
    auto readPane=[&](HWND w){
        wstring actual(size(w)+1,0);
        auto n=app.send(w,WM_GETTEXT,actual.size(),reinterpret_cast<LPARAM>(actual.data()));
        actual.resize(n);return files::normalize(actual);
    };
    if(panes){
        app.click(2);
        RECT bounds{};GetClientRect(app.root,&bounds);
        auto px=[&](int v){return MulDiv(v,int(GetDpiForWindow(app.root)),96);};
        auto pick=[&](bool right,int kind){
            int end=right?bounds.right:bounds.right/2;
            int offset=kind==0?189:kind==1?118:40;
            if(app.twoRows)offset=(right?188:12)+(kind==0?198:kind==1?120:37);
            app.send(app.root,WM_LBUTTONUP,0,MAKELPARAM(end-px(offset),px(app.twoRows?65:109)));
            require(bool(GetWindowLongW(right?app.reader:app.edit,GWL_STYLE)&ES_READONLY)==(kind==3),"Wrong pane mode");
        };
        auto first=[&](HWND w){return app.send(w,EM_GETFIRSTVISIBLELINE);};
        auto verify=[&](HWND w,const wstring& expected){
            for(int i=0;i<30;i++){
                if(readPane(w)==expected)return;
                Sleep(60);
            }
            auto got=readPane(w);
            size_t offset=0;
            while(offset<min(got.size(),expected.size()) && got[offset]==expected[offset])++offset;
            printf("Pane %s: first difference at %zu, got %zu units, expected %zu\n",
                   w==app.edit?"left":"right",offset,got.size(),expected.size());
            throw runtime_error("Split view did not display expected text");
        };
        verify(app.edit,original);verify(app.reader,clean.text);
        if(testTabs){
            // Actual tab strip clicks on the release build. Leave both new
            // tabs blank so closing them cannot save a user's document.
            auto tabClick=[&](bool right,int x,UINT msg=WM_LBUTTONUP){
                int start=right?bounds.right/2+px(7):px(49);
                app.send(app.root,msg,0,MAKELPARAM(start+px(x),px(21)));
                Sleep(100); // allow WM_PAINT to update hit rectangles
            };
            Sleep(120);
            app.send(app.edit,EM_LINESCROLL,0,50);
            auto top=first(app.edit);
            tabClick(true,226);
            require(size(app.reader)==0 && first(app.edit)==top,"Right plus affected left pane");
            verify(app.edit,original);
            tabClick(false,226);
            require(!size(app.reader) && !size(app.edit),"Left plus failed");
            tabClick(false,72);verify(app.edit,original);
            require(first(app.edit)==top && !size(app.reader),"Left tab lost scroll or switched right tab");
            tabClick(true,72);verify(app.reader,clean.text);
            require(first(app.edit)==top && (GetWindowLongW(app.reader,GWL_STYLE)&ES_READONLY),"Right tab lost Read view");
            tabClick(false,275,WM_MBUTTONUP);
            tabClick(true,275,WM_MBUTTONUP);
            verify(app.edit,original);verify(app.reader,clean.text);
            // The right tab has focus. Select the left tab before sending
            // the keyboard events in the two-way editing test below.
            tabClick(false,72);
            app.send(app.edit,EM_LINESCROLL,0,-100);
            puts("Verified independent new, select, restore and middle-click in both tab bars");
        }
        auto left=first(app.edit);app.send(app.reader,EM_LINESCROLL,0,120);
        auto right=first(app.reader);
        require(right>0 && first(app.edit)==left,"Moving right scrolled left");
        app.send(app.edit,EM_LINESCROLL,0,26);
        require(first(app.edit)>left && first(app.reader)==right,"Moving left scrolled right");
        left=first(app.edit);
        auto wheel=[&](HWND w,HWND receiver){
            RECT rect{};GetWindowRect(w,&rect);
            auto point=MAKELPARAM((rect.left+rect.right)/2,(rect.top+rect.bottom)/2);
            app.send(receiver,WM_MOUSEWHEEL,MAKEWPARAM(0,WORD(-WHEEL_DELTA)),point);
            Sleep(150);
            printf("wheel: left=%llu right=%llu\n",first(app.edit),first(app.reader));fflush(stdout);
        };
        wheel(app.reader,app.reader);
        require(first(app.reader)>right && first(app.edit)==left,"Right mouse wheel");
        right=first(app.reader);
        wheel(app.edit,app.edit);
        require(first(app.edit)>left && first(app.reader)==right,"Left mouse wheel");
        left=first(app.edit);wheel(app.reader,app.edit);
        require(first(app.reader)>right && first(app.edit)==left,"Wheel sent to the focused pane");
        right=first(app.reader);wheel(app.edit,app.root);
        require(first(app.edit)>left && first(app.reader)==right,"Wheel sent to the frame");
        app.send(app.edit,EM_SETSEL,3,3);app.send(app.edit,EM_SCROLLCARET);
        auto write=[&](HWND w,int pos,wchar_t ch){
            app.send(w,EM_SETSEL,pos,pos);Sleep(150);
            app.send(w,WM_CHAR,ch,1);original.insert(size_t(pos),1,ch);
        };
        write(app.edit,3,L'X');
        clean.parse(original);
        verify(app.reader,clean.text);
        require(first(app.reader)==right,"Typing moved the Read pane");
        pick(true,1);verify(app.reader,original);
        write(app.reader,4,L'Y');verify(app.edit,original);
        pick(false,0);pick(true,0);
        auto point=int(original.find(L"El sol",original.size()/2));
        md::Projection atStart;atStart.parse(original,{3,3});
        int center=atStart.visible(point);
        app.send(app.reader,EM_SETSEL,center,center);app.send(app.reader,EM_SCROLLCARET);
        Sleep(450);
        md::Projection mid;mid.parse(original,{point,point});
        verify(app.reader,mid.text);
        right=first(app.reader);require(right>100,"Missing middle scroll");
        pick(false,0);
        write(app.edit,5,L'Z');
        mid.parse(original,{point+1,point+1});
        verify(app.reader,mid.text);
        require(first(app.reader)==right,"Left edit moved other Visual pane");
        DWORD a=0,b=0;
        app.send(app.reader,EM_GETSEL,reinterpret_cast<WPARAM>(&a),reinterpret_cast<LPARAM>(&b));
        require(a==b && a==DWORD(mid.visible(point+1)),"Other Visual caret shifted");
        pick(true,0);app.send(app.reader,WM_CHAR,'Q',1);
        original.insert(size_t(point+1),1,L'Q');atStart.parse(original,{6,6});
        verify(app.edit,atStart.text);
        pick(false,3);pick(true,3);clean.parse(original);
        verify(app.reader,clean.text);verify(app.edit,clean.text);
        bool ok=false;
        for(int j=0;j<65 && !ok;++j){
            Sleep(100);string saved;wstring decoded;
            ok=files::read(name,saved)&&files::decode(saved,decoded,fmt)&&decoded==original;
        }
        require(ok,"Split autosave mismatch");
        printf("Split peak_ws=%.3f MiB; middle line=%llu\n",sample(h).peak,right);
        app.close();puts("Verified two-way scroll, edits, live syntax, caret and autosave");return 0;
    }
    if(pairOnly){
        // Move to different paragraphs, including a marked heading and links.
        // Check exact UTF-16 text and caret outside the timed click.
        auto check=[&](HWND w,const md::Projection& expected){
            require(readPane(w)==expected.text,"Unexpected full pane text");
        };
        vector<double> elapsed[2];
        auto timed=[&](int target){
            double start=seconds();app.click(target);
            elapsed[target==0].push_back((seconds()-start)*1000);
        };
        for(int i=0;i<12;++i){
            timed(3);
            if(!i || i==11)check(app.reader,clean);
            size_t offset=(i%3==0?0:i%3==1?original.size()/2:original.size()-block.size());
            auto index=original.find(i%3==0?L"costa":i%3==1?L"ave**":L"guía",offset);
            require(index!=wstring::npos,"Test position");
            int pos=clean.visible(int(index)+1);
            app.send(app.reader,EM_SETSEL,pos,pos);app.send(app.reader,EM_SCROLLCARET);
            timed(0);
            md::Projection live;live.parse(original,{int(index)+1,int(index)+1});
            check(app.edit,live);
            DWORD a=0,b=0;
            app.send(app.edit,EM_GETSEL,reinterpret_cast<WPARAM>(&a),reinterpret_cast<LPARAM>(&b));
            require(a==b && a==DWORD(live.visible(int(index)+1)),"Caret after switch");
        }
        for(int v:{0,1}){
            auto& a=elapsed[v];sort(a.begin(),a.end());
            printf("pair%d n=%zu avg=%.3f median=%.3f max=%.3f\n",v,a.size(),accumulate(a.begin(),a.end(),0.)/a.size(),(a[5]+a[6])/2,a.back());
        }
        app.close();string disk;
        require(files::read(name,disk) && disk==bytes,"Viewing changed the file");
        puts("Verified caret, text and file");return 0;
    }
    auto m=sample(h);printf("idle_ws=%.3f private=%.3f\n",m.ws,m.priv);
    RECT bounds{};GetClientRect(app.root,&bounds);
    auto px=[&](int x){return MulDiv(x,int(GetDpiForWindow(app.root)),96);};
    metrics("hover",[&](int i){
        app.send(app.root,WM_MOUSEMOVE,0,MAKELPARAM(bounds.right-px(i%2?100:132),px(24)));
        UpdateWindow(app.root);
    },80);
    vector<double> change[4];
    auto changeView=[&](int target){
        auto start=seconds();app.click(target);change[target].push_back((seconds()-start)*1000);
        auto n=size(target==3?app.reader:app.edit);
        if(!(target==1||target==2?n>=original.size():n<original.size())){
            printf("view=%d size=%llu raw=%zu editor=%llu preview=%llu\n",target,n,original.size(),size(app.edit),size(app.reader));
            throw runtime_error("Wrong view");
        }
    };
    metrics("cycles",[&](int){for(int target:{1,2,3,2,3,0})changeView(target);},3);
    for(int v:{1,2,3,0}){
        auto& a=change[v];sort(a.begin(),a.end());
        printf("view%d median=%.2f avg=%.2f\n",v,(a[(a.size()-1)/2]+a[a.size()/2])*.5,accumulate(a.begin(),a.end(),0.)/a.size());
    }
    auto point=original.find(L"El sol",original.size()/2);
    require(point!=wstring::npos,"No middle line");
    md::Projection initial;initial.parse(original,{0,0});
    // A cross-process SendMessage can arrive during a pending selection
    // notification. Confirm the actual caret and markup before timing keys.
    auto ready=[&](const wstring& raw,int at){
        md::Projection ref;ref.parse(raw,{at,at});
        DWORD pos=DWORD(ref.visible(at)),a=0,b=0;
        for(int i=0;i<40;i++){
            app.send(app.edit,EM_GETSEL,reinterpret_cast<WPARAM>(&a),reinterpret_cast<LPARAM>(&b));
            if(a==pos && b==pos && IsWindowVisible(app.edit) && readPane(app.edit)==ref.text){
                if(i)printf("Additional wait for caret: %d polls\n",i);
                return;
            }
            Sleep(50);
        }
        printf("Caret expected=%lu actual=(%lu,%lu) text expected=%zu actual=%zu\n",pos,a,b,ref.text.size(),readPane(app.edit).size());
        throw runtime_error("Unexpected caret or projected text");
    };
    require(readPane(app.edit)==initial.text,"Unexpected Visual text after cycle");
    int cursor=initial.visible(int(point));
    app.send(app.edit,EM_SETSEL,cursor,cursor);app.send(app.edit,EM_SCROLLCARET);
    Sleep(350);ready(original,int(point));
    wstring typed=L"Una pequeña ave se acerca al agua y se aleja. ";
    auto type=[&](const char* label){
        metrics(label,[&](int i){
            app.send(app.edit,WM_CHAR,typed[i],1);
        },int(typed.size()));
        Sleep(350);
    };
    type("middle");
    original.insert(point,typed);
    ready(original,int(point+typed.size()));
    app.send(app.edit,EM_SETSEL,0x7fffffff,0x7fffffff);
    app.send(app.edit,EM_SCROLLCARET);Sleep(350);
    ready(original,int(original.size()));
    type("end");
    original+=typed;
    ready(original,int(original.size()));
    auto peak=sample(h);
    printf("peak_ws=%.3f final_ws=%.3f final_private=%.3f\n",peak.peak,peak.ws,peak.priv);
    bool matches=false;
    string disk;wstring saved;
    for(int i=0;i<75 && !matches;i++){
        Sleep(100);
        matches=files::read(name,disk)&&files::decode(disk,saved,fmt)&&saved==original;
    }
    if(!matches){
        // Only generated text. Distinguish delayed saves from a bad insertion
        // or a controller sending input before the native caret has settled.
        auto diagnose=[&](const char* label,const wstring& text){
            size_t i=0;
            while(i<original.size() && i<text.size() && original[i]==text[i])++i;
            printf("%s expected=%zu actual=%zu firstdiff=%zu expectedChar=%04x actualChar=%04x\n",
                   label,original.size(),text.size(),i,unsigned(original[i]),unsigned(text[i]));
        };
        diagnose("disk",saved);
        printf("disk unchanged=%d editor length=%llu\n",int(bytes==disk),size(app.edit));fflush(stdout);
        app.click(1);
        diagnose("source",readPane(app.edit));fflush(stdout);
        throw runtime_error("Saved text differs from expected");
    }
    app.close();puts("Verified exact text after autosave");
    return 0;
}
