#pragma once
#include <string_view>
#include <vector>

namespace mygh::patch_text {
// The sign of a Git line key identifies the side, not a boundary. Unchanged
// context, gap markers and hunk headers all have key zero and separate edits.
struct ChangeGroup {
    int first,last;
    int selected=0;
    int size() const {return last-first+1;}
    bool full() const {return selected==size();}
};
inline int appendChange(std::vector<ChangeGroup>& groups,int index,int key) {
    if(!key)return -1;
    if(groups.empty() || groups.back().last+1!=index)groups.push_back({index,index});
    else groups.back().last=index;
    return int(groups.size())-1;
}
enum class Ending { Unknown, LF, CRLF, Missing };
struct Record {
    std::wstring_view text;
    Ending ending;
};

// libgit2's xdiff emitter appends an artificial LF and an unprefixed note
// after a source line without LF. Look ahead before stripping a possible CR:
// a literal final CR in an unterminated file is part of the data.
inline Record take(std::wstring_view& patch,bool inHunk) {
    constexpr std::wstring_view note=L"\\ No newline at end of file\n";
    auto end=patch.find(L'\n');
    auto text=patch.substr(0,end);
    if(end==patch.npos) {
        patch={};
        return {text,Ending::Unknown};
    }
    patch.remove_prefix(end+1);
    bool code=inHunk && !text.empty() && (text[0]==L'+' || text[0]==L'-' || text[0]==L' ');
    // The preview limit can separate the last code line from its annotation.
    if(code && patch==L"… 差异预览已截断")return {text,Ending::Unknown};
    if(code && patch.starts_with(note)) {
        patch.remove_prefix(note.size());
        return {text,Ending::Missing};
    }
    bool crlf=text.ends_with(L'\r');
    if(crlf)text.remove_suffix(1);
    return {text,!code?Ending::Unknown:crlf?Ending::CRLF:Ending::LF};
}
inline bool changed(Ending before,Ending after) {
    return before!=Ending::Unknown && after!=Ending::Unknown && before!=after;
}
inline bool hasBidiControl(std::wstring_view text) {
    for(auto c:text)
        if((c>=0x202a && c<=0x202e) || (c>=0x2066 && c<=0x2069))return true;
    return false;
}
}
