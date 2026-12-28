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
