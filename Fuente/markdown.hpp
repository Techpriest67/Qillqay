#pragma once
#include <string>
#include <string_view>
#include <algorithm>
#include <vector>
#include <cwctype>
#include "compatibilidad.hpp"
#include <utility>

namespace md {
using std::wstring;
using View = std::wstring_view;
struct Range {
    int a=0,b=0;
    bool empty() const { return a==b; }
    int size() const { return b-a; }
};
inline int length(View s){return static_cast<int>(s.size());}
inline int lineStart(View s,int i){
    if(i<=0) return 0;
    auto pos=s.rfind('\n',i-1);
    return pos==View::npos?0:int(pos+1);
}
inline int lineEnd(View s,int i){
    auto pos=s.find('\n',i);
    return pos==View::npos?length(s):int(pos);
}
// Export a prefix only. Leave source offsets, intentional line breaks and
// the last line's own whitespace (e.g. in a code block) untouched.
inline View exportBody(View s){
    auto last=s.find_last_not_of(L" \t\r\n");
    if(last==View::npos)return {};
    return s.substr(0,s.find(L'\n',last));
}
inline bool at(View s,int i,View tag){
    return i>=0 && size_t(i)<=s.size() && s.substr(i,tag.size())==tag;
}
// Only claim Qillqay's own reference labels. Other reference syntax remains literal.
constexpr size_t pictureIdSize=44; // qillqay- + GUID
inline bool pictureId(View id){
    if(id.size()!=pictureIdSize || (!at(id,0,L"qillqay-") && !at(id,0,legacy::imagePrefix)))return false;
    for(size_t i=8;i<id.size();++i){
        bool dash=i==16 || i==21 || i==26 || i==31;
        if(dash?id[i]!=L'-':!iswxdigit(id[i]))return false;
    }
    return true;
}
inline int countWords(View s){
    int n=0; bool word=false;
    for(auto c:s){
        bool current=iswalnum(c)!=0 || (word && (c==L'\'' || c==L'’' || c==L'-' || (c>=0x300 && c<=0x36f)));
        if(current && !word) ++n;
        word=current;
    }
    return n;
}
enum Style {Heading=1, Bold=10, Italic, Strike, Highlight, Code, Link, Image, Quote, Bullet, Task, Done,
            FootRef, CodeBlock, Divider, Table, Fence, Syntax};
struct Span {
    Range show, raw, inside;
    int style;
    Range target{};
    // Only populated for a successfully rendered RichEdit image.
    mutable int imageW=0,imageH=0;
    bool exposed=false;
};
struct Patch { Range range; wstring text; };
// ![Description|75%](...) keeps the destination and the original bytes intact.
// Width is relative to the current pane, so it also travels with a shared file.
inline int imagePercent(View raw,const Span& f,Range* suffix=nullptr){
    int end=f.inside.b;
    if(suffix)*suffix={end,end};
    if(f.style!=Image || end-f.inside.a<3 || raw[end-1]!=L'%')return 0;
    int i=end-1;
    while(i>f.inside.a && end-i<=3 && raw[i-1]>=L'0' && raw[i-1]<=L'9')--i;
    if(i==f.inside.a || raw[i-1]!=L'|' || (i-1>f.inside.a && raw[i-2]==L'\\'))return 0;
    int value=0;
    for(int k=i;k<end-1;++k)value=value*10+raw[k]-L'0';
    if(value<1 || value>100)return 0;
    if(suffix)*suffix={i-1,end};
    return value;
}
inline Patch resizedImage(View raw,const Span& f,int percent){
    Range suffix;imagePercent(raw,f,&suffix);
    return {suffix,percent?L"|"+std::to_wstring(percent)+L"%":wstring{}};
}
// A portable opt-in. Only a complete, reserved comment in the header
// counts. In particular, an example inside a code fence is ordinary text.
struct ScriptMark {bool present=false;int start=0,end=0;};
inline constexpr View scriptTag=L"<!-- qillqay:guion -->";
// The trial builds used a different comment for each template. Read them
// without rewriting the user's source, and only emit the generic tag.
inline constexpr View scriptTags[]={scriptTag,L"<!-- qillqay:guion cine -->",L"<!-- qillqay:guion serie -->",
    L"<!-- qillqay:guion teatro -->",L"<!-- qillqay:guion audiovisual -->"};
// A pair of ordinary rules can also occur at the top of a document.
// Reserve them for YAML only when the first field looks like a mapping.
inline int frontMatterEnd(View s){
    if(!at(s,0,L"---\n"))return 0;
    bool field=false;
    for(int i=4;i<length(s);){
        int end=lineEnd(s,i);
        auto line=s.substr(i,end-i);
        if(line==L"---" || line==L"...")return field?std::min(end+1,length(s)):0;
        auto first=line.find_first_not_of(L" \t");
        if(!field && first!=View::npos && line[first]!=L'#'){
            auto colon=line.find(L':',first);
            if(colon==View::npos || colon==first ||
               (colon+1<line.size() && !iswspace(line[colon+1])))return 0;
            field=true;
        }
        i=end+1;
    }
    return 0;
}
inline bool divider(View line){
    return line==L"---" || line==L"***";
}
inline ScriptMark scriptMark(View s,int start=-1){
    if(start<0)start=frontMatterEnd(s);
    if(start==length(s) && start && s.back()!=L'\n')start=0;
    if(at(s,start,L"<!-- qillqay:guion ")){
        for(View tag:scriptTags)if(at(s,start,tag)){
            int end=start+length(tag);
            if(end<length(s) && s[end]=='\n')return {true,start,end+1};
        }
    }
    return {false,start,start};
}
// Recognize tags in any supported language. Only generate localized labels
// for new content, never for comments already in a document.
enum class CommentType { None, Note, Revision, Profile, Target, Alternate };
struct CommentTag {
    CommentType type;
    const wchar_t* label[3]; // Spanish, English, Quechua
};
inline constexpr CommentTag commentTags[]={
    {CommentType::Note,      {L"[nota]",     L"[note]",    L"[yuyarina]"}},
    {CommentType::Revision,  {L"[revisión]", L"[rev]",     L"[qhawapay]"}},
    {CommentType::Profile,   {L"[ficha]",    L"[profile]", L"[runamanta]"}},
};
// These two labels are commands. A replacement disables the previous
// spelling. Keep a copy in each print job so a worker never reads UI state.
struct ScriptWords {
    wstring time=L"[time]",alt=L"[alt]";
    static constexpr int limit=32;
    bool operator==(const ScriptWords& other)const{return time==other.time && alt==other.alt;}
};
inline const ScriptWords defaultWords{};
inline const wchar_t* commentLabel(CommentType type,int language,const ScriptWords& words=defaultWords){
    if(type==CommentType::Target)return words.time.c_str();
    if(type==CommentType::Alternate)return words.alt.c_str();
    for(const auto& tag:commentTags)if(tag.type==type)return tag.label[std::clamp(language,0,2)];
    return L"";
}
inline CommentType commentType(View label,const ScriptWords& words=defaultWords){
    if(label==words.time)return CommentType::Target;
    if(label==words.alt)return CommentType::Alternate;
    for(const auto& tag:commentTags)
        for(auto name:tag.label)if(label==name)return tag.type;
    if(label==L"[revision]")return CommentType::Revision;
    return CommentType::None;
}
inline bool retiredTag(View label){return label==L"[meta]" || label==L"[target]";}
enum class WordError {None,Invalid,Duplicate,Reserved};
inline WordError makeScriptWords(View time,View alt,ScriptWords& out){
    auto check=[](View value){
        if(value.empty() || value.size()>ScriptWords::limit || !iswalpha(value.front()))return false;
        for(auto c:value)if(!iswalnum(c) && c!='-' && c!='_' && c!='\'' && c!=L'’')return false;
        return true;
    };
    if(!check(time) || !check(alt))return WordError::Invalid;
    auto folded=[](View value){
        wstring name=L"[";
        for(auto c:value)name+=wchar_t(towlower(c));
        return name+L"]";
    };
    auto t=folded(time),a=folded(alt);
    if(t==a)return WordError::Duplicate;
    auto reserved=[](View label,CommentType allowed){
        auto type=commentType(label);
        return retiredTag(label) || (type!=CommentType::None && type!=allowed);
    };
    if(reserved(t,CommentType::Target) || reserved(a,CommentType::Alternate))return WordError::Reserved;
    out={L"["+wstring(time)+L"]",L"["+wstring(alt)+L"]"};
    return WordError::None;
}
struct ScriptComment {
    CommentType type=CommentType::None;
    int shown=0,body=0,tagEnd=0;
    explicit operator bool()const{return type!=CommentType::None;}
};
inline ScriptComment scriptComment(View line,const ScriptWords& words=defaultWords){
    int i=0,n=length(line);
    while(i<n && line[i]==' ' && i<4)++i;
    if(i==4)return {};
    bool legacy=at(line,i,L"> [");
    if(!legacy && !at(line,i,L"//"))return {};
    i+=2;
    if(!legacy && i<n && line[i]!='['){
        if(line[i]!=' ' && line[i]!='\t')return {}; // //host/path
        ++i;
    }
    ScriptComment plain{CommentType::Note,i,i};
    if(i>=n || line[i]!='[')return plain;
    auto close=line.find(L']',i+1);
    if(close==View::npos)return legacy?ScriptComment{}:plain;
    int after=int(close)+1;
    if(after<n && line[after]!=' ' && line[after]!='\t')return legacy?ScriptComment{}:plain;
    auto label=line.substr(i,after-i);
    // Retired duration tags stay private notes (including older > syntax).
    // Never turn a former comment into printable dialogue.
    if(retiredTag(label) || (legacy && (label==L"[ALT]" ||
       (label==defaultWords.alt && label!=words.alt) || (label==defaultWords.time && label!=words.time))))return plain;
    auto type=commentType(label,words);
    if(type==CommentType::None)return legacy?ScriptComment{}:plain;
    return {type,i,after+(after<n),after};
}
struct Prefix {int type=0, size=0;};
inline Prefix prefix(View line){
    int n=length(line),i=0;
    if(!n) return {};
    while(i<n && i<6 && line[i]=='#') ++i;
    if(i && i<n && line[i]==' ') return {i,i+1};
    if(at(line,0,L"> ")) return {Quote,2};
    if(n>=2 && (line[0]=='-' || line[0]=='+' || line[0]=='*') && line[1]==' '){
        if(n>=6 && line[2]=='[' && line[4]==']' && line[5]==' '){
            if(line[3]==' ') return {Task,6};
            if(line[3]=='x'||line[3]=='X') return {Done,6};
        }
        return {Bullet,2};
    }
    return {};
}

// Only a view is derived. Every visible UTF-16 unit points back to the source.
// Unknown constructs and untouched whitespace stay exactly where the author put them.
struct Projection {
    // Inclusive caret positions in the source. No active line in read/print mode.
    Range live{-1,-1},focus{-1,-1};
    int extraWords=0;
    static Range activeLines(View s,Range sel){
        if(sel.a<0)return {-1,-1};
        int a=std::clamp(sel.a,0,length(s)),b=std::clamp(sel.b,a,length(s));
        return {lineStart(s,a),lineEnd(s,b>a?b-1:b)};
    }
    mutable int wordCount=-1;
    mutable int imageColumn=0;
    wchar_t openFence=0;
    int headerEnd=0,dividerCount=0;
    int words() const {
        if(wordCount<0)wordCount=countWords(text)-extraWords;
        return wordCount;
    }
    wstring text;
    std::vector<int> source;
    std::vector<Span> spans;
    int size=0;
    int visible(int raw) const {
        return int(std::lower_bound(source.begin(),source.end(),raw)-source.begin());
    }
    int right(int i) const {return i<length(text)?source[i]:size;}
    int left(int i) const {
        if(i<=0)return 0;
        if(text[i-1]==L'▧')for(const auto& f:spans)
            if(f.style==Image && f.show.a==i-1 && f.raw.a==source[i-1])return f.raw.b;
        return source[i-1]+1;
    }
    int caret(int i) const {
        // Preserve the correct side of a collapsed delimiter on the next edit.
        if(focus.a>=0 && focus.empty() && visible(focus.a)==i)return focus.a;
        if(i==0 || text[i-1]=='\n') return right(i);
        if(i==length(text) || text[i]=='\n') return left(i);
        return right(i);
    }
    Range map(Range r) const {
        if(r.empty()) return {caret(r.a),caret(r.a)};
        return {right(r.a),left(r.b)};
    }
    void put(wchar_t c,int pos){text+=c;source.push_back(pos);}
    void plain(View s,int a,int b){for(;a<b;++a) put(s[a],a);}
    enum class InlineMode { Paragraph, Cell, Label };
    void inlineText(View s,int a,int b,int depth=0,InlineMode mode=InlineMode::Paragraph){
        if(depth>8 || b-a>16384){plain(s,a,b);return;}
        for(int i=a;i<b;){
            const int t=length(text);
            if(s[i]=='\\' && i+1<b && iswpunct(s[i+1])){
                put(s[i+1],i+1);
                spans.push_back({{t,t+1},{i,i+2},{i+1,i+2},0});
                i+=2;continue;
            }
            if(mode==InlineMode::Paragraph && at(s,i,L"[^")){
                int j=i+2;
                while(j<b && s[j]>='0' && s[j]<='9')++j;
                if(j>i+2 && j<b && s[j]==']' && (j+1==b || s[j+1]!='(')){
                    put('[',i);plain(s,i+2,j+1);
                    spans.push_back({{t,length(text)},{i,j+1},{i+2,j},FootRef});
                    i=j+1;continue;
                }
            }
            bool img=s[i]=='!' && i+1<b && s[i+1]=='[';
            if((img || s[i]=='[') && mode!=InlineMode::Label){
                int start=i+(img?2:1);
                auto part=s.substr(0,b);
                // Match nested brackets in alt text such as "Foto [1].png".
                size_t mark=start;
                int brackets=1;
                for(;mark<part.size();++mark){
                    if(part[mark]==L'\\' && mark+1<part.size()){++mark;continue;}
                    if(part[mark]==L'[')++brackets;
                    if(part[mark]==L']' && --brackets==0)break;
                }
                if(mark==part.size())mark=View::npos;
                if(img && mark!=View::npos && at(part,int(mark),L"][") &&
                   pictureId(part.substr(mark+2,pictureIdSize)) && at(part,int(mark+2+pictureIdSize),L"]")){
                    int end=int(mark+2+pictureIdSize);
                    if(mode==InlineMode::Cell){plain(s,i,end+1);i=end+1;continue;}
                    put(L'▧',i);
                    spans.push_back({{t,length(text)},{i,end+1},{start,int(mark)},Image,{int(mark)+2,end}});
                    i=end+1;continue;
                }
                if(mark!=View::npos && at(part,int(mark),L"](")){
                    int end=int(mark)+2, level=1;
                    for(;end<b;++end){
                        if(s[end]=='\\' && end+1<b){++end; continue;}
                        if(s[end]=='(') ++level;
                        if(s[end]==')' && --level==0) break;
                    }
                    if(end<b && (img || int(mark)>start)){
                        if(mode==InlineMode::Cell && (img || end==int(mark)+2)){
                            plain(s,i,end+1);i=end+1;continue;
                        }
                        if(img)put(L'▧',i);
                        else if(mode==InlineMode::Cell)inlineText(s,start,int(mark),depth+1,InlineMode::Label);
                        else plain(s,start,int(mark));
                        spans.push_back({{t,length(text)},{i,end+1},{start,int(mark)},img?Image:Link,{int(mark)+2,end}});
                        i=end+1;continue;
                    }
                }
            }
            View tag;int style=0;
            if(at(s,i,L"***")) {tag=L"***";style=Bold;}
            else if(at(s,i,L"**")) {tag=L"**";style=Bold;}
            else if(at(s,i,L"__")) {tag=L"__";style=Bold;}
            else if(at(s,i,L"~~")) {tag=L"~~";style=Strike;}
            else if(at(s,i,L"==") && (i==a || s[i-1]!='=') && i+2<b && s[i+2]!='='){
                tag=L"==";style=Highlight;
            }
            else if(s[i]=='\x60') {tag=L"\x60";style=Code;}
            else if(s[i]=='*') {tag=L"*";style=Italic;}
            else if(s[i]=='_' && (i==a || !iswalnum(s[i-1]))) {tag=L"_";style=Italic;}
            int start=i+length(tag);
            if(style && start<b && (!iswspace(s[start]) || style==Code)){
                auto match=s.substr(0,b).find(tag,start);
                if(style==Highlight){
                    while(match!=View::npos && (s[match-1]=='=' || (match+2<size_t(b) && s[match+2]=='=') ||
                            s[match-1]=='\\'))match=s.substr(0,b).find(tag,match+2);
                }
                if(match!=View::npos && int(match)>start && (style==Code || !iswspace(s[match-1]))){
                    int m=int(match),end=m+length(tag);
                    if(style==Code) plain(s,start,m);else inlineText(s,start,m,depth+1,mode);
                    spans.push_back({{t,length(text)},{i,end},{start,m},style});
                    if(tag.size()==3) spans.push_back({{t,length(text)},{i,end},{start,m},Italic});
                    i=end;continue;
                }
            }
            put(s[i],i);++i;
        }
    }
    static bool blockMark(int style){
        return (style>=Heading && style<=6) || style==Quote || style==Bullet || style==Task || style==Done;
    }
    static bool reveal(const Span& f,Range sel){
        if(blockMark(f.style))return true;
        if(f.style>=CodeBlock)return false;
        if(!sel.empty())return sel.a<f.raw.b && sel.b>f.raw.a;
        return (sel.a>f.raw.a || (sel.a==f.raw.a && f.style==Image)) && sel.a<f.raw.b;
    }
    bool sameMarkers(Range sel)const{
        for(auto i=firstSpan(live.a);i<spans.size() && spans[i].raw.a<=live.b;++i)
            if(spans[i].exposed!=reveal(spans[i],sel))return false;
        return true;
    }
    // Merge only the affected delimiters into the already parsed line.
    void expose(View s,int a,int b,int start,size_t first){
        const size_t end=spans.size();
        if(first==end)return;
        std::vector<unsigned char> show;
        for(size_t i=first;i<end;++i){
            auto& f=spans[i];
            if(!reveal(f,focus))continue;
            f.exposed=true;
            if(show.empty())show.resize(b-a);
            auto add=[&](int l,int h){std::fill(show.begin()+l-a,show.begin()+h-a,static_cast<unsigned char>(1));};
            if(f.style==Image)add(f.raw.a,f.raw.b);
            else {add(f.raw.a,f.inside.a);add(f.inside.b,f.raw.b);}
        }
        if(show.empty())return;
        int before=countWords(View(text).substr(start));
        int pos=length(text)-1,added=0;
        for(int i=b-1;i>=a;--i){
            if(pos>=start && source[pos]==i)--pos;
            else if(show[i-a])++added;
        }
        pos=length(text)-1;
        int dest=length(text)+added;
        text.resize(dest);source.resize(dest);
        for(int i=b-1;i>=a;--i){
            bool kept=pos>=start && source[pos]==i;
            if(!kept && !show[i-a])continue;
            --dest;text[dest]=show[i-a]?s[i]:text[pos];source[dest]=i;
            if(kept)--pos;
        }
        extraWords+=countWords(View(text).substr(start))-before;
        auto shown=[&](Range r){return Range{visible(r.a),visible(r.b)};};
        auto marker=[&](Range r){
            if(!r.empty())spans.push_back({shown(r),r,r,Syntax});
        };
        for(size_t i=first;i<end;++i){
            auto f=spans[i];
            spans[i].show=shown(blockMark(f.style) || !f.exposed?f.raw:f.inside);
            if(!f.exposed || (f.style==Italic && f.inside.a-f.raw.a==3))continue;
            marker({f.raw.a,f.inside.a});marker({f.inside.b,f.raw.b});
        }
    }
    void parse(View s,Range sel={-1,-1},const ScriptWords& commands=defaultWords){
        focus=sel;live=activeLines(s,sel);extraWords=0;wordCount=-1;imageColumn=0;
        size=length(s);text.clear();source.clear();spans.clear();
        headerEnd=frontMatterEnd(s);dividerCount=0;
        auto script=scriptMark(s,headerEnd);
        if(script.present && focus.a>=script.start && focus.a<script.end){
            focus.a=script.end;focus.b=std::max(focus.a,focus.b);
            live=activeLines(s,focus);
        }
        text.reserve(size);source.reserve(size);
        wchar_t fence=0;
        for(int a=0;a<size;){
            if(script.present && a==script.start){a=script.end;continue;}
            int b=lineEnd(s,a),start=length(text);
            auto line=s.substr(a,b-a);
            bool marker=(at(line,0,L"\x60\x60\x60") || at(line,0,L"~~~")) && (!fence || line[0]==fence);
            if(marker || fence){
                if(marker) fence=fence?0:line[0];
                plain(s,a,b);
                spans.push_back({{start,length(text)},{a,b},{a,b},marker?Fence:CodeBlock});
            }else if(auto comment=script.present && a>=script.end?scriptComment(line,commands):ScriptComment{};comment){
                // Collapse only the comment prefix. Keep the tag and its source
                // offsets verbatim, including when the caret leaves this line.
                auto first=spans.size();
                int from=a+comment.shown;
                plain(s,from==b?a:from,b);
                spans.push_back({{start,length(text)},{a,b},{from,b},Quote});
                if(a>=live.a && a<=live.b)expose(s,a,b,start,first);
            }else if(a>=headerEnd && divider(line)){
                ++dividerCount;
                plain(s,a,b);
                spans.push_back({{start,length(text)},{a,b},{a,b},Divider});
            }else if(line.size()>1 && line.front()=='|' && line.back()=='|'){
                bool rule=line.find_first_not_of(L"|-: \t")==View::npos && line.find(L"---")!=View::npos;
                // Keep the row intact for editing. Both screen and paper
                // render its cells using the grid rather than tab stops.
                auto row=spans.size();
                spans.push_back({{start,start},{a,b},{a,b},Table,{rule?1:0,0}});
                for(int j=a;j<b;++j){
                    wchar_t c=s[j];
                    if(c=='|' && (j==a || j==b-1))c=rule?L'┼':L'│';
                    else if(c=='|' && s[j-1]!='\\')c=L'\t';
                    else if(rule && c=='-')c=L'─';
                    put(c,j);
                }
                spans[row].show.b=length(text);
            }else{
                size_t first=spans.size();
                auto p=prefix(line);
                if(p.type==Task || p.type==Done || p.type==Bullet || p.type==Quote){
                    put(p.type==Task?L'☐':p.type==Done?L'☑':p.type==Quote?L'│':L'•',a);
                    put(L' ',a+p.size-1);
                }
                inlineText(s,a+p.size,b);
                if(p.size) spans.push_back({{start,length(text)},{a,b},{a+p.size,b},p.type});
                if(a>=live.a && a<=live.b) expose(s,a,b,start,first);
            }
            if(b<size) put('\n',b);
            a=b+1;
        }
        openFence=fence;
    }
    // The parser emits all ranges for one logical line contiguously, though
    // nested styles within it need not be sorted. Only search at line starts.
    size_t firstSpan(int start) const {
        return size_t(std::lower_bound(spans.begin(),spans.end(),start,
            [](const Span& f,int x){return f.raw.a<x;})-spans.begin());
    }
    bool unmarked(Range line) const {
        auto i=firstSpan(line.a);
        return i==spans.size() || spans[i].raw.a>line.b;
    }
    // Replace one line after a local edit, without re-tokenizing the rest.
    // oldLine uses pre-edit source coordinates. No LF can be added/removed.
    bool patchLine(View updated,Range oldLine,Range sel){
        int a=oldLine.a,b=oldLine.b,delta=length(updated)-size,end=b+delta;
        if(a<0 || b<a || b>size || end<a || end>length(updated) ||
           (a && updated[a-1]!='\n') || lineEnd(updated,a)!=end)return false;
        if(a==size && openFence)return false;
        // A header edit can reclassify both its opening and closing rules.
        if(a<headerEnd || (!headerEnd && frontMatterEnd(updated)))return false;
        if(at(updated,a,L"<!-- qillqay:guion ") || (b>a && right(visible(a))>b))return false;
        bool active=live.a>=0;
        if(active && (live.a!=a || live.b!=b || sel.a<a || sel.b>end))return false;
        auto first=firstSpan(a),last=firstSpan(b+1);
        for(size_t i=first;i<last;++i)
            if(spans[i].style==Fence || spans[i].style==CodeBlock || spans[i].style==Table)return false;
        auto part=updated.substr(a,end-a);
        if(at(part,0,L"\x60\x60\x60") || at(part,0,L"~~~") ||
           (part.size()>1 && part.front()=='|' && part.back()=='|'))return false;
        // A fragment alone lacks the document's script marker.
        if(scriptComment(part) && scriptMark(updated).present)return false;
        Projection row;
        row.parse(part,active?Range{sel.a-a,sel.b-a}:Range{-1,-1});
        int l=visible(a),h=visible(b),shift=length(row.text)-(h-l);
        if(wordCount>=0)wordCount+=row.words()-(countWords(View(text).substr(l,h-l))-extraWords);
        extraWords=row.extraWords;
        text.replace(l,h-l,row.text);
        if(shift>0)source.insert(source.begin()+h,size_t(shift),0);
        else if(shift<0)source.erase(source.begin()+h+shift,source.begin()+h);
        for(int j=0;j<length(row.text);++j)source[l+j]=row.source[j]+a;
        if(delta)for(size_t j=size_t(h+shift);j<source.size();++j)source[j]+=delta;
        auto offset=[](Span& f,int raw,int shown){
            f.raw.a+=raw;f.raw.b+=raw;f.inside.a+=raw;f.inside.b+=raw;
            f.show.a+=shown;f.show.b+=shown;
            if(f.style==Link || f.style==Image){f.target.a+=raw;f.target.b+=raw;}
        };
        for(size_t i=first;i<last;++i)if(spans[i].style==Divider)--dividerCount;
        dividerCount+=row.dividerCount;
        size_t count=row.spans.size();
        if(count>last-first)spans.insert(spans.begin()+last,count-(last-first),Span{});
        else if(count<last-first)spans.erase(spans.begin()+first+count,spans.begin()+last);
        for(size_t i=0;i<count;++i){
            auto& f=spans[first+i];f=row.spans[i];offset(f,a,l);
        }
        if(delta || shift)for(size_t i=first+count;i<spans.size();++i)offset(spans[i],delta,shift);
        size=length(updated);
        if(active){live={a,end};focus=sel;}
        return true;
    }
    // The other pane may have its live syntax on a different line. Patch
    // only the edited paragraph, keeping that pane's syntax and word offset.
    bool patchOtherLine(View updated,Range row,Range sel){
        if(live.a<0)return patchLine(updated,row,{-1,-1});
        auto next=activeLines(updated,sel);
        if(live.a==row.a && live.b==row.b){
            if(next.a!=row.a || next.b!=row.b+length(updated)-size)return false;
            return patchLine(updated,row,sel);
        }
        if(row.b>=live.a && row.a<=live.b)return false;
        int shift=row.b<live.a?length(updated)-size:0;
        if(next.a!=live.a+shift || next.b!=live.b+shift)return false;
        auto was=live;int extra=extraWords;
        live={-1,-1};extraWords=0;
        bool ok=patchLine(updated,row,{-1,-1});
        live=ok?next:was;if(ok)focus=sel;extraWords=extra;
        return ok;
    }
    // Switch between a clean projection and a single exposed line without
    // changing the underlying Markdown. A failed request leaves the view intact.
    bool toggleLine(View s,Range line,Range sel){
        if(size!=length(s) || line.a<0 || line.b<line.a || line.b>size ||
           lineStart(s,line.a)!=line.a || lineEnd(s,line.a)!=line.b)return false;
        auto was=live;
        if(was.a>=0 && (was.a!=line.a || was.b!=line.b))return false;
        auto oldFocus=focus;
        live=was.a<0?line:Range{-1,-1};focus=was.a<0?sel:Range{-1,-1};
        // Tables, fences and code are displayed identically in both modes.
        auto first=firstSpan(line.a);
        if(first==spans.size() || spans[first].raw.a>line.b)return true;
        int kind=spans[first].style;
        if(kind==Table || kind==Fence || kind==CodeBlock || kind==Divider)return true;
        if(patchLine(s,line,sel))return true;
        live=was;focus=oldFocus;
        return false;
    }
    // Expand hidden delimiters when a deletion removes a complete style, and
    // retain matching delimiters if a selection crosses an emphasis boundary.
    Patch change(View raw,Range r,wstring value) const {
        auto m=map(r);
        if(r.empty()){
            // A trailing blank belongs outside emphasis or a link. Otherwise the
            // closing '*' stops being Markdown as soon as the user presses Space.
            if(r.a && !value.empty() && iswspace(value.front()) && left(r.a)<right(r.a)){
                for(const auto& s:spans)if(s.show.b==r.a && s.style>=Bold && s.style<=Image)
                    m.a=m.b=std::max(m.b,s.raw.b);
            }
            return {m,std::move(value)};
        }
        bool erase=value.empty();
        wstring close, reopen;
        for(auto &s:spans){
            if(s.style==Syntax || s.exposed)continue;
            int l=s.show.a,h=s.show.b;
            if(r.a>=h || r.b<=l) continue;
            bool block=(s.style>=Heading && s.style<=6) || s.style==Quote || s.style==Bullet || s.style==Task || s.style==Done;
            if(block){
                if(s.style>=Quote && r.a<=l && r.b<=l+2) m.b=std::max(m.b,s.inside.a);
                if(r.a<=l && r.b>=h && (erase || r.a<l || r.b>h)) m.a=std::min(m.a,s.raw.a);
                continue;
            }
            if(s.style>=CodeBlock || (s.style==Italic && s.inside.a-s.raw.a==3)) continue;
            if(s.style==Image){m.a=std::min(m.a,s.raw.a);m.b=std::max(m.b,s.raw.b);continue;}
            if(r.a<=l && r.b>=h){
                if(erase || r.a<l || r.b>h || !s.style){
                    m.a=std::min(m.a,s.raw.a);m.b=std::max(m.b,s.raw.b);
                }
            }else if(r.a>l && r.b>h){
                close+=raw.substr(s.inside.b,s.raw.b-s.inside.b);
            }else if(r.a<l && r.b<h){
                reopen=wstring(raw.substr(s.raw.a,s.inside.a-s.raw.a))+reopen;
            }
        }
        if(erase && r.a==0 && r.b==length(text)) m={0,size};
        // The hidden document flag is not part of the visual selection.
        auto tag=scriptMark(raw);
        if(tag.present && m.a<=tag.start && m.b>=tag.end){
            if(!tag.start)m.a=tag.end;
            else if(!m.a)close.insert(0,raw.substr(tag.start,tag.end-tag.start));
        }
        return {m,close+value+reopen};
    }
};
// Bias towards the actual caret for repeated characters, e.g. editing "aaa".
inline Patch difference(View oldText,View current,int after){
    int a=0,b=length(oldText),end=length(current);
    // With repeated characters (especially consecutive newlines), the
    // inserted run ends at the caret. Never match its first character as
    // part of the old prefix or the edit may cross hidden Markdown.
    int prefixLimit=std::max(0,after-std::max(0,end-b));
    while(a<b && a<end && a<prefixLimit && oldText[a]==current[a]) ++a;
    while(b>a && end>a && oldText[b-1]==current[end-1]){--b;--end;}
    return {{a,b},wstring(current.substr(a,end-a))};
}
struct Action { int pos; wstring before,after; Range oldSel,newSel; };
struct History {
    std::vector<Action> undo,redo;
    bool grouping=false;
    size_t weight=0;
    void push(Action v,bool typed){
        redo.clear();
        weight+=v.before.size()+v.after.size();
        if(grouping && typed && !undo.empty()){
            auto& last=undo.back();
            if(last.pos+length(last.after)==v.pos && last.after.size()<128 && v.before.empty() && last.before.empty()){
                last.after+=v.after;last.newSel=v.newSel;return;
            }
        }
        grouping=typed;
        undo.push_back(std::move(v));
        while(undo.size()>1 && (undo.size()>300 || weight>4000000)){
            weight-=undo.front().before.size()+undo.front().after.size();undo.erase(undo.begin());
        }
    }
    bool step(wstring &raw,Range &sel,bool forward){
        auto& from=forward?redo:undo;auto& to=forward?undo:redo;
        if(from.empty()) return false;
        grouping=false;
        Action v=std::move(from.back());from.pop_back();
        raw.replace(v.pos,forward?v.before.size():v.after.size(),forward?v.after:v.before);
        sel=forward?v.newSel:v.oldSel;
        to.push_back(std::move(v));return true;
    }
};
}
