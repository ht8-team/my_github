bool compareScrollWindows(HWND h) {
    auto settle=[](HWND h) {
        for(int i=0;i<500;++i) {
            compareSearch.poll(h);
            if(!compareSearch.worker.valid() && !compareSearch.scan)return true;
            Sleep(10);
        }
        return false;
    };
    auto fail=[&](int line){
        std::cerr<<"Branch scrolling failed at "<<line<<", count="<<send(h,PICKER_LIST,LB_GETCOUNT)
                 <<", top="<<send(h,PICKER_LIST,LB_GETTOPINDEX)<<", requested="<<compareSearch.requested.size()<<std::endl;
        return false;
    };
    if(!settle(h) || !compareSearch.picker || send(h,PICKER_LIST,LB_GETCOUNT)!=41)return fail(__LINE__);
    size_t first=compareSearch.requested.size();
    auto& view=*compareSearch.picker;
    auto last=size_t(send(h,PICKER_LIST,LB_GETITEMDATA,40));
    if(!first || first>=41 || last>=view.entries.size() || view.entries[last]!=L"origin/updates/40" ||
       !view.items[last].description.empty())return fail(__LINE__);
    send(h,PICKER_LIST,LB_SETTOPINDEX,40);
    if(!settle(h) || compareSearch.requested.size()<=first || view.items[last].description!=L"0 ↓    40 ↑")return fail(__LINE__);
    auto loaded=compareSearch.requested.size();
    send(h,PICKER_LIST,LB_SETTOPINDEX,0);
    if(!settle(h) || compareSearch.requested.size()!=loaded)return fail(__LINE__);
    return snapshot(h,L"compare-many");
}

// Run through the workspace controls, including the accelerator's transition
// from Changes to History. The diff remains in place while the list is filtered.
int compareSearchWindows(HWND h,const auto& waitForGit) {
    auto fail=[](int line){std::cerr<<"Inline comparison failed at "<<line<<std::endl;return 273;};
    auto field=GetDlgItem(h,COMPARE_QUERY),list=GetDlgItem(h,PICKER_LIST);
    SetActiveWindow(h);
    SendMessageW(h,WM_COMMAND,LOG_COMPARE,0);
    if(!waitForGit() || !localLog || !compareSearch.picker || GetFocus()!=field ||
       GetParent(list)!=h || !IsWindowVisible(list) || IsWindowVisible(GetDlgItem(h,ITEMS)) ||
       !IsWindowVisible(GetDlgItem(h,PATCH_VIEW)) || send(h,PICKER_LIST,LB_GETCOUNT)!=3)return fail(__LINE__);
    auto original=localView.summary.sha;
    for(int i=0;i<500 && compareSearch.worker.valid();++i){Sleep(10);compareSearch.poll(h);}
    auto& model=*compareSearch.picker;
    if(compareSearch.worker.valid() || compareSearch.requested.size()!=2)return fail(__LINE__);
    for(int pos=0;pos<3;++pos) {
        auto index=size_t(send(h,PICKER_LIST,LB_GETITEMDATA,pos));
        if(index>=model.entries.size() || model.entries[index]==L"main")return fail(__LINE__);
        auto expected=model.entries[index]==L"origin/stable"?L"0 ↓    1 ↑":L"1 ↓    1 ↑";
        if(model.items[index].description!=expected)return fail(__LINE__);
    }
    if(!snapshot(h,L"compare-search"))return fail(__LINE__);
    send(h,COMPARE_QUERY,WM_KEYDOWN,VK_UP);
    if(send(h,PICKER_LIST,LB_GETCURSEL)!=2 || GetFocus()!=field)return fail(__LINE__);
    send(h,COMPARE_QUERY,WM_KEYDOWN,VK_DOWN);
    if(send(h,PICKER_LIST,LB_GETCURSEL)!=0)return fail(__LINE__);
    set(h,COMPARE_QUERY,L"origin/stable");
    send(h,COMPARE_QUERY,EM_SETSEL,13,13);
    BYTE saved[256]{},ctrl[256]{};ctrl[VK_CONTROL]=0x80;
    if(!GetKeyboardState(saved) || !SetKeyboardState(ctrl))return fail(__LINE__);
    send(h,COMPARE_QUERY,WM_KEYDOWN,VK_BACK);
    send(h,COMPARE_QUERY,WM_CHAR,127);
    send(h,COMPARE_QUERY,WM_KEYDOWN,'A');
    if(!SetKeyboardState(saved) || text(h,COMPARE_QUERY)!=L"origin/" ||
       send(h,COMPARE_QUERY,EM_GETSEL)!=MAKELONG(0,7))return fail(__LINE__);
    set(h,COMPARE_QUERY,L"nonexistent");
    send(h,COMPARE_QUERY,WM_KEYDOWN,VK_RETURN);
    if(!compareSearch.picker || IsWindowVisible(list) || desktop.task.valid() || localView.summary.sha!=original ||
       !snapshot(h,L"compare-no-match"))return fail(__LINE__);
    set(h,COMPARE_QUERY,L"incom");
    if(send(h,PICKER_LIST,LB_GETCOUNT)!=1 || model.selectedRow(h)<0 ||
       model.entries.at(model.selectedRow(h))!=L"incoming")return fail(__LINE__);
    send(h,COMPARE_QUERY,WM_KEYDOWN,VK_F1);
    if(!listTips.visible || !listTips.content.starts_with(L"incoming"))return fail(__LINE__);
    send(h,COMPARE_QUERY,WM_KEYDOWN,VK_RETURN);
    if(!waitForGit() || compareSearch.picker || listTips.visible || localView.compare!="incoming" ||
       localView.compareRemote || !localView.incoming || rows.front().at("title")!="incoming")return fail(__LINE__);
    SetFocus(field);
    set(h,COMPARE_QUERY,L"stable");
    SetFocus(GetDlgItem(h,LOCAL_HISTORY));
    if(compareSearch.picker || text(h,COMPARE_QUERY)!=L"incoming" || !localView.mergeOffer())return fail(__LINE__);
    SetFocus(field);
    send(h,COMPARE_QUERY,WM_KEYDOWN,VK_ESCAPE);
    if(!waitForGit() || compareSearch.picker || localView.comparing() || !text(h,COMPARE_QUERY).empty() ||
       localView.summary.sha!=original)return fail(__LINE__);
    // A click on the group header, or a drag away from a row, cannot accept it.
    SetFocus(field);
    set(h,COMPARE_QUERY,L"ORgmN");
    if(!compareSearch.picker || send(h,PICKER_LIST,LB_GETCOUNT)!=1 ||
       !snapshot(h,L"compare-filtered"))return fail(__LINE__);
    RECT r{};
    if(send(h,PICKER_LIST,LB_GETITEMRECT,0,(LPARAM)&r)==LB_ERR)return fail(__LINE__);
    auto header=MAKELPARAM(13,r.top+3),entry=MAKELPARAM(13,r.bottom-4);
    for(auto point:{header,entry}) {
        send(h,PICKER_LIST,WM_LBUTTONDOWN,MK_LBUTTON,point);
        send(h,PICKER_LIST,WM_LBUTTONUP,0,header);
        if(!compareSearch.picker || desktop.task.valid())return fail(__LINE__);
    }
    send(h,PICKER_LIST,WM_LBUTTONDOWN,MK_LBUTTON,entry);
    send(h,PICKER_LIST,WM_LBUTTONUP,0,entry);
    if(compareSearch.picker || IsWindowVisible(list) || !desktop.task.valid())return fail(__LINE__);
    return 0;
}

int pickComparisonWindows(HWND h,bool night,const auto& settle) {
    const std::string folder=night?"pick-dark":"pick-light";
    desktop.open(h,folder);
    if(!settle() || !rows.empty() || localLog)return 286;
    desktop.compareHistory(h,"origin/incoming",true,true);
    if(!settle() || !localView.mergeOffer() || rows.size()!=1 || rows.front().at("title")!="incoming")return 287;
    auto before=desktop.version;
    // An ordinary merge commit can be replayed relative to its selected parent
    // even if the repository has no other local branch.
    {
        Picker only{LOG_PICK};
        only.request={{"version",before},{"title","Merge feature/layout"},{"parents",2},
            {"sha",before.at("head")},{"targets",Json::array()}};
        auto dialog=CreateDialogParamW(app,MAKEINTRESOURCEW(PICK_COMMIT_DIALOG),h,destinationProc,(LPARAM)&only);
        if(!dialog)return 304;
        set(dialog,QUERY,L"fix/merge-parent");
        ShowWindow(dialog,SW_SHOWNOACTIVATE);
        if(only.request.value("mainline",0)!=1)return 306;
        setParentChoice(dialog,only.request,2);
        if(only.request.value("mainline",0)!=2 || text(dialog,PICK_PARENT)!=L"第 2 个父提交")return 307;
        RECT note{},parent{},overlap{};
        GetWindowRect(GetDlgItem(dialog,INFO),&note);GetWindowRect(GetDlgItem(dialog,PICK_PARENT),&parent);
        if(!IsWindowVisible(GetDlgItem(dialog,PICK_START)) || !IsWindowVisible(GetDlgItem(dialog,PICK_PARENT)) ||
           IsWindowVisible(GetDlgItem(dialog,PICKER_LIST)) || IntersectRect(&overlap,&note,&parent) ||
           send(dialog,PICK_START,LB_GETCOUNT)!=1 || send(dialog,PICK_START,LB_GETCURSEL)!=0 ||
           !IsWindowEnabled(GetDlgItem(dialog,IDOK)) || !snapshot(dialog,L"pick-new-parent"))return 305;
        DestroyWindow(dialog);
    }
    for(bool create:{true,false})for(bool cancel:{true,false}) {
        MergeDriver driver{-1,cancel,GetTickCount64()+10000,true,create};
        if(!SetPropW(h,L"MergeDriver",&driver) || !SetTimer(h,88,40,MergeDriver::tick))return 288;
        SendMessageW(h,WM_COMMAND,LOG_PICK,0);
        bool done=settle();
        KillTimer(h,88);RemovePropW(h,L"MergeDriver");
        auto state=mygh::local(folder,{{"op","changes"}});
        if(!done || driver.step!=2 || !state.value("ok",false) || state.at("version")!=desktop.version ||
           !state.at("rows").empty() || desktop.version.at("branch")!="main")return 289;
        if(cancel && (before!=desktop.version || !localView.mergeOffer() || rows.size()!=1))return 290;
        if(create) {
            if(before!=desktop.version || state.at("branchTips").contains("backport/issue-42")==cancel)return 300;
            if(!cancel) {
                desktop.compareHistory(h,"origin/incoming",true,true);
                if(!settle() || !localView.mergeOffer() || rows.size()!=1)return 301;
            }
        }
    }
    if(localLog || localView.comparing() || desktop.version.at("head")==before.at("head") ||
       !rows.empty() || text(h,STATUS).find(L"已拣选到 main")==std::wstring::npos)return 291;
    return 0;
}
