#pragma once
#include <algorithm>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace mygh::spelling {
struct Word {
    size_t start;
    std::wstring value;
    size_t end() const {return start+value.size();}
    bool matches(std::wstring_view draft) const {
        return !value.empty() && start<=draft.size() && draft.substr(start,value.size())==value;
    }
};
inline bool letter(wchar_t c) {return (c>=L'a' && c<=L'z') || (c>=L'A' && c<=L'Z');}
using Dictionary=std::set<std::string>;
inline constexpr size_t maxWords=512;
// The Windows checker receives only English tokens. Keep dictionary keys
// locale independent, and never learn a substring of a pasted path or URL.
inline std::string wordKey(std::wstring_view word) {
    if(word.size()<3 || word.size()>48 || !letter(word.front()) || !letter(word.back()))return {};
    std::string key;
    for(auto c:word) {
        if(!letter(c) && c!=L'\'')return {};
        key+=char(c>=L'A' && c<=L'Z'?c+32:c);
    }
    return key;
}
inline bool validKey(const std::string& key) {
    return !key.empty() && key.size()<=48 && wordKey(std::wstring(key.begin(),key.end()))==key;
}
inline bool suggestion(std::wstring_view s) {
    return !s.empty() && s.size()<=64 && letter(s.front()) && letter(s.back()) &&
        std::all_of(s.begin(),s.end(),[](wchar_t c){return letter(c) || c==L'\'' || c==L'-' || c==L' ';});
}
// Keep indices in the input's native code units (UTF-16 in a Win32 Edit).
// Treat a code-like token as a whole, so "file.cpp" never submits "cpp".
inline std::vector<Word> words(std::wstring_view draft,const Dictionary& known={}) {
    std::vector<Word> result;
    constexpr std::wstring_view boundaries=L" \r\n\t,;!?()[]{}<>\"*|=";
    constexpr wchar_t tick=96;
    auto token=[](wchar_t c){return c>32 && c<127;};
    size_t fence=0;
    for(size_t i=0;i<draft.size() && result.size()<256;) {
        if(draft[i]==tick) {
            size_t run=1;
            while(i+run<draft.size() && draft[i+run]==tick)++run;
            if(!fence)fence=run;
            else if(fence==run)fence=0;
            i+=run;continue;
        }
        if(fence){if(draft[i]==L'\n' && fence<3)fence=0;++i;continue;}
        if(draft[i]==L'(' && i && draft[i-1]==L']') {
            auto end=draft.find_first_of(L")\r\n",i);
            if(end==draft.npos)break;
            i=end+1;continue;
        }
        if(!token(draft[i]) || boundaries.find(draft[i])!=draft.npos){++i;continue;}
        auto start=i;
        if(draft.substr(i).starts_with(L"https://") || draft.substr(i).starts_with(L"http://") ||
           draft.substr(i).starts_with(L"www.")) {
            while(i<draft.size() && token(draft[i]) && draft[i]!=tick)++i;
            continue;
        }
        while(i<draft.size() && token(draft[i]) && draft[i]!=tick && boundaries.find(draft[i])==draft.npos)++i;
        auto word=draft.substr(start,i-start);
        if(word.ends_with(L'.') || word.ends_with(L':'))word.remove_suffix(1);
        if(word.size()<3 || word.size()>48 || !letter(word.front()) || !letter(word.back()))continue;
        if(std::all_of(word.begin()+1,word.end(),[](wchar_t c){return (c>=L'a' && c<=L'z') || c==L'\'';}) &&
           (known.empty() || !known.contains(wordKey(word))))
            result.push_back({start,std::wstring(word)});
    }
    return result;
}
}
