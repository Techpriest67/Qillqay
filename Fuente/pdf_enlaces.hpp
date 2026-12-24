#pragma once
#include "destinos.hpp"
#include <map>
#include <sstream>

// Only amend the private spool file just produced by Microsoft Print to PDF.
// The existing font subsets, searchable text and image streams stay untouched.
namespace pdf {
using std::string;
using std::to_string;
inline string uri(wstring url,const wstring& note,const wstring& output){
    if(url.empty() || url.size()>16384 || std::any_of(url.begin(),url.end(),[](wchar_t c){return iswcntrl(c)!=0;}))return {};
    if(!links::web(url) && !links::starts(url,L"mailto:")){
        auto sep=url.find_first_of(L"?#");
        auto path=links::resolve(url.substr(0,sep),note);
        if(path.empty() || links::type(path)==links::Type::Unsupported || path.size()>=MAX_PATH || output.size()>=MAX_PATH)return {};
        // Keep local links relative and never embed a private drive path.
        wchar_t rel[MAX_PATH]{};
        if(!PathRelativePathToW(rel,output.c_str(),FILE_ATTRIBUTE_NORMAL,path.c_str(),FILE_ATTRIBUTE_NORMAL))return {};
        url=links::pageUrl(rel,sep==wstring::npos?L"":url.substr(sep)).substr(8);
    }
    string bytes;
    if(!files::encode(url,bytes,{}))return {};
    constexpr char hex[]="0123456789ABCDEF";
    string out;
    for(unsigned char c:bytes){
        if(c==32 || c>=127 || c=='<' || c=='>' || c=='"'){
            out+='%';out+=hex[c>>4];out+=hex[c&15];
        }else{
            if(c=='(' || c==')' || c=='\\')out+='\\';
            out+=char(c);
        }
    }
    return out;
}
struct Marks{
    struct LinkBox {int page;RECT box;wstring url;};
    struct Anchor {int page,y;};
    std::map<wstring,Anchor> headings;
    vector<LinkBox> linksOnPage;
    int page=0,dpiX=0,dpiY=0,height=0;
    void add(RECT r,View dest){
        if(dest.empty() || dest.size()>16384 || IsRectEmpty(&r))return;
        if(!linksOnPage.empty()){
            auto& last=linksOnPage.back();
            if(last.page==page && last.box.top==r.top && last.box.right==r.left && last.url==dest){
                last.box.right=r.right;return;
            }
        }
        linksOnPage.push_back({page,r,wstring(dest)});
    }
    // Use fixed decimal points even with a Spanish locale.
    static string pt(int dots,int resolution){
        int v=MulDiv(max(0,dots),7200,resolution);
        return to_string(v/100)+"."+char('0'+v/10%10)+char('0'+v%10);
    }
    string y(int top)const{return pt(height-top,dpiY);}
    string action(const wstring& dest,const vector<int>& ids,const wstring& note,const wstring& output)const{
        auto url=links::destination(dest);
        if(!url.empty() && url[0]=='#'){
            auto key=links::slug(links::decode(url.substr(1)));
            auto it=headings.find(key);
            if(it==headings.end()){
                key.erase(std::unique(key.begin(),key.end(),[](wchar_t a,wchar_t b){return a=='-' && b=='-';}),key.end());
                it=headings.find(key);
            }
            if(it==headings.end())return {};
            auto a=it->second;
            return "/Dest ["+to_string(ids.at(a.page))+" 0 R /XYZ null "+y(a.y)+" null]";
        }
        string value=uri(url,note,output);
        return value.empty()?string{}:"/A << /S /URI /URI ("+value+") >>";
    }
    bool append(const wstring& temp,const wstring& note,const wstring& output)const{
        if(linksOnPage.empty())return true;
        files::Handle h{CreateFileW(temp.c_str(),GENERIC_READ|GENERIC_WRITE,0,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr)};
        LARGE_INTEGER size{};
        if(h.h==INVALID_HANDLE_VALUE || !GetFileSizeEx(h.h,&size) || size.QuadPart>2000000000)return false;
        int bytes=int(size.QuadPart);
        auto read=[&](int pos,int lengthBytes){
            LARGE_INTEGER start{};start.QuadPart=pos;
            if(pos<0 || pos>=bytes || !SetFilePointerEx(h.h,start,nullptr,FILE_BEGIN))return string{};
            DWORD count=DWORD(min(lengthBytes,bytes-pos)),got=0;
            string s(count,0);
            if(!ReadFile(h.h,s.data(),count,&got,nullptr) || got!=count)return string{};
            return s;
        };
        auto tail=read(max(0,bytes-2048),2048);
        auto start=tail.rfind("startxref");
        int old=0,n=0,base=0;
        if(start==string::npos || !(std::istringstream(tail.substr(start+9))>>old) || old<=0 || bytes-old>32000000)return false;
        std::istringstream xref(read(old,32000000));
        string key;
        if(!(xref>>key>>base>>n) || key!="xref" || base || n<3 || n>1500000)return false;
        vector<int> offsets(n);
        for(int i=0;i<n;i++){
            int gen;char type;
            if(!(xref>>offsets[i]>>gen>>type) || (i && (gen || type!='n' || offsets[i]<=0 || offsets[i]>=old)))return false;
        }
        auto object=[&](int i,int cap){
            auto s=read(offsets.at(i),cap);
            s.erase(0,s.find_first_not_of(" \t\r\n"));
            auto end=s.find("endobj");
            if(s.find(to_string(i)+" 0 obj")!=0 || end==string::npos)return string{};
            return s.substr(0,end);
        };
        if(object(1,4096).find("/Pages 2 0 R")==string::npos)return false;
        auto root=object(2,2000000);
        auto kids=root.find("/Kids");
        if(kids==string::npos || (kids=root.find('[',kids))==string::npos)return false;
        vector<int> ids(page+1);
        std::istringstream pages(root.substr(kids+1));
        for(int i=1;i<=page;++i){
            int gen;
            if(!(pages>>ids[i]>>gen>>key) || gen || key!="R" || ids[i]<3 || ids[i]>=n)return false;
        }
        if(!(pages>>key) || key!="]")return false;
        vector<string> annots(page+1);
        std::map<int,long long> changes;
        string extra="\n";
        int next=n;
        for(auto& link:linksOnPage){
            auto command=action(link.url,ids,note,output);
            if(command.empty())continue;
            auto r=link.box;
            auto id=to_string(next);
            annots.at(link.page)+=id+" 0 R ";
            changes[next++]=bytes+static_cast<long long>(extra.size());
            extra+=id+" 0 obj\n<< /Type /Annot /Subtype /Link /Border [0 0 0] /Rect ["+
                pt(r.left,dpiX)+" "+y(r.bottom)+" "+pt(r.right,dpiX)+" "+y(r.top)+"] "+command+" >>\nendobj\n";
            if(extra.size()>64000000)return false;
        }
        if(changes.empty())return true;
        for(int i=1;i<=page;++i)if(!annots[i].empty()){
            auto s=object(ids[i],65536);
            auto end=s.rfind(">>");
            if(end==string::npos || s.find("/Type /Page")==string::npos || s.find("/Annots")!=string::npos)return false;
            changes[ids[i]]=bytes+static_cast<long long>(extra.size());
            extra+=s.substr(0,end)+"/Annots [ "+annots[i]+"]\n>>\nendobj\n";
        }
        auto at=bytes+static_cast<long long>(extra.size());
        extra+="xref\n0 1\n0000000000 65535 f\r\n";
        for(auto [id,offset]:changes){
            char row[72];sprintf_s(row,"%d 1\n%010lld 00000 n\r\n",id,offset);extra+=row;
        }
        extra+="trailer\n<< /Size "+to_string(next)+" /Root 1 0 R /Prev "+to_string(old)+
               " >>\nstartxref\n"+to_string(at)+"\n%%EOF\n";
        DWORD written=0;
        return SetFilePointerEx(h.h,size,nullptr,FILE_BEGIN) &&
               WriteFile(h.h,extra.data(),DWORD(extra.size()),&written,nullptr) && written==extra.size();
    }
};
}
