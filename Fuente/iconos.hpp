#pragma once

// Original line icons in a 32-unit square. No private-use characters or
// system icon fonts. Strokes on odd coordinates snap to pixel centres at 96 DPI.
namespace symbols {
enum class Icon {
    Menu, Plus, Down, Search, Palette, Sun, Moon, Expand, Open, Save, Undo, Redo,
    Bullets, Todo, Link, Image, Grid, Check, Split, ZoomIn, ZoomOut, Count
};
inline void trace(HDC dc,Icon id,int size,COLORREF ink){
    auto u=[&](int v){return MulDiv(v,size,32);};
    auto move=[&](int x,int y){MoveToEx(dc,u(x),u(y),nullptr);};
    auto to=[&](int x,int y){LineTo(dc,u(x),u(y));};
    auto line=[&](int x,int y,int a,int b){move(x,y);to(a,b);};
    auto curve=[&](int x,int y,int a,int b,int c,int d){
        POINT pts[]={{u(x),u(y)},{u(a),u(b)},{u(c),u(d)}};
        PolyBezierTo(dc,pts,3);
    };
    auto box=[&](int left,int top,int right,int bottom,int radius){
        RoundRect(dc,u(left),u(top),u(right)+1,u(bottom)+1,u(radius),u(radius));
    };
    auto ring=[&](int x,int y,int r){
        Ellipse(dc,u(x-r),u(y-r),u(x+r)+1,u(y+r)+1);
    };
    auto dot=[&](int x,int y){
        auto brush=SelectObject(dc,GetStockObject(DC_BRUSH));
        auto old=SetDCBrushColor(dc,ink);
        ring(x,y,1);
        SetDCBrushColor(dc,old);SelectObject(dc,brush);
    };
    auto pen=CreatePen(PS_SOLID,std::max(1,u(2)),ink);
    auto oldPen=SelectObject(dc,pen);
    auto oldBrush=SelectObject(dc,GetStockObject(NULL_BRUSH));
    switch(id){
    case Icon::Menu:
        for(int y:{7,15,23})line(2,y,30,y);
        break;
    case Icon::Plus:
        line(3,15,27,15);line(15,3,15,27);break;
    case Icon::Down:
        line(5,11,16,22);to(27,11);break;
    case Icon::Search:case Icon::ZoomOut:case Icon::ZoomIn:
        ring(13,13,10);line(20,20,29,29);
        if(id!=Icon::Search)line(8,13,19,13);
        if(id==Icon::ZoomIn)line(13,8,13,19);
        break;
    case Icon::Palette:
        move(16,29);curve(8,29,3,23,3,16);curve(3,8,9,3,16,3);
        curve(24,3,29,8,29,15);curve(29,20,26,21,22,21);
        curve(16,21,24,29,16,29);
        dot(9,16);dot(13,10);dot(21,11);break;
    case Icon::Sun:
        ring(16,16,7);
        for(int sign:{-1,1}){
            line(16+sign*11,16,16+sign*14,16);line(16,16+sign*11,16,16+sign*14);
            for(int other:{-1,1})line(16+sign*8,16+other*8,16+sign*10,16+other*10);
        }
        break;
    case Icon::Moon:
        move(13,3);curve(10,13,18,22,29,19);
        curve(25,33,4,32,4,16);curve(4,10,8,5,13,3);break;
    case Icon::Expand:
        line(3,29,29,3);line(18,3,29,3);to(29,14);line(3,18,3,29);to(14,29);break;
    case Icon::Open:
        line(3,25,3,5);to(13,5);to(17,9);to(27,9);to(27,13);
        line(3,25,8,13);to(30,13);to(25,25);to(3,25);break;
    case Icon::Save:
        line(3,3,23,3);to(29,9);to(29,29);to(3,29);to(3,3);
        line(9,3,9,11);to(21,11);to(21,3);
        line(9,29,9,19);to(23,19);to(23,29);break;
    case Icon::Undo:case Icon::Redo:{
        auto flip=[&](int x){return id==Icon::Undo?x:32-x;};
        line(flip(11),3,flip(3),11);to(flip(11),19);
        move(flip(3),11);to(flip(19),11);curve(flip(31),11,flip(31),27,flip(19),27);
        to(flip(15),27);break;
    }
    case Icon::Bullets:
        for(int y:{7,15,23}){dot(4,y);line(10,y,29,y);}
        break;
    case Icon::Todo:case Icon::Check:
        if(id==Icon::Todo)box(3,3,29,29,4);
        line(8,16,14,22);to(24,10);break;
    case Icon::Link:
        move(13,9);to(9,9);curve(0,9,0,23,9,23);to(13,23);
        move(19,9);to(23,9);curve(32,9,32,23,23,23);to(19,23);
        line(10,15,22,15);break;
    case Icon::Image:
        box(3,3,29,29,5);ring(11,11,3);
        line(3,24,10,17);to(15,22);to(22,14);to(29,21);break;
    case Icon::Grid:
        box(3,3,29,29,4);for(int i:{11,21}){line(i,3,i,29);line(3,i,29,i);}
        break;
    case Icon::Split:
        box(1,3,31,29,5);line(15,3,15,29);break;
    case Icon::Count:break;
    }
    SelectObject(dc,oldBrush);SelectObject(dc,oldPen);DeleteObject(pen);
}

// Cache just the coverage for each icon at its latest size. The mask can
// be reused across hover, selection and theme changes. UI thread only.
struct Mask {
    int side=0;
    std::vector<BYTE> alpha;
    bool build(Icon id,int n){
        constexpr int samples=4;
        int w=n*samples;
        side=0;alpha.resize(n*n);
        BITMAPINFO info{};
        auto& h=info.bmiHeader;
        h.biSize=sizeof h;h.biWidth=w;h.biHeight=-w;h.biPlanes=1;h.biBitCount=32;
        void* bits=nullptr;
        HDC dc=CreateCompatibleDC(nullptr);
        if(!dc)return false;
        auto bmp=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,nullptr,0);
        if(!bmp){DeleteDC(dc);return false;}
        auto old=SelectObject(dc,bmp);
        PatBlt(dc,0,0,w,w,BLACKNESS);
        trace(dc,id,w,RGB(255,255,255));
        GdiFlush();
        auto pixels=static_cast<DWORD*>(bits);
        for(int y=0;y<n;y++)for(int x=0;x<n;x++){
            unsigned sum=0;
            for(int j=0;j<samples;j++)for(int i=0;i<samples;i++)
                sum+=pixels[(y*samples+j)*w+x*samples+i]&255;
            alpha[y*n+x]=BYTE((sum+samples*samples/2)/(samples*samples));
        }
        SelectObject(dc,old);DeleteObject(bmp);DeleteDC(dc);
        side=n;
        return true;
    }
};
inline void draw(HDC dc,RECT r,Icon id,int size,COLORREF ink,COLORREF paper){
    if(id==Icon::Count || !RectVisible(dc,&r))return;
    constexpr int limit=80;
    int n=std::min({size,limit,int(r.right-r.left),int(r.bottom-r.top)});
    if(n<1)return;
    int x=(r.left+r.right-n)/2,y=(r.top+r.bottom-n)/2;
    static Mask cache[int(Icon::Count)];
    auto& mask=cache[int(id)];
    if(mask.side!=n && !mask.build(id,n)){
        int state=SaveDC(dc);
        if(state){OffsetViewportOrgEx(dc,x,y,nullptr);trace(dc,id,n,ink);RestoreDC(dc,state);}
        return;
    }
    DWORD pixels[limit*limit];
    for(int i=0;i<n*n;i++){
        auto a=mask.alpha[i];
        auto mix=[a](int fg,int bg){return (fg*a+bg*(255-a)+127)/255;};
        pixels[i]=RGB(mix(GetBValue(ink),GetBValue(paper)),mix(GetGValue(ink),GetGValue(paper)),
                      mix(GetRValue(ink),GetRValue(paper)));
    }
    BITMAPINFO info{};
    auto& h=info.bmiHeader;
    h.biSize=sizeof h;h.biWidth=n;h.biHeight=-n;h.biPlanes=1;h.biBitCount=32;
    SetDIBitsToDevice(dc,x,y,n,n,0,0,0,n,pixels,&info,DIB_RGB_COLORS);
}
}
