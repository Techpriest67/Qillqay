#pragma once
#include <process.h>
#include <shobjidl.h>
#include "pdf_papel.hpp"
#include "pdf_dibujo.hpp"
// The printer, image decoder and the document used to print all belong to the
// worker. In particular, no SendMessage crosses into the editor's UI thread.
namespace pdf {
enum Result : unsigned {Success=0,Failed=1,NoPrinter=2,Conflict=3,LinkError=4};
struct Job {
    ScriptWords scriptWords;    Layout layout;
    std::shared_ptr<Proof> proof;
    Document copy;
    wstring path,title,face;
    int size=13;
    bool themed=false,keepLinks=true,numbers=false,includeComments=false;
    Palette colors{};
    WIN32_FILE_ATTRIBUTE_DATA original{};
    bool existed=false;
};
}
#include "pdf_paginas.hpp"
namespace pdf {
inline HRESULT configure(IFileSaveDialog* dialog,const wstring& title){
    COMDLG_FILTERSPEC filter{L"PDF (*.pdf)",L"*.pdf"};
    DWORD flags=0;
    HRESULT hr=dialog->GetOptions(&flags);
    if(SUCCEEDED(hr))hr=dialog->SetOptions(flags|FOS_FORCEFILESYSTEM|FOS_OVERWRITEPROMPT|FOS_PATHMUSTEXIST|FOS_NOCHANGEDIR|FOS_DONTADDTORECENT);
    if(SUCCEEDED(hr))hr=dialog->SetTitle(tx(L"Exportar a PDF",L"Export PDF",L"PDF lluqsichiy"));
    if(SUCCEEDED(hr))hr=dialog->SetFileTypes(1,&filter);
    if(SUCCEEDED(hr))hr=dialog->SetDefaultExtension(L"pdf");
    if(SUCCEEDED(hr))hr=dialog->SetFileName((title+L".pdf").c_str());
    return hr;
}
inline wstring destination(const wstring& title){
    ComPtr<IFileSaveDialog> dialog;
    ComPtr<IShellItem> result;
    HRESULT hr=CoCreateInstance(CLSID_FileSaveDialog,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&dialog));
    if(SUCCEEDED(hr))hr=configure(dialog.Get(),title);
    if(SUCCEEDED(hr))hr=dialog->Show(win);
    if(hr==HRESULT_FROM_WIN32(ERROR_CANCELLED))return {};
    if(SUCCEEDED(hr))hr=dialog->GetResult(&result);
    PWSTR path=nullptr;
    if(SUCCEEDED(hr))hr=result->GetDisplayName(SIGDN_FILESYSPATH,&path);
    if(FAILED(hr)){alert(tx(L"No se pudo elegir el destino del PDF.",L"Could not select the PDF destination.",L"Manam PDF ñanta akllayta atikunchu."));return {};}
    wstring output=path;CoTaskMemFree(path);return output;
}
inline bool complete(const wstring& file){
    files::Handle f{CreateFileW(file.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr)};
    LARGE_INTEGER length{};
    if(f.h==INVALID_HANDLE_VALUE || !GetFileSizeEx(f.h,&length) || length.QuadPart<100)return false;
    char data[1024];DWORD read=0;
    if(!ReadFile(f.h,data,5,&read,nullptr) || read!=5 || memcmp(data,"%PDF-",5))return false;
    LARGE_INTEGER offset{};offset.QuadPart=-min<LONGLONG>(length.QuadPart,1024);
    if(!SetFilePointerEx(f.h,offset,nullptr,FILE_END)||!ReadFile(f.h,data,sizeof data,&read,nullptr))return false;
    return std::string_view(data,read).find("%%EOF")!=std::string_view::npos;
}
inline Result printPages(const Job& job,const wstring& path,Proof& sheet){
    Printer printer(job.layout);
    if(!printer.dc)return NoPrinter;
    if(!job.proof){
        Content content;
        if(!Pages(printer.dc,job,sheet,content).layout())return Failed;
    }
    if(!sheet.print(printer.dc,path,job.title))return Failed;
    for(int i=0;!complete(path);++i){if(i>=200)return Failed;Sleep(50);}
    return Success;
}
}
#include "pdf_vista.hpp"
namespace pdf {
inline Result run(const Job& job){
    // Publish only a finished file and never overwrite a newly changed one.
    auto temp=job.path+L".qillqay-"+to_wstring(GetCurrentProcessId())+L"-"+to_wstring(GetTickCount64())+L".pdf";
    files::Handle guard{CreateFileW(temp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr)};
    if(guard.h==INVALID_HANDLE_VALUE)return Failed;
    guard.close();
    struct Temp {const wstring& name;~Temp(){DeleteFileW(name.c_str());}} cleanup{temp};
    Proof fresh;
    auto& sheet=job.proof?*job.proof:fresh;
    Result result=printPages(job,temp,sheet);
    if(result!=Success)return result;
    const auto& marks=sheet.marks;
    if(job.keepLinks && (!marks.append(temp,job.copy.path,job.path) || !complete(temp)))return LinkError;
    if(job.existed){
        WIN32_FILE_ATTRIBUTE_DATA data{};
        if(!GetFileAttributesExW(job.path.c_str(),GetFileExInfoStandard,&data) ||
           CompareFileTime(&data.ftLastWriteTime,&job.original.ftLastWriteTime)!=0 ||
           data.nFileSizeLow!=job.original.nFileSizeLow || data.nFileSizeHigh!=job.original.nFileSizeHigh)return Conflict;
        return ReplaceFileW(job.path.c_str(),temp.c_str(),nullptr,0,nullptr,nullptr)?Success:Failed;
    }
    if(MoveFileExW(temp.c_str(),job.path.c_str(),MOVEFILE_WRITE_THROUGH))return Success;
    return GetLastError()==ERROR_ALREADY_EXISTS?Conflict:Failed;
}
inline unsigned __stdcall worker(void* data){
    std::unique_ptr<Job> job(static_cast<Job*>(data));
    if(FAILED(OleInitialize(nullptr)))return Failed;
    Result result=Failed;
    try{result=run(*job);}catch(...){result=Failed;}
    OleUninitialize();return result;
}
inline HANDLE thread=nullptr;
inline Layout lastLayout;
inline bool remember=false;
inline bool start(std::unique_ptr<Job> job){
    if(thread)return false;
    job->existed=GetFileAttributesExW(job->path.c_str(),GetFileExInfoStandard,&job->original)!=FALSE;
    remember=bool(job->proof);lastLayout=job->layout;
    auto data=job.release();
    thread=reinterpret_cast<HANDLE>(_beginthreadex(nullptr,0,worker,data,0,nullptr));
    if(!thread){delete data;return false;}
    return true;
}
inline bool done(DWORD& result){
    if(!thread || WaitForSingleObject(thread,0)!=WAIT_OBJECT_0)return false;
    result=Failed;GetExitCodeThread(thread,&result);
    CloseHandle(thread);thread=nullptr;
    if(remember && result==Success)lastLayout.save(cfg.file);
    return true;
}
}
