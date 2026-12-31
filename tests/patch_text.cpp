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
    std::wstring_view controls=L"\u061c\u200e\u200f\u202a\u202b\u202c\u202d\u202e\u2066\u2067\u2068\u2069";
    DirectionText all(controls);
    if(all.visible!=L"[ALM][LRM][RLM][LRE][RLE][PDF][LRO][RLO][LRI][RLI][FSI][PDI]" ||
       all.markers.size()!=12 || hasBidiControl(all.visible))return 12;
    DirectionText text(L"\u2066ABC\u2069\t文😀\u200f");
    if(text.visible!=L"[LRI]ABC[PDI]\t文😀[RLM]" || text.columns.at(4)!=8 ||
       text.original(2)!=0 || text.original(3)!=1 || text.original(10)!=4 ||
       text.original(11)!=5 || text.original(200)!=int(text.columns.size())-1)return 13;
    for(int i=0;i<int(text.columns.size());++i)if(text.original(text.columns[i])!=i)return 14;
    DirectionText ordinary(L"שלום العربية [RLO] \u200d");
    if(!ordinary.markers.empty() || ordinary.visible!=L"שלום العربية [RLO] \u200d")return 15;
    std::wstring joined=L"👩🏽‍💻";
    int end=int(joined.size());
    DirectionText projected(joined+L"\u2066x\u2069"+joined,{{0,end},{end+3,2*end+3}});
    if(projected.visible!=L"  [LRI]x[PDI]  " || projected.markers!=std::vector<int>{end,end+2} ||
       projected.original(0)!=0 || projected.original(2)!=end || projected.original(7)!=end+1 ||
       projected.original(13)!=end+3 || projected.original(15)!=2*end+3 ||
       projected.rangeEnd(end)!=end || projected.rangeEnd(end+1)!=end+1)return 22;
    for(int i=1;i<end;++i)
        if(projected.columns[i]!=0 || projected.rangeEnd(i)!=end ||
           projected.columns[end+3+i]!=13 || projected.rangeEnd(end+3+i)!=2*end+3)return 23;
    // Compare the preview with a direct selection for both directions,
    // mixed initial choices, every possible subrange and gaps between edits.
    struct Row { int key;bool included; };
    std::vector<Row> rows;
    for(int k:keys)rows.push_back({k,k!=0 && k%2==0});
    for(int a=0;a<int(rows.size());++a)if(rows[a].key) {
        LineDrag drag;
        drag.begin(rows,a);
        for(int b=0;b<int(rows.size());++b)if(rows[b].key) {
            drag.last=b;
            for(int start=0;start<int(rows.size());++start) {
                int original=0,expectedCount=0;
                for(int i=start;i<int(rows.size());++i) {
                    bool inside=(i>=a && i<=b) || (i>=b && i<=a);
                    if(drag.contains(i)!=inside)return 16;
                    if(rows[i].key) {
                        original+=rows[i].included;
                        expectedCount+=inside?!rows[a].included:rows[i].included;
                    }
                    if(drag.projected(original,start,i)!=expectedCount)return 17;
                }
            }
        }
    }
    if(LineDrag{}.projected(3,0,10)!=3 || LineDrag{}.contains(0))return 18;
    EditIndex nav;
    if(nav.find(1,1)!=-1 || nav.find(-1,-1)!=-1)return 19;
    nav.edits={{2,4,5},{7,7,9},{12,13,13}};
    if(nav.edits[0].deleted()!=2 || nav.edits[0].added()!=1 ||
       nav.edits[1].deleted()!=0 || nav.edits[2].added()!=0)return 20;
    for(int pos=-1;pos<=15;++pos) {
        int current=-1,forward=0,back=2;
        for(int i=0;i<3;++i) {
            const auto& edit=nav.edits[i];
            if(pos>=edit.first && pos<edit.end)current=i;
            if(edit.end<=pos)back=i;
        }
        for(int i=2;i>=0;--i)if(nav.edits[i].first>pos)forward=i;
        if(nav.find(pos)!=current || nav.find(pos,1)!=forward || nav.find(pos,-1)!=back)return 21;
    }
    return 0;
}
