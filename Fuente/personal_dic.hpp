#pragma once
#include <set>

// User additions belong to Qillqay and to the chosen language. Never change
// the system dictionary or the downloaded language packs.
namespace spelling {
struct Personal {
    static constexpr int limit=1024*1024;
    wstring path;
    std::set<wstring> entries;
    static wstring key(View word){
        wstring result(word);
        for(auto& c:result)c=quechua::apostrophe(c)?L'\'':wchar_t(towlower(c));
        return result;
    }
    bool contains(View word)const{return !entries.empty() && entries.count(key(word))!=0;}
    bool load(const wstring& file,std::string* bytes=nullptr){
        path=file;entries.clear();
        if(path.empty())return false;
        std::string data;
        if(GetFileAttributesW(path.c_str())==INVALID_FILE_ATTRIBUTES)return GetLastError()==ERROR_FILE_NOT_FOUND;
        if(!files::read(path,data,limit))return false;
        files::Format fmt;wstring words;
        if(!files::decode(data,words,fmt))return false;
        for(int i=0;i<length(words);){
            int end=lineEnd(words,i);
            if(end>i && end-i<=96)entries.insert(key(View(words).substr(i,end-i)));
            i=end+1;
        }
        if(bytes)*bytes=std::move(data);
        return true;
    }
    bool add(const wstring& word){
        if(path.empty() || word.empty() || word.size()>96 || word.find_first_of(L"\r\n")!=wstring::npos)return false;
        std::string line;
        if(!files::encode(word+L"\n",line,{}))return false;
        CreateDirectoryW(files::dir(path).c_str(),nullptr);
        // Reload before appending and retry only a concurrent edit.
        for(int attempt=0;attempt<2;++attempt){
            std::string old;
            if(!load(path,&old))return false;
            if(contains(word))return true;
            bool exists=!old.empty() || GetFileAttributesW(path.c_str())!=INVALID_FILE_ATTRIBUTES;
            auto updated=old+(!old.empty() && old.back()!='\n'?"\r\n":"")+line;
            if(updated.size()>limit)return false;
            auto result=files::save(path,updated,exists?&old:nullptr);
            if(result==files::Ok){entries.insert(key(word));return true;}
            if(result!=files::Conflict)return false;
        }
        return false;
    }
};
inline Personal personal;
inline void loadPersonal(){
    wstring path;
    if(!folder().empty())for(auto& o:options)if(o.id==selected)
        path=folder()+L"personal-"+o.key+L".txt";
    personal.load(path);
}
}
