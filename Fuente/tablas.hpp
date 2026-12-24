#pragma once
#include "markdown.hpp"
namespace tablas {
using namespace md;
using Row=std::vector<wstring>;
constexpr int maxCols=128,maxRows=4096,maxCells=65536;
inline View trim(View s){
    while(!s.empty() && (s.front()==' ' || s.front()=='\t'))s.remove_prefix(1);
    while(!s.empty() && (s.back()==' ' || s.back()=='\t'))s.remove_suffix(1);
    return s;
}
inline bool pipe(View s,int i){
    if(s[i]!='|')return false;
    int n=0;while(i>0 && s[--i]=='\\')++n;
    return n%2==0;
}
inline wstring escaped(View s){
    wstring out;
    for(int i=0;i<length(s);i++){
        if(pipe(s,i))out+='\\';
        if(s[i]=='\n'||s[i]=='\r')out+=L"<br>";
        else out+=s[i];
    }
    return out;
}
inline Row split(View s){
    Row row;
    s=trim(s);if(s.empty())return row;
    int start=s.front()=='|'?1:0;
    for(int i=start;i<length(s);i++){
        if(!pipe(s,i))continue;
        row.emplace_back(trim(s.substr(start,i-start)));
        start=i+1;if(row.size()>maxCols)return {};
    }
    if(start<length(s))row.emplace_back(trim(s.substr(start)));
    return row;
}
inline bool isRule(const Row& r){
    if(r.empty())return false;
    for(auto &piece:r){
        View s=piece;
        if(!s.empty()&&s.front()==':')s.remove_prefix(1);
        if(!s.empty()&&s.back()==':')s.remove_suffix(1);
        if(s.empty() || s.find_first_not_of(L"-")!=View::npos)return false;
    }
    return true;
}
inline bool fits(int rows,int cols){
    return rows>=1 && rows<=maxRows && cols>=1 && cols<=maxCols && rows*cols<=maxCells;
}
struct GridData{
    std::vector<Row> cells;
    Row rules;
    int rows()const{return int(cells.size());}
    int cols()const{return int(rules.size());}
    static GridData make(int rows=3,int cols=3){
        GridData t;
        if(!fits(rows,cols))return t;
        t.cells.assign(rows,Row(cols));t.rules.assign(cols,L"---");
        for(int c=0;c<cols;++c)t.cells[0][c]=L"Columna "+std::to_wstring(c+1);
        return t;
    }
    bool insert(bool row,int pos,int n){
        if(pos<0 || pos>(row?rows():cols()) || n<=0 || n>maxRows)return false;
        if(!fits(rows()+(row?n:0),cols()+(row?0:n)))return false;
        if(row)cells.insert(cells.begin()+pos,n,Row(cols()));
        else{
            rules.insert(rules.begin()+pos,n,L"---");
            for(auto& line:cells)line.insert(line.begin()+pos,n,wstring());
        }
        return true;
    }
    bool remove(bool row,int pos,int n){
        auto size=row?rows():cols();
        if(pos<0 || n<=0 || n>=size || pos>size-n)return false;
        if(row)cells.erase(cells.begin()+pos,cells.begin()+pos+n);
        else{
            rules.erase(rules.begin()+pos,rules.begin()+pos+n);
            for(auto& line:cells)line.erase(line.begin()+pos,line.begin()+pos+n);
        }
        return true;
    }
    wstring markdown()const{
        wstring s;
        auto line=[&](const Row& row){
            if(!s.empty())s+='\n';
            s+='|';
            for(auto& v:row){s+=' ';s+=escaped(trim(v));s+=L" |";}
        };
        for(int i=0;i<rows();i++){line(cells[i]);if(!i)line(rules);}
        return s;
    }
};
struct Block{
    Range raw;
    GridData data;
    int row=0,col=0;
    bool found=false,invalid=false;
};
inline View line(View s,int a){return s.substr(a,lineEnd(s,a)-a);}
inline bool hasPipe(View s){
    for(int i=0;i<length(s);++i)if(pipe(s,i))return true;
    return false;
}
inline Block locate(View text,int cursor){
    Block result;
    if(cursor<0 || cursor>length(text))return result;
    int current=lineStart(text,cursor),start=current;
    if(!hasPipe(line(text,current)))return result;
    while(start>0){
        int prev=lineStart(text,start-1);
        if(!hasPipe(line(text,prev)))break;
        start=prev;
    }
    wchar_t fence=0;
    for(int a=0;a<start;a=lineEnd(text,a)+1){
        auto t=trim(line(text,a));
        if((at(t,0,L"\x60\x60\x60")||at(t,0,L"~~~")) && (!fence||fence==t[0]))fence=fence?0:t[0];
    }
    if(fence)return result;
    int ruleAt=lineEnd(text,start)+1;
    while(ruleAt<=length(text) && hasPipe(line(text,ruleAt))){
        auto rule=split(line(text,ruleAt));
        if(isRule(rule)){
            auto header=split(line(text,start));
            if(header.size()!=rule.size()){result.invalid=true;return result;}
            result.data.rules=std::move(rule);result.data.cells.push_back(std::move(header));break;
        }
        if(start==current)break;
        start=ruleAt;ruleAt=lineEnd(text,start)+1;
    }
    if(!result.data.cols())return result;
    int end=lineEnd(text,ruleAt);
    while(end<length(text)){
        auto next=line(text,end+1);
        if(!hasPipe(next))break;
        auto row=split(next);
        if(row.empty() || int(row.size())>result.data.cols() || !fits(result.data.rows()+1,result.data.cols())){
            result.invalid=true;return result;
        }
        if(current==end+1)result.row=result.data.rows();
        row.resize(result.data.cols());
        result.data.cells.push_back(std::move(row));
        end+=length(next)+1;
    }
    if(cursor<start || cursor>end)return {};
    auto l=line(text,current);
    auto clean=trim(l);
    int col=(clean.size()&&clean.front()=='|')?-1:0;
    for(int i=0;i<cursor-current;++i)if(pipe(l,i))++col;
    result.col=std::clamp(col,0,result.data.cols()-1);
    result.found=true;result.raw={start,end};return result;
}
inline Patch create(View raw,Range r,const GridData& grid){
    wstring before,after;
    if(r.a>0 && raw[r.a-1]!='\n')before=L"\n\n";
    else if(r.a>1 && raw[r.a-2]!='\n')before=L"\n";
    if(r.b==length(raw))after=L"\n";
    else if(raw[r.b]!='\n')after=L"\n\n";
    else if(r.b+1<length(raw)&&raw[r.b+1]!='\n')after=L"\n";
    return {r,before+grid.markdown()+after};
}
}
