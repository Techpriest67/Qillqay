#define QILLQAY_EXPORT
#include "qillqay_plugin.h"
#include <string>
static const QillqayHost* api;
static const wchar_t* WINAPI label(uint32_t){
    return *api->language()=='q'?L"Hatun sananpaman":lstrcmpW(api->language(),L"en")==0?L"Uppercase selection":L"Selección a mayúsculas";
}
static void WINAPI run(uint32_t){
    uint32_t first=0,last=0;
    api->selection(&first,&last);
    if(first==last){
        MessageBoxW(api->window,*api->language()=='q'?L"Qillqata akllay.":lstrcmpW(api->language(),L"en")==0?L"Select text first.":L"Selecciona un texto primero.",L"Qillqay",MB_OK);
        return;
    }
    std::wstring text(api->read(nullptr,0),0);
    if(api->read(text.data(),uint32_t(text.size()))!=text.size() || last>=text.size())return;
    auto sub=text.substr(first,last-first);
    CharUpperBuffW(sub.data(),DWORD(sub.size()));
    api->replace(first,last,sub.c_str());
}
extern "C" __declspec(dllexport) const QillqayPlugin* WINAPI QillqayPluginInit(const QillqayHost* h){
    if(!h || h->version!=QILLQAY_ABI_VERSION || h->size<sizeof(QillqayHost))return nullptr;
    api=h;
    static QillqayPlugin plugin{1,sizeof(QillqayPlugin),L"Aa",1,label,run,nullptr};
    return &plugin;
}
