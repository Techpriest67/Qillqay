#pragma once
#include "qillqay_plugin.h"
namespace plugins{
constexpr int first=5000;
constexpr UINT dispatch=WM_APP+57;
struct Loaded {wstring path; HMODULE module; const QillqayPlugin* api;};
inline vector<Loaded> list;
inline bool notifying=false;
inline bool posted[6]{};
inline DWORD mainThread=0;
// ABI 1 lets plugins retain and subclass both HWNDs for the entire session.
inline bool pinned(){return mainThread!=0;}
inline uint32_t WINAPI readDocument(wchar_t* text,uint32_t capacity){
    if(active<0 || GetCurrentThreadId()!=mainThread)return 0;
    auto& s=doc().raw;
    auto required=uint32_t(s.size()+1);
    if(text && capacity>=required)memcpy(text,s.c_str(),required*sizeof(wchar_t));
    return required;
}
inline void WINAPI range(uint32_t* a,uint32_t* b){
    if(GetCurrentThreadId()!=mainThread || active<0)return;
    remember();if(a)*a=doc().sel.a;if(b)*b=doc().sel.b;
}
inline BOOL WINAPI replace(uint32_t a,uint32_t b,LPCWSTR text){
    if(GetCurrentThreadId()!=mainThread || !text || active<0 || busy || doc().mode==Reader ||
       a>b || b>doc().raw.size() || !IsWindowEnabled(win))return FALSE;
    auto& s=doc().raw;
    if((a<s.size() && IS_LOW_SURROGATE(s[a])) || (b<s.size() && IS_LOW_SURROGATE(s[b])))return FALSE;
    auto value=files::normalize(text);
    if(s.size()-(b-a)+value.size()>files::maxBytes)return FALSE;
    remember();replaceRange({int(a),int(b)},value);return TRUE;
}
inline LPCWSTR WINAPI code(){return tx(L"es",L"en",L"qu");}
inline LPCWSTR WINAPI path(){return active>=0?doc().path.c_str():L"";}
inline void emit(int id){
    if(notifying||list.empty() || id<1||id>5)return;
    posted[id]=false;notifying=true;
    for(auto &p:list)if(p.api->event)p.api->event(id);
    notifying=false;
}
inline void notify(int id){
    if(!notifying&&!list.empty()&&!posted[id])posted[id]=PostMessageW(win,dispatch,id,0)!=FALSE;
}
inline bool loadApproved(const wstring& filename){
    if(list.size()>=64 || notifying)return false;
    for(const auto& p:list)if(!_wcsicmp(p.path.c_str(),filename.c_str()))return false;
    HMODULE mod=LoadLibraryExW(filename.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(!mod)return false;
    auto raw=GetProcAddress(mod,"QillqayPluginInit");
    if(!raw)raw=GetProcAddress(mod,legacy::pluginEntry);
    QillqayInit init=nullptr;
    memcpy(&init,&raw,sizeof init);
    static QillqayHost host{};
    if(!pinned()){
        mainThread=GetCurrentThreadId();
        displayed.parkedSource=false;
        host={1,sizeof(QillqayHost),win,editor,preview,readDocument,range,replace,code,path};
    }
    auto api=init?init(&host):nullptr;
    if(!api || api->version!=1 || api->size<sizeof(QillqayPlugin) || !api->name ||
       api->commands>64 || (api->commands && (!api->label || !api->invoke))){
        FreeLibrary(mod);
        if(list.empty())mainThread=0;
        return false;
    }
    list.push_back({filename,mod,api});
    if(api->event)api->event(Q_DOCUMENT);
    return true;
}
inline void choose(){
    auto filename=dialog(false,L"Qillqay · DLL x64\0*.dll\0",L"dll");if(filename.empty())return;
    auto ext=filename.rfind('.');
    if(ext==wstring::npos||_wcsicmp(filename.c_str()+ext,L".dll") || !images::local(filename)){
        alert(tx(L"Elige una DLL de un disco local.",L"Choose a DLL on a local disk.",L"Kaypi DLLta akllay."));return;
    }
    wstring msg=tx(L"¿Cargar este plugin nativo durante esta sesión?",L"Load this native plugin for this session?",L"Kay llamk’aypaq kay yapata kichankichu?");
    msg+=L"\n\n"+filename+L"\n\n";
    msg+=tx(L"Podrá modificar Qillqay, leer y escribir tus archivos y ejecutar código con tus permisos. Cárgalo solo si confías en su autor.",
        L"It can modify Qillqay, read and write your files and run code with your permissions. Load only if you trust the author.",
        L"Qillqayta tikrayta, qillqaykikunata ñawinchayta, qillqayta, saqiyniykiwan kamachiykunata rurayta atin. Ruraqninta iñispalla kichay.");
    if(MessageBoxW(win,msg.c_str(),L"Qillqay · Plugins",MB_YESNO|MB_DEFBUTTON2|MB_ICONWARNING)!=IDYES)return;
    if(!loadApproved(filename))alert(tx(L"No se pudo cargar. Comprueba si está activo o si admite la API 1 de Qillqay x64.",L"Load failed. Check if it is already active or supports Qillqay x64 API 1.",L"Mana kichasqachu. Qillqay x64 API 1 nisqata qhaway."));
    else{statusText=tx(L"Plugin activo",L"Plugin active",L"Yapa llamk’achkan");invalidate();}
}
inline void menus(HMENU root,int loadId,int helpId){
    auto m=menu();
    item(m,loadId,tx(L"Cargar plugin local…",L"Load local plugin…",L"Kaypi yapata kichay…"));
    item(m,helpId,tx(L"Guía de plugins",L"Plugin guide",L"Yapakunamanta"));
    if(!list.empty())divider(m);
    for(int i=0;i<int(list.size());++i){
        auto& api=*list[i].api;
        if(api.commands==0){item(m,0,api.name,true,false);continue;}
        HMENU sub=menu();
        for(uint32_t j=0;j<api.commands;++j)item(sub,first+i*64+int(j),api.label(j));
        submenu(m,sub,api.name);
    }
    submenu(root,m,L"Plugins");
}
inline void invoke(int id){
    int n=(id-first)/64;uint32_t cmd=(id-first)%64;
    if(n>=0 && n<int(list.size()) && cmd<list[n].api->commands)list[n].api->invoke(cmd);
}
// Keep native modules resident until process exit. An extension may own
// subclasses or windows whose callbacks outlive the last document.
}
