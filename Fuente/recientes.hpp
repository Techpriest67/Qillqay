#pragma once
#include "archivos.hpp"

namespace recent {
using std::wstring;
using Paths=std::vector<wstring>;
constexpr int limit=10;
constexpr wchar_t key[]=L"Software\\Qillqay";
constexpr wchar_t value[]=L"RecentFiles";

inline Paths read(){
    Paths paths;
#ifndef QILLQAY_VALIDAR
    DWORD size=0;
    if(RegGetValueW(HKEY_CURRENT_USER,key,value,RRF_RT_REG_MULTI_SZ,nullptr,nullptr,&size)!=ERROR_SUCCESS ||
       size<4 || size%sizeof(wchar_t) || size>(limit*32768+1)*sizeof(wchar_t))return paths;
    std::vector<wchar_t> data(size/sizeof(wchar_t)+2);
    if(RegGetValueW(HKEY_CURRENT_USER,key,value,RRF_RT_REG_MULTI_SZ,nullptr,data.data(),&size)!=ERROR_SUCCESS)return paths;
    for(auto p=data.data();*p && paths.size()<limit;p+=wcslen(p)+1)paths.emplace_back(p);
#endif
    return paths;
}
inline void promote(Paths& paths,const wstring& file){
    paths.erase(std::remove_if(paths.begin(),paths.end(),[&](const wstring& p){
        return CompareStringOrdinal(p.c_str(),-1,file.c_str(),-1,TRUE)==CSTR_EQUAL;
    }),paths.end());
    paths.insert(paths.begin(),file);
    if(paths.size()>limit)paths.resize(limit);
}
// Read on demand so other windows see opens and clears without restarting.
// No file system probes here: even a disconnected drive should not delay the menu.
inline bool update(const wstring& file={}){
#ifndef QILLQAY_VALIDAR
    if(file.empty()){
        auto result=RegDeleteKeyValueW(HKEY_CURRENT_USER,key,value);
        return result==ERROR_SUCCESS || result==ERROR_FILE_NOT_FOUND;
    }
    auto paths=read();
    if(!paths.empty() && paths.front()==file)return true;
    promote(paths,file);
    wstring data;
    for(const auto& path:paths){data+=path;data+=L'\0';}
    return RegSetKeyValueW(HKEY_CURRENT_USER,key,value,REG_MULTI_SZ,data.c_str(),
                           DWORD((data.size()+1)*sizeof(wchar_t)))==ERROR_SUCCESS;
#else
    (void)file;return true;
#endif
}
inline wstring label(const wstring& file){
    auto name=files::name(file),folder=files::dir(file);
    if(name.size()>52)name=name.substr(0,28)+L"…"+name.substr(name.size()-20);
    if(folder.size()>44)folder=L"…"+folder.substr(folder.size()-43);
    wstring out;
    for(auto c:name+L"    ·    "+folder){
        if(c==L'&')out+=L'&';
        out+=c<32?L' ':c;
    }
    return out;
}
}
