struct AutomaticFetchDriver {
    bool initial,save,clicked=false;
    ULONGLONG deadline=GetTickCount64()+10000;
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<AutomaticFetchDriver*>(GetPropW(owner,L"AutomaticFetchDriver"));
        if(!self)return;
        auto check=TrackingSyncDriver::require;
        check(GetTickCount64()<self->deadline,__LINE__);
        auto h=GetWindow(owner,GW_ENABLEDPOPUP);
        if(!h || h==owner || !IsWindowVisible(h) || !GetDlgItem(h,ORIGIN_URL))return;
        auto form=reinterpret_cast<RepositorySettings*>(GetWindowLongPtrW(h,DWLP_USER));
        if(!form || form->task.valid())return;
        if(self->clicked || !form->origin.is_object())
            std::cerr<<"Automatic fetch options: "<<toUtf8(text(h,INFO))<<std::endl;
        check(!self->clicked && IsWindowVisible(GetDlgItem(h,ORIGIN_AUTO_FETCH)) &&
            IsDlgButtonChecked(h,ORIGIN_AUTO_FETCH)==(self->initial?BST_CHECKED:BST_UNCHECKED) &&
            text(h,ORIGIN_PREVIEW).find(L"SOCKS5")!=std::wstring::npos && !IsWindowEnabled(GetDlgItem(h,IDOK)),__LINE__);
        send(h,ORIGIN_AUTO_FETCH,BM_CLICK);
        check(form->automaticDirty() && IsWindowEnabled(GetDlgItem(h,IDOK)),__LINE__);
        auto url=text(h,ORIGIN_URL);
        set(h,ORIGIN_URL,L"other/project");
        check(!IsWindowVisible(GetDlgItem(h,ORIGIN_AUTO_FETCH)) && !form->automaticDirty() &&
            !IsWindowEnabled(GetDlgItem(h,IDOK)),__LINE__);
        set(h,ORIGIN_URL,url);
        form->page(h,RepositorySettings::Identity);
        check(!IsWindowVisible(GetDlgItem(h,ORIGIN_AUTO_FETCH)),__LINE__);
        form->page(h,RepositorySettings::Remote);
        check(form->automaticDirty() && IsWindowVisible(GetDlgItem(h,ORIGIN_AUTO_FETCH)) &&
            IsWindowEnabled(GetDlgItem(h,IDOK)),__LINE__);
        if(self->save && !self->initial)check(snapshot(h,L"automatic-fetch-settings"),__LINE__);
        self->clicked=true;send(h,self->save?IDOK:IDCANCEL,BM_CLICK);
    }
    void run(HWND h) {
        auto check=TrackingSyncDriver::require;
        check(SetPropW(h,L"AutomaticFetchDriver",this) && SetTimer(h,191,40,tick),__LINE__);
        SendMessageW(h,WM_COMMAND,REPOSITORY_SETTINGS,0);
        KillTimer(h,191);RemovePropW(h,L"AutomaticFetchDriver");
        check(clicked && repoLibrary.automatic(desktop.path,"octo-lab/orbit",desktop.checkout)==(save?!initial:initial) &&
            !fetching.job,__LINE__);
    }
};

void automaticFetchWindows(HWND h) {
    auto check=TrackingSyncDriver::require;
    auto original=repoLibrary;
    auto draft=desktop.draft(h);
    auto version=desktop.version;
    fetching.simulate=true;
    AutomaticFetchDriver{false,false}.run(h);
    check(repoLibrary==original,__LINE__);
    AutomaticFetchDriver{false,true}.run(h);
    SetFocus(GetDlgItem(h,ITEMS));
    AutomaticFetch timer;
    auto now=GetTickCount64(),due=now+AutomaticFetch::initialDelay;
    auto wall=std::time(nullptr);
    timer.check(h,now,wall,true);
    timer.check(h,due-1,wall,true);
    timer.check(h,due,wall,false);
    check(!fetching.job && timer.watching.has_value(),__LINE__);
    localView.lastFetched=wall-3599;
    timer.check(h,due,wall,true);
    check(!fetching.job,__LINE__);
    localView.lastFetched=0;
    auto real=desktop.checkout;
    desktop.checkout["admin"]={1,2,3};
    timer.check(h,due,wall,true);
    check(!timer.watching && !fetching.job,__LINE__);
    desktop.checkout=real;
    timer.check(h,now,wall,true);
    EnableWindow(h,FALSE);timer.check(h,due,wall,true);EnableWindow(h,TRUE);
    check(!fetching.job,__LINE__);
    timer.check(h,due,wall,true);
    check(fetching.current() && fetching.automatic() && fetching.job->account.at("id")=="101" &&
        fetching.job->account.at("mode")=="socks5" && fetching.job->query.at("op")=="fetch" &&
        fetching.job->query.at("scheduledCheckout")==real && desktop.draft(h)==draft &&
        text(h,RELOAD).starts_with(L"自动抓取") && snapshot(h,L"automatic-fetch"),__LINE__);
    auto job=fetching.job.get();
    timer.check(h,due+1000,wall,true);
    check(job==fetching.job.get(),__LINE__);
    send(h,SYNC_MORE,BM_CLICK);
    check(job->progress.cancel,__LINE__);
    fetching.response.set_value({{"ok",false}});fetching.poll(h);
    timer.check(h,due+2000,wall,true);
    check(!fetching.job && !fetchNotice.visible() && desktop.version==version && desktop.draft(h)==draft,__LINE__);
    AutomaticFetchDriver{true,true}.run(h);
    timer.check(h,due+FetchProgress::interval,wall+3600,true);
    check(!timer.watching && !fetching.job && repoLibrary==original,__LINE__);
    fetching.simulate=false;
    std::cout<<"PASS automatic fetch: settings, scope, delay, background, recent fetch, proxy, cancellation and cooldown"<<std::endl;
}
