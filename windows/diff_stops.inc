// One map for the active source line. Offsets stay in UTF-16, before the
// projection of bidi controls into labels. Rebuilding rows discards the map.
struct CodeStops {
    enum Kind : unsigned char {Continuation,Space,Identifier,Symbol};
    int line=-1;
    std::vector<Kind> kinds;
    void build(std::wstring_view text) {
        kinds.assign(text.size(),Continuation);
        std::vector<WORD> types;
        if(std::any_of(text.begin(),text.end(),[](wchar_t c){return c>=128;})) {
            types.resize(text.size());
            if(!GetStringTypeW(CT_CTYPE3,text.data(),int(text.size()),types.data()))types.clear();
        }
        // Common combining sequences encountered in code, comments and
        // labels. Directional controls always get their own caret stops.
        int regional=0;
        bool emoji=false,join=false,base=false;
        for(int i=0;i<int(text.size());) {
            int start=i;
            unsigned c=text[i++];
            if(IS_HIGH_SURROGATE(c) && i<int(text.size()) && IS_LOW_SURROGATE(text[i]))
                c=0x10000+((c-0xd800)<<10)+(text[i++]-0xdc00);
            bool flag=c>=0x1f1e6 && c<=0x1f1ff;
            bool picture=(c>=0x1f000 && c<=0x1faff) || (c>=0x2600 && c<=0x27bf);
            bool marker=!mygh::patch_text::directionName(text[start]).empty();
            bool modifier=(c>=0x300 && c<=0x36f) || (c>=0xfe00 && c<=0xfe0f) ||
                (c>=0xe0100 && c<=0xe01ef) || (c>=0x1f3fb && c<=0x1f3ff) || c==0x20e3 ||
                (c>=128 && c<0x10000 && !types.empty() && (types[start]&(C3_NONSPACING|C3_VOWELMARK)));
            bool connector=emoji && c==0x200d;
            bool attached=!marker && base && (modifier || connector || (join && picture) || (flag && regional%2));
            if(!attached) {
                bool space=std::iswspace(text[start]) || c==0x3000;
                bool identifier=c=='_' || (c<128?std::iswalnum(text[start])!=0:
                    !picture && !marker && c!=0x200d && (c>=0x10000 || (!types.empty() &&
                    (types[start]&(C3_ALPHA|C3_IDEOGRAPH))!=0) || std::iswalnum(text[start])));
                kinds[start]=space?Space:identifier?Identifier:Symbol;
            }
            regional=flag?regional+1:0;
            join=connector;
            if(!attached || (!modifier && !connector))emoji=picture;
            base=!marker && c>=32;
        }
    }
    int boundary(int offset,int direction) const {
        offset=std::clamp(offset,0,int(kinds.size()));
        while(offset>0 && offset<int(kinds.size()) && kinds[offset]==Continuation)offset+=direction;
        return offset;
    }
    // Move over a whole identifier or a single punctuation/emoji cluster.
    // Word selection also covers the whitespace between the caret and token.
    int word(int offset,int direction,bool skipSpace) const {
        int end=direction>0?int(kinds.size()):0;
        auto kind=[&] {return kinds[direction>0?offset:boundary(offset-1,-1)];};
        auto step=[&] {offset=boundary(offset+direction,direction);};
        if(skipSpace)while(offset!=end && kind()==Space)step();
        if(offset==end)return end;
        auto group=kind();
        do {step();}while(group!=Symbol && offset!=end && kind()==group);
        return offset;
    }
} stops;
const CodeStops& codeStops(int index) {
    if(stops.line!=index) {
        stops.build(lines[index].value);
        stops.line=index;
    }
    return stops;
}
