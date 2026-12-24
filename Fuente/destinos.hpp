#pragma once
#include <shlwapi.h>
namespace links {
inline bool starts(const wstring& s,const wchar_t* prefix){
    return !_wcsnicmp(s.c_str(),prefix,wcslen(prefix));
}
inline wstring destination(wstring s){
    auto a=s.find_first_not_of(L" \t"),b=s.find_last_not_of(L" \t");
    if(a==wstring::npos)return {};
    s=s.substr(a,b-a+1);
    if(s[0]=='<'){
        auto end=s.find(L'>');
        if(end==wstring::npos)return {};
        s=s.substr(1,end-1);
    }else if(s.back()==L'"' || s.back()==L'\''){
        auto title=s.rfind(s.back(),s.size()-2);
        if(title!=wstring::npos && title>0 && iswspace(s[title-1]))s.resize(title-1);
    }
    wstring path;
    for(size_t i=0;i<s.size();++i){
        if(s[i]=='\\' && i+1<s.size() && (s[i+1]=='(' || s[i+1]==')' || s[i+1]==' '))++i;
        path+=s[i];
    }
    return path;
}
inline bool web(const wstring& url){
    size_t first=starts(url,L"https://")?8:starts(url,L"http://")?7:0;
    if(!first || first>=url.size() || url.find_first_of(L"\\\"<>")!=wstring::npos)return false;
    auto host=url.substr(first,url.find_first_of(L"/?#",first)-first);
    if(host.empty() || host[0]==':' || host.find(L'@')!=wstring::npos)return false;
    return std::none_of(url.begin(),url.end(),[](wchar_t c){return iswspace(c) || iswcntrl(c);});
}
inline int hexDigit(wchar_t c){
    if(c>='0' && c<='9')return c-'0';
    c=wchar_t(towlower(c));
    return c>='a' && c<='f'?c-'a'+10:-1;
}
inline wstring decode(View text){
    wstring output;
    for(size_t i=0;i<text.size();){
        std::string bytes;
        while(i+2<text.size() && text[i]=='%'){
            int h=hexDigit(text[i+1]),l=hexDigit(text[i+2]);
            if(h<0 || l<0)break;
            bytes+=char(h*16+l);i+=3;
        }
        if(bytes.empty()){output+=text[i++];continue;}
        auto offset=output.size();output.resize(offset+bytes.size());
        int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,bytes.data(),int(bytes.size()),output.data()+offset,int(bytes.size()));
        if(!n)return {};
        output.resize(offset+n);
    }
    return output;
}
inline bool absolute(View s){
    return s.size()>=3 && iswalpha(s[0]) && s[1]==':' && (s[2]=='/' || s[2]=='\\');
}
inline wstring resolve(wstring path,const wstring& document){
    bool uri=starts(path,L"file:///");
    if(uri)path.erase(0,8);
    path=decode(path);
    if(path.empty() || path[0]=='\\' || path[0]=='/' || path.find_first_of(L"<>\"|?*")!=wstring::npos ||
       std::any_of(path.begin(),path.end(),[](wchar_t c){return iswcntrl(c)!=0;}))return {};
    std::replace(path.begin(),path.end(),L'/',L'\\');
    if(!absolute(path)){
        if(uri || !absolute(document))return {};
        path=files::dir(document)+path;
    }
    if(path.find(L':',2)!=wstring::npos)return {};
    path=files::full(path);
    if(!absolute(path) || path.back()=='.' || path.back()==' ')return {};
    auto drive=GetDriveTypeW(path.substr(0,3).c_str());
    return drive==DRIVE_FIXED || drive==DRIVE_REMOVABLE?path:wstring{};
}
inline bool html(const wstring& path){
    auto dot=path.rfind(L'.');
    return dot!=wstring::npos && (!_wcsicmp(path.c_str()+dot,L".html") || !_wcsicmp(path.c_str()+dot,L".htm"));
}
// The path has already been decoded and checked as a real local HTML file.
// Keep the original query/fragment separate, including its percent escapes.
inline wstring pageUrl(const wstring& path,const wstring& suffix){
    std::string file,tail;
    if(!files::encode(path,file,{}) || !files::encode(suffix,tail,{}))return {};
    wstring url=L"file:///";
    auto append=[&](const std::string& part,bool isTail){
        constexpr wchar_t digits[]=L"0123456789ABCDEF";
        for(size_t i=0;i<part.size();++i){
            auto ch=static_cast<unsigned char>(part[i]);
            if(!isTail && ch=='\\')ch='/';
            if((ch>='a' && ch<='z') || (ch>='A' && ch<='Z') || (ch>='0' && ch<='9') ||
               View(L"-._~/:").find(ch)!=View::npos ||
               (isTail && View(L"?#@!$&'()*+,;=").find(ch)!=View::npos)){
                url+=wchar_t(ch);
            }else if(isTail && ch=='%' && i+2<part.size() &&
                     hexDigit(part[i+1])>=0 && hexDigit(part[i+2])>=0){
                url+=L'%';url+=part[i+1];url+=part[i+2];i+=2;
            }else{
                url+=L'%';url+=digits[ch>>4];url+=digits[ch&15];
            }
        }
    };
    append(file,false);append(tail,true);
    return url;
}
enum class Type {Text,External,Unsupported};
inline Type type(const wstring& path){
    auto dot=path.rfind(L'.');
    if(dot==wstring::npos)return Type::Unsupported;
    auto ext=path.substr(dot);
    for(auto& c:ext)c=wchar_t(towlower(c));
    if(ext==L".md" || ext==L".markdown" || ext==L".txt")return Type::Text;
    // Do not pass executables, scripts, shell shortcuts or arbitrary URI schemes to Windows.
    for(auto e:{L".html",L".htm",L".pdf",L".doc",L".docx",L".xlsx",L".xls",L".ppt",L".pptx",L".odt",L".ods",L".odp",
                L".csv",L".rtf",L".epub",L".png",L".jpg",L".jpeg",L".gif",L".bmp",L".webp",L".tif",
                L".tiff",L".heic",L".mp3",L".wav",L".m4a",L".flac",L".ogg",L".mp4",L".mkv",L".mov",L".webm"})
        if(ext==e)return Type::External;
    return Type::Unsupported;
}
inline wstring slug(View text){
    wstring s;
    for(auto c:text){
        if(iswalnum(c) || c=='_' || c=='-')s+=wchar_t(towlower(c));
        else if(iswspace(c) && !s.empty() && s.back()!='-')s+='-';
    }
    if(!s.empty() && s.back()=='-')s.pop_back();
    return s;
}
}
