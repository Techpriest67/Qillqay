#pragma once
#include <type_traits>
// One process owns each top-level window. A move is an in-memory handoff.
// Neither the clipboard nor a temporary Markdown file is involved.
namespace tabmove {
constexpr UINT request=WM_APP+71,confirm=WM_APP+72,highlight=WM_APP+73;
constexpr UINT_PTR startupTimer=80;
constexpr size_t limit=320ull*1024*1024;
constexpr wchar_t windowClass[]=L"QillqayMarkdownWindow";
struct Handle {
    HANDLE value=nullptr;
    ~Handle(){if(value)CloseHandle(value);}
};
struct ViewMap {
    void* data=nullptr;
    ~ViewMap(){if(data)UnmapViewOfFile(data);}
};
inline DWORD owner(HWND w){
    DWORD pid=0;GetWindowThreadProcessId(w,&pid);return pid;
}
inline bool isEditor(HWND w){
    wchar_t name[64]{};
    return w && GetClassNameW(w,name,64) && !wcscmp(name,windowClass);
}
inline wstring executable(){
    wchar_t name[32768]{};
    DWORD size=GetModuleFileNameW(nullptr,name,32768);
    return size && size<32768?name:L"";
}
inline bool sameProgram(HWND w){
    if(!w || w==win)return false;
    Handle process{OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,owner(w))};
    wchar_t name[32768]{};DWORD size=32768;
    if(!process.value || !QueryFullProcessImageNameW(process.value,0,name,&size))return false;
    auto me=executable();
    if(!_wcsicmp(me.c_str(),name))return true;
    // Installed and portable copies may have different paths.
    std::string left,right;
    return files::read(me,left) && !left.empty() && files::read(name,right) && left==right;
}
inline bool peer(HWND w){return isEditor(w) && sameProgram(w);}
struct BadPayload {};
struct Archive {
    unsigned char* buffer=nullptr;
    size_t capacity=limit,pos=0;
    bool read=false;
    void bytes(void* data,size_t n){
        if(n>capacity-pos)throw BadPayload{};
        if(buffer && n){
            if(read)memcpy(data,buffer+pos,n);
            else memcpy(buffer+pos,data,n);
        }
        pos+=n;
    }
    template<class T> void number(T& v){
        static_assert(std::is_integral_v<T>);bytes(&v,sizeof v);
    }
    void flag(bool& f){
        BYTE n=f?1:0;number(n);
        if(n>1)throw BadPayload{};
        if(read)f=n!=0;
    }
    template<class T> void sequence(T& s,size_t maximum=limit){
        using Unit=typename T::value_type;
        size_t count=s.size();number(count);
        if(count>maximum || count>(capacity-pos)/sizeof(Unit))throw BadPayload{};
        if(read)s.resize(count);
        bytes(s.data(),count*sizeof(Unit));
    }
    template<class T,class Body> void list(vector<T>& items,size_t maximum,Body body){
        size_t n=items.size();number(n);
        if(n>maximum || n>capacity-pos)throw BadPayload{};
        if(read)items.resize(n);
        for(auto& item:items)body(item);
    }
    void range(Range& r){
        number(r.a);number(r.b);
        if(r.a<0 || r.b<r.a)throw BadPayload{};
    }
    void history(vector<Action>& stack){
        list(stack,300,[&](Action& a){
            number(a.pos);if(a.pos<0)throw BadPayload{};
            sequence(a.before);sequence(a.after);range(a.oldSel);range(a.newSel);
        });
    }
    void document(Document& d,POINT& drop){
        number(drop.x);number(drop.y);
        int mode=int(d.mode);number(mode);
        if(mode!=Visual && mode!=Reader && mode!=Source)throw BadPayload{};
        if(read)d.mode=Mode(mode);
        sequence(d.path,32768);sequence(d.raw);sequence(d.disk);sequence(d.footer);
        flag(d.format.bom);sequence(d.format.newline,2);sequence(d.format.endings);
        flag(d.dirty);flag(d.blocked);flag(d.guide);number(d.draft);
        if(d.draft<0 || d.draft>=INT_MAX)throw BadPayload{};
        range(d.sel);number(d.scroll.x);number(d.scroll.y);
        if(d.sel.b>length(d.raw) || (d.guide && d.mode!=Reader))throw BadPayload{};
        list(d.savedImages,65536,[&](wstring& name){sequence(name,32768);});
        list(d.pictures,65536,[&](Attachment& a){
            sequence(a.name,32768);sequence(a.folder,32768);sequence(a.mime,256);
            bool present=bool(a.bytes);flag(present);
            if(present){
                if(read){
                    auto image=std::make_shared<std::string>();
                    sequence(*image);a.bytes=std::move(image);
                }else{
                    size_t n=a.bytes->size();number(n);
                    if(n>capacity-pos)throw BadPayload{};
                    if(buffer && n)memcpy(buffer+pos,a.bytes->data(),n);
                    pos+=n;
                }
            }
        });
        history(d.history.undo);history(d.history.redo);number(d.history.weight);
        if(read){d.changed=GetTickCount64();d.history.grouping=false;}
    }
};

// Each offer exists just for the duration of one synchronous request. The
// sender answers the reverse challenge only for the selected target window.
struct Offer {HWND target=nullptr;LPARAM ticket=0;LRESULT key=0;};
inline Offer outgoing;
inline bool receiving=false,waiting=false;
inline wstring channel(LPARAM ticket,LRESULT key){
    return L"Local\\Qillqay.Tab.1."+to_wstring(ticket)+L"."+to_wstring(key);
}
inline LRESULT challenge(WPARAM wp,LPARAM lp){
    return outgoing.target && outgoing.target==reinterpret_cast<HWND>(wp) &&
           outgoing.ticket==lp?outgoing.key:0;
}
inline std::unique_ptr<Document> unpack(HWND source,LPARAM ticket,POINT& drop){
    if(!ticket || !peer(source))return {};
    DWORD_PTR reply=0;
    if(!SendMessageTimeoutW(source,confirm,reinterpret_cast<WPARAM>(win),ticket,
            SMTO_ABORTIFHUNG|SMTO_ERRORONEXIT,1500,&reply) || !reply)return {};
    auto name=channel(ticket,LRESULT(reply));
    Handle memory{OpenFileMappingW(FILE_MAP_READ,FALSE,name.c_str())};
    if(!memory.value)return {};
    ViewMap view{MapViewOfFile(memory.value,FILE_MAP_READ,0,0,0)};
    MEMORY_BASIC_INFORMATION info{};
    if(!view.data || !VirtualQuery(view.data,&info,sizeof info) || info.RegionSize<sizeof(size_t))return {};
    size_t size=0;memcpy(&size,view.data,sizeof size);
    if(size>limit || size<sizeof size || size>info.RegionSize)return {};
    Archive in{static_cast<unsigned char*>(view.data),size,sizeof size,true};
    auto file=std::make_unique<Document>();in.document(*file,drop);
    if(in.pos!=size)return {};
    return file;
}
enum Result : LRESULT {Failed=0,Accepted=0x514D19,Conflict=0x514D1A,Full=0x514D1B};
inline LRESULT transmit(HWND target,Document& d,POINT drop){
    if(outgoing.target || receiving || !peer(target))return Failed;
    GUID guid{};if(FAILED(CoCreateGuid(&guid)))return Failed;
    static_assert(sizeof(LPARAM)==8 && sizeof(LRESULT)==8);
    Offer offer{target};
    memcpy(&offer.ticket,&guid,8);memcpy(&offer.key,guid.Data4,8);
    if(!offer.ticket || !offer.key)return Failed;
    Archive measure;measure.pos=sizeof(size_t);measure.document(d,drop);
    auto name=channel(offer.ticket,offer.key);
    Handle memory{CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,DWORD(measure.pos),name.c_str())};
    if(!memory.value || GetLastError()==ERROR_ALREADY_EXISTS)return Failed;
    ViewMap view{MapViewOfFile(memory.value,FILE_MAP_WRITE,0,0,measure.pos)};
    if(!view.data)return Failed;
    Archive out{static_cast<unsigned char*>(view.data),measure.pos};
    out.number(measure.pos);out.document(d,drop);
    if(out.pos!=measure.pos)return Failed;
    outgoing=offer;
    DWORD_PTR response=0;
    auto ok=SendMessageTimeoutW(target,request,reinterpret_cast<WPARAM>(win),offer.ticket,
                 SMTO_ABORTIFHUNG|SMTO_ERRORONEXIT|SMTO_NOTIMEOUTIFNOTHUNG,5000,&response);
    outgoing={};
    return ok?LRESULT(response):Failed;
}
}
