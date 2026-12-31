// Reuse the actual controls and rendering code without reading a user's vault.
#define MYGH_SCREEN_FIXTURE
#include "../windows/main.cpp"
#include "windows_screens.inc"
#include <iostream>

INT_PTR CALLBACK fixtureProc(HWND,UINT,WPARAM,LPARAM){return FALSE;}

int main(int argc,char** argv) {
    if(argc==2 && std::string(argv[1])=="--spelling") {
        winspelling::Input input={{LOCAL_SUMMARY,mygh::spelling::words(L"fix speling")}};
        auto response=std::async(std::launch::async,winspelling::inspect,std::move(input)).get();
        std::cout<<"Windows spelling provider: "<<(response.language.empty()?"unavailable":toUtf8(response.language))
                 <<", marks="<<response.marks.size()<<std::endl;
        for(auto& mark:response.marks)
            if(mark.field!=LOCAL_SUMMARY || !mark.word.matches(L"fix speling") || mark.choices.size()>5)return 1;
        return 0;
    }
    if(argc==2 && std::string(argv[1])=="--public-clone")return publicClone();
    if(argc==2) {
        std::string mode=argv[1];
        auto result=captureWindows(mode.ends_with("dark"),mode.starts_with("--pause-")?1:mode.starts_with("--stale-")?2:0);
        if(repositoryReader.task.valid())repositoryReader.task.wait();
        if(Picker::detailRead.valid())Picker::detailRead.wait();
        return result;
    }
    auto failure=[](int n) {
        std::cerr<<"Windows reader check "<<n<<" failed (Win32 error "<<GetLastError()<<")\n";
        return n;
    };
    app=GetModuleHandleW(nullptr);
    InitCommonControls();
    if(!LoadLibraryW(L"Msftedit.dll"))return failure(1);
    auto h=CreateDialogW(app,MAKEINTRESOURCEW(MAIN),nullptr,fixtureProc);
    if(!h)return failure(2);
    // Hold the real clipboard from another window. A short reader should
    // delay a copy, a persistent reader must not be bypassed or block forever.
    for(bool persistent:{false,true}) {
        std::promise<bool> locked;
        std::promise<void> unlock;
        auto release=unlock.get_future();
        auto holder=std::async(std::launch::async,[&] {
            auto owner=CreateWindowExW(0,L"STATIC",L"",0,0,0,0,0,HWND_MESSAGE,nullptr,app,nullptr);
            bool acquired=owner && Reader::acquireClipboard(owner);
            locked.set_value(acquired);
            if(acquired) {
                if(persistent)release.wait_for(std::chrono::seconds(2));else Sleep(18);
                CloseClipboard();
            }
            if(owner)DestroyWindow(owner);
        });
        bool acquired=locked.get_future().get();
        auto sequence=GetClipboardSequenceNumber();
        bool copied=acquired && Reader::copyUnicode(h,L"clipboard contention fixture");
        unlock.set_value();holder.get();
        if(!acquired || copied==persistent || (persistent && sequence!=GetClipboardSequenceNumber()))return failure(123);
    }
    std::cout<<"PASS native clipboard contention and bounded failure"<<std::endl;
    {
        fixtureSettings=std::filesystem::temp_directory_path()/(L"MyGitHub-password-"+std::to_wstring(GetCurrentProcessId()));
        if(!std::filesystem::create_directory(fixtureSettings))return failure(80);
        BackupKey first;
        auto prompt=CreateDialogParamW(app,MAKEINTRESOURCEW(ZIP_DIALOG),h,zipProc,(LPARAM)&first);
        if(!prompt || GetDlgItem(prompt,ZIP_AGAIN) || !first.saved.empty())return failure(81);
        first.remember(prompt,"7");
        DestroyWindow(prompt);
        BackupKey next;std::string value;
        prompt=CreateDialogParamW(app,MAKEINTRESOURCEW(ZIP_DIALOG),h,zipProc,(LPARAM)&next);
        if(!text(prompt,PASS_INPUT).empty() || !next.take(prompt,PASS_INPUT,value) || value!="7")return failure(82);
        next.failed(prompt,PASS_INPUT);
        if(next.take(prompt,PASS_INPUT,value))return failure(83);
        auto old=mygh::makeBackup(Json::array({{{"id","1"},{"login","sample"},{"token","fixture-only"}}}),"新密码");
        Import sample;sample.bytes.assign(old.begin(),old.end());
        auto restore=CreateDialogParamW(app,MAKEINTRESOURCEW(RESTORE_DIALOG),h,restoreProc,(LPARAM)&sample);
        SendMessageW(restore,WM_COMMAND,IDOK,0);
        if(!sample.key.retry || !sample.available.empty() || sample.key.saved!="7")return failure(84);
        set(restore,PASS_INPUT,L"新密码");SendMessageW(restore,WM_COMMAND,IDOK,0);
        if(sample.available.size()!=1 || sample.key.saved!="新密码")return failure(85);
        DestroyWindow(restore);
        DavDialog sync;
        auto dav=CreateDialogParamW(app,MAKEINTRESOURCEW(DAV_DIALOG),h,davProc,(LPARAM)&sync);
        if(!dav || !text(dav,ZIP_AGAIN).empty() || !sync.key.take(dav,ZIP_AGAIN,value) ||
            value!="新密码" || !text(dav,PASS_INPUT).empty())return failure(87);
        DestroyWindow(dav);
        send(prompt,FORGET_BACKUP,BM_CLICK);
        if(!next.saved.empty() || std::filesystem::exists(BackupKey::folder()/L"0.dpapi"))return failure(86);
        DestroyWindow(prompt);
        std::filesystem::remove_all(fixtureSettings);
        fixtureSettings.clear();
    }
    {
        DavDialog state;
        auto dav=CreateDialogParamW(app,MAKEINTRESOURCEW(DAV_DIALOG),h,davProc,(LPARAM)&state);
        if(!dav || IsWindowEnabled(GetDlgItem(dav,DAV_UPLOAD)) || !IsWindowEnabled(GetDlgItem(dav,IDOK)) ||
           !(GetWindowLongPtrW(GetDlgItem(dav,PASS_INPUT),GWL_STYLE)&ES_PASSWORD) ||
           !(GetWindowLongPtrW(GetDlgItem(dav,ZIP_AGAIN),GWL_STYLE)&ES_PASSWORD))return failure(70);
        DestroyWindow(dav);
    }
    {
        using syntax::Language;
        using syntax::Tone;
        std::vector<syntax::Span> tokens;
        syntax::State block;
        if(syntax::language("src/DEMO.CPP")!=Language::Cpp || syntax::language("a.cpp/readme")!=Language::Plain ||
           syntax::language("a.json")!=Language::Json || syntax::language("b.tsx")!=Language::Script ||
           syntax::language("a.kt")!=Language::Kotlin || syntax::language("a.java")!=Language::Java)return failure(64);
        syntax::scan(Language::Python,L"return print(\"🐍 # \\\"ok\\\"\") # 注释",block,tokens);
        if(tokens.size()!=4 || tokens[0].tone!=Tone::Keyword || tokens[1].tone!=Tone::Call ||
           tokens[2].tone!=Tone::Quoted || tokens[3].tone!=Tone::Comment || block!=syntax::State{})return failure(65);
        syntax::scan(Language::Json,L"{\"true\":false,\"v\":\"//\"}",block,tokens);
        if(tokens.size()!=2 || tokens[0].tone!=Tone::Literal || tokens[1].tone!=Tone::Quoted)return failure(66);
        syntax::scan(Language::Cpp,std::wstring(4097,L'0'),block,tokens);
        if(!tokens.empty())return failure(67);
        PatchView view;
        view.language=Language::Cpp;
        view.lines={{1,0,L'-',L"/* old"},{0,1,L'+',L"int x = 5;"},{2,2,L' ',L"return x;"},
                    {3,0,L'-',L"still old */"},{0,3,L'+',L"/* new"},{0,0,L'@',L"@@ -10 +10 @@"},
                    {10,10,L' ',L"return x;"}};
        view.styleLines();
        auto first=[&](int n){return view.spans.at(view.lines.at(n).firstSpan).tone;};
        if(first(0)!=Tone::Comment || first(1)!=Tone::Keyword || first(2)!=Tone::Keyword ||
           first(3)!=Tone::Comment || first(4)!=Tone::Comment || view.lines[5].spanCount ||
           first(6)!=Tone::Keyword)return failure(68);
        view.independent=true;view.sideBySide=true;
        const auto& shared=view.lines.at(2);
        if(view.colors(shared,false).empty() || view.colors(shared,false).front().tone!=Tone::Comment ||
           view.colors(shared,true).empty() || view.colors(shared,true).front().tone!=Tone::Keyword)return failure(120);
        view.sideBySide=false;
        if(view.colors(shared,false).front().tone!=Tone::Keyword)return failure(121);
        view.language=Language::Plain;view.styleLines();
        if(!view.spans.empty() || view.lines.front().spanCount)return failure(69);
    }
    {
        PatchView view;
        view.independent=true;
        const std::string tip(40,'a'),base(40,'b'),root="https://github.com/team/app/blob/";
        view.lineSource={"team/app",tip,"new file.cpp",base,"old#.cpp",true};
        view.lines={{7,7,L' ',L"abc"},{8,0,L'-',L"old"},{0,8,L'+',L"new"},{0,9,L'+',L"next"},
                    {9,10,L' ',L"end"},{0,0,L'@',L"@@"},{15,16,L' ',L"more"}};
        view.alignRows();
        auto link=[&]{return view.lineLink(0,false).url;};
        view.textStart={1,2};view.textEnd={0,1};
        if(link()!=root+base+"/old%23.cpp#L7-L8")return failure(180);
        view.textStart={2,1};
        if(!link().empty())return failure(181);
        view.textStart={2,1};view.textEnd={4,0};
        if(link()!=root+tip+"/new%20file.cpp#L8-L9")return failure(182);
        view.textEnd={6,2};
        if(!link().empty())return failure(183);
        view.sideBySide=true;view.alignRows();
        view.textStart={3,2};view.textEnd={0,0};
        if(link()!=root+base+"/old%23.cpp#L7-L9")return failure(184);
        view.textRight=true;
        if(link()!=root+tip+"/new%20file.cpp#L7-L10")return failure(185);
        view.lines[4].newLine=13;
        if(!link().empty())return failure(186);
        view.bindLines(Json{{"lineSource",{{"tip",tip}}}},"team/app",base);
        if(!view.lineSource.repo.empty())return failure(187);
    }
    accounts={Json{{"id","101"},{"login","alice"}},Json{{"id","102"},{"login","bob"}}};
    places["101"]={{"id","101"},{"pins",Json::array({"org/sample"})},{"recent",Json::array()}};
    if(!pinned(accounts[0],"ORG/sample") || pinned(accounts[1],"org/sample") ||
       dashboard(accounts[0]).at("rows").size()!=5 || dashboard(accounts[1]).at("rows").size()!=4)return failure(3);
    {
        PatchView::Line before{1,0,L'-',L"状态😀完成"},after{0,1,L'+',L"状态😁完成"};
        PatchView view;
        view.lines={before,after};
        view.alignRows();
        if(view.marks!=std::vector<mygh::inline_diff::Range>{{2,4},{2,4}})return failure(60);
        view.lines={{1,0,L'-',L"open(10, value, 20)"},{0,1,L'+',L"open(31, value, 45)"}};
        view.independent=true;view.sideBySide=true;
        view.alignRows();
        if(view.lines[0].markCount!=2 || view.lines[1].firstMark!=2 || view.display.size()!=1 ||
           view.marks!=std::vector<mygh::inline_diff::Range>{{5,7},{16,18},{5,7},{16,18}})return failure(88);
        view.sideBySide=false;view.alignRows();
        if(view.marks.size()!=4 || view.display.size()!=2)return failure(89);
    }
    {
        if(fileSummary({{"path","docs/新文件.md"},{"kind","新增"}})!=L"创建 新文件.md" ||
           fileSummary({{"path","old.cpp"},{"kind","删除"}})!=L"删除 old.cpp" ||
           fileSummary({{"path","src/index.js"},{"kind","修改"}})!=L"更新 index.js" ||
           !fileSummary({{"path","bad\nline"}}).empty())return failure(61);
        CoAuthors credits{{L"李琳",L"lin@example.invalid"},{L"Sam Lee",L"sam@example.invalid"}};
        if(!credits[0].valid() || !credits[1].valid() ||
           CoAuthor{L"Test\nFake",L"a@b"}.valid() || CoAuthor{L"Test",L"bad@@example.invalid"}.valid() ||
           CoAuthor{L"Test",L"bad name@example.invalid"}.valid())return failure(62);
        std::string expected="Co-authored-by: 李琳 <lin@example.invalid>\nCo-authored-by: Sam Lee <sam@example.invalid>";
        CoAuthor signer{L"Alex",L"alex@example.invalid"};
        std::string trailer="Signed-off-by: Alex <alex@example.invalid>";
        if(appendCredits("Title",credits,&signer)!="Title\n\n"+expected+"\n"+trailer ||
           appendCredits("Title\n\n"+trailer+"\n"+expected,{},&signer)!="Title\n\n"+trailer+"\n"+expected ||
           appendCredits("Title\n\n"+trailer+"\n\nDetails",{},&signer)!="Title\n\n"+trailer+"\n\nDetails\n\n"+trailer)
            return failure(119);
        if(appendCredits("Title",credits)!="Title\n\n"+expected ||
           appendCredits("Title\n\nBody\r\nnext\r\n",credits)!="Title\n\nBody\nnext\n\n"+expected ||
           appendCredits("Title\n\nSigned-off-by: A <a@b>",credits)!="Title\n\nSigned-off-by: A <a@b>\n"+expected ||
           appendCredits("Title\n\nBody\r\n",{})!="Title\n\nBody\r\n" ||
           !credited(L"Body\r\n\r\nCo-Authored-By: Lin <LIN@example.invalid>\r\n",credits[0]) ||
           credited(L"Body <lin@example.invalid>",credits[0]))return failure(63);
    }
    selected=0;
    history={Json{{"op","repo"},{"repo","org/sample"},{"ref","main"}}};
    arrange(h);
    auto before=divider.left;
    splitPercent=60;arrange(h);
    std::cerr<<"Split: "<<before<<" -> "<<divider.left<<", overview "<<overviewIndex()<<"\n";
    if(divider.left<=before || overviewIndex()!=0)return failure(4);
    for(bool underline:{false,true}) {
        preferences.underlineLinks=underline;
        std::string link="[项目主页](https://github.com/ht8-team/my_github)";
        reader.open(h,{{"text",link},{"runs",mygh::markdown(link)}});
        send(h,DETAIL,EM_SETSEL,0,4);
        CHARFORMAT2W style{};style.cbSize=sizeof style;
        send(h,DETAIL,EM_GETCHARFORMAT,SCF_SELECTION,LPARAM(&style));
        if(bool(style.dwEffects&CFE_UNDERLINE)!=underline || style.crTextColor!=accent)return failure(122);
    }
    std::string md="# Hello\r\n\r\n👋 sample\nsample";
    reader.open(h,{{"text",md},{"runs",mygh::markdown(md)}});
    arrange(h);
    std::cerr<<"Preview: "<<readField(h,DETAIL)<<"\n";
    if(reader.source || text(h,DETAIL).find(L"Hello")==std::wstring::npos || overviewIndex()!=-1)return failure(5);
    reader.display(h,true);
    arrange(h);
    std::cerr<<"Source: "<<readField(h,DETAIL)<<", offsets:";
    for(auto start:reader.starts)std::cerr<<" "<<start;
    std::cerr<<"\n";
    if(reader.starts.size()!=4 || reader.starts.at(3)!=19)return failure(6);
    set(h,FIND_TERM,L"sample");
    reader.locate(h,false);reader.locate(h,false);
    CHARRANGE range{};
    send(h,DETAIL,EM_EXGETSEL,0,(LPARAM)&range);
    std::cerr<<"Selection: "<<range.cpMin<<" to "<<range.cpMax<<"\n";
    if(range.cpMin!=19 || range.cpMax!=25)return failure(7);
    set(h,FIND_TERM,L"3");
    reader.locate(h,true);
    send(h,DETAIL,EM_EXGETSEL,0,(LPARAM)&range);
    std::cerr<<"Selection: "<<range.cpMin<<" to "<<range.cpMax<<"\n";
    if(range.cpMin!=9 || range.cpMax!=18)return failure(8);
    reader.open(h,{{"text","{\\rtf1 literal}"}});
    std::cerr<<"Literal: "<<readField(h,DETAIL)<<"\n";
    if(text(h,DETAIL)!=L"{\\rtf1 literal}")return failure(9);
    auto target=Json{{"op","mutate"},{"repo","a/b"},{"ref","main"},{"action","editFile"},
        {"sha",std::string(40,'a')},{"path","one.txt"},{"label","编辑文件"},{"input","内容"}};
    reader.open(h,{{"text","  One\n二\n"},{"edit",target}});
    arrange(h);
    if(!reader.edit.is_object() || !(GetWindowLongPtrW(GetDlgItem(h,EDIT_BLOB),GWL_STYLE)&WS_VISIBLE))return failure(10);
    Editor editor;editor.data=target;
    auto form=CreateDialogW(app,MAKEINTRESOURCEW(COMPOSE),h,fixtureProc);
    if(!form)return failure(11);
    configureForm(form,editor);
    if(text(form,BODY_INPUT)!=L"  One\r\n二\r\n" || !IsWindowEnabled(GetDlgItem(form,IDOK)))return failure(12);
    auto key=draftKey(target);
    target["ref"]="dev";
    if(draftKey(target)==key)return failure(13);
    draftsForCurrentAccount()[key]={L"test",L"\tChange\r\n",L""};
    configureForm(form,editor);
    if(text(form,BODY_INPUT)!=L"\tChange\r\n" || text(form,SUBJECT_INPUT)!=L"test")return failure(14);
    selected=1;
    if(draftsForCurrentAccount().contains(key))return failure(15);
    editor.data={{"op","mutate"},{"action","dispatch"},{"ref","feature/demo"},{"input","JSON"}};
    configureForm(form,editor);
    if(text(form,SUBJECT_INPUT)!=L"feature/demo")return failure(16);
    DestroyWindow(form);
    DestroyWindow(h);
    std::cout<<"Reader, UTF-16 offsets, split layout and local dashboard passed\n";
}
