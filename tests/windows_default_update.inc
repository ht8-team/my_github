struct DefaultUpdateDriver {
    bool night,parent,cancel,seen=false;
    ULONGLONG deadline=GetTickCount64()+12000;
    static void check(bool ok,int line) {
        if(ok)return;
        std::cerr<<"Default update failed at "<<line<<" operation="<<desktop.operation
                 <<" source="<<desktop.updateSource.dump()<<" status="<<toUtf8(text(GetActiveWindow(),STATUS))<<std::endl;
        std::exit(434);
    }
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<DefaultUpdateDriver*>(GetPropW(owner,L"DefaultUpdate"));
        if(!self || self->seen)return;
        check(GetTickCount64()<self->deadline,__LINE__);
        auto dlg=GetWindow(owner,GW_ENABLEDPOPUP);
        if(!dlg || dlg==owner || !IsWindowVisible(dlg) || !GetDlgItem(dlg,SYNC_FROM))return;
        self->seen=true;
        check(GetFocus()==GetDlgItem(dlg,IDCANCEL) && text(dlg,SYNC_TO)==L"topic/navigation",__LINE__);
        if(self->parent) {
            check(text(dlg,SYNC_FROM)==L"studio/parent:trunk" && text(dlg,IDOK)==L"抓取并预览" &&
                  !text(dlg,ROUTE_TITLE).empty() && snapshot(dlg,L"default-parent"),__LINE__);
        } else {
            check(text(dlg,SYNC_FROM)==(self->night?L"origin/trunk":L"stable") &&
                  text(dlg,MERGE_NOTE).find(self->night?L"上次抓取":L"跟踪 origin/trunk")!=std::wstring::npos &&
                  text(dlg,ROUTE_TITLE).find(L"1 个提交")!=std::wstring::npos,__LINE__);
            if(self->night) {
                check(!text(dlg,SUBJECT_INPUT).empty() && text(dlg,IDOK)==L"合并并更新",__LINE__);
                set(dlg,AUTHOR_NAME,L"Lin Chen");set(dlg,AUTHOR_EMAIL,L"fixture@example.invalid");
            } else check(!GetDlgItem(dlg,SUBJECT_INPUT) && text(dlg,IDOK)==L"快进更新",__LINE__);
            if(self->cancel)check(snapshot(dlg,L"default-update"),__LINE__);
        }
        send(dlg,self->cancel?IDCANCEL:IDOK,BM_CLICK);
    }
};
void defaultUpdateWindows(HWND h,bool night,auto& settle) {
    auto check=DefaultUpdateDriver::check;
    desktop.open(h,utfPath(std::filesystem::absolute(night?"update-dark":"update-light")));
    check(settle() && localMode && !localLog && rows.empty() && desktop.version.at("branch")=="topic/navigation",__LINE__);
    check(desktop.checkout.is_object(),__LINE__);
    auto before=desktop.version;
    auto tip=desktop.trackingTips.at("origin/trunk");
    set(h,LOCAL_SUMMARY,L"保留当前分支的草稿");
    set(h,LOCAL_BODY,L"更新之后继续编辑这段说明。");
    auto draft=desktop.draft(h);
    auto source=night?L"origin/trunk":L"stable";
    auto run=[&](bool parent,bool cancel) {
        auto menu=menuEntries(h,MENU_BRANCH);
        check(std::any_of(menu.begin(),menu.end(),[&](const auto& e) {
            return e.command==BRANCH_UPDATE && e.enabled && e.shortcut==L"Ctrl+Shift+U" &&
                e.title.find(parent?L"studio/parent:trunk":night?L"origin/trunk":L"stable")!=std::wstring::npos;
        }),__LINE__);
        DefaultUpdateDriver driver{night,parent,cancel};
        check(SetPropW(h,L"DefaultUpdate",&driver) && SetTimer(h,208,40,DefaultUpdateDriver::tick),__LINE__);
        SendMessageW(h,WM_COMMAND,BRANCH_UPDATE,0);
        check(settle(),__LINE__);
        KillTimer(h,208);RemovePropW(h,L"DefaultUpdate");
        check(driver.seen && desktop.draft(h)==draft && text(h,LOCAL_SUMMARY)==L"保留当前分支的草稿",__LINE__);
        if(cancel)check(desktop.version==before && rows.empty() && mergeBannerHidden(h),__LINE__);
    };
    Json parent={{"repo","studio/parent"},{"branch","trunk"},{"originId","101"},{"id","202"}};
    repoLibrary.setParent(desktop.path,"example/testing",nullptr,parent);
    run(true,true);
    repoLibrary.setParent(desktop.path,"example/testing",parent,nullptr);
    run(false,true);
    run(false,false);
    check(desktop.version.at("head")!=before.at("head") && desktop.version.at("branch")==before.at("branch") &&
          rows.empty() && desktop.trackingTips.at("origin/trunk")==tip,__LINE__);
    auto after=desktop.version;
    check(mergeBanner(h,source) && snapshot(h,L"default-update-success"),__LINE__);
    SetFocus(GetDlgItem(h,HISTORY_DISMISS));
    check((send(h,HISTORY_DISMISS,WM_GETDLGCODE,VK_ESCAPE)&DLGC_WANTMESSAGE)!=0,__LINE__);
    send(h,HISTORY_DISMISS,WM_KEYDOWN,VK_ESCAPE);
    check(mergeBannerHidden(h) && desktop.draft(h)==draft && desktop.version==after,__LINE__);
    SendMessageW(h,WM_COMMAND,BRANCH_UPDATE,0);
    check(settle() && desktop.version==after && text(h,STATUS).find(L"已经包含")!=std::wstring::npos &&
          desktop.draft(h)==draft && rows.empty() && desktop.trackingTips.at("origin/trunk")==tip &&
          mergeBanner(h,source,true) && snapshot(h,L"branch-current"),__LINE__);
    send(h,HISTORY_DISMISS,BM_CLICK);
    check(mergeBannerHidden(h) && desktop.draft(h)==draft && desktop.version==after,__LINE__);
    const std::string longRef="release/desktop/redesign/windows/preview/toolbar/keyboard-navigation-and-accessibility/review-2027";
    auto invalid=desktop.checkout;invalid["directory"]="replaced";
    auto blocked=mygh::local(desktop.path,{{"op","mergePreview"},{"target",longRef},{"version",after},{"branchCheckout",invalid}});
    check(!blocked.value("ok",false) && blocked.value("error","").find("工作树已变化")!=std::string::npos,__LINE__);
    desktop.start(h,{{"op","mergePreview"},{"target",longRef},{"version",after}});
    check(settle() && mergeBanner(h,wide(longRef),true),__LINE__);
    RECT rect{};GetWindowRect(h,&rect);
    SetWindowPos(h,nullptr,0,0,840,560,SWP_NOMOVE|SWP_NOZORDER);
    check(snapshot(h,L"branch-current-long"),__LINE__);
    SetFocus(GetDlgItem(h,HISTORY_DISMISS));
    check((send(h,HISTORY_DISMISS,WM_GETDLGCODE,VK_F1)&DLGC_WANTMESSAGE)!=0,__LINE__);
    send(h,HISTORY_DISMISS,WM_KEYDOWN,VK_F1);
    check(listTips.visible && listTips.list==GetDlgItem(h,HISTORY_NOTICE) &&
          listTips.content.find(wide(longRef))!=std::wstring::npos &&
          listTips.content.find(wide(after.value("head","")))!=std::wstring::npos,__LINE__);
    send(h,HISTORY_DISMISS,WM_KEYDOWN,VK_ESCAPE);
    check(!listTips.visible && mergeBannerHidden(h) && desktop.draft(h)==draft && desktop.version==after,__LINE__);
    SetWindowPos(h,nullptr,0,0,rect.right-rect.left,rect.bottom-rect.top,SWP_NOMOVE|SWP_NOZORDER);
    set(h,LOCAL_SUMMARY,L"");set(h,LOCAL_BODY,L"");
    std::cout<<"PASS native default branch update, cancellation, current branch banner and draft preservation"<<std::endl;
}
