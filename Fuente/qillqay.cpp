#include "archivos.hpp"
#include "recientes.hpp"
#include "quechua.hpp"
#include "actualizaciones.hpp"
#include "escalado.hpp"
#include "markdown.hpp"
#include "ayuda.hpp"
#include "qillqay_plugin.h"
namespace plugins{inline void notify(int id);inline bool pinned();}
#include <windowsx.h>
#include <richedit.h>
#include <shellapi.h>
#include <shlobj.h>
#include <commdlg.h>
#include <commctrl.h>
#include <dwmapi.h>
#include <uxtheme.h>
#include <spellcheck.h>
#include <wrl/client.h>
#include <clocale>
#include <memory>
#include <cstdio>
#pragma comment(linker,"/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
using Microsoft::WRL::ComPtr;
using namespace md;
using std::to_wstring;
using std::vector;
using std::min;
using std::max;
using std::clamp;
#include "guion.hpp"
enum Mode {Visual, Source, Split, Reader};
enum Id {Menu=100,New,Open,Save,SaveAs,Close,Exit,Print,AutoSave,RegisterMD,Undo,Redo,SelectAll,
    Find,Next,ReplaceOne,ReplaceAll,HideFind,Concentrate,Theme,ThemeGallery,Font,ZoomIn,ZoomOut,ResetZoom,EditTheme,
    FormatMenu,H1,H2,H3,Paragraph,Strong,Emphasis,Cross,Mono,HighlightText,Unordered,Ordered,Todo,Blockquote,Hyperlink,Picture,Grid,More,
    Spelling,Spanish,English,NoSpell,About,Guide,QuickGuide,PluginGuide,LoadPlugin,LangEs,LangEn,LangQu,SavePortable,PasteEmbedded,PasteFolder,CompressOff,CompressBalanced,CompressCompact,WrapTables,SlideTables,OpenInTab,OpenInWindow,Chanka,Collao,Unified,ClearRecent,CheckUpdates,AutoUpdates,ScriptToggle,ScriptTools,ScriptTags,Footnote,ExportHtml,NormalizeSpacing,ShowMarks,ModeStart=200,PaneNext=210,PanePick=220,PaneView=230,PaneNew=240,ViewMenu=250,RecentStart=320,TabStart=1000,TabX=2000,RightTab=3000,RightX=4000};
enum Timer : UINT_PTR {paintTimer=1,saveTimer,statsTimer,spellTimer,pdfTimer,peerTimer,imageTimer,writerTimer,dictionaryTimer,updateTimer};
constexpr UINT liveSelection=WM_APP+26;
bool liveQueued=false;
// A selection in RichEdit has a fixed end and a moving end. Background
// formatting restores sorted offsets and would silently swap those ends.
bool deferredPaint=false,deferredSpell=false;
constexpr int visualLimit=1024*1024;
struct PicturePreview {
    int width=0,height=0;
    UINT originalW=0,originalH=0;
    std::string bytes;
};
struct Attachment {
    wstring name;
    std::shared_ptr<const std::string> bytes;
    wstring folder;
    std::string mime{}; // Non-empty for in-document image definitions.
    mutable std::shared_ptr<const PicturePreview> preview{};
};
struct Document {
    // Only the last checked viewport. Anchor marks to Markdown, since exposing
    // a link or heading can move the displayed text without editing the file.
    struct Wave {Range source;wstring word;};
    vector<Wave> waves;
    vector<Attachment> pictures;
    wstring path,raw;
    std::string disk,footer;
    vector<wstring> savedImages;
    files::Format format;
    History history;
    Range sel;
    POINT scroll{};
    Mode mode=Visual;
    int words=0,draft=0;
    bool dirty=false,blocked=false,guide=false;
    ULONGLONG changed=0;
    wstring title() const {
        if(guide)return tx(L"Ayuda",L"Help",L"Yanapay");
        if(!path.empty())return files::name(path);
        return tx(L"Sin título ",L"Untitled ",L"Mana sutiyuq ")+to_wstring(draft);
    }
};
#include "temas.hpp"
enum class Compression {Off,Balanced,Compact};
struct Config : themes::Preferences{
    wstring file;
    bool autosave=true,slideTables=false;
    // Explorer launches read this directly. A stale window must never
    // overwrite another window's choice when saving unrelated settings.
    bool openInTabs()const{
        return file.empty() || GetPrivateProfileIntW(L"Qillqay",L"OpenInTabs",1,file.c_str())!=0;
    }
    bool setOpenInTabs(bool tabs)const{
        if(file.empty())return false;
        CreateDirectoryW(files::dir(file).c_str(),nullptr);
        return WritePrivateProfileStringW(L"Qillqay",L"OpenInTabs",tabs?L"1":L"0",file.c_str())!=FALSE;
    }
    // Other Qillqay windows may have changed this preference since launch.
    // Read it when showing the menu or pasting, never on the typing path.
    bool embedOnPaste()const{
        return file.empty() || GetPrivateProfileIntW(L"Qillqay",L"EmbedPastedImages",1,file.c_str())!=0;
    }
    bool setEmbedOnPaste(bool inside)const{
        if(file.empty())return false;
        CreateDirectoryW(files::dir(file).c_str(),nullptr);
        return WritePrivateProfileStringW(L"Qillqay",L"EmbedPastedImages",inside?L"1":L"0",file.c_str())!=FALSE;
    }
    Compression compression()const{
        UINT mode=file.empty()?1:GetPrivateProfileIntW(L"Qillqay",L"PasteCompression",1,file.c_str());
        return mode<=2?Compression(mode):Compression::Balanced;
    }
    bool setCompression(Compression mode)const{
        if(file.empty())return false;
        CreateDirectoryW(files::dir(file).c_str(),nullptr);
        return WritePrivateProfileStringW(L"Qillqay",L"PasteCompression",to_wstring(int(mode)).c_str(),file.c_str())!=FALSE;
    }
    // Missing preference defaults to daily checks. Preserve explicit opt-outs
    // across upgrades and changes made in another window.
    bool autoUpdates()const{
        return !file.empty() && GetPrivateProfileIntW(L"Qillqay",L"AutoUpdates",1,file.c_str())==1;
    }
    bool setUpdates(bool enabled)const{
        if(file.empty())return false;
        CreateDirectoryW(files::dir(file).c_str(),nullptr);
        return WritePrivateProfileStringW(L"Qillqay",L"AutoUpdates",enabled?L"1":L"0",file.c_str())!=FALSE;
    }
    // Write the pair together. Hex text preserves accented words in ANSI INIs.
    ScriptWords scriptWords;
    ScriptWords readScriptWords()const{
        if(file.empty())return {};
        wchar_t buffer[ScriptWords::limit*8+4]{};
        GetPrivateProfileStringW(L"Qillqay",L"ScriptWords",L"",buffer,int(std::size(buffer)),file.c_str());
        View value(buffer);auto pos=value.find(L'|');
        wstring time,alt;ScriptWords result;
        if(pos!=View::npos && themes::unpackName(value.substr(0,pos),time,ScriptWords::limit) &&
           themes::unpackName(value.substr(pos+1),alt,ScriptWords::limit))
            makeScriptWords(time,alt,result);
        return result;
    }
    bool saveScriptWords(const ScriptWords& values)const{
        if(file.empty())return false;
        CreateDirectoryW(files::dir(file).c_str(),nullptr);
        auto pack=[](const wstring& tag){return themes::packName(tag.substr(1,tag.size()-2));};
        auto encoded=pack(values.time)+L"|"+pack(values.alt);
        return WritePrivateProfileStringW(L"Qillqay",L"ScriptWords",encoded.c_str(),file.c_str())!=FALSE;
    }
    // Only suppress automatic script help. Ctrl+F1 can always reverse it.
    bool hideScriptGuide()const{
        return !file.empty() && GetPrivateProfileIntW(L"Qillqay",L"HideScriptGuide",0,file.c_str())==1;
    }
    bool setHideScriptGuide(bool hide)const{
        if(file.empty())return false;
        CreateDirectoryW(files::dir(file).c_str(),nullptr);
        return WritePrivateProfileStringW(L"Qillqay",L"HideScriptGuide",hide?L"1":L"0",file.c_str())!=FALSE;
    }
    // Import once per Windows account, without changing a newer profile.
    // Preserve line endings, unrecognised settings, ANSI and UTF-16LE INIs.
    static void importProfile(const wstring& source,const wstring& target){
        if(GetFileAttributesW(target.c_str())!=INVALID_FILE_ATTRIBUTES)return;
        std::string data;
        if(!files::read(source,data,1024*1024) || data.empty())return;
        const bool unicode=data.compare(0,2,"\xff\xfe")==0;
        auto bytes=[&](const char* text){
            std::string out;
            for(;*text;++text){out+=*text;if(unicode)out+='\0';}
            return out;
        };
        auto migrate=[&](const char* oldName,const char* newName){
            auto from=bytes(oldName),to=bytes(newName);
            for(size_t i=0;(i=data.find(from,i))!=std::string::npos;i+=to.size())
                data.replace(i,from.size(),to);
        };
        migrate(legacy::section,"[Qillqay]");
        migrate(legacy::light,"qillqay-claro");
        migrate(legacy::dark,"qillqay-oscuro");
        CreateDirectoryW(files::dir(target).c_str(),nullptr);
        files::save(target,data,nullptr);
    }
    void read(const wstring& profile={}){
        if(profile.empty()){
        wchar_t path[MAX_PATH]={};
        if(FAILED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,SHGFP_TYPE_CURRENT,path)))return;
        file=wstring(path)+L"\\Qillqay\\Qillqay.ini";
#ifndef QILLQAY_VALIDAR
        importProfile(wstring(path)+legacy::profile,file);
#endif
        }else file=profile;
        auto get=[&](LPCWSTR k,int def){return int(GetPrivateProfileIntW(L"Qillqay",k,def,file.c_str()));};
        DWORD light=1,bytes=sizeof light;
        RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",L"AppsUseLightTheme",RRF_RT_REG_DWORD,nullptr,&light,&bytes);
        // Setup supplies the default for new profiles. A user's choice wins.
        DWORD initial=0;
        bytes=sizeof(initial);
        if(profile.empty())RegGetValueW(HKEY_LOCAL_MACHINE,L"Software\\Qillqay",L"DefaultLanguage",
            RRF_RT_REG_DWORD,nullptr,&initial,&bytes);
        uiLanguage=clamp(get(L"Idioma",initial<=2?int(initial):0),0,2);
        loadThemes(file.c_str(),get(L"Oscuro",light==0)!=0);
        // Pre-0.5 used localized INI keys. Preserve the active language's value
        // until the first write of the language-independent setting.
        autosave=get(L"AutoSaveEnabled",get(tx(L"Autoguardado",L"Autosaved",L"Kikillan waqaychasqa"),get(L"Autoguardado",1)))!=0;
        slideTables=get(L"SlideTables",0)!=0;
        scriptWords=readScriptWords();

    }
    void write(){
        if(file.empty())return;
        CreateDirectoryW(files::dir(file).c_str(),nullptr);
        auto put=[&](LPCWSTR k,int value){WritePrivateProfileStringW(L"Qillqay",k,to_wstring(value).c_str(),file.c_str());};
        put(L"Idioma",uiLanguage);put(L"Oscuro",dark());put(L"AutoSaveEnabled",autosave);put(L"Puntos",baseSize);
        saveThemes(file.c_str());
        WritePrivateProfileStringW(L"Qillqay",L"Fuente",baseFace.c_str(),file.c_str());
    }
} cfg;
// View scale is independent of the saved theme and PDF font size.
int zoomPercent=100;
int viewPoints(){return MulDiv(cfg.fontSize,zoomPercent,100);}
int viewTwips(int extra=0){return 10*MulDiv((cfg.fontSize+extra)*2,zoomPercent,100);}
HWND win,editor,preview,findBox,replaceBox,tip;
HBRUSH fieldBrush;
HINSTANCE instance;
int dpi=96,active=-1,firstTab=0,hover=-1,areaY=0,areaH=0;
bool busy=false,focusMode=false,finding=false,tracking=false,ready=false,composing=false;
vector<std::unique_ptr<Document>> docs;
Projection projection;
Palette pal;
wstring statusText,spellLang;
ComPtr<ISpellChecker> speller;
// Optional local fallback for a PC with Calibre but no Spanish language pack.
// The C interface and dictionary are loaded from that installation only on request.
struct SpanishEngine {
    HMODULE module=nullptr;
    void* dict=nullptr;
    using Init=void* (__cdecl*)(const char*,const char*);
    using Release=void (__cdecl*)(void*);
    using Check=int (__cdecl*)(void*,const char*);
    Release release=nullptr;
    Check check=nullptr;
    template<typename T> T get(const char* name){
        FARPROC fn=GetProcAddress(module,name);T p=nullptr;
        static_assert(sizeof fn==sizeof p);memcpy(&p,&fn,sizeof p);return p;
    }
    void reset(){
        if(dict)release(dict);
        if(module)FreeLibrary(module);
        dict=nullptr;module=nullptr;
    }
    ~SpanishEngine(){reset();}
    bool start(){
        reset();
        module=LoadLibraryExW(L"C:\\Program Files\\Calibre2\\app\\bin\\libhunspell.dll",nullptr,
            LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
        if(!module)return false;
        auto create=get<Init>("Hunspell_create");
        release=get<Release>("Hunspell_destroy");check=get<Check>("Hunspell_spell");
        constexpr char base[]="C:\\Program Files\\Calibre2\\app\\resources\\dictionaries\\es-ES\\es-ES";
        std::string aff=std::string(base)+".aff",dic=std::string(base)+".dic";
        if(create && release && check && GetFileAttributesA(aff.c_str())!=INVALID_FILE_ATTRIBUTES &&
            GetFileAttributesA(dic.c_str())!=INVALID_FILE_ATTRIBUTES)dict=create(aff.c_str(),dic.c_str());
        if(!dict){reset();return false;}
        spellLang=L"es-ES";return true;
    }
    bool correct(View word){
        if(word.empty() || word.size()>96)return true;
        char utf8[400]{};
        if(!WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,word.data(),length(word),utf8,399,nullptr,nullptr))return true;
        return check(dict,utf8)!=0;
    }
} spanish;
quechua::Lexicon lexicon;
bool checking(){return speller || spanish.dict || lexicon.ready();}
int pending=0;
LPCWSTR inlineMark(int id){
    return id==Strong?L"**":id==Emphasis?L"*":id==Cross?L"~~":id==HighlightText?L"==":L"\x60";
}
struct Hit{RECT r;int id;wstring hint;};
vector<Hit> hits;
HFONT regular,smallFont,heavy,slant;
int px(int v){return MulDiv(v,dpi,96);}
Document& doc(){return *docs[active];}
bool visual(){return doc().mode==Visual || doc().mode==Reader;}
// One document owns the text, disk state and undo history. The inactive
// side owns only its view. The focused side uses the regular editor state.
struct SecondPane {
    int index=-1;
    bool right=false,stale=false;
    Range row{-1,-1};
    int oldLength=0;
    int wheel[2]{};
    Mode mode=Reader;
    Range sel{};
    POINT scroll{};
    Projection view;
    bool open()const{return index>=0;}
    Document& file()const{return *docs[index];}
    HWND window()const{return right?editor:preview;}
} sidePane;
// Only two controls are ever mounted. Hidden tabs keep a small view state,
// while docs owns the Markdown, changes on disk and history for both groups.
struct PaneTab {
    int index;
    Mode mode;
    Range sel;
    POINT scroll;
    void restore()const{
        auto& d=*docs[index];
        d.mode=d.guide?Reader:d.raw.size()>visualLimit?Source:mode;
        d.sel.a=clamp(sel.a,0,length(d.raw));
        d.sel.b=clamp(sel.b,d.sel.a,length(d.raw));
        d.scroll=scroll;
    }
};
struct TabGroup {
    vector<PaneTab> tabs;
    int first=0;
    int find(int index)const{
        for(int i=0;i<int(tabs.size());++i)if(tabs[i].index==index)return i;
        return -1;
    }
    void rememberView(PaneTab tab){
        int at=find(tab.index);
        if(at<0)tabs.push_back(tab);
        else tabs[at]=tab;
    }
};
TabGroup groups[2];
int visibleDoc(bool right){return sidePane.right==right?active:sidePane.index;}
HWND surface(){
    if(sidePane.open())return sidePane.right?preview:editor;
    return doc().mode==Reader?preview:editor;
}
bool editable(HWND w){return active>=0 && w==surface() && doc().mode!=Reader;}

LRESULT send(HWND w,UINT msg,WPARAM a=0,LPARAM b=0){return SendMessageW(w,msg,a,b);}
template<class T> LRESULT ptr(HWND w,UINT msg,WPARAM a,T* b){return send(w,msg,a,reinterpret_cast<LPARAM>(b));}
void alert(const wstring& message){MessageBoxW(win,message.c_str(),L"Qillqay",MB_OK|MB_ICONWARNING);}
void invalidate(){InvalidateRect(win,nullptr,FALSE);}
void invalidateFooter(){
    if(focusMode)return;
    RECT r{};GetClientRect(win,&r);r.top=max(0L,r.bottom-px(30));InvalidateRect(win,&r,FALSE);
}
void invalidateButton(int id){
    if(id<0)return;
    for(const auto& h:hits)if(h.id==id)InvalidateRect(win,&h.r,FALSE);
}
void setHover(int id){
    if(id==hover)return;
    send(tip,TTM_POP);invalidateButton(hover);hover=id;invalidateButton(hover);
}
void syncReplaceBox(){
    if(!finding)return;
    bool show=doc().mode!=Reader;
    if(bool(GetWindowLongW(replaceBox,GWL_STYLE)&WS_VISIBLE)==show)return;
    if(!show && GetFocus()==replaceBox)SetFocus(findBox);
    ShowWindow(replaceBox,show?SW_SHOWNA:SW_HIDE);
    RECT bar{};GetClientRect(win,&bar);
    bar.top=focusMode?0:px(90);bar.bottom=bar.top+px(46);
    InvalidateRect(win,&bar,FALSE);
}
void updateTitle(){
    syncReplaceBox();
    auto &d=doc();
    SetWindowTextW(win,((d.dirty?L"• ":wstring())+d.title()+L"  —  Qillqay").c_str());
    invalidate();
}
Range selection(HWND w,int* total=nullptr){
    CHARRANGE r{};ptr(w,EM_EXGETSEL,0,&r);
    GETTEXTLENGTHEX l{GTL_NUMCHARS|GTL_PRECISE,1200};
    int n=max(0,int(send(w,EM_GETTEXTLENGTHEX,reinterpret_cast<WPARAM>(&l))));
    if(total)*total=n;
    return {clamp(int(r.cpMin),0,n),clamp(int(r.cpMax),0,n)};
}
void selectRange(HWND w,Range r){
    CHARRANGE c{r.a,r.b};ptr(w,EM_EXSETSEL,0,&c);
}
wstring controlText(HWND w){
    int n=GetWindowTextLengthW(w);
    wstring s(n+1,0);s.resize(GetWindowTextW(w,s.data(),n+1));return s;
}
wstring richText(HWND w,bool withImages=false){
    GETTEXTLENGTHEX l{GTL_NUMCHARS|GTL_PRECISE,1200};
    int n=int(send(w,EM_GETTEXTLENGTHEX,reinterpret_cast<WPARAM>(&l)));
    if(n<0) return {};
    wstring s(n+2,0);
    GETTEXTEX g{DWORD(s.size()*sizeof(wchar_t)),DWORD(withImages?GT_RAWTEXT:GT_DEFAULT),1200,nullptr,nullptr};
    auto count=send(w,EM_GETTEXTEX,reinterpret_cast<WPARAM>(&g),reinterpret_cast<LPARAM>(s.data()));
    s.resize(size_t(max<LRESULT>(count,0)));
    if(withImages)std::replace(s.begin(),s.end(),wchar_t(0xFFFC),L'▧');
    std::replace(s.begin(),s.end(),L'\r',L'\n');return s;
}
void remember(){
    if(active<0 || !ready) return;
    auto &d=doc();auto r=selection(surface());
    d.sel=visual()?projection.map(r):r;ptr(surface(),EM_GETSCROLLPOS,0,&d.scroll);
}
void arm(UINT_PTR id,UINT delay){SetTimer(win,id,delay,nullptr);}
// Pending work uses transient display offsets, unlike Document::waves.
vector<Range> spellMarks;
void forgetSpelling(){
    spellMarks.clear();
    for(auto& d:docs)d->waves.clear();
}
vector<Range> visibleWaves(const Document& file,const Projection& view,Range part={-1,-1}){
    vector<Range> result;
    if(!checking() || file.mode!=Visual || file.waves.empty())return result;
    result.reserve(file.waves.size());
    auto joined=[&](int i,int direction){
        if(i<0 || i>=length(view.text))return false;
        if(iswalpha(view.text[i]))return true;
        int next=i+direction;
        return lexicon.ready() && quechua::apostrophe(view.text[i]) &&
            next>=0 && next<length(view.text) && iswalpha(view.text[next]);
    };
    for(const auto& mark:file.waves){
        Range r{view.visible(mark.source.a),view.visible(mark.source.b)};
        if(part.a>=0 && (r.a<part.a || r.b>part.b))continue;
        // A boundary edit can join two words, or reveal markup inside one.
        if(r.empty() || joined(r.a-1,-1) || joined(r.b,1) ||
           view.text.compare(r.a,r.size(),mark.word)!=0)continue;
        result.push_back(r);
    }
    return result;
}
void rememberWave(Range r){
    doc().waves.push_back({projection.map(r),projection.text.substr(r.a,r.size())});
}
void underlineWord(HWND w){
    CHARFORMAT2W cf{};cf.cbSize=sizeof(cf);cf.dwMask=CFM_UNDERLINETYPE|CFM_UNDERLINE;
    cf.dwEffects=CFE_UNDERLINE;cf.bUnderlineType=CFU_UNDERLINEWAVE;cf.bUnderlineColor=6;
    ptr(w,EM_SETCHARFORMAT,SCF_SELECTION,&cf);
}
void scheduleSpell(UINT delay){
    spellMarks.clear();deferredSpell=false;
    if(checking() && active>=0 && doc().mode!=Reader)arm(spellTimer,delay);
    else KillTimer(win,spellTimer);
}
#include "desplazamiento.hpp"
namespace script {void toggle();void tools(int choice=0);bool complete();void editWords();}
void action(int id);
void layout();
void render(bool refresh=true,bool ensure=false,bool switching=false);
struct FrameUpdate {
    bool visible=IsWindowVisible(win)!=FALSE;
    FrameUpdate(){if(visible)send(win,WM_SETREDRAW,FALSE);}
    ~FrameUpdate(){
        if(!visible)return;
        send(win,WM_SETREDRAW,TRUE);
        RedrawWindow(win,nullptr,nullptr,RDW_INVALIDATE|RDW_FRAME|RDW_ERASE|RDW_ALLCHILDREN|RDW_UPDATENOW);
    }
};
// Normal keystrokes only need to restyle their own line. Full document
// changes go through formato::stream unless RichEdit normalizes the text.
namespace tablas {
    inline void measure(HWND,const Projection&,const Document&);
    inline bool selectCell(HWND);
    inline void adjustCellEdit(Range,Patch&);
    struct StillGrid {int raw;RECT box;};
    inline vector<StillGrid> cleanGrids(HWND);
    inline void preserveGrids(HWND,const vector<StillGrid>&);
}
#include "espaciado.hpp"
int editedLine=-1;
bool showMarks=false;
void formatControl(HWND w,bool formatted,Range part={-1,-1},const Projection& view=projection){
    bool local=part.a>=0;
    if(local && part.b>length(view.text))return;
    const auto& file=sidePane.open() && w==sidePane.window()?sidePane.file():doc();
    bool scripted=formatted && scriptMark(file.raw).present;
    const auto& p=pal;
    if(!local)send(w,EM_SETBKGNDCOLOR,0,p.bg);
    CHARFORMAT2W base{};base.cbSize=sizeof(base);
    base.dwMask=CFM_FACE|CFM_SIZE|CFM_COLOR|CFM_BOLD|CFM_ITALIC|CFM_UNDERLINE|CFM_STRIKEOUT|CFM_BACKCOLOR;
    base.yHeight=viewTwips();base.crTextColor=p.fg;base.crBackColor=p.bg;
    wcscpy_s(base.szFaceName,formatted?(scripted?L"Courier New":cfg.face.c_str()):L"Consolas");
    if(local)selectRange(w,part);
    ptr(w,EM_SETCHARFORMAT,local?SCF_SELECTION:SCF_ALL,&base);
    if(!local)selectRange(w,{0,-1});
    PARAFORMAT2 para{};para.cbSize=sizeof(para);
    para.dwMask=PFM_SPACEAFTER|PFM_SPACEBEFORE|PFM_LINESPACING|PFM_STARTINDENT|PFM_OFFSET|PFM_TABSTOPS;
    para.dwMask|=PFM_ALIGNMENT|PFM_RIGHTINDENT;para.wAlignment=PFA_LEFT;
    para.bLineSpacingRule=5;para.dyLineSpacing=formatted?23:22;para.dySpaceAfter=formatted?30:5;
    ptr(w,EM_SETPARAFORMAT,0,&para);
    if(!formatted || view.size>visualLimit)return;
    bool highlight=false;
    for(auto& s:view.spans){
        if(!s.style || s.show.empty())continue;
        if(local && (s.show.b<=part.a || s.show.a>=part.b))continue;
        if(s.style==Highlight){highlight=true;continue;}
        selectRange(w,s.show);
        CHARFORMAT2W f{};f.cbSize=sizeof(f);
        auto color=[&](COLORREF value){f.dwMask|=CFM_COLOR;f.crTextColor=value;};
        if(s.style<=6){
            f.dwMask=CFM_BOLD|CFM_SIZE;f.dwEffects=CFE_BOLD;color(p.heading);
            int add[]={0,12,6,3,2,1,0};f.yHeight=viewTwips(add[s.style]);
            auto h=para;h.dySpaceBefore=s.show.a==0?0:45;h.dySpaceAfter=40;
            ptr(w,EM_SETPARAFORMAT,0,&h);
        }else switch(s.style){
        case Bold:f.dwMask=CFM_BOLD;f.dwEffects=CFE_BOLD;break;
        case Italic:f.dwMask=CFM_ITALIC;f.dwEffects=CFE_ITALIC;break;
        case Strike:f.dwMask=CFM_STRIKEOUT;f.dwEffects=CFE_STRIKEOUT;break;
        case Table:{
            auto row=para;row.dySpaceAfter=105;
            if(s.target.a){row.bLineSpacingRule=4;row.dyLineSpacing=20;row.dySpaceAfter=0;}
            int tabs=int(std::count(view.text.begin()+s.show.a,view.text.begin()+s.show.b,L'\t'));
            row.cTabCount=SHORT(min(tabs,MAX_TAB_STOPS));
            RECT area{};ptr(w,EM_GETRECT,0,&area);
            int interval=MulDiv(max(150L,area.right-area.left),1440,dpi)/(tabs+1);
            for(int j=0;j<row.cTabCount;j++)row.rgxTabs[j]=(j+1)*interval;
            ptr(w,EM_SETPARAFORMAT,0,&row);
            if(s.target.a)color(p.muted);
            else if(s.show.a==0 || (s.show.a>1 && view.text[s.show.a-2]!=L'│' && view.text[s.show.a-2]!=L'┼')){
                f.dwMask|=CFM_BOLD;f.dwEffects|=CFE_BOLD;color(p.accent);
            }
            f.dwMask|=CFM_BACKCOLOR;f.crBackColor=p.code;break;
        }
        case Code:case CodeBlock:case Fence:
            f.dwMask=CFM_FACE|CFM_SIZE|CFM_BACKCOLOR;f.yHeight=viewTwips(-1);f.crBackColor=p.code;
            wcscpy_s(f.szFaceName,L"Consolas");color(s.style==Fence?p.muted:p.syntax);break;
        case Quote:color(p.quote);f.dwMask|=CFM_ITALIC;f.dwEffects=CFE_ITALIC;break;
        case Syntax:case Divider:color(p.muted);break;
        case Image:color(p.muted);break;
        case FootRef:color(p.link);f.dwMask|=CFM_BOLD;f.dwEffects=CFE_BOLD;break;
        case Link:color(p.link);f.dwMask|=CFM_UNDERLINE;f.dwEffects=CFE_UNDERLINE;break;
        case Done:
            color(p.muted);ptr(w,EM_SETCHARFORMAT,SCF_SELECTION,&f);[[fallthrough]];
        case Task:case Bullet:
            selectRange(w,{s.show.a,s.show.a+1});color(p.mark);break;
        default:break;
        }
        if(f.dwMask) ptr(w,EM_SETCHARFORMAT,SCF_SELECTION,&f);
    }
    if(!scripted){
        // Mirror streamed RTF on incremental edits, including the gap on
        // either side when a heading, rule or list marker is typed or removed.
        View s=view.text;
        int a=local?lineStart(s,part.a):0,b=local?lineEnd(s,part.b):length(s);
        if(a>0 && (a==1 || s[a-2]=='\n'))--a;
        if(b+1<length(s) && s[b+1]=='\n')++b;
        for(int i=a;i<=b;i=lineEnd(s,i)+1){
            auto m=spacing::metrics(file.raw,view,i,viewTwips());
            if(!m.exact && !m.before && m.after==30)continue;
            auto f=para;f.dySpaceBefore=m.before;f.dySpaceAfter=m.after;
            if(m.exact){f.bLineSpacingRule=4;f.dyLineSpacing=m.exact;}
            selectRange(w,{i,i});ptr(w,EM_SETPARAFORMAT,0,&f);
        }
    }
    // Apply the readable highlight colors last, including inside headings.
    if(highlight)for(const auto& s:view.spans)if(s.style==Highlight && !s.show.empty()){
        if(local && (s.show.b<=part.a || s.show.a>=part.b))continue;
        selectRange(w,s.show);CHARFORMAT2W f{};f.cbSize=sizeof(f);
        f.dwMask=CFM_COLOR|CFM_BACKCOLOR;f.crTextColor=p.highlightInk();f.crBackColor=p.highlightBg();
        ptr(w,EM_SETCHARFORMAT,SCF_SELECTION,&f);
    }
    if(scripted){
        RECT area{};ptr(w,EM_GETRECT,0,&area);
        int width=MulDiv(max(150L,area.right-area.left),1440,dpi);
        script::Plan plan(file.raw,cfg.scriptWords);
        for(const auto& row:plan.rows){
            if(row.role==script::Shot || row.role==script::Plain || row.role==script::Pause)continue;
            Range r{view.visible(row.a),view.visible(row.b)};
            if(r.empty() || (local && (r.b<=part.a || r.a>=part.b)))continue;
            selectRange(w,r);auto fmt=para;
            fmt.wAlignment=script::center(row.role)?PFA_CENTER:row.role==script::Cut?PFA_RIGHT:PFA_LEFT;
            fmt.dxStartIndent=fmt.dxRightIndent=width*script::indent(row.role)/100;
            if(script::heading(row.role)){fmt.dySpaceBefore=100;fmt.dySpaceAfter=75;}
            ptr(w,EM_SETPARAFORMAT,0,&fmt);
            CHARFORMAT2W f{};f.cbSize=sizeof f;
            if(script::heading(row.role) || row.role==script::Speaker){
                f.dwMask=CFM_BOLD|CFM_COLOR|CFM_SIZE;f.dwEffects=CFE_BOLD;
                f.yHeight=viewTwips(row.role==script::Title?5:0);
                f.crTextColor=row.role==script::Speaker?p.accent:p.heading;
            }else if(row.role==script::Direction || script::internal(row.role)){
                f.dwMask=CFM_COLOR|CFM_ITALIC;f.dwEffects=CFE_ITALIC;f.crTextColor=p.quote;
            }
            if(f.dwMask)ptr(w,EM_SETCHARFORMAT,SCF_SELECTION,&f);
        }
    }
    // Local paragraph updates and the plain-text import fallback bypass RTF.
    if(editable(w))for(auto r:visibleWaves(file,view,part)){
        selectRange(w,r);underlineWord(w);
    }
}
#include "iconos.hpp"
#include "imagenes.hpp"
#include "portatil.hpp"
struct PlainInput{const BYTE* bytes;size_t remaining;};
DWORD CALLBACK copyUnicode(DWORD_PTR cookie,LPBYTE buffer,LONG bytes,LONG* n){
    auto &src=*reinterpret_cast<PlainInput*>(cookie);
    *n=LONG(min(src.remaining,size_t(bytes)));
    if(*n)memcpy(buffer,src.bytes,*n);
    src.bytes+=*n;src.remaining-=*n;return 0;
}
#include "formato.hpp"
void insertPlain(HWND w,const wstring& text){
    PlainInput src{reinterpret_cast<const BYTE*>(text.data()),text.size()*sizeof(wchar_t)};
    EDITSTREAM stream{};stream.dwCookie=reinterpret_cast<DWORD_PTR>(&src);stream.pfnCallback=copyUnicode;
    ptr(w,EM_STREAMIN,SF_TEXT|SF_UNICODE|SFF_SELECTION,&stream);
}
void fill(HWND w,const wstring& s,bool styled,bool refresh,Range sel,POINT scroll,bool ensure,
          const Projection& view,const Document& file,bool reading){
    send(w,WM_SETREDRAW,FALSE);
    send(w,EM_SETREADONLY,FALSE);
    auto events=send(w,EM_SETEVENTMASK,0,0);
    bool streamed=false;
    if(styled && !s.empty()){
        RECT area{};ptr(w,EM_GETRECT,0,&area);
        send(w,EM_SETBKGNDCOLOR,0,pal.bg);
        auto waves=!reading && editable(w)?visibleWaves(file,view):vector<Range>{};
        streamed=formato::stream(w,view,pal,cfg.face,cfg.fontSize,MulDiv(max(150L,area.right-area.left),1440,dpi),file.raw,cfg.scriptWords,zoomPercent,waves);
        refresh=true;
    }
    if(!streamed){
        if(refresh){
            selectRange(w,{0,-1});
            wstring copy=s;std::replace(copy.begin(),copy.end(),L'\n',L'\r');
            // A fresh pane has RichEdit's default font. Set its paragraph and
            // font metrics before a large paste to avoid laying it out twice.
            if(!styled && !GetWindowTextLengthW(w))formatControl(w,false);
            insertPlain(w,copy);
        }
        formatControl(w,styled,{-1,-1},view);
    }
    if(styled && refresh)images::insert(w,view,file);
    // A new scrollbar can narrow the text column after images were sized.
    if(styled && refresh && view.imageColumn && view.imageColumn!=images::column(w))
        images::insert(w,view,file);
    if(styled)tablas::measure(w,view,file);
    selectRange(w,sel);
    send(w,EM_SETREADONLY,reading);
    ptr(w,EM_SETSCROLLPOS,0,&scroll);
    if(ensure) send(w,EM_SCROLLCARET);
    send(w,EM_EMPTYUNDOBUFFER);
    send(w,EM_SHOWSCROLLBAR,SB_HORZ,FALSE);
    send(w,EM_SETEVENTMASK,0,events);
    send(w,WM_SETREDRAW,TRUE);
    InvalidateRect(w,nullptr,FALSE);
}
#include "fuente.hpp"
void stats(){
    sourceTail::refresh();
    doc().words=doc().mode==Source?countWords(doc().raw):projection.words();
    invalidateFooter();
}
// Cache the contents that already live in the two RichEdit controls. No
// document copies are kept. Invalidate both on content, tab or style changes.
struct DisplayCache {
    bool source=false,clean=false,previewReady=false,images=false,tables=false;
    bool extendingBlock=false;
    // While Visual owns the former preview, the Markdown editor may be hidden.
    bool parkedSource=false;
    LONG width=0;
    LONG previewWidth()const{RECT area{};ptr(preview,EM_GETRECT,0,&area);return area.right-area.left;}
    bool reusable()const{return previewReady && !images && (!tables || width==previewWidth());}
    void previewLoaded(){
        previewReady=true;images=tables=false;width=previewWidth();
        for(const auto& s:projection.spans){images|=s.style==Image;tables|=s.style==Table;}
    }
} displayed;
void restorePane(HWND w,Range sel,POINT scroll,bool ensure){
    selectRange(w,sel);
    ptr(w,EM_SETSCROLLPOS,0,&scroll);
    if(ensure)send(w,EM_SCROLLCARET);
}
void paintPane(HWND w,Document& file,Mode kind,Range sel,POINT scroll,Projection& p,bool ensure){
    if(kind==Source){
        p=Projection{};
        fill(w,file.raw,false,true,sel,scroll,ensure,p,file,false);
    }else{
        p.parse(file.raw,kind==Visual?sel:Range{-1,-1},cfg.scriptWords);
        Range visible{p.visible(sel.a),p.visible(sel.b)};
        fill(w,p.text,true,true,visible,scroll,ensure,p,file,kind==Reader);
    }
}
void rememberOther(){
    if(!sidePane.open())return;
    ptr(sidePane.window(),EM_GETSCROLLPOS,0,&sidePane.scroll);
    // A pending edit has already moved this range in source coordinates.
    if(!sidePane.stale){
        auto sel=selection(sidePane.window());
        sidePane.sel=sidePane.mode==Source?sel:sidePane.view.map(sel);
    }
}
// A short burst on one line does not need a second whole-document stream.
// Verify the inserted UTF-16 range before accepting the new caret mapping.
bool patchOtherPane(){
    auto line=sidePane.row;
    auto& file=sidePane.file();
    if(line.a<0 || line.b>sidePane.oldLength || file.raw.size()>visualLimit || scriptMark(file.raw).present)return false;
    int end=line.b+length(file.raw)-sidePane.oldLength;
    if(end<line.a || end-line.a>4096 || lineEnd(file.raw,line.a)!=end)return false;
    auto& p=sidePane.view;auto w=sidePane.window();
    bool styled=sidePane.mode!=Source;
    auto shown=[&](Range r){return styled?Range{p.visible(r.a),p.visible(r.b)}:r;};
    auto hasImage=[&](int until){
        for(auto j=p.firstSpan(line.a);j<p.spans.size() && p.spans[j].raw.a<=until;j++)
            if(p.spans[j].style==Image)return true;
        return false;
    };
    int total=0;selection(w,&total);
    if(total!=(styled?length(p.text):sidePane.oldLength))return false;
    Range old=shown(line);
    if(styled && (hasImage(line.b) || !p.patchOtherLine(file.raw,line,sidePane.sel) || hasImage(end)))return false;
    Range part=shown({line.a,end});
    const auto& text=styled?p.text:file.raw;
    auto replacement=text.substr(part.a,part.size());
    send(w,WM_SETREDRAW,FALSE);
    auto mask=send(w,EM_SETEVENTMASK,0,0);
    if(sidePane.mode==Reader)send(w,EM_SETREADONLY,FALSE);
    selectRange(w,old);ptr(w,EM_REPLACESEL,FALSE,replacement.c_str());
    selection(w,&total);
    wstring actual(replacement.size()+2,0);
    TEXTRANGEW tr{{part.a,part.b},actual.data()};
    bool valid=total==length(text) && (part.empty() ||
        (ptr(w,EM_GETTEXTRANGE,0,&tr)==part.size() && actual.compare(0,replacement.size(),replacement)==0));
    if(valid && styled)formatControl(w,true,part,p);
    if(sidePane.mode==Reader)send(w,EM_SETREADONLY,TRUE);
    if(valid)restorePane(w,shown(sidePane.sel),sidePane.scroll,false);
    send(w,EM_SETEVENTMASK,0,mask);
    send(w,WM_SETREDRAW,TRUE);RedrawWindow(w,nullptr,nullptr,RDW_INVALIDATE|RDW_NOERASE);
    return valid;
}
void refreshOther(bool first=false){
    if(!sidePane.open() || (!sidePane.stale && !first))return;
    KillTimer(win,peerTimer);
    if(!first)rememberOther();
    auto& file=sidePane.file();
    if(file.raw.size()>visualLimit)sidePane.mode=Source;
    if(file.guide)sidePane.mode=Reader;
    sidePane.sel.a=clamp(sidePane.sel.a,0,length(file.raw));
    sidePane.sel.b=clamp(sidePane.sel.b,sidePane.sel.a,length(file.raw));
    bool previous=busy;busy=true;
    if(first || !patchOtherPane())
        paintPane(sidePane.window(),file,sidePane.mode,sidePane.sel,sidePane.scroll,sidePane.view,false);
    sidePane.row={-1,-1};sidePane.stale=false;busy=previous;
}
void moveCaret(Range& sel,Range old,int inserted){
    // Anchor the inactive caret/selection to the same Markdown characters
    // across inserts, deletes and undo. Do not copy the active scroll offset.
    auto move=[&](int at,bool end){
        if(at<old.a || (end && at==old.a))return at;
        if(at>=old.b)return at+inserted-old.size();
        return old.a+(end?inserted:0);
    };
    bool empty=sel.empty();
    sel.a=move(sel.a,false);
    sel.b=empty?sel.a:max(sel.a,move(sel.b,true));
}
void mirrorEdit(Range old,int inserted,bool local=false){
    if(active<0)return;
    // Called for normal edits and both directions of undo, even in one pane.
    auto& waves=doc().waves;
    waves.erase(std::remove_if(waves.begin(),waves.end(),[&](const Document::Wave& mark){
        return mark.source.a<old.b && mark.source.b>old.a;
    }),waves.end());
    for(auto& mark:waves)if(mark.source.a>=old.b){
        mark.source.a+=inserted-old.size();mark.source.b+=inserted-old.size();
    }
    if(!sidePane.open())return;
    if(sidePane.index!=active){
        auto& group=groups[!sidePane.right];
        int at=group.find(active);
        if(at>=0)moveCaret(group.tabs[at].sel,old,inserted);
        return;
    }
    if(!sidePane.stale){
        rememberOther();
        sidePane.oldLength=length(doc().raw);
        sidePane.row={-1,-1};
    }
    if(local){
        auto& raw=doc().raw;
        Range row{lineStart(raw,old.a),lineEnd(raw,old.a)};
        if(old.b>row.b || row.size()>4096 || (sidePane.stale && row.a!=sidePane.row.a))
            sidePane.row={-1,-1};
        else if(!sidePane.stale)sidePane.row=row;
    }else sidePane.row={-1,-1};
    moveCaret(sidePane.sel,old,inserted);
    if(!sidePane.stale || sidePane.row.a<0)arm(peerTimer,sidePane.row.a<0?140:65);
    sidePane.stale=true;
}
namespace pictures {inline bool clear();}
void render(bool refresh,bool ensure,bool switching){
    wheel::cancel();
    pictures::clear();
    auto &d=doc();busy=true;KillTimer(win,paintTimer);editedLine=-1;
    deferredPaint=false;displayed.extendingBlock=false;
    if(sidePane.open()){
        displayed={};
        paintPane(surface(),d,d.mode,d.sel,d.scroll,projection,ensure);
        refreshOther();
        busy=false;ready=true;
        stats();updateTitle();scheduleSpell(650);
        return;
    }
    if(!switching)displayed={};
    if(d.mode==Visual){
        projection.parse(d.raw,d.sel,cfg.scriptWords);
        displayed.clean=displayed.source=false;
    }else if(d.mode==Source){
        if(!displayed.clean)projection=Projection{};
    }else if(!displayed.clean){
        projection.parse(d.raw,{-1,-1},cfg.scriptWords);displayed.clean=true;
    }
    Range v{projection.visible(d.sel.a),projection.visible(d.sel.b)};
    if(d.mode==Visual)fill(editor,projection.text,true,true,v,d.scroll,ensure,projection,d,false);
    if(d.mode==Source){
        if(displayed.source)restorePane(editor,d.sel,d.scroll,ensure);
        else fill(editor,d.raw,false,refresh,d.sel,d.scroll,ensure,projection,d,false);
        displayed.source=true;
    }
    if(d.mode==Reader){
        if(displayed.reusable())restorePane(preview,v,d.scroll,ensure);
        else{
            fill(preview,projection.text,true,true,v,d.scroll,ensure,projection,d,true);
            displayed.previewLoaded();
        }
    }
    busy=false;ready=true;
    stats();updateTitle();
    scheduleSpell(650);
}
// Run after the RichEdit notification has returned. Replacing text inside
// EN_SELCHANGE would race with its own keystroke or the mouse drag.
void syncLive(UINT key=0){
    if(busy || !ready || composing || active<0 || doc().mode!=Visual || GetCapture()==surface())return;
    auto &d=doc();
    auto r=selection(surface());
    if(r.b>length(projection.text))return;
    auto prev=d.sel,sel=projection.map(r);
    // Keep navigating the visible words. Expanding a newly selected link
    // would put the next Ctrl+Shift+arrow inside its Markdown destination.
    // A queued EN_SELCHANGE for this same range must keep the projection too.
    bool extend=key>=VK_LEFT && key<=VK_DOWN && GetKeyState(VK_SHIFT)<0 && GetKeyState(VK_CONTROL)<0;
    if(!r.empty() && (extend || (displayed.extendingBlock && !key && sel.a==prev.a && sel.b==prev.b))){
        displayed.extendingBlock=true;d.sel=sel;return;
    }
    displayed.extendingBlock=false;
    bool backwards=!r.empty() && (sel.b==prev.b || sel.b==prev.a);
    // A horizontal arrow over a line break must land outside any delimiters.
    if(r.empty() && key==VK_RIGHT && r.a>0 && projection.text[r.a-1]=='\n')
        sel.a=sel.b=projection.left(r.a);
    if(r.empty() && key==VK_LEFT && (r.a==length(projection.text) || projection.text[r.a]=='\n'))
        sel.a=sel.b=projection.right(r.a);
    d.sel=sel;
    auto was=projection.live,now=Projection::activeLines(d.raw,sel);
    bool sameRow=was.a==now.a && was.b==now.b;
    if(sameRow && projection.sameMarkers(sel)){projection.focus=sel;return;}
    ptr(surface(),EM_GETSCROLLPOS,0,&d.scroll);
    // Two single-line changes are cheap even when a click jumps many pages.
    // A multiline selection can instead affect any number of paragraphs.
    auto imageLine=[&](Range row){
        if(row.a<0)return false;
        for(size_t i=projection.firstSpan(row.a);i<projection.spans.size() && projection.spans[i].raw.a<=row.b;++i)
            if(projection.spans[i].style==Image)return true;
        return false;
    };
    if(was.a<0 || lineEnd(d.raw,was.a)!=was.b || lineEnd(d.raw,now.a)!=now.b || imageLine(was) || imageLine(now)){
        render(true,false);
        if(backwards){
            busy=true;send(surface(),EM_SETSEL,projection.visible(sel.b),projection.visible(sel.a));busy=false;
        }
        send(surface(),EM_SCROLLCARET);
        return;
    }
    if(projection.unmarked(was) && projection.unmarked(now)){
        projection.live=now;projection.focus=sel;return;
    }
    // Within one paragraph only replace that line. Avoid reparsing large
    // documents or updating the same RichEdit range twice.
    if(sameRow){
        Range old{projection.visible(now.a),projection.visible(now.b)};
        auto stable=prev.empty() && sel.empty()?tablas::cleanGrids(surface()):vector<tablas::StillGrid>{};
        if(!projection.patchLine(d.raw,now,sel)){render(true,false);return;}
        Range target{projection.visible(now.a),projection.visible(now.b)};
        busy=true;send(surface(),WM_SETREDRAW,FALSE);
        selectRange(surface(),old);
        auto part=projection.text.substr(target.a,target.size());
        ptr(surface(),EM_REPLACESEL,FALSE,part.c_str());
        formatControl(surface(),true,target);
        int a=projection.visible(sel.a),b=projection.visible(sel.b);
        if(backwards)send(surface(),EM_SETSEL,b,a);else selectRange(surface(),{a,b});
        ptr(surface(),EM_SETSCROLLPOS,0,&d.scroll);send(surface(),EM_SCROLLCARET);
        send(surface(),WM_SETREDRAW,TRUE);InvalidateRect(surface(),nullptr,FALSE);busy=false;
        tablas::preserveGrids(surface(),stable);
        scheduleSpell(650);
        return;
    }
    Projection next;
    next.parse(d.raw,sel,cfg.scriptWords);
    if(next.text==projection.text){
        if(next.dividerCount && (divider(View(d.raw).substr(was.a,was.size())) ||
           divider(View(d.raw).substr(now.a,now.size()))))InvalidateRect(surface(),nullptr,FALSE);
        projection=std::move(next);return;
    }
    if(was.a<now.a)std::swap(was,now);
    // Merely exposing Markdown on a heading leaves unrelated tables intact.
    // Keep any existing dirty region and redraw if selection or geometry changed.
    auto stable=prev.empty() && sel.empty()?tablas::cleanGrids(surface()):vector<tablas::StillGrid>{};
    busy=true;send(surface(),WM_SETREDRAW,FALSE);
    // Update from the end so the old coordinates remain valid for both lines.
    for(auto line:{was,now}){
        Range old{projection.visible(line.a),projection.visible(line.b)};
        Range target{next.visible(line.a),next.visible(line.b)};
        if(old.empty() && target.empty())continue;
        if(projection.text.compare(old.a,old.size(),next.text,target.a,target.size())==0)continue;
        selectRange(surface(),old);
        auto part=next.text.substr(target.a,target.size());
        ptr(surface(),EM_REPLACESEL,FALSE,part.c_str());
    }
    projection=std::move(next);
    for(auto line:{was,now}){
        // A table never exposes inline syntax on entering the row. Preserve
        // the measured paragraph height when the nearby live line changes.
        auto i=projection.firstSpan(line.a);
        if(i<projection.spans.size() && projection.spans[i].raw.a==line.a && projection.spans[i].style==Table)continue;
        formatControl(surface(),true,{projection.visible(line.a),projection.visible(line.b)});
    }
    int a=projection.visible(sel.a),b=projection.visible(sel.b);
    if(backwards)send(surface(),EM_SETSEL,b,a);else selectRange(surface(),{a,b});
    ptr(surface(),EM_SETSCROLLPOS,0,&d.scroll);send(surface(),EM_SCROLLCARET);
    send(surface(),WM_SETREDRAW,TRUE);InvalidateRect(surface(),nullptr,FALSE);
    busy=false;
    tablas::preserveGrids(surface(),stable);
    scheduleSpell(650);
}
void changed(Document &d){
    scheduleSpell(650);
    displayed={};
    plugins::notify(Q_CHANGE);
    invalidateFooter();
    bool was=d.dirty;d.dirty=!d.path.empty() || !d.raw.empty();d.changed=GetTickCount64();
    statusText.clear();if(was!=d.dirty)updateTitle();
    if(cfg.autosave && !d.path.empty())arm(saveTimer,550);
    arm(statsTimer,220);
}
void applyChange(Patch patch,Range next,bool typed=false,bool repaint=true){
    auto &d=doc();auto r=patch.range;
    if(d.mode==Reader||r.a<0||r.b<r.a||r.b>length(d.raw))return;
    d.history.push({r.a,d.raw.substr(r.a,r.size()),patch.text,d.sel,next},typed);
    mirrorEdit(r,length(patch.text),!repaint && patch.text.find('\n')==wstring::npos);
    d.raw.replace(r.a,r.size(),patch.text);
    d.sel=next;changed(d);
    if(d.mode!=Source && d.raw.size()>visualLimit){
        d.mode=Source;layout();statusText=tx(L"Archivo grande · Fuente",L"Large file · Raw",L"Hatun qillqa · Kikin qillqa");repaint=true;
    }
    if(repaint)render(true,true);
}
// WM_CHAR brackets a native RichEdit insertion. The local path requires
// both a matching length delta and a verified line. IME, paste, selections
// and any unexpected normalization use the full control comparison.
int inputPosition=-1;
bool localInsertion(const wstring& old,Range r,int total,Patch& diff){
    int i=inputPosition;
    if(i<0 || i>length(old) || !r.empty() || r.a!=i+1 || total!=length(old)+1)return false;
    int a=lineStart(old,i),b=lineEnd(old,i);
    if(b-a>2048)return false;
    wchar_t buf[2052]{};
    TEXTRANGEW part{{a,b+1},buf};
    if(ptr(surface(),EM_GETTEXTRANGE,0,&part)!=b-a+1)return false;
    View line(buf,b-a+1);
    if(line[i-a]<' ' || line.substr(0,i-a)!=View(old).substr(a,i-a) ||
       line.substr(i-a+1)!=View(old).substr(i,b-i))return false;
    diff={{i,i},wstring(1,line[i-a])};
    return true;
}
void afterEdit(){
    if(busy || !ready || composing || active<0 || doc().mode==Reader)return;
    auto& d=doc();int total=0;Range r=selection(surface(),&total);
    const wstring& old=visual()?projection.text:d.raw;
    Patch diff;wstring now;
    bool local=localInsertion(old,r,total,diff);
    if(!local){
        now=richText(surface(),visual() && old.find(L'▧')!=wstring::npos);
        if(old==now)return;
        diff=difference(old,now,r.b);
    }
    bool typed=diff.range.empty() && diff.text.size()==1 && !iswspace(diff.text[0]);
    Patch patch=visual()?projection.change(d.raw,diff.range,diff.text):diff;
    if(visual())tablas::adjustCellEdit(diff.range,patch);
    d.sel=visual()?projection.map(diff.range):diff.range;
    ptr(surface(),EM_GETSCROLLPOS,0,&d.scroll);
    int end=patch.range.a+length(patch.text);
    bool wrap=visual() && pending && !diff.text.empty();
    if(wrap){
        wstring tag=inlineMark(pending);
        patch.text=tag+patch.text+tag;end+=length(tag);pending=0;typed=false;
    }
    bool incremental=d.mode==Visual;
    // Appending prose after a link or bold phrase must not repaint the
    // formatted prefix or remove all its spelling marks on every pause.
    auto plainTail=[](int start,int pos){
        for(size_t i=projection.firstSpan(start);i<projection.spans.size();++i){
            const auto& span=projection.spans[i];
            if(span.raw.a>pos)break;
            if(span.raw.b>=pos)return false;
        }
        return true;
    };
    bool plain=false;
    Range row{};
    if(incremental){
        row={lineStart(d.raw,patch.range.a),lineEnd(d.raw,patch.range.a)};
        incremental=!wrap && patch.range.b<=row.b && patch.text.find('\n')==wstring::npos &&
                    row.size()+patch.text.size()<=16384;
        plain=local && incremental && (!row.empty() || row.a==length(d.raw)) && editedLine==-1 && (iswalnum(diff.text[0]) || diff.text[0]==' ') &&
              !scriptMark(d.raw).present && plainTail(row.a,patch.range.a);
    }
    applyChange(std::move(patch),{end,end},typed,false);
    if(d.mode==Visual){
        int rules=projection.dividerCount;
        bool patched=incremental && projection.patchLine(d.raw,row,d.sel);
        if(!patched){
            if(local || wrap){render(true,true);return;}
            projection.parse(d.raw,d.sel,cfg.scriptWords);
        }
        if((!local && now!=projection.text) || (local && total!=length(projection.text))){
            render(true,true);return;
        }
        // Text inserted into a compact separator needs normal line height
        // immediately, before the deferred formatting pass.
        if(patched && row.empty() && row.a>0 && end<length(d.raw) && end>row.a){
            render(true,true);return;
        }
        if(showMarks || rules!=projection.dividerCount)InvalidateRect(surface(),nullptr,FALSE);
        d.sel=projection.map(r);
        // Ordinary typing already has the right native layout. Resetting
        // the paragraph here would flash its links and spelling marks.
        if(plain && patched && plainTail(row.a,end-1)){
            CHARFORMAT2W cf{};cf.cbSize=sizeof cf;
            ptr(surface(),EM_GETCHARFORMAT,SCF_SELECTION,&cf);
            if(!(cf.dwEffects&(CFE_UNDERLINE|CFE_BOLD|CFE_ITALIC|CFE_STRIKEOUT)) && cf.yHeight==viewTwips())return;
        }
        if(!patched || row.size()>2048 || (editedLine!=-1 && editedLine!=row.a))editedLine=-2;
        else editedLine=row.a;
    }else{
        displayed.source=true;
    }
    if(d.mode!=Source || checking())arm(paintTimer,180);
}

void finishTyping(){
    remember();auto& d=doc();
    if(d.mode==Visual && editedLine>=0 && editedLine<=length(d.raw)){
        // A change to a character cue also changes the style of following lines.
        if(scriptMark(d.raw).present){render(true);return;}
        Range part{projection.visible(editedLine),projection.visible(lineEnd(d.raw,editedLine))};
        editedLine=-1;
        {
            busy=true;
            auto sel=selection(surface());
            send(surface(),WM_SETREDRAW,FALSE);
            formatControl(surface(),true,part);
            selectRange(surface(),sel);ptr(surface(),EM_SETSCROLLPOS,0,&d.scroll);
            send(surface(),WM_SETREDRAW,TRUE);RedrawWindow(surface(),nullptr,nullptr,RDW_INVALIDATE|RDW_NOERASE);
            busy=false;
        }
        scheduleSpell(650);
    }else render(false);
}

void settlePane(){
    if(!sidePane.open())return;
    if(editedLine!=-1){
        KillTimer(win,paintTimer);finishTyping();
    }
    remember();refreshOther();rememberOther();
    groups[sidePane.right].rememberView({active,doc().mode,doc().sel,doc().scroll});
    groups[!sidePane.right].rememberView({sidePane.index,sidePane.mode,sidePane.sel,sidePane.scroll});
}
void activatePane(bool right){
    if(!sidePane.open() || !ready || right==sidePane.right || busy || composing)return;
    settlePane();
    KillTimer(win,paintTimer);KillTimer(win,spellTimer);
    auto oldMode=doc().mode;auto oldSel=doc().sel;auto oldScroll=doc().scroll;
    doc().history.grouping=false;
    std::swap(active,sidePane.index);std::swap(projection,sidePane.view);
    // The newly focused control has its own independent formatting.
    doc().waves.clear();
    doc().mode=sidePane.mode;doc().sel=sidePane.sel;doc().scroll=sidePane.scroll;
    sidePane.mode=oldMode;sidePane.sel=oldSel;sidePane.scroll=oldScroll;
    sidePane.right=right;pending=0;editedLine=-1;displayed={};statusText.clear();
    doc().history.grouping=false;
    stats();updateTitle();
    scheduleSpell(650);
    if(sidePane.index!=active)plugins::notify(Q_DOCUMENT);
}
void releaseOther(){
    if(!sidePane.open())return;
    // Merge by document. Prefer the focused group's state for hidden
    // duplicates, and always preserve the two visible views first.
    for(bool right:{!sidePane.right,sidePane.right})
        for(const auto& tab:groups[right].tabs)
            if(tab.index!=active && tab.index!=sidePane.index)tab.restore();
    groups[0]={};groups[1]={};
    if(sidePane.index!=active){
        auto& file=sidePane.file();
        file.sel=sidePane.sel;file.mode=sidePane.mode;file.scroll=sidePane.scroll;
    }
    KillTimer(win,peerTimer);sidePane={};displayed={};
}
bool widthDependent(const Projection& p){
    return scriptMark(doc().raw).present || p.imageColumn || std::any_of(p.spans.begin(),p.spans.end(),[](const Span& span){return span.style==Table;});
}
void togglePanes(){
    if(composing)return;
    if(editedLine!=-1){KillTimer(win,paintTimer);finishTyping();}
    remember();auto& d=doc();
    pending=0;d.history.grouping=false;
    {
        FrameUpdate frame;
        if(sidePane.open()){
            settlePane();
            // The original single-pane arrangement uses the left control for
            // editing and the right one for reading. Keep it when possible.
            bool right=sidePane.right;
            bool keep=(right==(d.mode==Reader)) && (d.mode==Source || !widthDependent(projection));
            bool same=sidePane.index==active;
            bool readerCached=same && !right && sidePane.mode==Reader;
            bool sourceCached=same && right && sidePane.mode==Source;
            if(readerCached && d.mode==Source)projection=std::move(sidePane.view);
            releaseOther();
            busy=true;layout();
            if(!keep)render();
            else{
                displayed.source=d.mode==Source || sourceCached;
                displayed.clean=right || (readerCached && d.mode==Source);
                if(right || readerCached)displayed.previewLoaded();
                busy=false;stats();updateTitle();
            }
        }else{
            // Ordinary text reflows on resize. Only re-stream a pane when its
            // actual role or width-dependent formatting needs to change.
            sidePane.index=active;sidePane.mode=d.raw.size()>visualLimit?Source:Reader;
            sidePane.sel=d.sel;sidePane.scroll=d.scroll;
            for(int i=0;i<int(docs.size());++i){
                auto& file=*docs[i];
                groups[0].tabs.push_back({i,file.mode,file.sel,file.scroll});
            }
            groups[0].first=firstTab;
            groups[1].tabs.push_back({active,sidePane.mode,d.sel,d.scroll});
            busy=true;layout();
            bool cached=sidePane.mode==Reader && displayed.reusable();
            if(cached){
                if(d.mode==Source && displayed.clean)sidePane.view=std::move(projection);
                else sidePane.view.parse(d.raw,{-1,-1},cfg.scriptWords);
                auto& p=sidePane.view;
                restorePane(preview,{p.visible(d.sel.a),p.visible(d.sel.b)},d.scroll,false);
            }
            if(d.mode==Reader || (d.mode==Visual && widthDependent(projection)))
                paintPane(editor,d,d.mode,d.sel,d.scroll,projection,false);
            if(!cached)refreshOther(true);
            displayed={};busy=false;stats();updateTitle();
        }
    }
    SetFocus(surface());
}
void switchTab(int index){
    if(index<0 || index>=int(docs.size()) || composing)return;
    if(sidePane.open()){
        settlePane();
        if(active==index){SetFocus(surface());return;}
        auto& group=groups[sidePane.right];
        int at=group.find(index);
        if(at<0){
            auto& chosen=*docs[index];
            Mode keep=doc().guide?Visual:doc().mode;
            // A blank draft starts in Visual even in a Markdown or reading pane.
            if(chosen.path.empty() && chosen.raw.empty() && !chosen.guide)keep=Visual;
            bool other=sidePane.index==index;
            group.tabs.push_back({index,keep,other?sidePane.sel:chosen.sel,other?sidePane.scroll:chosen.scroll});
            at=int(group.tabs.size())-1;
        }
        doc().history.grouping=false;
        group.tabs[at].restore();
    }else remember();
    active=index;ready=false;pending=0;statusText.clear();
    if(!sidePane.open())layout();
    render();SetFocus(surface());plugins::notify(Q_DOCUMENT);
}
void cycleTab(bool backwards){
    if(sidePane.open()){
        auto& group=groups[sidePane.right];
        int count=int(group.tabs.size());
        int at=group.find(active);
        if(at>=0 && count>1)switchTab(group.tabs[(at+count+(backwards?-1:1))%count].index);
    }else{
        int count=int(docs.size());
        if(count>1)switchTab((active+count+(backwards?-1:1))%count);
    }
}
void addDoc(std::unique_ptr<Document> d){
    if(composing)return;
    if(docs.size()>=200){alert(tx(L"Ya hay 200 documentos abiertos.",L"200 documents are already open.",L"200 qillqaña kichasqa kachkan."));return;}
    // Draft numbers belong to the document, including any second view.
    if(d->path.empty() && !d->guide && (!d->draft ||
       std::any_of(docs.begin(),docs.end(),[&](const auto& other){return other->draft==d->draft;}))){
        d->draft=1;
        for(const auto& open:docs)if(open->path.empty())d->draft=max(d->draft,open->draft+1);
    }
    docs.push_back(std::move(d));switchTab(int(docs.size())-1);
}
int openIndex(const wstring& path){
    for(int i=0;i<int(docs.size());++i)if(!_wcsicmp(path.c_str(),docs[i]->path.c_str()))return i;
    return -1;
}
bool openFile(const wstring& file){
    if(composing)return false;
    auto path=files::full(file);
    int n=openIndex(path);if(n>=0){switchTab(n);recent::update(path);return true;}
    auto d=std::make_unique<Document>();d->path=path;
    if(!files::read(path,d->disk,files::maxDocumentBytes)){alert(tx(L"No se pudo abrir el archivo. El límite es de 64 MiB.\n",L"Unable to open file. The limit is 64 MiB.\n",L"Manam kichayta atikunchu. 64 MiB kama.\n")+path);return false;}
    if(!portable::decode(*d)){alert(tx(L"Se admite texto UTF-8 de hasta 16 MiB más imágenes integradas de Qillqay, hasta 64 MiB en total.\n",L"Up to 16 MiB of UTF-8 text plus embedded Qillqay images, 64 MiB total.\n",L"UTF-8 qillqa 16 MiB kama. Siq’ikunawan 64 MiB kama.\n")+path);return false;}
    if(d->raw.size()>visualLimit)d->mode=Source;
    if(!sidePane.open() && active>=0 && docs.size()==1 && doc().path.empty() && !doc().guide && !doc().dirty &&
       doc().raw.empty() && doc().history.undo.empty() && doc().history.redo.empty()){
        ready=false;docs.clear();active=-1;
    }
    addDoc(std::move(d));
    recent::update(path);
    if(doc().raw.size()>visualLimit)statusText=tx(L"Archivo grande · Fuente",L"Large file · Raw",L"Hatun qillqa · Kikin qillqa");
    return true;
}
constexpr wchar_t mdFilter[]=L"Markdown (*.md, *.markdown)\0*.md;*.markdown\0Texto (*.txt)\0*.txt\0Todos los archivos\0*.*\0";
wstring dialog(bool saving,LPCWSTR filter=mdFilter,LPCWSTR ext=L"md",const wstring& initial=L""){
    wchar_t path[32768]={};wcsncpy_s(path,initial.c_str(),_TRUNCATE);
    if(filter==mdFilter)filter=tx(mdFilter,L"Markdown (*.md, *.markdown)\0*.md;*.markdown\0Text (*.txt)\0*.txt\0All files\0*.*\0",L"Markdown (*.md, *.markdown)\0*.md;*.markdown\0Qillqa (*.txt)\0*.txt\0Llapa\0*.*\0");
    OPENFILENAMEW o{};o.lStructSize=sizeof o;o.hwndOwner=win;o.lpstrFilter=filter;
    o.lpstrFile=path;o.nMaxFile=32768;o.lpstrDefExt=ext;
    o.Flags=OFN_EXPLORER|OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|OFN_DONTADDTORECENT|
        (saving?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);
    if(saving?GetSaveFileNameW(&o):GetOpenFileNameW(&o))return path;
    return {};
}
// Export never redirects the current tab, its autosave or its undo history.
bool confirmImages(const vector<wstring>& paths){
    for(size_t i=0;i<paths.size();){
        wstring prompt=tx(L"Estas imágenes y sus metadatos quedarán dentro del .md. ¿Incluirlas?\n",
            L"These images and their metadata will be stored inside the .md. Include them?\n",
            L"Kay siq’ikuna willayninkunawan .md ukhupi qhipanqa. ¿Yapankichu?\n");
        for(int n=0;n<8 && i<paths.size();++n,++i)prompt+=L"\n"+paths[i];
        if(MessageBoxW(win,prompt.c_str(),L"Qillqay",MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)!=IDYES)return false;
    }
    return true;
}
portable::Result writeCopy(const portable::Copy& copy,const wstring& path,
                           bool (*confirm)(const vector<wstring>&)=confirmImages){
    using R=portable::Result;
    if(path.empty())return R::Cancelled;
    if(openIndex(files::full(path))>=0)return R::InUse;
    if(copy.file.disk.empty())return R::Empty;
    std::string prior;
    bool exists=GetFileAttributesW(path.c_str())!=INVALID_FILE_ATTRIBUTES;
    if(exists && !files::read(path,prior,files::maxDocumentBytes))return R::Write;
    if(!copy.paths.empty() && !confirm(copy.paths))return R::Cancelled;
    return files::save(path,copy.file.disk,exists?&prior:nullptr)==files::Ok?R::Ok:R::Write;
}
void portableCopy(){
    using R=portable::Result;
    const auto& d=doc();
    if(d.guide)return;
    portable::Copy copy;
    auto result=copy.build(d);
    if(result==R::Ok){
        wstring suggested=d.path.empty()?d.title():d.path;
        auto dot=suggested.find_last_of(L'.');
        if(dot!=wstring::npos && dot>=files::dir(suggested).size())suggested.resize(dot);
        suggested+=tx(L" - con imágenes.md",L" - with images.md",L" - siq’ikunawan.md");
        auto path=dialog(true,L"Markdown (*.md)\0*.md\0",L"md",suggested);
        result=writeCopy(copy,path);
    }
    switch(result){
    case R::Ok:
        statusText=tx(L"Copia con imágenes guardada",L"Copy with images saved",L"Siq’ikunawan waqaychasqa");
        invalidate();return;
    case R::Cancelled:return;
    case R::InUse:alert(tx(L"Elige un nombre distinto de los documentos abiertos.",L"Choose a name different from the open documents.",L"Kichasqa qillqakunamanta hukniray sutita akllay."));return;
    case R::Missing:
        alert(wstring(tx(L"No se creó la copia. Revisa esta imagen local (PNG, JPEG, GIF o BMP).\n",
            L"No copy created. Check this local image (PNG, JPEG, GIF or BMP).\n",
            L"Manam waqaychasqachu. Kay siq’ita qhaway (PNG, JPEG, GIF, BMP).\n"))+copy.problem.substr(0,350));return;
    case R::Empty:alert(tx(L"No hay imágenes para incluir.",L"There are no images to include.",L"Manam siq’ikuna kanchu."));return;
    case R::Unsupported:alert(tx(L"Revisa las imágenes. Usa ![Ave](foto.jpg) fuera de tablas, en una línea corta.",
        L"Check the images. Use ![Bird](photo.jpg) outside tables on a short line.",
        L"Siq’ikunata qhaway. ![Pisqu](foto.jpg) nisqata pisi sinripi llikachasqapa hawanpi churay."));return;
    case R::Limit:alert(tx(L"La copia supera el límite de 64 MiB, 8 MiB por imagen o 128 imágenes. Reduce el tamaño o la cantidad.",
        L"Copy exceeds 64 MiB, 8 MiB per image or 128 images. Reduce image size or count.",
        L"64 MiB qillqapaq, 8 MiB sapa siq’ipaq, 128 siq’ikama. Siq’ikunata huch’uyyachiy utaq pisiyachiy."));return;
    case R::Write:alert(tx(L"No se pudo guardar la copia. Prueba con otro nombre.",L"Could not save the copy. Try another name.",L"Manam waqaychayta atikunchu. Huk sutita akllay."));return;
    }
}
// One background writer bounds peak RAM. It owns a snapshot of the text and
// immutable image buffers, never RichEdit handles or live document state.
struct BackgroundSave {
    Document snapshot;
    Document* target=nullptr;
    HANDLE thread=nullptr;
    files::Result result=files::Error;
    ~BackgroundSave(){
        if(thread){WaitForSingleObject(thread,INFINITE);CloseHandle(thread);}
    }
    static DWORD WINAPI run(void* context){
        auto& job=*static_cast<BackgroundSave*>(context);
        auto& copy=job.snapshot;
        try{job.result=portable::save(copy,copy.path,&copy.disk);}
        catch(...){job.result=files::Error;}
        return 0;
    }
};
std::unique_ptr<BackgroundSave> writer;
bool largeSave(const Document& d){
    constexpr size_t threshold=2*1024*1024;
    if(d.footer.size()>=threshold)return true;
    size_t n=0;
    for(const auto& a:d.pictures)if(!a.mime.empty() && a.bytes && portable::used(d.raw,a.name)){
        n+=4*((a.bytes->size()+2)/3);
        if(n>=threshold)return true;
    }
    return false;
}
bool startBackgroundSave(Document& d){
    auto job=std::make_unique<BackgroundSave>();
    job->target=&d;
    auto& copy=job->snapshot;
    copy.path=d.path;copy.raw=d.raw;copy.format=d.format;copy.pictures=d.pictures;
    copy.savedImages=d.savedImages;copy.disk=d.disk;
    // Transfer rather than duplicate a Base64 tail of up to 64 MiB. A manual
    // save or close always collects it before accessing the file again.
    copy.footer=std::move(d.footer);
    job->thread=CreateThread(nullptr,0,BackgroundSave::run,job.get(),0,nullptr);
    if(!job->thread){d.footer=std::move(copy.footer);return false;}
    writer=std::move(job);
    arm(writerTimer,100);
    return true;
}
void collectSave(bool wait){
    if(!writer || WaitForSingleObject(writer->thread,wait?INFINITE:0)!=WAIT_OBJECT_0)return;
    KillTimer(win,writerTimer);
    auto job=std::move(writer);
    auto& d=*job->target;auto& saved=job->snapshot;
    d.footer=std::move(saved.footer);
    if(job->result==files::Ok){
        d.savedImages=std::move(saved.savedImages);
        d.disk=std::move(saved.disk);
        for(size_t k=0;k<saved.pictures.size() && k<d.pictures.size();++k){
            auto& before=saved.pictures[k];auto& current=d.pictures[k];
            if(current.mime.empty() && before.name==current.name && !before.bytes){
                current.folder=std::move(before.folder);current.bytes.reset();
            }
        }
        d.blocked=false;d.dirty=d.raw!=saved.raw;
        if(d.dirty && cfg.autosave)arm(saveTimer,550);
        if(active>=0 && &doc()==&d){
            statusText=d.dirty?L"":tx(L"Autoguardado",L"Autosaved",L"Kikillan waqaychasqa");
            if(!d.dirty)plugins::notify(Q_SAVED);
        }
    }else{
        d.dirty=d.blocked=true;
        if(active>=0 && &doc()==&d)statusText=tx(L"No guardado · Guardar como",L"Unsaved · Save as",L"Mana waqaychasqa · Huk sutiwan waqaychay");
    }
    if(active>=0)updateTitle();
    invalidate();
}
bool saveDoc(int i,bool as=false,bool automatic=false){
    auto& d=*docs[i];
    if(writer && writer->target==&d){
        collectSave(true);
        if(!as && !d.dirty)return true;
    }
    if(automatic && (d.path.empty() || d.blocked || !d.dirty))return false;
    if(d.guide)return false;
    wstring path=d.path;
    if(as || path.empty()){
        path=dialog(true,mdFilter,L"md",d.path.empty()?d.title()+L".md":d.path);
        if(path.empty())return false;
    }
    // The file dialog pumps messages and may have started an autosave.
    if(writer && writer->target==&d)collectSave(true);
    int existing=openIndex(path);
    if(existing>=0 && existing!=i){alert(tx(L"El archivo ya está abierto en otra pestaña.",L"The file is open in another tab.",L"Huk raphipiña qillqaqa kichasqa."));return false;}
    bool same=existing==i;
    std::string prior;const std::string *expected=same?&d.disk:nullptr;
    if(!same && GetFileAttributesW(path.c_str())!=INVALID_FILE_ATTRIBUTES){
        if(!files::read(path,prior,files::maxDocumentBytes)){alert(tx(L"No se puede comprobar el archivo de destino.",L"Cannot verify the destination file.",L"Manam chayanapaq qillqata qhawayta atikunchu."));return false;}
        expected=&prior;
    }
    // A document can have both kinds of image. Encode definitions first, then
    // stage only external images and commit the Markdown atomically.
    auto result=portable::save(d,path,expected);
    if(result!=files::Ok){
        if(same)d.blocked=true;
        if(i==active)statusText=result==files::Conflict?tx(L"Cambió en disco · Guardar como",L"Changed on disk · Save as",L"Tikrasqa · Huk sutiwan waqaychay"):tx(L"No guardado · Guardar como",L"Unsaved · Save as",L"Mana waqaychasqa · Huk sutiwan waqaychay");
        invalidate();
        if(!automatic){
            if(result==files::Conflict)alert(tx(L"El archivo ha cambiado fuera de Qillqay. Se conserva tu edición. Usa Guardar como para crear una copia.",L"This file changed outside Qillqay. Your edits are still here. Choose Save as to make a copy.",L"Qillqaypa hawanpi kay qillqata tikrarqanku. Kaypi qillqasqayki kachkanraqmi. Huk sutiwan waqaychay."));
            else alert(tx(L"No se pudo guardar. Comprueba el espacio, los permisos y los límites de 16 MiB de texto y 64 MiB en total. Prueba Guardar como.",L"Could not save. Check disk space, permissions, 16 MiB of text and 64 MiB overall. Try Save as.",L"Manam waqaychayta atikunchu. Ch’usaq k’itita, saqiykunata, sayaytapas qhaway. 16 MiB qillqapaq, 64 MiB llapapaq. Huk sutiwan waqaychay."));
        }
        return false;
    }
    d.path=path;d.dirty=d.blocked=false;
    if(!automatic)recent::update(path);
    if(i==active){plugins::notify(Q_SAVED);statusText=automatic?tx(L"Autoguardado",L"Autosaved",L"Kikillan waqaychasqa"):tx(L"Guardado",L"Saved",L"Waqaychasqa");updateTitle();}
    invalidate();return true;
}
void autosave(){
    bool again=false;
    if(cfg.autosave)for(int i=0;i<int(docs.size());++i){
        auto &d=*docs[i];
        if(d.dirty && !d.path.empty() && !d.blocked){
            if(GetTickCount64()-d.changed<2500){again=true;continue;}
            if(writer){again=true;continue;}
            if(!largeSave(d) || !startBackgroundSave(d))saveDoc(i,false,true);
        }
    }
    if(!again)KillTimer(win,saveTimer);
}
bool canClose(int i){
    auto& d=*docs[i];
    if(writer && writer->target==&d)collectSave(true);
    if(!d.dirty)return true;
    switch(MessageBoxW(win,(tx(L"¿Guardar los cambios de «",L"Save changes to “",L"¿Waqaychankichu «")+d.title()+tx(L"»?",L"”?",L"» nisqapi tikrasqaykita?")).c_str(),L"Qillqay",MB_YESNOCANCEL|MB_ICONQUESTION)){
    case IDYES:return saveDoc(i);
    case IDNO:return true;
    default:return false;
    }
}
void closeTab(int i,bool right){
    if(composing || i<0 || i>=int(docs.size()))return;
    if(sidePane.open()){
        auto& group=groups[right];
        int at=group.find(i);
        if(at<0)return;
        bool shared=groups[!right].find(i)>=0;
        if(!shared && !canClose(i))return;
        if(group.tabs.size()==1){
            // Preserve the remaining side, even when both tabs show one file.
            activatePane(!right);
            togglePanes();
        }else{
            if(i==visibleDoc(right)){
                int next=at+1<int(group.tabs.size())?at+1:at-1;
                auto replacement=group.tabs[next];
                if(right==sidePane.right)switchTab(replacement.index);
                else{
                    // A background close must not steal keyboard focus.
                    settlePane();
                    sidePane.index=replacement.index;sidePane.mode=replacement.mode;
                    sidePane.sel=replacement.sel;sidePane.scroll=replacement.scroll;
                    refreshOther(true);
                }
            }
            group.tabs.erase(group.tabs.begin()+at);
        }
        if(!shared){
            docs.erase(docs.begin()+i);
            if(i<active)--active;
            if(i<sidePane.index)--sidePane.index;
            for(auto& lane:groups)for(auto& tab:lane.tabs)if(i<tab.index)--tab.index;
        }
        updateTitle();return;
    }
    if(right || !canClose(i))return;
    remember();ready=false;
    if(i<active)--active;
    docs.erase(docs.begin()+i);
    active=min(active,int(docs.size())-1);
    if(docs.empty())addDoc(std::make_unique<Document>());else switchTab(active);
}
void closeTab(int i){closeTab(i,sidePane.right);}
// Reader and Visual have the same geometry. Keep the native, already
// formatted document in place and change the role of that RichEdit control.
// Never promote embedded images into the editor or carry spelling marks into Reader.
bool reuseFormatted(Mode target){
    auto& d=doc();
    const bool editing=target==Visual;
    if(!ready || composing || busy || editedLine!=-1 || plugins::pinned())return false;
    // For short, lightly styled notes a single stream costs less than changing
    // control roles and restyling the selection.
    if(d.raw.size()<8192 && projection.spans.size()<128)return false;
    if(editing){
        if(d.mode!=Reader || !displayed.clean || !displayed.reusable())return false;
    }else{
        if(d.mode!=Visual || checking())return false;
        for(const auto& s:projection.spans)if(s.style==Image || s.style==Table)return false;
    }
    auto row=editing?Projection::activeLines(d.raw,d.sel):projection.live;
    if(row.a<0 || row.size()>16384 || row.b!=lineEnd(d.raw,row.a))return false;
    auto w=surface();
    int total=0;selection(w,&total);
    if(total!=length(projection.text))return false;
    Range old{projection.visible(row.a),projection.visible(row.b)};
    auto before=projection.text.substr(old.a,old.size());
    if(!projection.toggleLine(d.raw,row,d.sel))return false;
    Range part{projection.visible(row.a),projection.visible(row.b)};
    auto after=projection.text.substr(part.a,part.size());
    busy=true;KillTimer(win,paintTimer);
    auto mask=send(w,EM_SETEVENTMASK,0,0);
    send(w,WM_SETREDRAW,FALSE);
    send(w,EM_SETREADONLY,FALSE);
    bool valid=true;
    if(before!=after){
        selectRange(w,old);
        ptr(w,EM_REPLACESEL,FALSE,after.c_str());
        selection(w,&total);
        wstring actual(after.size()+2,0);
        TEXTRANGEW tr{{part.a,part.b},actual.data()};
        valid=total==length(projection.text) &&
              (part.empty() || (ptr(w,EM_GETTEXTRANGE,0,&tr)==part.size() &&
               actual.compare(0,after.size(),after)==0));
        if(valid)formatControl(w,true,part);
    }
    // If RichEdit normalized the replacement, render the whole target instead.
    send(w,EM_SETREADONLY,!editing);
    valid=valid && bool(GetWindowLongW(w,GWL_STYLE)&ES_READONLY)==!editing;
    if(valid){
        bool keepSource=editing?displayed.source:displayed.parkedSource;
        std::swap(editor,preview);
        d.mode=target;displayed={};
        if(editing)displayed.parkedSource=keepSource;
        else{
            displayed.clean=true;displayed.source=keepSource;
            displayed.previewLoaded();
        }
        if(editing || target==Reader)
            restorePane(w,{projection.visible(d.sel.a),projection.visible(d.sel.b)},d.scroll,true);
    }else displayed={};
    send(w,EM_SETEVENTMASK,0,mask);
    send(w,WM_SETREDRAW,TRUE);InvalidateRect(w,nullptr,TRUE);
    busy=false;
    if(valid && (editing || target==Reader)){
        syncReplaceBox();
        if(!focusMode){
            RECT tools{};GetClientRect(win,&tools);
            tools.top=px(42);tools.bottom=px(90);
            InvalidateRect(win,&tools,FALSE);
        }
        // Synchronize the toolbar and text in this click without recalculating
        // window borders, resizing either pane or invalidating the tab strip.
        RedrawWindow(win,nullptr,nullptr,RDW_UPDATENOW|RDW_ALLCHILDREN);
        scheduleSpell(650);
    }
    return valid;
}
void mode(Mode m){
    if(m==Split){togglePanes();return;}
    if(doc().mode==m){SetFocus(surface());return;}
    if(doc().guide && m!=Reader)return;
    if(m!=Source && doc().raw.size()>visualLimit){alert(tx(L"Para mantener una respuesta ágil, las vistas con formato se limitan a 1.048.576 caracteres UTF-16.",L"Formatted views support up to 1,048,576 UTF-16 units.",L"Sumaqchasqa qillqapaq 1 048 576 UTF-16 sananpakama."));return;}
    // Reuse only the panes known to contain the current document.
    remember();pending=0;doc().history.grouping=false;
    if(sidePane.open()){
        doc().mode=m;
        {FrameUpdate frame;render(true,true);}
        SetFocus(surface());return;
    }
    bool formatted=m==Reader || m==Visual;
    if(!formatted || scriptMark(doc().raw).present || !reuseFormatted(m)){
        FrameUpdate frame;
        // When showing Markdown keep the cleaned pane available for Split.
        // Its width and any embedded images are checked again by render().
        if(!formatted && doc().mode==Visual && !scriptMark(doc().raw).present)reuseFormatted(m);
        if(displayed.parkedSource){
            std::swap(editor,preview);
            displayed={};displayed.source=true;
        }
        doc().mode=m;layout();render(true,true,true);
    }
    SetFocus(surface());
}
void replaceRange(Range r,const wstring& text,int a=-1,int b=-1){
    int end=r.a+length(text);
    applyChange({r,text},{a<0?end:a,b<0?end:b});
}
#include "notas.hpp"
#include "normalizar.hpp"
void inlineStyle(int id){
    remember();auto& d=doc();auto r=d.sel;auto &s=d.raw;
    wstring mark=inlineMark(id);
    int k=length(mark);
    if(visual()){
        int type=id==Strong?Bold:id==Emphasis?Italic:id==Cross?Strike:id==HighlightText?Highlight:Code;
        for(auto& f:projection.spans)if(f.style==type && r.a>=f.inside.a && r.b<=f.inside.b){
            int delta=f.inside.a-f.raw.a;
            replaceRange(f.raw,s.substr(f.inside.a,f.inside.size()),r.a-delta,r.b-delta);
            pending=0;return;
        }
        if(r.empty()){pending=pending==id?0:id;invalidate();return;}
    }
    if(at(s,r.a-k,mark) && at(s,r.b,mark))replaceRange({r.a-k,r.b+k},s.substr(r.a,r.size()),r.a-k,r.b-k);
    else replaceRange(r,mark+s.substr(r.a,r.size())+mark,r.a+k,r.b+k);
}
void blockStyle(int id){
    remember();auto& d=doc();auto r=d.sel;auto& s=d.raw;
    int a=lineStart(s,r.a),b=lineEnd(s,r.b>r.a?r.b-1:r.b),i=a,n=1;
    wstring result;
    do{
        int end=lineEnd(s,i);View l=View(s).substr(i,end-i);
        auto old=prefix(l);int skip=old.size;
        int num=0;while(num<length(l)&&iswdigit(l[num]))++num;
        if(num && at(l,num,L". "))skip=num+2;
        wstring start=id==H1?L"# ":id==H2?L"## ":id==H3?L"### ":id==Unordered?L"* ":id==Ordered?to_wstring(n)+L". ":id==Todo?L"- [ ] ":id==Blockquote?L"> ":L"";
        if(old.type==Done && id==Todo)start=L"- [x] ";
        if((l.substr(0,skip)==start || (id==Unordered && old.type==Bullet)) && a==b-int(l.size()))start.clear();
        result+=start;result+=l.substr(skip);++n;
        if(end>=b)break;
        result+='\n';i=end+1;
    }while(i<=b);
    int cursor=clamp(r.b+length(result)-(b-a),a,a+length(result));
    replaceRange({a,b},result,cursor,cursor);
}
namespace tablas{void show();}
namespace quick{inline bool show(bool scriptGuide=false);}
bool attachPicture(Document& d,Range r,const wstring& markup,Attachment image){
    if(!image.mime.empty() && !portable::fits(d,r,markup,image)){
        alert(tx(L"La imagen no cabe en el .md. Máximo 64 MiB en total y 128 imágenes.",
            L"Image would exceed the 64 MiB or 128 image limit for this .md.",
            L".md ukhupi 64 MiB utaq 128 siq’ikama."));
        return false;
    }
    d.pictures.push_back(std::move(image));
    return true;
}
bool pastePicture(HWND w){
    if(!editable(w) || !ready || busy || composing)return false;
    auto imageData=std::make_shared<std::string>();
    auto format=images::clipboard(w,*imageData,cfg.compression());
    if(format==images::Paste::Text)return false;
    const bool embed=cfg.embedOnPaste();
    const bool jpg=images::jpeg(*imageData);
    auto link=embed?portable::newId():images::newName(jpg);
    if(format==images::Paste::Failed || link.empty()){
        alert(tx(L"No se pudo pegar la imagen. Máximo 8 MiB y 12 megapíxeles.",L"Cannot paste image. Maximum 8 MiB and 12 megapixels.",L"Manam siq’ita k’askachiyta atikunchu. 8 MiB, 12 megapíxeles kama."));return true;
    }
    remember();auto& d=doc();auto r=d.sel;
    auto label=tx(L"Imagen",L"Image",L"Siq’i");
    wstring markup=L"!["+wstring(label)+L"]"+(embed?L"["+link+L"]":L"("+link+L")");
    if(d.mode==Visual){
        Range line{lineStart(d.raw,r.a),lineEnd(d.raw,r.b)};
        // In an ordinary paragraph leave the caret on text, so the inserted
        // picture renders immediately. Don't split links, tables or code.
        if(r.empty() && projection.unmarked(line)){
            if(line.a<r.a)markup.insert(0,1,L'\n');
            markup+=L"\n";
        }else if(r.b==line.b)markup+=L"\n";
    }
    if(d.mode==Visual && !r.empty()){
        auto patch=projection.change(d.raw,selection(w),markup);
        r=patch.range;markup=std::move(patch.text);
    }
    if(!attachPicture(d,r,markup,{link,imageData,{},embed?(jpg?"image/jpeg":"image/png"):""}))return true;
    pending=0;
    replaceRange(r,markup);
    return true;
}
void insertMarkup(int id){
    remember();auto& d=doc();auto r=d.sel;
    if(id==Grid){tablas::show();return;}
    wstring label=d.raw.substr(r.a,r.size()),dest;
    if(id==Picture){
        dest=dialog(false,tx(L"Imágenes\0*.png;*.jpg;*.jpeg;*.gif;*.bmp\0",L"Images\0*.png;*.jpg;*.jpeg;*.gif;*.bmp\0",L"Siq’ikuna\0*.png;*.jpg;*.jpeg;*.gif;*.bmp\0"),nullptr);
        if(dest.empty())return;
        if(label.empty())label=files::name(dest);
        if(portable::hasImages(d)){
            auto imageId=portable::newId();
            auto data=std::make_shared<std::string>();
            std::string mime;
            if(imageId.empty() || images::pathFor(dest,L"").empty() || !files::read(dest,*data) || !portable::inspect(*data,mime)){
                alert(tx(L"No se pudo incluir la imagen. Máximo 8 MiB y 12 megapíxeles.",L"Cannot embed image. Maximum 8 MiB and 12 megapixels.",L"Manam siq’ita yapayta atikunchu. 8 MiB, 12 megapíxeles kama."));return;
            }
            auto markup=L"!["+label+L"]["+imageId+L"]";
            if(attachPicture(d,r,markup,{imageId,data,{},mime}))replaceRange(r,markup);
            return;
        }
        if(!d.path.empty() && files::dir(d.path)==files::dir(dest))dest=files::name(dest);
        std::replace(dest.begin(),dest.end(),L'\\',L'/');
        replaceRange(r,L"!["+label+L"](<"+dest+L">)");return;
    }
    if(label.empty())label=tx(L"Enlace",L"Link",L"T’inkina");
    // The destination is editable directly on the active line.
    int a=r.a+length(label)+3;
    replaceRange(r,L"["+label+L"](https://)",a,a+8);
}
// Skip only the Markdown separator, never the paragraph on either side.
// With two Enters the intermediate paragraph remains a real caret stop.
bool paragraphGap(int i){
    auto& raw=doc().raw;
    if(i<=0 || i>=length(raw) || raw[i-1]!='\n' || raw[i]!='\n' || scriptMark(raw).present)return false;
    int a=i-1;while(a>0 && raw[a-1]=='\n')--a;
    if(!((i-a)&1) || i<projection.headerEnd)return false;
    auto k=projection.firstSpan(i);
    if(k<projection.spans.size() && projection.spans[k].raw.a==i && projection.spans[k].style==CodeBlock)return false;
    return true;
}
bool editorEnter(bool shift){
    if(!visual() && shift)return false;
    remember();auto &d=doc();auto r=d.sel;
    if(!visual() && !r.empty())return false;
    int a=lineStart(d.raw,r.a),b=lineEnd(d.raw,r.a);
    View line=View(d.raw).substr(a,b-a);
    Prefix p=prefix(line);
    bool beforeClose=r.a+1==b && d.raw[r.a]==')';
    if(visual() && !shift && r.empty() && (r.a==b || beforeClose) && scriptMark(d.raw).present){
        script::Plan plan(d.raw,cfg.scriptWords);
        auto row=plan.rows[plan.index(a)];
        if(row.a==a && (!beforeClose || row.role==script::Direction) && (row.role==script::Speaker || row.role==script::Direction || row.role==script::Speech)){
            pending=0;
            replaceRange({b,b},row.role==script::Speech?L"\n\n":L"\n");
            return true;
        }
    }
    bool literal=false;
    if(visual()){
        pending=0;
        auto i=projection.firstSpan(a);
        int kind=i<projection.spans.size() && projection.spans[i].raw.a==a?projection.spans[i].style:0;
        literal=kind==Fence || kind==CodeBlock || kind==Table ||
                at(line,0,L"    ") || at(line,0,L"\t") || a<projection.headerEnd;
        if(!literal && r.empty() && p.type>=Heading && p.type<=6 && r.a<=a+p.size){
            // Keep every leading # attached to its heading.
            replaceRange({a,a},shift || scriptMark(d.raw).present?L"\n":L"\n\n",a,a);return true;
        }
    }
    if(!shift && !literal && r.empty()){
        wstring tag;
        if(p.type==Task || p.type==Done)tag=L"- [ ] ";
        else if(p.type==Bullet||p.type==Quote)tag=line.substr(0,p.size);
        else{
            int n=0;while(n<length(line) && iswdigit(line[n]) && n<8)++n;
            if(n && at(line,n,L". ")){p.size=n+2;tag=to_wstring(_wtoi(d.raw.c_str()+a)+1)+L". ";}
        }
        if(!tag.empty() && r.a>=a+p.size){
            if(length(line)==p.size){
                bool leaveList=visual() && spacing::list(spacing::kind(line)) &&
                    spacing::list(spacing::previous(d.raw,a)) && !scriptMark(d.raw).present;
                replaceRange({a,b},leaveList?L"\n":L"");
            }
            else replaceRange(r,L"\n"+tag);
            return true;
        }
    }
    if(!visual())return false;
    // A Markdown paragraph is separated by a blank line. Use one history entry
    // for both LFs and keep the insertion outside hidden closing delimiters.
    // In prose, headings and empty paragraphs use the same gap as body text.
    bool paragraph=!shift && !literal;
    if(scriptMark(d.raw).present)paragraph=paragraph && !p.type && line.find_first_not_of(L" \t")!=View::npos;
    auto patch=projection.change(d.raw,selection(surface()),paragraph?L"\n\n":L"\n");
    replaceRange(patch.range,patch.text);
    return true;
}
bool equalCase(View s,int a,View key){
    return a>=0 && a+key.size()<=s.size() && CompareStringOrdinal(s.data()+a,length(key),key.data(),length(key),TRUE)==CSTR_EQUAL;
}
void findAction(int id){
    wstring key=controlText(findBox);if(key.empty())return;
    remember();auto& d=doc();wstring sub=controlText(replaceBox);
    const wstring &s=visual()?projection.text:d.raw;
    auto r=selection(surface());
    if(id==ReplaceOne && r.size()==length(key) && equalCase(s,r.a,key)){
        auto p=visual()?projection.change(d.raw,r,sub):Patch{r,sub};
        replaceRange(p.range,p.text);r=selection(surface());
    }
    if(id==ReplaceAll){
        wstring changedText;int count=0,previous=0;
        for(int a=0;a+length(key)<=length(s);){
            if(!equalCase(s,a,key)){++a;continue;}
            Range range{a,a+length(key)};
            auto p=visual()?projection.change(d.raw,range,sub):Patch{range,sub};
            if(p.range.a>=previous){
                changedText+=d.raw.substr(previous,p.range.a-previous);changedText+=p.text;
                previous=p.range.b;++count;
            }
            a+=length(key);
        }
        if(count){changedText+=d.raw.substr(previous);replaceRange({0,length(d.raw)},changedText,0,0);}
        statusText=to_wstring(count)+tx(L" reemplazos",L" replacements",L" tikray");invalidate();return;
    }
    int offset=-1;
    for(int i=0;i<length(s);i++){
        int j=(r.b+i)%length(s);
        if(equalCase(s,j,key)){offset=j;break;}
    }
    if(offset<0)statusText=tx(L"Sin coincidencias",L"No matches",L"Manam tarisqachu");
    else{
        selectRange(surface(),{offset,offset+length(key)});send(surface(),EM_SCROLLCARET);statusText.clear();
    }
    invalidate();
}

#include "ortografia.hpp"
#include "personal_dic.hpp"
// Keep the spell checker's offsets unchanged. A comment tag such as [rev]
// is syntax, while the message after it is still ordinary prose.
void skipCommentTags(wstring& sample,int start,View raw,const Projection* view){
    auto mark=scriptMark(raw);
    if(!mark.present)return;
    for(int a=0;a<length(sample);){
        int b=lineEnd(sample,a);
        int source=view?lineStart(raw,view->right(start+a)):start+a;
        if(source>=mark.end && scriptComment(raw.substr(source,lineEnd(raw,source)-source),cfg.scriptWords)){
            int i=a;
            while(i<b && (sample[i]==' ' || sample[i]=='\t' || sample[i]=='/' || sample[i]=='>'))++i;
            if(i<b && sample[i]=='['){
                auto end=sample.find(']',i+1);
                if(end<size_t(b))std::fill(sample.begin()+i,sample.begin()+end+1,L' ');
            }
        }
        a=b+1;
    }
}
// Give new marks a short frame budget. Fast views can paint them together
// without making long documents block mouse and keyboard input.
void paintSpelling(){
    if(!checking() || doc().mode==Reader || spellMarks.empty())return;
    HWND w=surface();
    if(GetCapture()==w || wheel::running()){arm(spellTimer,100);return;}
    double deadline=wheel::milliseconds()+8;
    busy=true;
    auto sel=selection(w);POINT pos{};ptr(w,EM_GETSCROLLPOS,0,&pos);
    send(w,WM_SETREDRAW,FALSE);
    bool painted=false;
    while(!spellMarks.empty()){
        auto r=spellMarks.back();
        spellMarks.pop_back();
        if(r.a<0 || r.b<=r.a || r.b>length(visual()?projection.text:doc().raw))continue;
        selectRange(w,r);
        CHARFORMAT2W current{};current.cbSize=sizeof current;
        ptr(w,EM_GETCHARFORMAT,SCF_SELECTION,&current);
        if(!(current.dwMask&CFM_UNDERLINETYPE) || !(current.dwEffects&CFE_UNDERLINE) || current.bUnderlineType!=CFU_UNDERLINEWAVE){
            underlineWord(w);painted=true;
        }
        if(visual())rememberWave(r);
        if(wheel::milliseconds()>=deadline)break;
    }
    selectRange(w,sel);ptr(w,EM_SETSCROLLPOS,0,&pos);
    send(w,WM_SETREDRAW,TRUE);
    if(painted)RedrawWindow(w,nullptr,nullptr,RDW_INVALIDATE|RDW_NOERASE);
    busy=false;
    if(!spellMarks.empty())arm(spellTimer,15);
}
vector<Range> spellingErrors(const wstring& sample){
    std::vector<Range> mistakes;
    if(spanish.dict || lexicon.ready()){
        // The viewport is already bounded to 6000 characters. A second cap
        // on word count made the last lines change when the first scrolled out.
        for(int i=0;i<length(sample);){
            if(!iswalpha(sample[i])){++i; continue;}
            int a=i++;
            while(i<length(sample) && (iswalpha(sample[i]) || (lexicon.ready() &&
                  quechua::apostrophe(sample[i]) && i+1<length(sample) && iswalpha(sample[i+1]))))++i;
            auto word=View(sample).substr(a,i-a);
            if(!(lexicon.ready()?lexicon.correct(word):spanish.correct(word)))mistakes.push_back({a,i});
        }
    }else{
        ComPtr<IEnumSpellingError> errors;
        if(FAILED(speller->Check(sample.c_str(),&errors))||!errors)return {};
        for(int n=0;n<length(sample);++n){
            ComPtr<ISpellingError> e;
            if(errors->Next(&e)!=S_OK || !e)break;
            ULONG a=0,k=0;
            if(FAILED(e->get_StartIndex(&a))||FAILED(e->get_Length(&k))||!k || a>=sample.size() || k>sample.size()-a)continue;
            mistakes.push_back({int(a),int(a+k)});
        }
    }
    mistakes.erase(std::remove_if(mistakes.begin(),mistakes.end(),[&](Range r){
        return spelling::personal.contains(View(sample).substr(r.a,r.size()));
    }),mistakes.end());
    return mistakes;
}
void spell(){
    spellMarks.clear();
    if(!checking() || busy || composing || doc().mode==Reader)return;
    const auto& s=visual()?projection.text:doc().raw;
    if(s.empty())return;
    int first=int(send(surface(),EM_LINEINDEX,send(surface(),EM_GETFIRSTVISIBLELINE)));
    int atLine=lineStart(s,clamp(first,0,length(s)));
    // Restrict the check to the viewport, including the last wrapped word.
    RECT area{};ptr(surface(),EM_GETRECT,0,&area);
    POINTL corner{area.right-1,area.bottom-1};
    int last=int(ptr(surface(),EM_CHARFROMPOS,0,&corner));
    int end=min(length(s),atLine+6000);
    if(last>first && last<end){
        end=last+1;
        while(end<length(s) && end<atLine+6000 && iswalpha(s[end]))++end;
    }
    wstring sample=s.substr(atLine,end-atLine);
    skipCommentTags(sample,atLine,doc().raw,visual()?&projection:nullptr);
    auto mistakes=spellingErrors(sample);
    // Don't even move the RichEdit selection for marks already in the frame.
    auto previous=visibleWaves(doc(),projection);
    doc().waves.clear();
    std::sort(previous.begin(),previous.end(),[](Range a,Range b){return a.a<b.a;});
    for(auto it=mistakes.rbegin();it!=mistakes.rend();++it){
        if(it->b==length(sample) && end<length(s) && iswalpha(s[end]))continue;
        Range r{atLine+it->a,atLine+it->b};
        while(!previous.empty() && previous.back().a>r.a)previous.pop_back();
        if(!previous.empty() && previous.back().a==r.a && previous.back().b==r.b)rememberWave(r);
        else spellMarks.push_back(r);
    }
    paintSpelling();
}
void exportPdf(const wstring& output={},bool themed=false,bool keepLinks=true,bool numbers=false,const wstring* scriptCopy=nullptr);

void chooseFont(){
    LOGFONTW lf{};wcscpy_s(lf.lfFaceName,cfg.face.c_str());lf.lfHeight=-MulDiv(cfg.fontSize,dpi,72);
    CHOOSEFONTW c{};c.lStructSize=sizeof c;c.hwndOwner=win;c.lpLogFont=&lf;c.Flags=CF_SCREENFONTS|CF_INITTOLOGFONTSTRUCT|CF_FORCEFONTEXIST|CF_LIMITSIZE|CF_NOSCRIPTSEL;
    c.nSizeMin=8;c.nSizeMax=36;
    if(ChooseFontW(&c)){cfg.face=lf.lfFaceName;cfg.fontSize=clamp(c.iPointSize/10,8,36);}
}
void appearance(){
    pal=cfg.colors();themes::frame(win,cfg.dark(),pal);
    for(auto& tab:docs)if(tab->guide)images::guideLegend(*tab);
    for(auto v:{editor,preview,findBox,replaceBox})themes::control(v,cfg.dark());
    if(fieldBrush)DeleteObject(fieldBrush);
    fieldBrush=CreateSolidBrush(pal.code);
    InvalidateRect(findBox,nullptr,TRUE);InvalidateRect(replaceBox,nullptr,TRUE);invalidate();
}
void registerMD(){
    wchar_t path[32768]={};GetModuleFileNameW(nullptr,path,32768);
    const wstring root=L"Software\\Classes\\Applications\\Qillqay.exe";
    auto put=[](const wstring& k,LPCWSTR name,const wstring& value){
        return RegSetKeyValueW(HKEY_CURRENT_USER,k.c_str(),name,REG_SZ,value.c_str(),DWORD((value.size()+1)*sizeof(wchar_t)))==ERROR_SUCCESS;
    };
    if(put(root,L"FriendlyAppName",L"Qillqay") && put(root+L"\\SupportedTypes",L".md",L"") &&
       put(root+L"\\shell\\open\\command",nullptr,L"\""+wstring(path)+L"\" \"%1\"") &&
       put(L"Software\\Classes\\Qillqay.Markdown",nullptr,L"Documento Markdown") &&
       put(L"Software\\Classes\\Qillqay.Markdown\\shell\\open\\command",nullptr,L"\""+wstring(path)+L"\" \"%1\"") &&
       RegSetKeyValueW(HKEY_CURRENT_USER,L"Software\\Classes\\.md\\OpenWithProgids",L"Qillqay.Markdown",REG_NONE,nullptr,0)==ERROR_SUCCESS)
        MessageBoxW(win,tx(L"Qillqay se agregó a «Abrir con» para .md. Puedes elegir «Siempre» al abrir un archivo desde el Explorador.",L"Qillqay is now listed in Open with for .md files. Choose Always in Explorer to make it the default.",L".md qillqakunapaq «Kaywan kichay» nisqapi Qillqayña kachkan. Sapa kuti Qillqaywan kichanapaq Explorer nisqapi «Siempre» nisqata akllay."),L"Qillqay",MB_OK);
    else alert(tx(L"No se pudo completar el registro para este usuario.",L"Could not register the app for this user.",L"Manam kay ruwaqpaq qillqachiyta atikunchu."));
}
HMENU menu(){return CreatePopupMenu();}
void item(HMENU m,int id,LPCWSTR label,bool checked=false,bool enabled=true){
    AppendMenuW(m,MF_STRING|(checked?MF_CHECKED:0)|(enabled?0:MF_GRAYED),id,label);
}
void divider(HMENU m){AppendMenuW(m,MF_SEPARATOR,0,nullptr);}
void historyItems(HMENU m){
    item(m,Undo,tx(L"Deshacer\tCtrl+Z",L"Undo\tCtrl+Z",L"Kutichiy\tCtrl+Z"),false,!doc().history.undo.empty());
    item(m,Redo,tx(L"Rehacer\tCtrl+Y",L"Redo\tCtrl+Y",L"Rurapay\tCtrl+Y"),false,!doc().history.redo.empty());
}
void submenu(HMENU m,HMENU sub,LPCWSTR name){AppendMenuW(m,MF_POPUP,reinterpret_cast<UINT_PTR>(sub),name);}
HMENU formats(){
    HMENU m=menu();
    item(m,Paragraph,tx(L"Párrafo\tCtrl+0",L"Paragraph\tCtrl+0",L"Qillqasqa t’aqa\tCtrl+0"));item(m,H1,tx(L"Título 1\tCtrl+1",L"Heading 1\tCtrl+1",L"Uma suti 1\tCtrl+1"));item(m,H2,tx(L"Título 2\tCtrl+2",L"Heading 2\tCtrl+2",L"Uma suti 2\tCtrl+2"));item(m,H3,tx(L"Título 3\tCtrl+3",L"Heading 3\tCtrl+3",L"Uma suti 3\tCtrl+3"));
    divider(m);
    item(m,Strong,tx(L"Negrita\tCtrl+B",L"Bold\tCtrl+B",L"Rakhu\tCtrl+B"));
    item(m,Emphasis,tx(L"Cursiva\tCtrl+I",L"Italic\tCtrl+I",L"Kinrasqa\tCtrl+I"));
    divider(m);item(m,Unordered,tx(L"Viñetas\tCtrl+L",L"Bullets\tCtrl+L",L"Ch’ikukuna\tCtrl+L"));item(m,Ordered,tx(L"Lista numerada",L"Numbered list",L"Yupasqa sinri"));item(m,Todo,tx(L"Casillas de verificación",L"Checklist",L"Ch’ikunapaq sinri"));
    item(m,Blockquote,tx(L"Cita\tCtrl+Q",L"Quote\tCtrl+Q",L"Hukpa rimasqan\tCtrl+Q"));divider(m);item(m,Mono,tx(L"Código en línea\tCtrl+Mayús+K",L"Inline code\tCtrl+Shift+K",L"Sinripi código\tCtrl+Shift+K"));item(m,Cross,tx(L"Tachado\tCtrl+Alt+U",L"Strikethrough\tCtrl+Alt+U",L"Chakasqa\tCtrl+Alt+U"));
    item(m,HighlightText,tx(L"Resaltar\tCtrl+Mayús+H",L"Highlight\tCtrl+Shift+H",L"K’anchachiy\tCtrl+Shift+H"));
    item(m,NormalizeSpacing,tx(L"Normalizar espaciado…\tCtrl+Mayús+N",L"Normalize spacing…\tCtrl+Shift+N",L"Ch’usaq sinrikunata allichay…\tCtrl+Shift+N"),false,spacing::available());
    item(m,Footnote,tx(L"Nota al pie\tCtrl+Mayús+F",L"Footnote\tCtrl+Shift+F",L"Raphipa chakinpi qillqa\tCtrl+Shift+F"));
    item(m,Hyperlink,tx(L"Enlace\tCtrl+K",L"Link\tCtrl+K",L"T’inkina\tCtrl+K"));item(m,Picture,tx(L"Imagen local…\tCtrl+Mayús+I",L"Local image…\tCtrl+Shift+I",L"Kaypi siq’i…\tCtrl+Shift+I"));item(m,Grid,tx(L"Insertar o editar tabla…\tCtrl+T",L"Insert or edit table…\tCtrl+T",L"Llikachasqata yapay utaq tikray…\tCtrl+T"));return m;
}
#include "plugins.hpp"
void languageMenu(HMENU root){
    HMENU lang=menu();
    item(lang,LangEs,L"Español",uiLanguage==0);item(lang,LangEn,L"English",uiLanguage==1);
    item(lang,LangQu,southernQuechuaName,uiLanguage==2);
    submenu(root,lang,tx(L"Idioma",L"Language",L"Simi"));
}
void userGuide(bool plugin){
    int idx=-1;
    for(int i=0;i<int(docs.size());++i)if(docs[i]->guide)idx=i;
    if(idx<0){
        auto d=std::make_unique<Document>();
        d->raw=manual(cfg.scriptWords);images::guideSample(*d);d->mode=Reader;d->guide=true;addDoc(std::move(d));
    }else switchTab(idx);
    if(!doc().guide)return;
    auto match=doc().raw.find(L"**Plugins**");
    int at=plugin && match!=wstring::npos?projection.visible(int(match)):0;
    selectRange(surface(),{at,at});send(surface(),EM_SCROLLCARET);
}
// One welcome per installation and Windows profile. A command-line document
// never loses focus to the guide, even when it is opened before first launch.
bool welcomeDue(const wstring& profile,const wstring& installation){
    if(profile.empty() || installation.empty())return false;
    wchar_t seen[64]{};
    GetPrivateProfileStringW(L"Qillqay",L"GuiaVista",L"",seen,64,profile.c_str());
    return installation!=seen;
}
// Choose the first tab before showing the main window so an untitled
// draft never flashes behind the welcome guide.
bool initialTab(const wstring& stamp){
    if(!docs.empty())return false;
    if(welcomeDue(cfg.file,stamp)){
        userGuide(false);
        if(active>=0 && doc().guide)return true;
    }
    if(docs.empty())addDoc(std::make_unique<Document>());
    return false;
}
bool finishWelcome(const wstring& stamp){
    if(active<0 || !doc().guide || !quick::show())return false;
    CreateDirectoryW(files::dir(cfg.file).c_str(),nullptr);
    return WritePrivateProfileStringW(L"Qillqay",L"GuiaVista",stamp.c_str(),cfg.file.c_str())!=FALSE;
}
wstring installationStamp(){
    wchar_t path[32768]{},registered[32768]{},stamp[64]{};
    DWORD size=sizeof(registered);
    if(!GetModuleFileNameW(nullptr,path,32768) ||
       RegGetValueW(HKEY_LOCAL_MACHINE,L"Software\\Microsoft\\Windows\\CurrentVersion\\App Paths\\Qillqay.exe",
                    nullptr,RRF_RT_REG_SZ,nullptr,registered,&size)!=ERROR_SUCCESS || _wcsicmp(path,registered))return {};
    size=sizeof(stamp);
    if(RegGetValueW(HKEY_LOCAL_MACHINE,L"Software\\Qillqay",L"WelcomeId",RRF_RT_REG_SZ,nullptr,stamp,&size)!=ERROR_SUCCESS)return {};
    return stamp;
}
void refreshLabels(bool languageChanged){
    for(auto& tab:docs)if(tab->guide){
        tab->raw=manual(cfg.scriptWords);
        if(languageChanged){images::guideLegend(*tab);tab->sel={};tab->scroll={};}
        else tab->sel.a=tab->sel.b=min(tab->sel.a,length(tab->raw));
    }
    if(sidePane.open() && (sidePane.file().guide || scriptMark(sidePane.file().raw).present)){
        rememberOther();sidePane.stale=true;sidePane.row={-1,-1};
        if(languageChanged && sidePane.file().guide)sidePane.sel={};
    }
    statusText.clear();render(doc().guide);
}
void applyScriptWords(const ScriptWords& words){
    if(cfg.scriptWords==words)return;
    remember();cfg.scriptWords=words;
    refreshLabels(false);
}
void changeLanguage(int lang,bool persist=true){
    remember();uiLanguage=clamp(lang,0,2);if(persist)cfg.write();
    ptr(findBox,EM_SETCUEBANNER,TRUE,tx(L"Buscar",L"Find",L"Maskhay"));
    ptr(replaceBox,EM_SETCUEBANNER,TRUE,tx(L"Reemplazar por",L"Replace with",L"Kaywan tikray"));
    refreshLabels(true);plugins::notify(Q_LANGUAGE);
}
inline LPCWSTR scriptTagsLabel(){
    return tx(L"Etiquetas de guion",L"Script tags",L"Guion unanchakuna");
}
namespace themes{inline int choose();inline LPCWSTR displayName(int i);inline bool edit();}
LPCWSTR viewLabel(Mode m){
    switch(m){
    case Visual:return tx(L"Visual",L"Visual",L"Rikuy");
    case Source:return tx(L"Fuente",L"Raw",L"Kikin qillqa");
    case Reader:return tx(L"Lectura",L"Read",L"Ñawinchay");
    default:return sidePane.open()?tx(L"Unir",L"Merge",L"Huñuy"):tx(L"Dividir",L"Split",L"Rakiy");
    }
}
wstring viewHint(Mode m,bool menuText=false){
    auto name=viewLabel(m);
    if(m==Split && !menuText)
        name=sidePane.open()?tx(L"Reunir las pestañas",L"Merge tab bars",L"Raphikunata huñuy")
                            :tx(L"Dividir pestaña",L"Split tab",L"Raphita iskayman rakiy");
    return wstring(name)+(menuText?L"\t":L" · ")+tx(L"Ctrl+Mayús+",L"Ctrl+Shift+",L"Ctrl+Shift+")+to_wstring(m+1);
}
void fillViews(HMENU m,Mode current){
    for(auto v:{Visual,Source,Reader})
        item(m,ModeStart+v,viewHint(v,true).c_str(),v==current);
}
namespace updates {
constexpr UINT completed=WM_APP+77;
bool running=false,manual=false,waiting=false,started=false;
Release result;
bool installing=false;
void install(const Release& target);
inline UINT minutes(){
    FILETIME now{};GetSystemTimeAsFileTime(&now);
    ULARGE_INTEGER t{};t.LowPart=now.dwLowDateTime;t.HighPart=now.dwHighDateTime;
    return UINT(t.QuadPart/600000000ull);
}
inline bool due(UINT last,UINT now){return !last || last>now || now-last>=1440;}
// On first run the INI directory may not exist yet. If it cannot be
// written, still respect the interval instead of polling every 1.5 seconds.
UINT lastAttempt=0;
UINT lastCheck(){
    return max(lastAttempt,GetPrivateProfileIntW(L"Qillqay",L"UpdateCheckMinute",0,cfg.file.c_str()));
}
void recordCheck(){
    lastAttempt=minutes();
    CreateDirectoryW(files::dir(cfg.file).c_str(),nullptr);
    WritePrivateProfileStringW(L"Qillqay",L"UpdateCheckMinute",to_wstring(lastAttempt).c_str(),cfg.file.c_str());
}
DWORD WINAPI worker(void* param){
    Release found;
    try{found=check();}catch(...){found={};}
    // No document pointers or heap allocations cross the window boundary.
    PostMessageW(static_cast<HWND>(param),completed,(found.zip?1:0)|(found.preview?2:0),LPARAM(found.number));
    return 0;
}
void schedule(){
    KillTimer(win,updateTimer);
    if(!started || running || installing || !cfg.autoUpdates())return;
    UINT now=minutes(),last=lastCheck();
    arm(updateTimer,due(last,now)?1500:(1440-(now-last))*60000);
}
void begin(bool byUser){
    if(installing)return;
    if(running){
        if(byUser)manual=true;
        invalidate();return;
    }
    if(!byUser){
        if(!cfg.autoUpdates())return;
        auto last=lastCheck();
        if(!due(last,minutes())){schedule();return;}
    }
    HANDLE job=CreateThread(nullptr,0,worker,win,0,nullptr);
    if(!job){
        if(byUser)alert(tx(L"No se pudo iniciar la consulta.",L"Could not start the update check.",L"Manam maskhayta qallariyta atikunchu."));
        return;
    }
    CloseHandle(job);
    running=true;manual=byUser;waiting=false;
    if(cfg.autoUpdates())recordCheck();
    invalidate();
}
void start(){
    started=true;schedule();
}
void toggle(){
    bool enable=!cfg.autoUpdates();
    if(!cfg.setUpdates(enable)){
        alert(tx(L"No se pudo guardar la preferencia.",L"Could not save this preference.",L"Manam akllasqaykita waqaychayta atikunchu."));
        return;
    }
    if(enable)begin(true);
    else if(!manual)waiting=false;
    schedule();
}
void show(){
    if(!waiting || busy || composing || active<0 || !IsWindowEnabled(win) || GetForegroundWindow()!=win)return;
    waiting=false;
    if(!manual && !cfg.autoUpdates())return;
    if(!result){
        if(manual)alert(tx(L"No se pudo consultar GitHub. Puedes seguir trabajando sin conexión y volver a intentarlo más tarde.",
            L"Could not check GitHub. You can keep working offline and try again later.",L"Manam GitHub nisqaman yaykuyta atikunchu. Internet mana kaptinpas llamk’ayta atinki. Qhipaman yapamanta maskhay."));
        return;
    }
    if(result.number<=rank(current)){
        if(manual)MessageBoxW(win,(wstring(L"Qillqay ")+current+L"\n"+tx(L"Ya tienes la versión más reciente.",L"You're up to date.",L"Musuq Qillqaytaña hap’inki.")).c_str(),L"Qillqay",MB_OK|MB_ICONINFORMATION);
        return;
    }
    auto target=result;
    wstring question=wstring(L"Qillqay ")+current+L"  →  "+version(target.number);
    if(target.preview)question+=tx(L" (preliminar)",L" (preview)",L" (mallinapaq)");
    if(target.zip){
        alert(tx(L"Esta versión solo tiene un ZIP. Vuelve a intentarlo cuando se publique el instalador.",
            L"This release only has a ZIP. Try again when the installer is published.",L"ZIP nisqalla kachkan. Churana rikuriptin yapamanta maskhay."));return;
    }
    question+=tx(L"\n\n¿Descargar e instalar la actualización?\nWindows pedirá permiso. Qillqay se reiniciará con las pestañas y borradores de esta ventana.",
        L"\n\nDownload and install this update?\nWindows will ask for permission. Qillqay will restart with this window’s tabs and drafts.",
        L"\n\n¿Musuq Qillqayta uraykachispa churankichu?\nWindows saqiyta mañakunqa. Qillqayqa kay t’uqupa raphinkunawan, qillqasqaykikunawan yapamanta kichakunqa.");
    if(MessageBoxW(win,question.c_str(),L"Qillqay",MB_YESNO|MB_ICONINFORMATION|MB_DEFBUTTON2)==IDYES)
        install(target);
}
void finish(WPARAM options,LPARAM code){
    if(!running || options>3 || code<0 || Rank(code)>=part*part*part)return;
    running=false;result={Rank(code),bool(options&1),bool(options&2)};
    waiting=manual || result.number>rank(current);
    invalidate();schedule();show();
    if(waiting && GetForegroundWindow()==win)arm(updateTimer,800);
}
}
HMENU preferencesMenu(){
    HMENU prefs=menu();
    item(prefs,AutoUpdates,tx(L"Buscar actualizaciones a diario en GitHub",L"Check GitHub for updates daily",L"Sapa p’unchaw GitHubpi musuq Qillqayta maskhay"),cfg.autoUpdates());
    item(prefs,AutoSave,tx(L"Guardado automático",L"Autosave",L"Kikillan waqaychay"),cfg.autosave);
    item(prefs,ScriptTags,(wstring(scriptTagsLabel())+L"…").c_str());
    divider(prefs);
    item(prefs,0,tx(L"Abrir desde Windows",L"Open from Windows",L"Windowsmanta kichay"),false,false);
    item(prefs,OpenInTab,tx(L"En una pestaña nueva",L"In a new tab",L"Musuq raphipi"));
    item(prefs,OpenInWindow,tx(L"En una ventana nueva",L"In a new window",L"Musuq t’uqupi"));
    CheckMenuRadioItem(prefs,OpenInTab,OpenInWindow,cfg.openInTabs()?OpenInTab:OpenInWindow,MF_BYCOMMAND);
    divider(prefs);
    item(prefs,0,tx(L"Imágenes pegadas",L"Pasted images",L"K’askachisqa siq’ikuna"),false,false);
    item(prefs,PasteEmbedded,tx(L"Dentro del .md",L"Inside the .md file",L".md qillqa ukhupi"));
    item(prefs,PasteFolder,tx(L"En la carpeta «imagenes»",L"In the “imagenes” folder",L"«imagenes» wayaqapi"));
    CheckMenuRadioItem(prefs,PasteEmbedded,PasteFolder,cfg.embedOnPaste()?PasteEmbedded:PasteFolder,MF_BYCOMMAND);
    divider(prefs);
    item(prefs,0,tx(L"Compresión al pegar",L"Compression on paste",L"K’askachispa huch’uyyachiy"),false,false);
    item(prefs,CompressOff,tx(L"Sin compresión adicional",L"No extra compression",L"Mana aswan huch’uyyachisqa"));
    item(prefs,CompressBalanced,tx(L"Equilibrada",L"Balanced",L"Chawpi"));
    item(prefs,CompressCompact,tx(L"Compacta · hasta 1600 px",L"Compact · up to 1600 px",L"Huch’uy · 1600 px kama"));
    CheckMenuRadioItem(prefs,CompressOff,CompressCompact,CompressOff+int(cfg.compression()),MF_BYCOMMAND);
    divider(prefs);
    item(prefs,0,tx(L"Tablas",L"Tables",L"Llikachasqakuna"),false,false);
    item(prefs,WrapTables,tx(L"Ajustar texto",L"Wrap text",L"Qillqata sinrikunapi tupachiy"));
    item(prefs,SlideTables,tx(L"Desplazamiento horizontal",L"Scroll horizontally",L"Waqtaman kuyuchiy"));
    CheckMenuRadioItem(prefs,WrapTables,SlideTables,cfg.slideTables?SlideTables:WrapTables,MF_BYCOMMAND);
    return prefs;
}
void showMenu(int id){
    recent::Paths paths;
    HMENU m=id==FormatMenu?formats():menu();
    if(id!=FormatMenu){
        item(m,New,tx(L"Nuevo\tCtrl+N",L"New\tCtrl+N",L"Musuq\tCtrl+N"));item(m,Open,tx(L"Abrir…\tCtrl+O",L"Open…\tCtrl+O",L"Kichay…\tCtrl+O"));
        paths=recent::read();
        HMENU history=menu();
        if(paths.empty())item(history,0,tx(L"Sin archivos recientes",L"No recent files",L"Manam qhipa qillqa kanchu"),false,false);
        else{
            for(int i=0;i<int(paths.size());++i)item(history,RecentStart+i,recent::label(paths[i]).c_str());
            divider(history);
            item(history,ClearRecent,tx(L"Borrar historial",L"Clear history",L"Sinrita pichay"));
        }
        submenu(m,history,tx(L"Abrir recientes",L"Open recent",L"Qhipa qillqakunata kichay"));
        item(m,Save,tx(L"Guardar\tCtrl+S",L"Save\tCtrl+S",L"Waqaychay\tCtrl+S"));
        item(m,SaveAs,tx(L"Guardar como…\tCtrl+Mayús+S",L"Save as…\tCtrl+Shift+S",L"Huk sutiwan waqaychay…\tCtrl+Shift+S"));
        item(m,SavePortable,tx(L"Guardar copia con imágenes…",L"Save a copy with images…",L"Siq’ikunawan kikinchasqata waqaychay…"),false,!doc().guide);
        item(m,Print,tx(L"Exportar a PDF…\tCtrl+P",L"Export PDF…\tCtrl+P",L"PDF lluqsichiy…\tCtrl+P"));
        item(m,ExportHtml,tx(L"Exportar a HTML autónomo…",L"Export standalone HTML…",L"Sapallan HTML lluqsichiy…"));divider(m);
        historyItems(m);
        item(m,Find,doc().mode==Reader?tx(L"Buscar\tCtrl+F",L"Find\tCtrl+F",L"Maskhay\tCtrl+F"):tx(L"Buscar y reemplazar\tCtrl+F",L"Find and replace\tCtrl+F",L"Maskhay, tikray\tCtrl+F"));
        if(doc().mode!=Reader)submenu(m,formats(),tx(L"Formato e inserción",L"Format and insert",L"Sumaqchay, yapay"));
        divider(m);
        HMENU views=menu();
        fillViews(views,doc().mode);divider(views);
        if(!doc().guide){
            bool enabled=scriptMark(doc().raw).present;
            item(views,ScriptToggle,tx(L"Modo guion\tAlt+G",L"Script mode\tAlt+G",L"Guion qillqay\tAlt+G"),enabled);
            if(enabled)item(views,ScriptTools,tx(L"Herramientas de guion",L"Script tools",L"Guion yanapakuna"));
            divider(views);
        }
        item(views,ShowMarks,tx(L"Mostrar marcas de formato\tCtrl+Mayús+8",L"Show formatting marks\tCtrl+Shift+8",
            L"Unanchakunata rikuchiy\tCtrl+Shift+8"),showMarks && doc().mode==Visual,doc().mode==Visual);
        item(views,ModeStart+Split,viewHint(Split,true).c_str());
        if(sidePane.open())item(views,PaneNext,tx(L"Cambiar panel\tF6",L"Switch pane\tF6",L"T’aqata tikray\tF6"));
        submenu(m,views,tx(L"Vista",L"View",L"Qhaway"));
        item(m,Concentrate,tx(L"Concentración\tF11",L"Focus mode\tF11",L"Yuyay huñuy\tF11"),focusMode);item(m,Theme,tx(L"Modo oscuro",L"Dark mode",L"Tuta"),cfg.dark());
        HMENU colors=menu();
        wstring gallery=wstring(tx(L"Temas",L"Themes",L"Rikch’aykuna"))+L" · "+themes::displayName(cfg.current)+tx(L"…\tCtrl+Mayús+T",L"…\tCtrl+Shift+T",L"…\tCtrl+Shift+T");
        item(colors,ThemeGallery,gallery.c_str());
        item(colors,EditTheme,tx(L"Personalizar tema…",L"Customize theme…",L"Rikch’ayta tikray…"));divider(colors);
        item(colors,Font,tx(L"Fuente y tamaño…",L"Font and size…",L"Qillqa rikch’ay, sayay…"));item(colors,ZoomIn,tx(L"Aumentar\tCtrl++",L"Zoom in\tCtrl++",L"Hatunyachiy\tCtrl++"));item(colors,ZoomOut,tx(L"Reducir\tCtrl+-",L"Zoom out\tCtrl+-",L"Huch’uyyachiy\tCtrl+-"));

        submenu(m,colors,tx(L"Apariencia",L"Appearance",L"Rikch’ay"));
        submenu(m,preferencesMenu(),tx(L"Preferencias",L"Preferences",L"Akllanakuna"));
        HMENU spellingMenu=menu();
        item(spellingMenu,NoSpell,tx(L"Desactivado",L"Off",L"Mana llamk’aq"),!checking(),!spelling::pendingJob);
        divider(spellingMenu);
        for(auto& o:spelling::options)
            item(spellingMenu,o.id,spelling::label(o),spelling::selected==o.id,!spelling::pendingJob);
        divider(spellingMenu);
        item(spellingMenu,0,spelling::pendingJob?
            tx(L"Instalando…",L"Installing…",L"Churachkan…"):
            tx(L"Elige un idioma para instalarlo",L"Select a language to install it",L"Churanapaq simita akllay"),false,false);
        submenu(m,spellingMenu,tx(L"Ortografía",L"Spelling",L"Allin qillqay"));
        languageMenu(m);plugins::menus(m,LoadPlugin,PluginGuide);
        HMENU help=menu();
        item(help,Guide,tx(L"Guía y atajos\tF1",L"Guide and shortcuts\tF1",L"Yanapay, utqhay ñankuna\tF1"));
        item(help,QuickGuide,scriptMark(doc().raw).present?
            tx(L"Guía rápida de guion\tCtrl+F1",L"Script quick reference\tCtrl+F1",L"Guion yanapay\tCtrl+F1"):tx(L"Guía rápida de Markdown\tCtrl+F1",L"Markdown quick reference\tCtrl+F1",L"Markdown yanapay\tCtrl+F1"));
        item(help,PluginGuide,tx(L"Guía de plugins",L"Plugin guide",L"Yapakunamanta"));
        divider(help);
        item(help,CheckUpdates,tx(L"Buscar actualizaciones en GitHub…",L"Check for updates on GitHub…",L"GitHubpi musuq Qillqayta maskhay…"),false,!updates::running);
        item(help,About,tx(L"Acerca de Qillqay",L"About Qillqay",L"Qillqaymanta"));
        submenu(m,help,tx(L"Ayuda",L"Help",L"Yanapay"));
        divider(m);item(m,RegisterMD,tx(L"Agregar a «Abrir con» para .md",L"Add to Open with for .md",L".md kichanapaq yapay"));item(m,Close,tx(L"Cerrar pestaña\tCtrl+W",L"Close tab\tCtrl+W",L"Raphita wichq’ay\tCtrl+W"));item(m,Exit,tx(L"Salir\tAlt+F4",L"Exit\tAlt+F4",L"Lluqsiy\tAlt+F4"));
    }
    POINT pos{px(8),px(41)};for(auto &h:hits)if(h.id==id)pos={h.r.left,h.r.bottom};
    ClientToScreen(win,&pos);
    auto hit=TrackPopupMenu(m,TPM_RETURNCMD|TPM_RIGHTBUTTON,pos.x,pos.y,0,win,nullptr);
    DestroyMenu(m);
    if(hit>=RecentStart && hit<RecentStart+int(paths.size()))openFile(paths[hit-RecentStart]);
    else if(hit==ClearRecent){
        if(!recent::update())alert(tx(L"No se pudo borrar el historial.",L"Could not clear history.",L"Manam pichayta atikunchu."));
    }else if(hit)action(hit);
}

int popupAtButton(HMENU m,int button){
    POINT pos{};
    for(const auto& h:hits)if(h.id==button){pos={h.r.left,h.r.bottom};break;}
    ClientToScreen(win,&pos);
    int id=TrackPopupMenu(m,TPM_RETURNCMD|TPM_RIGHTBUTTON,pos.x,pos.y,0,win,nullptr);
    DestroyMenu(m);return id;
}
void pickDocument(bool right){
    if(composing || (right && !sidePane.open()))return;
    activatePane(right);SetFocus(surface());
    HMENU m=menu();
    auto addTab=[&](int i){
        auto& file=*docs[i];wstring name=file.title();
        for(int j=0;j<int(docs.size());++j)if(i!=j && docs[j]->title()==name){
            name=file.path.empty()?name+L" ("+to_wstring(i+1)+L")":file.path;break;
        }
        for(size_t pos=0;(pos=name.find(L'&',pos))!=wstring::npos;pos+=2)name.insert(pos,1,L'&');
        if(file.dirty)name=L"• "+name;
        item(m,TabStart+i,name.c_str(),active==i);
    };
    if(!sidePane.open()){
        for(int i=0;i<int(docs.size());++i)addTab(i);
    }else{
        for(const auto& tab:groups[right].tabs)addTab(tab.index);
        bool heading=false;
        for(const auto& tab:groups[!right].tabs)if(groups[right].find(tab.index)<0){
            if(!heading){
                divider(m);
                item(m,0,tx(L"Abrir del otro panel",L"Open from other pane",L"Huk t’aqamanta kichay"),false,false);
                heading=true;
            }
            addTab(tab.index);
        }
    }
    int id=popupAtButton(m,PanePick+int(right));
    if(id>=TabStart)switchTab(id-TabStart);
}
namespace script {
int topCharacter(HWND,Mode,const Projection&);
void restoreTop(HWND,Mode,const Projection&,int,POINT&);
}
void zoomView(int id){
    int next=id==ResetZoom?100:clamp(zoomPercent+(id==ZoomIn?10:-10),50,200);
    if(next==zoomPercent || composing)return;
    remember();
    auto& d=doc();
    bool split=sidePane.open();
    if(split)settlePane();
    int first=script::topCharacter(surface(),d.mode,projection);
    int other=split?script::topCharacter(sidePane.window(),sidePane.mode,sidePane.view):0;
    FrameUpdate frame;
    zoomPercent=next;
    if(split){sidePane.row={-1,-1};sidePane.stale=true;}
    render(true);
    script::restoreTop(surface(),d.mode,projection,first,d.scroll);
    if(split)script::restoreTop(sidePane.window(),sidePane.mode,sidePane.view,other,sidePane.scroll);
}
namespace htmlExport {void save();}
void action(int id){
    wheel::cancel();
    if(id<0||busy||active<0)return;
    if(id==ScriptTags){if(!composing)script::editWords();return;}
    if(id==ScriptToggle || id==ScriptTools){
        if(!composing && !doc().guide){if(id==ScriptToggle)script::toggle();else script::tools();}
        return;
    }
    if(id==PanePick || id==PanePick+1){pickDocument(id==PanePick+1);return;}
    if(sidePane.open()){
        if(id==PaneNew || id==PaneNew+1){
            if(!composing){activatePane(id==PaneNew+1);action(New);}
            return;
        }
        if(id==PaneNext){activatePane(!sidePane.right);SetFocus(surface());return;}
        if(id==ViewMenu || id==ViewMenu+1){
            if(composing)return;
            activatePane(id==ViewMenu+1);SetFocus(surface());
            HMENU views=menu();fillViews(views,doc().mode);
            int chosen=popupAtButton(views,id);
            if(chosen)action(chosen);
            return;
        }
        if(id>=PaneView && id<PaneView+8){
            if(!composing){activatePane(id-PaneView>=4);mode(Mode((id-PaneView)%4));}
            return;
        }
    }
    if(id>=plugins::first){plugins::invoke(id);return;}
    if(id>=LangEs && id<=LangQu){changeLanguage(id-LangEs);return;}
    if(id==QuickGuide){quick::show(scriptMark(doc().raw).present);return;}
    if(id==Guide||id==PluginGuide){userGuide(id==PluginGuide);return;}
    if(id==LoadPlugin){plugins::choose();return;}
    if(id>=TabStart){
        bool right=id>=RightTab;
        int index=id%1000;
        if(composing || (right && !sidePane.open()))return;
        if(sidePane.open() && groups[right].find(index)<0)return;
        if(id>=(right?RightX:TabX))closeTab(index,right);
        else{activatePane(right);switchTab(index);}
        return;
    }
    if(id>=ModeStart && id<ModeStart+4){mode(Mode(id-ModeStart));return;}
    if(doc().mode==Reader && ((id>=H1&&id<=Grid)||id==Undo||id==Redo||id==ReplaceOne||id==ReplaceAll))return;
    if(id!=Next && id!=ReplaceOne && id!=ReplaceAll)SetFocus(surface());
    if(id==Menu || id==FormatMenu || id==More){showMenu(id);return;}
    if(id>=Strong && id<=HighlightText){inlineStyle(id);return;}
    if((id>=H1 && id<=Paragraph)||(id>=Unordered && id<=Blockquote)){blockStyle(id);return;}
    if(id>=Hyperlink && id<=Grid){insertMarkup(id);return;}
    auto &d=doc();
    switch(id){
    case New:addDoc(std::make_unique<Document>());break;
    case Open:{auto f=dialog(false);if(!f.empty())openFile(f);break;}
    case Save:case SaveAs:saveDoc(active,id==SaveAs);break;
    case Close:closeTab(active);break;
    case Exit:PostMessageW(win,WM_CLOSE,0,0);break;
    case SavePortable:portableCopy();break;
    case OpenInTab:case OpenInWindow:
        if(!cfg.setOpenInTabs(id==OpenInTab))
            alert(tx(L"No se pudo guardar la preferencia de apertura.",L"Could not save the opening preference.",L"Manam kichanapaq akllanata waqaychayta atikunchu."));
        break;
    case WrapTables:case SlideTables:{
        bool slide=id==SlideTables;
        if(cfg.slideTables==slide)break;
        remember();
        if(sidePane.open()){rememberOther();sidePane.stale=true;sidePane.row={-1,-1};}
        cfg.slideTables=slide;
        if(!cfg.file.empty()){
            CreateDirectoryW(files::dir(cfg.file).c_str(),nullptr);
            if(!WritePrivateProfileStringW(L"Qillqay",L"SlideTables",slide?L"1":L"0",cfg.file.c_str()))
                alert(tx(L"No se pudo guardar la preferencia de tablas.",L"Could not save the table preference.",L"Manam llikachasqapa akllanata waqaychayta atikunchu."));
        }
        render(false);break;
    }
    case CompressOff:case CompressBalanced:case CompressCompact:
        if(!cfg.setCompression(Compression(id-CompressOff)))
            alert(tx(L"No se pudo guardar la preferencia de compresión.",L"Could not save the compression preference.",L"Manam huch’uyyachiy akllanata waqaychayta atikunchu."));
        break;
    case PasteEmbedded:case PasteFolder:
        if(!cfg.setEmbedOnPaste(id==PasteEmbedded))
            alert(tx(L"No se pudo guardar la preferencia de pegado.",L"Could not save the paste preference.",L"Manam k’askachiy akllanata waqaychayta atikunchu."));
        break;
    case NormalizeSpacing:spacing::normalize();break;
    case ShowMarks:
        if(d.mode==Visual){
            showMarks=!showMarks;InvalidateRect(surface(),nullptr,FALSE);
            if(sidePane.open() && sidePane.mode==Visual)InvalidateRect(sidePane.window(),nullptr,FALSE);
        }
        break;
    case Footnote:if(!composing && editable(surface()))footnotes::insert();break;
    case Concentrate:if(!composing){focusMode=!focusMode;layout();}break;
    case ExportHtml:if(!composing)htmlExport::save();break;
    case Print:exportPdf();break;
    case CheckUpdates:updates::begin(true);break;
    case AutoUpdates:updates::toggle();break;
    case AutoSave:cfg.autosave=!cfg.autosave;cfg.write();if(cfg.autosave)arm(saveTimer,550);invalidate();break;
    case RegisterMD:registerMD();break;
    case Undo:case Redo:
        remember();pending=0;
        if(d.history.step(d.raw,d.sel,id==Redo)){
            const auto& step=(id==Redo?d.history.undo:d.history.redo).back();
            mirrorEdit({step.pos,step.pos+length(id==Redo?step.before:step.after)},length(id==Redo?step.after:step.before));
            changed(d);std::string bytes;
            if((!writer || writer->target!=&d) && files::encode(d.raw,bytes,d.format) &&
               bytes==d.disk && portable::referenced(d)==d.savedImages)d.dirty=false;
            render(true,true);
        }
        break;
    case SelectAll:
        if(visual() && tablas::selectCell(surface()))break;
        if(d.mode==Visual){
            d.sel={0,length(d.raw)};
            // With no markers to expose, keep the live control intact.
            // Select just the text, excluding RichEdit's implicit final CR.
            if(projection.spans.empty() && projection.text.size()==d.raw.size()){
                projection.live=Projection::activeLines(d.raw,d.sel);
                projection.focus=d.sel;selectRange(surface(),d.sel);
            }else render(true);
        }else selectRange(surface(),{0,-1});
        break;
    case Find:{
        auto r=selection(surface());
        if(!r.empty() && r.size()<200){
            auto s=(visual()?projection.text:d.raw).substr(r.a,r.size());
            if(s.find('\n')==wstring::npos)SetWindowTextW(findBox,s.c_str());
        }
        finding=true;layout();SetFocus(findBox);send(findBox,EM_SETSEL,0,-1);break;}
    case Next:case ReplaceOne:case ReplaceAll:findAction(id);break;
    case HideFind:finding=false;layout();break;
    case ZoomIn:case ZoomOut:case ResetZoom:zoomView(id);break;
    case ThemeGallery:case Theme:case EditTheme:case Font:
        remember();
        if(id==ThemeGallery){
            int next=themes::choose();
            if(next==cfg.current || !cfg.select(next))break;
        }
        else if(id==Theme)cfg.toggle();
        else if(id==EditTheme){if(!themes::edit())break;}
        else if(id==Font){chooseFont();cfg.rememberFont();}
        // Change chrome, scrollbars and document together. SetWindowTheme
        // otherwise repaints individual children with their previous content.
        {FrameUpdate frame;appearance();if(sidePane.open()){rememberOther();sidePane.row={-1,-1};sidePane.stale=true;}render(false);}
        cfg.write();break;
    case Spanish:case English:case NoSpell:case Chanka:case Collao:case Unified:
        spelling::start(id);break;
    case About:
        MessageBoxW(win,(wstring(L"Qillqay ")+updates::current+L" · Windows x64\n\n"+tx(L"Editor Markdown local. Pulsa F1 para abrir la guía.\nVersión experimental.",L"Local Markdown editor. Press F1 for help.\nExperimental release.",L"Markdown qillqana. Yanapaypaq F1 ñit’iy.\nMallinapaqraqmi.")).c_str(),L"Qillqay",MB_OK);break;
    }
}
HFONT font(int size,LPCWSTR name,int weight=400,bool italic=false){
    return CreateFontW(-px(size),0,0,0,weight,italic,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,name);
}
void fonts(bool create){
    for(auto f:{regular,smallFont,heavy,slant})if(f)DeleteObject(f);
    if(!create)return;
    regular=font(14,L"Segoe UI");smallFont=font(12,L"Segoe UI");
    heavy=font(15,L"Segoe UI",650);slant=font(16,L"Georgia",500,true);
    for(auto w:{findBox,replaceBox})send(w,WM_SETFONT,reinterpret_cast<WPARAM>(regular),TRUE);
}
int searchWidth(int w){return clamp((w-px(332))/2,px(70),px(256));}
// Moving sibling controls and resizing RichEdit can re-enter WM_PAINT
// synchronously on Windows Server. Never compose tables against an old
// formatting rectangle. The outermost pass invalidates both visible panes.
static unsigned placingPanes=0;
void layout(){
    if(active<0)return;
    ++placingPanes;
    RECT c{};GetClientRect(win,&c);int w=c.right,h=c.bottom;
    int top=focusMode?0:px(90);
    int box=searchWidth(w);
    MoveWindow(findBox,px(22),top+px(13),box,px(22),TRUE);
    MoveWindow(replaceBox,px(39)+box,top+px(13),box,px(22),TRUE);
    ShowWindow(findBox,finding?SW_SHOWNA:SW_HIDE);
    if(finding)syncReplaceBox();else ShowWindow(replaceBox,SW_HIDE);
    if(finding)top+=px(46);
    areaY=top;areaH=max(1,h-top-(focusMode?0:px(30)));
    bool split=sidePane.open();
    auto place=[&](HWND v,int x,int width,bool show){
        if(!show){ShowWindow(v,SW_HIDE);return;}
        int bodyHeight=sourceTail::panels[v==preview?1:0].place(x,top,width,areaH);
        // Set the final text rectangle before the child can repaint.
        SetWindowPos(v,nullptr,x,top,width,bodyHeight,SWP_NOZORDER|SWP_NOACTIVATE|SWP_NOCOPYBITS|SWP_NOREDRAW);
        int edge=split?px(24):max(px(32),(width-px(774))/2);
        int pad=split?px(21):px(34);
        RECT r{edge,pad,max(edge+px(30),width-edge-px(12)),max(pad+px(30),bodyHeight)};
        ptr(v,EM_SETRECTNP,0,&r);
        ShowWindow(v,SW_SHOWNA);
    };
    place(editor,0,split?w/2:w,split || doc().mode!=Reader);
    place(preview,split?w/2+1:0,split?w-w/2-1:w,split || doc().mode==Reader);
    if(--placingPanes)return;
    for(HWND v:{editor,preview})if(split || v==surface())
        RedrawWindow(v,nullptr,nullptr,RDW_INVALIDATE|RDW_FRAME|RDW_ERASE);
    invalidate();
}
void rect(HDC dc,RECT r,COLORREF color,int radius=0){
    if(!RectVisible(dc,&r))return;
    auto brush=CreateSolidBrush(color);
    if(!radius)FillRect(dc,&r,brush);
    else{
        auto pen=SelectObject(dc,GetStockObject(NULL_PEN));auto old=SelectObject(dc,brush);
        RoundRect(dc,r.left,r.top,r.right,r.bottom,px(radius),px(radius));
        SelectObject(dc,old);SelectObject(dc,pen);
    }
    DeleteObject(brush);
}
void label(HDC dc,RECT r,const wstring& s,HFONT f,COLORREF col,UINT align=DT_CENTER){
    if(!RectVisible(dc,&r))return;
    SetTextColor(dc,col);auto old=SelectObject(dc,f);
    DrawTextW(dc,s.c_str(),length(s),&r,align|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX|DT_END_ELLIPSIS);SelectObject(dc,old);
}
#include "vista_tablas.hpp"
#include "pdf.hpp"
// Timer IDs are shared by the main window.
LPCWSTR pdfProgress(){
    return tx(L"Exportando PDF…",L"Exporting PDF…",L"PDF lluqsichichkan…");
}
void pollPdf(){
    DWORD result;
    if(!pdf::done(result))return;
    KillTimer(win,pdfTimer);
    if(result==pdf::Success)statusText=tx(L"PDF exportado",L"PDF exported",L"PDF lluqsichisqa");
    else{
        statusText=tx(L"Error al exportar PDF",L"PDF export failed",L"PDF pantasqa");
        if(result==pdf::NoPrinter)alert(tx(L"Activa Microsoft Print to PDF de Windows.",L"Enable Microsoft Print to PDF in Windows.",L"Windows nisqapi Microsoft Print to PDF nisqata hap’ichiy."));
        else if(result==pdf::LinkError)alert(tx(L"No se pudieron incluir los vínculos. Puedes exportar con «Conservar hipervínculos» desactivado.",L"Could not add links. Try exporting with Keep hyperlinks unchecked.",L"Manam t’inkinakunata yapayta atikunchu. «T’inkinakunata waqaychay» nisqata ama akllaychu, yapamanta lluqsichiy."));
        else if(result==pdf::Conflict)alert(tx(L"El destino cambió durante la exportación. Elige otro archivo.",L"The destination changed during export. Choose a different file.",L"PDF tikrasqa. Huk qillqata akllay."));
        else alert(tx(L"No se pudo crear el PDF. Comprueba el destino y vuelve a intentarlo.",L"Could not create PDF. Check the destination and retry.",L"Manam PDFta rurayta atikunchu. Ñanninta qhawaspa yapamanta ruray."));
    }
    invalidate();
}
void exportPdf(const wstring& output,bool themed,bool keepLinks,bool numbers,const wstring* scriptCopy){
    if(pdf::thread){MessageBeep(MB_ICONINFORMATION);return;}
    auto& d=doc();
    if(d.raw.size()>visualLimit){alert(tx(L"La exportación con formato requiere un documento de hasta 1.048.576 caracteres.",L"Formatted export is limited to 1,048,576 UTF-16 units.",L"PDF lluqsichinapaq 1 048 576 UTF-16 sananpakama."));return;}
    if(exportBody(scriptCopy?*scriptCopy:d.raw).empty())return;
    wstring title=d.title();auto dot=title.rfind('.');if(dot!=wstring::npos)title.resize(dot);
    auto job=std::make_unique<pdf::Job>();
    job->scriptWords=cfg.scriptWords;
    job->colors=pal;job->themed=themed;job->keepLinks=keepLinks;job->numbers=numbers;
    if(scriptCopy)title+=tx(L" - Escenas",L" - Scenes",L" - Escenakuna");
    job->title=title;
    job->copy.raw=scriptCopy?*scriptCopy:d.raw;job->copy.path=d.path;job->copy.pictures=d.pictures;
    job->face=cfg.face;job->size=cfg.fontSize;
    if(scriptMark(job->copy.raw).present){
        job->face=L"Courier New";job->size=12;
        job->numbers=true;
    }
    if(output.empty()){
        job->layout=pdf::Layout::load(cfg.file);
        if(!pdf::options(*job))return;
    }
    auto path=output.empty()?pdf::destination(title):output;if(path.empty())return;
    if(openIndex(path)>=0 || path.size()<5 || _wcsicmp(path.c_str()+path.size()-4,L".pdf")){alert(tx(L"Elige una ruta PDF distinta del documento abierto.",L"Choose a separate PDF file.",L"Huk PDF qillqata akllay."));return;}
    job->path=path;
    if(!SetTimer(win,pdfTimer,65,nullptr) || !pdf::start(std::move(job))){
        KillTimer(win,pdfTimer);
        alert(tx(L"No se pudo iniciar la exportación.",L"Could not start export.",L"Manam PDFta qallariyta atikunchu."));return;
    }
    statusText.clear();invalidateFooter();
}


#include "cuadricula.hpp"
#include "galeria.hpp"
#include "personalizar.hpp"
#include "guia.hpp"
#include "guion_ui.hpp"
void drawChrome(HDC dc,int w,int h,bool top){
    SetBkMode(dc,TRANSPARENT);
    if(top)hits.clear();
    using symbols::Icon;
    auto buttonFace=[&](int x,int y,int width,int height,int id,LPCWSTR hint,bool on){
        RECT r{x,y,x+width,y+height};
        if(id==hover || on)rect(dc,r,on?pal.soft:pal.hover,9);
        hits.push_back({r,id,hint});
        return r;
    };
    auto btn=[&](int x,int y,int width,int height,int id,const wstring& text,LPCWSTR hint,HFONT f,bool on=false){
        label(dc,buttonFace(x,y,width,height,id,hint,on),text,f,on?pal.accent:pal.fg);
    };
    auto iconButton=[&](int x,int y,int width,int height,int id,Icon icon,LPCWSTR hint,bool on=false){
        RECT r=buttonFace(x,y,width,height,id,hint,on);
        auto bg=on?pal.soft:id==hover?pal.hover:y<px(42)?pal.chrome:pal.bg;
        symbols::draw(dc,r,icon,px(16),on?pal.accent:pal.fg,bg);
    };
    auto line=[&](int y){rect(dc,{0,y,w,y+1},pal.border);};
    if(top && !focusMode){
        rect(dc,{0,0,w,px(42)},pal.chrome);line(px(42)-1);
        iconButton(px(7),px(5),px(34),px(32),Menu,Icon::Menu,tx(L"Menú de Qillqay",L"Qillqay menu",L"Qillqaypa akllanakunan"));
        auto tabStrip=[&](bool right,int left,int end){
            bool split=sidePane.open();
            auto& group=groups[right];
            int count=split?int(group.tabs.size()):int(docs.size());
            int selected=split?group.find(visibleDoc(right)):active;
            if(selected<0 || count==0)return;
            int& first=split?group.first:firstTab;
            // Keep the tab picker next to + only when some files are out
            // of sight (overflow or a document exclusive to the other side).
            int available=end-left-px(40);
            bool more=count<int(docs.size()) || (count>1 && count*px(116)>available);
            int room=max(px(58),available-(more?px(30):0));
            int visible=min(count,max(1,room/px(116)));
            int width=min(px(206),room/visible);
            first=clamp(first,max(0,selected-visible+1),min(selected,count-visible));
            int x=left;
            for(int j=first;j<first+visible;++j){
                int i=split?group.tabs[j].index:j;
                int id=(right?RightTab:TabStart)+i;
                RECT r{x,0,x+width,px(42)};
                bool chosen=j==selected;
                bool focused=chosen && right==sidePane.right;
                if(chosen){
                    rect(dc,r,pal.bg);
                    if(focused)rect(dc,{x+px(9),px(40),x+width-px(9),px(42)},pal.accent);
                }else if(hover==id)rect(dc,r,pal.hover);
                auto& d=*docs[i];
                auto name=d.title();
                int start=x+px(12);
                if(d.dirty){
                    label(dc,{x+px(6),0,x+px(22),px(42)},L"●",smallFont,pal.accent);
                    start=x+px(25);
                }
                if(width<px(127) && d.path.empty() && !d.guide)name=L"#"+to_wstring(d.draft);
                label(dc,{start,0,x+width-px(31),px(42)},name,regular,chosen?pal.fg:pal.muted,DT_LEFT);
                hits.push_back({r,id,d.path.empty()?d.title():d.path});
                btn(x+width-px(30),px(10),px(23),px(23),(right?RightX:TabX)+i,L"×",tx(L"Cerrar pestaña",L"Close tab",L"Raphita wichq’ay"),regular);
                x+=width;
            }
            auto hint=split?tx(L"Nueva pestaña aquí",L"New tab here",L"Kaypi musuq raphi"):tx(L"Nuevo · Ctrl+N",L"New · Ctrl+N",L"Musuq · Ctrl+N");
            iconButton(x+px(5),px(6),px(31),px(30),split?PaneNew+int(right):New,Icon::Plus,hint);
            if(more)iconButton(x+px(37),px(6),px(28),px(30),PanePick+int(right),Icon::Down,
                tx(L"Ver todas las pestañas",L"Show all tabs",L"Llapa raphikunata rikuchiy"));
        };
        if(sidePane.open()){
            tabStrip(false,px(49),w/2-px(4));
            rect(dc,{w/2,0,w/2+1,px(42)},pal.border);
            tabStrip(true,w/2+px(7),w-px(158));
        }else tabStrip(false,px(49),w-px(158));
        rect(dc,{w-px(158),px(11),w-px(158)+1,px(31)},pal.border);
        iconButton(w-px(155),px(5),px(34),px(32),Find,Icon::Search,doc().mode==Reader?tx(L"Buscar · Ctrl+F",L"Find · Ctrl+F",L"Maskhay · Ctrl+F"):tx(L"Buscar y reemplazar · Ctrl+F",L"Find and replace · Ctrl+F",L"Maskhay, tikray · Ctrl+F"));
        iconButton(w-px(118),px(5),px(34),px(32),ThemeGallery,Icon::Palette,tx(L"Temas · Ctrl+Mayús+T",L"Themes · Ctrl+Shift+T",L"Rikch’aykuna · Ctrl+Shift+T"));
        iconButton(w-px(81),px(5),px(34),px(32),Theme,cfg.dark()?Icon::Sun:Icon::Moon,tx(L"Alternar claro y oscuro",L"Toggle light and dark",L"K’anchaymanta tutaman, tutamanta k’anchayman tikray"));
        iconButton(w-px(44),px(5),px(34),px(32),Concentrate,Icon::Expand,tx(L"Concentración · F11",L"Focus mode · F11",L"Yuyay huñuy · F11"));
        line(px(90)-1);
        const bool split=sidePane.open();
        const bool compact=split && w<px(1010);
        const int groupWidth=px(compact?114:230);
        const int rightEnd=w-px(split?188:114);
        const int leftEnd=split?w/2-px(12):rightEnd;
        int limit=leftEnd-groupWidth-px(9);
        if(!doc().guide){
            bool on=scriptMark(doc().raw).present;
            bool shortName=limit<px(550);
            int width=px(shortName?70:112),arrow=on?px(30):0;
            int start=limit-width-arrow;
            auto name=tx(L"Modo guion",L"Script mode",L"Guion qillqay");
            btn(start,px(50),width,px(31),ScriptToggle,shortName?tx(L"Guion",L"Script",L"Guion"):name,
                on?tx(L"Desactivar modo guion · Alt+G",L"Turn off script mode · Alt+G",L"Guionmanta lluqsiy · Alt+G"):
                   tx(L"Modo guion · Alt+G",L"Script mode · Alt+G",L"Guion qillqay · Alt+G"),regular,on);
            if(on)btn(start+width,px(50),arrow,px(31),ScriptTools,L"▾",tx(L"Herramientas de guion",L"Script tools",L"Guion yanapakuna"),regular,true);
            limit=start-px(6);
        }
        int x=px(12);
        auto tool=[&](int id,Icon icon,LPCWSTR help){
            iconButton(x,px(50),px(33),px(31),id,icon,help,pending==id);x+=px(35);
        };
        auto textTool=[&](int id,LPCWSTR text,LPCWSTR help,HFONT f,int width=33){
            btn(x,px(50),px(width),px(31),id,text,help,f,pending==id);x+=px(width+2);
        };
        auto sep=[&](){x+=px(7);rect(dc,{x,px(56),x+1,px(75)},pal.border);x+=px(9);};
        if(x+px(35)<=limit)tool(Open,Icon::Open,tx(L"Abrir · Ctrl+O",L"Open · Ctrl+O",L"Kichay · Ctrl+O"));
        if(x+px(35)<=limit)tool(Save,Icon::Save,tx(L"Guardar · Ctrl+S",L"Save · Ctrl+S",L"Waqaychay · Ctrl+S"));
        if(doc().mode!=Reader && x+px(72)<=limit){
            sep();
            if(limit>=px(316)){
                tool(Undo,Icon::Undo,tx(L"Deshacer · Ctrl+Z",L"Undo · Ctrl+Z",L"Kutichiy · Ctrl+Z"));
                tool(Redo,Icon::Redo,tx(L"Rehacer · Ctrl+Y",L"Redo · Ctrl+Y",L"Rurapay · Ctrl+Y"));sep();
            }
            textTool(FormatMenu,L"Aa  ▾",tx(L"Formato e inserción",L"Format and insert",L"Sumaqchay, yapay"),regular,53);
            if(x+px(72)<=limit){
                textTool(Strong,L"B",tx(L"Negrita · Ctrl+B",L"Bold · Ctrl+B",L"Rakhu · Ctrl+B"),heavy);
                textTool(Emphasis,L"I",tx(L"Cursiva · Ctrl+I",L"Italic · Ctrl+I",L"Kinrasqa · Ctrl+I"),slant);
            }
            if(x+px(72)<=limit){
                tool(Unordered,Icon::Bullets,tx(L"Viñetas",L"Bullets",L"Ch’ikukuna"));
                tool(Todo,Icon::Todo,tx(L"Casilla de verificación",L"Checkbox",L"Ch’ikuy"));
            }
            if(x+px(37)<=limit)tool(Hyperlink,Icon::Link,tx(L"Enlace · Ctrl+K",L"Link · Ctrl+K",L"T’inkina · Ctrl+K"));
            if(x+px(37)<=limit)tool(Picture,Icon::Image,tx(L"Imagen local",L"Local image",L"Kaypi siq’i"));
            if(x+px(37)<=limit)tool(Grid,Icon::Grid,tx(L"Insertar o editar tabla · Ctrl+T",L"Insert or edit table · Ctrl+T",L"Llikachasqata yapay utaq tikray · Ctrl+T"));
        }
        // Outline actions separately from the mutually exclusive view buttons.
        auto outline=[&](int left,int right,int id){
            RECT r{left,px(49),right,px(82)};
            rect(dc,r,pal.border,10);
            RECT inside=r;InflateRect(&inside,-1,-1);
            rect(dc,inside,id==hover?pal.soft:pal.bg,9);
            return r;
        };
        auto views=[&](int side,int end,Mode kind){
            int left=end-groupWidth;
            if(compact){
                int id=ViewMenu+side;
                auto r=outline(left,end,id);
                label(dc,{left+px(4),r.top,end-px(22),r.bottom},viewLabel(kind),regular,pal.accent);
                label(dc,{end-px(25),r.top,end-px(4),r.bottom},L"▾",regular,pal.muted);
                hits.push_back({r,id,tx(L"Cambiar vista",L"Change view",L"Qhawayta tikray")});
                return;
            }
            outline(left,end,-2);
            int start=left;
            // Give Ñawinchay room within the same three-button group.
            const int visualEnd=left+px(uiLanguage==2?58:64);
            const int sourceEnd=left+px(uiLanguage==2?144:156);
            for(auto v:{Visual,Source,Reader}){
                int stop=v==Reader?end:v==Visual?visualEnd:sourceEnd;
                int id=split?PaneView+4*side+v:ModeStart+v;
                RECT r{start,px(49),stop,px(82)};
                bool activeView=v==kind;
                if((v==Source && kind==Reader) || (v==Reader && kind==Visual))
                    rect(dc,{start,px(58),start+1,px(73)},pal.border);
                if(activeView || hover==id){
                    RECT face=r;InflateRect(&face,-px(2),-px(2));
                    rect(dc,face,activeView?pal.soft:pal.hover,8);
                }
                label(dc,r,viewLabel(v),regular,activeView?pal.accent:pal.fg);
                hits.push_back({r,id,viewHint(v)});
                start=stop;
            }
        };
        views(0,leftEnd,sidePane.right?sidePane.mode:doc().mode);
        if(split){
            rect(dc,{w/2,px(42),w/2+1,px(90)},pal.border);
            views(1,rightEnd,sidePane.right?doc().mode:sidePane.mode);
        }
        auto layoutButton=[&](int id,int left,int right){
            auto r=outline(left,right,id);
            bool change=id==PaneNext;
            auto color=id==hover?pal.accent:pal.fg;
            // A single hit rectangle includes the drawn symbol and its label.
            if(RectVisible(dc,&r)){
                auto pen=CreatePen(PS_SOLID,max(1,px(1)),color);
                auto oldPen=SelectObject(dc,pen);
                int cx=left+px(19),cy=px(65);
                auto stroke=[&](int x1,int y1,int x2,int y2){
                    MoveToEx(dc,cx+px(x1),cy+px(y1),nullptr);
                    LineTo(dc,cx+px(x2),cy+px(y2));
                };
                if(change){
                    stroke(-9,0,10,0);
                    for(int dir:{-1,1}){
                        stroke(dir*9,0,dir*4,-5);
                        stroke(dir*9,0,dir*4,5);
                    }
                }else{
                    auto oldBrush=SelectObject(dc,GetStockObject(NULL_BRUSH));
                    if(split){
                        // Two overlapping windows, with the rear outline clipped.
                        stroke(-8,3,-8,-7);stroke(-8,-7,4,-7);stroke(4,-7,4,-5);
                        stroke(-8,3,-6,3);
                        RoundRect(dc,cx-px(4),cy-px(3),cx+px(9),cy+px(8),px(3),px(3));
                    }else{
                        RoundRect(dc,cx-px(8),cy-px(7),cx+px(9),cy+px(8),px(4),px(4));
                        stroke(0,-7,0,7);
                    }
                    SelectObject(dc,oldBrush);
                }
                SelectObject(dc,oldPen);DeleteObject(pen);
            }
            label(dc,{left+px(30),r.top,right-px(5),r.bottom},change?L"F6":viewLabel(Split),regular,color);
            hits.push_back({r,id,change?tx(L"Cambiar de panel · F6",L"Switch panes · F6",L"T’aqata tikray · F6"):viewHint(Split)});
        };
        if(split)layoutButton(PaneNext,w-px(174),w-px(108));
        layoutButton(ModeStart+Split,w-px(100),w-px(12));
    }
    // Keep all hit rectangles together on a header layout. Repainting
    // the status bar alone (e.g. word count) must not append duplicates.
    int zoomLeft=w-px(120);
    if(!focusMode){
        auto zoomButton=[&](int id,int start,int end,Icon icon,LPCWSTR hint){
            RECT box{zoomLeft+px(start),h-px(27),zoomLeft+px(end),h-px(3)};
            if(top){hits.push_back({box,id,hint});return;}
            bool hot=hover==id;
            if(hot)rect(dc,box,pal.hover,7);
            auto ink=hot?pal.accent:pal.muted;
            if(id==ResetZoom)label(dc,box,to_wstring(zoomPercent)+L"%",smallFont,ink);
            else symbols::draw(dc,box,icon,px(16),ink,hot?pal.hover:pal.bg);
        };
        zoomButton(ZoomOut,0,29,Icon::ZoomOut,tx(L"Reducir · Ctrl+-",L"Zoom out · Ctrl+-",L"Huch’uyyachiy · Ctrl+-"));
        zoomButton(ResetZoom,29,79,Icon::Count,tx(L"Restablecer al 100 %",L"Reset to 100%",L"100 % kaqman kutichiy"));
        zoomButton(ZoomIn,79,108,Icon::ZoomIn,tx(L"Aumentar · Ctrl++",L"Zoom in · Ctrl++",L"Hatunyachiy · Ctrl++"));
    }
    if(!top && !focusMode){
        int splitAt=min(w/2,zoomLeft-px(278));
        wstring summary=to_wstring(doc().words)+(doc().words==1?tx(L" palabra",L" word",L" simi"):tx(L" palabras",L" words",L" simi"))+L"     ·     "+to_wstring(doc().raw.size())+(doc().raw.size()==1?tx(L" carácter",L" character",L" sananpa"):tx(L" caracteres",L" characters",L" sananpa"));
        label(dc,{px(18),h-px(30),splitAt,h},summary,smallFont,pal.muted,DT_LEFT);
        auto state=doc().blocked?tx(L"Guardado bloqueado",L"Save blocked",L"Waqaychay hark’asqa"):!statusText.empty()?statusText:doc().dirty?tx(L"Sin guardar",L"Unsaved",L"Mana waqaychasqa"):doc().path.empty()?L"":tx(L"Guardado",L"Saved",L"Waqaychasqa");
        wstring right=pdf::thread?pdfProgress():state;
        if(!right.empty())right+=L"     ·     ";
        if(updates::running && updates::manual)right+=tx(L"Buscando actualizaciones… · ",L"Checking for updates… · ",L"Maskhachkan… · ");
        if(spelling::pendingJob)right+=tx(L"Instalando diccionario…     ·     ",L"Installing dictionary…     ·     ",L"Churachkan…     ·     ");
        else if(!spellLang.empty())right+=spellLang+L"     ·     ";
        right+=L"UTF-8     ·     "+to_wstring(cfg.fontSize)+L" pt";
        label(dc,{splitAt,h-px(30),zoomLeft-px(8),h},right,smallFont,doc().blocked?pal.accent:pal.muted,DT_RIGHT);
    }
    if(top && finding){
        int y=focusMode?0:px(90);
        int box=searchWidth(w);
        bool replace=doc().mode!=Reader;
        rect(dc,{px(14),y+px(7),box+px(29),y+px(39)},pal.code,8);
        if(replace)rect(dc,{box+px(31),y+px(7),2*box+px(46),y+px(39)},pal.code,8);
        int x=replace?2*box+px(52):box+px(35);y+=px(7);
        btn(x,y,px(78),px(31),Next,tx(L"Siguiente",L"Next",L"Qatiq"),L"Enter",regular,true);
        if(replace){
            btn(x+px(80),y,px(91),px(31),ReplaceOne,tx(L"Reemplazar",L"Replace",L"Tikray"),tx(L"Reemplazar selección",L"Replace selection",L"Akllasqata tikray"),regular);
            btn(x+px(172),y,px(59),px(31),ReplaceAll,tx(L"Todo",L"All",L"Llapa"),tx(L"Reemplazar todo",L"Replace all",L"Llapanta tikray"),regular);
        }
        btn(w-px(42),y,px(30),px(31),HideFind,L"×",tx(L"Cerrar · Esc",L"Close · Esc",L"Wichq’ay · Esc"),heavy);line(y+px(38));
    }
}
// RichEdit paints its own document. Only buffer invalid pixels in the
// surrounding strips, even if both strips are invalidated simultaneously.
int hitAt(POINT p);
#include "pestanas.hpp"
#include "apertura.hpp"
#include "instalacion.hpp"
void paint(){
    RECT dirty{};GetUpdateRect(win,&dirty,FALSE);
    PAINTSTRUCT ps{};auto dst=BeginPaint(win,&ps);
    RECT client{};GetClientRect(win,&client);int w=client.right,h=client.bottom;
    if(!w || !h || active<0){EndPaint(win,&ps);return;}
    auto band=[&](RECT bounds,bool top){
        RECT r{};
        // Hit testing also needs the logical button layout when the window
        // is occluded. BeginPaint can return an empty device clip in that case.
        if(!IntersectRect(&r,&bounds,&dirty))return;
        int width=r.right-r.left,height=r.bottom-r.top;
        auto dc=CreateCompatibleDC(dst);
        auto bmp=CreateCompatibleBitmap(dst,width,height);
        if(!dc || !bmp){
            if(dc)DeleteDC(dc);if(bmp)DeleteObject(bmp);
            int state=SaveDC(dst);IntersectClipRect(dst,r.left,r.top,r.right,r.bottom);
            rect(dst,r,pal.bg);drawChrome(dst,w,h,top);RestoreDC(dst,state);return;
        }
        auto saved=SelectObject(dc,bmp);
        SetViewportOrgEx(dc,-r.left,-r.top,nullptr);
        rect(dc,r,pal.bg);drawChrome(dc,w,h,top);
        if(top)tabmove::paintMarker(dc);
        BitBlt(dst,r.left,r.top,width,height,dc,r.left,r.top,SRCCOPY);
        SelectObject(dc,saved);DeleteObject(bmp);DeleteDC(dc);
    };
    if(!areaY)hits.clear();
    if(hits.empty() && areaY>0)dirty=client;
    band({0,0,w,areaY},true);band({0,areaY+areaH,w,h},false);
    if(sidePane.open())rect(dst,{w/2,areaY,w/2+1,areaY+areaH},pal.border);
    EndPaint(win,&ps);
}

int hitAt(POINT p){
    for(auto i=hits.rbegin();i!=hits.rend();++i)if(PtInRect(&i->r,p))return i->id;
    return -1;
}
void splitTab(int i,bool right){
    if(composing || busy || i<0 || i>=int(docs.size()))return;
    if(!sidePane.open()){
        if(i!=active)switchTab(i);
        togglePanes();
    }else if(groups[right].find(i)>=0){
        activatePane(!right);
        switchTab(i);
    }
}
void tabMenu(POINT p){
    int id=hitAt(p);
    if(composing || busy || id<TabStart || id>=plugins::first)return;
    bool right=id>=RightTab;
    int index=id%1000;
    HMENU m=menu();
    item(m,1,sidePane.open()?tx(L"Mostrar en el otro panel",L"Show in other pane",L"Huk t’aqapi rikuchiy")
                             :tx(L"Dividir pestaña",L"Split tab",L"Raphita iskayman rakiy"));
    item(m,3,tx(L"Mover a una ventana nueva",L"Move to a new window",L"Musuq t’uquman kuyuchiy"));
    item(m,2,tx(L"Cerrar pestaña",L"Close tab",L"Raphita wichq’ay"));
    ClientToScreen(win,&p);
    int choice=TrackPopupMenu(m,TPM_RETURNCMD|TPM_RIGHTBUTTON,p.x,p.y,0,win,nullptr);
    DestroyMenu(m);
    if(choice==3){p.x+=px(45);p.y+=px(75);tabmove::transfer(index,right,nullptr,p);}
    if(choice==1)splitTab(index,right);
    if(choice==2)closeTab(index,right);
}
#include "tamano.hpp"
bool shortcut(WPARAM k,bool ctrl,bool shift,bool alt){
    if(pictures::selected.pane && pictures::clear() && k==VK_ESCAPE)return true;
    bool field=GetFocus()==findBox || GetFocus()==replaceBox;
    if(alt){
        if(!ctrl && !shift && !field && !busy && !composing && active>=0 && !doc().guide){
            if(k=='G'){action(ScriptToggle);return true;}
            if(((k>='0' && k<='6') || k=='9') && scriptMark(doc().raw).present){
                constexpr int ids[]={14,4,5,6,7,9,10};
                script::tools(k=='9'?3:ids[k-'0']);return true;
            }
        }
        if(!ctrl || shift || field || k!='U' || GetKeyState(VK_RMENU)<0)return false;
        action(Cross);return true;
    }
    if(!field && active>=0 && GetFocus()==surface() && !busy && !composing &&
       ((ctrl && !shift && (k=='C' || k=='X' || k==VK_INSERT)) || (!ctrl && shift && k==VK_DELETE)) &&
       tablas::copyCell(surface(),k=='X' || k==VK_DELETE))return true;
    if(!field && ((ctrl && !shift && k=='V') || (!ctrl && shift && k==VK_INSERT))){
        if(editable(surface()))send(surface(),WM_PASTE);
        return true;
    }
    if(!field && !ctrl && !shift && k==VK_TAB && active>=0 && GetFocus()==surface() && doc().mode==Visual &&
       !composing && scriptMark(doc().raw).present && script::complete())return true;
    if(k==VK_F1){action(ctrl?QuickGuide:Guide);return true;}
    if(!field && ctrl && shift && (k=='8' || k=='N')){
        if(active>=0 && doc().mode==Visual)action(k=='8'?ShowMarks:NormalizeSpacing);
        return true;
    }
    if(!field && ctrl && shift && k=='F'){action(Footnote);return true;}
    if(!field && ctrl && shift && k=='V'){
        if(editable(surface()) && IsClipboardFormatAvailable(CF_UNICODETEXT))send(surface(),EM_PASTESPECIAL,CF_UNICODETEXT);
        return true;
    }
    if(k==VK_F6 && sidePane.open()){action(PaneNext);return true;}
    if(k==VK_F11){action(Concentrate);return true;}
    if(k==VK_ESCAPE){
        if(finding)action(HideFind);
        else if(focusMode)action(Concentrate);
        else {pending=0;invalidate();}
        return true;
    }
    if(k==VK_F3){action(finding?Next:Find);return true;}
    if(field && k==VK_RETURN){action(GetFocus()==replaceBox?ReplaceOne:Next);return true;}
    if(field && !ctrl && k==VK_TAB){
        SetFocus(doc().mode==Reader?surface():GetFocus()==replaceBox?findBox:replaceBox);
        return true;
    }
    if(!ctrl)return false;
    if(k==VK_TAB){cycleTab(shift);return true;}
    if(field && (k=='A'||k=='Z'||k=='Y'||k=='C'||k=='X'||k=='V')){
        if(k=='A'){send(GetFocus(),EM_SETSEL,0,-1);return true;}return false;
    }
    if(shift && k>='1' && k<='4'){action(ModeStart+int(k-'1'));return true;}
    if(k>='1' && k<='3'){action(H1+int(k-'1'));return true;}
    int id=-1;
    switch(k){
    case 'N':id=New;break;case 'O':id=Open;break;case 'S':id=shift?SaveAs:Save;break;
    case 'W':id=Close;break;case 'Z':id=shift?Redo:Undo;break;case 'Y':id=Redo;break;
    case 'F':id=Find;break;
    case 'H':{
        if(field){id=Find;break;}
        if(shift){id=HighlightText;break;}
        remember();int a=lineStart(doc().raw,doc().sel.a);
        id=at(doc().raw,a,L"## ")?H3:at(doc().raw,a,L"### ")?Paragraph:H2;
        break;}
    case 'Q':id=Blockquote;break;case 'L':id=Unordered;break;
    case 'P':id=Print;break;case 'A':id=SelectAll;break;
    case 'T':id=shift?ThemeGallery:Grid;break;case 'B':id=Strong;break;case 'I':id=shift?Picture:Emphasis;break;case 'K':id=shift?Mono:Hyperlink;break;
    case '0':id=Paragraph;break;case VK_ADD:case VK_OEM_PLUS:id=ZoomIn;break;
    case VK_SUBTRACT:case VK_OEM_MINUS:id=ZoomOut;break;
    }
    if(id<0 || (field && id>=H1 && id<=Grid))return false;
    action(id);return true;
}
bool keyDown(WPARAM k){
    for(auto& panel:sourceTail::panels)if(panel.text && GetFocus()==panel.text){
        if(k==VK_ESCAPE){SetFocus(surface());return true;}
        if(k=='A' && GetKeyState(VK_CONTROL)<0){selectRange(panel.text,{0,-1});return true;}
        return false;
    }
    if(tabmove::handleKey(k))return true;
    return shortcut(k,GetKeyState(VK_CONTROL)<0,GetKeyState(VK_SHIFT)<0,GetKeyState(VK_MENU)<0);
}
// Windows may deliver the wheel to the focused control even with the
// pointer over its neighbor. Route it by screen position without moving focus.
bool paneWheel(WPARAM wp,LPARAM lp){
    if(busy || active<0 || pictures::drag.pane || (GET_KEYSTATE_WPARAM(wp)&MK_CONTROL))return false;
    POINT point{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
    HWND pane=sidePane.open()?editor:surface();
    RECT bounds{};GetWindowRect(pane,&bounds);
    if(!PtInRect(&bounds,point)){
        if(!sidePane.open())return false;
        pane=preview;GetWindowRect(pane,&bounds);
        if(!PtInRect(&bounds,point))return false;
    }
    // Both layouts respect the Windows wheel settings.
    int side=pane==preview;
    UINT lines=3;
    SystemParametersInfoW(SPI_GETWHEELSCROLLLINES,0,&lines,0);
    if(!lines){wheel::cancel();return true;}
    bool page=lines==WHEEL_PAGESCROLL;
    int delta=GET_WHEEL_DELTA_WPARAM(wp);
    if(!delta)return true;
    if(!page && wheel::scroll(pane,delta,lines))return true;
    // Native line/page stepping for reduced motion and page-at-a-time mode.
    wheel::cancel();
    auto& remainder=sidePane.wheel[side];
    if(remainder*delta<0)remainder=0;
    remainder+=delta*(page?1:int(min(lines,100u)));
    int amount=remainder/WHEEL_DELTA;
    remainder%=WHEEL_DELTA;
    if(page){
        for(int i=0;i<abs(amount);i++)
            send(pane,WM_VSCROLL,amount>0?SB_PAGEUP:SB_PAGEDOWN);
    }else if(amount && !wheel::endScroll(pane,amount>0?SB_LINEUP:SB_LINEDOWN,abs(amount)))
        send(pane,EM_LINESCROLL,0,-amount);
    // EM_LINESCROLL does not always send EN_VSCROLL. Drop old offsets
    // immediately and wait for a pause before checking the new viewport.
    if(amount && editable(pane) && checking())scheduleSpell(400);
    return true;
}
#include "enlaces.hpp"
#include "sugerencias.hpp"
#include "pegar_web.hpp"
#include "html.hpp"
namespace textMenu {
HMENU build(HWND w,const spelling::Correction& correction={}){
    HMENU m=menu();
    correction.append(m);
    const bool edit=editable(w);
    int total=0;
    const bool selected=!selection(w,&total).empty();
    if(edit){
        historyItems(m);divider(m);
        item(m,WM_CUT,tx(L"Cortar\tCtrl+X",L"Cut\tCtrl+X",L"Kuchuy\tCtrl+X"),false,selected);
    }
    item(m,WM_COPY,tx(L"Copiar\tCtrl+C",L"Copy\tCtrl+C",L"Kikinchay\tCtrl+C"),false,selected);
    if(edit)item(m,WM_PASTE,tx(L"Pegar\tCtrl+V",L"Paste\tCtrl+V",L"K’askachiy\tCtrl+V"),false,images::canPaste());
    divider(m);
    item(m,SelectAll,tx(L"Seleccionar todo\tCtrl+A",L"Select all\tCtrl+A",L"Llapanta akllay\tCtrl+A"),false,total>0);
    item(m,Find,tx(L"Buscar\tCtrl+F",L"Find\tCtrl+F",L"Maskhay\tCtrl+F"));
    return m;
}
void run(HWND w,int id){
    if(!id || busy || composing || active<0 || w!=surface())return;
    switch(id){
    case WM_COPY:send(w,WM_COPY);break;
    case WM_CUT:case WM_PASTE:if(editable(w))send(w,id);break;
    case Undo:case Redo:case SelectAll:case Find:action(id);break;
    }
}
void popup(HWND w,POINT point,const spelling::Correction& correction,bool table=false){
    doc().history.grouping=false;
    ClientToScreen(w,&point);
    auto m=build(w,correction);
    if(table){divider(m);item(m,Grid,tx(L"Editar tabla…",L"Edit table…",L"Llikachasqata tikray…"));}
    int id=TrackPopupMenu(m,TPM_RETURNCMD|TPM_RIGHTBUTTON,point.x,point.y,0,win,nullptr);
    DestroyMenu(m);
    if(table && id==Grid)tablas::show();
    else if(!correction.apply(id))run(w,id);
}
void show(HWND w,POINT point,bool keyboard){
    if(!ready || composing || w!=surface())return;
    SetFocus(w);
    auto selected=selection(w);
    int index=selected.a;
    if(keyboard){
        send(w,EM_POSFROMCHAR,reinterpret_cast<WPARAM>(&point),selected.a);
        RECT bounds{};GetClientRect(w,&bounds);
        point.x=clamp(point.x,0L,bounds.right);
        point.y=clamp(point.y+px(20),0L,bounds.bottom);
    }else{
        POINTL pos{point.x,point.y};
        index=int(ptr(w,EM_CHARFROMPOS,0,&pos));
    }
    // EM_CHARFROMPOS also returns the nearest text when the pointer is in
    // the empty margin. Only offer corrections close to an actual glyph.
    POINTL glyph{};
    if(!keyboard && index>=0)send(w,EM_POSFROMCHAR,WPARAM(&glyph),index);
    int em=MulDiv(viewPoints(),dpi,72);
    bool onText=keyboard || (abs(point.x-glyph.x)<=em && point.y>=glyph.y && point.y-glyph.y<3*em);
    auto correction=onText?spelling::atWord(w,index):spelling::Correction{};
    if(!keyboard){
        if(index>=0 && (selected.empty() || index<selected.a || index>selected.b)){
            selectRange(w,{index,index});syncLive();
        }
    }
    popup(w,point,correction);
}
}
// Draw rules in the existing paragraph, keeping all three characters
// available to the native caret, undo, copy and the source view.
void drawDividers(HWND w,HDC target){
    if(busy || !ready || active<0)return;
    bool other=sidePane.open() && w==sidePane.window();
    if(other?(sidePane.stale || sidePane.mode==Source):(w!=surface() || !visual()))return;
    const auto& view=other?sidePane.view:projection;
    if(!view.dividerCount)return;
    RECT area=tablas::areaFor(w);
    auto line=send(w,EM_GETFIRSTVISIBLELINE);
    int start=line>1?int(send(w,EM_LINEINDEX,line-1)):0;
    POINTL corner{area.right-1,area.bottom-1};
    int end=int(ptr(w,EM_CHARFROMPOS,0,&corner));
    int n=length(view.text);
    int from=view.right(clamp(start,0,n)),to=view.right(clamp(end,0,n));
    auto selected=selection(w);
    bool editing=(other?sidePane.mode:doc().mode)==Visual;
    int em=MulDiv(viewPoints(),dpi,72);
    HDC dc=target?target:GetDC(w);
    if(!dc)return;
    for(auto i=view.firstSpan(from);i<view.spans.size();++i){
        const auto& f=view.spans[i];
        if(f.raw.a>to)break;
        if(f.style!=Divider)continue;
        POINTL a{},b{};
        send(w,EM_POSFROMCHAR,WPARAM(&a),f.show.a);
        int y=a.y+em*2/3;
        if(y<area.top || y>=area.bottom)continue;
        send(w,EM_POSFROMCHAR,WPARAM(&b),f.show.b);
        bool showMark=selected.empty()?editing && selected.a>=f.show.a && selected.a<=f.show.b:
                       selected.a<f.show.b && selected.b>f.show.a;
        if(!showMark)rect(dc,{a.x,max(area.top,a.y),b.x,min(area.bottom,a.y+em*5/4)},pal.bg);
        rect(dc,{showMark?b.x+px(8):area.left,y,area.right,min(area.bottom,LONG(y+max(1,px(1))))},pal.muted);
    }
    if(!target)ReleaseDC(w,dc);
}
// Formatting marks are an overlay. Wrapped lines have no LF and get no
// marker. The separator in a Markdown paragraph break belongs to its ¶.
void drawMarks(HWND w,HDC target){
    if(!showMarks || busy || !ready || active<0)return;
    bool other=sidePane.open() && w==sidePane.window();
    if(other?(sidePane.stale || sidePane.mode!=Visual):(w!=surface() || doc().mode!=Visual))return;
    const auto& v=other?sidePane.view:projection;
    View raw=other?sidePane.file().raw:doc().raw,s=v.text;
    RECT area=tablas::areaFor(w),client{};GetClientRect(w,&client);
    auto line=send(w,EM_GETFIRSTVISIBLELINE);
    int start=line>1?int(send(w,EM_LINEINDEX,line-1)):0;
    POINTL corner{area.right-1,area.bottom-1};
    int n=length(s),end=clamp(int(ptr(w,EM_CHARFROMPOS,0,&corner)),0,n);
    HDC dc=target?target:GetDC(w);if(!dc)return;
    int saved=SaveDC(dc);
    IntersectClipRect(dc,area.left,area.top,client.right,area.bottom);
    SelectObject(dc,regular);SetTextColor(dc,pal.muted);SetBkColor(dc,pal.bg);SetBkMode(dc,OPAQUE);
    TEXTMETRICW tm{};GetTextMetricsW(dc,&tm);
    int em=MulDiv(viewPoints(),dpi,72);
    for(int i=lineStart(s,clamp(start,0,n));i<=end;){
        int a=i,b=lineEnd(s,a);i=b+1;
        if(b>end)break;
        if(a==b && a<n && a && s[a-1]=='\n' && (a==1 || s[a-2]!='\n'))continue;
        int from=lineStart(raw,v.right(a));
        View text=spacing::row(raw,from);
        auto kind=spacing::kind(text);
        if(kind==spacing::Rule || (!text.empty() && text.front()=='|'))continue;
        bool soft=b<n && a!=b && i<n && s[i]!='\n' && kind==spacing::Body &&
                  spacing::kind(spacing::row(raw,lineStart(raw,v.right(i))))==spacing::Body;
        POINTL pt{};send(w,EM_POSFROMCHAR,WPARAM(&pt),b);
        if(pt.y>=area.bottom || pt.y+2*em<area.top)continue;
        int height=em,offset=0;
        if(kind==spacing::Title){
            constexpr int extra[]={0,12,6,3,2,1,0};
            height=MulDiv(viewTwips(extra[prefix(text).type]),dpi,1440);
            if(from)offset=em*3/4;
        }
        int y=pt.y+offset+max(0L,(height*3/2-tm.tmHeight)/2);
        TextOutW(dc,pt.x+px(3),y,soft?L"↵":L"¶",1);
    }
    RestoreDC(dc,saved);
    if(!target)ReleaseDC(w,dc);
}
// RichEdit treats the space before the formatting rectangle as a line
// selection bar. Ignore clicks there before changing focus or panes, but
// let a drag that started inside the document finish across the boundary.
bool blankLeftMargin(HWND w,UINT msg,LPARAM lp){
    POINT pt{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
    if(msg==WM_SETCURSOR){
        if(LOWORD(lp)!=HTCLIENT || !GetCursorPos(&pt) || !ScreenToClient(w,&pt))return false;
    }else if(msg==WM_CONTEXTMENU){
        if(lp==-1 || !ScreenToClient(w,&pt))return false;
    }else if(msg<WM_LBUTTONDOWN || msg>WM_RBUTTONDBLCLK)return false;
    if(GetCapture()==w || pt.x>=tablas::areaFor(w).left)return false;
    // A selected image's left resize handles can extend into the margin.
    pictures::Hit hit;
    return !pictures::current(w) || !pictures::hit(w,pt,hit);
}
LRESULT CALLBACK editProc(HWND w,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR){
    if(blankLeftMargin(w,msg,lp)){
        if(msg==WM_SETCURSOR){SetCursor(LoadCursorW(nullptr,IDC_ARROW));return TRUE;}
        return 0;
    }
    // RichEdit can swallow the first click after WM_MOUSEACTIVATE and
    // keep an off-screen caret. Let Windows activate the window normally
    // and let RichEdit handle the actual button down and drag.
    if(msg==WM_MOUSEACTIVATE && LOWORD(lp)==HTCLIENT && HIWORD(lp)==WM_LBUTTONDOWN)
        return DefWindowProcW(w,msg,wp,lp);
    if(wheel::running() && (msg==WM_VSCROLL || msg==EM_LINESCROLL || msg==EM_SCROLLCARET ||
       msg==WM_LBUTTONDOWN || msg==WM_RBUTTONDOWN || msg==WM_KEYDOWN || msg==WM_CHAR ||
       msg==WM_IME_STARTCOMPOSITION || msg==WM_SETTEXT || msg==WM_SIZE))wheel::cancel();
    if(msg==EM_SETRECTNP || msg==EM_SETRECT)tablas::layoutFor(w).layoutPending=true;
    if(!busy && active>=0 && !pictures::drag.pane){
        if((msg==WM_MOUSEWHEEL || msg==WM_MOUSEHWHEEL) && sidePane.open() &&
           tablas::scrollGrid(w==editor?preview:editor,msg,wp,lp))return TRUE;
        if(tablas::scrollGrid(w,msg,wp,lp))return TRUE;
    }
    if(msg==WM_MOUSEWHEEL && paneWheel(wp,lp))return 0;
    if(msg==WM_VSCROLL && wheel::endScroll(w,LOWORD(wp)))return 0;
    if(msg==WM_PRINTCLIENT && wp){
        auto result=DefSubclassProc(w,msg,wp,lp);
        drawDividers(w,HDC(wp));drawMarks(w,HDC(wp));return result;
    }
    if(msg==WM_PAINT){
        // Showing a scrollbar during reflow can synchronously request a
        // second paint with intermediate row heights. The outer pass will
        // invalidate the complete client once its measurements are final.
        if(!wp && (placingPanes || tablas::layoutFor(w).measuring)){ValidateRect(w,nullptr);return 0;}
        // Reserve grid pixels before RichEdit can paint its backing paragraphs.
        tablas::paintPending(w);
        auto result=DefSubclassProc(w,msg,wp,lp);
        drawDividers(w,HDC(wp));drawMarks(w,HDC(wp));pictures::draw(w);tablas::placeCaret(w);return result;
    }
    if(!busy && active>=0){
        if(sidePane.open() && w==sidePane.window() &&
           (msg==WM_SETFOCUS || msg==WM_LBUTTONDOWN || msg==WM_RBUTTONDOWN || msg==WM_LBUTTONDBLCLK))
            activatePane(w==preview);
        if(msg==WM_LBUTTONDOWN && (wp&MK_CONTROL) && visual() && w==surface()){
            POINTL pt{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
            int i=int(ptr(w,EM_CHARFROMPOS,0,&pt));
            if(i>=0 && i<length(projection.text) && footnotes::jump(projection,projection.caret(i),false))return TRUE;
        }
        if(links::mouse(w,msg,wp,lp) || pictures::mouse(w,msg,wp,lp))return TRUE;
        if((msg==WM_COPY || msg==WM_CUT) && tablas::copyCell(w,msg==WM_CUT))return TRUE;
        if(tablas::gridPointer(w,msg,wp,lp) || ((msg==WM_KEYDOWN || msg==WM_CHAR) && tablas::gridKey(w,msg,wp)))return TRUE;
        if(editable(w) && msg==WM_CHAR && wp>=32 && wp<0xd800 && !composing && ready){
            CHARRANGE r{};ptr(w,EM_EXGETSEL,0,&r);
            int previous=inputPosition;
            inputPosition=r.cpMin==r.cpMax?r.cpMin:-1;
            auto result=DefSubclassProc(w,msg,wp,lp);
            inputPosition=previous;
            tablas::placeCaret(w);return result;
        }
        if(msg==WM_PASTE && editable(w)){
            if(webPaste::paste(w) || pastePicture(w))return 0;
            if(IsClipboardFormatAvailable(CF_UNICODETEXT))send(w,EM_PASTESPECIAL,CF_UNICODETEXT);
            return 0;
        }
        if(msg==WM_IME_STARTCOMPOSITION) composing=true;
        if(msg==WM_IME_ENDCOMPOSITION){
            auto r=DefSubclassProc(w,msg,wp,lp);composing=false;afterEdit();return r;
        }
        if(msg==WM_KEYDOWN && wp==VK_RETURN && editable(w) && ready && !composing &&
           GetKeyState(VK_CONTROL)>=0 && GetKeyState(VK_MENU)>=0 && editorEnter(GetKeyState(VK_SHIFT)<0))return 0;
        if(msg==WM_KEYDOWN && editable(w)){
            if(wp>=VK_PRIOR && wp<=VK_DOWN){if(pending)invalidateButton(pending);pending=0;doc().history.grouping=false;}
        }
        if(msg==WM_RBUTTONUP && editable(w)){
            POINTL p{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
            int i=tablas::cellAt(w,p,int(ptr(w,EM_CHARFROMPOS,0,&p)));
            if(i>=0 && i<=length(visual()?projection.text:doc().raw)){
                int raw=visual()?projection.caret(i):i;
                if(tablas::locate(doc().raw,raw).found){
                    auto selected=selection(w);
                    ReleaseCapture();
                    if(!selected.empty() && i>=selected.a && i<=selected.b){
                        textMenu::popup(w,{p.x,p.y},{},true);return 0;
                    }
                    selectRange(w,{i,i});
                    auto correction=spelling::atWord(w,i);
                    if(!correction.word.empty())textMenu::popup(w,{p.x,p.y},correction,true);
                    else tablas::show();
                    return 0;
                }
            }
        }
        // Preserve a selection under the pointer. Images and tables get
        // first refusal above, before the ordinary text commands.
        if(msg==WM_RBUTTONDOWN){SetFocus(w);return 0;}
        if(msg==WM_RBUTTONUP || msg==WM_CONTEXTMENU){
            POINT pt{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
            bool keyboard=msg==WM_CONTEXTMENU && lp==-1;
            if(msg==WM_CONTEXTMENU && !keyboard)ScreenToClient(w,&pt);
            textMenu::show(w,pt,keyboard);return 0;
        }
        if(msg==WM_LBUTTONDOWN){
            if(pending)invalidateButton(pending);pending=0;doc().history.grouping=false;
            if(editable(w) && doc().mode==Visual){
                POINTL p{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
                int atPos=int(ptr(w,EM_CHARFROMPOS,0,&p));
                for(auto& f:projection.spans)if(f.style==Task||f.style==Done){
                    bool live=f.raw.a>=projection.live.a && f.raw.a<=projection.live.b;
                    int box=f.show.a+(live?2:0);
                    if(atPos<box || atPos>box+(live?2:1))continue;
                    remember();int k=f.raw.a+3;
                    replaceRange({k,k+1},f.style==Task?L"x":L" ",f.inside.a,f.inside.a);return 0;
                }
            }
        }
        if(msg==WM_MOUSEWHEEL && (GET_KEYSTATE_WPARAM(wp)&MK_CONTROL)){action(GET_WHEEL_DELTA_WPARAM(wp)>0?ZoomIn:ZoomOut);return 0;}
    }
    bool arrow=msg==WM_KEYDOWN && wp>=VK_LEFT && wp<=VK_DOWN && editable(w) &&
        doc().mode==Visual && !busy && ready && !composing && GetKeyState(VK_SHIFT)>=0 &&
        GetKeyState(VK_CONTROL)>=0 && GetKeyState(VK_MENU)>=0 && selection(w).empty();
    auto result=DefSubclassProc(w,msg,wp,lp);
    if(arrow && paragraphGap(projection.caret(selection(w).a)))
        DefSubclassProc(w,msg,wp,lp);
    if(editable(w) && (msg==WM_LBUTTONUP || (msg==WM_KEYDOWN && wp>=VK_PRIOR && wp<=VK_DOWN))){
        tablas::snapCaret(w);
        syncLive(msg==WM_KEYDOWN?UINT(wp):0);
    }
    if(!busy && (msg==WM_SETFOCUS || msg==WM_KEYDOWN || msg==WM_LBUTTONUP || msg==WM_VSCROLL ||
       msg==WM_MOUSEWHEEL || msg==EM_LINESCROLL || msg==EM_SETSCROLLPOS))tablas::placeCaret(w);
    return result;
}
LRESULT CALLBACK windowProc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
    switch(msg){
    case WM_CREATE:{
        win=w;dpi=winScale::window(w);
        auto createRich=[&](){
            HWND edit=CreateWindowExW(0,MSFTEDIT_CLASS,L"",WS_CHILD|WS_VSCROLL|ES_MULTILINE|ES_AUTOVSCROLL|ES_NOHIDESEL|ES_WANTRETURN,
                0,0,1,1,w,nullptr,instance,nullptr);
            if(!edit)return HWND{};
            send(edit,EM_EXLIMITTEXT,0,files::maxBytes);
            send(edit,EM_SETUNDOLIMIT,0);send(edit,EM_AUTOURLDETECT,FALSE);
            send(edit,EM_SETEVENTMASK,0,ENM_CHANGE|ENM_SCROLL|ENM_SELCHANGE);
            if(!SetWindowSubclass(edit,editProc,1,0)){DestroyWindow(edit);return HWND{};}
            return edit;
        };
        editor=createRich();preview=createRich();
        if(!editor||!preview)return -1;
        auto searchField=[&](LPCWSTR hint){
            HWND field=CreateWindowExW(0,L"EDIT",L"",WS_CHILD|ES_AUTOHSCROLL,0,0,1,1,w,nullptr,instance,nullptr);
            ptr(field,EM_SETCUEBANNER,TRUE,hint);return field;
        };
        findBox=searchField(tx(L"Buscar",L"Find",L"Maskhay"));replaceBox=searchField(tx(L"Reemplazar por",L"Replace with",L"Kaywan tikray"));
        tip=CreateWindowExW(WS_EX_TOPMOST,TOOLTIPS_CLASSW,nullptr,WS_POPUP|TTS_ALWAYSTIP|TTS_NOPREFIX,0,0,0,0,w,nullptr,instance,nullptr);
        TOOLINFOW tool{};tool.cbSize=sizeof tool;tool.uFlags=TTF_IDISHWND|TTF_SUBCLASS;tool.hwnd=w;
        tool.uId=reinterpret_cast<UINT_PTR>(w);tool.lpszText=LPSTR_TEXTCALLBACKW;
        ptr(tip,TTM_ADDTOOLW,0,&tool);send(tip,TTM_SETDELAYTIME,TTDT_INITIAL,500);
        appearance();fonts(true);DragAcceptFiles(w,TRUE);return 0;
    }
    case updates::completed:updates::finish(wp,lp);return 0;
    case WM_ACTIVATE:
        if(LOWORD(wp)!=WA_INACTIVE && updates::waiting)arm(updateTimer,400);
        if(LOWORD(wp)!=WA_INACTIVE)SetPropW(w,shellopen::activated,reinterpret_cast<HANDLE>(GetTickCount64()));
        break;
    case WM_COPYDATA:
        return shellopen::accept(reinterpret_cast<HWND>(wp),reinterpret_cast<const COPYDATASTRUCT*>(lp));
    case shellopen::processNext:shellopen::process();return 0;
    case linkwindow::activate:
        linkwindow::activateWindow(wp,reinterpret_cast<HWND>(lp));return 0;
    case linkwindow::failed:
        if(wp==linkwindow::sequence.load())links::openFailed();
        return 0;
    case tabmove::confirm:return tabmove::challenge(wp,lp);
    case tabmove::request:
        if(tabmove::drag.file)return tabmove::Failed;
        return tabmove::receive(reinterpret_cast<HWND>(wp),lp);
    case tabmove::highlight:
        if(ready && !busy)tabmove::mark(wp?tabmove::location({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)}).x:-1);
        return 0;
    case plugins::dispatch:if(wp>=1&&wp<=4)plugins::emit(int(wp));return 0;
    case liveSelection:
        liveQueued=false;syncLive();if(active>=0)tablas::placeCaret(surface());return 0;
    case WM_NOTIFY:
        if((deferredPaint || deferredSpell) && !busy && ready && active>=0 &&
           reinterpret_cast<NMHDR*>(lp)->hwndFrom==surface() && reinterpret_cast<NMHDR*>(lp)->code==EN_SELCHANGE){
            auto r=reinterpret_cast<SELCHANGE*>(lp)->chrg;
            if(r.cpMin==r.cpMax){
                if(deferredPaint)arm(paintTimer,180);
                if(deferredSpell)arm(spellTimer,250);
                deferredPaint=deferredSpell=false;
            }
        }
        if(!busy && ready && !composing && active>=0 && doc().mode==Visual && !liveQueued &&
           reinterpret_cast<NMHDR*>(lp)->hwndFrom==surface() && reinterpret_cast<NMHDR*>(lp)->code==EN_SELCHANGE){
            liveQueued=PostMessageW(win,liveSelection,0,0)!=FALSE;
        }
        if(reinterpret_cast<NMHDR*>(lp)->code==TTN_GETDISPINFOW){
            auto info=reinterpret_cast<NMTTDISPINFOW*>(lp);
            for(auto& hit:hits)if(hit.id==hover){wcsncpy_s(info->szText,hit.hint.c_str(),_TRUNCATE);break;}
        }
        return 0;
    case WM_GETMINMAXINFO:
        reinterpret_cast<MINMAXINFO*>(lp)->ptMinTrackSize={px(650),px(365)};return 0;
    case WM_DPICHANGED:{
        dpi=LOWORD(wp);auto r=reinterpret_cast<RECT*>(lp);fonts(true);
        SetWindowPos(w,nullptr,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOZORDER|SWP_NOACTIVATE);
        if(active>=0){remember();if(sidePane.open()){rememberOther();sidePane.row={-1,-1};sidePane.stale=true;}layout();render(false);}return 0;
    }
    case WM_COMMAND:
        if(lp && HIWORD(wp)==BN_CLICKED)
            for(int i:{0,1})if(sourceTail::panels[i].command(reinterpret_cast<HWND>(lp),sourceTail::source(i)))return 0;
        if(!busy && editable(reinterpret_cast<HWND>(lp))){
            if(HIWORD(wp)==EN_CHANGE)afterEdit();
            if(HIWORD(wp)==EN_VSCROLL)scheduleSpell(400);
        }
        return 0;
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLOREDIT:
        SetBkColor(reinterpret_cast<HDC>(wp),pal.code);SetTextColor(reinterpret_cast<HDC>(wp),pal.fg);
        return reinterpret_cast<LRESULT>(fieldBrush);
    case WM_TIMER:
        if(wp==shellopen::retryTimer){shellopen::process();return 0;}
        if(wp==tabmove::startupTimer){
            KillTimer(w,wp);if(tabmove::waiting)DestroyWindow(w);return 0;
        }
        if(wp==updateTimer){
            KillTimer(w,wp);
            if(updates::waiting){
                updates::show();
                if(updates::waiting && GetForegroundWindow()==w)arm(updateTimer,800);
                else updates::schedule();
            }else updates::begin(false);
            return 0;
        }
        if(wp==dictionaryTimer){spelling::poll();return 0;}
        if(wp==pdfTimer){pollPdf();return 0;}
        if(wp==writerTimer){collectSave(false);return 0;}
        if(active<0||busy||composing)return 0;
        if(wp==saveTimer){if(!updates::installing)autosave();return 0;}
        // A pending typing reflow must not interrupt a wheel gesture.
        if(wp==paintTimer && wheel::running()){arm(paintTimer,125);return 0;}
        KillTimer(w,wp);
        if((wp==paintTimer || wp==spellTimer) && !selection(surface()).empty()){
            if(wp==paintTimer)deferredPaint=true;else deferredSpell=true;
            return 0;
        }
        if(wp==imageTimer){
            bool here=visual() && (tablas::resized(surface()) ||
                       (projection.imageColumn && projection.imageColumn!=images::column(surface())));
            bool other=sidePane.open() && sidePane.mode!=Source && (tablas::resized(sidePane.window()) ||
                       (sidePane.view.imageColumn && sidePane.view.imageColumn!=images::column(sidePane.window())));
            if(other){rememberOther();sidePane.stale=true;sidePane.row={-1,-1};}
            if(here){remember();render(true,false);}
            else if(other)refreshOther();
            return 0;
        }
        if(wp==peerTimer)refreshOther();
        else if(wp==statsTimer)stats();
        else if(wp==paintTimer)finishTyping();
        else if(wp==spellTimer){
            if(spellMarks.empty())spell();else paintSpelling();
        }
        return 0;
    case WM_DROPFILES:{
        auto drop=reinterpret_cast<HDROP>(wp);UINT count=DragQueryFileW(drop,0xffffffff,nullptr,0);
        POINT point{};RECT bounds{};
        if(sidePane.open() && DragQueryPoint(drop,&point) && GetClientRect(win,&bounds))
            activatePane(point.x>=bounds.right/2);
        for(UINT i=0;i<count && i<100;++i){wchar_t path[32768];if(DragQueryFileW(drop,i,path,32768))openFile(path);}
        DragFinish(drop);return 0;
    }
    case WM_SIZE:
        wheel::cancel();
        if(wp!=SIZE_MINIMIZED){
            layout();
            if(projection.imageColumn || sidePane.view.imageColumn ||
               (active>=0 && visual() && tablas::resized(surface())) ||
               (sidePane.open() && tablas::resized(sidePane.window())))arm(imageTimer,110);
        }
        return 0;
    case WM_MOUSEWHEEL:if(paneWheel(wp,lp))return 0;break;
    case WM_SETFOCUS:if(active>=0)SetFocus(surface());return 0;
    case WM_ERASEBKGND:return 1;
    case WM_PAINT:paint();return 0;
    case WM_LBUTTONDOWN:
        wheel::cancel();
        if(tabmove::press({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)}))return 0;
        break;
    case WM_CANCELMODE:case WM_CAPTURECHANGED:
        if(tabmove::drag.file)tabmove::reset(true);
        break;
    case WM_ACTIVATEAPP:
        if(!wp)wheel::cancel();
#ifndef QILLQAY_VALIDAR
        if(wp && ready && active>=0 && !busy && !composing && IsWindowEnabled(w))
            applyScriptWords(cfg.readScriptWords());
#endif
        if(!wp)linkwindow::cancel();
        if(!wp && tabmove::drag.file)tabmove::reset(true);
        break;
    case WM_MOUSEMOVE:{
        if(tabmove::motion({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)}))return 0;
        if(!tracking){TRACKMOUSEEVENT t{sizeof t,TME_LEAVE,w,0};TrackMouseEvent(&t);tracking=true;}
        int id=hitAt({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});
        setHover(id);
        if(id>=0)SetCursor(LoadCursorW(nullptr,IDC_HAND));return 0;
    }
    case WM_MOUSELEAVE:tracking=false;setHover(-1);return 0;
    case WM_LBUTTONUP:{
        POINT p{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
        if(!tabmove::release(p))action(hitAt(p));
        return 0;
    }
    case WM_RBUTTONUP:if(tabmove::drag.file){tabmove::reset(true);return 0;}tabMenu({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});return 0;
    case WM_MBUTTONUP:{if(tabmove::drag.file)return 0;int id=hitAt({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});if(id>=TabStart && id<plugins::first)closeTab(id%1000,id>=RightTab);return 0;}
    case WM_QUERYENDSESSION:
        if(pdf::thread || writer || updates::installing)return FALSE;
        for(auto& d:docs)if(d->dirty)return FALSE;
        return TRUE;
    case WM_CLOSE:
        if(updates::installing)return 0;
        tabmove::reset(true);
        if(tabmove::receiving || tabmove::outgoing.target || !shellopen::pendingFiles.empty())return 0;
        if(pdf::thread){
            pollPdf();
            if(pdf::thread){
                alert(tx(L"Hay una exportación en curso. Cierra Qillqay cuando termine.",L"Please wait for the PDF to finish before closing Qillqay.",L"PDF tukukuptin Qillqayta wichq’ay."));return 0;
            }
        }
        for(int i=0;i<int(docs.size());++i)if(!canClose(i))return 0;
        DestroyWindow(w);return 0;
    case WM_DESTROY:wheel::close();linkwindow::cancel();RemovePropW(w,shellopen::activated);RemovePropW(w,L"Qillqay.WaitingForTab");plugins::emit(Q_CLOSING);fonts(false);DeleteObject(fieldBrush);PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(w,msg,wp,lp);
}
#include "barra_tareas.hpp"
#ifdef QILLQAY_VALIDAR
#include "validar.hpp"
int wmain(int argc,wchar_t** argv){
    if(argc==2 && !wcscmp(argv[1],L"--paste-test")){
        FILE* output=nullptr;
        if(_wfreopen_s(&output,L"paste-test.log",L"w",stdout))return 9;
        setvbuf(stdout,nullptr,_IONBF,0);
        return isolateClipboard();
    }
    return wWinMain(GetModuleHandleW(nullptr),nullptr,nullptr,SW_HIDE);
}
#endif
int WINAPI wWinMain(HINSTANCE h,HINSTANCE,LPWSTR,int show){
    // The manifest sets the DPI mode before User32 creates any windows.
    if(!std::setlocale(LC_CTYPE,".UTF8"))std::setlocale(LC_CTYPE,"");
    instance=h;
    int argc=0;auto argv=CommandLineToArgvW(GetCommandLineW(),&argc);
#ifndef QILLQAY_VALIDAR
    const bool setupIcon=argc==2 && !wcscmp(argv[1],L"--refresh-taskbar-icon");
    if(setupIcon || (argc==2 && !wcscmp(argv[1],L"--refresh-taskbar-icon-user"))){
        LocalFree(argv);
        if(FAILED(OleInitialize(nullptr)))return 1;
        bool ok=taskbar::refresh(setupIcon?taskbar::Trigger::setup:taskbar::Trigger::desktop);
        OleUninitialize();
        return ok?0:1;
    }
#endif
    cfg.read();
    tabmove::waiting=argc==2 && !wcscmp(argv[1],L"--receive-tab");
    bool restoring=argc==3 && !wcscmp(argv[1],L"--restore-update");
    wstring restoreArg=restoring?argv[2]:L"";
    vector<wstring> paths;
    for(int i=1;!tabmove::waiting && !restoring && i<argc;++i)paths.emplace_back(argv[i]);
    LocalFree(argv);
#ifndef QILLQAY_VALIDAR
    shellopen::Startup startup;
    if(!paths.empty()){
        startup.route(paths);
        if(paths.empty())return 0;
    }
#else
    if(isolated)paths.clear();
#endif
    OleInitialize(nullptr);
#ifndef QILLQAY_VALIDAR
    spelling::restore();
#endif
    INITCOMMONCONTROLSEX controls{sizeof controls,ICC_STANDARD_CLASSES|ICC_WIN95_CLASSES};InitCommonControlsEx(&controls);
    if(!LoadLibraryExW(L"Msftedit.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32)){alert(tx(L"No se pudo iniciar RichEdit de Windows.",L"Windows RichEdit could not start.",L"Manam Windows RichEdit nisqaqa qallarinchu."));return 1;}
    dpi=winScale::system();
    WNDCLASSEXW wc{};wc.cbSize=sizeof wc;wc.hInstance=h;wc.lpfnWndProc=windowProc;wc.lpszClassName=tabmove::windowClass;
    wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.hIcon=LoadIconW(h,MAKEINTRESOURCEW(1));
    wc.hIconSm=static_cast<HICON>(LoadImageW(h,MAKEINTRESOURCEW(1),IMAGE_ICON,px(16),px(16),0));
    if(!RegisterClassExW(&wc))return 1;
    RECT screen{};SystemParametersInfoW(SPI_GETWORKAREA,0,&screen,0);
    int width=min(px(1100),int(screen.right-screen.left)-px(40)),height=min(px(820),int(screen.bottom-screen.top)-px(36));
    if(!CreateWindowExW(WS_EX_ACCEPTFILES,wc.lpszClassName,L"Qillqay",WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,
        (screen.right+screen.left-width)/2,(screen.bottom+screen.top-height)/2,width,height,nullptr,nullptr,h,nullptr))return 1;
    if(restoring){
        bool restored=false;
        try{restored=restart::restore(restoreArg.c_str());}catch(...){}
        if(!restored){DestroyWindow(win);OleUninitialize();return 2;}
    }
    for(const auto& path:paths)openFile(path);
#ifdef QILLQAY_VALIDAR
    initialTab({});
    (void)show;
    if(int result=restoring?restoredTest():validate()){DestroyWindow(win);return result;}
    DestroyWindow(win);
#else
    const auto stamp=argc==1 && docs.empty()?installationStamp():wstring{};
    const bool showWelcome=initialTab(stamp);
    if(tabmove::waiting){
        SetPropW(win,L"Qillqay.WaitingForTab",reinterpret_cast<HANDLE>(1));
        arm(tabmove::startupTimer,15000);
    }else{
        SetPropW(win,shellopen::activated,reinterpret_cast<HANDLE>(GetTickCount64()));
        const bool minimized=show==SW_SHOWMINIMIZED || show==SW_MINIMIZE || show==SW_SHOWMINNOACTIVE;
        ShowWindow(win,minimized?show:SW_SHOWMAXIMIZED);
        // A shortcut's STARTUPINFO can override the first ShowWindow call.
        if(!minimized && !IsZoomed(win))ShowWindow(win,SW_MAXIMIZE);
        UpdateWindow(win);SetFocus(surface());
        if(restoring)SetForegroundWindow(win);
    }
    startup.release();
    if(showWelcome)finishWelcome(stamp);
    if(!tabmove::waiting){
        // Also handle other Windows profiles and installations without a desktop session.
        taskbar::refresh(taskbar::Trigger::startup);
        updates::start();
    }
#endif
    MSG msg{};
    while(wheel::nextMessage(msg)>0){
        if((msg.message==WM_KEYDOWN && msg.wParam!=VK_CONTROL) || msg.message==WM_SYSKEYDOWN ||
           msg.message==WM_LBUTTONDOWN || msg.message==WM_RBUTTONDOWN || msg.message==WM_MOUSEWHEEL)
            linkwindow::cancel();
        if((msg.message==WM_KEYDOWN || msg.message==WM_SYSKEYDOWN) && keyDown(msg.wParam))continue;
        // Visual Enter is consumed in editProc, including table navigation.
        // Do not also enqueue a second, native carriage return.
        if(!(msg.message==WM_KEYDOWN && msg.wParam==VK_RETURN && active>=0 && msg.hwnd==surface() &&
             doc().mode==Visual && !composing && ready && !busy && GetKeyState(VK_CONTROL)>=0 && GetKeyState(VK_MENU)>=0))
            TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    speller.Reset();OleUninitialize();return int(msg.wParam);
}
