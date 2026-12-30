#pragma once
#include <set>
#include <string>
#include <string_view>
#include <vector>

// Styling only. All offsets refer to the supplied display line, never to
// the patch bytes or Git selection keys. Each side owns its lexical state.
namespace mygh::diff_syntax {
enum class Language { Plain, Cpp, Java, Kotlin, Script, Python, Json, Go, Rust };
enum class Tone { Keyword, Literal, Quoted, Call, Comment };
struct Span {int start,end;Tone tone;};
inline Language language(std::string_view path) {
    auto dot=path.rfind('.');
    if(dot==path.npos || path.size()-dot>6)return Language::Plain;
    std::string ext(path.substr(dot));
    for(char& c:ext)if(c>='A' && c<='Z')c+=32;
    if(ext==".cpp" || ext==".h" || ext==".hpp" || ext==".c" || ext==".cc" ||
        ext==".cxx" || ext==".hxx" || ext==".hh" || ext==".inl")return Language::Cpp;
    if(ext==".java")return Language::Java;
    if(ext==".kt" || ext==".kts")return Language::Kotlin;
    if(ext==".js" || ext==".ts" || ext==".jsx" || ext==".tsx" || ext==".mjs" || ext==".cjs")return Language::Script;
    if(ext==".py" || ext==".pyi")return Language::Python;
    if(ext==".go")return Language::Go;
    if(ext==".rs")return Language::Rust;
    if(ext==".json")return Language::Json;
    return Language::Plain;
}
inline bool keyword(std::wstring_view word,Language lang) {
    using Words=std::set<std::wstring_view>;
    static const Words python={L"and",L"as",L"assert",L"async",L"await",L"break",L"class",L"continue",L"def",
        L"del",L"elif",L"else",L"except",L"finally",L"for",L"from",L"global",L"if",L"import",L"in",L"is",
        L"lambda",L"nonlocal",L"not",L"or",L"pass",L"raise",L"return",L"try",L"while",L"with",L"yield"};
    if(lang==Language::Python)return python.contains(word);
    static const Words go={L"break",L"case",L"chan",L"const",L"continue",L"default",L"defer",L"else",L"fallthrough",
        L"for",L"func",L"go",L"goto",L"if",L"import",L"interface",L"map",L"package",L"range",L"return",L"select",
        L"struct",L"switch",L"type",L"var"};
    if(lang==Language::Go)return go.contains(word);
    static const Words rust={L"as",L"async",L"await",L"break",L"const",L"continue",L"crate",L"dyn",L"else",L"enum",
        L"extern",L"fn",L"for",L"if",L"impl",L"in",L"let",L"loop",L"match",L"mod",L"move",L"mut",L"pub",L"ref",
        L"return",L"self",L"Self",L"static",L"struct",L"super",L"trait",L"type",L"unsafe",L"use",L"where",L"while"};
    if(lang==Language::Rust)return rust.contains(word);
    static const Words common={L"break",L"case",L"catch",L"class",L"const",L"continue",L"default",L"do",
        L"else",L"enum",L"for",L"if",L"new",L"private",L"protected",L"public",L"return",L"static",
        L"switch",L"throw",L"try",L"void",L"while"};
    if(common.contains(word))return true;
    static const Words numeric={L"char",L"double",L"float",L"int",L"long",L"short"};
    if((lang==Language::Cpp || lang==Language::Java) && numeric.contains(word))return true;
    static const Words cpp={L"auto",L"bool",L"constexpr",L"consteval",L"constinit",L"decltype",L"delete",L"explicit",
        L"extern",L"friend",L"inline",L"namespace",L"noexcept",L"operator",L"override",L"signed",L"sizeof",L"struct",
        L"template",L"typedef",L"typename",L"union",L"unsigned",L"using",L"virtual",L"volatile"};
    if(lang==Language::Cpp)return cpp.contains(word);
    static const Words managed={L"abstract",L"extends",L"final",L"finally",L"implements",L"import",L"interface",L"package"};
    if(managed.contains(word))return true;
    static const Words java={L"boolean",L"byte",L"instanceof",L"native",L"synchronized",L"throws",L"var",L"volatile"};
    static const Words kotlin={L"as",L"data",L"fun",L"in",L"internal",L"is",L"object",L"open",L"override",L"suspend",L"val",L"var",L"when"};
    static const Words script={L"as",L"async",L"await",L"delete",L"export",L"from",L"function",L"in",L"instanceof",
        L"let",L"of",L"type",L"typeof",L"var",L"yield"};
    return lang==Language::Java?java.contains(word):lang==Language::Kotlin?kotlin.contains(word):script.contains(word);
}

struct State {
    unsigned comments=0;
    std::wstring close;
    bool escaped=false;
    bool operator==(const State&) const=default;
};

// Return the width of the opener. The closing delimiter is copied because
// callers can release the current line before supplying the next one.
inline int multiline(Language lang,std::wstring_view text,State& state) {
    if((lang==Language::Go || lang==Language::Script) && text.front()==L'`') {
        state.close=L"`";state.escaped=lang==Language::Script;return 1;
    }
    if((lang==Language::Java || lang==Language::Python || lang==Language::Kotlin) &&
       (text.starts_with(L"\"\"\"") || (lang==Language::Python && text.starts_with(L"'''")))) {
        state.close=text.substr(0,3);state.escaped=lang!=Language::Kotlin;return 3;
    }
    if(lang==Language::Cpp) {
        for(std::wstring_view prefix:{L"R\"",L"u8R\"",L"uR\"",L"UR\"",L"LR\""}) {
            if(!text.starts_with(prefix))continue;
            auto suffix=text.substr(prefix.size(),17);
            auto end=suffix.find_first_of(L"( )\\\t\r\n\v\f");
            if(end==suffix.npos || suffix[end]!=L'(')return 0;
            state.close=L")"+std::wstring(suffix.substr(0,end))+L"\"";
            state.escaped=false;return int(prefix.size()+end+1);
        }
    }
    if(lang==Language::Rust && (text.starts_with(L"r") || text.starts_with(L"br"))) {
        size_t prefix=text.front()==L'b'?2:1;
        auto end=text.find_first_not_of(L'#',prefix);
        if(end==text.npos || end-prefix>255 || text[end]!=L'"')return 0;
        state.close=L"\""+std::wstring(end-prefix,L'#');state.escaped=false;return int(end+1);
    }
    return 0;
}

inline void scan(Language lang,std::wstring_view s,State& state,std::vector<Span>& out) {
    out.clear();
    if(lang==Language::Plain || s.size()>4096){state={};return;}
    bool py=lang==Language::Python,json=lang==Language::Json;
    bool nested=lang==Language::Rust || lang==Language::Kotlin;
    int n=int(s.size());
    auto digit=[](wchar_t c){return c>=L'0' && c<=L'9';};
    auto name=[](wchar_t c){return (c>=L'a' && c<=L'z') || (c>=L'A' && c<=L'Z') || c==L'_' || c==L'$' || c>=128;};
    for(int i=0;i<n;) {
        if(out.size()>=128){out.clear();state={};return;}
        int start=i;
        wchar_t c=s[i],next=i+1<n?s[i+1]:0;
        if(state.comments || (state.close.empty() && !py && !json && c==L'/' && next==L'*')) {
            if(!state.comments){++state.comments;i+=2;}
            while(i<n && state.comments) {
                if(s[i]==L'*' && i+1<n && s[i+1]==L'/'){--state.comments;i+=2;}
                else if(nested && s[i]==L'/' && i+1<n && s[i+1]==L'*'){++state.comments;i+=2;}
                else ++i;
            }
            out.push_back({start,i,Tone::Comment});continue;
        }
        if(state.close.empty() && ((py && c==L'#') || (!py && !json && c==L'/' && next==L'/'))) {
            out.push_back({start,n,Tone::Comment});break;
        }
        if(state.close.empty() && (c==L'"' || c==L'\'' || c==L'`' || c==L'R' || c==L'u' || c==L'U' ||
                                  c==L'L' || c==L'b' || c==L'r'))
            i+=multiline(lang,s.substr(i),state);
        if(!state.close.empty()) {
            while(i<n) {
                if(state.escaped && s[i]==L'\\'){i+=i+1<n?2:1;continue;}
                if(s[i]==state.close.front() && s.substr(i).starts_with(state.close)) {
                    i+=int(state.close.size());state={};break;
                }
                ++i;
            }
            out.push_back({start,i,Tone::Quoted});
        } else if(lang==Language::Rust && c==L'\'' && name(next) && (i+2>=n || s[i+2]!=L'\'')) {
            // A lifetime such as 'a must not consume the rest of the line.
            ++i;
            while(i<n && (name(s[i]) || digit(s[i])))++i;
        } else if(c==L'"' || (!json && c==L'\'')) {
            ++i;
            while(i<n) {
                wchar_t ch=s[i++];
                if(ch==L'\\' && i<n)++i;
                else if(ch==c)break;
            }
            auto after=s.find_first_not_of(L" \t",i);
            if(!json || after==s.npos || s[after]!=L':')out.push_back({start,i,Tone::Quoted});
        } else if(name(c)) {
            while(i<n && (name(s[i]) || digit(s[i])))++i;
            auto word=s.substr(start,i-start);
            if(py?(word==L"True" || word==L"False" || word==L"None"):
                  (word==L"true" || word==L"false" || word==L"null" || (lang==Language::Go && word==L"nil") ||
                   (lang==Language::Cpp && word==L"nullptr") || (lang==Language::Script && word==L"undefined")))
                out.push_back({start,i,Tone::Literal});
            else if(!json && keyword(word,lang))out.push_back({start,i,Tone::Keyword});
            else if(!json && i<n && (s[i]==L'(' || (lang==Language::Rust && s[i]==L'!')))
                out.push_back({start,i,Tone::Call});
        } else if(digit(c)) {
            bool hex=c==L'0' && (next==L'x' || next==L'X');
            if(hex || (c==L'0' && (next==L'b' || next==L'B' || next==L'o' || next==L'O')))i+=2;
            while(i<n && (digit(s[i]) || s[i]==L'_' || (s[i]==L'.' && i+1<n && digit(s[i+1])) ||
                  (hex && ((s[i]>=L'a' && s[i]<=L'f') || (s[i]>=L'A' && s[i]<=L'F'))) ||
                  (lang==Language::Cpp && s[i]==L'\'' && i+1<n && digit(s[i+1]))))++i;
            out.push_back({start,i,Tone::Literal});
        } else ++i;
    }
}
}
