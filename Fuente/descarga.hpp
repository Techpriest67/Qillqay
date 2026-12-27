#pragma once
#include "actualizaciones.hpp"
#include "integridad.hpp"
#include "archivos.hpp"
#include <shlobj.h>
#include <winver.h>
#include <atomic>

namespace updates {
// Only the release path constructed from a numeric tag, then GitHub's HTTPS
// asset host. Never forward credentials, cookies or arbitrary redirects.
inline constexpr wchar_t cdn[]=L"release-assets.githubusercontent.com";
inline bool assetPath(wstring_view url){
    constexpr wstring_view prefix=L"https://release-assets.githubusercontent.com/";
    return url.size()>prefix.size() && url.substr(0,prefix.size())==prefix &&
           url.find_first_of(L"\\#\r\n\t ")==wstring_view::npos && url.find(wchar_t(0))==wstring_view::npos;
}
inline bool fetch(const Release& r,std::string& body,std::atomic<int>& percent,const std::atomic<bool>& cancelled){
    if(cancelled || !r.installable() || r.bytes>maxSetup)return false;
    Connection session{WinHttpOpen(L"Qillqay-Update",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
        WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0)};
    if(!session.handle || !WinHttpSetTimeouts(session.handle,5000,6000,6000,10000))return false;
    auto url=r.url();
    auto start=GetTickCount64();
    for(int hop=0;hop<2;++hop){
        if(cancelled)return false;
        auto path=url.substr(url.find(L'/',8));
        Connection host{WinHttpConnect(session.handle,hop?cdn:L"github.com",INTERNET_DEFAULT_HTTPS_PORT,0)};
        if(!host.handle)return false;
        Connection req{WinHttpOpenRequest(host.handle,L"GET",path.c_str(),nullptr,WINHTTP_NO_REFERER,
            WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE|WINHTTP_FLAG_REFRESH|WINHTTP_FLAG_ESCAPE_DISABLE)};
        DWORD disabled=WINHTTP_DISABLE_REDIRECTS|WINHTTP_DISABLE_COOKIES|WINHTTP_DISABLE_AUTHENTICATION;
        if(!req.handle || !WinHttpSetOption(req.handle,WINHTTP_OPTION_DISABLE_FEATURE,&disabled,sizeof disabled) ||
           !WinHttpSendRequest(req.handle,WINHTTP_NO_ADDITIONAL_HEADERS,0,WINHTTP_NO_REQUEST_DATA,0,0,0) ||
           !WinHttpReceiveResponse(req.handle,nullptr))return false;
        DWORD status=0,len=sizeof status;
        if(!WinHttpQueryHeaders(req.handle,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,
            WINHTTP_HEADER_NAME_BY_INDEX,&status,&len,WINHTTP_NO_HEADER_INDEX))return false;
        if(!hop && (status==302 || status==307)){
            wchar_t location[8192]{};len=sizeof location;
            if(!WinHttpQueryHeaders(req.handle,WINHTTP_QUERY_LOCATION,WINHTTP_HEADER_NAME_BY_INDEX,
                location,&len,WINHTTP_NO_HEADER_INDEX) || !assetPath({location,len/sizeof(wchar_t)}))return false;
            url.assign(location,len/sizeof(wchar_t));continue;
        }
        if(status!=200)return false;
        body.clear();body.reserve(r.bytes);
        char buf[16384];DWORD n=0;
        do{
            if(cancelled || GetTickCount64()-start>120000 || !WinHttpReadData(req.handle,buf,sizeof buf,&n) ||
               body.size()+n>r.bytes)return false;
            body.append(buf,n);
            percent=int(100*body.size()/r.bytes);
        }while(n);
        return body.size()==r.bytes && integrity::matches(body,r.sha256);
    }
    return false;
}
inline wstring folder(REFKNOWNFOLDERID id){
    PWSTR name=nullptr;
    if(FAILED(SHGetKnownFolderPath(id,0,nullptr,&name)))return {};
    wstring path=name;CoTaskMemFree(name);return path;
}
inline bool matchesVersion(const wstring& path,Rank expected){
    DWORD unused=0,size=GetFileVersionInfoSizeW(path.c_str(),&unused);
    if(!size || size>1024*1024)return false;
    std::vector<BYTE> data(size);
    VS_FIXEDFILEINFO* info=nullptr;UINT bytes=0;
    if(!GetFileVersionInfoW(path.c_str(),0,size,data.data()) ||
       !VerQueryValueW(data.data(),L"\\",reinterpret_cast<void**>(&info),&bytes) ||
       bytes<sizeof *info || info->dwSignature!=VS_FFI_SIGNATURE)return false;
    return (Rank(HIWORD(info->dwProductVersionMS))*part+LOWORD(info->dwProductVersionMS))*part+
        HIWORD(info->dwProductVersionLS)==expected && LOWORD(info->dwProductVersionLS)==0;
}
struct Package {
    wstring directory,path;
    files::Handle parent,file;
    ~Package(){
        file.close();
        if(!path.empty())DeleteFileW(path.c_str());
        parent.close();
        if(!directory.empty())RemoveDirectoryW(directory.c_str());
    }
    bool stage(const Release& r,const std::string& data){
        if(!r.installable() || r.bytes!=data.size() || !integrity::matches(data,r.sha256))return false;
        GUID id{};wchar_t name[40]{};
        auto base=folder(FOLDERID_LocalAppData);
        if(base.empty() || FAILED(CoCreateGuid(&id)) || !StringFromGUID2(id,name,40))return false;
        auto dir=base+L"\\Qillqay-Update-"+name;
        if(!CreateDirectoryW(dir.c_str(),nullptr))return false;
        directory=dir;
        parent.h=CreateFileW(dir.c_str(),FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,
            FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
        BY_HANDLE_FILE_INFORMATION info{};
        if(!GetFileInformationByHandle(parent.h,&info) || (info.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT))return false;
        auto output=dir+L"\\Qillqay-"+version(r.number)+L"-Setup-x64.exe";
        files::Handle out{CreateFileW(output.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr)};
        if(out.h==INVALID_HANDLE_VALUE)return false;
        path=output;
        DWORD n=0;
        if(!WriteFile(out.h,data.data(),r.bytes,&n,nullptr) || n!=r.bytes)return false;
        out.close();
        // Let Windows apply the user's attachment policy to the Internet download.
        ComPtr<IAttachmentExecute> attachment;
        if(FAILED(CoCreateInstance(CLSID_AttachmentServices,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&attachment))) ||
           FAILED(attachment->SetLocalPath(path.c_str())) || FAILED(attachment->SetSource(r.url().c_str())) ||
           attachment->Save()!=S_OK)return false;
        attachment.Reset();
        // Recheck the saved bytes and hold a read lock through setup.
        file.h=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
        LARGE_INTEGER size{};
        if(!GetFileInformationByHandle(file.h,&info) || (info.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT) ||
           !GetFileSizeEx(file.h,&size) || size.QuadPart!=r.bytes)return false;
        std::string disk(r.bytes,0);
        return ReadFile(file.h,disk.data(),r.bytes,&n,nullptr) && n==r.bytes &&
            integrity::matches(disk,r.sha256) && matchesVersion(path,r.number);
    }
};
}
