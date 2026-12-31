#pragma once
#include <algorithm>
#include <string>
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
// Read-only navigation is independent of whether the patch can be staged.
// Each range is half-open in original patch order, before column alignment.
struct EditSpan {
    int first,insertions,end;
    int deleted() const {return insertions-first;}
    int added() const {return end-insertions;}
};
struct EditIndex {
    std::vector<EditSpan> edits;
    // direction 0 resolves the current edit, +/-1 skips the entire edit.
    int find(int line,int direction=0) const {
        if(edits.empty())return -1;
        auto it=std::upper_bound(edits.begin(),edits.end(),line,
            [](int pos,const EditSpan& edit){return pos<edit.end;});
        bool inside=it!=edits.end() && it->first<=line;
        int i=int(it-edits.begin());
        if(!direction)return inside?i:-1;
        if(direction<0)return i?i-1:int(edits.size())-1;
        if(inside)++i;
        return i==int(edits.size())?0:i;
    }
};
// A drag spans original patch indices, even when two edits share a visual
// row. Prefix deltas let a repaint project any group's count in constant
// time without changing the selected keys until the button is released.
struct LineDrag {
    int first=-1,last=-1;
    bool adding=false;
    std::vector<int> delta;
    bool active() const {return first>=0;}
    bool contains(int index) const {
        return active() && index>=std::min(first,last) && index<=std::max(first,last);
    }
    template<class Lines>
    void begin(const Lines& lines,int start) {
        first=last=start;
        adding=!lines[start].included;
        delta.resize(lines.size()+1);
        delta[0]=0;
        for(size_t i=0;i<lines.size();++i) {
            const auto& line=lines[i];
            delta[i+1]=delta[i]+(line.key?int(adding)-int(line.included):0);
        }
    }
    int projected(int count,int from,int to) const {
        if(!active())return count;
        int a=std::max(from,std::min(first,last)),b=std::min(to,std::max(first,last));
        return a>b?count:count+delta[b+1]-delta[a];
    }
};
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
// The Unicode Bidi_Control property includes direction marks as well as
// embeddings, overrides and isolates. Ordinary RTL letters remain untouched.
inline constexpr std::wstring_view directionName(wchar_t c) {
    switch(c) {
        case 0x061c:return L"ALM";
        case 0x200e:return L"LRM";
        case 0x200f:return L"RLM";
        case 0x202a:return L"LRE";
        case 0x202b:return L"RLE";
        case 0x202c:return L"PDF";
        case 0x202d:return L"LRO";
        case 0x202e:return L"RLO";
        case 0x2066:return L"LRI";
        case 0x2067:return L"RLI";
        case 0x2068:return L"FSI";
        case 0x2069:return L"PDI";
        default:return {};
    }
}
inline bool hasBidiControl(std::wstring_view text) {
    for(auto c:text)if(!directionName(c).empty())return true;
    return false;
}

// Build only for affected lines. Keep source offsets for search, syntax,
// changed ranges and copy. A displayed marker has just two caret stops.
struct DirectionText {
    // A separately painted symbol reserves two monospaced spaces. Interior
    // UTF-16 offsets map to the leading edge so the glyph stays indivisible.
    struct Cell {int start,end;};
    std::wstring visible;
    std::vector<int> columns,markers;
    explicit DirectionText(std::wstring_view source,const std::vector<Cell>& cells={}) {
        columns.reserve(source.size()+1);
        visible.reserve(source.size());
        columns.push_back(0);
        auto cell=cells.begin();
        for(int i=0;i<int(source.size());++i) {
            if(cell!=cells.end() && cell->start==i && cell->end>i && cell->end<=int(source.size())) {
                columns.insert(columns.end(),cell->end-i-1,int(visible.size()));
                visible+=L"  ";
                columns.push_back(int(visible.size()));
                i=cell->end-1;
                ++cell;
                continue;
            }
            auto c=source[i];
            auto name=directionName(c);
            if(name.empty())visible+=c;
            else {
                markers.push_back(int(columns.size())-1);
                visible+=L'[';visible+=name;visible+=L']';
            }
            columns.push_back(int(visible.size()));
        }
    }
    int rangeEnd(int end) const {
        if(end>0 && end<int(columns.size()) && columns[end]==columns[end-1])
            return int(std::upper_bound(columns.begin()+end,columns.end(),columns[end])-columns.begin());
        return end;
    }
    int original(int display) const {
        auto next=std::lower_bound(columns.begin(),columns.end(),display);
        if(next==columns.end())return int(columns.size())-1;
        if(next!=columns.begin() && *next-display>display-*(next-1))
            next=std::lower_bound(columns.begin(),next,*(next-1));
        return int(next-columns.begin());
    }
};
}
