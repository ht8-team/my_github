#include "inline_diff.hpp"
#include <string>

using namespace mygh::inline_diff;
int main() {
    Matcher matcher;
    auto check=[&](std::wstring_view a,std::wstring_view b,std::vector<Range> old,std::vector<Range> now) {
        matcher.compare(a,b);
        return matcher.removed==old && matcher.added==now;
    };
    if(!check(L"f(10, value, 20)",L"f(31, value, 45)",{{2,4},{13,15}},{{2,4},{13,15}}))return 1;
    if(!check(L"left + right",L"early + done",{{0,4},{7,12}},{{0,5},{8,12}}))return 2;
    if(!check(L"abc",L"xyz",{},{}) || !check(L"equal",L"equal",{},{}))return 3;
    if(!check(L"ab",L"aXYZb",{},{{1,4}}) || !check(L"qrrr",L"q",{{1,4}},{}))return 4;
    if(!check(L"1, 2, 3",L"4, 5, 6",{{0,1},{3,4},{6,7}},{{0,1},{3,4},{6,7}}))return 5;
    // Exercise UTF-16 boundaries on all platforms, including 32-bit wchar_t.
    std::wstring a={0xd83d,0xde00,L'X',L'Y',0xd83d,0xde01};
    std::wstring b={0xd83d,0xde04,L'X',L'Y',0xd83d,0xde02};
    if(!check(a,b,{{0,2},{4,6}},{{0,2},{4,6}}))return 6;
    matcher=Matcher(0);
    if(!check(L"A1 same 2Z",L"A3 same 4Z",{{1,9}},{{1,9}}))return 7;
    matcher=Matcher();
    if(!check(L"a"+std::wstring(4096,L'B'),L"a"+std::wstring(4096,L'C'),{{1,4097}},{{1,4097}}))return 8;
    return 0;
}
