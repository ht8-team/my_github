#include "patch_text.hpp"
using namespace mygh::patch_text;
int main() {
    std::wstring_view patch=L"@@ -1 +1 @@\n-before\n\\ No newline at end of file\n+after\n\\ No newline at end of file\n";
    auto header=take(patch,false);
    auto old=take(patch,true),updated=take(patch,true);
    if(!patch.empty() || header.ending!=Ending::Unknown || old.text!=L"-before" || updated.text!=L"+after" ||
       old.ending!=Ending::Missing || updated.ending!=Ending::Missing || changed(old.ending,updated.ending))return 1;
    patch=L"-same\r\n+same\n \r\n+\\ No newline at end of file\n last\n\\ No newline at end of file\n";
    old=take(patch,true);updated=take(patch,true);
    if(old.text!=L"-same" || updated.text!=L"+same" || old.ending!=Ending::CRLF || updated.ending!=Ending::LF ||
       !changed(old.ending,updated.ending))return 2;
    if(take(patch,true).text!=L" " || take(patch,true).text!=L"+\\ No newline at end of file" ||
       take(patch,true).ending!=Ending::Missing || !patch.empty())return 3;
    patch=L"+a\rb\r\n\\ No newline at end of file\n+truncated";
    auto literal=take(patch,true);
    if(literal.text!=L"+a\rb\r" || literal.ending!=Ending::Missing ||
       changed(literal.ending,take(patch,true).ending) || !patch.empty())return 4;
    patch=L"--- a.txt\n\\ No newline at end of file\n";
    if(take(patch,false).ending!=Ending::Unknown || patch.empty())return 5;
    if(hasBidiControl(L"中文 العربية עברית") || !hasBidiControl(L"test\u202Eabc") ||
       !hasBidiControl(L"\u2066a\u2069") || hasBidiControl(L"\u2029\u202f\u2065\u206a"))return 6;
    patch=L"+edge\n… 差异预览已截断";
    if(take(patch,true).ending!=Ending::Unknown)return 7;
    std::vector<ChangeGroup> groups;
    const int keys[]={0,-12,-13,12,13,14,0,16,0,0,-17,0,-18,19};
    const int expected[]={-1,0,0,0,0,0,-1,1,-1,-1,2,-1,3,3};
    for(int i=0;i<14;++i)if(appendChange(groups,i,keys[i])!=expected[i])return 8;
    if(groups.size()!=4 || groups[0].first!=1 || groups[0].last!=5 ||
       groups[1].size()!=1 || groups[2].size()!=1 || groups[3].size()!=2)return 9;
    groups[0].selected=4;
    if(groups[0].full())return 10;
    ++groups[0].selected;
    if(!groups[0].full())return 11;
    return 0;
}
