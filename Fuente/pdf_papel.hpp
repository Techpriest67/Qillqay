#pragma once
#include <atomic>
#include <iterator>
namespace pdf {
// Tenths of a millimetre throughout, including the per-user settings.
struct Paper {short id;const wchar_t* name;int w,h;};
constexpr Paper papers[]={
    {DMPAPER_A4,L"A4",2100,2970},{DMPAPER_LETTER,L"Letter",2159,2794},
    {DMPAPER_LEGAL,L"Legal",2159,3556},{DMPAPER_A3,L"A3",2970,4200},
    {DMPAPER_A5,L"A5",1480,2100},{DMPAPER_A6,L"A6",1050,1480},
    {DMPAPER_TABLOID,L"Tabloid",2794,4318}
};
inline wstring mm(int n){
    return to_wstring(n/10)+(n%10?L"."+to_wstring(n%10):L"");
}
inline bool parseMargin(View s,int& result){
    if(s.empty() || s.size()>5)return false;
    int n=0;bool decimal=false;
    for(size_t i=0;i<s.size();++i){
        if((s[i]==L'.'||s[i]==L',') && i+2==s.size() && i){decimal=true;continue;}
        if(s[i]<L'0'||s[i]>L'9')return false;
        n=n*10+s[i]-L'0';
    }
    result=decimal?n:n*10;
    return result<=4300;
}
struct Layout {
    int paper=1;
    bool landscape=false;
    int margin[4]={170,170,170,170}; // top, bottom, left, right
    int width()const{return landscape?papers[paper].h:papers[paper].w;}
    int height()const{return landscape?papers[paper].w:papers[paper].h;}
    bool valid()const{
        if(paper<0 || paper>=int(std::size(papers)))return false;
        for(auto n:margin)if(n<0 || n>4300)return false;
        return width()-margin[2]-margin[3]>=300 && height()-margin[0]-max(90,margin[1])>=550;
    }
    static Layout load(const wstring& file){
        Layout v;
        if(file.empty())return v;
        wchar_t value[96]{};
        GetPrivateProfileStringW(L"PDF",L"Layout",L"",value,96,file.c_str());
        int id=0,orientation=0;
        if(swscanf_s(value,L"%5d %1d %5d %5d %5d %5d",&id,&orientation,&v.margin[0],&v.margin[1],&v.margin[2],&v.margin[3])!=6)return {};
        v.landscape=orientation==1;
        for(int i=0;i<int(std::size(papers));++i)if(papers[i].id==id){
            v.paper=i;if(v.valid())return v;
        }
        return {};
    }
    void save(const wstring& file)const{
        if(file.empty() || !valid())return;
        wstring value=to_wstring(papers[paper].id)+(landscape?L" 1":L" 0");
        for(auto n:margin)value+=L" "+to_wstring(n);
        CreateDirectoryW(files::dir(file).c_str(),nullptr);
        WritePrivateProfileStringW(L"PDF",L"Layout",value.c_str(),file.c_str());
    }
};
struct Printer {
    HDC dc=nullptr;
    explicit Printer(const Layout& v){
        if(!v.valid())return;
        DEVMODEW mode{};
        mode.dmSize=sizeof(mode);mode.dmFields=DM_PAPERSIZE|DM_ORIENTATION;
        mode.dmPaperSize=papers[v.paper].id;
        mode.dmOrientation=v.landscape?DMORIENT_LANDSCAPE:DMORIENT_PORTRAIT;
        dc=CreateDCW(L"WINSPOOL",L"Microsoft Print to PDF",nullptr,&mode);
        if(!dc)return;
        // A driver may silently fall back to its default paper.
        int w=MulDiv(GetDeviceCaps(dc,HORZRES),254,GetDeviceCaps(dc,LOGPIXELSX));
        int h=MulDiv(GetDeviceCaps(dc,VERTRES),254,GetDeviceCaps(dc,LOGPIXELSY));
        if(abs(w-v.width())>10 || abs(h-v.height())>10){DeleteDC(dc);dc=nullptr;}
    }
    ~Printer(){if(dc)DeleteDC(dc);}
};
}
