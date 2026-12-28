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
        auto dialog=GetWindow(owner,GW_ENABLEDPOPUP);
        if(!dialog || dialog==owner || !IsWindowVisible(dialog))return;
        if(driver->step==2 && GetDlgItem(dialog,PICKER_LIST)) {
            RECT row{};
            if(send(dialog,PICKER_LIST,LB_GETCOUNT)!=1 || send(dialog,PICKER_LIST,LB_GETITEMDATA,0)!=1 ||
               send(dialog,PICKER_LIST,LB_GETITEMRECT,0,(LPARAM)&row)==LB_ERR ||
               IsWindowVisible(GetDlgItem(dialog,PICKER_EXTRA)))std::exit(224);
            auto point=MAKELPARAM(15,row.bottom-4);
            ++driver->step;
            send(dialog,PICKER_LIST,WM_LBUTTONDOWN,MK_LBUTTON,point);
            send(dialog,PICKER_LIST,WM_LBUTTONUP,0,point);
        } else if(!driver->step && GetDlgItem(dialog,PICKER_LIST)) {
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
            SetFocus(GetDlgItem(dialog,QUERY));set(dialog,QUERY,L"feature/NewPanel");
            if(send(dialog,PICKER_LIST,LB_GETCOUNT)!=0 || !IsWindowEnabled(GetDlgItem(dialog,IDOK)) ||
               !IsWindowVisible(GetDlgItem(dialog,INFO)) || !snapshot(dialog,L"branches-empty"))std::exit(221);
            ++driver->step;PostMessageW(GetDlgItem(dialog,QUERY),WM_KEYDOWN,VK_RETURN,0);
        } else if(driver->step==1 && GetDlgItem(dialog,NEW_BRANCH)) {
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
    send(chooser,PICKER_LIST,WM_KEYDOWN,VK_DOWN);
    if(send(chooser,PICKER_LIST,LB_GETCURSEL)!=1 || fixture.choice!=-1)return fail(__LINE__);
    SetFocus(search);
    set(chooser,QUERY,L"Fpin");
    if(send(chooser,PICKER_LIST,LB_GETCOUNT)!=1 || fixture.selectedRow(chooser)!=1 ||
       !snapshot(chooser,L"branches-filter"))return fail(__LINE__);
    set(chooser,QUERY,L"sync");
    if(fixture.selectedRow(chooser)!=4)return fail(__LINE__);
    set(chooser,QUERY,L"feature/ReviewPanel");
    if(!IsWindowVisible(GetDlgItem(chooser,IDOK)) || !snapshot(h,L"foldout-create"))return fail(__LINE__);
    auto shade=fixture.foldout.right;
    DestroyWindow(chooser);
    if(IsWindow(shade) || GetPropW(GetDlgItem(h,BRANCH_PICK),L"MyGitHub.Foldout"))return fail(__LINE__);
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
    if(!snapshot(h,L"foldout-repositories"))return fail(__LINE__);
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
    Picker compare{LOG_COMPARE,{L"main",L"feature/pins"},1};
    auto result=DialogBoxParamW(app,MAKEINTRESOURCEW(PICKER_DIALOG),h,pickerProc,(LPARAM)&compare);
    KillTimer(h,92);RemovePropW(h,L"PickerDriver");
    if(compare.tabs() || driver.step!=3 || result!=IDOK || compare.choice!=1)return fail(__LINE__);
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
