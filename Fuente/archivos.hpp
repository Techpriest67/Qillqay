#pragma once
#include <windows.h>
#include <string>
#include <string_view>
#include <vector>
#include <algorithm>
namespace files {
using std::wstring;
using std::string;
constexpr int maxBytes=16*1024*1024; // text, editor and non-document reads
constexpr int maxDocumentBytes=64*1024*1024; // serialized Markdown including media
struct Format {
    bool bom=false;
    wstring newline=L"\n";
    std::vector<char> endings;
};
struct Handle {
    HANDLE h=INVALID_HANDLE_VALUE;
    ~Handle(){close();}
    void close(){if(h!=INVALID_HANDLE_VALUE){CloseHandle(h);h=INVALID_HANDLE_VALUE;}}
};
inline wstring full(const wstring& path){
    wchar_t buf[32768];DWORD n=GetFullPathNameW(path.c_str(),32768,buf,nullptr);
    return (n>0 && n<32768)?wstring(buf,n):path;
}
inline wstring name(const wstring& path){return path.substr(path.find_last_of(L"/\\")+1);}
inline wstring dir(const wstring& path){return path.substr(0,path.find_last_of(L"/\\")+1);}
inline bool read(const wstring& path,string& out,int limit=maxBytes){
    Handle f{CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr)};
    LARGE_INTEGER size{};
    if(f.h==INVALID_HANDLE_VALUE||!GetFileSizeEx(f.h,&size)||size.QuadPart>limit) return false;
    out.resize(size.LowPart);
    DWORD n=0;
    return !size.LowPart || (ReadFile(f.h,out.data(),size.LowPart,&n,nullptr) && n==size.LowPart);
}
inline wstring normalize(const wstring& in, Format* fmt=nullptr){
    wstring out;out.reserve(in.size());
    int lf=0,crlf=0,cr=0;
    for(size_t i=0;i<in.size();++i){
        wchar_t c=in[i];
        if(c=='\r'||c=='\n'){
            char type=0;
            if(c=='\r'){
                if(i+1<in.size() && in[i+1]=='\n'){++i;++crlf;type=1;}
                else {++cr;type=2;}
            }else ++lf;
            if(fmt) fmt->endings.push_back(type);
            out+='\n';
        }else out+=c;
    }
    if(fmt){
        if(crlf>lf && crlf>=cr) fmt->newline=L"\r\n";
        else if(cr>lf && cr>crlf) fmt->newline=L"\r";
        if((lf>0)+(crlf>0)+(cr>0)<=1) fmt->endings.clear();
    }
    return out;
}
inline bool decode(const string& data,wstring& out,Format& fmt){
    if(data.size()>maxBytes)return false;
    fmt=Format{};
    fmt.bom=data.compare(0,3,"\xef\xbb\xbf")==0;
    int off=fmt.bom?3:0,len=int(data.size())-off;
    if(data.find('\0')!=string::npos) return false;
    if(!len){out.clear();return true;}
    int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,data.data()+off,len,nullptr,0);
    if(!n) return false;
    wstring temp(n,0);
    if(!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,data.data()+off,len,temp.data(),n)) return false;
    out=normalize(temp,&fmt);return true;
}
inline bool expandLines(const wstring& in,wstring& temp,const Format& fmt){
    temp.clear();temp.reserve(in.size());
    size_t j=0;
    for(auto c:in){
        if(!c) return false;
        if(c=='\n'){
            if(j<fmt.endings.size()) temp+=fmt.endings[j]==1?L"\r\n":fmt.endings[j]==2?L"\r":L"\n";
            else temp+=fmt.newline;
            ++j;
        }else temp+=c;
    }
    return true;
}
inline bool encode(const wstring& in,string& out,const Format& fmt){
    wstring temp;
    if(!expandLines(in,temp,fmt))return false;
    out=fmt.bom?"\xef\xbb\xbf":"";
    if(temp.empty()) return true;
    int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,temp.data(),int(temp.size()),nullptr,0,nullptr,nullptr);
    if(n<=0 || size_t(n)+out.size()>maxBytes) return false;
    size_t offset=out.size();out.resize(offset+n);
    return WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,temp.data(),int(temp.size()),out.data()+offset,n,nullptr,nullptr)==n;
}
enum Result {Ok,Conflict,Error};
// No truncation of the original. Prepare a sibling, flush, compare, then replace.
inline bool matches(const wstring& path,std::string_view body,std::string_view tail){
    Handle f{CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,
                        OPEN_EXISTING,FILE_FLAG_SEQUENTIAL_SCAN,nullptr)};
    LARGE_INTEGER size{};
    if(f.h==INVALID_HANDLE_VALUE || !GetFileSizeEx(f.h,&size) || size.QuadPart!=LONGLONG(body.size()+tail.size()))return false;
    std::vector<char> buf((std::min)(size_t(128*1024),body.size()+tail.size()));
    for(auto part:{body,tail})while(!part.empty()){
        DWORD count=DWORD((std::min)(buf.size(),part.size())),n=0;
        if(!ReadFile(f.h,buf.data(),count,&n,nullptr) || n!=count || memcmp(buf.data(),part.data(),count))return false;
        part.remove_prefix(count);
    }
    return true;
}
inline Result save(const wstring& path,const string& data,const string* expected,
                   std::string_view tail={},std::string_view previousTail={}){
    if(data.size()+tail.size()>maxDocumentBytes) return Error;
    const wstring temp=path+L".qillqay-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64())+L".tmp";
    Handle f{CreateFileW(temp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr)};
    if(f.h==INVALID_HANDLE_VALUE) return Error;
    auto write=[&](std::string_view part){
        DWORD n=0;
        return part.empty() || (WriteFile(f.h,part.data(),DWORD(part.size()),&n,nullptr) && n==part.size());
    };
    bool ok=write(data) && write(tail) && FlushFileBuffers(f.h);
    f.close();Result result=Error;
    if(ok){
        if(expected && !matches(path,*expected,previousTail)) result=Conflict;
        else if(expected?ReplaceFileW(path.c_str(),temp.c_str(),nullptr,0,nullptr,nullptr)
                        :MoveFileExW(temp.c_str(),path.c_str(),MOVEFILE_WRITE_THROUGH)) return Ok;
        else if(!expected && (GetLastError()==ERROR_ALREADY_EXISTS || GetLastError()==ERROR_FILE_EXISTS)) result=Conflict;
    }
    DeleteFileW(temp.c_str());return result;
}
}
