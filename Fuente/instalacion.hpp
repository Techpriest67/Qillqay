#pragma once
#include "descarga.hpp"
#include "reinicio.hpp"

namespace updates {
enum class Step { Download,Permission,Setup,Restart,Done,Cancelled,Failed };
struct Install {
    Release target;
    Package package;
    std::atomic<int> percent{0};
    tabmove::Handle workerThread,installer;
    restart::Transfer session;
    Step step=Step::Download;
    bool verified=false;
    std::atomic<bool> cancel{false};
    LPCWSTR problem=nullptr;
    ~Install(){
        if(workerThread.value)WaitForSingleObject(workerThread.value,INFINITE);
    }
    static DWORD WINAPI download(void* context){
        auto& job=*static_cast<Install*>(context);
        try{
            // The earlier window notification is only a prompt. Never accept
            // a URL, executable, digest or changed release from window messages.
            auto release=check();
            // Windows Attachment Services requires an STA. check() has
            // already released its WinRT apartment at this point.
            Microsoft::WRL::Wrappers::RoInitializeWrapper runtime(RO_INIT_SINGLETHREADED);
            if(FAILED(runtime))return 1;
            std::string data;
            job.verified=release.installable() && release.number==job.target.number &&
                release.number>rank(current) && release.preview==job.target.preview &&
                fetch(release,data,job.percent,job.cancel) && !job.cancel && job.package.stage(release,data);
        }catch(...){return 1;}
        return 0;
    }
    void fail(LPCWSTR reason){problem=reason;step=Step::Failed;}
    void tick(HWND dialog){
        if(step==Step::Download){
            SendMessageW(dialog,TDM_SET_PROGRESS_BAR_POS,percent.load(),0);
            if(workerThread.value && WaitForSingleObject(workerThread.value,0)==WAIT_TIMEOUT)return;
            if(cancel){step=Step::Cancelled;return;}
            if(!verified)return fail(tx(L"No se pudo descargar o verificar el instalador. Vuelve a buscar actualizaciones.",
                L"Could not download or verify the installer. Check for updates again.",L"Manam churanata uraykachiyta utaq chiqaqchayta atikunchu. Yapamanta musuqchayta maskhay."));
            step=Step::Permission;
            SendMessageW(dialog,TDM_ENABLE_BUTTON,IDCANCEL,FALSE);
            ptr(dialog,TDM_SET_ELEMENT_TEXT,TDE_MAIN_INSTRUCTION,tx(L"Instalando Qillqay…",L"Installing Qillqay…",L"Qillqayta churachkan…"));
            SendMessageW(dialog,TDM_SET_MARQUEE_PROGRESS_BAR,TRUE,0);
            SendMessageW(dialog,TDM_SET_PROGRESS_BAR_MARQUEE,TRUE,30);
            // Snapshot before making any changes to the installation. A failed
            // transfer must never close the editor or force a draft onto disk.
            try{
                if(!session.capture(target.number))throw tabmove::BadPayload{};
            }catch(...){
                return fail(tx(L"No se pudieron preparar todas las pestañas. No se inició la instalación.",
                    L"Could not prepare all tabs. Setup did not start.",L"Manam llapan raphikunata wakichiyta atikunchu. Churayqa manam qallarirqanchu."));
            }
            SHELLEXECUTEINFOW setup{sizeof setup};
            setup.fMask=SEE_MASK_NOCLOSEPROCESS|SEE_MASK_NOASYNC;
            setup.hwnd=dialog;setup.lpVerb=L"runas";setup.lpFile=package.path.c_str();
            setup.lpParameters=L"/S /INAPP /NODESKTOP";setup.lpDirectory=package.directory.c_str();
            setup.nShow=SW_SHOWNORMAL;
            if(!ShellExecuteExW(&setup) || !setup.hProcess){
                if(GetLastError()==ERROR_CANCELLED){step=Step::Cancelled;return;}
                return fail(tx(L"Windows no pudo iniciar el instalador.",L"Windows could not start setup.",L"Windows manam churayta qallariyta atinchu."));
            }
            installer.value=setup.hProcess;step=Step::Setup;
        }else if(step==Step::Setup){
            if(WaitForSingleObject(installer.value,0)==WAIT_TIMEOUT)return;
            DWORD code=1;
            if(!GetExitCodeProcess(installer.value,&code) || code!=0)
                return fail(tx(L"No se completó la instalación. Tus pestañas siguen abiertas.",
                    L"Setup did not finish. Your tabs are still open.",L"Manam churayqa tukukunchu. Raphikunaqa kichasqaraqmi."));
            auto base=folder(FOLDERID_ProgramFilesX64);
            auto app=base+L"\\Qillqay\\Qillqay.exe";
            if(!base.empty() && matchesVersion(app,target.number) && session.launch(app)){
                step=Step::Restart;
                ptr(dialog,TDM_SET_ELEMENT_TEXT,TDE_MAIN_INSTRUCTION,tx(L"Restaurando pestañas…",L"Restoring tabs…",L"Raphikunata kichachkan…"));
                return;
            }
            restartError();
        }else if(step==Step::Restart){
            auto state=session.poll();
            if(state==restart::accepted)step=Step::Done;
            else if(state==restart::aborted)restartError();
        }
    }
    void restartError(){
        fail(tx(L"Se instaló la actualización, pero no se pudieron restaurar las pestañas. Guarda tu trabajo antes de reiniciar manualmente.",
            L"The update installed but tabs could not be restored. Save your work before restarting manually.",
            L"Qillqayqa churasqañam. Manam raphikunata kichayta atikunchu. Manaraq yapamanta kichaspa qillqaykita waqaychay."));
    }
    static HRESULT CALLBACK callback(HWND dialog,UINT notice,WPARAM,LPARAM,LONG_PTR data){
        auto& job=*reinterpret_cast<Install*>(data);
        if(notice==TDN_BUTTON_CLICKED){
            if(job.step==Step::Download && !job.cancel.exchange(true)){
                ptr(dialog,TDM_SET_ELEMENT_TEXT,TDE_MAIN_INSTRUCTION,tx(L"Cancelando…",L"Cancelling…",L"Sayachichkan…"));
            }
            return job.step==Step::Done || job.step==Step::Cancelled || job.step==Step::Failed?S_OK:S_FALSE;
        }
        if(notice==TDN_TIMER && job.step!=Step::Permission){
            try{job.tick(dialog);}catch(...){job.fail(tx(L"No se pudo actualizar Qillqay.",L"Could not update Qillqay.",L"Manam Qillqayta musuqchayta atikunchu."));}
            if(job.step==Step::Done || job.step==Step::Cancelled || job.step==Step::Failed){
                SendMessageW(dialog,TDM_ENABLE_BUTTON,IDCANCEL,TRUE);
                SendMessageW(dialog,TDM_CLICK_BUTTON,IDCANCEL,0);
            }
        }
        return S_OK;
    }
};
inline void install(const Release& target){
    if(installing || target.number<=rank(current))return;
    if(!ready || composing || busy || pdf::thread || spelling::pendingJob || tabmove::receiving ||
       tabmove::outgoing.target || tabmove::drag.file || !shellopen::pendingFiles.empty() || shellopen::opening){
        alert(tx(L"Espera a que termine la operación actual y vuelve a buscar actualizaciones.",
            L"Wait for the current operation to finish, then check again.",L"Tukukuptin yapamanta maskhay."));return;
    }
    installing=true;
    KillTimer(win,updateTimer);
    collectSave(true);
    if(sidePane.open())settlePane();else remember();
    Install job;job.target=target;
    TASKDIALOGCONFIG config{};config.cbSize=sizeof config;config.hwndParent=win;
    config.dwFlags=TDF_CALLBACK_TIMER|TDF_SHOW_PROGRESS_BAR|TDF_POSITION_RELATIVE_TO_WINDOW;
    config.dwCommonButtons=TDCBF_CANCEL_BUTTON;
    config.pszWindowTitle=L"Qillqay";
    config.pszMainInstruction=tx(L"Descargando y verificando la actualización…",L"Downloading and verifying update…",L"Musuq Qillqayta uraykachichkan, chiqaqchachkan…");
    config.pfCallback=Install::callback;config.lpCallbackData=reinterpret_cast<LONG_PTR>(&job);
    job.workerThread.value=CreateThread(nullptr,0,Install::download,&job,0,nullptr);
    if(!job.workerThread.value || FAILED(TaskDialogIndirect(&config,nullptr,nullptr,nullptr)))
        job.fail(tx(L"No se pudo iniciar la actualización.",L"Could not start the update.",L"Manam musuqchayta qallariyta atikunchu."));
    if(job.step==Step::Done){DestroyWindow(win);return;}
    installing=false;schedule();
    if(job.problem)alert(job.problem);
}
}
