#pragma once
#include "archivos.hpp"
#include "chanka.hpp"
#include <bcrypt.h>
#include <winhttp.h>
#include <array>
#include <charconv>
#include <cwctype>
#include <iterator>
extern "C" {
#include "puff.h"
}

namespace quechua {
using std::string;
using std::wstring;
using std::string_view;
using std::wstring_view;
using std::vector;

// Only these exact SQUOIA acceptors can be installed. They are data, not plugins.
struct Model {
    const wchar_t *filename,*urlPath;
    const char* sha256;
    unsigned long bytes,expanded;
};
inline constexpr Model cusco{
    L"collao.fst",
    L"/a-rios/squoia/3f3c3c253bdb2d891889e0427790e6c972870f08/morphology/spellcheckCuzco_foma/spellcheck.fst",
    "4ab773b0b44ef12475b23755fd19c9076b2ee9a1a2f933ec163605b3a61322b4",308566,1612518
};
inline constexpr Model southern{
    L"unificado.fst",
    L"/a-rios/squoia/3f3c3c253bdb2d891889e0427790e6c972870f08/morphology/spellcheck_plugin/src/oxt/lib/foma/qhichwa.fst",
    "ec8a4d6e2b52a525af770815d753783ca111ef95c2aaa1ea3090f75cd7c9893b",391708,2050135
};
inline bool verified(const Model& model,const string& data){
    if(data.size()!=model.bytes)return false;
    BCRYPT_ALG_HANDLE alg{};
    if(BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0)return false;
    UCHAR digest[32]{};
    auto status=BCryptHash(alg,nullptr,0,reinterpret_cast<PUCHAR>(const_cast<char*>(data.data())),
                           model.bytes,digest,sizeof digest);
    BCryptCloseAlgorithmProvider(alg,0);
    if(status<0)return false;
    constexpr char hex[]="0123456789abcdef";
    string hash;
    for(auto c:digest){hash+=hex[c>>4];hash+=hex[c&15];}
    return hash==model.sha256;
}
inline bool apostrophe(wchar_t c){return c==L'\'' || c==L'’' || c==L'ʼ' || c==L'‘';}

class Lexicon {
    struct State{unsigned start;bool final;};
    struct Arc{wchar_t letter;unsigned short target;};
    vector<State> states;
    vector<Arc> arcs;
    bool chanka=false;

    // Both files are deterministic, single-tape networks. A 4-field record
    // starts a state. Subsequent 2-field records add arcs to that state.
    bool parse(string_view text){
        const auto pos=text.find("##sigma##\n");
        if(pos==string_view::npos)return false;
        text.remove_prefix(pos+10);
        auto line=[&](){
            auto n=text.find('\n');
            auto result=text.substr(0,n);
            text.remove_prefix(n==string_view::npos?text.size():n+1);
            return result;
        };
        wchar_t sigma[128]{};
        while(!text.empty()){
            auto row=line();
            if(row=="##states##")break;
            int id=0;auto end=row.data()+row.size();
            auto r=std::from_chars(row.data(),end,id);
            if(r.ec!=std::errc{} || id<1 || id>=128 || end-r.ptr<2 || *r.ptr!=' ' ||
               MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,r.ptr+1,int(end-r.ptr-1),sigma+id,1)!=1)return false;
        }
        states.reserve(29000);arcs.reserve(205000);
        while(!text.empty()){
            auto row=line();
            if(row=="-1 -1 -1 -1 -1"){
                if(states.empty())return false;
                for(auto arc:arcs)if(arc.target>=states.size())return false;
                states.push_back({unsigned(arcs.size()),false});
                return true;
            }
            int fields[4]{},n=0;
            auto p=row.data(),end=p+row.size();
            while(p<end){
                if(n==4)return false;
                auto r=std::from_chars(p,end,fields[n++]);
                if(r.ec!=std::errc{} || (r.ptr!=end && *r.ptr!=' '))return false;
                p=r.ptr+(r.ptr!=end);
            }
            if(n==4){
                if(fields[0]!=int(states.size()) || states.size()>=65535)return false;
                states.push_back({unsigned(arcs.size()),fields[3]==1});
                if(fields[1]==-1 && fields[2]==-1)continue;
            }else if(n!=2 || states.empty())return false;
            int id=fields[n==4?1:0],to=fields[n==4?2:1];
            if(id<1 || id>=128 || !sigma[id] || to<0 || to>=65535)return false;
            arcs.push_back({sigma[id],static_cast<unsigned short>(to)});
        }
        return false;
    }
    int step(int state,wchar_t c)const{
        if(state<0)return -1;
        for(unsigned i=states[state].start;i<states[state+1].start;++i)
            if(arcs[i].letter==c)return arcs[i].target;
        return -1;
    }
    // Experimental Chanka spelling: plain stops can correspond to simple,
    // aspirated or ejective stops. Keep a bounded set of possible states.
    bool chankaWord(wstring_view word)const{
        if(std::binary_search(std::begin(glossary),std::end(glossary),word,
            [](wstring_view a,wstring_view b){return a<b;}))return true;
        std::array<int,32> current{},next{};
        size_t count=1;
        for(size_t i=0;i<word.size();++i){
            auto c=word[i],after=i+1<word.size()?word[i+1]:L'\0';
            bool stop=c=='k'||c=='p'||c=='q'||c=='t'||(c=='h' && i && word[i-1]=='c');
            if(c=='\'' || (stop && after=='h'))return false;
            bool vary=stop && (after=='a'||after=='i'||after=='u');
            size_t size=0;
            auto add=[&](int state){
                if(state<0 || size==next.size())return;
                for(size_t j=0;j<size;++j)if(next[j]==state)return;
                next[size++]=state;
            };
            for(size_t j=0;j<count;++j){
                int state=step(current[j],c);
                add(state);
                if(vary){add(step(state,'h'));add(step(state,'\''));}
            }
            if(!size)return false;
            current=next;count=size;
        }
        for(size_t j=0;j<count;++j)if(states[current[j]].final)return true;
        return false;
    }
public:
    bool ready()const{return !states.empty();}
    bool load(const Model& model,const string& data,bool useChanka){
        // Check the digest before decompressing, including on every local load.
        if(!verified(model,data) || data.size()<18 || data.compare(0,4,"\x1f\x8b\x08\0",4))return false;
        string text(model.expanded,'\0');
        unsigned long bytes=model.bytes-18,out=model.expanded;
        // Pinned gzip streams have a fixed 10-byte header and 8-byte footer.
        if(puff(reinterpret_cast<unsigned char*>(text.data()),&out,
                reinterpret_cast<const unsigned char*>(data.data()+10),&bytes)!=0 ||
           out!=model.expanded || bytes!=model.bytes-18)return false;
        Lexicon candidate;
        if(!candidate.parse(text))return false;
        candidate.chanka=useChanka;
        *this=std::move(candidate);
        return true;
    }
    bool correct(wstring_view word)const{
        if(!ready() || word.empty() || word.size()>96)return true;
        wchar_t normalized[96];
        for(size_t i=0;i<word.size();++i)
            normalized[i]=apostrophe(word[i])?L'\'':wchar_t(towlower(word[i]));
        wstring_view lower(normalized,word.size());
        if(chanka)return chankaWord(lower);
        int state=0;
        for(auto c:lower){
            state=step(state,c);
            if(state<0)return false;
        }
        return states[state].final;
    }
};

struct Http {
    HINTERNET h;
    ~Http(){if(h)WinHttpCloseHandle(h);}
};
inline bool install(const Model& model,const wstring& folder){
    Http session{WinHttpOpen(L"Qillqay dictionary installer",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                             WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0)};
    if(!session.h || !WinHttpSetTimeouts(session.h,10000,10000,15000,15000))return false;
    Http server{WinHttpConnect(session.h,L"raw.githubusercontent.com",INTERNET_DEFAULT_HTTPS_PORT,0)};
    if(!server.h)return false;
    Http req{WinHttpOpenRequest(server.h,L"GET",model.urlPath,nullptr,WINHTTP_NO_REFERER,
                                WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE)};
    DWORD disabled=WINHTTP_DISABLE_REDIRECTS|WINHTTP_DISABLE_COOKIES;
    if(!req.h || !WinHttpSetOption(req.h,WINHTTP_OPTION_DISABLE_FEATURE,&disabled,sizeof disabled) ||
       !WinHttpSendRequest(req.h,WINHTTP_NO_ADDITIONAL_HEADERS,0,WINHTTP_NO_REQUEST_DATA,0,0,0) ||
       !WinHttpReceiveResponse(req.h,nullptr))return false;
    DWORD status=0,len=sizeof status;
    if(!WinHttpQueryHeaders(req.h,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,
                            nullptr,&status,&len,nullptr) || status!=200)return false;
    string data;
    char buffer[16384];
    for(;;){
        DWORD count=0;
        if(!WinHttpReadData(req.h,buffer,sizeof buffer,&count) || data.size()+count>model.bytes)return false;
        if(!count)break;
        data.append(buffer,count);
    }
    if(!verified(model,data) || folder.empty())return false;
    if(!CreateDirectoryW(folder.c_str(),nullptr) && GetLastError()!=ERROR_ALREADY_EXISTS)return false;
    auto path=folder+model.filename;
    string prior;
    if(files::read(path,prior,1024*1024))return data==prior || files::save(path,data,&prior)==files::Ok;
    return files::save(path,data,nullptr)==files::Ok;
}
}
