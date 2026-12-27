#pragma once
// The new, non-elevated editor inherits one anonymous mapping. The installer
// receives neither a handle nor filenames. Keep the original editor alive
// until the new instance has decoded and rendered the entire workspace.
namespace restart {
using tabmove::Archive;
using tabmove::BadPayload;
constexpr size_t capacity=1024ull*1024*1024;
struct Header {
    DWORD format;
    LONG state;
    size_t size;
    updates::Rank target;
};
constexpr DWORD format=0x514C5901;
constexpr LONG waiting=0,accepted=1,aborted=-1;

struct Workspace {
    decltype(docs) files;
    TabGroup panes[2];
    int current=-1,other=-1,first=0;
    bool right=false;
    void archive(Archive& a){
        auto& items=a.read?files:docs;
        a.list(items,200,[&](auto& item){
            POINT unused{};
            if(a.read)item=std::make_unique<Document>();
            a.document(*item,unused);
        });
        if(!a.read){
            current=active;other=sidePane.index;right=sidePane.right;first=firstTab;
        }
        a.number(current);a.number(other);a.flag(right);a.number(first);
        auto valid=[&](int i){return i>=0 && i<int(items.size());};
        if(!valid(current) || (other!=-1 && !valid(other)) || (other==-1 && right))throw BadPayload{};
        first=clamp(first,0,int(items.size())-1);
        if(other==-1)return;
        for(int i=0;i<2;++i){
            auto& group=a.read?panes[i]:groups[i];
            a.number(group.first);
            bool seen[200]{};
            a.list(group.tabs,200,[&](PaneTab& tab){
                a.number(tab.index);
                if(!valid(tab.index) || seen[tab.index])throw BadPayload{};
                seen[tab.index]=true;
                int mode=int(tab.mode);a.number(mode);
                if(mode!=Visual && mode!=Source && mode!=Reader)throw BadPayload{};
                if(a.read)tab.mode=Mode(mode);
                a.range(tab.sel);a.number(tab.scroll.x);a.number(tab.scroll.y);
            });
            if(group.find(i==int(right)?current:other)<0)throw BadPayload{};
            if(a.read)group.first=clamp(group.first,0,int(group.tabs.size())-1);
        }
        if(a.read)for(int i=0;i<int(items.size());++i)
            if(panes[0].find(i)<0 && panes[1].find(i)<0)throw BadPayload{};
    }
    void mount(){
        docs=std::move(files);active=current;firstTab=first;
        ready=false;busy=true;
        if(other!=-1){
            groups[0]=std::move(panes[0]);groups[1]=std::move(panes[1]);
            auto& group=groups[!right];
            const auto& tab=group.tabs[group.find(other)];
            sidePane.index=other;sidePane.right=right;
            sidePane.mode=tab.mode;sidePane.sel=tab.sel;sidePane.scroll=tab.scroll;
        }
        layout();refreshOther(true);render();
    }
};
struct Transfer {
    tabmove::Handle mapping,child;
    tabmove::ViewMap view;
    Header* header=nullptr;
    ULONGLONG launched=0;
    bool capture(updates::Rank target){
        Workspace session;
        Archive measure{nullptr,capacity,sizeof(Header)};
        session.archive(measure);
        mapping.value=CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,DWORD(measure.pos),nullptr);
        if(!mapping.value)return false;
        view.data=MapViewOfFile(mapping.value,FILE_MAP_WRITE,0,0,measure.pos);
        if(!view.data)return false;
        header=static_cast<Header*>(view.data);
        *header={format,waiting,measure.pos,target};
        Archive out{static_cast<unsigned char*>(view.data),measure.pos,sizeof(Header)};
        session.archive(out);
        return out.pos==measure.pos;
    }
    bool launch(const wstring& app){
        // Inherit only this handle, even if an editor plugin has opened others.
        SIZE_T bytes=0;
        InitializeProcThreadAttributeList(nullptr,1,0,&bytes);
        if(!bytes)return false;
        vector<BYTE> space(bytes);
        STARTUPINFOEXW startup{};startup.StartupInfo.cb=sizeof startup;
        auto list=reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(space.data());
        startup.lpAttributeList=list;
        auto cmd=L"\""+app+L"\" --restore-update "+to_wstring(reinterpret_cast<UINT_PTR>(mapping.value));
        auto dir=files::dir(app);
        if(!InitializeProcThreadAttributeList(list,1,0,&bytes))return false;
        PROCESS_INFORMATION info{};
        bool ok=SetHandleInformation(mapping.value,HANDLE_FLAG_INHERIT,HANDLE_FLAG_INHERIT) &&
            UpdateProcThreadAttribute(list,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,&mapping.value,sizeof(HANDLE),nullptr,nullptr) &&
            CreateProcessW(app.c_str(),cmd.data(),nullptr,nullptr,TRUE,EXTENDED_STARTUPINFO_PRESENT,
                nullptr,dir.c_str(),&startup.StartupInfo,&info);
        SetHandleInformation(mapping.value,HANDLE_FLAG_INHERIT,0);
        DeleteProcThreadAttributeList(list);
        if(!ok)return false;
        CloseHandle(info.hThread);child.value=info.hProcess;launched=GetTickCount64();
        AllowSetForegroundWindow(info.dwProcessId);
        return true;
    }
    LONG poll(){
        bool expired=GetTickCount64()-launched>=90000 || WaitForSingleObject(child.value,0)!=WAIT_TIMEOUT;
        LONG previous=InterlockedCompareExchange(&header->state,expired?aborted:waiting,waiting);
        return previous==waiting && expired?aborted:previous;
    }
};
inline bool decode(void* memory,size_t available,Workspace& session){
    if(available<sizeof(Header))return false;
    auto h=*static_cast<Header*>(memory);
    if(h.format!=format || h.target!=updates::rank(updates::current) || h.state!=waiting ||
       h.size>available || h.size>capacity || h.size<=sizeof(Header))return false;
    Archive in{static_cast<unsigned char*>(memory),h.size,sizeof(Header),true};
    session.archive(in);
    return in.pos==h.size;
}
inline bool restore(const wchar_t* argument){
    if(!*argument || wcsspn(argument,L"0123456789")!=wcslen(argument))return false;
    HANDLE handle=reinterpret_cast<HANDLE>(wcstoull(argument,nullptr,10));
    DWORD flags=0;
    if(!GetHandleInformation(handle,&flags) || !(flags&HANDLE_FLAG_INHERIT))return false;
    tabmove::Handle mapping{handle};
    SetHandleInformation(handle,HANDLE_FLAG_INHERIT,0);
    tabmove::ViewMap view{MapViewOfFile(handle,FILE_MAP_WRITE,0,0,0)};
    MEMORY_BASIC_INFORMATION info{};
    if(!view.data || !VirtualQuery(view.data,&info,sizeof info))return false;
    Workspace session;
    if(!decode(view.data,info.RegionSize,session))return false;
    session.mount();
    auto h=static_cast<Header*>(view.data);
    if(!ready || InterlockedCompareExchange(&h->state,accepted,waiting)!=waiting)return false;
    if(cfg.autosave)arm(saveTimer,550);
    return true;
}
}
