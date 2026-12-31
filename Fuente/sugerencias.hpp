#pragma once
namespace spelling {
constexpr int addWord=400,firstSuggestion=401,maxSuggestions=quechua::Lexicon::suggestionLimit;
struct Correction {
    Range source;
    wstring word;
    vector<wstring> choices;
    const Document* file=nullptr;
    int language=NoSpell;
    void offer(wstring s){
        if(s.empty() || s==word || s.size()>128 || s.find_first_of(L"\r\n\t")!=wstring::npos)return;
        if(std::find(choices.begin(),choices.end(),s)==choices.end())choices.push_back(std::move(s));
    }
    void suggest(){
        if(speller){
            ComPtr<IEnumString> list;
            if(FAILED(speller->Suggest(word.c_str(),&list)) || !list)return;
            LPWSTR s=nullptr;
            while(choices.size()<maxSuggestions && list->Next(1,&s,nullptr)==S_OK && s){
                offer(s);CoTaskMemFree(s);s=nullptr;
            }
            return;
        }
        if(lexicon.ready()){
            choices=lexicon.suggestions(word);
            return;
        }
        // Keep the local Spanish fallback independent of the Quechua search.
        if(word.size()>32 || !spanish.dict)return;
        auto test=[&](const wstring& s){
            if(!s.empty() && spanish.correct(s))offer(s);
            return choices.size()>=maxSuggestions;
        };
        View letters=L"aeiouáéíóúübcdfghjklmnñpqrstvwxyz";
        for(int i=0;i<length(word);++i){
            auto s=word;
            if(i+1<length(word)){std::swap(s[i],s[i+1]);if(test(s))return;}
            if(test(wstring(word).erase(i,1)))return;
        }
        for(int i=0;i<=length(word);++i)for(wchar_t c:letters){
            if(i<length(word) && c!=word[i] && test(wstring(word).replace(i,1,1,c)))return;
            if(test(wstring(word).insert(i,1,c)))return;
        }
    }
    void append(HMENU m)const{
        if(word.empty())return;
        int id=firstSuggestion;
        for(auto s:choices){
            for(size_t pos=0;(pos=s.find('&',pos))!=wstring::npos;pos+=2)s.insert(pos,1,L'&');
            item(m,id++,s.c_str());
        }
        item(m,addWord,tx(L"Agregar al diccionario personal",L"Add to personal dictionary",L"Kikin simi qullqayman yapay"));
        divider(m);
    }
    bool apply(int id)const{
        if(id!=addWord && (id<firstSuggestion || id>=firstSuggestion+int(choices.size())))return false;
        if(word.empty() || active<0 || file!=&doc() || doc().mode==Reader || busy || composing ||
           selected!=language || source.b>length(doc().raw) || doc().raw.compare(source.a,source.size(),word)!=0)return true;
        if(id==addWord){
            if(!personal.add(word)){
                alert(tx(L"No se pudo guardar la palabra.",L"Could not save the word.",L"Manam simita waqaychayta atikunchu."));
                return true;
            }
            // Clear all occurrences without changing Markdown or history.
            for(auto& d:docs){
                auto& marks=d->waves;
                marks.erase(std::remove_if(marks.begin(),marks.end(),[](const Document::Wave& m){
                    return personal.contains(m.word);
                }),marks.end());
            }
            remember();render(false);
        }else{
            remember();pending=0;replaceRange(source,choices[id-firstSuggestion]);
        }
        return true;
    }
};
inline Correction atWord(HWND w,int index){
    if(!editable(w) || !checking() || !ready || composing || busy)return {};
    View text=visual()?View(projection.text):View(doc().raw);
    if(index<0 || index>length(text))return {};
    auto letter=[&](int i){return i>=0 && i<length(text) && (iswalpha(text[i]) || quechua::apostrophe(text[i]));};
    if(!letter(index) && !letter(index-1))return {};
    int a=index,b=index;
    while(a>0 && letter(a-1) && index-a<=96)--a;
    while(letter(b) && b-a<=96)++b;
    if(b-a>96)return {};
    int start=lineStart(text,a);
    // Keep the script tag protection used by the underline pass.
    if(scriptMark(doc().raw).present){
        wstring sample(text.substr(start,lineEnd(text,b)-start));
        skipCommentTags(sample,start,doc().raw,visual()?&projection:nullptr);
        if(sample[a-start]==' ')return {};
    }
    wstring token(text.substr(a,b-a));
    for(auto error:spellingErrors(token)){
        Range shown{a+error.a,a+error.b};
        if(index<shown.a || index>shown.b || shown.empty())continue;
        auto raw=visual()?projection.map(shown):shown;
        auto word=token.substr(error.a,error.size());
        // Do not include hidden Markdown delimiters in a replacement.
        if(raw.size()!=length(word) || doc().raw.compare(raw.a,raw.size(),word)!=0)continue;
        Correction result{raw,word,{},&doc(),selected};
        result.suggest();
        return result;
    }
    return {};
}
}
