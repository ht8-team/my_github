// Styling only. All offsets refer to the expanded UTF-16 display line.
// The patch bytes and Git selection keys never pass through this scanner.
namespace syntax {
enum class Language { Plain, Cpp, Java, Kotlin, Script, Python, Json };
enum class Tone { Keyword, Literal, Quoted, Call, Comment };
struct Span {int start,end;Tone tone;};
Language language(std::string_view path) {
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
    if(ext==".json")return Language::Json;
    return Language::Plain;
}
COLORREF color(Tone tone) {
    switch(tone) {
        case Tone::Keyword:return dark?RGB(255,151,146):RGB(176,29,55);
        case Tone::Literal:return dark?RGB(138,200,255):RGB(0,83,177);
        case Tone::Quoted:return dark?RGB(255,188,128):RGB(3,47,98);
        case Tone::Call:return dark?RGB(212,179,255):RGB(105,55,181);
        default:return dark?RGB(177,190,203):RGB(82,96,111);
    }
}
bool keyword(std::wstring_view word,Language lang) {
    using Words=std::set<std::wstring_view>;
    static const Words python={L"and",L"as",L"assert",L"async",L"await",L"break",L"class",L"continue",L"def",
        L"del",L"elif",L"else",L"except",L"finally",L"for",L"from",L"global",L"if",L"import",L"in",L"is",
        L"lambda",L"nonlocal",L"not",L"or",L"pass",L"raise",L"return",L"try",L"while",L"with",L"yield"};
    if(lang==Language::Python)return python.contains(word);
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
// Old and new sides maintain separate block-comment state within a hunk.
// Avoid guessing context across omitted ranges or allocating spans for minified files.
void scan(Language lang,std::wstring_view s,bool& block,std::vector<Span>& out) {
    out.clear();
    if(lang==Language::Plain || s.size()>4096){block=false;return;}
    bool py=lang==Language::Python,json=lang==Language::Json;
    int n=int(s.size());
    auto digit=[](wchar_t c){return c>=L'0' && c<=L'9';};
    auto name=[](wchar_t c){return (c>=L'a' && c<=L'z') || (c>=L'A' && c<=L'Z') || c==L'_' || c==L'$' || c>=128;};
    for(int i=0;i<n;) {
        if(out.size()>=128){out.clear();block=false;return;}
        int start=i;
        wchar_t c=s[i],next=i+1<n?s[i+1]:0;
        if(block || (!py && !json && c==L'/' && next==L'*')) {
            auto end=s.find(L"*/",i+(block?0:2));
            block=end==s.npos;
            i=block?n:int(end)+2;
            out.push_back({start,i,Tone::Comment});
        } else if((py && c==L'#') || (!py && !json && c==L'/' && next==L'/')) {
            out.push_back({start,n,Tone::Comment});break;
        } else if(c==L'"' || (!json && c==L'\'') || (lang==Language::Script && c==L'`')) {
            ++i;
            while(i<n) {
                wchar_t ch=s[i++];
                if(ch==L'\\' && i<n)++i;
                else if(ch==c)break;
            }
            auto after=s.find_first_not_of(L" ",i);
            if(!json || after==s.npos || s[after]!=L':')out.push_back({start,i,Tone::Quoted});
        } else if(name(c)) {
            while(i<n && (name(s[i]) || digit(s[i])))++i;
            auto word=s.substr(start,i-start);
            if(py?(word==L"True" || word==L"False" || word==L"None"):
                  (word==L"true" || word==L"false" || word==L"null" ||
                   (lang==Language::Cpp && word==L"nullptr") || (lang==Language::Script && word==L"undefined")))
                out.push_back({start,i,Tone::Literal});
            else if(!json && keyword(word,lang))out.push_back({start,i,Tone::Keyword});
            else if(!json && i<n && s[i]==L'(')out.push_back({start,i,Tone::Call});
        } else if(digit(c)) {
            while(i<n && (digit(s[i]) || s[i]==L'.' || s[i]==L'_'))++i;
            out.push_back({start,i,Tone::Literal});
        } else ++i;
    }
}
}
