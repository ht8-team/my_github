// Open the pending list on a different commit from the selected history row.
// Only the transport is substituted. The modal, Git refs and lookups are real.
struct PendingTagDriver {
    bool cancel,done=false,switched=false;
    ULONGLONG deadline=GetTickCount64()+12000;
    static void check(bool ok,int line) {
        if(!ok) {
            std::cerr<<"Pending tags failed at "<<line<<", reminders="<<localView.pendingTags.size()
                     <<", tracked="<<desktop.pendingTagTargets().size()<<", checkout="<<desktop.checkout.is_object()<<std::endl;
            std::exit(471);
        }
    }
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<PendingTagDriver*>(GetPropW(owner,L"PendingTagTest"));
        if(!self || self->done)return;
        check(GetTickCount64()<self->deadline,__LINE__);
        auto h=GetWindow(owner,GW_ENABLEDPOPUP);
        if(!h || h==owner || !IsWindowVisible(h) || !GetDlgItem(h,TAG_CHOICE))return;
        check(send(h,TAG_CHOICE,CB_GETCOUNT)==2 && IsWindowVisible(GetDlgItem(h,TAG_CHOICE)),__LINE__);
        if(self->cancel && !self->switched) {
            self->switched=true;
            send(h,TAG_CHOICE,CB_SETCURSEL,1);
            SendMessageW(h,WM_COMMAND,MAKEWPARAM(TAG_CHOICE,CBN_SELCHANGE),LPARAM(GetDlgItem(h,TAG_CHOICE)));
            check(!IsWindowEnabled(GetDlgItem(h,IDOK)),__LINE__);return;
        }
        if(!IsWindowEnabled(GetDlgItem(h,IDOK)))return;
        self->done=true;
        auto detail=text(h,TAG_DETAILS);
        auto sha=wide(rows.at(self->cancel?0:1).value("sha",""));
        check(GetFocus()==GetDlgItem(h,IDCANCEL) && text(h,ROUTE_TITLE).find(L"@lin-demo")!=std::wstring::npos &&
            detail.find(sha)!=std::wstring::npos && detail.find(L"待发布到 origin")!=std::wstring::npos &&
            detail.find(self->cancel?L"v1.0.0":L"preview/1")!=std::wstring::npos &&
            snapshot(h,self->cancel?L"tag-pending-annotation":L"tag-pending-publish"),__LINE__);
        send(h,self->cancel?IDCANCEL:IDOK,BM_CLICK);
    }
    void run(HWND h) {
        SendMessageW(h,WM_COMMAND,MENU_REPO,0);
        int index=0;
        for(const auto& entry:menuPane.entries){if(entry.command==TAG_PENDING)break;++index;}
        check(menuPane.selectable(index) && menuPane.entries.at(index).title.find(L"(2)")!=std::wstring::npos,__LINE__);
        menuPane.select(index);
        if(cancel)check(snapshot(h,L"tag-pending-menu"),__LINE__);
        check(SetPropW(h,L"PendingTagTest",this) && SetTimer(h,279,40,tick),__LINE__);
        send(h,MENU_PANE,WM_KEYDOWN,VK_RETURN);
        KillTimer(h,279);RemovePropW(h,L"PendingTagTest");
        check(done && !desktop.task.valid() && desktop.cursor==0,__LINE__);
    }
};
void pendingTagsWindows(HWND h,const auto& wait) {
    auto check=PendingTagDriver::check;
    auto sha=rows.at(1).value("sha","");
    check(localView.pendingTags.size()==1 && localView.pendingTags.contains("v1.0.0") &&
        desktop.pendingTagTargets().size()==1 && rows.at(1).at("onOrigin")==true,__LINE__);
    auto create=[&](const char* name) {
        desktop.start(h,{{"op","createTag"},{"version",desktop.version},{"name",name},{"sha",sha},
            {"message",""},{"confirmed",true}});
        check(wait() && localView.pendingTags.contains(name) && desktop.canPublishPending(),__LINE__);
        return localView.pendingTags.at(name);
    };
    auto light=create("preview/1");
    auto tags=localView.commitTags(rows.at(1));
    check(tags && tags->size()==2 && localView.pendingCount(*tags)==1 &&
        ListTips::describe(ITEMS,1).find(L"preview/1    ↑ 待发布")!=std::wstring::npos &&
        snapshot(h,L"tag-pending-history"),__LINE__);
    fixturePushRequest=nullptr;fixturePushResponse={{"ok",true}};
    PendingTagDriver{true}.run(h);
    check(fixturePushRequest.is_null() && localView.pendingTags.size()==2,__LINE__);
    PendingTagDriver{false}.run(h);
    check(fixturePushRequest.at("target")==light.at("target") && fixturePushRequest.at("name")=="preview/1" &&
        fixturePushRequest.at("confirmedId")=="101" && fixturePushRequest.at("tagCheckout")==desktop.checkout &&
        fixturePushRequest.at("confirmed")==true && localView.pendingTags.size()==1 &&
        !desktop.pendingTagTargets().contains("preview/1") && localView.tagNames.contains("preview/1"),__LINE__);
    fixturePushRequest=nullptr;fixturePushResponse=nullptr;
    auto another=create("preview/2");
    fetching.simulate=true;
    SendMessageW(h,WM_COMMAND,GIT_FETCH,0);
    check(fetching.current() && fetching.job->query.at("pendingTags")==desktop.pendingTagTargets(),__LINE__);
    auto status=mygh::local(desktop.path,{{"op","syncStatus"}});
    fetching.response.set_value({{"ok",true},{"status",status},{"confirmedTags",{{"preview/2",another.at("target")}}}});
    fetching.poll(h);fetching.simulate=false;
    check(!fetching.job && wait() && localView.pendingTags.size()==1 && localView.pendingTags.contains("v1.0.0") &&
        localView.tagNames.contains("preview/2") && desktop.pendingTagTargets().size()==1,__LINE__);
    for(auto tag:{light,another}) {
        tag.update({{"op","deleteTag"},{"version",desktop.version},{"confirmed",true}});
        desktop.start(h,tag);
        check(wait() && !localView.tagNames.contains(tag.value("name","")),__LINE__);
    }
    check(desktop.cursor==0 && localView.tagNames.size()==2 && localView.pendingTags.size()==1,__LINE__);
    std::cout<<"PASS pending tags: known commit, menu selection, cancel, single publish and fetch reconciliation"<<std::endl;
}
