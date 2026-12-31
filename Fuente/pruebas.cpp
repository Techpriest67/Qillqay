#include "markdown.hpp"
#include "espaciado.hpp"
#include "archivos.hpp"
#include "recientes.hpp"
#include "quechua.hpp"
#include "tablas.hpp"
#include <dwmapi.h>
#include "temas.hpp"
#include <cmath>
#include <cstdio>
#include <clocale>
#include <random>
using namespace md;
int checks=0;
#define CHECK(condition) do {++checks; if(!(condition)){std::printf("Fallo en linea %d: %s\n",__LINE__,#condition);return 1;}}while(false)
static wstring patch(wstring s,Range r,wstring text){
    Projection p;p.parse(s);
    auto c=p.change(s,r,text);return s.replace(c.range.a,c.range.size(),c.text);
}
static double luminance(COLORREF c){
    auto linear=[](int x){
        double n=x/255.0;
        return n<=.04045?n/12.92:std::pow((n+.055)/1.055,2.4);
    };
    return .2126*linear(GetRValue(c))+.7152*linear(GetGValue(c))+.0722*linear(GetBValue(c));
}
static double contrast(COLORREF a,COLORREF b){
    double x=luminance(a),y=luminance(b);
    return (std::max(x,y)+.05)/(std::min(x,y)+.05);
}
int wmain(){
    CHECK(exportBody(L"").empty());
    CHECK(exportBody(L"  \t\n \n").empty());
    CHECK(exportBody(L"One\n\n* Two\n\n \t\n ")==L"One\n\n* Two");
    CHECK(exportBody(L"One  \nTwo  \n") == L"One  \nTwo  ");
    CHECK(exportBody(L"~~~\n  a\n\n~~~\n\n")==L"~~~\n  a\n\n~~~");
    CHECK(exportBody(L"Unchanged")==L"Unchanged");
    {
        recent::Paths paths;
        for(int n=0;n<15;++n)recent::promote(paths,L"C:\\Notas\\"+std::to_wstring(n)+L".md");
        CHECK(paths.size()==10 && paths.back()==L"C:\\Notas\\5.md");
        recent::promote(paths,L"c:\\NOTAS\\8.MD");
        CHECK(paths.size()==10 && paths.front()==L"c:\\NOTAS\\8.MD" && paths[1]==L"C:\\Notas\\14.md");
        CHECK(recent::label(L"C:\\Café\\A&B.md")==L"A&&B.md    ·    C:\\Café\\");
        CHECK(recent::label(L"D:\\A.md")!=recent::label(L"C:\\A.md"));
        quechua::Lexicon checker;
        CHECK(checker.suggestions(L"huasi").empty());
        CHECK(!checker.load(quechua::cusco,std::string(quechua::cusco.bytes,'X'),false) && !checker.ready());
        CHECK(!checker.load(quechua::southern,"truncated",true));
        CHECK(quechua::apostrophe(L'’') && quechua::apostrophe(L'\'') && !quechua::apostrophe(L'-'));
        // Integration tests are opt-in. Offline CI never contacts a dictionary service.
        wchar_t dir[32768]{};
        if(GetEnvironmentVariableW(L"QILLQAY_TEST_DICTIONARIES",dir,32768)){
            std::setlocale(LC_CTYPE,".UTF8");
            for(auto& model:{quechua::cusco,quechua::southern}){
                std::string data;
                CHECK(files::read(wstring(dir)+L"\\"+model.filename,data));
                CHECK(checker.load(model,data,false));
                CHECK(checker.correct(L"qillqay") && checker.correct(L"wasikunapi"));
                CHECK(checker.correct(L"Ñuqa") && checker.correct(L"p’acha") && !checker.correct(L"wasikkuna"));
                bool cusco=model.bytes==quechua::cusco.bytes;
                CHECK(checker.correct(L"ñuqanchis")==cusco && checker.correct(L"ñuqanchik")!=cusco);
                CHECK(checker.correct(L"hamushani")==cusco && checker.correct(L"hamuchkani")!=cusco);
                auto first=[&](std::wstring_view word,std::wstring_view expected){
                    auto results=checker.suggestions(word);
                    return !results.empty() && results.front()==expected;
                };
                CHECK(first(L"huasimanta",L"wasimanta") && first(L"Huasi",L"Wasi"));
                CHECK(first(L"HUASI",L"WASI") && first(L"p’achaa",L"p’acha"));
                CHECK(first(L"wasmiann",L"wasiman") && first(L"yachaywasmian",L"yachaywasiman"));
                CHECK(checker.suggestions(L"wasi").empty() && checker.suggestions(wstring(49,'a')).empty());
                CHECK(checker.suggestions(L"rimashanki").empty()==cusco);
                if(cusco){
                    CHECK(checker.correct(L"rimasharankin") && checker.suggestions(L"rimasharankin").empty());
                }else{
                    CHECK(first(L"rimashanki",L"rimachkanki"));
                    CHECK(first(L"rimasharanki",L"rimachkarqanki"));
                    CHECK(first(L"rimasharankin",L"rimachkarqankim"));
                    CHECK(first(L"Yachasharani",L"Yachachkarqani"));
                    CHECK(first(L"LLAMK’ASHARANKI",L"LLAMK’ACHKARQANKI"));
                    CHECK(first(L"purishanqui",L"purichkanki"));
                    CHECK(first(L"qillqasharankichik",L"qillqachkarqankichik"));
                    CHECK(first(L"munasharankiraqchu",L"munachkarqankiraqchu"));
                    CHECK(first(L"rimasharankiraqchusina",L"rimachkarqankiraqchusina"));
                    CHECK(first(L"hamusharqankin",L"hamuchkarqankim"));
                    CHECK(first(L"pukllasharanin",L"pukllachkarqanim"));
                    auto choices=checker.suggestions(L"rimasharanki");
                    CHECK(std::find(choices.begin(),choices.end(),L"rimachkaranki")!=choices.end());
                    CHECK(checker.suggestions(L"rimachkaranki").empty());
                    CHECK(checker.suggestions(L"rimachkarqanki").empty());
                    CHECK(first(L"runakunalhamahtacsu",L"runakunallamantachu"));
                    CHECK(checker.suggestions(L"escuelapa").empty());
                }
                for(auto word:{L"Ñanaywan",L"wasikkuna",L"huasipi",L"QOCHA",L"wwasi",L"zzqqq"}){
                    auto results=checker.suggestions(word);
                    CHECK(results.size()<=quechua::Lexicon::suggestionLimit);
                    for(auto& result:results){
                        CHECK(result!=word && checker.correct(result));
                        CHECK(std::count(results.begin(),results.end(),result)==1);
                    }
                }
                if(!cusco){
                    CHECK(checker.load(model,data,true));
                    CHECK(checker.correct(L"qawana") && checker.correct(L"qichwa") && checker.correct(L"llamkay"));
                    CHECK(!checker.correct(L"qhawana") && !checker.correct(L"p'acha") && !checker.correct(L"zzqqq"));
                    CHECK(first(L"p’acha",L"pacha") && first(L"qhatu",L"qatu"));
                    CHECK(first(L"huasi",L"wasi") && first(L"wasmiann",L"wasiman"));
                    CHECK(first(L"llamkasharanki",L"llamkachkarqanki"));
                    for(auto& result:checker.suggestions(L"sach’a"))CHECK(checker.correct(result));
                }
                data[42]^=1;
                CHECK(!checker.load(model,data,false) && checker.ready());
            }
        }
    }
    int light=0,dark=0;
    double minimum=30;
    for(int i=0;i<themes::size;i++){
        auto& t=themes::catalog[i];
        CHECK(themes::lookup(t.id,-1)==i);
        CHECK(t.dark==(i>=themes::classicDark));
        t.dark?++dark:++light;
        auto p=t.colors;
        auto verifyContrast=[&](COLORREF a,COLORREF b){
            double cr=contrast(a,b);minimum=std::min(minimum,cr);return cr>=4.5;
        };
        for(auto bg:{p.bg,p.chrome,p.soft,p.code}){
            CHECK(verifyContrast(p.fg,bg));
            CHECK(verifyContrast(p.accent,bg));
        }
        for(auto bg:{p.bg,p.chrome,p.code})CHECK(verifyContrast(p.muted,bg));
        CHECK(verifyContrast(p.heading,p.bg));
        CHECK(verifyContrast(p.link,p.bg));
        CHECK(verifyContrast(p.quote,p.bg));
        CHECK(verifyContrast(p.headText,p.headBg));
        CHECK(verifyContrast(p.cellText,p.cellBg));
        CHECK(verifyContrast(p.cellText,p.alternate));
        CHECK(verifyContrast(p.lightInk,p.lightBg));
        CHECK(verifyContrast(p.mark,p.bg));
        CHECK(verifyContrast(p.syntax,p.code));
        CHECK(verifyContrast(p.syntax,p.bg));
    }
    CHECK(light==4 && dark==8);
    printf("Temas claros %d, oscuros %d, contraste minimo %.3f:1\n",light,dark,minimum);
    themes::Preferences pref;
    CHECK(!pref.select(-1) && !pref.select(themes::size));
    CHECK(pref.current==themes::classicLight && !pref.dark());
    CHECK(std::wstring_view(themes::catalog[pref.current].name)==L"Tawantinsuyu Claro");
    pref.toggle();CHECK(pref.current==themes::classicDark && pref.dark());
    CHECK(std::wstring_view(themes::catalog[pref.current].name)==L"Tawantinsuyu Oscuro");
    pref.toggle();CHECK(pref.current==themes::classicLight);
    CHECK(pref.select(1));pref.entries[pref.current].value.p.fg=RGB(1,2,3);
    constexpr int monokai=themes::preset(L"monokai");
    CHECK(pref.select(monokai) && pref.dark());
    pref.entries[pref.current].value.p.accent=RGB(44,55,66);
    pref.toggle();CHECK(pref.current==1 && pref.colors().fg==RGB(1,2,3));
    pref.toggle();CHECK(pref.current==monokai && pref.colors().accent==RGB(44,55,66));
    pref.reset(pref.current);
    CHECK(pref.colors().accent==themes::catalog[monokai].colors.accent);
    pref.toggle();CHECK(pref.colors().fg==RGB(1,2,3));
    std::setlocale(LC_CTYPE,".UTF8");
    Projection p;
    using namespace tablas;
    auto t=GridData::make(4,3);
    t.cells[1]={L"Perú",L"Uno | dos",L"3"};
    t.cells[2]={L"**Texto**",L"[url](local.md)",L"Café"};
    t.cells[3]={L"☕",L"A\\|B",L"🦙"};
    t.rules={L":---",L":---:",L"---:"};
    auto base=t.markdown();
    CHECK(t.insert(true,2,5) && t.rows()==9 && t.cells[7][2]==L"Café");
    CHECK(t.insert(false,1,3) && t.cols()==6 && t.cells[1][4]==L"Uno | dos");
    CHECK(t.remove(true,2,5) && t.remove(false,1,3) && t.markdown()==base);
    CHECK(!t.remove(true,0,4)&&!t.remove(false,0,3)&&!t.insert(false,1,129)&&!t.insert(true,-1,1));
    auto md=L"Antes\n\n"+base+L"\n\nDespués";
    auto loc=locate(md,int(md.find(L"Café")));
    CHECK(loc.found && loc.row==2 && loc.col==2 && loc.data.markdown()==base);
    CHECK(loc.data.rules==t.rules && loc.data.cells[3][1]==L"A\\|B");
    CHECK(md.substr(loc.raw.a,loc.raw.size())==base);
    CHECK(!locate(md,0).found && !locate(md,length(md)).found);
    CHECK(!locate(L"~~~\n"+base+L"\n~~~",7).found);
    CHECK(locate(L"a | b\n--- | ---\n1 | 2",1).found);
    CHECK(!locate(L"| a | b |\n| - | - |\n| 1 | 2 | 3 |",1).found);
    CHECK(locate(L"| Nombre |\n| --- |\n| |",2).found);
    CHECK(!locate(L"texto | texto",0).found);
    CHECK(t.insert(true,0,2) && t.remove(true,0,2) && t.markdown()==base);
    CHECK(t.insert(false,3,2) && t.remove(false,3,2) && t.markdown()==base);
    CHECK(create(L"antesdespués",{5,5},t).text==L"\n\n"+base+L"\n\n");
    for(int rows=1;rows<=10;rows++)for(int cols=1;cols<=10;cols++){
        auto test=GridData::make(rows,cols);
        auto serialized=test.markdown();
        auto block=locate(serialized,length(serialized)-1);
        CHECK(block.found && block.data.cells==test.cells && block.data.rules==test.rules);
    }
    wstring demo=L"# Título\n- [x] **Hola**\n[sitio](https://a.b/test_(1))";
    p.parse(demo);
    CHECK(p.text==L"Título\n☑ Hola\nsitio");
    CHECK(patch(demo,{0,1},L"t")==L"# título\n- [x] **Hola**\n[sitio](https://a.b/test_(1))");
    CHECK(patch(L"**uno** dos",{0,3},L"")==L" dos");
    CHECK(patch(L"**uno** dos",{0,3},L"dos")==L"**dos** dos");
    CHECK(patch(L"ir a [web](url)",{5,8},L"casa")==L"ir a [casa](url)");
    CHECK(patch(L"ir a [web](url)",{5,8},L"")==L"ir a ");
    CHECK(patch(L"- [ ] azul",{0,1},L"")==L"azul");
    CHECK(patch(L"- [x] azul",{2,6},L"verde")==L"- [x] verde");
    CHECK(patch(L"**ABC**D",{1,4},L"")==L"**A**");
    CHECK(patch(L"A**BCD**",{0,3},L"")==L"**D**");
    CHECK(patch(L"### hola",{0,4},L"algo")==L"### algo");
    CHECK(patch(L"**hola**",{0,4},L"nada")==L"**nada**");
    CHECK(countWords(L"¡Hola, Perú!  Dos\nlíneas.")==4);
    CHECK(patch(L"**hola**",{4,4},L" ")==L"**hola** ");
    CHECK(patch(L"fue *ayer*",{8,8},L" ")==L"fue *ayer* ");
    CHECK(patch(L"***ABC***D",{1,4},L"")==L"***A***");
    CHECK(patch(L"| A | B |",{2,3},L"C")==L"| C | B |");
    p.parse(L"~~~md\n# **prueba**\n~~~\n\\*hola\\*");
    CHECK(p.text==L"~~~md\n# **prueba**\n~~~\n*hola*");
    CHECK(difference(L"aaaa",L"aaa",1).range.a==1);
    // Live preview is a view only, never a change to the backing Markdown.
    wstring live=L"## Un **título**\n> [sitio](https://ejemplo.org) y *nota*\n- [x] ~~hecho~~\n";
    p.parse(live);
    int words=p.words();
    p.parse(live,{4,4});
    CHECK(p.text==L"## Un título\n│ sitio y nota\n☑ hecho\n" && p.words()==words);
    auto lf=difference(L"uno\n\nTítulo",L"uno\n\n\nTítulo",5);
    CHECK(lf.range.a==4 && lf.range.b==4 && lf.text==L"\n");
    auto hash=p.change(live,{0,1},L"");
    CHECK(hash.range.a==0 && hash.range.b==1 && hash.text.empty());
    p.parse(live,{9,9});
    auto star=p.change(live,{6,7},L"");
    CHECK(star.range.a==6 && star.range.b==7 && star.text.empty());
    p.parse(live,{20,20});
    CHECK(p.text==L"Un título\n> [sitio](https://ejemplo.org) y nota\n☑ hecho\n" && p.words()==words);
    int url=int(live.find(L"https:"));
    auto link=p.change(live,{p.visible(url),p.visible(url+5)},L"http");
    CHECK(link.range.a==url && link.range.b==url+5 && link.text==L"http");
    p.parse(live,{0,length(live)});
    CHECK(p.text==live && p.words()==words);
    for(int i=0;i<=length(live);++i)CHECK(p.caret(p.visible(i))==i);
    p.parse(L"# \n## *x*\n",{0,0});
    CHECK(p.text==L"# \nx\n" && p.caret(2)==2);
    p.parse(L"### **a**\n> b\n# c",{3,12});
    CHECK(p.text==L"### **a**\n> b\nc");
    wstring syntax=L"![flor](foto.png) \x60x\x60 \\* **sí** _a_ ***hola***";
    p.parse(syntax,{2,2});CHECK(p.text==L"![flor](foto.png) x * sí a hola");
    wstring picture=L"![Vista|75%](<foto 1.png>)";
    p.parse(picture);CHECK(p.text==L"▧" && p.spans.size()==1 && p.words()==0);
    CHECK(p.caret(1)==length(picture) && p.map({0,1}).b==length(picture));
    auto image=p.spans.front();CHECK(imagePercent(picture,image)==75);
    auto change=resizedImage(picture,image,50);
    auto adjusted=picture;adjusted.replace(change.range.a,change.range.size(),change.text);
    CHECK(adjusted==L"![Vista|50%](<foto 1.png>)");
    change=resizedImage(picture,image,0);
    adjusted=picture;adjusted.replace(change.range.a,change.range.size(),change.text);
    CHECK(adjusted==L"![Vista](<foto 1.png>)");
    auto cut=p.change(picture,{0,1},L"");CHECK(cut.range.a==0 && cut.range.b==length(picture));
    p.parse(picture,{0,0});CHECK(p.text==picture);
    wstring invalid=L"![Vista|200%](foto.png)";p.parse(invalid);
    CHECK(imagePercent(invalid,p.spans[0])==0);
    p.parse(L"~~~md\n# **prueba**\n~~~\n\\*hola\\*",{6,6});
    CHECK(p.text==L"~~~md\n# **prueba**\n~~~\n*hola*");
    History h;wstring raw=L"ok";Range sel{2,2};
    h.push({0,L"",L"o",{0,0},{1,1}},true);
    h.push({1,L"",L"k",{1,1},{2,2}},true);
    CHECK(h.step(raw,sel,false) && raw.empty() && sel.a==0);
    CHECK(h.step(raw,sel,true) && raw==L"ok" && sel.b==2);
    files::Format f;std::string data;
    for(std::string bytes:{"","\xef\xbb\xbf","# Añadir\r\n🐈\nÚltimo\r","\xef\xbb\xbf**A**\r\n","hola\n\n","a\rb\r"}){
        CHECK(files::decode(bytes,raw,f));
        CHECK(files::encode(raw,data,f) && bytes==data);
    }
    CHECK(!files::decode(std::string("a\0x",3),raw,f));
    CHECK(!files::decode("\xff",raw,f));
    CHECK(!files::encode(wstring(1,wchar_t(0xD800)),data,f));
    wstring file=L"prueba-"+std::to_wstring(GetCurrentProcessId())+L"-ñ.md";
    std::string original="original",nuevo="nuevo";
    CHECK(files::save(file,original,nullptr)==files::Ok);
    CHECK(files::save(file,nuevo,nullptr)==files::Conflict);
    CHECK(files::save(file,nuevo,&original)==files::Ok);
    CHECK(files::save(file,original,&original)==files::Conflict);
    CHECK(files::read(file,data) && data==nuevo);
    CHECK(DeleteFileW(file.c_str()));
    std::mt19937 rnd(6571);
    wstring chars=L" #__***~~~[x]()!\n->áa\\";
    for(int n=0;n<4000;n++){
        wstring s;
        for(int i=0,k=int(rnd()%100);i<k;++i) s+=chars[rnd()%chars.size()];
        p.parse(s);
        CHECK(p.source.size()==p.text.size() && std::is_sorted(p.source.begin(),p.source.end()));
        int a=int(rnd()%(p.text.size()+1)),b=int(rnd()%(p.text.size()+1));
        auto c=p.change(s,{std::min(a,b),std::max(a,b)},n%2?L"a":L"");
        CHECK(c.range.a>=0 && c.range.a<=c.range.b && c.range.b<=length(s));
        int point=int(rnd()%(s.size()+1)),cleanWords=p.words();
        p.parse(s,{point,point});
        CHECK(p.source.size()==p.text.size() && std::is_sorted(p.source.begin(),p.source.end()));
        CHECK(p.caret(p.visible(point))==point && p.words()==cleanWords);
        for(auto &span:p.spans)CHECK(span.show.a>=0 && span.show.b<=length(p.text) && span.show.b>=span.show.a);
    }
    // Differential test: compare every rendered code unit, span and offset
    // to a complete parse, both for live editing and a clean split preview.
    auto sameRange=[](Range x,Range y){return x.a==y.a && x.b==y.b;};
    auto sameProjection=[&](const Projection& x,const Projection& y){
        if(x.words()!=y.words() || x.extraWords!=y.extraWords || x.text!=y.text || x.source!=y.source ||
           x.openFence!=y.openFence || x.size!=y.size || !sameRange(x.live,y.live) || x.spans.size()!=y.spans.size())return false;
        for(size_t i=0;i<x.spans.size();i++){
            auto& m=x.spans[i];auto& n=y.spans[i];
            if(m.exposed!=n.exposed || m.style!=n.style || !sameRange(m.show,n.show)||!sameRange(m.raw,n.raw)||
                !sameRange(m.inside,n.inside)||!sameRange(m.target,n.target))return false;
        }
        return true;
    };
    wstring labels[]={L"el **cielo**",L"## Árbol",L"> _ave_",L"- [x] pez",L"~~~",L"~~~js",
        L"![flor](ruta.png)",L"",L"**a [b](c)**",L"| prueba |",L"__abc__",L"\x60\x60\x60",L"## ",L"\\*n\\*",L"---"};
    int partial=0,complete=0;
    for(int k=0;k<6000;++k){
        wstring s;
        for(int j=0;j<9;++j){
            if(j)s+=L'\n';
            s+=labels[rnd()%std::size(labels)];
        }
        int i=int(rnd()%(s.size()+1)),a=lineStart(s,i),b=lineEnd(s,i);
        spacing::Plan normalize(s);
        auto patch=normalize.patch(s);
        auto aligned=s;
        aligned.replace(patch.range.a,patch.range.size(),patch.text);
        CHECK(spacing::Plan(aligned).edits.empty());
        CHECK(normalize.map(length(s))==length(aligned));
        auto content=[](wstring t){t.erase(std::remove(t.begin(),t.end(),L'\n'),t.end());return t;};
        CHECK(content(s)==content(aligned));
        if(i<length(s) && s[i]!=L'\n')CHECK(aligned[normalize.map(i)]==s[i]);
        // Switching the visible syntax on and off must agree with a fresh
        // parse down to individual spans, caret offsets and the cached count.
        Projection fromReader,fromVisual;
        fromReader.parse(s);fromReader.words();
        fromVisual.parse(s,{i,i});
        CHECK(fromReader.toggleLine(s,{a,b},{i,i}) && sameProjection(fromReader,fromVisual));
        CHECK(fromReader.toggleLine(s,{a,b},{i,i}));
        fromVisual.parse(s);
        CHECK(sameProjection(fromReader,fromVisual));
        int erase=int(rnd()%(b-i+1));
        wstring inserted=labels[rnd()%std::size(labels)];
        auto changed=s;changed.replace(i,erase,inserted);
        int peerPos=k%2?0:length(s);
        int nextPos=k%2?0:length(changed);
        Projection peer,expectedPeer;
        peer.parse(s,{peerPos,peerPos});peer.words();
        expectedPeer.parse(changed,{nextPos,nextPos});
        if(!peer.patchOtherLine(changed,{a,b},{nextPos,nextPos}))peer.parse(changed,{nextPos,nextPos});
        CHECK(sameProjection(peer,expectedPeer));
        for(bool liveMode:{true,false}){
            Projection copy,oracle;
            Range oldSel=liveMode?Range{i,i}:Range{-1,-1};
            int atEnd=i+length(inserted);
            Range newSel=liveMode?Range{atEnd,atEnd}:Range{-1,-1};
            copy.parse(s,oldSel);copy.words();
            oracle.parse(changed,newSel);
            if(copy.patchLine(changed,{a,b},newSel))++partial;
            else{++complete;copy.parse(changed,newSel);}
            CHECK(sameProjection(copy,oracle));
        }
    }
    CHECK(partial>4000 && complete>1000);
    printf("Comparacion incremental: %d locales y %d completas.\n",partial,complete);
    std::printf("%d verificaciones correctas.\n",checks);
}
