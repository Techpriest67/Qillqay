#pragma once
#include "pdf_dibujo.hpp"
#include <functional>
namespace pdf {
// All units below are printer dots. No window, screen DPI or mutable
// preference is consulted once the worker starts.
// One Markdown projection for the lifetime of a preview dialog. Only the
// active worker accesses this cache, and the input document never changes.
struct Content {
    bool loaded=false;
    std::unique_ptr<Printer> metrics;
    HDC measure(const Layout& sheet){
        if(!metrics || !metrics->dc || !GetDeviceCaps(metrics->dc,LOGPIXELSY))
            metrics=std::make_unique<Printer>(sheet);
        return metrics->dc;
    }
    Projection data;
    bool scriptMode=false;
    std::map<int,script::Role> roles;
    std::map<int,std::pair<size_t,size_t>> grids;
    std::map<wstring,std::shared_ptr<const Picture>> photos;
    bool prepare(const Document& file,const ScriptWords& words=defaultWords){
        if(loaded)return !data.text.empty();
        data.parse(file.raw,{-1,-1},words);
        script::Plan plan(file.raw,words);
        scriptMode=plan.enabled;
        if(scriptMode)for(auto& row:plan.rows)roles[data.visible(row.a)]=row.role;
        vector<int>().swap(data.source); // No caret-to-source map in print layout.
        if(data.text.empty())return false;
        tablas::blocks(data,[&](size_t first,size_t end,size_t){
            auto rules=tablas::cellsOf(file,data.spans[first+1]);
            if(!tablas::isRule(rules))return true;
            for(auto j=first;j<end;++j){
                auto cells=tablas::cellsOf(file,data.spans[j]);
                if(cells.empty() || cells.size()>rules.size())return true;
            }
            grids[data.spans[first].show.a]={first,end};return true;
        });
        loaded=true;
        return true;
    }
    std::shared_ptr<const Picture> picture(const Document& file,const wstring& name){
        auto [it,inserted]=photos.try_emplace(name);
        if(inserted){
            auto pic=std::make_shared<Picture>();
            if(pic->load(file,name))it->second=std::move(pic);
        }
        return it->second;
    }
};

class Pages {
    HDC dc;
    const Job& job;
    Palette p;
    Proof& proof;
    Content& cache;
    Marks& marks;
    std::unique_ptr<tablas::PaintFonts> bodyFonts;
    tablas::PaintFonts& fontsFor(int em){
        if(!bodyFonts || bodyFonts->em!=em){
            bodyFonts.reset();
            bodyFonts=std::make_unique<tablas::PaintFonts>(dc,job.face.c_str(),em,dy);
        }
        return *bodyFonts;
    }
    int dx,dy,w,h,left,right,top,bottom,y,line;
    bool open=false;
    const std::atomic_bool* cancel;
    std::atomic_int* progress;
    bool stopped()const{return cancel && cancel->load();}
    int u(int n)const{return MulDiv(n,dy,96);}
    int width()const{return right-left;}
    int height()const{return bottom-top;}
    bool finish(){
        if(!open)return true;
        if(job.numbers){
            auto page=to_wstring(marks.page);
            tablas::PaintFonts pageFont(dc,job.face.c_str(),u(12),dy);
            int yPage=min(bottom+u(20),h-u(20));
            proof.run(dc,page,{right-tablas::pixels(dc,page),yPage,right,h},{0,0,w,h},p.muted,u(12),0);
        }
        if(onPage && !stopped())onPage(proof);
        open=false;
        return true;
    }
    bool space(int need){
        if(stopped())return false;
        if(open && y+need<=bottom)return true;
        if(!finish())return false;
        proof.begin();
        open=true;y=top;++marks.page;
        if(progress)*progress=marks.page;
        if(job.themed)proof.fill({0,0,w,h},p.bg);
        return true;
    }
    // Emit vector text using the same GDI measurements that determine the
    // clickable rectangles. Links spanning lines get one box per line.
    void draw(tablas::PaintFonts& fonts,const tablas::CellText& cell,View part,View source,
              int x,int at,int step,RECT clip,COLORREF ink,bool list=false){
        cell.pieces(fonts,part,[&](View s,unsigned flags,Range url){
            int end=x+tablas::pixels(dc,s);
            RECT r{x,at,end,at+step},hit{};
            if(list && s.data()==cell.text().data() && !s.empty()){
                auto bullet=s.substr(0,1);
                int split=x+tablas::pixels(dc,bullet);
                proof.run(dc,bullet,{x,at,split,at+step},clip,p.mark,fonts.em,flags|fonts.base);
                s.remove_prefix(1);r.left=split;
            }
            if(!s.empty())proof.run(dc,s,r,clip,ink,fonts.em,flags|fonts.base,!url.empty());
            if(job.keepLinks && !url.empty() && IntersectRect(&hit,&r,&clip))
                marks.add(hit,source.substr(url.a,url.size()));
            x=end;return true;
        });
    }
    wstring lastSpeaker;
    bool scriptLine(View text,const Projection& data,int a,size_t first,script::Role role){
        using namespace script;
        const bool comment=internal(role);
        if(role==Pause){
            if(open && y>top)y+=u(10);
            return true;
        }
        bool head=script::heading(role),cue=role==Speaker;
        if(cue)lastSpeaker=text;
        else if(!comment && !spoken(role))lastSpeaker.clear();
        int em=MulDiv(job.size+(role==script::Title?5:0),dy,72);
        auto& fonts=fontsFor(em);
        int step=fonts.choose(head || cue);
        if(role==Direction || comment)fonts.base=formato::Slanted;
        int inset=width()*indent(role)/100;
        tablas::CellText content(text,data,first,a);
        vector<View> lines;
        content.lines(fonts,width()-2*inset,&lines);
        if(lines.empty())return true;
        // Keep a heading with following text and a cue with its direction
        // and first dialogue lines. Reuse actual line widths from the PDF.
        int reserve=head?2:0;
        if(cue){
            for(auto next=cache.roles.upper_bound(a);next!=cache.roles.end();++next){
                auto r=next->second;
                if(internal(r) && !job.includeComments)continue;
                if(r!=Direction && r!=Speech)break;
                int pos=next->first,end=lineEnd(data.text,pos);
                auto part=View(data.text).substr(pos,end-pos);
                auto begin=std::lower_bound(data.spans.begin(),data.spans.end(),pos,
                    [](const Span& f,int n){return f.show.a<n;});
                tablas::CellText following(part,data,size_t(begin-data.spans.begin()),pos);
                fonts.base=r==Direction?formato::Slanted:0;
                vector<View> wrapped;
                following.lines(fonts,width()-2*(width()*indent(r)/100),&wrapped);
                reserve+=min(int(wrapped.size()),r==Speech?4:3);
                if(r==Speech || reserve>=6)break;
            }
            fonts.base=formato::Heavy;
        }
        if(!space(min(height(),step*(int(lines.size()>4?1:lines.size())+reserve))))return false;
        if(head && job.keepLinks){
            auto slug=links::slug(text);
            if(!slug.empty())marks.headings.emplace(slug,Marks::Anchor{marks.page,y});
        }
        auto color=head?p.heading:cue?p.accent:(role==Direction || comment)?p.quote:p.fg;
        for(size_t i=0;i<lines.size();++i){
            if(role==Speech && i && !lastSpeaker.empty() && y+step>bottom){
                if(!space(2*step))return false;
                auto name=lastSpeaker+L" (CONT.)";
                fonts.apply(formato::Heavy);
                int x=max(left,left+(width()-tablas::pixels(dc,name))/2);
                proof.run(dc,name,{x,y,right,y+step},{left,y,right,y+step},p.accent,em,formato::Heavy);
                y+=step;
            }
            if(!space(step))return false;
            auto part=lines[i];
            int used=content.width(fonts,part);
            int x=center(role)?left+(width()-used)/2:role==Cut?right-used:left+inset;
            draw(fonts,content,part,job.copy.raw,max(left,x),y,step,{left,y,right,y+step},color);
            y+=step;
        }
        if(head)y+=u(4);
        return true;
    }
    bool paragraph(View text,const Projection& data,int a,size_t first,int style){
        if(style==Divider){
            int step=u(18);
            if(!space(step))return false;
            int middle=y+step/2;
            proof.fill({left,middle,right,middle+line},p.quote);
            y+=step;return true;
        }
        if(cache.scriptMode && &data==&cache.data){
            auto found=cache.roles.find(a);
            if(found!=cache.roles.end() && found->second!=script::Plain && found->second!=script::Shot)
                return scriptLine(text,data,a,first,found->second);
        }
        static constexpr int extra[]={0,12,6,3,2,1,0};
        bool heading=style>=Heading && style<=6;
        bool quote=style==Quote;
        bool list=style==Bullet || style==Task || style==Done;
        int em=MulDiv(job.size+(heading?extra[style]:0),dy,72);
        auto& fonts=fontsFor(em);
        int normal=fonts.choose(heading);
        if(quote)fonts.base=formato::Slanted;
        int step=MulDiv(normal,115,100);
        auto color=heading?p.heading:quote || style==Done?p.quote:p.fg;
        tablas::CellText content(text,data,first,a);
        vector<View> lines;
        content.lines(fonts,width(),&lines);
        if(lines.empty())lines.emplace_back();
        bool initial=true;
        for(auto part:lines){
            if(!space(step+(heading && initial?u(28):0)))return false;
            if(heading && initial && job.keepLinks){
                auto slug=links::slug(text);
                if(!slug.empty())marks.headings.emplace(slug,Marks::Anchor{marks.page,y});
            }
            if(!part.empty())draw(fonts,content,part,job.copy.raw,left,y,normal,{left,y,right,y+step},color,list);
            y+=step;initial=false;
        }
        y+=u(heading?4:2);
        return true;
    }
    bool picture(const Span& span){
        const auto& file=job.copy;
        auto name=file.raw.substr(span.target.a,span.target.size());
        auto pic=cache.picture(file,name);
        if(!pic)return false;
        auto extent=images::extent(pic->w,pic->h,imagePercent(file.raw,span),width(),dy,true);
        if(extent.cy>height()){extent.cx=MulDiv(extent.cx,height(),extent.cy);extent.cy=height();}
        if(!space(extent.cy))return false;
        proof.picture({left,y,left+extent.cx,y+extent.cy},pic);
        y+=extent.cy+u(6);return true;
    }
    struct Row{
        tablas::Row cells;
        vector<tablas::CellText> labels;
        vector<vector<View>> lines;
        int step=0,count=1;
        void layout(tablas::PaintFonts& fonts,bool head,const vector<int>& edges,int pad){
            step=fonts.choose(head);
            labels.reserve(cells.size());lines.resize(cells.size());
            for(size_t i=0;i<cells.size();++i){
                auto& text=labels.emplace_back(cells[i]);
                count=max(count,text.lines(fonts,edges[i+1]-edges[i]-2*pad,&lines[i]));
            }
        }
    };
    bool table(const Projection& data,size_t first,size_t end,const tablas::Row& rules){
        int em=u(max(12,MulDiv(job.size,96,72)-1)),pad=u(10),gap=u(15);
        // Extremely wide tables are printed in column groups. No column is
        // clipped, even if the editor uses a horizontal scrollbar.
        int capacity=max(1,width()/(2*pad+max(em,u(32))));
        for(int from=0;from<int(rules.size());from+=capacity){
            int n=min(capacity,int(rules.size())-from);
            vector<int> edge;
            for(int c=0;c<=n;++c)edge.push_back(left+width()*c/n);
            tablas::PaintFonts fonts(dc,job.face.c_str(),em,dy);
            auto prepare=[&](Row& row,size_t j){
                auto cells=tablas::cellsOf(job.copy,data.spans[j]);
                cells.resize(rules.size());
                row.cells.assign(cells.begin()+from,cells.begin()+from+n);
                row.layout(fonts,j==first,edge,pad);
            };
            auto paint=[&](Row& row,int offset,int take,bool head,bool odd){
                int base=y+row.step*take+gap;
                proof.fill({left,y,right,base},p.grid);
                fonts.current=-1;fonts.choose(head);
                for(int c=0;c<n;++c){
                    RECT box{edge[c]+line,y+line,edge[c+1]-(c==n-1?line:0),base-line};
                    proof.fill(box,head?p.headBg:odd?p.cellBg:p.alternate);
                    auto& cell=row.labels[c];auto& parts=row.lines[c];
                    int last=min(offset+take,int(parts.size()));
                    int at=y+(base-y-(last-offset)*row.step)/2;
                    for(int i=offset;i<last;++i){
                        auto part=parts[i];
                        int x=tablas::alignedX(rules[from+c],edge[c]+pad,edge[c+1]-edge[c]-2*pad,cell.width(fonts,part));
                        draw(fonts,cell,part,row.cells[c],x,at,row.step,box,head?p.headText:p.cellText);
                        at+=row.step;
                    }
                }
                // Draw the rules last so a viewer rounding adjacent fills to
                // whole pixels cannot erase the outside or last-row border.
                proof.fill({left,y,right,y+line},p.grid);
                proof.fill({left,base-line,right,base},p.grid);
                for(int x:edge){
                    x=min(x,right-line);
                    proof.fill({x,y,x+line,base},p.grid);
                }
                y=base-line;
            };
            Row head;prepare(head,first);
            int hh=gap+head.step*head.count;
            bool repeat=hh+gap+2*head.step<=height();
            // Keep the first data row with its header whenever the pair fits.
            int firstHeight=0;
            if(first+2<end && repeat){
                Row sample;prepare(sample,first+2);
                firstHeight=gap+sample.step*sample.count;
                if(hh+firstHeight>height())firstHeight=gap+sample.step;
            }
            bool needHeader=false;
            for(size_t j=first;j<end;++j){
                if(stopped())return false;
                if(j==first+1)continue;
                Row body;
                if(j!=first)prepare(body,j);
                auto& row=j==first?head:body;
                int total=gap+row.step*row.count;
                int reserve=j==first?firstHeight:0;
                if(!open || y+total+reserve>bottom){
                    if(open && y>top && (j!=first+2 || !repeat)){
                        if(!finish())return false;
                        needHeader=j!=first && repeat;
                    }
                    if(!space(1))return false;
                }
                for(int i=0;i<row.count;){
                    if(needHeader){paint(head,0,head.count,true,false);needHeader=false;}
                    int take=min(row.count-i,(bottom-y-gap)/row.step);
                    if(take>0){
                        paint(row,i,take,j==first,(j-first)%2==0);
                        i+=take;
                    }
                    if(i<row.count){
                        if(!finish() || !space(1))return false;
                        needHeader=j!=first && repeat;
                    }
                }
            }
            y+=u(5);
        }
        return true;
    }

public:
    std::function<void(const Proof&)> onPage;
    Pages(HDC device,const Job& file,Proof& output,Content& source,const std::atomic_bool* stop=nullptr,std::atomic_int* current=nullptr):
        dc(device),job(file),p(file.colors),proof(output),cache(source),marks(output.marks),cancel(stop),progress(current){
        if(!job.themed){
            p=Palette{RGB(255,255,255),0,RGB(32,32,34),RGB(90,90,90),RGB(170,170,177),
                      RGB(72,52,146),RGB(240,240,245),RGB(245,245,245)};
        }
        dx=marks.dpiX=GetDeviceCaps(dc,LOGPIXELSX);dy=marks.dpiY=GetDeviceCaps(dc,LOGPIXELSY);
        // Changing the form does not change printer font metrics. Reuse
        // one measuring DC across all sizes, and verify its dimensions
        // against the chosen form on the real output DC before printing.
        w=MulDiv(job.layout.width(),dx,254);h=marks.height=MulDiv(job.layout.height(),dy,254);
        const auto& m=job.layout.margin;
        left=MulDiv(dx,m[2],254);right=w-MulDiv(dx,m[3],254);
        top=MulDiv(dy,m[0],254);bottom=h-MulDiv(dy,job.numbers?max(m[1],90):m[1],254);
        y=top;line=max(1,u(1));
        proof.line=line;proof.width=w;proof.face=job.face;proof.colors=p;
    }
    bool layout(){
        if(dx<=0 || dy<=0 || width()<u(100) || height()<u(200))return false;
        if(stopped() || !cache.prepare(job.copy,job.scriptWords))return false;
        const auto& data=cache.data;
        const auto& grids=cache.grids;
        View text=exportBody(data.text);
        size_t first=0;
        for(int a=0;a<length(text);){
            auto grid=grids.find(a);
            if(grid!=grids.end()){
                auto [begin,end]=grid->second;
                if(!table(data,begin,end,tablas::cellsOf(job.copy,data.spans[begin+1])))return false;
                a=data.spans[end-1].show.b+1;first=end;continue;
            }
            int b=lineEnd(text,a),style=0;
            size_t next=first;
            while(next<data.spans.size() && data.spans[next].show.a<=b){
                auto& f=data.spans[next++];
                if(Projection::blockMark(f.style) || f.style==Divider)style=f.style;
            }
            if(cache.scriptMode && !job.includeComments){
                auto found=cache.roles.find(a);
                if(found!=cache.roles.end() && script::internal(found->second)){first=next;a=b+1;continue;}
            }
            int part=a;
            for(size_t i=first;i<next;++i){
                auto& f=data.spans[i];
                if(f.style!=Image)continue;
                if(part<f.show.a && !paragraph(text.substr(part,f.show.a-part),data,part,first,style))return false;
                if(!picture(f)){
                    Projection plain;
                    if(!paragraph(View(job.copy.raw).substr(f.inside.a,f.inside.size()),plain,0,0,0))return false;
                }
                part=f.show.b;
            }
            if((part<b || a==b) &&
               !paragraph(text.substr(part,b-part),data,part,first,style))return false;
            first=next;a=b+1;
        }
        if(stopped() || !finish())return false;
        return !proof.pages.empty();
    }
};
}
