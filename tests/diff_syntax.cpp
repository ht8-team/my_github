#include "diff_syntax.hpp"
#include <iostream>

using namespace mygh::diff_syntax;
int main() {
    auto failure=[](int line){std::cerr<<"Syntax check failed at "<<line<<std::endl;return 1;};
    if(language("cmd/tool.GO")!=Language::Go || language("src/main.rs")!=Language::Rust ||
       language("data.rs/README")!=Language::Plain || language("settings.json")!=Language::Json)return failure(__LINE__);
    State state;
    std::vector<Span> parts;
    auto check=[&](Language lang,std::wstring_view code,std::initializer_list<Tone> expected) {
        scan(lang,code,state,parts);
        if(parts.size()!=expected.size())return false;
        int end=0;
        auto tone=expected.begin();
        for(const auto& token:parts) {
            if(token.start<end || token.end<=token.start || size_t(token.end)>code.size() || token.tone!=*tone++)return false;
            end=token.end;
        }
        return true;
    };
    using enum Tone;
    using enum Language;
    if(!check(Go,L"func open() { return nil } // go",{Keyword,Call,Keyword,Literal,Comment}) ||
       !check(Rust,L"pub fn test(v: &'static str) { println!(\"{}\", v); }",{Keyword,Keyword,Call,Call,Quoted}))
        return failure(__LINE__);
    struct Example {Language lang;const wchar_t* begin;const wchar_t* middle;const wchar_t* end;};
    const Example examples[]={
        {Python,L"doc = '''",L"print(42) # 文本",L"'''"},
        {Kotlin,L"valText = \"\"\"",L"/* \\",L"\"\"\""},
        {Java,L"String s = \"\"\"",L"\\\"\"\" //",L"\"\"\""},
        {Script,L"str = `",L"\\` /*",L"`"},
        {Go,L"body := `",L"// raw \\",L"`"},
        {Rust,L"r##\"",L"\"# /* data */",L"\"##"},
        {Cpp,L"u8R\"block(",L")other\" /* text",L")block\""}
    };
    for(auto example:examples) {
        if(!check(example.lang,example.begin,{Quoted}) || state.close.empty() ||
           !check(example.lang,L"",{}) || !check(example.lang,example.middle,{Quoted}) || state.close.empty() ||
           !check(example.lang,std::wstring(example.end)+L" + call(42)",{Quoted,Call,Literal}) || state!=State{})
            return failure(__LINE__);
    }
    for(auto lang:{Rust,Kotlin}) {
        if(!check(lang,L"/* /* begin",{Comment}) || state.comments!=2 ||
           !check(lang,L"*/ call()",{Comment}) || state.comments!=1 ||
           !check(lang,L"*/ call()",{Comment,Call}) || state!=State{})return failure(__LINE__);
    }
    if(!check(Cpp,L"/* /* */ return 0xff;",{Comment,Keyword,Literal}) || parts.back().end-parts.back().start!=4 ||
       !check(Cpp,L"1'024 + 0b11",{Literal,Literal}) ||
       !check(Rust,L"0..10",{Literal,Literal}) || parts.front().end!=1 ||
       !check(Json,L"{\"key\":\"/*\",\"n\":false}",{Quoted,Literal}) ||
       !check(Python,L"'''quoted''' # rest",{Quoted,Comment}) || !check(Go,L"`str` + `more`",{Quoted,Quoted}))
        return failure(__LINE__);
    std::wstring crowded;
    for(int i=0;i<129;++i)crowded+=L"f() ";
    if(!check(Cpp,crowded,{}) || !check(Cpp,L"/*",{Comment}) ||
       !check(Cpp,std::wstring(4097,L'a'),{}) || state!=State{} || !check(Cpp,L"return 2;",{Keyword,Literal}) ||
       !check(Plain,L"go() // comment",{}))return failure(__LINE__);
}
