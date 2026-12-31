#pragma once
#include <map>
#include <set>
namespace footnotes {
bool definition(View raw,const Span& s){
    return (s.raw.a==0 || raw[s.raw.a-1]=='\n') && at(raw,s.raw.b,L":");
}
wstring key(View raw,const Span& s){return wstring(raw.substr(s.inside.a,s.inside.size()));}
bool jump(const Projection& view,int pos,bool anywhere){
    auto& d=doc();
    for(auto& src:view.spans){
        if(src.style!=FootRef || pos<src.raw.a)continue;
        bool from=definition(d.raw,src);
        if(pos>(from && anywhere?lineEnd(d.raw,src.raw.b):src.raw.b))continue;
        auto id=key(d.raw,src);
        for(auto& dest:view.spans){
            if(dest.style!=FootRef || from==definition(d.raw,dest) || key(d.raw,dest)!=id)continue;
            int atPos=dest.raw.b;
            if(!from){
                ++atPos;
                if(at(d.raw,atPos,L" "))++atPos;
            }
            remember();d.sel={atPos,atPos};render(true,true);return true;
        }
    }
    return false;
}
void insert(){
    remember();auto& d=doc();
    Projection view;view.parse(d.raw);
    if(d.sel.empty() && jump(view,d.sel.a,true))return;
    int pos=d.sel.b;
    if(visual() && d.sel.empty())pos=projection.change(d.raw,selection(surface()),L"x").range.a;
    // Renumber paired numeric references in reading order. Reserve unmatched
    // IDs, and leave code, escaped brackets, and named notes alone.
    std::set<wstring> refs,defs,reserved;
    for(auto& s:view.spans){
        if((s.style==CodeBlock || s.style==Fence || s.style==Table) && pos>=s.raw.a && pos<=s.raw.b)return;
        if((s.style==Code || s.style==Link || s.style==Image) && pos>s.raw.a && pos<s.raw.b)pos=s.raw.b;
        if(s.style==FootRef)(definition(d.raw,s)?defs:refs).insert(key(d.raw,s));
    }
    for(auto& id:refs)if(!defs.count(id))reserved.insert(id);
    for(auto& id:defs)if(!refs.count(id))reserved.insert(id);
    std::map<wstring,wstring> ids;
    int number=0;
    auto assign=[&](const wstring& id){
        if(!ids.count(id) && !reserved.count(id)){
            do{++number;}while(reserved.count(to_wstring(number)));
            ids[id]=to_wstring(number);
        }
    };
    for(auto& s:view.spans)if(s.style==FootRef && !definition(d.raw,s)){
        if(s.raw.a>=pos)assign(L"");
        assign(key(d.raw,s));
    }
    assign(L"");
    auto mark=L"[^"+ids[L""]+L"]";
    int place=length(d.raw);
    vector<Patch> edits;
    for(auto& s:view.spans)if(s.style==FootRef){
        auto id=key(d.raw,s);
        auto entry=ids.find(id);if(entry==ids.end())continue;
        if(entry->second!=id)edits.push_back({s.inside,entry->second});
        if(definition(d.raw,s) && s.raw.a>pos && std::stoi(entry->second)>std::stoi(ids[L""]))place=min(place,s.raw.a);
    }
    edits.push_back({{pos,pos},mark});
    std::stable_sort(edits.begin(),edits.end(),[](const Patch& l,const Patch& r){return l.range.a<r.range.a;});
    wstring text;int from=0,caret=0;
    auto addNote=[&](){
        text.append(d.raw,from,place-from);from=place;
        if(place==length(d.raw)){
            if(!text.empty() && text.back()!='\n')text+='\n';
            if(text.size()>1 && text[text.size()-2]!='\n')text+='\n';
        }
        text+=mark+L": ";caret=length(text);
        if(place<length(d.raw))text+='\n';
    };
    for(auto& e:edits){
        if(!caret && e.range.a>place)addNote();
        text.append(d.raw,from,e.range.a-from);text+=e.text;from=e.range.b;
    }
    if(!caret)addNote();
    text.append(d.raw,from);
    replaceRange({0,length(d.raw)},text,caret,caret);
}
}
