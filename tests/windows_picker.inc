#include "windows_library.inc"
#include "windows_pulls.inc"
// Exercise the same modal route as the toolbar. A filter miss must only
// propose the typed name, then let the user cancel in the branch dialog.
struct PickerDriver {
    int step=0;
    ULONGLONG deadline=GetTickCount64()+10000;
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto driver=reinterpret_cast<PickerDriver*>(GetPropW(owner,L"PickerDriver"));
        if(!driver)return;
        if(GetTickCount64()>driver->deadline)std::exit(216);
        auto dialog=pickerTestPopup(owner);
        if(!dialog || dialog==owner || !IsWindowVisible(dialog))return;
        if(!driver->step && GetDlgItem(dialog,PICKER_LIST)) {
            auto state=reinterpret_cast<Picker*>(GetWindowLongPtrW(dialog,DWLP_USER));
            if(!state || state->selectedRow(dialog)!=state->current || GetFocus()!=GetDlgItem(dialog,QUERY))std::exit(217);
            RECT row{},body{};GetClientRect(GetDlgItem(dialog,PICKER_LIST),&body);
            if(send(dialog,PICKER_LIST,LB_GETITEMRECT,0,(LPARAM)&row)==LB_ERR)std::exit(218);
            auto header=MAKELPARAM(12,row.top+2),first=MAKELPARAM(12,row.bottom-2),blank=MAKELPARAM(12,body.bottom-2);
            if(state->hitRow(dialog,header)!=-1 || state->hitRow(dialog,first)!=0 || state->hitRow(dialog,blank)!=-1)std::exit(219);
            for(auto start:{header,blank,first}) {
                send(dialog,PICKER_LIST,WM_LBUTTONDOWN,MK_LBUTTON,start);
                send(dialog,PICKER_LIST,WM_LBUTTONUP,0,start==first?blank:start);
                if(state->choice!=-1 || state->pressed!=-1 || !IsWindowVisible(dialog))std::exit(220);
            }
            SetFocus(GetDlgItem(dialog,QUERY));set(dialog,QUERY,L"  feature/NewPanel　");
            if(send(dialog,PICKER_LIST,LB_GETCOUNT)!=0 || !IsWindowEnabled(GetDlgItem(dialog,IDOK)) ||
               !IsWindowVisible(GetDlgItem(dialog,INFO)) || !snapshot(dialog,L"branches-empty"))std::exit(221);
            ++driver->step;PostMessageW(GetDlgItem(dialog,QUERY),WM_KEYDOWN,VK_RETURN,0);
        } else if(driver->step==1 && GetDlgItem(dialog,NEW_BRANCH)) {
            MSG repeat{GetDlgItem(dialog,NEW_BRANCH),WM_KEYDOWN,VK_RETURN,1L<<30};
            if(!(send(dialog,NEW_BRANCH,WM_GETDLGCODE,VK_RETURN,LPARAM(&repeat))&DLGC_WANTMESSAGE))std::exit(222);
            send(dialog,NEW_BRANCH,WM_KEYDOWN,VK_RETURN,repeat.lParam);
            if(text(dialog,NEW_BRANCH)!=L"feature/NewPanel" || !IsWindowEnabled(GetDlgItem(dialog,IDOK)) ||
               !snapshot(dialog,L"branch-proposed"))std::exit(222);
            ++driver->step;send(dialog,IDCANCEL,BM_CLICK);
        }
    }
};
int pickerWindows(HWND h) {
    auto fail=[](int line){std::cerr<<"Picker check failed at "<<line<<std::endl;return 223;};
    if(desktop.displayDefault!="main" || desktop.recentBranches!=Json::array({"feature/pins"}) ||
       !desktop.tipDates.contains(desktop.branchTips.at("main").get<std::string>()) ||
       !repoLibrary.owners.contains("sample-desktop") || repoLibrary.owners.at("sample-desktop")!="octo-lab")return fail(__LINE__);
    SetWindowPos(h,nullptr,0,0,960,680,SWP_NOZORDER);
    auto draft=text(h,LOCAL_SUMMARY);
    Picker fixture{BRANCH_PICK,{L"main",L"feature/pins",L"fix/sidebar",L"release/preview",L"origin/feature/sync"},0,-1,true};
    fixture.localCount=4;
    auto chooser=CreateDialogParamW(app,MAKEINTRESOURCEW(PICKER_DIALOG),h,pickerProc,(LPARAM)&fixture);
    if(!chooser || !snapshot(chooser,L"branches") || fixture.headings.at(1)!=L"最近使用" ||
       !fixture.headings.at(3).empty() || fixture.headings.at(4)!=L"远程分支 · origin" || fixture.items.at(1).description.empty())return fail(__LINE__);
    if(!snapshot(h,L"foldout-branches") || IsWindowVisible(GetDlgItem(chooser,IDOK)))return fail(__LINE__);
    auto search=GetDlgItem(chooser,QUERY),list=GetDlgItem(chooser,PICKER_LIST);
    SetActiveWindow(chooser);SetFocus(search);
    send(chooser,QUERY,WM_KEYDOWN,VK_UP);
    if(GetFocus()!=list || fixture.selectedRow(chooser)!=4)return fail(__LINE__);
    send(chooser,PICKER_LIST,WM_KEYDOWN,VK_DOWN);
    if(GetFocus()!=search)return fail(__LINE__);
    send(chooser,QUERY,WM_KEYDOWN,VK_DOWN);
    if(GetFocus()!=list || fixture.selectedRow(chooser)!=0)return fail(__LINE__);
    send(chooser,PICKER_LIST,WM_KEYDOWN,VK_UP);
    if(GetFocus()!=search)return fail(__LINE__);
    send(chooser,QUERY,WM_KEYDOWN,VK_DOWN);
    send(chooser,PICKER_LIST,WM_KEYDOWN,VK_F1);
    auto& tip=fixture.repoTips;
    if(!tip.keyboard || !tip.visible || tip.title!=L"main" || !tip.current || GetFocus()!=list)return fail(__LINE__);
    fixture.detailDue=0;
    SendMessageW(chooser,WM_TIMER,Picker::detailTimer,0);
    if(!Picker::detailRead.valid())return fail(__LINE__);
    // Complete the previous row's read only after the keyboard selection moves.
    send(chooser,PICKER_LIST,WM_KEYDOWN,VK_DOWN);
    for(int i=0;i<500 && !fixture.detailCache.contains(1);++i) {
        SendMessageW(chooser,WM_TIMER,Picker::detailTimer,0);Sleep(10);
    }
    if(!tip.visible || !tip.keyboard || tip.title!=L"feature/pins" || tip.current || GetFocus()!=list ||
       tip.content.find(L"Lin Chen")==std::wstring::npos || tip.content.find(L"创建桌面工作区")==std::wstring::npos ||
       tip.content.find(L"当前 1 个")==std::wstring::npos || tip.content.find(L"所选 0 个")==std::wstring::npos ||
       tip.content.find(L"加载最近访问的仓库")!=std::wstring::npos || !tip.card || !IsWindowVisible(tip.card) ||
       SendMessageW(tip.card,WM_MOUSEACTIVATE,WPARAM(chooser),0)!=MA_NOACTIVATE ||
       !snapshot(tip.card,L"branch-details") || !snapshot(h,L"foldout-branch-details"))return fail(__LINE__);
    send(chooser,PICKER_LIST,WM_KEYDOWN,VK_ESCAPE);
    if(tip.visible || !IsWindowVisible(chooser))return fail(__LINE__);
    RECT hover{};
    if(send(chooser,PICKER_LIST,LB_GETITEMRECT,0,LPARAM(&hover))==LB_ERR)return fail(__LINE__);
    auto point=MAKELPARAM(px(chooser,20),hover.bottom-px(chooser,8));
    send(chooser,PICKER_LIST,WM_MOUSEMOVE,0,point);
    send(chooser,PICKER_LIST,WM_MOUSEHOVER,0,point);
    if(!tip.visible || tip.keyboard || !tip.current || tip.title!=L"main")return fail(__LINE__);
    send(chooser,PICKER_LIST,WM_MOUSELEAVE);
    if(send(chooser,PICKER_LIST,LB_GETCURSEL)!=1 || fixture.choice!=-1)return fail(__LINE__);
    SetFocus(search);
    set(chooser,QUERY,L"Fpin");
    if(send(chooser,PICKER_LIST,LB_GETCOUNT)!=1 || fixture.selectedRow(chooser)!=1 ||
       !snapshot(chooser,L"branches-filter"))return fail(__LINE__);
    set(chooser,QUERY,L"  feature/pins　");
    if(fixture.selectedRow(chooser)!=1 || send(chooser,PICKER_LIST,LB_GETCOUNT)!=1)return fail(__LINE__);
    set(chooser,QUERY,L"  　");
    send(chooser,QUERY,WM_KEYDOWN,VK_RETURN);
    if(!fixture.search.query.empty() || fixture.choice!=-1 || !IsWindowVisible(chooser) ||
       !fixture.proposed.empty() || fixture.selectedRow(chooser)!=fixture.current)return fail(__LINE__);
    set(chooser,QUERY,L"sync");
    if(fixture.selectedRow(chooser)!=4)return fail(__LINE__);
    set(chooser,QUERY,L"feature/ReviewPanel");
    if(!IsWindowVisible(GetDlgItem(chooser,IDOK)) || !snapshot(h,L"foldout-create"))return fail(__LINE__);
    if(!IsWindowVisible(GetDlgItem(chooser,PICKER_CLEAR)))return fail(__LINE__);
    send(chooser,PICKER_CLEAR,BM_CLICK);
    if(!text(chooser,QUERY).empty() || IsWindowVisible(GetDlgItem(chooser,IDOK)) ||
       fixture.selectedRow(chooser)!=fixture.current || !fixture.proposed.empty() || GetFocus()!=search)return fail(__LINE__);
    auto shade=fixture.foldout.right;
    DestroyWindow(chooser);
    if(tip.card || IsWindow(shade) || GetPropW(GetDlgItem(h,BRANCH_PICK),L"MyGitHub.Foldout"))return fail(__LINE__);
    {
        Picker ambiguous{BRANCH_PICK,{L"main",L"origin/demo",L"origin/demo"},0,-1,true};
        ambiguous.localCount=2;
        auto panel=CreateDialogParamW(app,MAKEINTRESOURCEW(PICKER_DIALOG),h,pickerProc,(LPARAM)&ambiguous);
        if(!panel)return fail(__LINE__);
        set(panel,QUERY,L"origin/demo");
        if(send(panel,PICKER_LIST,LB_GETCOUNT)!=2 || !snapshot(panel,L"branches-sources"))return fail(__LINE__);
        for(int row=0;row<2;++row) {
            auto index=send(panel,PICKER_LIST,LB_GETITEMDATA,row);
            auto size=send(panel,PICKER_LIST,LB_GETTEXTLEN,row);
            if(index!=row+1 || size<=0 || ambiguous.branchTarget(int(index)).tracking!=(row==1))return fail(__LINE__);
            std::wstring label(size+1,L'\0');
            if(send(panel,PICKER_LIST,LB_GETTEXT,row,LPARAM(label.data()))!=size ||
               label.find(row?L"远程分支":L"本地分支")==label.npos)return fail(__LINE__);
        }
        DestroyWindow(panel);
    }
    {
        std::wstring path=L"feature/desktop/branch-picker/long-name-with-more-context/调整工具栏/定位末尾";
        Picker names{BRANCH_PICK,{L"main",path},0};
        names.localCount=2;
        auto panel=CreateDialogParamW(app,MAKEINTRESOURCEW(PICKER_DIALOG),h,pickerProc,(LPARAM)&names);
        if(!panel)return fail(__LINE__);
        set(panel,QUERY,L"定位末尾");
        if(names.selectedRow(panel)!=1 || names.entries.at(1)!=path ||
           !snapshot(panel,L"branches-match-tail"))return fail(__LINE__);
        send(panel,QUERY,WM_KEYDOWN,VK_F1);
        if(!names.repoTips.visible || names.repoTips.title!=path || names.choice!=-1)return fail(__LINE__);
        DestroyWindow(panel);
    }
    // A new panel may reuse index zero for a different branch. Never adopt
    // the result of the panel that closed with its read still in flight.
    for(int pass=0;pass<2;++pass) {
        Picker next{BRANCH_PICK,{pass?L"feature/pins":L"main"},pass?-1:0};
        next.localCount=1;
        auto d=CreateDialogParamW(app,MAKEINTRESOURCEW(PICKER_DIALOG),h,pickerProc,(LPARAM)&next);
        if(!d)return fail(__LINE__);
        ShowWindow(d,SW_SHOWNOACTIVATE);
        send(d,QUERY,WM_KEYDOWN,VK_F1);
        next.detailDue=0;
        SendMessageW(d,WM_TIMER,Picker::detailTimer,0);
        if(!pass && !Picker::detailRead.valid())return fail(__LINE__);
        if(pass) {
            for(int i=0;i<500 && next.detailCache.empty();++i){SendMessageW(d,WM_TIMER,Picker::detailTimer,0);Sleep(10);}
            if(next.repoTips.content.find(L"创建桌面工作区")==std::wstring::npos ||
               next.repoTips.content.find(L"加载最近访问的仓库")!=std::wstring::npos)return fail(__LINE__);
        }
        DestroyWindow(d);
    }
    auto library=repoLibrary;
    repoLibrary.remember("C:\\Dev\\offline",Json::object());
    repoLibrary.remember("C:\\Dev\\archive\\desktop",{{"repo","labs/desktop"}});
    repoLibrary.remember("D:\\Code\\mobile",{{"repo","octo-lab/mobile"}});
    repoLibrary.remember("D:\\Code\\desktop",{{"repo","octo-lab/desktop"}});
    Picker repos{REPOSITORY,{L"D:\\Code\\desktop",L"D:\\Code\\mobile",L"C:\\Dev\\archive\\desktop",L"C:\\Dev\\offline"},0};
    chooser=CreateDialogParamW(app,MAKEINTRESOURCEW(PICKER_DIALOG),h,pickerProc,(LPARAM)&repos);
    if(!chooser || repos.tabs() || !snapshot(chooser,L"repositories") || IsWindowVisible(GetDlgItem(chooser,CREATE_REPO)) ||
       repos.selectedRow(chooser)!=0 ||
       send(chooser,PICKER_LIST,LB_GETITEMDATA,0)!=2 || repos.items[3].group!=L"本地仓库")return fail(__LINE__);
    set(chooser,QUERY,L"archive");
    if(repos.selectedRow(chooser)!=2 || send(chooser,PICKER_LIST,LB_GETCOUNT)!=1)return fail(__LINE__);
    set(chooser,QUERY,L"unknown");
    if(IsWindowEnabled(GetDlgItem(chooser,IDOK)))return fail(__LINE__);
    DestroyWindow(chooser);
    Picker many{REPOSITORY,repos.entries,0};
    for(auto name:{L"book",L"assets",L"build",L"demo"})many.entries.push_back(name);
    chooser=CreateDialogParamW(app,MAKEINTRESOURCEW(PICKER_DIALOG),h,pickerProc,(LPARAM)&many);
    if(!chooser || many.headings.at(0)!=L"最近使用" || many.lastUsed.size()!=3 ||
       send(chooser,PICKER_LIST,LB_GETCOUNT)!=11 || many.selectedRow(chooser)!=0 ||
       send(chooser,PICKER_LIST,LB_GETITEMDATA,0)!=2 || !snapshot(chooser,L"repositories-recent"))return fail(__LINE__);
    set(chooser,QUERY,L"desktop");
    if(send(chooser,PICKER_LIST,LB_GETCOUNT)!=2 || many.selectedRow(chooser)!=2)return fail(__LINE__);
    DestroyWindow(chooser);
    if(!foldoutClicks(h) || !libraryWindows(h) || draft!=text(h,LOCAL_SUMMARY))return fail(__LINE__);
    SetWindowPos(h,nullptr,0,0,1160,768,SWP_NOZORDER);
    repoLibrary.remember("D:\\Code\\desktop",Json::object());
    if(repoLibrary.owners.contains("D:\\Code\\desktop"))return fail(__LINE__);
    repoLibrary=std::move(library);
    auto old=desktop.version;
    PickerDriver driver;
    if(!SetPropW(h,L"PickerDriver",&driver) || !SetTimer(h,92,40,PickerDriver::tick))return fail(__LINE__);
    SendMessageW(h,WM_COMMAND,BRANCH_PICK,0);
    if(driver.step!=2 || desktop.task.valid() || desktop.version!=old)return fail(__LINE__);
    KillTimer(h,92);RemovePropW(h,L"PickerDriver");
    PullDriver pulls;
    if(!SetPropW(h,L"PullDriver",&pulls) || !SetTimer(h,93,40,PullDriver::tick))return fail(__LINE__);
    SendMessageW(h,WM_COMMAND,BRANCH_PICK,0);
    if(pulls.step!=2 || desktop.task.valid() || desktop.version!=old)return fail(__LINE__);
    SendMessageW(h,WM_COMMAND,BRANCH_PICK,0);
    KillTimer(h,93);RemovePropW(h,L"PullDriver");
    if(pulls.step!=4 || desktop.task.valid() || desktop.version!=old)return fail(__LINE__);
    auto after=mygh::local(desktop.path,{{"op","changes"}});
    if(!after.value("ok",false) || after.at("version")!=old || after.at("branchTips").contains("feature/NewPanel"))return fail(__LINE__);
    return 0;
}
