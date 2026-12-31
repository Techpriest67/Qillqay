#pragma once
#include <map>
#include <set>
// Offsets always refer to editable Markdown. Nothing in this index is saved
// separately, so undo, Save As and moving tabs use the normal document model.
namespace script {
enum Role {Plain,Title,Act,Scene,ActionLine,Speaker,Direction,Speech,Cut,Note,Alternative,Card,Revision,Target,Shot,Pause};
struct Row {int a=0,b=0;Role role=Plain;int actor=-1,scene=-1;};
struct Person {wstring name;int words=0,speeches=0;std::set<int> scenes;int card=-1;};
struct Section {int start,end;wstring name;int words=0;};
inline View trim(View s){
    while(!s.empty() && iswspace(s.front()))s.remove_prefix(1);
    while(!s.empty() && iswspace(s.back()))s.remove_suffix(1);
    return s;
}
inline wstring upper(View s){
    wstring result(s);
    if(!result.empty())CharUpperBuffW(result.data(),DWORD(result.size()));
    return result;
}
inline View unstyle(View s){
    s=trim(s);
    while(s.size()>2 && s.front()==L'*' && s.back()==L'*')s=trim(s.substr(1,s.size()-2));
    return s;
}
inline bool starts(View s,std::initializer_list<View> options){
    for(auto key:options)if(at(s,0,key))return true;
    return false;
}
inline View cueName(View s){
    s=unstyle(s);
    if(s.size()>4 && s.substr(0,2)==L"==" && s.substr(s.size()-2)==L"==")s=s.substr(2,s.size()-4);
    auto paren=s.find(L" (");
    if(paren!=View::npos && s.back()==L')')s=trim(s.substr(0,paren));
    return s;
}
inline View speaker(View s){
    s=cueName(s);
    if(s.empty() || s.size()>52)return {};
    bool letter=false;
    for(auto c:s){
        if(iswalpha(c)){if(iswlower(c))return {};letter=true;}
        else if(!iswdigit(c) && View(L" .-'’/").find(c)==View::npos)return {};
    }
    return letter?s:View{};
}
inline bool internal(Role r){return r==Alternative || r==Note || r==Card || r==Revision || r==Target;}
inline bool heading(Role r){return r==Act || r==Scene || r==Title;}
inline bool spoken(Role r){return r==Speaker || r==Speech || r==Direction;}
inline int seconds(View last){
    last=trim(last);
    if(!last.empty() && (last.back()==L's' || last.back()==L'S'))last=trim(last.substr(0,last.size()-1));
    if(last.empty() || last.size()>5 || last.find_first_not_of(L"0123456789")!=View::npos)return 0;
    return _wtoi(wstring(last).c_str());
}
struct Plan {
    bool enabled=false;
    int words=0,spokenWords=0,goal=0;
    long long secondsAV=0;
    vector<Row> rows;
    vector<Person> cast;
    vector<Section> scenes;
    std::map<wstring,int> names;
    vector<wstring> places;
    std::set<wstring> locations;
    View text;
    int person(View s){
        auto result=names.try_emplace(upper(s),int(cast.size()));
        if(result.second){Person who;who.name=result.first->first;cast.push_back(std::move(who));}
        return result.first->second;
    }
    View value(const Row& r)const{return text.substr(r.a,r.b-r.a);}
    int index(int pos)const{
        auto it=std::upper_bound(rows.begin(),rows.end(),pos,[](int a,const Row& r){return a<r.a;});
        return it==rows.begin()?0:int(it-rows.begin()-1);
    }
    explicit Plan(View source,const ScriptWords& commands=defaultWords):text(source){
        auto mark=scriptMark(source);enabled=mark.present;
        if(!enabled)return;
        int actor=-1,scene=-1;wchar_t fence=0;
        for(int a=mark.end;a<=length(source);){
            int b=lineEnd(source,a);
            auto line=source.substr(a,b-a);
            auto raw=trim(line);
            int level=prefix(raw).type;
            if(level<1 || level>6)level=0;
            View s=unstyle(level?raw.substr(level+1):raw);
            auto cap=upper(s.substr(0,72));
            Role role=ActionLine;
            if(starts(raw,{L"\x60\x60\x60",L"~~~"}) && (!fence || fence==raw.front())){
                fence=fence?0:raw.front();role=Plain;
            }else if(fence || starts(line,{L"    ",L"\t"}) || starts(raw,{L"![",L"- ",L"* ",L"+ "}))role=Plain;
            else if(raw.empty())role=Pause;
            else if(auto comment=scriptComment(line,commands);comment){
                auto body=trim(line.substr(comment.body));
                switch(comment.type){
                case CommentType::Alternate:role=Alternative;break;
                case CommentType::Revision:role=Revision;break;
                case CommentType::Target:role=Target;goal=seconds(body);break;
                case CommentType::Profile:{
                    role=Card;
                    auto name=trim(body.substr(0,body.find(L" · ")));
                    if(!name.empty())cast[person(name)].card=int(rows.size());
                    break;
                }
                default:role=Note;break;
                }
            }else if(at(raw,0,L"> "))role=Plain;
            else if(level==1)role=Title;
            else if(starts(cap,{L"ACTO ",L"ACT ",L"EPISODIO ",L"EPISODE ",L"JORNADA ",L"FIN DE ACTO"}))role=Act;
            else if(level==2 || starts(cap,{L"INT.",L"EXT.",L"INT/EXT.",L"INT./EXT.",L"I/E.",L"ESCENA ",L"SCENE "}))role=Scene;
            // An explicit cue works with mixed-case names, even directly
            // after another speech. Older INT./EXT./SCENE headings stay scenes.
            else if(level==3 && !cueName(s).empty()){
                role=Speaker;actor=person(cueName(s));
            }else if(level)role=Plain;
            else if(raw.front()=='|'){
                role=Shot;
                if(raw.size()>2 && raw.back()=='|'){
                    auto prev=raw.rfind('|',raw.size()-2);
                    if(prev!=View::npos){
                        auto last=trim(raw.substr(prev+1,raw.size()-prev-2));
                        if(!last.empty() && (last.back()=='s' || last.back()=='S'))secondsAV+=seconds(last);
                    }
                }
            }else if(s.empty())role=Plain;
            else if(s.front()=='(' || starts(cap,{L"LUZ:",L"SONIDO:",L"LIGHTS:",L"SOUND:"}))role=Direction;
            else if((s.back()==':' && s.size()<65 && cap==s) || starts(cap,{L"CORTE A:",L"CORTE A NEGRO",L"FUNDIDO",L"FADE ",L"CUT TO:",L"DISOLVENCIA",L"FIN.",L"TELÓN",L"TELON",L"BLACKOUT"}) || s==L"FIN")role=Cut;
            else if(actor>=0 && !rows.empty() && (rows.back().role==Speaker || rows.back().role==Direction))role=Speech;
            else if(!speaker(s).empty() && (actor<0 || at(raw,0,L"**"))){
                role=Speaker;actor=person(speaker(s));
            }else if(actor>=0)role=Speech;
            if(!spoken(role) && role!=Alternative)actor=-1;
            if(heading(role)){
                if(scene>=0)scenes[scene].end=a;
                scene=-1;
                if(role==Scene){
                    scene=int(scenes.size());
                    scenes.push_back({a,length(text),wstring(s)});
                    if(starts(cap,{L"INT.",L"EXT.",L"INT/EXT.",L"INT./EXT."}) && locations.insert(wstring(s)).second)
                        places.emplace_back(s);
                }
            }
            if(role==Speech || role==ActionLine || role==Direction){
                int n=countWords(s);words+=n;
                if(scene>=0)scenes[scene].words+=n;
                if(role==Speech && actor>=0){cast[actor].words+=n;spokenWords+=n;}
            }
            if(role==Speaker){
                ++cast[actor].speeches;
                if(scene>=0)cast[actor].scenes.insert(scene);
            }
            rows.push_back({a,b,role,actor,scene});
            a=b+1;
        }
    }
    // Keep the complete scenes for a character PDF.
    wstring sides(int who,bool withComments=false)const{
        if(who<0 || who>=int(cast.size()))return {};
        auto mark=scriptMark(text);
        wstring out(text.substr(mark.start,mark.end-mark.start));
        out+=L"# "+cast[who].name+L"\n\n";
        for(const auto& r:rows){
            if((!withComments && internal(r.role)) || r.role==Title || (!scenes.empty() && !cast[who].scenes.count(r.scene)))continue;
            if(r.actor==who && r.role==Speaker){
                auto line=trim(value(r));
                if(at(line,0,L"### ")){out+=L"### ";line.remove_prefix(4);}
                line=unstyle(line);
                if(line.size()>4 && at(line,0,L"==") && line.substr(line.size()-2)==L"==")out+=line;
                else out+=L"=="+wstring(line)+L"==";
            }else out+=value(r);
            out+='\n';
        }
        return out;
    }
};
inline bool center(Role r){return r==Speaker || r==Title || r==Act;}
inline int indent(Role r){return r==Direction?28:r==Speech?21:0;}
}
