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
    desktop.open(h,night?"update-dark":"update-light");
    check(settle() && localMode && !localLog && rows.empty() && desktop.version.at("branch")=="topic/navigation",__LINE__);
    auto before=desktop.version;
    auto tip=desktop.trackingTips.at("origin/trunk");
    set(h,LOCAL_SUMMARY,L"保留当前分支的草稿");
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
        check(driver.seen && text(h,LOCAL_SUMMARY)==L"保留当前分支的草稿",__LINE__);
        if(cancel)check(desktop.version==before && rows.empty(),__LINE__);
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
    SendMessageW(h,WM_COMMAND,BRANCH_UPDATE,0);
    check(settle() && desktop.version==after && text(h,STATUS).find(L"已经包含")!=std::wstring::npos,__LINE__);
    set(h,LOCAL_SUMMARY,L"");
}
