#pragma once
#include <windows.h>
#include <uxtheme.h>
#include <dwmapi.h>
#include <array>
#include <vector>
#include <algorithm>
#include <cwchar>
#include <string>
#include <string_view>
#include <cwctype>

struct Palette {
    COLORREF bg,chrome,fg,muted,border,accent,soft,code;
    COLORREF heading=fg,syntax=fg,mark=accent;
    constexpr bool darkPaper()const{return GetRValue(bg)*3+GetGValue(bg)*6+GetBValue(bg)<1280;}
    COLORREF lightBg=darkPaper()?RGB(106,79,15):RGB(255,235,134);
    COLORREF lightInk=darkPaper()?RGB(255,248,211):RGB(49,36,5);
    COLORREF link=accent,quote=muted,hover=code;
    COLORREF headBg=soft,headText=accent,grid=border,cellBg=bg,cellText=fg,alternate=bg;
    COLORREF highlightBg()const{return lightBg;}
    COLORREF highlightInk()const{return lightInk;}
};
namespace themes {
// Colors are written as 0xRRGGBB. Win32 COLORREF stores the channels in reverse.
constexpr COLORREF hex(unsigned c){return RGB(c>>16,(c>>8)&255,c&255);}
struct Preset { LPCWSTR id, name; bool dark; Palette colors; };
// Stable identifiers are used in the settings file regardless of the UI language.
// Page, bars, text, secondary text, border, accent, selection, code block,
// heading, code text, list or checkbox.
inline constexpr Preset catalog[]={
    {L"qillqay-claro",L"Qillqay Claro",false,
     {hex(0xFDFDFC),hex(0xF6F6F8),hex(0x282733),hex(0x626276),hex(0xDAD9E2),hex(0x6549BF),hex(0xEBE6FB),hex(0xF1F0F6),hex(0x282733),hex(0x764B96),hex(0x6549BF)}},
    {L"solarized-light",L"Solarized Light",false,
     {hex(0xFDF6E3),hex(0xEEE8D5),hex(0x405760),hex(0x536B71),hex(0xD3C8AA),hex(0x14629A),hex(0xE2EBE5),hex(0xF1EBD9),hex(0x006D63),hex(0x994225),hex(0x006D63)}},
    {L"latte",L"Catppuccin Latte",false,
     {hex(0xEFF1F5),hex(0xE6E9EF),hex(0x424558),hex(0x565A6E),hex(0xC6CAD6),hex(0x7422BC),hex(0xE6DDF8),hex(0xE3E6EE),hex(0xA31959),hex(0x9C4009),hex(0x006D6C)}},
    {L"rose-pine-dawn",L"Rosé Pine Dawn",false,
     {hex(0xFAF4ED),hex(0xF4EDE8),hex(0x4E4965),hex(0x655C74),hex(0xDFCED0),hex(0x854557),hex(0xF5E0DB),hex(0xF0E6E2),hex(0x68477F),hex(0x245C70),hex(0x25686D)}},
    {L"qillqay-oscuro",L"Qillqay Oscuro",true,
     {hex(0x1F1F24),hex(0x27272E),hex(0xE2E2E9),hex(0xA6A6B6),hex(0x444450),hex(0xB5A0FF),hex(0x3E3659),hex(0x303038),hex(0xE2E2E9),hex(0xCEB0FF),hex(0xB5A0FF)}},
    {L"monokai",L"Monokai",true,
     {hex(0x272822),hex(0x1E1F1B),hex(0xF8F8F2),hex(0xB7B6A6),hex(0x515146),hex(0xA6E22E),hex(0x394226),hex(0x34352F),hex(0xFF649D),hex(0xE6DB74),hex(0x66D9EF)}},
    {L"solarized-dark",L"Solarized Dark",true,
     {hex(0x002B36),hex(0x073642),hex(0xCAD8D8),hex(0x93ABB0),hex(0x1C515B),hex(0x59B9FF),hex(0x0B4052),hex(0x083944),hex(0x57CFC1),hex(0xE5BA57),hex(0x9FCA55)}},
    {L"dracula",L"Dracula",true,
     {hex(0x282A36),hex(0x21222C),hex(0xF8F8F2),hex(0xACB5D5),hex(0x4A4E65),hex(0xCAA8FF),hex(0x47385E),hex(0x343746),hex(0xFF79C6),hex(0xF1FA8C),hex(0x50FA7B)}},
    {L"nord",L"Nord",true,
     {hex(0x2E3440),hex(0x262C36),hex(0xECEFF4),hex(0xB4C0D1),hex(0x4C566A),hex(0x88CDE0),hex(0x364956),hex(0x3B4252),hex(0x8FBCBB),hex(0xEBCB8B),hex(0xA3BE8C)}},
    {L"tokyo-night",L"Tokyo Night",true,
     {hex(0x1A1B26),hex(0x16161E),hex(0xC0CAF5),hex(0x959FC4),hex(0x39405F),hex(0x82AEFF),hex(0x263858),hex(0x24283B),hex(0xC099FF),hex(0xFFAB74),hex(0x9ECE6A)}},
    {L"mocha",L"Catppuccin Mocha",true,
     {hex(0x1E1E2E),hex(0x181825),hex(0xCDD6F4),hex(0xA6ADC8),hex(0x45475A),hex(0xF5C2E7),hex(0x45334F),hex(0x313244),hex(0xB4BEFE),hex(0xFAB387),hex(0xA6E3A1)}},
    {L"gruvbox-dark",L"Gruvbox Dark",true,
     {hex(0x282828),hex(0x1D2021),hex(0xEBDBB2),hex(0xC1B18F),hex(0x514B41),hex(0xFABD2F),hex(0x4A3923),hex(0x3C3836),hex(0xFE9255),hex(0xB8BB26),hex(0x8EC07C)}},
};
constexpr int size=int(std::size(catalog));
constexpr int classicLight=0,classicDark=4;
inline int lookup(LPCWSTR id,int fallback){
    for(int i=0;i<size;i++)if(!_wcsicmp(id,catalog[i].id))return i;
    return fallback;
}
// The order is the on-disk schema as well as the order of the editor tabs.
using Member=COLORREF Palette::*;
inline constexpr Member fields[]={
    &Palette::bg,&Palette::fg,&Palette::chrome,&Palette::muted,
    &Palette::border,&Palette::accent,&Palette::soft,&Palette::hover,
    &Palette::heading,&Palette::link,&Palette::quote,&Palette::mark,
    &Palette::code,&Palette::syntax,&Palette::lightBg,&Palette::lightInk,
    &Palette::headBg,&Palette::headText,&Palette::grid,&Palette::cellText,
    &Palette::cellBg,&Palette::alternate
};
constexpr int fieldCount=int(std::size(fields));
struct Style {
    Palette p{};
    bool dark=false;
    std::wstring face;
    int points=0; // 0 follows the global font.
    bool operator==(const Style& b)const{
        for(auto m:fields)if(p.*m!=b.p.*m)return false;
        return dark==b.dark && face==b.face && points==b.points;
    }
};
inline std::wstring rgbText(COLORREF c){
    wchar_t value[8]{};swprintf_s(value,L"#%06X",unsigned(hex(c)));return value;
}
inline bool parseRgb(std::wstring_view s,COLORREF& c){
    if(s.size()==7 && s[0]==L'#')s.remove_prefix(1);
    if(s.size()!=6)return false;
    unsigned n=0;
    for(auto ch:s){
        if(!iswxdigit(ch))return false;
        n=n*16+(ch<=L'9'?ch-L'0':towlower(ch)-L'a'+10);
    }
    c=hex(n);return true;
}
// Old INIs can be ANSI. Keep names and font faces lossless on any code page.
inline std::wstring packName(const std::wstring& name){
    std::wstring value;
    for(auto ch:name){wchar_t digits[5];swprintf_s(digits,L"%04X",unsigned(ch));value+=digits;}
    return value;
}
inline bool unpackName(std::wstring_view s,std::wstring& name,size_t limit){
    if(s.size()%4 || s.size()>4*limit)return false;
    name.clear();
    for(size_t i=0;i<s.size();i+=4){
        COLORREF n;
        if(!parseRgb(L"00"+std::wstring(s.substr(i,4)),n))return false;
        auto ch=wchar_t(hex(n));if(!ch || iswcntrl(ch))return false;
        name+=ch;
    }
    return true;
}
inline std::wstring pack(const Style& style){
    std::wstring data=style.dark?L"1":L"0";
    for(auto k:fields)data+=rgbText(style.p.*k).substr(1);
    data+=wchar_t('0'+style.points/10);data+=wchar_t('0'+style.points%10);
    return data+packName(style.face);
}
inline bool unpack(std::wstring_view data,Style& out){
    if(data.size()<3+fieldCount*6 || (data.front()!='0' && data.front()!='1'))return false;
    Style style{};style.dark=data.front()=='1';data.remove_prefix(1);
    for(auto k:fields){
        if(!parseRgb(data.substr(0,6),style.p.*k))return false;
        data.remove_prefix(6);
    }
    if(!iswdigit(data[0]) || !iswdigit(data[1]))return false;
    style.points=(data[0]-'0')*10+data[1]-'0';
    if(!unpackName(data.substr(2),style.face,LF_FACESIZE-1))return false;
    if(style.face.empty()?style.points!=0:(style.points<8 || style.points>36))return false;
    out=style;return true;
}
struct Entry {
    std::wstring id,name;
    Style original,value;
    std::wstring saved;
    bool edited()const{return !(original==value);}
    std::wstring record()const{
        if(name.empty())return edited()?pack(value):L"-";
        return packName(name)+L"|"+pack(original)+L"|"+pack(value);
    }
};
struct Preferences{
    std::vector<Entry> entries;
    int current=classicLight,lastLight=classicLight,lastDark=classicDark;
    std::wstring face=L"Segoe UI",baseFace=face;
    int fontSize=13,baseSize=13;
    Preferences(){
        for(auto& t:catalog){
            Style s{t.colors,t.dark};
            entries.push_back({t.id,{},s,s,L"-"});
        }
    }
    int count()const{return int(entries.size());}
    bool dark()const{return entries[current].value.dark;}
    bool select(int i){
        if(i<0 || i>=count())return false;
        current=i;
        if(lastDark>=count() || !entries[lastDark].value.dark)lastDark=classicDark;
        if(lastLight>=count() || entries[lastLight].value.dark)lastLight=classicLight;
        (dark()?lastDark:lastLight)=i;
        const auto& s=entries[i].value;
        face=s.points?s.face:baseFace;fontSize=s.points?s.points:baseSize;
        return true;
    }
    void rememberFont(){
        auto& s=entries[current].value;
        if(s.points){s.points=fontSize;s.face=face;}
        else{baseSize=fontSize;baseFace=face;}
    }
    void toggle(){select(dark()?lastLight:lastDark);}
    Palette colors(int i)const{return entries[i].value.p;}
    Palette colors()const{return colors(current);}
    void reset(int i){entries[i].value=entries[i].original;if(current==i)select(i);}
    int create(const std::wstring& name,const Style& style){
        FILETIME ft{};GetSystemTimeAsFileTime(&ft);
        auto n=(static_cast<ULONGLONG>(ft.dwHighDateTime)<<32)|ft.dwLowDateTime;
        std::wstring id;
        do{id=L"u"+std::to_wstring(n++);}
        while(std::any_of(entries.begin(),entries.end(),[&](auto& t){return t.id==id;}));
        entries.push_back({id,name,style,style,{}});
        select(count()-1);return current;
    }
    void erasePersonal(int index){
        if(index<size || index>=count())return;
        int next=current==index?(dark()?classicDark:classicLight):current;
        entries.erase(entries.begin()+index);
        if(lastLight==index)lastLight=classicLight;
        if(lastDark==index)lastDark=classicDark;
        if(lastDark>index)--lastDark;
        if(lastLight>index)--lastLight;
        select(next>index?next-1:next);
    }
    void loadThemes(LPCWSTR path,bool oldDark){
        *this=Preferences{};
        wchar_t font[LF_FACESIZE]{};
        GetPrivateProfileStringW(L"Qillqay",L"Fuente",L"Segoe UI",font,LF_FACESIZE,path);
        baseFace=font;baseSize=std::clamp(int(GetPrivateProfileIntW(L"Qillqay",L"Puntos",13,path)),8,36);
        constexpr auto group=L"Paletas1";
        std::vector<wchar_t> keys(32768);
        GetPrivateProfileStringW(group,nullptr,L"",keys.data(),DWORD(keys.size()),path);
        for(auto key=keys.data();*key;key+=wcslen(key)+1){
            if(*key!='u' || wcslen(key)>32 || wcsspn(key+1,L"0123456789")!=wcslen(key+1))continue;
            wchar_t record[1024]{};
            GetPrivateProfileStringW(group,key,L"",record,1024,path);
            std::wstring_view data=record;auto a=data.find('|'),b=data.rfind('|');
            Entry t{};t.id=key;
            if(a==b || !unpackName(data.substr(0,a),t.name,48) || t.name.empty() ||
               !unpack(data.substr(a+1,b-a-1),t.original) || !unpack(data.substr(b+1),t.value))continue;
            t.saved=t.record();entries.push_back(std::move(t));
        }
        auto readName=[&](LPCWSTR key,int fallback){
            wchar_t id[64]{};GetPrivateProfileStringW(L"Qillqay",key,L"",id,64,path);
            for(int i=0;i<count();i++)if(!_wcsicmp(id,entries[i].id.c_str()))return i;
            return fallback;
        };
        int saved=readName(L"Tema",-1);
        for(int i=0;i<size;++i){
            auto& t=entries[i];wchar_t data[512]{};
            if(GetPrivateProfileStringW(group,t.id.c_str(),L"",data,512,path)){
                if(unpack(data,t.value))t.value.dark=t.original.dark;
            }else{
                // Earlier releases stored three independent COLORREF values.
                auto section=std::wstring(L"Tema.")+t.id;
                LPCWSTR key=saved<0 && i==(oldDark?classicDark:classicLight)?L"Qillqay":section.c_str();
                auto read=[&](LPCWSTR k){return GetPrivateProfileIntW(key,k,-1,path);};
                auto a=read(L"Acento"),p=read(L"Papel"),f=read(L"Tinta");
                auto& v=t.value.p;
                if(a<=0xffffff)v.accent=v.mark=v.link=v.headText=a;
                if(f<=0xffffff)v.fg=v.heading=v.cellText=f;
                if(p<=0xffffff){
                    v.bg=v.cellBg=v.alternate=p;
                    v.lightBg=v.darkPaper()?RGB(106,79,15):RGB(255,235,134);
                    v.lightInk=v.darkPaper()?RGB(255,248,211):RGB(49,36,5);
                }
            }
            t.saved=(!data[0] && t.edited())?L"":t.record();
        }
        lastLight=readName(L"UltimoClaro",classicLight);lastDark=readName(L"UltimoOscuro",classicDark);
        select(saved<0?(oldDark?classicDark:classicLight):saved);
    }
    bool saveThemes(LPCWSTR path){
        // Only write modified entries. Saving another preference from a second
        // window must not roll back custom palettes from the first one.
        for(auto& t:entries){
            auto data=t.record();
            if(data==t.saved)continue;
            if(!WritePrivateProfileStringW(L"Paletas1",t.id.c_str(),data.c_str(),path))return false;
            t.saved=data;
        }
        auto store=[&](LPCWSTR key,int i){
            return WritePrivateProfileStringW(L"Qillqay",key,entries[i].id.c_str(),path)!=FALSE;
        };
        return store(L"UltimoClaro",lastLight) && store(L"UltimoOscuro",lastDark) && store(L"Tema",current);
    }
};
// Let Windows own unsupported effects. Do not apply a caption text
// colour unless the matching background was actually accepted by DWM.
inline void control(HWND w,bool dark){
    if(!w)return;
    if(dark && SUCCEEDED(SetWindowTheme(w,L"DarkMode_Explorer",nullptr)))return;
    SetWindowTheme(w,L"Explorer",nullptr);
}
inline void frame(HWND w,bool dark,const Palette& p){
    constexpr DWORD immersive=20,caption=35,text=36;
    BOOL mode=dark;
    if(FAILED(DwmSetWindowAttribute(w,immersive,&mode,sizeof mode)))return;
    if(FAILED(DwmSetWindowAttribute(w,caption,&p.chrome,sizeof p.chrome)))return;
    if(FAILED(DwmSetWindowAttribute(w,text,&p.fg,sizeof p.fg))){
        constexpr COLORREF automatic=0xffffffff;
        DwmSetWindowAttribute(w,caption,&automatic,sizeof automatic);
    }
}
}
