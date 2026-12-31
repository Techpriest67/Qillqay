#pragma once
inline bool copyTextToClipboard(const wstring& data){
    auto size=(data.size()+1)*sizeof(wchar_t);
    HGLOBAL block=GlobalAlloc(GMEM_MOVEABLE,size);
    if(auto ptr=GlobalLock(block)){
        memcpy(ptr,data.c_str(),size);GlobalUnlock(block);
        if(OpenClipboard(win)){
            bool ok=EmptyClipboard() && SetClipboardData(CF_UNICODETEXT,block);
            CloseClipboard();if(ok)return true;
        }
    }
    GlobalFree(block);MessageBeep(MB_ICONWARNING);return false;
}

// A generated image block is part of the saved Markdown, but replacing it in
// the editable RichEdit buffer would duplicate it on save and change every
// caret and undo offset. Page through the actual bytes in a read-only pane.
namespace sourceTail {
constexpr int chunk=32768;
struct Panel {
    HWND text{},label{},back{},next{},copy{};
    int offset=0;
    wstring newline;
    vector<wstring> ids;
    const Document* owner=nullptr;
    std::string fresh;
    portable::Bytes bytes(const Document& file)const{
        if(!file.footer.empty() && file.savedImages==ids)return file.footer;
        return fresh;
    }
    void create(){
        auto control=[](LPCWSTR cls,DWORD style){
            return CreateWindowExW(0,cls,L"",WS_CHILD|style,0,0,0,0,win,nullptr,instance,nullptr);
        };
        text=control(MSFTEDIT_CLASS,ES_MULTILINE|ES_READONLY|WS_VSCROLL|ES_AUTOVSCROLL|ES_NOHIDESEL);
        send(text,EM_EXLIMITTEXT,0,chunk+8);
        label=control(L"STATIC",SS_CENTERIMAGE|SS_NOPREFIX);
        back=control(L"BUTTON",BS_PUSHBUTTON);next=control(L"BUTTON",BS_PUSHBUTTON);
        copy=control(L"BUTTON",BS_PUSHBUTTON);
        SetWindowTextW(back,L"‹");SetWindowTextW(next,L"›");
    }
    void page(const Document& file){
        auto bytesView=bytes(file);
        int total=int(bytesView.size());
        offset=clamp(offset,0,max(0,(total-1)/chunk*chunk));
        auto part=bytesView.substr(offset,chunk);
        wstring view(part.begin(),part.end());
        SetWindowTextW(text,view.c_str());
        send(text,EM_SETBKGNDCOLOR,0,pal.code);
        CHARFORMAT2W style{};style.cbSize=sizeof style;
        style.dwMask=CFM_SIZE|CFM_FACE|CFM_COLOR;
        style.yHeight=180;style.crTextColor=pal.muted;
        wcscpy_s(style.szFaceName,L"Consolas");
        ptr(text,EM_SETCHARFORMAT,SCF_ALL,&style);
        auto caption=wstring(L"  Base64  ·  ")+tx(L"Solo lectura",L"Read only",L"Ñawinchaylla");
        if(total>chunk)caption+=L"   "+to_wstring(1+offset/chunk)+L" / "+to_wstring((total+chunk-1)/chunk);
        SetWindowTextW(label,caption.c_str());
        SetWindowTextW(copy,tx(L"Copiar .md",L"Copy .md",L".md kikinchay"));
        EnableWindow(back,offset>0);EnableWindow(next,offset+chunk<total);
    }
    void reset(){
        if(!owner)return;
        owner=nullptr;ids.clear();offset=0;std::string().swap(fresh);
        SetWindowTextW(text,L"");
        for(auto h:{text,label,back,next,copy})ShowWindow(h,SW_HIDE);
    }
    bool sync(const Document* file){
        auto keys=file?portable::referenced(*file):vector<wstring>{};
        bool before=owner!=nullptr;
        if(keys.empty()){reset();return before;}
        if(owner!=file || keys!=ids || newline!=file->format.newline){
            reset();owner=file;ids=std::move(keys);newline=file->format.newline;
            if(!text)create();
            if(bytes(*file).empty() && !portable::addDefinitions(*file,ids,fresh)){reset();return before;}
            page(*file);
            return true;
        }else if(bytes(*file).empty()){
            // A background save can temporarily own the snapshot.
            if(!portable::addDefinitions(*file,ids,fresh)){reset();return before;}
        }
        return false;
    }
    int place(int x,int y,int width,int height){
        if(!owner)return height;
        int extent=min(px(124),height/3),top=y+height-extent,bar=px(25),arrow=px(27),btn=px(95);
        auto move=[&](HWND h,int xx,int yy,int w,int ht){
            if(h!=text)send(h,WM_SETFONT,WPARAM(smallFont),FALSE);
            SetWindowPos(h,nullptr,xx,yy,max(1,w),max(1,ht),SWP_NOACTIVATE|SWP_NOZORDER|SWP_SHOWWINDOW);
        };
        int controls=x+width-btn-2*arrow;
        move(label,x,top,controls-x,bar);move(back,controls,top,arrow,bar);
        move(next,controls+arrow,top,arrow,bar);move(copy,x+width-btn,top,btn,bar);
        move(text,x,top+bar,width,extent-bar);
        return height-extent;
    }
    bool command(HWND h,const Document* file){
        if(!owner || owner!=file || (h!=copy && h!=back && h!=next))return false;
        if(h!=copy){offset+=h==next?chunk:-chunk;page(*file);return true;}
        // Only a direct click requests the full source on the clipboard.
        auto tail=bytes(*file);
        if(tail.empty() && portable::addDefinitions(*file,ids,fresh))tail=fresh;
        wstring data;
        data.reserve(file->raw.size()+tail.size());
        if(!files::expandLines(file->raw,data,file->format)){MessageBeep(MB_ICONWARNING);return true;}
        data.append(tail.begin(),tail.end());
        copyTextToClipboard(data);return true;
    }
} panels[2];
const Document* source(int index){
    if(active<0)return nullptr;
    if(sidePane.open() && index!=int(sidePane.right))return sidePane.mode==Source?&sidePane.file():nullptr;
    return doc().mode==Source && (sidePane.open() || index==0)?&doc():nullptr;
}
void refresh(){
    bool changed=false;
    for(int i:{0,1})changed|=panels[i].sync(source(i));
    if(changed)layout();
}
}
