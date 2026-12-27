#pragma once
#include <windows.h>
#include <bcrypt.h>
#include <string>
#include <string_view>

namespace integrity {
inline bool matches(std::string_view data,std::string_view expected){
    if(data.empty() || data.size()>MAXDWORD || expected.size()!=64)return false;
    BCRYPT_ALG_HANDLE alg{};
    if(BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0)return false;
    UCHAR digest[32]{};
    auto status=BCryptHash(alg,nullptr,0,reinterpret_cast<PUCHAR>(const_cast<char*>(data.data())),
                           static_cast<ULONG>(data.size()),digest,sizeof digest);
    BCryptCloseAlgorithmProvider(alg,0);
    if(status<0)return false;
    constexpr char hex[]="0123456789abcdef";
    std::string hash;
    for(auto c:digest){hash+=hex[c>>4];hash+=hex[c&15];}
    return hash==expected;
}
}
