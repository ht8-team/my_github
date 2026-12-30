// Real commit, repository bindings, modal confirmation and worker preflight.
// The fixture intercepts only the final network request for the fictional repo.
struct CommitPushDriver {
    enum Action {Cancel,Local,Push};
    Action action;
    bool seen=false;
    ULONGLONG deadline=GetTickCount64()+12000;
    static void check(bool ok,int line) {
        if(!ok) {
            std::cerr<<"Commit push failed at "<<line<<" request: "<<fixturePushRequest.dump()<<std::endl;
            std::exit(246);
        }
    }
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<CommitPushDriver*>(GetPropW(owner,L"CommitPushDriver"));
        if(!self)return;
        check(GetTickCount64()<self->deadline,__LINE__);
        auto h=GetWindow(owner,GW_ENABLEDPOPUP);
        if(!h || h==owner || !IsWindowVisible(h) || !GetDlgItem(h,COMMIT_PUSH))return;
        bool empty=desktop.emptyCommit();
        check(IsWindowVisible(GetDlgItem(h,COMMIT_PUSH)) && IsDlgButtonChecked(h,COMMIT_PUSH)==BST_CHECKED &&
            text(h,COMMIT_PUSH).find(L"SOCKS5")!=std::wstring::npos &&
            text(h,COMMIT_DESTINATION)==L"octo-lab/notes    →    origin/trunk" &&
            text(h,IDOK)==(empty?L"空提交并推送":L"提交并推送") &&
            text(h,INFO).find(displayCount(1+desktop.origin.value("ahead",0))+L" 个提交")!=std::wstring::npos,__LINE__);
        RECT dest{},info{},button{},sign{};
        GetWindowRect(GetDlgItem(h,COMMIT_DESTINATION),&dest);
        GetWindowRect(GetDlgItem(h,INFO),&info);GetWindowRect(GetDlgItem(h,IDOK),&button);
        GetWindowRect(GetDlgItem(h,SIGN_ENABLED),&sign);
        check(sign.bottom<=dest.top && dest.bottom<=info.top && info.bottom<=button.top,__LINE__);
        if(self->action==Cancel) {
            RECT email{},privacy{},off{};
            GetWindowRect(GetDlgItem(h,AUTHOR_EMAIL),&email);
            GetWindowRect(GetDlgItem(h,COMMIT_NOREPLY),&privacy);
            GetWindowRect(GetDlgItem(h,COMMIT_SIGN_OFF),&off);
            check(IsWindowVisible(GetDlgItem(h,COMMIT_NOREPLY)) && email.bottom<=privacy.top &&
                privacy.bottom<=off.top && off.bottom<=sign.top && snapshot(h,L"commit-push-confirm"),__LINE__);
            auto notice=text(h,INFO);
            set(h,AUTHOR_EMAIL,L"102+cloud-demo@users.noreply.github.com");
            check(IsWindowVisible(GetDlgItem(h,COMMIT_EMAIL_WARNING)) && text(h,INFO)==notice &&
                IsDlgButtonChecked(h,COMMIT_PUSH)==BST_CHECKED && snapshot(h,L"commit-address-push"),__LINE__);
        }
        if(self->action==Local) {
            send(h,COMMIT_PUSH,BM_CLICK);
            check(text(h,IDOK)==L"确认提交" && !IsWindowEnabled(GetDlgItem(h,COMMIT_DESTINATION)) &&
                text(h,INFO).find(L"本次仅提交到本地")!=std::wstring::npos && snapshot(h,L"commit-push-local"),__LINE__);
        }
        self->seen=true;
        send(h,self->action==Cancel?IDCANCEL:IDOK,BM_CLICK);
    }
    void run(HWND h) {
        check(SetPropW(h,L"CommitPushDriver",this) && SetTimer(h,192,40,tick),__LINE__);
        send(h,LOCAL_COMMIT,BM_CLICK);
        KillTimer(h,192);RemovePropW(h,L"CommitPushDriver");
        check(seen,__LINE__);
    }
};
void commitPushWindows(HWND h,bool night,const auto& settle) {
    // Account switching later tests a never-opened profile. Give this real
    // DPAPI round trip its own directory under the disposable test root.
    struct SettingsScope {
        std::filesystem::path saved=fixtureSettings;
        ~SettingsScope(){fixtureSettings=saved;}
    } storage;
    fixtureSettings=storage.saved/L"commit-push";
    using Driver=CommitPushDriver;
    auto check=Driver::check;
    auto root=utfPath(std::filesystem::absolute(night?"push-after-dark":"push-after-light"));
    desktop.open(h,root);
    check(settle() && selected==0 && desktop.canConfigurePush() && !desktop.pushPreference() &&
        desktop.syncBranch()=="trunk" && desktop.origin.at("ahead")==1 && localView.selection==1,__LINE__);
    auto original=desktop.version;
    auto tip=desktop.trackingTips.at("origin/trunk");
    auto persist=[&](bool on) {
        repositories::Library::update(recentFolder(),recentOwner(),[&](auto& list){
            list.remember(root,desktop.origin);
            list.setPushAfterCommit(root,"octo-lab/notes",desktop.checkout,on);
        });
    };
    set(h,LOCAL_SUMMARY,L"补充使用说明");
    desktop.toggleCommitOption(h,COMMIT_PUSH);
    check(desktop.pushEnabled() && localView.pushAfterCommit && text(h,LOCAL_COMMIT).find(L"并推送")!=std::wstring::npos &&
        snapshot(h,L"commit-push"),__LINE__);
    auto menu=commitOptionsMenu(desktop.canConfigurePush(),desktop.pushPreference());
    check(GetMenuState(menu,COMMIT_PUSH,MF_BYCOMMAND)&MF_CHECKED,__LINE__);DestroyMenu(menu);
    auto plan=desktop.commitPushJob();
    check(plan && plan->account.at("id")=="101" && plan->query.at("reviewedTip")==tip,__LINE__);
    selected=1;check(!desktop.sameCommitPush(*plan),__LINE__);selected=0;
    desktop.origin["behind"]=1;check(!desktop.pushEnabled(),__LINE__);desktop.origin["behind"]=0;
    auto previous=desktop.checkout;
    desktop.checkout["directory"]={2,3,4};check(!desktop.pushPreference(),__LINE__);desktop.checkout=previous;
    send(h,LOG_AMEND,BM_CLICK);
    check(!localView.amendSha.empty() && !desktop.canConfigurePush() && !desktop.commitPushJob(),__LINE__);
    send(h,LOG_AMEND,BM_CLICK);
    check(desktop.sameCommitPush(*plan),__LINE__);
    fixturePushRequest=nullptr;
    persist(true);
    Driver{Driver::Cancel}.run(h);
    check(!desktop.task.valid() && !desktop.pendingCommitPush && desktop.version==original &&
        text(h,LOCAL_SUMMARY)==L"补充使用说明",__LINE__);
    Driver{Driver::Local}.run(h);
    check(!desktop.pendingCommitPush && settle() && desktop.version!=original && rows.empty() &&
        fixturePushRequest.is_null() && desktop.pushPreference(),__LINE__);
    auto marker=[&](const wchar_t* title) {
        auto before=desktop.version;
        desktop.toggleCommitOption(h,COMMIT_ALLOW_EMPTY);
        set(h,LOCAL_SUMMARY,title);
        Driver{Driver::Push}.run(h);
        check(desktop.pendingCommitPush && settle() && !desktop.pendingCommitPush &&
            desktop.version.at("head")!=before.at("head") && desktop.draft(h).empty(),__LINE__);
    };
    fixturePushResponse={{"ok",false},{"error","测试远程拒绝"}};
    marker(L"记录本地基线");
    check(fixturePushRequest.at("reviewedTip")==tip && fixturePushRequest.at("version")==desktop.version &&
        fixturePushRequest.at("originBranch")=="trunk" && fixturePushRequest.at("localBranch")=="local" &&
        fixturePushRequest.at("confirmedId")=="101" && fixturePushRequest.at("commitCheckout")==desktop.checkout &&
        text(h,STATUS).find(L"测试远程拒绝")!=std::wstring::npos && snapshot(h,L"commit-push-rejected"),__LINE__);
    fixturePushRequest=nullptr;
    plan->query["committedHead"]=original.at("head");
    check(!plan->transfer().value("ok",false) && fixturePushRequest.is_null(),__LINE__);
    persist(false);
    marker(L"其他窗口已关闭推送");
    check(fixturePushRequest.is_null() && text(h,STATUS).find(L"推送选项已变化")!=std::wstring::npos,__LINE__);
    persist(true);
    fixturePushResponse={{"ok",true}};
    marker(L"完成校验");
    check(fixturePushRequest.at("version")==desktop.version &&
        text(h,STATUS).find(L"已推送到 origin/trunk")!=std::wstring::npos,__LINE__);
    desktop.toggleCommitOption(h,COMMIT_PUSH);persist(false);
    check(!desktop.pushPreference() && !localView.pushAfterCommit,__LINE__);
    fixturePushRequest=nullptr;fixturePushResponse=nullptr;
    std::cout<<"PASS commit push: destination, profile, consent, local only, stale HEAD, opt-out and remote rejection"<<std::endl;
}
