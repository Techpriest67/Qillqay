#pragma once

// Get the actual locale. Windows can silently substitute another region.
bool language(LPCWSTR lang){
    ComPtr<ISpellCheckerFactory> factory;
    ComPtr<ISpellChecker> candidate;
    if(FAILED(CoCreateInstance(__uuidof(SpellCheckerFactory),nullptr,CLSCTX_INPROC_SERVER|CLSCTX_LOCAL_SERVER,IID_PPV_ARGS(&factory))) ||
       FAILED(factory->CreateSpellChecker(lang,&candidate)) || !candidate)return false;
    LPWSTR raw=nullptr;
    if(FAILED(candidate->get_LanguageTag(&raw)) || !raw)return false;
    wstring tag=raw;CoTaskMemFree(raw);
    if(!_wcsicmp(lang,L"es-ES") ? _wcsicmp(tag.c_str(),L"es-ES")!=0 : _wcsnicmp(tag.c_str(),L"en-",3)!=0)return false;
    speller=std::move(candidate);spellLang=tag;
    return true;
}

namespace spelling {
struct Option{int id;LPCWSTR key,es,en,qu;};
constexpr Option options[]={
    {Spanish,L"es-ES",L"Español (España)",L"Spanish (Spain)",L"Kastilla simi (España)"},
    {English,L"en",L"Inglés",L"English",L"Inglés simi"},
    {Chanka,L"quy",L"Quechua chanka (experimental)",L"Chanka Quechua (experimental)",L"Chanka qichwa (mallinapaq)"},
    {Collao,L"quz",L"Quechua Cusco-Collao",L"Cusco-Collao Quechua",L"Qusqu-Qullaw qhichwa"},
    {Unified,L"qu-south",L"Quechua sureño unificado",L"Unified Southern Quechua",southernQuechuaName}
};
inline int selected=NoSpell;
inline HANDLE pendingJob=nullptr;
inline int requested=NoSpell;
inline bool installingWindows(int id){return id==Spanish || id==English;}
inline const quechua::Model& model(int id){return id==Collao?quechua::cusco:quechua::southern;}
inline wstring folder(){return cfg.file.empty()?wstring{}:files::dir(cfg.file);}
inline LPCWSTR label(const Option& option){return tx(option.es,option.en,option.qu);}
inline void loadPersonal();
inline bool choose(int id,bool persist){
    LPCWSTR key=L"off";
    for(auto& o:options)if(o.id==id)key=o.key;
    // Replace the previous checker only when the new one is usable.
    if(id==Spanish || id==English){
        bool native=id==Spanish?language(L"es-ES"):(language(L"en-GB") || language(L"en-US"));
        if(!native){
            if(id!=Spanish || !spanish.start())return false;
            speller.Reset();
        }else spanish.reset();
        lexicon={};
    }else{
        if(id==NoSpell){
            lexicon={};spellLang.clear();
        }else{
            std::string data;
            auto& m=model(id);
            if(folder().empty() || !files::read(folder()+m.filename,data,int(m.bytes)) ||
               !lexicon.load(m,data,id==Chanka))return false;
            spellLang=id==Chanka?L"Chanka":id==Collao?L"Cusco-Collao":tx(L"Sureño",L"Southern",L"Urin");
        }
        speller.Reset();spanish.reset();
    }
    forgetSpelling();selected=id;loadPersonal();
#ifndef QILLQAY_VALIDAR
    if(persist && !cfg.file.empty()){
        CreateDirectoryW(folder().c_str(),nullptr);
        WritePrivateProfileStringW(L"Qillqay",L"Spelling",key,cfg.file.c_str());
    }
#else
    (void)persist;(void)key;
#endif
    return true;
}
inline void restore(){
    if(cfg.file.empty())return;
    wchar_t key[32]{};
    GetPrivateProfileStringW(L"Qillqay",L"Spelling",L"off",key,32,cfg.file.c_str());
    for(auto& o:options)if(!_wcsicmp(o.key,key)){choose(o.id,false);break;}
}
struct Download{
    int id;
    wstring dir;
    static DWORD WINAPI run(void* param){
        std::unique_ptr<Download> work(static_cast<Download*>(param));
        try{return quechua::install(model(work->id),work->dir)?0:1;}
        catch(...){return 1;}
    }
};
inline HANDLE windowsPackage(int id,bool local){
    wchar_t dir[MAX_PATH]{};
    auto size=GetSystemDirectoryW(dir,MAX_PATH);
    if(!size || size>=MAX_PATH)return nullptr;
    const auto program=wstring(dir)+L"\\dism.exe";
    wstring args=L"/Online /Add-Capability /CapabilityName:Language.Basic~~~";
    args+=id==Spanish?L"es-ES":L"en-GB";
    args+=L"~0.0.1.0 /Quiet /NoRestart";
    if(local)args+=L" /LimitAccess";
    SHELLEXECUTEINFOW info{};
    info.cbSize=sizeof info;info.hwnd=win;info.lpVerb=L"runas";
    info.fMask=SEE_MASK_NOCLOSEPROCESS|SEE_MASK_FLAG_NO_UI;
    info.lpFile=program.c_str();info.lpParameters=args.c_str();info.nShow=SW_HIDE;
    return ShellExecuteExW(&info)?info.hProcess:nullptr;
}
inline bool retryLocal=false;
inline void failed(int id){
    alert(installingWindows(id)?
        tx(L"Windows no pudo activar el diccionario. Revisa Windows Update y la escritura básica en Configuración → Hora e idioma. Si ya está instalada, reinicia Qillqay.",
           L"Windows could not enable spelling. Check Windows Update and Basic typing in Settings → Time & language. If installed, restart Qillqay.",
           L"Windows manam allin qillqayta hap’ichiyta atinchu. Windows Update nisqata, «Basic typing» nisqatapas qhaway. Churasqaña kaptinqa Qillqayta yapamanta kichay."):
        tx(L"No se pudo descargar, verificar o guardar el diccionario de SQUOIA. Comprueba la conexión y el espacio disponible y vuelve a elegir el idioma.",
           L"Could not download, verify or save the SQUOIA dictionary. Check your connection and available space, then select the language again.",
           L"Manam SQUOIA simi qullqata churayta atikunchu. Internetta, ch’usaq k’ititapas qhaway. Chaymanta simita yapamanta akllay."));
}
inline void start(int id){
    if(pendingJob || composing)return;
    remember();
    if(choose(id,true)){render(false);return;}
    bool windows=installingWindows(id);
    wstring question;
    for(auto& o:options)if(o.id==id)question=wstring(label(o))+L"\n\n";
    question+=windows?
        tx(L"¿Descargar la escritura básica desde Windows Update? Windows pedirá permiso de administrador. El idioma de la interfaz se mantendrá.",
           L"Download Basic typing from Windows Update? Windows will ask for administrator permission. Your display language stays the same.",
           L"¿Windows Update nisqamanta «Basic typing» nisqata uraykachinkichu? Windows kamachiqpa saqiyninta mañakunqa. Akllasqayki simiqa kikinllam kanqa."):
        tx(L"¿Descargar el diccionario de SQUOIA desde GitHub? Ocupa menos de 400 kB y funciona sin conexión. No se enviará tu texto.",
           L"Download the SQUOIA dictionary from GitHub? Under 400 kB, usable offline. Your text stays on this PC.",
           L"¿GitHub nisqamanta SQUOIA simi qullqata uraykachinkichu? 400 kB nisqamanta aswan pisim. Internet mana kaptinpas llamk’anmi. Qillqasqaykiqa kay PC nisqallapim qhipan.");
    if(MessageBoxW(win,question.c_str(),L"Qillqay",MB_YESNO|MB_ICONQUESTION)!=IDYES)return;
    retryLocal=false;
    if(windows){
        pendingJob=windowsPackage(id,false);
        if(!pendingJob && GetLastError()==ERROR_CANCELLED)return;
    }else{
        auto data=new Download{id,folder()};
        pendingJob=CreateThread(nullptr,0,Download::run,data,0,nullptr);
        if(!pendingJob)delete data;
    }
    if(!pendingJob){failed(id);return;}
    requested=id;
    arm(dictionaryTimer,250);invalidate();
}
inline void poll(){
    if(!pendingJob || composing || busy || active<0 || !IsWindowEnabled(win) ||
       WaitForSingleObject(pendingJob,0)!=WAIT_OBJECT_0)return;
    DWORD code=1;
    bool windows=installingWindows(requested);
    if(windows)GetExitCodeProcess(pendingJob,&code);else GetExitCodeThread(pendingJob,&code);
    CloseHandle(pendingJob);pendingJob=nullptr;
    // A failed Windows Update repair may have already staged the language locally.
    if(windows && !retryLocal && code==0x800f081f){
        retryLocal=true;pendingJob=windowsPackage(requested,true);
        if(pendingJob)return;
    }
    KillTimer(win,dictionaryTimer);
    remember();
    if(choose(requested,true)){
        statusText=tx(L"Diccionario instalado",L"Dictionary installed",L"Simi qullqa churasqa");render(false);
    }else if(windows && code==ERROR_SUCCESS_REBOOT_REQUIRED){
        alert(tx(L"Reinicia Windows para activar el diccionario.",L"Restart Windows to enable spelling.",L"Allin qillqayta hap’ichinapaq Windowsta yapamanta qallariy."));
    }else failed(requested);
    invalidate();
}
}
