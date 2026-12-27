// Reuse the actual controls and rendering code without reading a user's vault.
#include "../windows/main.cpp"
#include <iostream>

INT_PTR CALLBACK fixtureProc(HWND,UINT,WPARAM,LPARAM){return FALSE;}

int main() {
    app=GetModuleHandleW(nullptr);
    InitCommonControls();
    if(!LoadLibraryW(L"Msftedit.dll"))return 1;
    auto h=CreateDialogW(app,MAKEINTRESOURCEW(MAIN),nullptr,fixtureProc);
    if(!h)return 2;
    accounts={Json{{"id","101"},{"login","alice"}},Json{{"id","102"},{"login","bob"}}};
    places["101"]={{"id","101"},{"pins",Json::array({"org/sample"})},{"recent",Json::array()}};
    if(!pinned(accounts[0],"ORG/sample") || pinned(accounts[1],"org/sample") ||
       dashboard(accounts[0]).at("rows").size()!=5 || dashboard(accounts[1]).at("rows").size()!=4)return 3;
    selected=0;
    history={Json{{"op","repo"},{"repo","org/sample"},{"ref","main"}}};
    arrange(h);
    auto before=divider.left;
    splitPercent=60;arrange(h);
    if(divider.left<=before || overviewIndex()!=0)return 4;
    std::string md="# Hello\r\n\r\n👋 sample\nsample";
    reader.open(h,{{"text",md},{"runs",mygh::markdown(md)}});
    arrange(h);
    if(reader.source || text(h,DETAIL).find(L"Hello")==std::wstring::npos || overviewIndex()!=-1)return 5;
    reader.display(h,true);
    arrange(h);
    if(reader.starts.size()!=4 || reader.starts.at(3)!=19)return 6;
    set(h,FIND_TERM,L"sample");
    reader.locate(h,false);reader.locate(h,false);
    CHARRANGE range{};
    send(h,DETAIL,EM_EXGETSEL,0,(LPARAM)&range);
    if(range.cpMin!=19 || range.cpMax!=25)return 7;
    set(h,FIND_TERM,L"3");
    reader.locate(h,true);
    send(h,DETAIL,EM_EXGETSEL,0,(LPARAM)&range);
    if(range.cpMin!=9 || range.cpMax!=18)return 8;
    reader.open(h,{{"text","{\\rtf1 literal}"}});
    if(text(h,DETAIL)!=L"{\\rtf1 literal}")return 9;
    DestroyWindow(h);
    std::cout<<"Reader, UTF-16 offsets, split layout and local dashboard passed\n";
}
