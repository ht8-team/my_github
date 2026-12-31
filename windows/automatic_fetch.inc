// A timer tick never opens Git or the vault. Only the current, opted-in
// checkout can schedule a transfer. Manual and automatic attempts share the
// same cooldown, including failures and cancellations.
struct AutomaticFetch {
    std::optional<FetchProgress::Target> watching;
    ULONGLONG nextCheck=0,ready=0;
    static constexpr ULONGLONG initialDelay=30000;
    void poll(HWND h) {
        auto now=GetTickCount64();
        if(now<nextCheck)return;
        nextCheck=now+1000;
        check(h,now,std::time(nullptr),GetForegroundWindow()==h);
    }
    void check(HWND h,ULONGLONG now,long long wall,bool foreground) {
        if(!localMode || !desktop.checkout.is_object() || !desktop.origin.contains("repo") ||
           (selected>=0 && accounts.at(selected).contains("sshRepo")) ||
           !repoLibrary.automatic(desktop.path,desktop.origin.value("repo",""),desktop.checkout)) {
            watching.reset();return;
        }
        FetchProgress::Target current{recentOwner(),desktop.path,desktop.origin.value("repo","")};
        if(!watching || *watching!=current) {
            watching=std::move(current);
            ready=now+initialDelay;
            return;
        }
        if(!foreground || now<ready || !IsWindowVisible(h) || !FocusRefresh::available(h) ||
           focusRefresh.pending || focusRefresh.worker.valid() || fetchNotice.visible() || historyNotice.visible() ||
           localView.stash || localView.merging() || desktop.hasPausedRebase() || localView.detached ||
           !desktop.pendingPath.empty() || (localLog && rows.size()>mygh::historyRestoreLimit))return;
        auto deadline=fetching.nextAttempt.find(current);
        if(deadline!=fetching.nextAttempt.end() && now<deadline->second)return;
        if(localView.lastFetched>0 && wall-localView.lastFetched<3600)return;
        GitJob source;
        source.path=desktop.path;
        if(selected>=0)source.account=accounts.at(selected);
        source.query={{"op","fetch"},{"repo",desktop.origin.at("repo")},{"version",desktop.version},
                      {"scheduledCheckout",desktop.checkout}};
        fetching.begin(h,source);
    }
} automaticFetch;
