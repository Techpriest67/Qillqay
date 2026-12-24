#pragma once
#include <wincrypt.h>
#pragma comment(lib,"crypt32.lib")

// A portable .md uses Markdown image references and a tail of data URLs.
// Keep that tail out of RichEdit, source offsets, word counts and undo records.
// Retain body and definitions separately so edits need not re-encode images.
namespace portable {
using std::string;
using Bytes=std::string_view;
constexpr size_t maxAssets=128;
inline wstring newId(){
    auto name=images::newName();
    return name.empty()?wstring{}:name.substr(9,pictureIdSize);
}
inline bool used(View body,const wstring& id){
    return body.find(L"]["+id+L"]")!=View::npos;
}
inline bool unpack(Bytes data,string& output){
    if(data.empty() || data.size()%4 || data.size()>4*((images::maxPng+2)/3))return false;
    auto end=data.find('=');
    if(end!=Bytes::npos && data.substr(end)!="=" && data.substr(end)!="==")return false;
    for(char ch:data.substr(0,end)){
        if(!(ch>='A' && ch<='Z') && !(ch>='a' && ch<='z') && !(ch>='0' && ch<='9') && ch!='+' && ch!='/')return false;
    }
    DWORD size=DWORD(data.size()/4*3);
    output.resize(size);
    if(!CryptStringToBinaryA(data.data(),DWORD(data.size()),CRYPT_STRING_BASE64,
          reinterpret_cast<BYTE*>(output.data()),&size,nullptr,nullptr) || !size || size>images::maxPng)return false;
    output.resize(size);return true;
}
inline bool append(string& dest,const Attachment& a,const string& nl){
    if(!a.bytes || a.bytes->empty() || a.bytes->size()>images::maxPng || !pictureId(a.name))return false;
    string label;
    for(auto c:a.name)label+=char(c);
    const string header="["+label+"]: data:"+a.mime+";base64,";
    const size_t chars=4*((a.bytes->size()+2)/3);
    if(dest.size()+header.size()+chars+nl.size()>files::maxDocumentBytes)return false;
    dest+=header;
    size_t pos=dest.size();dest.resize(pos+chars+1);
    DWORD size=DWORD(chars+1);
    if(!CryptBinaryToStringA(reinterpret_cast<const BYTE*>(a.bytes->data()),DWORD(a.bytes->size()),
       CRYPT_STRING_BASE64|CRYPT_STRING_NOCRLF,dest.data()+pos,&size) || size!=chars)return false;
    dest.resize(pos+chars);dest+=nl;return true;
}
// Check the encoded size before changing an embedded document. Counting bytes
// here also avoids generating a multi-megabyte Base64 string on every paste.
inline bool fits(const Document& d,Range range,View markup,const Attachment& extra){
    if(!extra.bytes || extra.bytes->size()>images::maxPng)return false;
    wstring body=d.raw;
    body.replace(range.a,range.size(),markup);
    string text;
    if(!files::encode(body,text,d.format))return false;
    size_t nl=d.format.newline.size();
    auto size=[nl](const Attachment& a){
        // '[', ']: data:', ';base64,' and the line ending.
        return 17+a.name.size()+a.mime.size()+4*((a.bytes->size()+2)/3)+nl;
    };
    size_t bytes=text.size()+2*nl+size(extra),count=1;
    for(const auto& a:d.pictures)if(!a.mime.empty() && a.bytes && used(body,a.name)){
        bytes+=size(a);
        ++count;
    }
    return count<=maxAssets && bytes<=files::maxDocumentBytes;
}
inline bool hasImages(const Document& d){
    return std::any_of(d.pictures.begin(),d.pictures.end(),[&](const Attachment& a){
        return !a.mime.empty() && used(d.raw,a.name);
    });
}
// Image IDs are unique and their bytes immutable. The cached tail is a snapshot
// of the last successful save, including its line endings and definition order.
inline vector<wstring> referenced(const Document& d){
    vector<wstring> ids;
    for(const auto& a:d.pictures)if(!a.mime.empty() && used(d.raw,a.name))ids.push_back(a.name);
    return ids;
}
inline bool addDefinitions(const Document& d,const vector<wstring>& ids,string& out,size_t prefix=0){
    if(ids.empty())return true;
    if(ids.size()>maxAssets)return false;
    string nl;
    for(auto c:d.format.newline)nl+=char(c);
    size_t size=out.size()+2*nl.size();
    vector<const Attachment*> items;
    for(const auto& a:d.pictures){
        if(items.size()==ids.size())break;
        if(ids[items.size()]!=a.name)continue;
        if(!a.bytes || a.bytes->empty() || a.bytes->size()>images::maxPng)return false;
        size+=17+a.name.size()+a.mime.size()+4*((a.bytes->size()+2)/3)+nl.size();
        if(size+prefix>files::maxDocumentBytes)return false;
        items.push_back(&a);
    }
    if(items.size()!=ids.size())return false;
    out.reserve(size+1);
    out+=nl+nl;
    for(auto item:items)if(!append(out,*item,nl))return false;
    return true;
}
inline bool encode(const Document& d,string& out){
    return files::encode(d.raw,out,d.format) && addDefinitions(d,referenced(d),out);
}
inline files::Result save(Document& d,const wstring& path,const string* expected){
    string text,generated;
    if(!files::encode(d.raw,text,d.format))return files::Error;
    auto ids=referenced(d);
    bool reuse=ids==d.savedImages;
    if(!reuse && !addDefinitions(d,ids,generated,text.size()))return files::Error;
    auto result=images::saveDocument(d,path,text,expected,reuse?d.footer:generated,
                                     expected==&d.disk?Bytes(d.footer):Bytes{});
    if(result==files::Ok){
        d.disk=std::move(text);
        if(!reuse){d.footer=std::move(generated);d.savedImages=std::move(ids);}
    }
    return result;
}
inline bool inspect(const string& bytes,string& mime,bool full=true){
    ComPtr<IWICImagingFactory> factory;
    return SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory))) &&
           images::inspect(factory.Get(),bytes,mime,full);
}
inline bool decodeTail(Document& d,size_t pos,Bytes nl){
    wstring body;files::Format fmt;
    if(pos>files::maxBytes)return false;
    auto text=d.disk.substr(0,pos);
    if(!files::decode(text,body,fmt))return false;
    vector<Attachment> items;
    Bytes tail=Bytes(d.disk).substr(pos+2*nl.size());
    while(!tail.empty()){
        auto eol=tail.find(nl);
        auto line=tail.substr(0,eol);
        if(line.size()<pictureIdSize+10 || line[0]!='[' || line.substr(1+pictureIdSize,8)!="]: data:" ||
           items.size()>=maxAssets)return false;
        wstring id(line.begin()+1,line.begin()+1+pictureIdSize);
        if(!pictureId(id) || !used(body,id) ||
           std::any_of(items.begin(),items.end(),[&](const Attachment& a){return a.name==id;}))return false;
        line.remove_prefix(pictureIdSize+9);
        auto sep=line.find(";base64,");
        if(sep==Bytes::npos || sep>10)return false;
        auto data=std::make_shared<string>();string mime;
        if(!unpack(line.substr(sep+8),*data) || !inspect(*data,mime,false) || line.substr(0,sep)!=mime)return false;
        items.push_back({id,data,{},mime});
        if(eol==Bytes::npos)break;
        tail.remove_prefix(eol+nl.size());
    }
    if(items.empty())return false;
    if(body.find(L'\n')==wstring::npos)fmt.newline.assign(nl.begin(),nl.end());
    d.raw=std::move(body);d.format=std::move(fmt);d.pictures=std::move(items);
    d.savedImages.clear();
    for(const auto& a:d.pictures)d.savedImages.push_back(a.name);
    d.disk.erase(0,pos);
    d.footer=std::move(d.disk);
    d.disk=std::move(text);
    return true;
}
inline bool decode(Document& d){
    // Never silently discard a malformed, duplicate or unrelated definition.
    // Fall back to unabridged Markdown if the tail isn't entirely ours.
    if(d.disk.find("]: data:image/")!=string::npos){
        for(string nl:{"\n","\r\n","\r"}){
            auto split=d.disk.rfind(nl+nl+"[qillqay-");
            if(split==string::npos)split=d.disk.rfind(nl+nl+legacy::definition);
            if(split!=string::npos && decodeTail(d,split,nl))return true;
        }
    }
    return files::decode(d.disk,d.raw,d.format);
}

enum class Result {Ok,Missing,Limit,Unsupported,Empty,Write,InUse,Cancelled};
struct Copy {
    Document file;
    vector<wstring> paths,origins;
    wstring problem;
    size_t total=0;
    // Take a snapshot. Never resolve arbitrary external paths during autosave.
    Result include(const Document& src,const wstring& target,wstring& id){
        const auto cached=images::pendingData(src,target);
        auto path=cached?target:images::pathFor(target,src.path);
        if(path.empty()){problem=target;return Result::Missing;}
        for(size_t i=0;i<origins.size();++i)if(origins[i]==path){id=file.pictures[i].name;return Result::Ok;}
        auto data=std::make_shared<string>();
        if(cached)*data=*cached;
        else if(!files::read(path,*data)){problem=path;return Result::Missing;}
        if(data->size()>images::maxPng)return Result::Limit;
        for(const auto& a:file.pictures)if(*a.bytes==*data){id=a.name;return Result::Ok;}
        total+=4*((data->size()+2)/3);
        if(total>files::maxDocumentBytes || file.pictures.size()>=maxAssets)return Result::Limit;
        string mime;
        if(!inspect(*data,mime)){problem=path;return Result::Missing;}
        if(!cached)paths.push_back(path);
        id=pictureId(target)?target:newId();
        if(id.empty())return Result::Write;
        origins.push_back(path);
        file.pictures.push_back({id,data,{},mime});
        return Result::Ok;
    }
    Result build(const Document& src){
        file.format=src.format;
        View body=src.raw;
        size_t cursor=0;
        wchar_t fence=0;
        Projection row;
        for(size_t start=0;start<body.size();){
            size_t end=body.find(L'\n',start);
            if(end==View::npos)end=body.size();
            auto line=body.substr(start,end-start);
            if((at(line,0,L"\x60\x60\x60") || at(line,0,L"~~~")) && (!fence || line[0]==fence)){
                fence=fence?0:line[0];start=end+1;continue;
            }
            if(!fence && line.find(L"![")!=View::npos){
                if(line.size()>16384)return Result::Unsupported;
                row.parse(line);
                size_t checked=0;
                for(const auto& span:row.spans){
                    if(span.style!=Image && span.style!=Code && span.style!=0)continue;
                    if(size_t(span.raw.a)<checked)continue;
                    if(line.substr(checked,span.raw.a-checked).find(L"![")!=View::npos)return Result::Unsupported;
                    checked=span.raw.b;
                    if(span.style!=Image)continue;
                    auto target=wstring(line.substr(span.target.a,span.target.size()));
                    wstring id;
                    auto result=include(src,target,id);
                    if(result!=Result::Ok)return result;
                    file.raw.append(body.substr(cursor,start+span.target.a-1-cursor));
                    file.raw+=L"["+id+L"]";
                    cursor=start+span.raw.b;
                }
                if(line.substr(checked).find(L"![")!=View::npos)return Result::Unsupported;
            }
            start=end+1;
        }
        if(file.pictures.empty())return Result::Empty;
        if(fence)return Result::Unsupported;
        file.raw.append(body.substr(cursor));
        if(!encode(file,file.disk))return Result::Limit;
        return Result::Ok;
    }
};
}
