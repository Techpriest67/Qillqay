#pragma once
#include "markdown.hpp"

// Formatting never inserts characters. Only a confirmed Plan edits the file.
namespace spacing {
using namespace md;
enum Kind { Body, Title, Rule, Item, Number, Protected };
inline bool list(Kind k){return k==Item || k==Number;}
inline bool separate(Kind k){return k==Title || k==Rule;}
inline Kind kind(View s){
    if(divider(s))return Rule;
    auto p=prefix(s);
    if(p.type>=Heading && p.type<=6)return Title;
    if(p.type==Bullet || p.type==Task || p.type==Done)return Item;
    int n=0;while(n<length(s) && n<9 && s[n]>='0' && s[n]<='9')++n;
    if(n && at(s,n,L". "))return Number;
    if(!s.empty() && (s.front()==' ' || s.front()=='\t' || s.front()=='>' ||
       s.front()=='|' || s.front()=='<' || at(s,0,L"[^")))return Protected;
    return Body;
}
inline View row(View raw,int start){return raw.substr(start,lineEnd(raw,start)-start);}
inline Kind previous(View raw,int a){
    if(!a)return Body;
    int start=lineStart(raw,a-1);
    return kind(raw.substr(start,a-start-1));
}
struct Metrics {int before=0,after=30,exact=0;};
// Exact height applies only to the blank separator between blocks.
// Extra blank paragraphs retain their full height and a usable caret.
inline Metrics metrics(View raw,const Projection& v,int pos,int em){
    int a=lineStart(raw,v.right(pos));
    if(a<v.headerEnd || a>=length(raw))return {};
    auto s=row(raw,a);
    auto k=kind(s);
    if(!s.empty() && !separate(k))return {};
    auto i=v.firstSpan(a);
    if(i<v.spans.size() && v.spans[i].raw.a==a &&
       (v.spans[i].style==CodeBlock || v.spans[i].style==Fence))return {};
    if(k==Title)return {a?em*3/4:0,em/3,0};
    if(k==Rule)return {em/4,em/4,0};
    if(!a || (a>1 && raw[a-2]=='\n'))return {};
    auto left=previous(raw,a),right=kind(row(raw,a+1));
    bool compact=left==Title || right==Title || (list(left) && left==right);
    return {0,0,compact?20:em*9/10};
}
struct Change {
    int from,to,count,line;
    bool tail;
};
struct Plan {
    std::vector<Change> edits;
    int delta=0;
    void add(int from,int to,int count,int line,bool tail=false){
        if(to-from==count)return;
        edits.push_back({from,to,count,line,tail});
        delta+=count-(to-from);
    }
    // Only LF runs between complete Markdown blocks are candidates.
    // A single LF inside prose (Shift+Enter) is always preserved.
    explicit Plan(View raw){
        if(scriptMark(raw).present)return;
        int start=frontMatterEnd(raw),n=length(raw);
        int line=1+int(std::count(raw.begin(),raw.begin()+start,L'\n'));
        Kind prev=Protected;
        int last=-1,fenceSize=0;
        wchar_t fence=0,marker=0;
        bool html=false;
        for(int a=start;a<n;++line){
            int b=lineEnd(raw,a);
            auto s=raw.substr(a,b-a);
            if(!s.empty()){
                auto k=kind(s);
                auto t=s;
                for(int j=0;j<3 && !t.empty() && t.front()==' ';++j)t.remove_prefix(1);
                int run=0;
                if(!t.empty() && (t.front()=='~' || t.front()==L'\x60'))
                    while(run<length(t) && t[run]==t.front())++run;
                if(html || (!fence && at(t,0,L"<!--"))){
                    html=t.find(L"-->")==View::npos;k=Protected;
                }else if(fence){
                    if(run>=fenceSize && t.front()==fence &&
                       t.find_first_not_of(L" \t",run)==View::npos)fence=0;
                    k=Protected;
                }else if(run>=3){fence=t.front();fenceSize=run;k=Protected;}
                if(last>=0 && prev!=Protected && k!=Protected){
                    int breaks=a-last;
                    if(separate(prev) || separate(k))breaks=2;
                    else if(list(k) && k==prev && (k==Number || marker==s.front()))breaks=1;
                    else if(breaks>2)breaks=2;
                    add(last,a,breaks,line);
                }
                last=b;prev=k;marker=s.front();
            }
            a=b+1;
        }
        if(last>=0 && n-last>1 && !fence && !html && prev!=Protected)add(last,n,1,line,true);
    }
    int map(int pos) const {
        int shift=0;
        for(auto& e:edits){
            if(pos<=e.from)break;
            if(pos<e.to)return e.from+shift+std::min(pos-e.from,e.count);
            shift+=e.count-(e.to-e.from);
        }
        return pos+shift;
    }
    Patch patch(View raw) const {
        if(edits.empty())return {};
        int start=edits.front().from,end=edits.back().to,at=start;
        wstring text;text.reserve(end-start+delta);
        for(auto& e:edits){
            text.append(raw.substr(at,e.from-at));text.append(e.count,L'\n');at=e.to;
        }
        return {{start,end},std::move(text)};
    }
};
}
