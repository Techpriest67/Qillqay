#pragma once
// Stream once instead of moving the RichEdit selection for every styled span.
// Only fixed RTF control words are emitted. Document and font names are plain
// Unicode data, including braces and backslashes that happen to look like RTF.
namespace formato {
using std::string;
enum Color : unsigned char { Paper=1, Text, Muted, Accent, Background, Title, Literal, Mark, HighlightInk, HighlightPaper, Hypertext, Quotation, HeaderBg, HeaderFg, GridLine, CellInk, OddRow, EvenRow };
enum Flags { Heavy=1, Slanted=2, Crossed=4, Under=8, MonoFont=16, Shaded=32, Highlighted=64, Wave=128 };
struct Run {
    unsigned char color=Text,flags=0,paragraph=0;
    signed char points=0;
    bool same(const Run& r)const{return flags==r.flags && points==r.points && color==r.color;}
};
inline void escape(string& out,wchar_t c){
    if(c=='\t')out+="\\tab ";
    else if(c>=32 && c<=126){
        if(c=='{'||c=='}'||c=='\\')out+='\\';
        out+=char(c);
    }else{
        out+="\\u";out+=std::to_string(static_cast<short>(c));out+='?';
    }
}
inline string rtf(const Projection& view,const Palette& p,View face,int size,int width,View raw={},const ScriptWords& words=defaultWords,int zoom=100,const vector<Range>& waves={}){
    const wstring& s=view.text;
    vector<Run> runs(s.size()+1);
    // Import known spelling marks with the text, before RichEdit may paint it.
    for(auto r:waves)for(int i=r.a;i<r.b;++i)runs[i].flags|=Wave;
    for(const auto& span:view.spans){
        auto r=span.show;
        if(!span.style || r.empty())continue;
        if(span.style<=6){
            static constexpr signed char extra[]={0,12,6,3,2,1,0};
            runs[r.a].paragraph=1;
            for(int i=r.a;i<r.b;i++){runs[i].flags|=Heavy;runs[i].points=extra[span.style];runs[i].color=Title;}
            continue;
        }
        unsigned char color=0,flags=0;
        switch(span.style){
        case Bold:flags=Heavy;break;
        case Italic:flags=Slanted;break;
        case Strike:flags=Crossed;break;
        case Highlight:flags=Highlighted;break;
        case Quote:flags=Slanted;color=Quotation;break;
        case Syntax:case Divider:color=Muted;break;
        case FootRef:flags=Heavy;color=Hypertext;break;
        case Link:flags=Under;color=Hypertext;break;
        case Image:color=Muted;break;
        case Code:case CodeBlock:case Fence:
            flags=MonoFont|Shaded;color=span.style==Fence?Muted:Literal;break;
        case Done:
            for(int i=r.a+1;i<r.b;i++)runs[i].color=Muted;
            [[fallthrough]];
        case Task:case Bullet:color=Mark;r.b=r.a+1;break;
        case Table:
            flags=Shaded;runs[r.a].paragraph=span.target.a?3:2;
            if(span.target.a)color=Muted;
            else if(!r.a || (r.a>1 && s[r.a-2]!=L'│' && s[r.a-2]!=L'┼')){
                flags|=Heavy;color=Accent;
            }
            break;
        default:continue;
        }
        for(int i=r.a;i<r.b;i++){
            if(color)runs[i].color=color;
            runs[i].flags|=flags;
            if(flags&MonoFont)runs[i].points=-1;
        }
    }
    script::Plan plan(raw,words);
    if(plan.enabled){
        face=L"Courier New";
        for(const auto& row:plan.rows){
            if(row.role==script::Plain || row.role==script::Shot)continue;
            int a=view.visible(row.a),b=view.visible(row.b);
            if(a>length(s))continue;
            runs[a].paragraph=static_cast<unsigned char>(10+row.role);
            for(int i=a;i<min(b,length(s));++i){
                auto& f=runs[i];
                if(script::heading(row.role) || row.role==script::Speaker){
                    f.flags|=Heavy;f.points=row.role==script::Title?5:0;
                    f.color=row.role==script::Speaker?Accent:Title;
                }else if(row.role==script::Direction || script::internal(row.role)){
                    f.flags|=Slanted;f.color=Quotation;
                }
            }
        }
    }
    string out;out.reserve(s.size()*2+512);
    auto number=[&](int x){out+=std::to_string(x);};
    out+="{\\rtf1\\ansi\\ansicpg1252\\deff0\\uc1{\\fonttbl{\\f0\\fnil\\fcharset0 ";
    for(auto c:face)if(c!=';')escape(out,c);
    out+=";}{\\f1\\fmodern\\fcharset0 Consolas;}}{\\colortbl;";
    for(auto c:{p.bg,p.fg,p.muted,p.accent,p.code,p.heading,p.syntax,p.mark,p.highlightInk(),p.highlightBg(),p.link,p.quote,p.headBg,p.headText,p.grid,p.cellText,p.cellBg,p.alternate}){
        out+="\\red";number(GetRValue(c));out+="\\green";number(GetGValue(c));out+="\\blue";number(GetBValue(c));out+=';';
    }
    if(!waves.empty())out+="\\red255\\green0\\blue0;";
    out+="}";
    int n=length(s);
    for(int start=0;start<=n;){
        int end=lineEnd(s,start);
        auto kind=runs[start].paragraph;
        out+="\\pard\\plain\\f0\\cf2\\fs";number(MulDiv(size*2,zoom,100));
        // Proportional line spacing would add 15% of a large picture's
        // height to the following gap. Use a constant margin instead.
        bool picture=end==start+1 && s[start]==L'▧';
        out+=picture?"\\sl240\\slmult1":"\\sl276\\slmult1";
        if(picture)out+="\\sb75\\sa95";
        else if(kind>=10){
            auto role=script::Role(kind-10);
            if(script::center(role))out+="\\qc";
            else if(role==script::Cut)out+="\\qr";
            int inset=width*script::indent(role)/100;
            if(inset){out+="\\li";number(inset);out+="\\ri";number(inset);}
            if(role==script::Scene || role==script::Act)out+="\\sb100\\sa75";
            else if(role==script::Pause && !(view.focus.a>=0 && view.visible(view.focus.a)==start))out+="\\fs12\\sl-135\\slmult0";
        }
        else if(!plan.enabled && kind<2){
            int em=10*MulDiv(size*2,zoom,100);
            auto m=spacing::metrics(raw,view,start,em);
            if(m.exact){out+="\\sl-";number(m.exact);out+="\\slmult0";}
            out+="\\sb";number(m.before);out+="\\sa";number(m.after);
        }
        else if(kind==1)out+=start?"\\sb45\\sa40":"\\sa40";
        else if(kind>=2){
            if(kind==3)out+="\\sl-20\\slmult0\\sa0";
            else out+="\\sa105";
            int tabs=int(std::count(s.begin()+start,s.begin()+end,L'\t'));
            for(int i=1;i<=min(tabs,MAX_TAB_STOPS);++i){out+="\\tx";number(width/(tabs+1)*i);}
        }else out+="\\sa30";
        out+=' ';
        for(int i=start;i<end;){
            auto f=runs[i];
            bool styled=f.color!=Text || f.points || f.flags;
            if(styled){
                out+='{';
                if(f.flags&Highlighted)out+="\\cf9\\highlight10";
                else if(f.color!=Text){out+="\\cf";number(f.color);}
                if(f.flags&Heavy)out+="\\b";
                if(f.flags&Slanted)out+="\\i";
                if(f.flags&Crossed)out+="\\strike";
                if(f.flags&Wave){out+="\\ulwave\\ulc";number(EvenRow+1);}
                else if(f.flags&Under)out+="\\ul";
                if(f.flags&MonoFont)out+="\\f1";
                if((f.flags&Shaded) && !(f.flags&Highlighted)){
                    out+="\\highlight";number(Background);
                }
                if(f.points){out+="\\fs";number(MulDiv((size+f.points)*2,zoom,100));}
                out+=' ';
            }
            do{escape(out,s[i++]);}while(i<end && runs[i].same(f));
            if(styled)out+='}';
        }
        if(end==n)break;
        out+="\\par\n";start=end+1;
    }
    // RichEdit consumes the final paragraph break in a whole-document RTF
    // import. Preserve an actual trailing LF (including multiple blank lines).
    if(!s.empty() && s.back()=='\n')out+="\\par ";
    out+="}";
    return out;
}
inline bool stream(HWND w,const Projection& view,const Palette& colors,View face,int size,int width,View raw={},const ScriptWords& words=defaultWords,int zoom=100,const vector<Range>& waves={}){
    string data=rtf(view,colors,face,size,width,raw,words,zoom,waves);
    PlainInput input{reinterpret_cast<const BYTE*>(data.data()),data.size()};
    EDITSTREAM st{};st.dwCookie=reinterpret_cast<DWORD_PTR>(&input);st.pfnCallback=copyUnicode;
    send(w,EM_STREAMIN,SF_RTF,reinterpret_cast<LPARAM>(&st));
    // Never trust the import to be lossless for unfamiliar Unicode or pasted
    // control characters. The editor's caret offsets must match the source map.
    auto actual=richText(w);
#ifdef QILLQAY_VALIDAR
    if(st.dwError || actual!=view.text){
        size_t j=0;while(j<view.text.size()&&j<actual.size()&&view.text[j]==actual[j])++j;
        printf("RTF fallback, error=%lu n=%zu expected=%zu first diff=%zu (%04x vs %04x)\n",
            st.dwError,actual.size(),view.text.size(),j,unsigned(actual[j]),unsigned(view.text[j]));
        fflush(stdout);
    }
#endif
    return !st.dwError && actual==view.text;
}
}
