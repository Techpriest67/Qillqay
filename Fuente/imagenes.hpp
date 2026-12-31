#pragma once
#include <wincodec.h>
#include <cmath>
#include <shlwapi.h>
#pragma comment(lib,"windowscodecs.lib")
#pragma comment(lib,"shlwapi.lib")
namespace images {
// Never fetch URLs or UNC paths. Exclude reparse points and offline placeholders.
inline bool local(const wstring& path){
    if(path.size()<3 || !iswalpha(path[0]) || path[1]!=':' || path[2]!='\\' || path.find(L':',2)!=wstring::npos)return false;
    if(GetDriveTypeW(path.substr(0,3).c_str())!=DRIVE_FIXED)return false;
    for(size_t i=3;i<=path.size();++i){
        if(i<path.size() && path[i]!='\\')continue;
        DWORD flags=GetFileAttributesW(path.substr(0,i).c_str());
        if(flags==INVALID_FILE_ATTRIBUTES || (flags&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_OFFLINE)))return false;
    }
    return true;
}
inline wstring pathFor(wstring path,const wstring& file){
    if(path.size()>1 && path.front()=='<' && path.back()=='>')path=path.substr(1,path.size()-2);
    std::replace(path.begin(),path.end(),L'/',L'\\');
    if(path.empty() || path.front()=='\\')return {};
    if(path.find(L':')==wstring::npos){
        if(file.empty())return {};
        path=files::dir(file)+path;
    }
    auto dot=path.rfind('.');
    if(dot==wstring::npos)return {};
    auto ext=path.substr(dot);
    for(auto& ch:ext)ch=wchar_t(towlower(ch));
    if(ext!=L".png" && ext!=L".jpg" && ext!=L".jpeg" && ext!=L".bmp" && ext!=L".gif")return {};
    path=files::full(path);return local(path)?path:L"";
}
// CTRL+V accepts a PNG stream or the Windows bitmap representation
// (also synthesized by Windows for DIB/DIBV5). Never keep clipboard handles.
constexpr size_t maxPng=8*1024*1024;
constexpr unsigned long long maxPixels=12000000;
inline bool dimensions(UINT w,UINT h){return w && h && 1ull*w*h<=maxPixels;}
inline bool encodeSource(IWICImagingFactory* factory,IWICBitmapSource* source,bool alpha,std::string& bytes,
                         float quality=0,bool adaptive=false){
    UINT width=0,height=0;
    if(FAILED(source->GetSize(&width,&height)) || !dimensions(width,height))return false;
    ComPtr<IStream> stream;
    ComPtr<IWICBitmapEncoder> encoder;
    ComPtr<IWICBitmapFrameEncode> frame;
    ComPtr<IPropertyBag2> options;
    WICPixelFormatGUID format=alpha && !quality?GUID_WICPixelFormat32bppBGRA:GUID_WICPixelFormat24bppBGR;
    if(FAILED(CreateStreamOnHGlobal(nullptr,TRUE,&stream)) ||
       FAILED(factory->CreateEncoder(quality>0?GUID_ContainerFormatJpeg:GUID_ContainerFormatPng,nullptr,&encoder)) ||
       FAILED(encoder->Initialize(stream.Get(),WICBitmapEncoderNoCache)) ||
       FAILED(encoder->CreateNewFrame(&frame,&options)))return false;
    if(quality>0 || adaptive){
        if(!options)return false;
        wchar_t propertyJpeg[]=L"ImageQuality",propertyPng[]=L"FilterOption";
        PROPBAG2 property{};property.pstrName=quality>0?propertyJpeg:propertyPng;
        VARIANT value{};
        if(quality>0){value.vt=VT_R4;value.fltVal=quality;}
        else{value.vt=VT_UI1;value.bVal=WICPngFilterAdaptive;}
        if(FAILED(options->Write(1,&property,&value)))return false;
    }
    if(FAILED(frame->Initialize(options.Get())) ||
       FAILED(frame->SetSize(width,height)) || FAILED(frame->SetPixelFormat(&format)) ||
       FAILED(frame->WriteSource(source,nullptr)) || FAILED(frame->Commit()) || FAILED(encoder->Commit()))return false;
    STATSTG stat{};LARGE_INTEGER origin{};ULONG read=0;
    if(FAILED(stream->Stat(&stat,STATFLAG_NONAME)) || !stat.cbSize.QuadPart || stat.cbSize.QuadPart>maxPng ||
        FAILED(stream->Seek(origin,STREAM_SEEK_SET,nullptr)))return false;
    bytes.resize(stat.cbSize.LowPart);
    return SUCCEEDED(stream->Read(bytes.data(),stat.cbSize.LowPart,&read)) && read==bytes.size();
}
inline bool inspect(IWICImagingFactory* factory,const std::string& bytes,std::string& mime,bool full=true){
    if(bytes.empty() || bytes.size()>maxPng)return false;
    // Restrict the decoder to formats the editor supports, independent of file extension.
    if(!bytes.compare(0,8,"\x89PNG\r\n\x1a\n"))mime="image/png";
    else if(!bytes.compare(0,3,"\xff\xd8\xff"))mime="image/jpeg";
    else if(!bytes.compare(0,6,"GIF87a") || !bytes.compare(0,6,"GIF89a"))mime="image/gif";
    else if(!bytes.compare(0,2,"BM"))mime="image/bmp";
    else return false;
    ComPtr<IStream> stream;ComPtr<IWICBitmapDecoder> decoder;ComPtr<IWICBitmapFrameDecode> frame;
    stream.Attach(SHCreateMemStream(reinterpret_cast<const BYTE*>(bytes.data()),UINT(bytes.size())));
    UINT w=0,h=0;
    if(!stream || FAILED(factory->CreateDecoderFromStream(stream.Get(),nullptr,WICDecodeMetadataCacheOnDemand,&decoder)) ||
       FAILED(decoder->GetFrame(0,&frame)) || FAILED(frame->GetSize(&w,&h)) || !dimensions(w,h))return false;
    if(w>32768 || h>32768)return false;
    if(!full)return true; // Decoding for display occurs once on the render path.
    // Force decoding before accepting truncated data. Retain only a scan line.
    ComPtr<IWICFormatConverter> converted;
    if(FAILED(factory->CreateFormatConverter(&converted)) ||
       FAILED(converted->Initialize(frame.Get(),GUID_WICPixelFormat32bppBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom)))return false;
    vector<BYTE> row(w*4);
    for(UINT y=0;y<h;++y){
        WICRect rect{0,int(y),int(w),1};
        if(FAILED(converted->CopyPixels(&rect,w*4,w*4,row.data())))return false;
    }
    return true;
}
inline bool validPng(IWICImagingFactory* factory,const std::string& bytes){
    std::string mime;
    return bytes.size()>=32 && !bytes.compare(0,8,"\x89PNG\r\n\x1a\n") && inspect(factory,bytes,mime);
}
// Inspect all alpha values, even when only a few pixels are transparent.
// Repeated colours are common in screenshots, icons and charts: preserve
// these as PNG in balanced mode rather than adding JPEG edges around text.
struct Traits {bool alpha=false,graphic=false;};
inline bool scan(IWICImagingFactory* factory,IWICBitmapSource* source,Traits& traits){
    UINT w=0,h=0;
    if(FAILED(source->GetSize(&w,&h)) || !dimensions(w,h) || w>32768 || h>32768)return false;
    ComPtr<IWICFormatConverter> converted;
    if(FAILED(factory->CreateFormatConverter(&converted)) ||
       FAILED(converted->Initialize(source,GUID_WICPixelFormat32bppBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom)))return false;
    vector<UINT> row(w);
    unsigned repeated=0;
    for(UINT y=0;y<h;++y){
        WICRect rect{0,int(y),int(w),1};
        if(FAILED(converted->CopyPixels(&rect,w*4,w*4,reinterpret_cast<BYTE*>(row.data()))))return false;
        for(UINT x=0;x<w;++x){
            if((row[x]>>24)!=255)traits.alpha=true;
            if(x && row[x]==row[x-1])++repeated;
        }
    }
    traits.graphic=(w*h<65536 || repeated*3>w*h);
    return true;
}
inline bool jpeg(const std::string& data){return data.compare(0,3,"\xff\xd8\xff")==0;}
inline bool compress(IWICImagingFactory* factory,IWICBitmapSource* source,Compression mode,
                     std::string& output,const std::string* original=nullptr){
    Traits traits;
    if(!scan(factory,source,traits))return false;
    UINT width=0,height=0;
    if(FAILED(source->GetSize(&width,&height)))return false;
    bool png=original && !original->compare(0,8,"\x89PNG\r\n\x1a\n");
    bool jpg=original && jpeg(*original);
    if((png || jpg) && original->size()<=maxPng)output=*original;
    else output.clear();
    if(mode==Compression::Off || (mode==Compression::Balanced && !output.empty() && output.size()<=32768))
        return !output.empty() || encodeSource(factory,source,traits.alpha,output);

    const bool compact=mode==Compression::Compact;
    const bool preferJpeg=!traits.alpha && (jpg || compact || !traits.graphic);
    ComPtr<IWICBitmapScaler> scaler;
    if(compact && max(width,height)>1600){
        const auto longest=max(width,height);
        if(SUCCEEDED(factory->CreateBitmapScaler(&scaler)) &&
           SUCCEEDED(scaler->Initialize(source,max(1u,width*1600/longest),max(1u,height*1600/longest),WICBitmapInterpolationModeFant)))
            source=scaler.Get();
    }
    auto tryEncoding=[&](float quality,bool adaptive){
        std::string next;
        if(!encodeSource(factory,source,traits.alpha,next,quality,adaptive))return;
        // Don't accept a larger file or spend quality for a negligible gain.
        if(output.empty() || (quality>0?next.size()*100<=output.size()*95:next.size()<output.size()))
            output=std::move(next);
    };
    if(!preferJpeg || (!original && traits.graphic))tryEncoding(0,true);
    if(preferJpeg)tryEncoding(compact?0.80f:0.90f,false);
    if(output.empty())tryEncoding(0,false);
    return !output.empty() && output.size()<=maxPng;
}
inline bool fromBytes(IWICImagingFactory* factory,const std::string& data,Compression mode,std::string& output){
    if(data.empty() || data.size()>maxPng)return false;
    ComPtr<IStream> stream;
    stream.Attach(SHCreateMemStream(reinterpret_cast<const BYTE*>(data.data()),UINT(data.size())));
    ComPtr<IWICBitmapDecoder> decoder;ComPtr<IWICBitmapFrameDecode> frame;
    return stream && SUCCEEDED(factory->CreateDecoderFromStream(stream.Get(),nullptr,WICDecodeMetadataCacheOnDemand,&decoder)) &&
           SUCCEEDED(decoder->GetFrame(0,&frame)) && compress(factory,frame.Get(),mode,output,&data);
}
enum class Paste {Text,Image,Failed};
inline UINT pngFormat(){static const UINT id=RegisterClipboardFormatW(L"PNG");return id;}
inline UINT pngMimeFormat(){static const UINT id=RegisterClipboardFormatW(L"image/png");return id;}
inline bool canPaste(){
    return IsClipboardFormatAvailable(CF_UNICODETEXT) || IsClipboardFormatAvailable(CF_BITMAP) ||
        IsClipboardFormatAvailable(CF_HDROP) || IsClipboardFormatAvailable(pngFormat()) || IsClipboardFormatAvailable(pngMimeFormat());
}
inline Paste clipboard(HWND w,std::string& bytes,Compression mode){
    const UINT png=pngFormat(),mime=pngMimeFormat();
    if(!IsClipboardFormatAvailable(CF_HDROP) && !IsClipboardFormatAvailable(png) && !IsClipboardFormatAvailable(mime) &&
       (IsClipboardFormatAvailable(CF_UNICODETEXT) || !IsClipboardFormatAvailable(CF_BITMAP)))return Paste::Text;
    ComPtr<IWICImagingFactory> factory;
    if(FAILED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory))) ||
       !OpenClipboard(w))return Paste::Failed;
    for(UINT kind:{png,mime}){
        auto data=GetClipboardData(kind);auto n=data?GlobalSize(data):0;
        if(!n || n>maxPng)continue;
        auto memory=static_cast<const char*>(GlobalLock(data));
        if(!memory)continue;
        std::string original(memory,n);GlobalUnlock(data);
        auto sequence=GetClipboardSequenceNumber();CloseClipboard();
        if(!original.compare(0,8,"\x89PNG\r\n\x1a\n") && fromBytes(factory.Get(),original,mode,bytes))return Paste::Image;
        if(!OpenClipboard(w))return Paste::Failed;
        if(GetClipboardSequenceNumber()!=sequence){CloseClipboard();return Paste::Failed;}
    }
    if(auto drop=static_cast<HDROP>(GetClipboardData(CF_HDROP))){
        wchar_t file[32768]{};
        bool single=DragQueryFileW(drop,0xffffffff,nullptr,0)==1 && DragQueryFileW(drop,0,file,32768)>0;
        CloseClipboard();
        auto path=single?pathFor(file,L""):wstring{};
        if(path.empty())return Paste::Text;
        std::string input;
        return files::read(path,input,int(maxPng)) && fromBytes(factory.Get(),input,mode,bytes)?Paste::Image:Paste::Failed;
    }
    // CF_BITMAP discards the alpha mask. Read explicit BGRA DIBs before
    // asking Windows for a flattened bitmap. Validate the complete layout.
    if(auto dib=GetClipboardData(CF_DIBV5)){
        auto n=GlobalSize(dib);
        auto header=static_cast<const BITMAPV5HEADER*>(GlobalLock(dib));
        ComPtr<IWICBitmap> rgba;
        if(header && n>=sizeof(*header) && header->bV5Size==sizeof(*header) &&
           header->bV5Width>0 && header->bV5Width<=32768 && header->bV5Height>=-32768 && header->bV5Height<=32768 &&
           header->bV5BitCount==32 && header->bV5Planes==1 && header->bV5Compression==BI_BITFIELDS &&
           header->bV5RedMask==0xff0000 && header->bV5GreenMask==0xff00 && header->bV5BlueMask==0xff &&
           header->bV5AlphaMask==0xff000000 && !header->bV5ClrUsed && !header->bV5ProfileSize){
            UINT width=header->bV5Width,height=abs(header->bV5Height),stride=4*width;
            if(dimensions(width,height) && n-sizeof(*header)>=stride*height){
                auto pixels=reinterpret_cast<const BYTE*>(header+1);
                bool visible=false,alpha=false;
                for(UINT i=3;i<stride*height && !(visible && alpha);i+=4){
                    visible|=pixels[i]!=0;alpha|=pixels[i]!=255;
                }
                if(visible && alpha && SUCCEEDED(factory->CreateBitmap(width,height,GUID_WICPixelFormat32bppBGRA,WICBitmapCacheOnLoad,&rgba))){
                    ComPtr<IWICBitmapLock> lock;
                    BYTE* dest=nullptr;UINT size=0,pitch=0;
                    if(FAILED(rgba->Lock(nullptr,WICBitmapLockWrite,&lock)) || FAILED(lock->GetStride(&pitch)) ||
                       FAILED(lock->GetDataPointer(&size,&dest)) || pitch<stride || size<(height-1)*pitch+stride)rgba.Reset();
                    else for(UINT y=0;y<height;++y)
                        memcpy(dest+pitch*y,pixels+stride*(header->bV5Height<0?y:height-1-y),stride);
                }
            }
        }
        if(header)GlobalUnlock(dib);
        if(rgba){CloseClipboard();return compress(factory.Get(),rgba.Get(),mode,bytes)?Paste::Image:Paste::Failed;}
    }
    auto handle=static_cast<HBITMAP>(GetClipboardData(CF_BITMAP));
    BITMAP info{};
    auto copy=handle && GetObjectW(handle,sizeof(info),&info) && dimensions(info.bmWidth,info.bmHeight)?static_cast<HBITMAP>(CopyImage(handle,IMAGE_BITMAP,0,0,LR_CREATEDIBSECTION)):nullptr;
    CloseClipboard();
    if(!copy)return Paste::Failed;
    ComPtr<IWICBitmap> source;
    bool ok=SUCCEEDED(factory->CreateBitmapFromHBITMAP(copy,nullptr,WICBitmapIgnoreAlpha,&source)) &&
            compress(factory.Get(),source.Get(),mode,bytes);
    DeleteObject(copy);
    return ok?Paste::Image:Paste::Failed;
}
inline wstring newName(bool asJpeg=false){
    GUID id{};wchar_t text[40]{};
    if(FAILED(CoCreateGuid(&id)) || !StringFromGUID2(id,text,40))return {};
    return L"imagenes/qillqay-"+wstring(text+1,36)+(asJpeg?L".jpg":L".png");
}
inline const std::string* pendingData(const Document& d,const wstring& target){
    for(const auto& image:d.pictures)if(image.name==target && image.bytes)return image.bytes.get();
    return nullptr;
}
// Keep drafts in memory. Materialize only referenced pictures at save time.
// A failed save rolls back just the new files created by that attempt.
inline files::Result saveDocument(Document& d,const wstring& path,const std::string& md,const std::string* expected,
                                 std::string_view tail={},std::string_view previousTail={}){
    const auto folder=files::dir(path);
    auto dir=folder+L"imagenes";
    vector<std::pair<wstring,const std::string*>> created;
    bool madeDir=false;
    auto fail=[&](files::Result result){
        for(const auto& item:created){
            std::string bytes;
            if(local(item.first) && files::read(item.first,bytes) && bytes==*item.second)
                DeleteFileW(item.first.c_str());
        }
        if(madeDir)RemoveDirectoryW(dir.c_str());
        return result;
    };
    // Collect managed attachments when Save As moves a previously opened
    // file. Arbitrary user-supplied local and remote links stay untouched.
    if(!d.path.empty() && _wcsicmp(files::dir(d.path).c_str(),folder.c_str())){
        for(size_t pos=0;(pos=d.raw.find(L"imagenes/",pos))!=wstring::npos;++pos){
            auto link=d.raw.substr(pos,57);
            if(link.size()!=57 || (link.substr(53)!=L".png" && link.substr(53)!=L".jpg"))continue;
            if(!pictureId(View(link).substr(9,pictureIdSize)))continue;
            if(std::none_of(d.pictures.begin(),d.pictures.end(),[&](const Attachment& a){return a.name==link;}))
                d.pictures.push_back({link,nullptr,files::dir(d.path)});
        }
    }
    for(auto& a:d.pictures){
        if(!a.mime.empty() || d.raw.find(a.name)==wstring::npos || (!a.bytes && !_wcsicmp(a.folder.c_str(),folder.c_str())))continue;
        if(!a.bytes){
            auto origin=pathFor(a.name,a.folder+L"file.md");
            auto input=std::make_shared<std::string>();
            if(origin.empty() || !files::read(origin,*input) || input->size()>maxPng)return fail(files::Error);
            a.bytes=input;
        }
        if(folder.size()<3 || !local(folder.size()==3?folder:folder.substr(0,folder.size()-1)))return fail(files::Error);
        if(CreateDirectoryW(dir.c_str(),nullptr))madeDir=true;
        else if(GetLastError()!=ERROR_ALREADY_EXISTS)return fail(files::Error);
        if(!local(dir))return fail(files::Error);
        auto target=files::full(folder+a.name);
        if(GetFileAttributesW(target.c_str())!=INVALID_FILE_ATTRIBUTES){
            std::string prior;
            if(!local(target) || !files::read(target,prior) || prior!=*a.bytes)return fail(files::Conflict);
        }else{
            auto status=files::save(target,*a.bytes,nullptr);
            if(status!=files::Ok)return fail(status);
            created.push_back({target,a.bytes.get()});
        }
    }
    auto status=files::save(path,md,expected,tail,previousTail);
    if(status!=files::Ok)return fail(status);
    for(auto& a:d.pictures)if(a.mime.empty() && a.bytes && d.raw.find(a.name)!=wstring::npos){
        a.folder=folder;a.bytes.reset();
    }
    return status;
}
inline int column(HWND w){
    RECT area{};ptr(w,EM_GETRECT,0,&area);
    return max(24,int(area.right-area.left)-6);
}
// Build the help key from the same artwork as the buttons. The image
// travels with the in-memory help tab, like the sample photograph below.
inline void guideLegend(Document& d){
    using symbols::Icon;
    struct Entry {Icon icon;LPCWSTR name;LPCWSTR text=nullptr;};
    Entry entries[]={
        {Icon::Menu,tx(L"Menú",L"Menu",L"Akllanakuna")},
        {Icon::Plus,tx(L"Nueva pestaña",L"New tab",L"Musuq raphi")},
        {Icon::Count,tx(L"Cerrar pestaña",L"Close tab",L"Raphita wichq’ay"),L"×"},
        {Icon::Split,tx(L"Dividir vista",L"Split view",L"Rakiy")},
        {Icon::Search,tx(L"Buscar",L"Find",L"Maskhay")},
        {Icon::Palette,tx(L"Elegir tema",L"Choose theme",L"Rikch’ayta akllay")},
        {cfg.dark()?Icon::Sun:Icon::Moon,tx(L"Claro / oscuro",L"Light / dark",L"K’anchay / tuta")},
        {Icon::Expand,tx(L"Concentración",L"Focus mode",L"Yuyay huñuy")},
        {Icon::Open,tx(L"Abrir",L"Open",L"Kichay")},
        {Icon::Save,tx(L"Guardar",L"Save",L"Waqaychay")},
        {Icon::Undo,tx(L"Deshacer",L"Undo",L"Kutichiy")},
        {Icon::Redo,tx(L"Rehacer",L"Redo",L"Rurapay")},
        {Icon::Count,tx(L"Formato",L"Formatting",L"Sumaqchay"),L"Aa"},
        {Icon::Count,tx(L"Negrita",L"Bold",L"Rakhu"),L"B"},
        {Icon::Count,tx(L"Cursiva",L"Italic",L"Kinrasqa"),L"I"},
        {Icon::Bullets,tx(L"Viñetas",L"Bullets",L"Ch’ikukuna")},
        {Icon::Todo,tx(L"Casilla de tarea",L"Task checkbox",L"Ch’ikuy")},
        {Icon::Link,tx(L"Insertar enlace",L"Insert link",L"T’inkinata yapay")},
        {Icon::Image,tx(L"Insertar imagen",L"Insert image",L"Siq’ita yapay")},
        {Icon::Grid,tx(L"Crear o editar tabla",L"Create or edit table",L"Llikachasqa")}
    };
    constexpr int cols=4,cell=175,row=32,w=cell*cols,h=12+row*(_countof(entries)/cols);
    auto dc=CreateCompatibleDC(nullptr);
    if(!dc)return;
    BITMAPINFO info{};auto& bh=info.bmiHeader;
    bh.biSize=sizeof bh;bh.biWidth=w;bh.biHeight=-h;bh.biPlanes=1;bh.biBitCount=32;
    void* pixels=nullptr;
    auto bmp=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&pixels,nullptr,0);
    if(!bmp){DeleteDC(dc);return;}
    auto before=SelectObject(dc,bmp);
    RECT panel{0,0,w,h};
    SetDCBrushColor(dc,pal.chrome);
    FillRect(dc,&panel,HBRUSH(GetStockObject(DC_BRUSH)));
    SetBkMode(dc,TRANSPARENT);
    auto face=[](int weight,bool italic){
        return CreateFontW(-14,0,0,0,weight,italic,FALSE,FALSE,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,DEFAULT_PITCH,L"Segoe UI");
    };
    auto regularFace=face(400,false),boldFace=face(700,false),italicFace=face(500,true);
    auto initial=SelectObject(dc,regularFace);
    int index=0;
    for(const auto& entry:entries){
        int x=index%cols*cell,y=6+index/cols*row;
        RECT r{x+6,y,x+38,y+row};
        if(entry.text){
            SetTextColor(dc,pal.accent);
            SelectObject(dc,*entry.text==L'B'?boldFace:*entry.text==L'I'?italicFace:regularFace);
            DrawTextW(dc,entry.text,-1,&r,DT_SINGLELINE|DT_CENTER|DT_VCENTER|DT_NOPREFIX);
            SelectObject(dc,regularFace);
        }else symbols::draw(dc,r,entry.icon,16,pal.accent,pal.chrome);
        r.left=x+41;r.right=x+cell;
        SetTextColor(dc,pal.fg);
        DrawTextW(dc,entry.name,-1,&r,DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX);
        ++index;
    }
    GdiFlush();SelectObject(dc,initial);SelectObject(dc,before);
    for(auto f:{regularFace,boldFace,italicFace})DeleteObject(f);
    DeleteDC(dc);
    ComPtr<IWICImagingFactory> factory;ComPtr<IWICBitmap> image;
    auto bytes=std::make_shared<std::string>();
    bool ok=SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory))) &&
            SUCCEEDED(factory->CreateBitmapFromHBITMAP(bmp,nullptr,WICBitmapIgnoreAlpha,&image)) &&
            encodeSource(factory.Get(),image.Get(),false,*bytes);
    DeleteObject(bmp);
    if(!ok)return;
    for(auto& a:d.pictures)if(a.name==L"barra.png"){a.bytes=bytes;a.preview.reset();return;}
    d.pictures.push_back({L"barra.png",bytes,{}});
}
// A small offline example. The guide keeps the PNG in memory and uses
// the same attachment decoder and RichEdit layout as a pasted picture.
inline void guideSample(Document& d){
    constexpr int w=420,h=108;
    std::vector<DWORD> pixels(w*h);
    for(int y=0;y<h;++y)for(int x=0;x<w;++x){
        double mix=min(1.,y/76.);
        auto channel=[&](int a,int b){return int(a+(b-a)*mix);};
        DWORD rgb=RGB(channel(164,151),channel(107,189),channel(117,255));
        if((x-292)*(x-292)+(y-47)*(y-47)<=23*23)rgb=0xffecb0;
        if(y>=71){
            rgb=RGB(167-y/3,137-y/4,100-y/6);
            if((y%4==0 || y%7==0) && abs(x-292+(y*13)%15-7)<(111-y)*2/3)rgb=0xffcf98;
        }
        if(y<73 && y>60+5*sin(x*.065)+13*sin((x-95)*.024)+4*cos(x*.12))rgb=0x805d89;
        if(y>36+x*.25+3*cos(x*.09)+7*sin(x*.045))rgb=0x463e65;
        if(y>57+x*.18+2*cos(x*.12)+4*sin(x*.041) || y>86+(w-x)*.21+2*sin(x*.09))rgb=0x282d4b;
        pixels[y*w+x]=0xff000000|rgb;
    }
    ComPtr<IWICImagingFactory> factory;ComPtr<IWICBitmap> image;
    auto bytes=std::make_shared<std::string>();
    if(SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory))) &&
       SUCCEEDED(factory->CreateBitmapFromMemory(w,h,GUID_WICPixelFormat32bppBGRA,w*4,w*h*4,
                 reinterpret_cast<BYTE*>(pixels.data()),&image)) && encodeSource(factory.Get(),image.Get(),true,*bytes))
        d.pictures.push_back({L"lima.png",bytes,{}});
    guideLegend(d);
}
inline SIZE extent(UINT width,UINT height,int percent,int available,int resolution,bool paper=false){
    // Authored percentages remain relative to the column. Automatic sizes
    // follow the on-screen zoom up to the available width.
    double density=double(resolution)/96*(paper?1.0:zoomPercent/100.0);
    double scale=percent?double(available)*percent/(100.*width):
        min(density,min(double(available)/width,620.*density/height));
    scale=min(scale,(paper?700.:1500.)*resolution/(96.*height));
    return {max(1L,LONG(width*scale+0.5)),max(1L,LONG(height*scale+0.5))};
}
// Downsample large originals once. Only the small representation is handed
// to RichEdit; editing the width never resamples the stored image.
inline int insert(HWND w,const Projection& p,const Document& d,bool paper=false){
    ComPtr<IWICImagingFactory> factory;
    int count=0,attempts=0,available=paper?520:column(w);
    int resolution=paper?96:max(96,int(winScale::window(w)));
    int total=0;
    for(const auto& span:p.spans)if(span.style==Image)++total;
    if(!total)return 0;
    p.imageColumn=available;
    const int budget=int(maxPixels)/min(total,128);
    for(const auto& span:p.spans){
        if(span.style!=Image)continue;
        span.imageW=span.imageH=0;
        if(span.exposed || ++attempts>128)continue;
        auto target=d.raw.substr(span.target.a,span.target.size());
        const Attachment* asset=nullptr;
        for(const auto& a:d.pictures)if(a.bytes && a.name==target){asset=&a;break;}
        std::string disk;
        if(!asset){
            auto path=pathFor(target,d.path);
            if(path.empty() || !files::read(path,disk,int(maxPng)))continue;
        }
        const auto& bytes=asset?*asset->bytes:disk;
        if(bytes.empty() || bytes.size()>maxPng)continue;
        auto thumb=asset?asset->preview:nullptr;
        UINT width=0,height=0;
        ComPtr<IStream> stream;
        auto load=[&](const std::string& data){
            stream.Reset();
            stream.Attach(SHCreateMemStream(reinterpret_cast<const BYTE*>(data.data()),UINT(data.size())));
        };
        if(thumb && thumb->width*thumb->height<=budget){
            width=thumb->originalW;height=thumb->originalH;
            load(thumb->bytes);
        }else{
            if(!factory && FAILED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory))))break;
            load(bytes);
            ComPtr<IWICBitmapDecoder> decoder;ComPtr<IWICBitmapFrameDecode> frame;
            if(!stream || FAILED(factory->CreateDecoderFromStream(stream.Get(),nullptr,WICDecodeMetadataCacheOnDemand,&decoder)) ||
               FAILED(decoder->GetFrame(0,&frame)) || FAILED(frame->GetSize(&width,&height)) ||
               !dimensions(width,height) || width>32768 || height>32768)continue;
            double limit=paper?1440.:max(768.,768.*resolution/96.);
            double reduce=min(limit/max(width,height),std::sqrt(double(budget)/(double(width)*height)));
            if(reduce<1.0){
                auto scaled=std::make_shared<PicturePreview>();
                scaled->originalW=width;scaled->originalH=height;
                scaled->width=max(1,int(width*reduce));scaled->height=max(1,int(height*reduce));
                ComPtr<IWICBitmapScaler> scaler;
                if(FAILED(factory->CreateBitmapScaler(&scaler)) ||
                   FAILED(scaler->Initialize(frame.Get(),scaled->width,scaled->height,WICBitmapInterpolationModeFant)) ||
                   !encodeSource(factory.Get(),scaler.Get(),true,scaled->bytes))continue;
                load(scaled->bytes);
                if(asset && !paper)asset->preview=scaled;
            }else{
                frame.Reset();decoder.Reset();
                LARGE_INTEGER origin{};stream->Seek(origin,STREAM_SEEK_SET,nullptr);
            }
        }
        if(!stream)continue;
        auto size=extent(width,height,imagePercent(d.raw,span),available,resolution,paper);
        RICHEDIT_IMAGE_PARAMETERS params{};
        params.xWidth=MulDiv(size.cx,2540,resolution);params.yHeight=MulDiv(size.cy,2540,resolution);
        params.Ascent=params.yHeight;params.Type=TA_BASELINE;params.pIStream=stream.Get();
        auto alt=d.raw.substr(span.inside.a,span.inside.size());
        params.pwszAlternateText=alt.c_str();
        selectRange(w,{span.show.a,span.show.a+1});
        if(SUCCEEDED(HRESULT(ptr(w,EM_INSERTIMAGE,0,&params)))){
            ++count;span.imageW=size.cx;span.imageH=size.cy;
        }
    }
    return count;
}
}
