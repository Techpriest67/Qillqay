#pragma once
namespace htmlExport {
using Result=portable::Result;
wstring escape(View s){
    wstring out;
    for(auto c:s)switch(c){
        case '&':out+=L"&amp;";break;
        case '<':out+=L"&lt;";break;
        case '>':out+=L"&gt;";break;
        case '"':out+=L"&quot;";break;
        default:out+=c;
    }
    return out;
}
wstring color(COLORREF c){
    wchar_t buf[8];swprintf_s(buf,L"#%02x%02x%02x",GetRValue(c),GetGValue(c),GetBValue(c));return buf;
}
wstring css(bool scriptMode){
    wstring font;
    for(auto c:cfg.face)if(iswalnum(c) || c==' ' || c=='-')font+=c;
    return L"body{margin:0;background:"+color(pal.bg)+L";color:"+color(pal.fg)+L";font:"+
        to_wstring(cfg.fontSize)+L"pt/1.55 "+(scriptMode?L"'Courier New',monospace":L"'"+font+L"',sans-serif")+L"}"
        L"main{max-width:46em;margin:auto;padding:2em 5% 0;overflow-wrap:anywhere}main>:last-child{margin-bottom:0}"
        L"h1,h2,h3,h4,h5,h6{color:"+color(pal.heading)+L";line-height:1.25}"
        L"a{color:"+color(pal.link)+L"}code,pre{background:"+color(pal.code)+L";color:"+color(pal.mark)+L"}"
        L"pre{white-space:pre-wrap;padding:1em}mark{background:"+color(pal.highlightBg())+L";color:"+color(pal.highlightInk())+L"}"
        L"blockquote{margin:1em 0;padding-left:1em;border-left:3px solid "+color(pal.accent)+L";color:"+color(pal.quote)+L"}"
        L"hr{border:0;border-top:1px solid "+color(pal.border)+L"}img{max-width:100%;height:auto}"
        L"table{width:100%;table-layout:fixed;border-collapse:collapse;margin:1em 0;text-align:left}"
        L"th,td{padding:.35em .6em;border:1px solid "+color(pal.grid)+L"}th{color:"+color(pal.headText)+L";background:"+color(pal.headBg)+L"}"
        L"td{color:"+color(pal.cellText)+L";background:"+color(pal.cellBg)+L"}tr:nth-child(even) td{background:"+color(pal.alternate)+L"}"
        L".note{font-size:.9em}.speaker,.title{text-align:center;font-weight:bold}.speaker{color:"+color(pal.accent)+L";margin-bottom:0}"
        L".speech{margin:0 20%}.direction{margin:0 27%;font-style:italic;color:"+color(pal.quote)+L"}"
        L".cut{text-align:right}.task{list-style:none}@media print{body{print-color-adjust:exact}tr,img{break-inside:avoid}}";
}
struct Page {
    const Document& doc;
    portable::Copy& copy;
    wstring out;
    Result status=Result::Ok;
    std::set<wstring> references,definitions;
    std::map<wstring,int> headings;
    void image(View text,const Span& s){
        wstring id;
        status=copy.include(doc,wstring(text.substr(s.target.a,s.target.size())),id);
        if(status!=Result::Ok)return;
        for(auto& pic:copy.file.pictures)if(pic.name==id){
            std::string data;
            if(!portable::append(data,pic,"") || data.size()+out.size()>files::maxDocumentBytes){status=Result::Limit;return;}
            Range end;int width=imagePercent(text,s,&end);
            out+=L"<img alt=\""+escape(text.substr(s.inside.a,end.a-s.inside.a))+L"\"";
            if(width)out+=L" style=\"width:"+to_wstring(width)+L"%\"";
            out+=L" src=\"";
            out.append(data.begin()+data.find("data:"),data.end());out+=L"\">";
            return;
        }
        status=Result::Missing;
    }
    void inlineHtml(View text){
        Projection row;row.size=length(text);row.inlineText(text,0,row.size);
        // Order outer styles first, close nested elements in reverse order.
        std::stable_sort(row.spans.begin(),row.spans.end(),[](auto& l,auto& r){
            return l.raw.a!=r.raw.a?l.raw.a<r.raw.a:l.raw.b>r.raw.b;
        });
        vector<std::pair<int,wstring>> endings;
        int pos=0;
        auto advance=[&](int limit){
            while(!endings.empty() && endings.back().first<=limit){
                auto& e=endings.back();
                if(pos<e.first)out+=escape(View(row.text).substr(pos,e.first-pos));
                pos=e.first;out+=e.second;endings.pop_back();
            }
            if(pos<limit)out+=escape(View(row.text).substr(pos,limit-pos));
            pos=limit;
        };
        for(const auto& s:row.spans){
            if(!s.style || s.show.a<pos)continue;
            advance(s.show.a);
            wstring tag,attrs;
            switch(s.style){
            case Bold:tag=L"strong";break;
            case Italic:tag=L"em";break;
            case Strike:tag=L"del";break;
            case Highlight:tag=L"mark";break;
            case Code:tag=L"code";break;
            case Image:
                image(text,s);if(status!=Result::Ok)return;
                pos=s.show.b;continue;
            case Link:{
                auto url=links::destination(wstring(text.substr(s.target.a,s.target.size())));
                if(links::web(url) || at(url,0,L"#") || links::starts(url,L"mailto:")){
                    tag=L"a";attrs=L" href=\""+escape(url)+L"\"";
                }
                break;
            }
            case FootRef:{
                auto id=footnotes::key(text,s);
                out+=L"<sup";
                if(references.insert(id).second)out+=L" id=\"ref-"+id+L"\"";
                out+=L"><a href=\"#fn-"+id+L"\">["+id+L"]</a></sup>";
                pos=s.show.b;continue;
            }
            }
            if(!tag.empty()){
                out+=L"<"+tag+attrs+L">";
                endings.emplace_back(s.show.b,L"</"+tag+L">");
            }
        }
        advance(length(row.text));
    }
    void tableRow(const tablas::Row& row,const tablas::Row& rule,bool header){
        out+=L"<tr>";
        wstring cell=header?L"th":L"td";
        for(size_t i=0;i<row.size() && status==Result::Ok;++i){
            out+=L"<"+cell;
            if(i<rule.size() && !rule[i].empty() && rule[i].back()==':')
                out+=rule[i].front()==':'?L" style=\"text-align:center\"":L" style=\"text-align:right\"";
            out+=L">";
            View v=row[i];
            for(;;){
                auto e=v.find(L"<br>");inlineHtml(v.substr(0,e));
                if(e==View::npos || status!=Result::Ok)break;
                out+=L"<br>";v.remove_prefix(e+4);
            }
            out+=L"</"+cell+L">";
        }
        out+=L"</tr>\n";
    }
    Result build(){
        View text=exportBody(doc.raw);
        int headerEnd=frontMatterEnd(doc.raw);
        auto mark=scriptMark(doc.raw,headerEnd);
        script::Plan plan(doc.raw,cfg.scriptWords);
        out=L"<!doctype html>\n<html><head><meta charset=\"utf-8\">"
            L"<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">"
            L"<meta http-equiv=\"Content-Security-Policy\" content=\"default-src 'none'; img-src data:; style-src 'unsafe-inline'; base-uri 'none'\">"
            L"<title>"+escape(doc.title())+L"</title><style>"+css(plan.enabled)+L"</style></head>\n<body><main>\n";
        wchar_t fence=0;
        wstring block;tablas::Row rule;
        auto close=[&](){
            if(block==L"table")out+=L"</tbody>";
            if(!block.empty()){out+=L"</"+block+L">\n";block.clear();}
        };
        auto group=[&](wstring tag,bool br=false,wstring attrs=L""){
            if(block==tag){if(br)out+=L"<br>\n";return;}
            close();block=tag;out+=L"<"+block+attrs+L">";
        };
        for(int a=0;a<length(text) && status==Result::Ok;){
            if(out.size()>files::maxDocumentBytes)return Result::Limit;
            int start=a,b=lineEnd(text,a);auto line=text.substr(a,b-a);a=b+1;
            auto role=script::Plain;
            if(plan.enabled){
                if(start==mark.start)continue;
                role=plan.rows[plan.index(start)].role;
                if(script::internal(role))continue;
            }
            if((at(line,0,L"\x60\x60\x60") || at(line,0,L"~~~")) && (!fence || line.front()==fence)){
                close();
                if(fence){out+=L"</code></pre>\n";fence=0;}
                else{out+=L"<pre><code>";fence=line.front();}
                continue;
            }
            if(fence){out+=escape(line)+L"\n";continue;}
            if(line.empty()){close();continue;}
            if(line.size()>1 && line.front()=='|' && line.back()=='|'){
                if(block==L"table"){tableRow(tablas::split(line),rule,false);continue;}
                if(a<length(text)){
                    auto next=tablas::line(text,a);
                    auto head=tablas::split(line);rule=tablas::split(next);
                    if(tablas::isRule(rule) && head.size()==rule.size()){
                        group(L"table");out+=L"<thead>";tableRow(head,rule,true);out+=L"</thead><tbody>";
                        a+=length(next)+1;continue;
                    }
                }
            }
            auto p=prefix(line);
            if(role==script::Speaker && p.type==3){line.remove_prefix(p.size);p={};}
            if(p.type>=Heading && p.type<=6){
                close();line.remove_prefix(p.size);
                auto id=links::slug(line);int n=++headings[id];if(n>1)id+=L"-"+to_wstring(n);
                auto tag=L"h"+to_wstring(p.type);
                out+=L"<"+tag+(role==script::Title?L" class=\"title\"":L"")+L" id=\""+escape(id)+L"\">";
                inlineHtml(line);out+=L"</"+tag+L">\n";continue;
            }
            if(start>=headerEnd && divider(line)){close();out+=L"<hr>\n";continue;}
            if(p.type==Quote){group(L"blockquote",true);inlineHtml(line.substr(p.size));continue;}
            int digits=0;while(digits<length(line) && line[digits]>='0' && line[digits]<='9')++digits;
            bool ordered=digits>0 && digits<10 && at(line,digits,L". ");
            if(ordered || p.type==Bullet || p.type==Task || p.type==Done){
                if(ordered)group(L"ol",false,L" start=\""+wstring(line.substr(0,digits))+L"\"");
                else group(L"ul");
                if(p.type==Task || p.type==Done){
                    out+=L"<li class=\"task\">";out+=p.type==Done?L"☑ ":L"☐ ";
                }else out+=L"<li>";
                inlineHtml(line.substr(ordered?digits+2:p.size));out+=L"</li>\n";continue;
            }
            if(at(line,0,L"[^")){
                size_t j=2;
                while(j<line.size() && line[j]>='0' && line[j]<='9')++j;
                if(j>2 && at(line,int(j),L"]:")){
                    close();wstring id(line.substr(2,j-2));
                    out+=L"<p class=\"note\"";
                    if(definitions.insert(id).second)out+=L" id=\"fn-"+id+L"\"";
                    out+=L"><a href=\"#ref-"+id+L"\">["+id+L"] ↩</a> ";
                    inlineHtml(tablas::trim(line.substr(j+2)));out+=L"</p>\n";continue;
                }
            }
            if(plan.enabled){
                close();
                wstring style=role==script::Speaker?L"speaker":role==script::Direction?L"direction":
                    role==script::Speech?L"speech":role==script::Cut?L"cut":L"action";
                out+=L"<p class=\""+style+L"\">";inlineHtml(line);out+=L"</p>\n";
            }else{group(L"p",true);inlineHtml(line);}
        }
        if(status!=Result::Ok)return status;
        close();if(fence)out+=L"</code></pre>";
        out+=L"</main></body></html>\n";
        if(out.size()>files::maxDocumentBytes || !files::encode(out,copy.file.disk,files::Format{}) ||
           copy.file.disk.size()>files::maxDocumentBytes)return Result::Limit;
        return Result::Ok;
    }
};
bool confirm(const vector<wstring>& paths){
    for(size_t i=0;i<paths.size();){
        wstring prompt=tx(L"¿Incluir estas imágenes y sus metadatos en el HTML?\n",
            L"Include these images and their metadata in the HTML file?\n",
            L"¿Kay siq’ikunata willayninkunawan kuska HTML qillqaman yapankichu?\n");
        for(int n=0;n<8 && i<paths.size();++n,++i)prompt+=L"\n"+paths[i];
        if(MessageBoxW(win,prompt.c_str(),L"Qillqay",MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)!=IDYES)return false;
    }
    return true;
}
void save(){
    const auto& d=doc();
    auto suggested=d.path.empty()?d.title():d.path;
    auto dot=suggested.find_last_of('.');
    if(dot!=wstring::npos && dot>=files::dir(suggested).size())suggested.resize(dot);
    auto path=dialog(true,L"HTML (*.html)\0*.html\0",L"html",suggested+L".html");
    if(path.empty())return;
    if(!links::html(path)){alert(tx(L"Usa la extensión .html",L"Use the .html extension",L".html tukukuyniyuq kachun"));return;}
    portable::Copy copy;
    auto result=Page{d,copy}.build();
    if(result==Result::Ok)result=writeCopy(copy,path,confirm);
    if(result==Result::Ok){
        statusText=tx(L"HTML guardado",L"HTML saved",L"HTML waqaychasqa");invalidate();
    }else if(result==Result::Missing){
        wstring msg=tx(L"No se pudo incluir la imagen",L"Could not embed the image",L"Manam siq’ita yapayta atikunchu");
        alert((msg+L"\n"+copy.problem).c_str());
    }else if(result==Result::Limit)alert(tx(L"El HTML supera el límite de tamaño.",L"HTML size limit exceeded.",L"HTML ancha hatunmi."));
    else if(result!=Result::Cancelled)alert(tx(L"No se pudo guardar el HTML.",L"Could not save HTML.",L"Manam HTML waqaychayta atikunchu."));
}
}
