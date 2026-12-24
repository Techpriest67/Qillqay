#pragma once
#include "pdf_enlaces.hpp"

namespace pdf {
// Keep compressed images, never a full-size bitmap for every page. External
// files are read once, so a later change cannot alter the pages being saved.
struct Picture {
    std::shared_ptr<const std::string> bytes;
    UINT w=0,h=0;
    bool decode(ComPtr<IWICImagingFactory>& factory,ComPtr<IWICBitmapFrameDecode>& frame)const{
        if(!bytes || bytes->empty() || bytes->size()>images::maxPng)return false;
        ComPtr<IStream> stream;
        stream.Attach(SHCreateMemStream(reinterpret_cast<const BYTE*>(bytes->data()),UINT(bytes->size())));
        ComPtr<IWICBitmapDecoder> decoder;
        return stream && SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory))) &&
            SUCCEEDED(factory->CreateDecoderFromStream(stream.Get(),nullptr,WICDecodeMetadataCacheOnDemand,&decoder)) &&
            SUCCEEDED(decoder->GetFrame(0,&frame));
    }
    bool load(const Document& file,const wstring& name){
        for(const auto& attachment:file.pictures)if(attachment.name==name && attachment.bytes){
            bytes=attachment.bytes;break;
        }
        if(!bytes){
            auto path=images::pathFor(name,file.path);
            auto disk=std::make_shared<std::string>();
            if(path.empty() || !files::read(path,*disk,int(images::maxPng)))return false;
            bytes=std::move(disk);
        }
        ComPtr<IWICImagingFactory> factory;
        ComPtr<IWICBitmapFrameDecode> frame;
        return decode(factory,frame) && SUCCEEDED(frame->GetSize(&w,&h)) &&
            images::dimensions(w,h) && max(w,h)<=32768;
    }
    bool draw(HDC dc,RECT box,COLORREF bg,bool screen)const{
        ComPtr<IWICImagingFactory> factory;
        ComPtr<IWICBitmapFrameDecode> frame;
        if(!decode(factory,frame))return false;
        ComPtr<IWICBitmapScaler> scaler;
        IWICBitmapSource* source=frame.Get();
        UINT iw=w,ih=h;
        if(screen){
            POINT edges[]={{box.left,box.top},{box.right,box.bottom}};
            LPtoDP(dc,edges,2);
            UINT sw=max(1L,edges[1].x-edges[0].x),sh=max(1L,edges[1].y-edges[0].y);
            if(sw<w && sh<h && SUCCEEDED(factory->CreateBitmapScaler(&scaler)) &&
                SUCCEEDED(scaler->Initialize(frame.Get(),sw,sh,WICBitmapInterpolationModeLinear))){
                iw=sw;ih=sh;source=scaler.Get();
            }
        }
        ComPtr<IWICFormatConverter> converted;
        if(FAILED(factory->CreateFormatConverter(&converted)) ||
           FAILED(converted->Initialize(source,GUID_WICPixelFormat32bppPBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom)))return false;
        vector<BYTE> bits(size_t(iw)*ih*4);
        if(FAILED(converted->CopyPixels(nullptr,iw*4,UINT(bits.size()),bits.data())))return false;
        for(size_t i=0;i<bits.size();i+=4){
            int alpha=255-bits[i+3];
            bits[i]+=BYTE(alpha*GetBValue(bg)/255);
            bits[i+1]+=BYTE(alpha*GetGValue(bg)/255);
            bits[i+2]+=BYTE(alpha*GetRValue(bg)/255);
            bits[i+3]=0;
        }
        BITMAPINFO info{};auto& header=info.bmiHeader;
        header.biSize=sizeof header;header.biWidth=LONG(iw);header.biHeight=-LONG(ih);
        header.biPlanes=1;header.biBitCount=32;header.biCompression=BI_RGB;
        return StretchDIBits(dc,box.left,box.top,box.right-box.left,box.bottom-box.top,
            0,0,iw,ih,bits.data(),&info,DIB_RGB_COLORS,SRCCOPY)>0;
    }
};

// Immutable drawing instructions in printer dots. Both the current preview
// bitmap and the searchable PDF are painted from these exact page breaks.
struct Proof {
    struct Item {
        RECT r;
        int em; // positive font size, zero fill, negative image index
        COLORREF ink;
        RECT clip{};
        unsigned flags=0;
        bool link=false;
        wstring text{};
    };
    Marks marks;
    Palette colors{};
    int width=0,line=1;
    wstring face;
    vector<vector<Item>> pages;
    vector<int> advances;
    vector<size_t> starts;
    void begin(){
        starts.push_back(advances.size());
        pages.emplace_back();
    }
    vector<std::shared_ptr<const Picture>> pictures;
    void fill(RECT r,COLORREF color){pages.back().push_back({r,0,color});}
    void run(HDC dc,View text,RECT r,RECT clip,COLORREF ink,int em,unsigned flags,bool link=false){
        // Font hinting at preview resolution can otherwise accumulate
        // several pixels of drift between adjacent runs of styled text.
        if(text.empty())return;
        size_t start=advances.size();
        advances.resize(start+text.size());
        int* dx=advances.data()+start;
        SIZE extent{};
        if(GetTextExtentExPointW(dc,text.data(),length(text),INT_MAX,nullptr,dx,&extent)){
            for(int i=length(text)-1;i>0;--i)dx[i]-=dx[i-1];
        }else dx[0]=-1;
        pages.back().push_back({r,em,ink,clip,flags,link,wstring(text)});
    }
    void picture(RECT r,const std::shared_ptr<const Picture>& pic){
        pictures.push_back(pic);
        pages.back().push_back({r,-int(pictures.size()),0});
    }
    bool paint(HDC dc,int index,bool screen)const{
        SetBkMode(dc,TRANSPARENT);SetBkColor(dc,colors.bg);
        std::unique_ptr<tablas::PaintFonts> fonts;
        auto at=starts.at(index);
        for(const auto& op:pages.at(index)){
            if(op.em==0){rect(dc,op.r,op.ink);continue;}
            if(op.em<0){
                if(!pictures.at(-op.em-1)->draw(dc,op.r,colors.bg,screen))return false;
                continue;
            }
            if(!fonts || fonts->em!=op.em){
                fonts.reset();
                fonts=std::make_unique<tablas::PaintFonts>(dc,face.c_str(),op.em,marks.dpiY);
            }
            fonts->apply(op.flags);
            const int* dx=screen && advances[at]>=0?advances.data()+at:nullptr;
            tablas::drawRun(dc,op.text,op.r,op.clip,colors,op.ink,op.link,op.flags,line,dx);
            at+=op.text.size();
        }
        return true;
    }
    bool print(HDC dc,const wstring& path,const wstring& title)const{
        if(GetDeviceCaps(dc,HORZRES)!=width || GetDeviceCaps(dc,VERTRES)!=marks.height ||
           GetDeviceCaps(dc,LOGPIXELSX)!=marks.dpiX || GetDeviceCaps(dc,LOGPIXELSY)!=marks.dpiY)return false;
        DOCINFOW info{};info.cbSize=sizeof info;info.lpszDocName=title.c_str();info.lpszOutput=path.c_str();
        if(StartDocW(dc,&info)<=0)return false;
        struct Guard{HDC dc;~Guard(){if(dc)AbortDoc(dc);}} guard{dc};
        for(int i=0;i<int(pages.size());++i){
            if(StartPage(dc)<=0 || !paint(dc,i,false) || EndPage(dc)<=0)return false;
        }
        guard.dc=nullptr;return EndDoc(dc)>0;
    }
};
}
