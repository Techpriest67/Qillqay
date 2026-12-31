#pragma once
#include "destinos.hpp"
namespace webPaste {
using std::string;
using std::string_view;
inline UINT format(){static auto f=RegisterClipboardFormatW(L"HTML Format");return f;}
wstring lower(wstring s){for(auto& c:s)c=towlower(c);return s;}
wstring unescape(View s){
    static const std::map<View,wchar_t> named={
        {L"amp",'&'},{L"lt",'<'},{L"gt",'>'},{L"quot",'"'},{L"apos",'\''},{L"nbsp",' '},
        {L"ndash",L'–'},{L"mdash",L'—'},{L"hellip",L'…'},{L"bull",L'•'},{L"copy",L'©'},
        {L"ldquo",L'“'},{L"rdquo",L'”'},{L"lsquo",L'‘'},{L"rsquo",L'’'},
        {L"aacute",L'á'},{L"eacute",L'é'},{L"iacute",L'í'},{L"oacute",L'ó'},{L"uacute",L'ú'},
        {L"ntilde",L'ñ'},{L"uuml",L'ü'},{L"iexcl",L'¡'},{L"iquest",L'¿'},{L"laquo",L'«'},{L"raquo",L'»'}
    };
    wstring out;
    for(size_t i=0;i<s.size();++i){
        if(s[i]=='&'){
            auto n=s.substr(i+1,16).find(';');
            if(n!=View::npos && n>0){
                View key=s.substr(i+1,n);auto it=named.find(key);
                if(it!=named.end()){out+=it->second;i+=n+1;continue;}
                if(key.front()=='#'){
                    auto k=wstring(key.substr(1));bool hex=!k.empty() && (k[0]=='x' || k[0]=='X');
                    wchar_t* end=nullptr;auto v=wcstoul(k.c_str()+hex,&end,hex?16:10);
                    if(!*end && v>=32 && v<=0x10ffff && !(v>=0xd800 && v<=0xdfff)){
                        if(v>65535){v-=65536;out+=wchar_t(0xd800+(v>>10));v=0xdc00+(v&1023);}
                        out+=wchar_t(v);i+=n+1;continue;
                    }
                }
            }
        }
        out+=s[i];
    }
    return out;
}
wstring attr(View tag,View key){
    size_t i=0;
    while(i<tag.size()){
        while(i<tag.size() && iswspace(tag[i]))++i;
        auto a=i;
        while(i<tag.size() && !iswspace(tag[i]) && tag[i]!='=')++i;
        auto name=tag.substr(a,i-a);
        while(i<tag.size() && iswspace(tag[i]))++i;
        if(i==tag.size() || tag[i]!='=')continue;
        ++i;while(i<tag.size() && iswspace(tag[i]))++i;
        wchar_t q=i<tag.size() && (tag[i]=='"' || tag[i]=='\'')?tag[i++]:0;
        a=i;while(i<tag.size() && (q?tag[i]!=q:!iswspace(tag[i])))++i;
        if(lower(wstring(name))==key)return unescape(tag.substr(a,i-a));
        if(q && i<tag.size())++i;
    }
    return {};
}
wstring url(wstring value,const wstring& base){
    if(value.empty() || value.size()>4096)return {};
    if(!links::web(value) && links::web(base) && value.find(':')==wstring::npos){
        auto host=base.find_first_of(L"/?#",base.find(L"://")+3);
        auto root=base.substr(0,host);
        auto path=base.substr(0,base.find_first_of(L"?#"));
        if(at(value,0,L"//"))value=base.substr(0,base.find(':')+1)+value;
        else if(value[0]=='/')value=root+value;
        else if(value[0]=='#')value=base.substr(0,base.find('#'))+value;
        else value=(path==root?root+L"/":path.substr(0,path.rfind('/')+1))+value;
    }
    if(!links::web(value))return {};
    wstring safe;for(auto c:value){if(c=='(')safe+=L"%28";else if(c==')')safe+=L"%29";else safe+=c;}
    return safe;
}
struct Parser {
    View html;wstring base;int cursor=0,skipping=0,pre=0,code=0,quote=0,cells=0,rows=0;
    wstring out;
    struct Tag {wstring name,marker,link;size_t start;int counter;};
    vector<Tag> stack;
    void line(int count=1){
        if(cells || out.empty())return;
        while(!out.empty() && out.back()==' ')out.pop_back();
        int n=0;while(n<count && n<int(out.size()) && out[out.size()-1-n]=='\n')++n;
        if(!out.empty())out.append(count-n,'\n');
    }
    void content(View src){
        if(skipping)return;
        auto text=unescape(src);
        if(pre || code){out+=text;return;}
        for(auto c:text){
            if(iswspace(c) || c==0xa0){
                if(!out.empty() && out.back()!='\n' && out.back()!=' ')out+=' ';
            }else{
                if(quote && (out.empty() || out.back()=='\n'))out+=L"> ";
                if(c=='\\' || c=='*' || c=='[' || c==']' || c=='\x60' || c=='_' || (cells && c=='|'))out+='\\';
                out+=c;
            }
        }
    }
    void close(){
        auto t=std::move(stack.back());stack.pop_back();auto& name=t.name;
        if(skipping){--skipping;return;}
        if(name==L"pre"){--pre;line();out+=L"\x60\x60\x60";line(2);return;}
        if(pre)return;
        if(name==L"code")--code;
        if(!t.marker.empty() && out.size()>=t.start){
            auto a=out.find_first_not_of(L' ',t.start);
            if(a!=wstring::npos){
                bool space=out.back()==' ';if(space)out.pop_back();
                out.insert(a,t.marker);
                if(t.marker==L"[")out+=L"]("+t.link+L")";else out+=t.marker;
                if(space)out+=' ';
            }
        }
        if(name==L"blockquote")--quote;
        if(name==L"tr" && cells){
            out+=L" |";int n=cells;cells=0;line();
            if(!rows++){for(int i=0;i<n;++i)out+=L"| --- ";out+=L"|";line();}
        }
        if(name==L"li" || name==L"div")line();
        if(name==L"ol" || name==L"ul" || name==L"blockquote" || name==L"table" ||
           name==L"p" || (name.size()==2 && name[0]=='h' && iswdigit(name[1])))line(2);
    }
    void token(View tag){
        bool end=tag.front()=='/';if(end)tag.remove_prefix(1);
        auto n=tag.find_first_of(L" \t\n/");auto name=lower(wstring(tag.substr(0,n)));
        if(name.empty() || name[0]=='!')return;
        if(end){
            for(size_t i=stack.size();i;--i)if(stack[i-1].name==name){
                while(stack.size()>=i)close();
                break;
            }
            return;
        }
        bool single=tag.back()=='/' || name==L"br" || name==L"hr" || name==L"img" || name==L"meta" ||
            name==L"link" || name==L"input" || name==L"source" || name==L"wbr" || name==L"col";
        View props=tag.substr(name.size());
        auto style=lower(attr(props,L"style"));
        style.erase(std::remove_if(style.begin(),style.end(),[](wchar_t c){return iswspace(c);}),style.end());
        auto css=[&](View s){return style.find(s)!=wstring::npos;};
        if(skipping || name==L"script" || name==L"style" || name==L"head" || name==L"iframe" ||
           name==L"template" || name==L"svg" || css(L"display:none")){
            if(!single){++skipping;stack.push_back({name});}return;
        }
        Tag t{name};
        if(name==L"pre"){line(2);out+=L"\x60\x60\x60\n";++pre;}
        else if(pre){if(name==L"br")out+='\n';}
        else if(name==L"br"){if(cells)out+=L"<br>";else line();}
        else if(name==L"hr"){line(2);out+=L"---";line(2);}
        else if(name==L"img")content(attr(props,L"alt"));
        else if(name==L"p" || name==L"div"){
            if(stack.empty() || stack.back().name!=L"li")line(name==L"p"?2:1);
        }else if(name.size()==2 && name[0]=='h' && name[1]>='1' && name[1]<='6'){
            line(2);out.append(name[1]-'0','#');out+=' ';
        }else if(name==L"ul" || name==L"ol"){
            line();if(name==L"ol")t.counter=clamp(_wtoi(attr(props,L"start").c_str()),1,1000000);
        }else if(name==L"li"){
            line();int depth=0;Tag* list=nullptr;
            for(auto& parent:stack)if(parent.name==L"ul" || parent.name==L"ol"){++depth;list=&parent;}
            if(depth>1)out.append((depth-1)*2,' ');
            out+=list && list->counter?to_wstring(list->counter++)+L". ":L"- ";
        }else if(name==L"blockquote"){line(2);++quote;}
        else if(name==L"table"){line(2);rows=0;}
        else if(name==L"tr"){line();cells=0;}
        else if(name==L"td" || name==L"th")out+=cells++?L" | ":L"| ";
        else if(name==L"a"){t.link=url(attr(props,L"href"),base);if(!t.link.empty())t.marker=L"[";}
        else if(name==L"code"){++code;t.marker=L"\x60";}
        else if(name==L"s" || name==L"strike" || name==L"del" || css(L"line-through"))t.marker=L"~~";
        else if(name==L"mark")t.marker=L"==";
        else{
            if(name==L"b" || name==L"strong" || css(L"font-weight:bold") || css(L"font-weight:700"))t.marker=L"**";
            if(name==L"em" || name==L"i" || css(L"font-style:italic"))t.marker+='*';
        }
        t.start=out.size();if(!single)stack.push_back(std::move(t));
    }
    wstring run(){
        while(cursor<length(html)){
            if(stack.size()>96 || out.size()>4*1024*1024)return {};
            if(html[cursor]!='<'){
                auto end=html.find('<',cursor);
                content(html.substr(cursor,end-cursor));
                cursor=end==View::npos?length(html):int(end);continue;
            }
            if(at(html,cursor,L"<!--")){
                auto end=html.find(L"-->",cursor+4);if(end==View::npos)break;
                cursor=int(end)+3;continue;
            }
            int a=++cursor;wchar_t q=0;
            while(cursor<length(html)){
                wchar_t c=html[cursor];
                if(q){if(q==c)q=0;}else if(c=='\'' || c=='"')q=c;else if(c=='>')break;
                ++cursor;
            }
            if(cursor==length(html))return {};
            if(cursor>a)token(html.substr(a,cursor-a));
            ++cursor;
        }
        while(!stack.empty())close();
        auto first=out.find_first_not_of(L" \t\n");if(first==wstring::npos)return {};
        return out.substr(first,out.find_last_not_of(L" \t\n")-first+1);
    }
};
// CF_HTML offsets are bytes in the UTF-8 payload, including its header.
wstring convert(string_view bytes){
    if(bytes.empty() || bytes.size()>4*1024*1024)return {};
    bytes=bytes.substr(0,bytes.find('\0'));
    auto header=bytes.substr(0,min<size_t>(4096,bytes.find('<')));
    auto field=[&](string_view key){
        auto i=header.find(key);if(i==string_view::npos)return string{};
        auto s=header.substr(i+key.size());return string(s.substr(0,s.find_first_of("\r\n")));
    };
    auto offset=[&](string_view key){
        string s=field(key);if(s.empty())return string_view::npos;
        char* end=nullptr;size_t v=strtoul(s.c_str(),&end,10);
        return !*end && v<=bytes.size()?v:string_view::npos;
    };
    auto a=offset("StartFragment:"),b=offset("EndFragment:");
    if(a==string_view::npos || b==string_view::npos || a>=b){
        constexpr string_view start="<!--StartFragment-->";
        a=bytes.find(start);b=bytes.find("<!--EndFragment-->");
        if(a!=string_view::npos && b!=string_view::npos && a+start.size()<b)a+=start.size();
        else {a=offset("StartHTML:");b=offset("EndHTML:");}
        if(a==string_view::npos || b==string_view::npos || a>=b)return {};
    }
    wstring html,base;files::Format fmt;
    if(!files::decode(string(bytes.substr(a,b-a)),html,fmt))return {};
    files::decode(field("SourceURL:"),base,fmt);
    return Parser{html,base}.run();
}
string fromHandle(HANDLE h){
    string data;
    if(h){
        auto n=GlobalSize(h);
        if(n && n<=4*1024*1024)if(auto p=GlobalLock(h)){
            data.assign(static_cast<const char*>(p),n);GlobalUnlock(h);
        }
    }
    return data;
}
bool insert(HWND w,string_view data){
    auto value=convert(data);if(value.empty())return false;
    remember();
    auto patch=visual()?projection.change(doc().raw,selection(w),value):Patch{doc().sel,value};
    replaceRange(patch.range,patch.text);
    return true;
}
bool paste(HWND w){
    if(!IsClipboardFormatAvailable(format()) || !OpenClipboard(w))return false;
    auto data=fromHandle(GetClipboardData(format()));
    CloseClipboard();
    if(!IsClipboardFormatAvailable(CF_UNICODETEXT) &&
       (IsClipboardFormatAvailable(CF_DIB) || IsClipboardFormatAvailable(RegisterClipboardFormatW(L"PNG"))))return false;
    return insert(w,data);
}
}
