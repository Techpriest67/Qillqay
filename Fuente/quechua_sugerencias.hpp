#pragma once
// On-demand spelling suggestions for the local Quechua acceptors.
namespace quechua {
struct Lexicon::Search {
    static constexpr int maxInput=48,budget=20,band=3;
    const Lexicon& dict;
    wstring key,path;
    vector<std::pair<int,wstring>> best;
    // One row per prefix of the candidate, reused by sibling arcs. Every
    // insertion/deletion costs at least 6, so only 3 diagonals per side fit.
    int cost[maxInput+band+1][maxInput+1];
    int remaining=55000;

    explicit Search(const Lexicon& lex,wstring_view input):dict(lex),key(input){
        for(auto& c:key)c=apostrophe(c)?L'\'':wchar_t(towlower(c));
        for(auto& row:cost)std::fill(std::begin(row),std::end(row),budget+1);
        cost[0][0]=0;
        for(int j=1;j<=int(key.size());++j)cost[0][j]=cost[0][j-1]+deletion(j-1);
        path.reserve(key.size()+band);
    }
    int limit()const{return best.size()<suggestionLimit?budget:best.back().first;}
    void offer(int score,const wstring& s){
        if(score>limit() || s==key || s.empty() || !dict.correct(s))return;
        for(auto it=best.begin();it!=best.end();++it)if(it->second==s){
            if(it->first<=score)return;
            best.erase(it);break;
        }
        best.emplace_back(score,s);
        std::sort(best.begin(),best.end());
        if(best.size()>suggestionLimit)best.pop_back();
    }
    // A progressive verb can carry several suffixes. Compose the changes
    // before checking the lexicon: an intermediate form may not be a word.
    void progressive(){
        auto pos=key.rfind(L"sha");
        if(pos==wstring::npos || !pos)return;
        auto tail=wstring_view(key).substr(pos+3);
        wstring stem=key.substr(0,pos)+L"chka";
        if(tail.substr(0,3)==L"ran" || tail.substr(0,4)==L"rqan"){
            // Prefer the full past marker -rqa- before the person ending.
            // The shorter form remains available through the plain sha rule.
            stem+=L"rqa";
            tail.remove_prefix(tail[1]==L'q'?3:2);
        }
        if(tail.empty() || tail.front()!=L'n')return;
        wstring ending(tail);
        if(tail.substr(0,4)==L"nqui")ending.replace(0,4,L"nki");
        if(ending==L"nkin" || ending==L"nin" || ending==L"nkun"){
            // The evidential after the vowel of -nki, -ni or -nku is -m.
            ending.pop_back();
            offer(5,stem+ending+L"m");
            offer(7,stem+ending);
            return;
        }
        offer(4,stem+ending);
    }
    void spellingPatterns(){
        // Only propose a complete, accepted word. Never rewrite the input.
        auto tryChange=[&](wstring_view from,wstring_view to){
            auto i=key.find(from);
            if(i==wstring::npos)return;
            auto s=key;
            do{
                s.replace(i,from.size(),to);
                i=s.find(from,i+to.size());
            }while(i!=wstring::npos);
            offer(6,s);
        };
        tryChange(L"hua",L"wa");tryChange(L"hui",L"wi");
        tryChange(L"nqui",L"nki");tryChange(L"cuna",L"kuna");
        tryChange(L"cc",L"q");tryChange(L"que",L"ki");tryChange(L"qui",L"ki");
        if(!dict.collao){
            tryChange(L"sha",L"chka");
            progressive();
        }
    }
    int deletion(int i)const{return i>0 && key[i]==key[i-1]?6:10;}
    static int substitution(wchar_t a,wchar_t b){
        if(a==b)return 0;
        if((a=='o'&&b=='u') || (a=='e'&&b=='i') ||
           (a=='n'&&b==L'ñ') || (a==L'ñ'&&b=='n'))return 5;
        return 10;
    }
    // Banded edit distance including a single adjacent swap as one operation.
    bool extend(wchar_t c){
        int i=int(path.size())+1,n=int(key.size());
        if(i>n+band)return false;
        int add=(c=='\'' || (!path.empty() && ((c=='l'&&path.back()=='l') ||
                 (c=='q'&&path.back()=='r'))))?7:10;
        auto row=cost[i],prev=cost[i-1];
        row[0]=prev[0]+add;
        int low=row[0];
        for(int j=std::max(1,i-band);j<=std::min(n,i+band);++j){
            int v=std::min({prev[j-1]+substitution(key[j-1],c),
                            row[j-1]+deletion(j-1),prev[j]+add});
            if(i>=2 && j>=2 && key[j-2]==c && key[j-1]==path.back())
                v=std::min(v,cost[i-2][j-2]+7);
            row[j]=v;
            low=std::min(low,v);
        }
        if(low>limit())return false;
        path+=c;
        return true;
    }
    // The optional second pass follows equal-length paths only. It shares
    // the original arc budget and runs only if the first pass found nothing.
    template<bool aligned=false>
    void visit(int state,bool vowelOnly=false,int changes=0){
        if(path.size()>=key.size()+(aligned?0:band))return;
        for(unsigned i=dict.states[state].start;i<dict.states[state+1].start;++i){
            if(remaining<=0)return;
            const auto& arc=dict.arcs[i];
            auto c=arc.letter;
            if(vowelOnly && !vowel(c))continue;
            if(!((c>='a'&&c<='z') || c==L'ñ' || (c=='\'' && !dict.chanka)))continue;
            --remaining;
            int nextChanges=changes;
            if constexpr(aligned){
                if(c!=key[path.size()])++nextChanges;
                if(nextChanges>3)continue;
                path+=c;
                if(path.size()==key.size() && dict.states[arc.target].final)offer(budget,path);
            }else{
                if(!extend(c))continue;
                if(dict.states[arc.target].final)offer(cost[path.size()][key.size()],path);
            }
            visit<aligned>(arc.target,false,nextChanges);
            // In Chanka an aspirated or ejective stop in the underlying
            // network can be spelled as a plain stop before a vowel.
            if(dict.chanka && stop(c,path.size()>1?path[path.size()-2]:0)){
                for(auto marker:{L'h',L'\''}){
                    int next=dict.step(arc.target,marker);
                    if(next>=0)visit<aligned>(next,true,nextChanges);
                }
            }
            path.pop_back();
        }
    }
    void searchGlossary(){
        for(wstring_view entry:glossary){
            for(auto c:entry)if(!extend(c))break;
            if(path.size()==entry.size())offer(cost[path.size()][key.size()],path);
            path.clear();
        }
    }
};

inline vector<wstring> Lexicon::suggestions(wstring_view word)const{
    if(!ready() || word.empty() || word.size()>Search::maxInput || correct(word))return {};
    Search search(*this,word);
    search.spellingPatterns();
    if(chanka)search.searchGlossary();
    search.visit(0);
    // Require at least two thirds of the letters to match. Avoid distant
    // guesses on mixed-language text, foreign names and punctuation.
    if(search.best.empty() && word.size()>=9 &&
       search.key.find_first_not_of(L"achiklmnpqrstuwyñ'")==wstring::npos){
        search.visit<true>(0);
    }
    bool capitals=std::none_of(word.begin(),word.end(),[](wchar_t c){return iswlower(c);});
    auto mark=std::find_if(word.begin(),word.end(),apostrophe);
    vector<wstring> result;
    for(auto& entry:search.best){
        auto& s=entry.second;
        if(capitals)for(auto& c:s)c=wchar_t(towupper(c));
        else if(iswupper(word.front()))s.front()=wchar_t(towupper(s.front()));
        if(mark!=word.end())std::replace(s.begin(),s.end(),L'\'',*mark);
        result.push_back(std::move(s));
    }
    return result;
}
}
