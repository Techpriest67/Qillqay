#pragma once
#include "tablas.hpp"
// RichEdit keeps the original offsets for editing and copying. The grid owns
// only measurements and horizontal offsets, separately for each physical pane.
namespace tablas {
struct Sheet {
    Row rules;
    vector<int> edge,heights;
    int offset=0;
    int extent()const{return edge.empty()?0:edge.back();}
    int limit(int width)const{return max(0,extent()-width);}
    int column(int x)const{
        return clamp(int(std::upper_bound(edge.begin(),edge.end(),x+offset)-edge.begin())-1,0,int(rules.size())-1);
    }
};
struct Layout {
    HWND pane=nullptr;
    const Document* file=nullptr;
    int width=0;
    bool scrollable=false,layoutPending=false,measuring=false;
    vector<Sheet> sheets;
    Range paintedSelection{};
};
inline Layout& layoutFor(HWND w){
    static Layout panes[2];
    auto& p=panes[!panes[0].pane || panes[0].pane==w?0:1];
    p.pane=w;
    return p;
}
inline RECT areaFor(HWND w){RECT a{};ptr(w,EM_GETRECT,0,&a);return a;}
inline int widthFor(HWND w){auto a=areaFor(w);return max(1,int(a.right-a.left));}
inline bool resized(HWND w){
    auto& cache=layoutFor(w);
    return !cache.sheets.empty() && widthFor(w)!=cache.width;
}
inline int pad(){return px(9);}
inline int barHeight(){return px(16);}
inline int lineY(HWND w,int pos){
    POINTL pt{};send(w,EM_POSFROMCHAR,reinterpret_cast<WPARAM>(&pt),pos);
    return pt.y;
}
struct PaintFonts{
    HDC dc;
    HFONT variants[8]{};
    HGDIOBJ saved;
    int current=-1,base=0;
    LPCWSTR family;
    int resolution,em;
    PaintFonts(HDC device,LPCWSTR name,int height,int res):dc(device),saved(GetCurrentObject(device,OBJ_FONT)),
        family(name),resolution(res),em(height){apply(0);}
    explicit PaintFonts(HDC device):PaintFonts(device,cfg.face.c_str(),px(max(12,MulDiv(viewPoints(),96,72)-1)),dpi){}
    int unit(int n)const{return MulDiv(n,resolution,96);}
    ~PaintFonts(){
        SelectObject(dc,saved);
        for(auto f:variants)if(f)DeleteObject(f);
    }
    void apply(int flags){
        int key=base|(flags&(formato::Heavy|formato::Slanted))|((flags&formato::MonoFont)?4:0);
        if(key==current)return;
        auto& face=variants[key];
        if(!face){
            bool code=(key&4)!=0;
            face=CreateFontW(-em,0,0,0,key&formato::Heavy?700:400,(key&formato::Slanted)!=0,FALSE,FALSE,
                DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,code?L"Consolas":family);
        }
        SelectObject(dc,face);current=key;
    }
    int choose(bool header){
        base=header?formato::Heavy:0;apply(0);
        TEXTMETRICW tm{};GetTextMetricsW(dc,&tm);return int(tm.tmHeight)+unit(1);
    }
};
inline int pixels(HDC dc,View s){
    SIZE size{};if(!s.empty())GetTextExtentPoint32W(dc,s.data(),length(s),&size);
    return int(size.cx);
}
// A cell is a display-only projection. Link destinations are ranges in
// the original cell. Styles and wrapping use offsets in its visible text.
struct CellText {
    struct LinkRun { Range show,target; };
    struct Run { int end;unsigned flags;Range target; };
    View source;
    wstring display;
    vector<LinkRun> links;
    vector<int> offsets;
    int rawAt(int i)const{
        if(offsets.empty())return clamp(i,0,length(source));
        return i<0?offsets.front():i>=int(offsets.size())?offsets.back()+1:offsets[i];
    }
    int visibleAt(int raw)const{
        if(offsets.empty())return clamp(raw,0,length(source));
        return int(std::lower_bound(offsets.begin(),offsets.end(),raw)-offsets.begin());
    }
    vector<Run> runs;
    View text()const{return runs.empty()?source:View(display);}
    explicit CellText(View s):source(s){
        if(s.find_first_of(L"*_~=\\[\x60")==View::npos)return;
        Projection parsed;parsed.inlineText(s,0,length(s),0,Projection::InlineMode::Cell);
        if(parsed.spans.empty() || parsed.text.empty())return;
        display=std::move(parsed.text);
        offsets=std::move(parsed.source);
        stylesOf(parsed,0,0);
    }
    // Printed paragraphs already have a clean projection. Their link targets
    // use document offsets, while a table cell uses offsets into its own text.
    CellText(View clean,const Projection& parsed,size_t first,int origin):source(clean){
        if(first>=parsed.spans.size() || parsed.spans[first].show.a>=origin+length(clean))return;
        display=clean;
        stylesOf(parsed,first,origin);
    }
    void stylesOf(const Projection& parsed,size_t first,int origin){
        vector<unsigned char> styles(display.size());
        for(size_t n=first;n<parsed.spans.size();++n){
            auto f=parsed.spans[n];
            f.show.a-=origin;f.show.b-=origin;
            if(f.show.a>=length(display))break;
            if(f.show.a<0 || f.show.b>length(display))continue;
            int mask=0;
            switch(f.style){
                case Bold:mask=formato::Heavy;break;
                case Italic:mask=formato::Slanted;break;
                case Strike:mask=formato::Crossed;break;
                case Code:case CodeBlock:case Fence:mask=formato::MonoFont;break;
                case Highlight:mask=formato::Highlighted;break;
                case Link:links.push_back({f.show,f.target});continue;
                default:continue;
            }
            for(int i=f.show.a;i<f.show.b;++i)styles[i]|=static_cast<unsigned char>(mask);
        }
        size_t link=0;
        for(int at=0;at<length(display);){
            while(link<links.size() && links[link].show.b<=at)++link;
            int end=length(display);Range target{};
            if(link<links.size()){
                const auto& f=links[link];
                if(at<f.show.a)end=f.show.a;
                else{end=f.show.b;target=f.target;}
            }
            int i=at+1;
            while(i<end && styles[i]==styles[at])++i;
            runs.push_back({i,styles[at],target});at=i;
        }
    }
    // Visit only the style runs intersecting this line. The plain-text
    // path needs no allocation, including for ordinary numeric columns.
    template<class Visit> void pieces(PaintFonts& fonts,View line,Visit visit)const{
        if(line.empty())return;
        if(runs.empty()){fonts.apply(0);visit(line,0,Range{});return;}
        int at=int(line.data()-display.data()),last=at+length(line);
        auto part=std::upper_bound(runs.begin(),runs.end(),at,[](int a,const Run& r){return a<r.end;});
        for(;at<last && part!=runs.end();++part){
            int end=min(part->end,last);
            fonts.apply(part->flags);
            if(!visit(View(display).substr(at,end-at),part->flags,part->target))break;
            at=end;
        }
    }
    int width(PaintFonts& fonts,View line)const{
        int sum=0;
        pieces(fonts,line,[&](View part,unsigned,Range){sum+=pixels(fonts.dc,part);return true;});
        return sum;
    }
    // Break on words, even when a word spans different fonts. Never split
    // a UTF-16 surrogate pair at the right edge.
    int lines(PaintFonts& fonts,int room,vector<View>* out=nullptr)const{
        int count=0;
        for(View s=text();!s.empty();){
            int take=0,left=room;
            pieces(fonts,s,[&](View part,unsigned,Range){
                int fit=0;SIZE extent{};
                int size=min(4096,length(part));
                if(!GetTextExtentExPointW(fonts.dc,part.data(),size,max(0,left),&fit,nullptr,&extent))fit=size;
                take+=fit;left-=int(extent.cx);
                return fit==length(part);
            });
            if(take<length(s)){
                int cut=take;
                if(!iswspace(s[take]))while(cut>0 && !iswspace(s[cut-1]))--cut;
                if(cut>0)take=cut;
                take=max(1,take);
                if(take<length(s) && s[take]>=0xdc00 && s[take]<=0xdfff)take+=take==1?1:-1;
            }
            if(out)out->push_back(trim(s.substr(0,take)));
            ++count;s=trim(s.substr(take));
        }
        return max(1,count);
    }
};
template<class Visit> inline void blocks(const Projection& p,Visit visit){
    size_t ordinal=0;
    for(size_t i=0;i<p.spans.size();){
        auto& spans=p.spans;
        if(spans[i].style!=Table){++i;continue;}
        size_t first=i++;
        while(i<spans.size() && spans[i].style==Table && spans[i-1].raw.b+1==spans[i].raw.a)++i;
        if(i-first>=2 && spans[first+1].target.a && !visit(first,i,ordinal++))break;
    }
}
inline Row cellsOf(const Document& file,const Span& s){
    return split(View(file.raw).substr(s.raw.a,s.raw.size()));
}
inline void measureRows(HWND w,const Projection& view,const Document& file){
    auto& cache=layoutFor(w);
    auto previous=std::move(cache.sheets);
    cache.sheets.clear();
    const bool same=cache.file==&file;
    cache.file=&file;cache.width=widthFor(w);
    if(std::none_of(view.spans.begin(),view.spans.end(),[](const Span& f){return f.style==Table;}))return;
    HDC dc=GetDC(w);if(!dc)return;
    {
        PaintFonts fonts(dc);
        // Query all line counts before changing the paragraph layout. Apply
        // adjacent rows with equal spacing in a single RichEdit operation.
        struct Spacing { Range range; int height; };
        vector<Spacing> changes;
        blocks(view,[&](size_t first,size_t end,size_t number){
            auto& g=cache.sheets.emplace_back();
            auto& spans=view.spans;
            g.rules=cellsOf(file,spans[first+1]);
            if(!isRule(g.rules))return true;
            int cols=int(g.rules.size());
            vector<int> widths(cols,px(56));
            int padding=2*pad()+px(4);
            if(cfg.slideTables){
                for(size_t j=first;j<end;++j){
                    if(j==first+1)continue;
                    fonts.choose(j==first);
                    auto cells=cellsOf(file,spans[j]);
                    if(int(cells.size())>cols)return true;
                    for(int c=0;c<int(cells.size());++c){
                        CellText cell(cells[c]);
                        widths[c]=max(widths[c],cell.width(fonts,cell.text())+padding);
                    }
                }
            }else{
                // Preserve room for at least one wide glyph on unusually dense tables.
                int minimum=padding+max(px(16),MulDiv(viewPoints(),dpi,72));
                std::fill(widths.begin(),widths.end(),minimum);
            }
            int total=0;for(int n:widths)total+=n;
            int extra=max(0,cache.width-total);
            g.edge.push_back(0);
            for(int c=0;c<cols;++c)g.edge.push_back(g.edge.back()+widths[c]+extra*(c+1)/cols-extra*c/cols);
            if(same && number<previous.size())g.offset=min(previous[number].offset,g.limit(cache.width));
            g.heights.resize(end-first);
            for(size_t j=first;j<end;++j){
                auto& s=spans[j];
                if(j==first+1){g.heights[1]=1;continue;}
                int step=fonts.choose(j==first),count=1;
                auto cells=cellsOf(file,s);
                if(int(cells.size())>cols){g.edge.clear();return true;}
                for(int c=0;c<int(cells.size());++c){
                    int space=g.edge[c+1]-g.edge[c]-2*pad()-2;
                    count=max(count,CellText(cells[c]).lines(fonts,space));
                }
                int needed=count*step+px(15);
                if(j+1==end && g.limit(cache.width))needed+=barHeight();
                // RichEdit may already have wrapped the backing paragraph.
                // Distribute the required height over its actual display lines.
                int a=int(send(w,EM_EXLINEFROMCHAR,0,s.show.a));
                int b=int(send(w,EM_EXLINEFROMCHAR,0,s.show.b-1));
                int rows=max(1,b-a+1);
                int lineHeight=max(1,(needed+rows-1)/rows);
                if(!changes.empty() && changes.back().height==lineHeight && changes.back().range.b+1==s.show.a)
                    changes.back().range.b=s.show.b;
                else changes.push_back({s.show,lineHeight});
                g.heights[j-first]=rows*lineHeight;
            }
            return true;
        });
        PARAFORMAT2 pf{};pf.cbSize=sizeof(pf);
        pf.dwMask=PFM_SPACEAFTER|PFM_SPACEBEFORE|PFM_LINESPACING;
        pf.bLineSpacingRule=4;
        for(auto& change:changes){
            pf.dyLineSpacing=MulDiv(change.height,1440,dpi);
            selectRange(w,change.range);ptr(w,EM_SETPARAFORMAT,0,&pf);
        }
    }
    ReleaseDC(w,dc);
}

inline void measure(HWND w,const Projection& view,const Document& file){
    measureRows(w,view,file);
    // A taller table may cause RichEdit to add a vertical scrollbar while
    // formatting. Measure once more against the resulting client width.
    if(resized(w))measureRows(w,view,file);
    auto& cache=layoutFor(w);
    cache.scrollable=std::any_of(cache.sheets.begin(),cache.sheets.end(),
        [&](const Sheet& g){return g.extent()>cache.width;});
}
struct OnScreen{
    HWND pane;
    const Document& file;
    const Projection& view;
    Sheet& sheet;
    size_t first,end;
    RECT area;
    int top,bottom;
    RECT track()const{
        int y=min(bottom,int(area.bottom));
        if(!sheet.limit(area.right-area.left) || y-top<=barHeight())return {};
        return {area.left,y-barHeight(),area.right,y};
    }
    RECT thumb()const{
        auto t=track();int width=t.right-t.left;
        if(!width)return {};
        int size=clamp(MulDiv(width,width,sheet.extent()),min(width,px(38)),width);
        t.left+=MulDiv(width-size,sheet.offset,sheet.limit(width));t.right=t.left+size;
        return t;
    }
    int rowY(size_t j)const{
        if(j==first)return top;
        return j==end?bottom:lineY(pane,view.spans[j].show.a);
    }
    int rowBottom(size_t j)const{
        int bottomY=rowY(j+1);
        if(j+1==end && sheet.limit(area.right-area.left))bottomY-=barHeight();
        return bottomY;
    }
    size_t rowAt(int y)const{
        size_t lo=first,hi=end;
        while(lo+1<hi){
            auto mid=lo+(hi-lo)/2;
            if(rowY(mid)>y)hi=mid;else lo=mid;
        }
        return lo;
    }
};
template<class Visit> inline void visibleSheets(HWND w,Visit visit){
    if(busy || !ready || active<0)return;
    bool other=sidePane.open() && w==sidePane.window();
    if(other?(sidePane.stale || sidePane.mode==Source):(w!=surface() || doc().mode==Source))return;
    auto& cache=layoutFor(w);
    auto& file=other?sidePane.file():doc();
    if(cache.sheets.empty() || cache.file!=&file)return;
    auto& view=other?sidePane.view:projection;
    auto area=areaFor(w);
    // EM_POSFROMCHAR for every table above the viewport makes each scroll
    // frame more expensive near the end of a long document. Keep one line
    // of overlap for a partially clipped last row.
    auto line=send(w,EM_GETFIRSTVISIBLELINE);
    int start=line>1?int(send(w,EM_LINEINDEX,line-1)):0;
    blocks(view,[&](size_t first,size_t end,size_t number){
        if(number>=cache.sheets.size())return false;
        auto& sheet=cache.sheets[number];
        auto& last=view.spans[end-1];
        if(last.show.b<start || !sheet.extent() || sheet.heights.size()!=end-first)return true;
        int top=lineY(w,view.spans[first].show.a);
        if(top>=area.bottom)return false;
        int bottom=last.show.b<length(view.text)?lineY(w,last.show.b+1):
                   lineY(w,last.show.a)+sheet.heights.back();
        if(bottom<=area.top)return true;
        OnScreen table{w,file,view,sheet,first,end,area,top,bottom};
        return visit(table);
    });
}
inline int alignedX(const wstring& rule,int left,int room,int width){
    if(rule.back()!=':')return left;
    return left+(room-width)/(rule.front()==':'?2:1);
}
// Paint and pointer hit testing must use identical line breaks, alignment,
// scroll offsets and GDI metrics. A label may span several visual lines.
template<class Visit> inline void cellRuns(PaintFonts& fonts,const OnScreen& t,int top,int bottom,int c,
        const CellText& cell,int step,vector<View>& parts,Visit visit){
    const auto& g=t.sheet;
    int left=t.area.left-g.offset+g.edge[c],room=g.edge[c+1]-g.edge[c]-2*pad()-2;
    parts.clear();int count=cell.lines(fonts,room,&parts);
    int y=top+max(1,(bottom-top-step*count)/2);
    for(auto line:parts){
        if(y>=t.area.bottom)break;
        if(!line.empty() && y+step>t.area.top){
            int x=alignedX(g.rules[c],left+pad()+1,room,cell.width(fonts,line));
            cell.pieces(fonts,line,[&](View part,unsigned flags,Range target){
                int right=x+pixels(fonts.dc,part);
                visit(part,RECT{x,y,right,min(bottom-1,y+step)},target,flags);
                x=right;return true;
            });
        }
        y+=step;
    }
}
// Screen and PDF use the same styled runs, link ink and decorations.
inline void drawRun(HDC dc,View part,RECT r,RECT box,const Palette& p,COLORREF ink,
                    bool link,unsigned style,int stroke,const int* advances=nullptr){
    bool high=(style&formato::Highlighted)!=0,code=(style&formato::MonoFont)!=0;
    auto color=high?p.highlightInk():link?p.link:code?p.syntax:ink;
    RECT bg{};
    if((high || code) && IntersectRect(&bg,&r,&box))rect(dc,bg,high?p.highlightBg():p.code);
    SetTextColor(dc,color);
    ExtTextOutW(dc,r.left,r.top,ETO_CLIPPED,&box,part.data(),UINT(part.size()),advances);
    if(link)rect(dc,{r.left,r.bottom-2*stroke,r.right,r.bottom-stroke},color);
    if(style&formato::Crossed){
        auto mid=(r.top+r.bottom)/2;
        rect(dc,{r.left,mid,r.right,mid+stroke},color);
    }
}
struct CellSlice{ View text;int start; };
// Keep the original start even for empty cells and escaped separators.
inline CellSlice nextCell(View row,int origin,int& start){
    if(start>=length(row))return {{},-1};
    int end=start;
    while(end<length(row) && !pipe(row,end))++end;
    auto text=trim(row.substr(start,end-start));
    int pos=text.empty()?(start+end)/2:int(text.data()-row.data());
    start=end+1;
    return {text,origin+pos};
}
inline CellSlice slice(const OnScreen& t,size_t j,int col){
    auto& span=t.view.spans[j];
    auto row=View(t.file.raw).substr(span.raw.a,span.raw.size());
    int start=1;
    while(col-->0)nextCell(row,span.raw.a,start);
    return nextCell(row,span.raw.a,start);
}
// Clip a second pass of the same shaped run. Drawing three separate
// strings would change kerning at the two selection boundaries.
inline void markRun(HDC dc,View part,RECT r,RECT box,Range selected){
    int a=clamp(selected.a,0,length(part)),b=clamp(selected.b,0,length(part));
    if(a>=b)return;
    RECT mark{r.left+pixels(dc,part.substr(0,a)),r.top,r.left+pixels(dc,part.substr(0,b)),r.bottom};
    RECT clip{};
    if(!IntersectRect(&clip,&box,&mark))return;
    SetBkColor(dc,GetSysColor(COLOR_HIGHLIGHT));
    SetTextColor(dc,GetSysColor(COLOR_HIGHLIGHTTEXT));
    ExtTextOutW(dc,r.left,r.top,ETO_OPAQUE|ETO_CLIPPED,&clip,part.data(),UINT(part.size()),nullptr);
}
inline void paintSheet(HDC dc,PaintFonts& fonts,OnScreen& table,Range sel){
    auto& g=table.sheet;auto area=table.area;
    int x0=area.left-g.offset;
    auto track=table.track();
    int stop=track.bottom?track.top:area.bottom;
    int state=SaveDC(dc);
    IntersectClipRect(dc,area.left,area.top,area.right,stop);
    vector<View> parts;
    int y=0;
    for(size_t j=table.rowAt(area.top);j<table.end;++j){
        auto& s=table.view.spans[j];
        y=table.rowY(j);
        if(y>=stop)break;
        int bottom=table.rowBottom(j);
        if(bottom<=area.top)continue;
        bool head=j==table.first;
        bool marked=!sel.empty() && sel.a<s.show.b && sel.b>s.show.a;
        rect(dc,{area.left,y,area.right,bottom},pal.grid);
        if(j==table.first+1)continue;
        int step=fonts.choose(head);
        auto row=View(table.file.raw).substr(s.raw.a,s.raw.size());
        int start=1;
        for(int c=0;c<int(g.rules.size());++c){
            auto source=nextCell(row,s.raw.a,start);
            int left=x0+g.edge[c],right=x0+g.edge[c+1];
            if(right<=area.left || left>=area.right)continue;
            RECT box{left+1,y+(head?1:0),right-(c+1==int(g.rules.size())?1:0),bottom-1};
            rect(dc,box,head?pal.headBg:((j-table.first)%2?pal.alternate:pal.cellBg));
            if(source.start<0)continue;
            CellText cell(source.text);
            Range selected{};
            if(marked)selected={cell.visibleAt(table.view.right(sel.a)-source.start),
                                cell.visibleAt(table.view.left(sel.b)-source.start)};
            cellRuns(fonts,table,y,bottom,c,cell,step,parts,[&](View part,RECT r,Range target,unsigned style){
                drawRun(dc,part,r,box,pal,head?pal.headText:pal.cellText,!target.empty(),style,max(1,px(1)));
                if(!selected.empty()){
                    int at=int(part.data()-cell.text().data());
                    markRun(dc,part,r,box,{selected.a-at,selected.b-at});
                }
            });
        }
    }
    RestoreDC(dc,state);fonts.current=-1;
    if(track.bottom){
        rect(dc,track,pal.bg);
        auto rail=track,knob=table.thumb();
        InflateRect(&rail,0,-px(6));InflateRect(&knob,0,-px(4));
        rect(dc,rail,pal.border,px(4));rect(dc,knob,pal.muted,px(7));
    }
}
// These grid writes use GetDC outside BeginPaint. Windows blinks the
// caret by inverting the pixels underneath it. Erase it before replacing
// those pixels, or the next blink/move leaves a stationary line behind.
class GridCaretGuard {
    HWND owner=nullptr;
public:
    GridCaretGuard(HWND pane,const RECT& damage){
        GUITHREADINFO gui{sizeof gui};RECT overlap{};
        if(pane && GetGUIThreadInfo(GetCurrentThreadId(),&gui) && gui.hwndCaret==pane &&
           IntersectRect(&overlap,&gui.rcCaret,&damage) && HideCaret(pane))owner=pane;
    }
    GridCaretGuard(const GridCaretGuard&)=delete;
    GridCaretGuard& operator=(const GridCaretGuard&)=delete;
    ~GridCaretGuard(){if(owner)ShowCaret(owner);}
};
inline void paintGrid(HWND w,HDC output=nullptr){
    if(layoutFor(w).sheets.empty())return;
    auto dc=output?output:GetDC(w);if(!dc)return;
    int state=SaveDC(dc);
    auto area=areaFor(w);
    GridCaretGuard caret(output?nullptr:w,area);
    IntersectClipRect(dc,area.left,area.top,area.right+px(6),area.bottom);
    SetBkMode(dc,TRANSPARENT);
    {
        PaintFonts fonts(dc);
        auto sel=selection(w);
        visibleSheets(w,[&](OnScreen& t){
            // RichEdit can shade the paragraph mark just past the last column.
            rect(dc,{area.right,t.top,area.right+px(6),t.bottom},pal.bg);
            paintSheet(dc,fonts,t,sel);return true;
        });
    }
    RestoreDC(dc,state);
    if(!output)ReleaseDC(w,dc);
}
struct CellHit {
    int index=-1;
    Range target{};
    POINT caret{-3000,-3000};
    int offset=0,rawStart=0,rawLength=0,column=0,glyph=-1;
    int x=0,y=0,line=0,lines=1,step=0;
    size_t row=0;
};

inline int boundary(View s,int i){
    if(i>0 && i<length(s) && s[i]>=0xdc00 && s[i]<=0xdfff)--i;
    return i;
}
// The RichEdit backing rows contain pipes, URLs and tabs. Translate both
// directions through the same line boxes and GDI font metrics as paintSheet.
inline CellHit locateCell(OnScreen& t,size_t j,int col,POINT pt,int source=-1){
    if(j==t.first+1)j=t.first;
    auto part=slice(t,j,col);
    if(part.start<0)return {};
    CellText value(part.text);
    auto text=value.text();
    CellHit hit;hit.column=col;hit.row=j;hit.rawStart=part.start;hit.rawLength=length(part.text);
    int top=t.rowY(j),bottom=t.rowBottom(j);
    int left=t.area.left-t.sheet.offset+t.sheet.edge[col],room=t.sheet.edge[col+1]-t.sheet.edge[col]-2*pad()-2;
    auto dc=GetDC(t.pane);if(!dc)return {};
    {
        PaintFonts fonts(dc);
        int step=fonts.choose(j==t.first);
        vector<View> parts;
        int count=value.lines(fonts,room,&parts);
        int y=top+max(1,(bottom-top-step*count)/2);
        int at=source<0?0:value.visibleAt(source-part.start);
        int k=0;
        if(source<0)k=clamp((int(pt.y)-y)/step,0,count-1);
        else while(k+1<count && at>=int(parts[k+1].data()-text.data()))++k;
        View line=parts.empty()?View{}:parts[k];
        int base=line.empty()?0:int(line.data()-text.data());
        int x=alignedX(t.sheet.rules[col],left+pad()+1,room,value.width(fonts,line));
        y+=k*step;
        if(source<0){
            int distance=pt.x-x;
            value.pieces(fonts,line,[&](View s,unsigned,Range target){
                int size=pixels(dc,s);
                if(distance>=size){distance-=size;at+=length(s);return true;}
                if(distance>=0 && pt.y>=y && pt.y<y+step && !target.empty())
                    hit.target={part.start+target.a,part.start+target.b};
                int fit=0;SIZE ext{};
                GetTextExtentExPointW(dc,s.data(),length(s),max(0,distance),&fit,nullptr,&ext);
                fit=boundary(s,fit);
                int next=min(length(s),fit+1);
                if(boundary(s,next)<next)++next;
                hit.glyph=base+at+fit;
                if(2*distance>pixels(dc,s.substr(0,fit))+pixels(dc,s.substr(0,next)))fit=next;
                at+=fit;return false;
            });
            at+=base;
        }
        at=boundary(text,at);
        int local=clamp(at-base,0,length(line));
        x+=value.width(fonts,line.substr(0,local));
        auto area=t.area;
        auto track=t.track();if(track.bottom)area.bottom=track.top;
        if(x>=area.left && x<area.right && y>=area.top && y+step<=area.bottom)
            hit.caret={x,y};
        hit.x=x;hit.y=y;hit.line=k;hit.lines=count;hit.step=step;
        if(hit.glyph<0)hit.glyph=at;
        hit.offset=at;hit.index=t.view.visible(part.start+value.rawAt(at));
    }
    ReleaseDC(t.pane,dc);
    return hit;
}
inline CellHit cellHit(HWND w,POINT pt){
    CellHit result;
    visibleSheets(w,[&](OnScreen& t){
        auto track=t.track();
        if(!PtInRect(&t.area,pt) || pt.y<t.top || pt.y>=t.bottom || PtInRect(&track,pt))return true;
        result=locateCell(t,t.rowAt(pt.y),t.sheet.column(pt.x-t.area.left),pt);
        return false;
    });
    return result;
}
template<class Visit> inline bool atPosition(HWND w,int index,Visit visit){
    if(!ready || busy || active<0 || w!=surface() || doc().mode==Source || layoutFor(w).sheets.empty() || layoutFor(w).measuring)return false;
    if(index<0 || index>length(projection.text))return false;
    int raw=projection.caret(index);
    int start=lineStart(doc().raw,raw);
    auto j=projection.firstSpan(start);
    if(j==projection.spans.size() || projection.spans[j].raw.a!=start || projection.spans[j].style!=Table)return false;
    bool handled=false;
    visibleSheets(w,[&](OnScreen& t){
        if(j<t.first || j>=t.end)return true;
        auto row=View(t.file.raw).substr(start,t.view.spans[j].raw.size());
        int col=0;
        for(int i=1;i<raw-start && i<length(row)-1;++i)if(pipe(row,i))++col;
        col=min(col,int(t.sheet.rules.size())-1);
        auto hit=locateCell(t,j,col,{},raw);
        if(hit.index>=0)handled=visit(t,hit);
        return false;
    });
    return handled;
}
template<class Visit> inline bool atCaret(HWND w,Visit visit){
    if(!ready || busy || active<0 || w!=surface() || doc().mode==Source || layoutFor(w).sheets.empty())return false;
    auto sel=selection(w);return sel.empty() && atPosition(w,sel.a,visit);
}
// Entering with arrow keys from a normal paragraph can land on a tab,
// a hidden destination or the Markdown separator. Snap to a real glyph.
inline void snapCaret(HWND w){
    atCaret(w,[&](OnScreen&,const CellHit& hit){
        if(selection(w).a!=hit.index)selectRange(w,{hit.index,hit.index});
        return true;
    });
}
inline void placeCaret(HWND w){
    if(GetFocus()!=w)return;
    atCaret(w,[&](OnScreen&,const CellHit& hit){
        SetCaretPos(hit.caret.x,hit.caret.y);return true;
    });
}
// Native rows store Markdown, including the hidden parts of links.
// Selection anchors and word movement within a cell use visible offsets.
inline int anchor=-1;
inline int fixedEnd(Range r){return anchor==r.b?r.b:r.a;}
inline void setCellSelection(HWND w,int start,const CellText& cell,int fixed,int moving){
    auto index=[&](int i,int other){
        int raw=i>other?cell.rawAt(i-1)+1:cell.rawAt(i);
        return projection.visible(start+raw);
    };
    anchor=index(fixed,moving);
    send(w,EM_SETSEL,anchor,index(moving,fixed));
}
inline bool wordChar(wchar_t c){
    return iswalnum(c) || c=='_' || quechua::apostrophe(c) || (c>=0x300 && c<=0x36f);
}
inline Range wordInCell(View text,int at){
    if(text.empty())return {};
    int a=boundary(text,min(at,length(text)-1)),b=a+1;
    if(wordChar(text[a])){
        while(a>0 && wordChar(text[a-1]))--a;
        while(b<length(text) && wordChar(text[b]))++b;
    }else if(boundary(text,b)<b)++b;
    return {a,b};
}
inline HWND dragPane=nullptr;
inline CellHit dragStart;
inline bool gridPointer(HWND w,UINT msg,WPARAM key,LPARAM lp){
    if(dragPane==w && (msg==WM_CAPTURECHANGED || msg==WM_CANCELMODE || msg==WM_KILLFOCUS)){
        dragPane=nullptr;if(GetCapture()==w)ReleaseCapture();
    }
    if(w!=surface() || doc().mode==Source || layoutFor(w).sheets.empty())return false;
    POINT pt{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
    if((msg==WM_LBUTTONDOWN || msg==WM_LBUTTONDBLCLK) && !(key&MK_CONTROL)){
        auto hit=cellHit(w,pt);
        if(hit.index<0)return false;
        SetFocus(w);pending=0;doc().history.grouping=false;
        CellText value(View(doc().raw).substr(hit.rawStart,hit.rawLength));
        if(msg==WM_LBUTTONDBLCLK){
            auto word=wordInCell(value.text(),hit.glyph);
            setCellSelection(w,hit.rawStart,value,word.a,word.b);
            syncLive();return true;
        }
        dragStart=hit;
        if(key&MK_SHIFT){
            int raw=projection.caret(fixedEnd(selection(w)))-hit.rawStart;
            if(raw>=0 && raw<=hit.rawLength)dragStart.offset=value.visibleAt(raw);
        }
        dragPane=w;SetCapture(w);
        setCellSelection(w,hit.rawStart,value,dragStart.offset,hit.offset);
        placeCaret(w);return true;
    }
    if(dragPane!=w || (msg!=WM_MOUSEMOVE && msg!=WM_LBUTTONUP))return false;
    // Hit-test against the original cell even if the pointer strays into
    // another column or passes the last wrapped line during a drag.
    visibleSheets(w,[&](OnScreen& t){
        size_t row=dragStart.row;
        int col=dragStart.column;
        if(row<t.first || row>=t.end || col>=int(t.sheet.rules.size()))return true;
        auto part=slice(t,row,col);
        if(part.start!=dragStart.rawStart)return false;
        auto hit=locateCell(t,row,col,pt);
        if(hit.index<0)return false;
        CellText value(part.text);
        int end=hit.offset;
        if(pt.y<t.rowY(row))end=0;
        else if(pt.y>=t.rowBottom(row))end=length(value.text());
        setCellSelection(w,part.start,value,dragStart.offset,end);
        return false;
    });
    if(msg==WM_LBUTTONUP){
        dragPane=nullptr;if(GetCapture()==w)ReleaseCapture();
        syncLive();
    }
    placeCaret(w);return true;
}
// Resolve the actual text between the two pipes. A selection spanning
// multiple cells or starting outside a grid keeps normal document behavior.
template<class Visit> inline bool inCell(HWND w,Range selected,Visit visit){
    if(!ready || busy || active<0 || w!=surface() || doc().mode==Source ||
       layoutFor(w).sheets.empty() || selected.b>length(projection.text))return false;
    auto raw=projection.map(selected);
    int start=lineStart(doc().raw,raw.a);
    auto j=projection.firstSpan(start);
    if(j==projection.spans.size())return false;
    const auto& span=projection.spans[j];
    if(span.raw.a!=start || span.style!=Table || span.target.a || raw.b>span.raw.b)return false;
    auto row=View(doc().raw).substr(start,span.raw.size());
    int cursor=1;
    while(cursor<length(row)){
        auto part=nextCell(row,start,cursor);
        if(part.start>raw.a)return false;
        if(raw.b>part.start+length(part.text))continue;
        CellText value(part.text);
        Range offsets{value.visibleAt(raw.a-part.start),value.visibleAt(raw.b-part.start)};
        return visit(part,value,offsets);
    }
    return false;
}
// Apply replacements to a cell's inline projection, so cutting through an
// emphasized word or a link cannot leave half a Markdown delimiter behind.
inline void adjustCellEdit(Range selected,Patch& patch){
    if(selected.empty() || layoutFor(surface()).sheets.empty())return;
    inCell(surface(),selected,[&](CellSlice part,const CellText& value,Range r){
        if(value.offsets.empty() || r.empty())return false;
        Projection local;local.size=length(part.text);
        local.inlineText(part.text,0,local.size,0,Projection::InlineMode::Cell);
        patch=local.change(part.text,r,std::move(patch.text));
        patch.range.a+=part.start;patch.range.b+=part.start;
        return true;
    });
}
inline bool copyCell(HWND w,bool cut){
    if((cut && !editable(w)) || layoutFor(w).sheets.empty())return false;
    auto sel=selection(w);
    if(sel.empty())return false;
    return inCell(w,sel,[&](CellSlice,const CellText& value,Range r){
        if(r.empty())return false;
        if(copyTextToClipboard(wstring(value.text().substr(r.a,r.size()))) && cut){
            Patch patch{projection.map(sel),L""};
            adjustCellEdit(sel,patch);
            replaceRange(patch.range,patch.text);
        }
        return true;
    });
}
inline bool selectCell(HWND w){
    return inCell(w,selection(w),[&](CellSlice part,const CellText& value,Range r){
        if(r.a==0 && r.b==length(value.text()))return false;
        setCellSelection(w,part.start,value,0,length(value.text()));syncLive();return true;
    });
}
inline bool extendCell(HWND w,WPARAM key,bool ctrl){
    auto sel=selection(w);
    return atPosition(w,sel.a,[&](OnScreen& t,CellHit hit){
        auto part=slice(t,hit.row,hit.column);
        if(projection.left(sel.b)>part.start+length(part.text))return false;
        CellText value(part.text);View text=value.text();
        int from=hit.offset,to=sel.empty()?from:value.visibleAt(projection.left(sel.b)-part.start);
        if(fixedEnd(sel)==sel.b)std::swap(from,to);
        int n=length(text);
        if(key==VK_HOME || (ctrl && key==VK_UP))to=0;
        else if(key==VK_END || (ctrl && key==VK_DOWN))to=n;
        else if(key==VK_LEFT && to){
            if(ctrl){
                while(to && iswspace(text[to-1]))--to;
                if(to)to=wordInCell(text,to-1).a;
            }else to=boundary(text,to-1);
        }else if(key==VK_RIGHT && to<n){
            if(ctrl){
                to=wordInCell(text,to).b;
                while(to<n && iswspace(text[to]))++to;
            }else{++to;if(boundary(text,to)<to)++to;}
        }else if(key==VK_UP || key==VK_DOWN){
            auto p=locateCell(t,hit.row,hit.column,{},part.start+value.rawAt(to));
            if(key==VK_UP && !p.line)to=0;
            else if(key==VK_DOWN && p.line+1==p.lines)to=n;
            else to=locateCell(t,hit.row,hit.column,{p.x,p.y+(key==VK_UP?-1:p.step)}).offset;
        }
        setCellSelection(w,part.start,value,from,to);syncLive();placeCaret(w);return true;
    });
}
inline bool gridKey(HWND w,UINT msg,WPARAM key){
    if(composing || GetKeyState(VK_MENU)<0 || layoutFor(w).sheets.empty() || doc().mode==Source)return false;
    bool shift=GetKeyState(VK_SHIFT)<0,ctrl=GetKeyState(VK_CONTROL)<0;
    if(msg==WM_KEYDOWN && shift && key>=VK_END && key<=VK_DOWN)
        return extendCell(w,key,ctrl);
    if(ctrl)return false;
    if(msg==WM_CHAR && (key==VK_TAB || key==VK_RETURN || key==VK_BACK))
        return atCaret(w,[](OnScreen&,CellHit){return true;});
    if(msg!=WM_KEYDOWN || (shift && key!=VK_TAB) ||
       !(key==VK_HOME || key==VK_END || key==VK_LEFT || key==VK_RIGHT || key==VK_UP || key==VK_DOWN ||
         key==VK_TAB || key==VK_RETURN || key==VK_DELETE || key==VK_BACK))return false;
    return atCaret(w,[&](OnScreen& t,CellHit hit){
        size_t j=hit.row;
        int col=hit.column,n=int(t.sheet.rules.size());
        auto part=slice(t,j,col);
        CellText value(part.text);View text=value.text();
        int pos=hit.offset;
        if(key==VK_DELETE || key==VK_BACK){
            if(doc().mode!=Visual)return true;
            int a=pos-(key==VK_BACK?1:0),b=a+1;
            if(a<0 || b>length(text))return true;
            a=boundary(text,a);if(boundary(text,b)<b)++b;
            Projection cell;cell.size=length(part.text);
            cell.inlineText(part.text,0,cell.size,0,Projection::InlineMode::Cell);
            auto patch=cell.change(part.text,{a,b},L"");
            replaceRange({part.start+patch.range.a,part.start+patch.range.b},patch.text);
            placeCaret(w);return true;
        }
        // Walk wrapped lines before moving to an adjacent row.
        if((key==VK_UP && hit.line>0) || (key==VK_DOWN && hit.line+1<hit.lines)){
            auto next=locateCell(t,j,col,{hit.x,hit.y+(key==VK_UP?-1:hit.step)});
            if(next.index>=0){
                selectRange(w,{next.index,next.index});syncLive(UINT(key));placeCaret(w);
            }
            return true;
        }
        if(key==VK_LEFT)--pos;
        if(key==VK_RIGHT)++pos;
        if(key==VK_TAB)pos=shift?-1:length(text)+1;
        if(key==VK_HOME)pos=0;
        if(key==VK_END)pos=length(text);
        bool before=pos<0,after=pos>length(text);
        if(before)--col;
        if(after)++col;
        bool up=key==VK_UP || col<0,down=key==VK_DOWN || key==VK_RETURN || col==n;
        if(col<0)col=n-1;
        if(col==n)col=0;
        int index=-1;
        if(up && j==t.first){
            index=max(0,t.view.spans[t.first].show.a-1);
            if(!t.view.spans[t.first].show.a)return true;
        }else if(down && j+1==t.end){
            index=t.view.spans[j].show.b+1;
            if(index>length(t.view.text))return true;
        }else{
            if(up)j-=j==t.first+2?2:1;
            if(down)j+=j==t.first?2:1;
            if(j>=t.end)return true;
            auto next=slice(t,j,col);if(next.start<0)return true;
            CellText dst(next.text);
            pos=before?length(dst.text()):after?0:min(pos,length(dst.text()));
            if(boundary(dst.text(),pos)<pos)pos+=key==VK_RIGHT?1:-1;
            index=t.view.visible(next.start+dst.rawAt(pos));
            int room=t.area.right-t.area.left;
            if(t.sheet.edge[col]<t.sheet.offset)t.sheet.offset=t.sheet.edge[col];
            else if(t.sheet.edge[col+1]>t.sheet.offset+room)t.sheet.offset=t.sheet.edge[col+1]-room;
        }
        selectRange(w,{index,index});send(w,EM_SCROLLCARET);syncLive(UINT(key));
        InvalidateRect(w,nullptr,FALSE);placeCaret(w);return true;
    });
}
inline int cellAt(HWND w,POINTL p,int fallback){
    if(w!=surface() || doc().mode!=Visual)return fallback;
    int index=cellHit(w,{p.x,p.y}).index;
    return index<0?fallback:index;
}
inline RECT gridRect(const OnScreen& t){
    return {t.area.left,t.top,t.area.right+px(6),t.bottom};
}
inline RECT clippedGrid(const OnScreen& t){
    auto box=gridRect(t);
    box.top=max(box.top,t.area.top);box.bottom=min(box.bottom,t.area.bottom);
    return box;
}
struct Damage{
    HRGN region=nullptr;
    RECT bounds{};
    bool pending=false;
    explicit Damage(HWND w){
        pending=GetUpdateRect(w,&bounds,FALSE)!=FALSE;
        if(!pending)return;
        region=CreateRectRgn(0,0,0,0);
        if(region && GetUpdateRgn(w,region,FALSE)==ERROR){DeleteObject(region);region=nullptr;}
    }
    ~Damage(){if(region)DeleteObject(region);}
    bool intersects(const RECT& r)const{
        RECT overlap{};
        return pending && (region?RectInRegion(region,&r):IntersectRect(&overlap,&r,&bounds));
    }
};
inline vector<StillGrid> cleanGrids(HWND w){
    vector<StillGrid> result;
    if(layoutFor(w).sheets.empty() || layoutFor(w).layoutPending)return result;
    Damage damage(w);
    visibleSheets(w,[&](OnScreen& t){
        if(!damage.intersects(clippedGrid(t)))
            result.push_back({t.view.spans[t.first].raw.a,gridRect(t)});
        return true;
    });
    return result;
}
#ifdef QILLQAY_VALIDAR
inline int gridsKept=0,gridsPainted=0;
inline HWND watchedPane=nullptr;
inline vector<int> paintedRows;
#endif
inline void preserveGrids(HWND w,const vector<StillGrid>& clean){
    if(clean.empty())return;
    size_t i=0;
    visibleSheets(w,[&](OnScreen& t){
        int pos=t.view.spans[t.first].raw.a;
        while(i<clean.size() && clean[i].raw<pos)++i;
        if(i==clean.size())return false;
        auto box=gridRect(t);
        if(clean[i].raw==pos && EqualRect(&box,&clean[i].box)){
            auto r=clippedGrid(t);
            ValidateRect(w,&r);
#ifdef QILLQAY_VALIDAR
            ++gridsKept;
#endif
        }
        return true;
    });
}
// Buffer only the visible portion of a damaged grid. The remaining update
// region goes to RichEdit, which never draws raw rows through the overlay.
inline bool compose(HWND w,OnScreen& t,RECT r){
    int width=r.right-r.left,height=r.bottom-r.top;
    if(width<=0 || height<=0)return false;
    auto dst=GetDC(w);
    auto dc=dst?CreateCompatibleDC(dst):nullptr;
    auto bmp=dc?CreateCompatibleBitmap(dst,width,height):nullptr;
    bool done=false;
    if(bmp){
        auto saved=SelectObject(dc,bmp);
        SetViewportOrgEx(dc,-r.left,-r.top,nullptr);SetBkMode(dc,TRANSPARENT);
        rect(dc,r,pal.bg);
        {
            PaintFonts fonts(dc);paintSheet(dc,fonts,t,selection(w));
        }
        {
            GridCaretGuard caret(w,r);
            done=BitBlt(dst,r.left,r.top,width,height,dc,r.left,r.top,SRCCOPY)!=FALSE;
        }
        SelectObject(dc,saved);DeleteObject(bmp);
    }
    if(dc)DeleteDC(dc);
    if(dst)ReleaseDC(w,dst);
    return done;
}
// EM_SETRECTNP postpones line wrapping until the next native paint.
// EM_POSFROMCHAR and EM_GETLINECOUNT can still report the old wrapping
// even after EM_GETRECT has changed. Let RichEdit finish that pass off
// screen before reserving any visible pixels for the grid.
inline void prepareLayout(HWND w){
    auto& cache=layoutFor(w);
    if(!cache.layoutPending || cache.sheets.empty() || !ready || busy || active<0)return;
    const bool other=sidePane.open() && sidePane.window()==w;
    if(other?(sidePane.stale || sidePane.mode==Source):(surface()!=w || doc().mode==Source))return;
    auto& file=other?sidePane.file():doc();
    if(cache.file!=&file)return;
    auto dc=CreateCompatibleDC(nullptr);
    if(!dc)return;
    cache.layoutPending=false;
    cache.measuring=true;
    // The stock 1x1 bitmap is enough. No full-window allocation is needed.
    send(w,WM_PRINTCLIENT,reinterpret_cast<WPARAM>(dc),PRF_CLIENT|PRF_ERASEBKGND);
    DeleteDC(dc);
    if(!resized(w) || composing){
        cache.measuring=false;InvalidateRect(w,nullptr,FALSE);return;
    }
    // Changing width can change both the number of lines in the backing
    // paragraph and the number of visible lines in each formatted cell.
    // Adjust just the grid, keeping the document and the other pane intact.
    busy=true;
    auto saved=selection(w);
    POINT scroll{};ptr(w,EM_GETSCROLLPOS,0,&scroll);
    send(w,WM_SETREDRAW,FALSE);
    auto events=send(w,EM_SETEVENTMASK,0,0);
    measure(w,other?sidePane.view:projection,file);
    restorePane(w,saved,scroll,false);
    send(w,EM_SETEVENTMASK,0,events);
    send(w,WM_SETREDRAW,TRUE);
    busy=false;cache.measuring=false;
    InvalidateRect(w,nullptr,FALSE);
}
inline void paintPending(HWND w){
    if(layoutFor(w).sheets.empty())return;
    prepareLayout(w);
    // A native selection only invalidates its layout of the raw paragraph.
    // Repaint the affected visual rows, including any old highlights.
    auto& previous=layoutFor(w).paintedSelection;
    auto current=selection(w);
    if((!current.empty() || !previous.empty()) && (current.a!=previous.a || current.b!=previous.b)){
        visibleSheets(w,[&](OnScreen& t){
            for(size_t j=t.rowAt(t.area.top);j<t.end;++j){
                int y=t.rowY(j);
                if(y>=t.area.bottom)break;
                auto row=t.view.spans[j].show;
                auto touches=[&](Range r){return !r.empty() && r.a<row.b && r.b>row.a;};
                if(touches(previous) || touches(current)){
                    RECT band{t.area.left,max(y,int(t.area.top)),t.area.right,min(t.rowBottom(j),int(t.area.bottom))};
                    InvalidateRect(w,&band,FALSE);
                }
            }
            return true;
        });
    }
    previous=current;
    Damage damage(w);
    if(!damage.pending)return;
    visibleSheets(w,[&](OnScreen& t){
        RECT box=clippedGrid(t),part{};
        if(!IntersectRect(&part,&box,&damage.bounds) || !damage.intersects(part))return true;
        // Inverting a caret excludes invalid pixels. Validate before hiding
        // it, even when only a few pixels halfway down the caret are dirty.
        ValidateRect(w,&part);
        if(compose(w,t,part)){
#ifdef QILLQAY_VALIDAR
            ++gridsPainted;
            if(watchedPane==w)for(size_t j=t.first;j<=t.end;++j)paintedRows.push_back(t.rowY(j));
#endif
        }else{
            // Low GDI resources: paint the grid directly instead of losing it.
            if(auto dc=GetDC(w)){
                GridCaretGuard caret(w,part);
                int state=SaveDC(dc);
                IntersectClipRect(dc,part.left,part.top,part.right,part.bottom);
                SetBkMode(dc,TRANSPARENT);
                rect(dc,part,pal.bg);
                {PaintFonts fonts(dc);paintSheet(dc,fonts,t,selection(w));}
                RestoreDC(dc,state);ReleaseDC(w,dc);
            }
        }
        return true;
    });
}
inline void slide(HWND w,Sheet& sheet,int offset){
    offset=clamp(offset,0,sheet.limit(widthFor(w)));
    if(offset==sheet.offset)return;
    sheet.offset=offset;
    visibleSheets(w,[&](OnScreen& t){
        if(&t.sheet!=&sheet)return true;
        auto r=clippedGrid(t);
        if(!compose(w,t,r))InvalidateRect(w,&r,FALSE);
        return false;
    });
    placeCaret(w);
}
struct Slider {HWND pane=nullptr;size_t number=0;int grab=0;};
inline Slider slider;
inline bool scrollGrid(HWND w,UINT msg,WPARAM wp,LPARAM lp){
    auto& layout=layoutFor(w);
    POINT pt{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
    if(slider.pane==w){
        if(msg==WM_CAPTURECHANGED || msg==WM_CANCELMODE || msg==WM_KILLFOCUS ||
           msg==WM_LBUTTONUP || slider.number>=layout.sheets.size()){
            slider={};if(GetCapture()==w)ReleaseCapture();return msg==WM_LBUTTONUP;
        }
        if(msg==WM_MOUSEMOVE){
            auto& g=layout.sheets[slider.number];
            int width=widthFor(w),maxX=g.limit(width);
            if(maxX){
                int thumb=min(width,max(px(38),MulDiv(width,width,g.extent())));
                int delta=int(pt.x-areaFor(w).left)-slider.grab;
                slide(w,g,MulDiv(clamp(delta,0,width-thumb),maxX,max(1,width-thumb)));
            }
            return true;
        }
    }
    bool wheel=msg==WM_MOUSEHWHEEL || (msg==WM_MOUSEWHEEL && (wp&MK_SHIFT) && !(wp&MK_CONTROL));
    if(!wheel && msg!=WM_LBUTTONDOWN && msg!=WM_SETCURSOR && msg!=WM_LBUTTONDBLCLK)return false;
    if(!layout.scrollable)return false;
    if(msg==WM_SETCURSOR){
        if(LOWORD(lp)!=HTCLIENT)return false;
        GetCursorPos(&pt);ScreenToClient(w,&pt);
    }else if(wheel)ScreenToClient(w,&pt);
    bool handled=false;
    visibleSheets(w,[&](OnScreen& t){
        auto track=t.track();
        if(!track.bottom || !PtInRect(&t.area,pt) || pt.y<t.top || pt.y>=t.bottom)return true;
        auto& g=t.sheet;
        auto knob=t.thumb();int width=track.right-track.left;
        if(wheel){
            int delta=MulDiv(GET_WHEEL_DELTA_WPARAM(wp),px(90),WHEEL_DELTA);
            slide(w,g,g.offset+(msg==WM_MOUSEHWHEEL?delta:-delta));
        }else if(!PtInRect(&track,pt))return false;
        else if(msg==WM_SETCURSOR)SetCursor(LoadCursorW(nullptr,IDC_HAND));
        else if(PtInRect(&knob,pt)){
            slider={w,size_t(&g-layout.sheets.data()),int(pt.x-knob.left)};SetCapture(w);
        }else slide(w,g,g.offset+(pt.x<knob.left?-1:1)*width*4/5);
        handled=true;return false;
    });
    return handled;
}
}
