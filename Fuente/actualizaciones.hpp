#pragma once
#include <windows.h>
#include <winhttp.h>
#include <windows.data.json.h>
#include <wrl/client.h>
#include <wrl/wrappers/corewrappers.h>
#include <string>
#include <string_view>

// No account, local paths or document data are sent to GitHub.
namespace updates {
using Microsoft::WRL::ComPtr;
using Microsoft::WRL::Wrappers::HString;
using Microsoft::WRL::Wrappers::HStringReference;
using std::wstring;
using std::wstring_view;
namespace json=ABI::Windows::Data::Json;
inline constexpr wchar_t current[]=L"0.27.8";
inline constexpr wchar_t downloads[]=L"https://github.com/Techpriest67/Qillqay/releases/download/v";
using Rank=unsigned long long;
constexpr Rank part=100000;
constexpr Rank rank(wstring_view s){
    Rank n=0;
    for(int i=0;i<3;++i){
        size_t count=0;
        Rank value=0;
        while(count<s.size() && s[count]>=L'0' && s[count]<=L'9'){
            if(count==5 || (count && s[0]==L'0'))return 0;
            value=value*10+(s[count++]-L'0');
        }
        if(!count)return 0;
        n=n*part+value;
        s.remove_prefix(count);
        if(i<2){
            if(s.empty() || s.front()!=L'.')return 0;
            s.remove_prefix(1);
        }
    }
    return s.empty()?n:0;
}
static_assert(rank(current)>0);
inline wstring version(Rank n){
    return std::to_wstring(n/part/part)+L"."+std::to_wstring(n/part%part)+L"."+std::to_wstring(n%part);
}
struct Release {
    Rank number=0;
    bool zip=false,preview=false;
    DWORD bytes=0;
    std::string sha256{};
    bool installable()const{return number && !zip && bytes && sha256.size()==64;}
    explicit operator bool() const {return number!=0;}
    wstring url()const{
        auto v=version(number);
        return downloads+v+L"/Qillqay-"+v+(zip?L"-windows-x64.zip":L"-Setup-x64.exe");
    }
};
constexpr DWORD maxSetup=32*1024*1024;
inline void metadata(Release& asset,double bytes,wstring_view digest){
    if(!(bytes>0 && bytes<=maxSetup) || bytes!=DWORD(bytes) || digest.size()!=71 ||
       digest.substr(0,7)!=L"sha256:" || digest.substr(7).find_first_not_of(L"0123456789abcdef")!=wstring_view::npos)return;
    asset.bytes=DWORD(bytes);
    for(auto c:digest.substr(7))asset.sha256.push_back(char(c));
}
inline wstring field(json::IJsonObject* obj,const wchar_t* name){
    HString s;
    if(FAILED(obj->GetNamedString(HStringReference(name).Get(),s.GetAddressOf())))return {};
    unsigned len=0;auto str=s.GetRawBuffer(&len);
    return len?wstring(str,len):wstring{};
}
inline bool count(json::IJsonArray* array,UINT32& size){
    ComPtr<ABI::Windows::Foundation::Collections::IVector<json::IJsonValue*>> vec;
    return SUCCEEDED(array->QueryInterface(IID_PPV_ARGS(&vec))) && SUCCEEDED(vec->get_Size(&size));
}
// Keep the same numeric version and asset selection rules as docs/download.js.
// The URL is constructed from validated numeric fields, never opened from JSON.
inline Release newest(wstring_view body){
    ComPtr<json::IJsonValueStatics> factory;
    ComPtr<json::IJsonValue> root;
    ComPtr<json::IJsonArray> list;
    HString text;
    UINT32 size=0;
    if(FAILED(RoGetActivationFactory(HStringReference(L"Windows.Data.Json.JsonValue").Get(),IID_PPV_ARGS(&factory))) ||
       FAILED(text.Set(body.data(),static_cast<UINT32>(body.size()))) ||
       FAILED(factory->Parse(text.Get(),&root)) || FAILED(root->GetArray(&list)) ||
       !count(list.Get(),size) || size>100)return {};
    Release best;
    for(UINT32 i=0;i<size;++i){
        ComPtr<json::IJsonObject> row;
        ComPtr<json::IJsonArray> assets;
        UINT32 files=0;
        boolean draft=true,preview=false;
        if(FAILED(list->GetObjectAt(i,&row)) ||
           FAILED(row->GetNamedBoolean(HStringReference(L"draft").Get(),&draft)) || draft ||
           FAILED(row->GetNamedBoolean(HStringReference(L"prerelease").Get(),&preview)) ||
           field(row.Get(),L"published_at").empty())continue;
        auto tag=field(row.Get(),L"tag_name");
        auto number=tag.empty() || tag.front()!=L'v'?0:rank(wstring_view(tag).substr(1));
        if(number<=best.number || FAILED(row->GetNamedArray(HStringReference(L"assets").Get(),&assets)) ||
           !count(assets.Get(),files) || files>500)continue;
        Release setup{number,false,preview!=0},zip{number,true,preview!=0};
        for(UINT32 j=0;j<files;++j){
            ComPtr<json::IJsonObject> asset;
            double bytes=0;
            if(FAILED(assets->GetObjectAt(j,&asset)) || field(asset.Get(),L"state")!=L"uploaded" ||
               FAILED(asset->GetNamedNumber(HStringReference(L"size").Get(),&bytes)) || bytes<=0)continue;
            auto url=field(asset.Get(),L"browser_download_url");
            if(url==setup.url()){
                metadata(setup,bytes,field(asset.Get(),L"digest"));
                best=setup;break;
            }
            if(url==zip.url())best=zip;
        }
    }
    return best;
}
struct Connection {
    HINTERNET handle;
    ~Connection(){if(handle)WinHttpCloseHandle(handle);}
};
inline Release check(){
    Microsoft::WRL::Wrappers::RoInitializeWrapper runtime(RO_INIT_MULTITHREADED);
    if(FAILED(runtime))return {};
    Connection session{WinHttpOpen(L"Qillqay-UpdateCheck",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
        WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0)};
    if(!session.handle || !WinHttpSetTimeouts(session.handle,5000,6000,6000,8000))return {};
    Connection host{WinHttpConnect(session.handle,L"api.github.com",INTERNET_DEFAULT_HTTPS_PORT,0)};
    if(!host.handle)return {};
    Connection req{WinHttpOpenRequest(host.handle,L"GET",L"/repos/Techpriest67/Qillqay/releases?per_page=20",
        nullptr,WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE|WINHTTP_FLAG_REFRESH)};
    DWORD disabled=WINHTTP_DISABLE_REDIRECTS|WINHTTP_DISABLE_COOKIES|WINHTTP_DISABLE_AUTHENTICATION;
    if(!req.handle || !WinHttpSetOption(req.handle,WINHTTP_OPTION_DISABLE_FEATURE,&disabled,sizeof disabled) ||
       !WinHttpSendRequest(req.handle,WINHTTP_NO_ADDITIONAL_HEADERS,0,WINHTTP_NO_REQUEST_DATA,0,0,0) ||
       !WinHttpReceiveResponse(req.handle,nullptr))return {};
    DWORD status=0,len=sizeof(status);
    if(!WinHttpQueryHeaders(req.handle,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,
        WINHTTP_HEADER_NAME_BY_INDEX,&status,&len,WINHTTP_NO_HEADER_INDEX) || status!=200)return {};
    std::string raw;
    DWORD read=0;
    char buffer[8192];
    do{
        if(!WinHttpReadData(req.handle,buffer,sizeof(buffer),&read) || raw.size()+read>2*1024*1024)return {};
        raw.append(buffer,read);
    }while(read);
    int bytes=static_cast<int>(raw.size());
    int units=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,raw.data(),bytes,nullptr,0);
    if(units<=0)return {};
    wstring body(units,0);
    if(!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,raw.data(),bytes,body.data(),units))return {};
    return newest(body);
}
}
