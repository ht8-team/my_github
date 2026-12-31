// Exercise the native modal from the toolbar. A second dialog must confirm
// the exact reviewed tip before any Git transport is started.
struct SyncPreviewDriver {
    bool incoming,diverged;
    int step=0;
    bool locating=false;
    std::string reviewed;
    ULONGLONG deadline=GetTickCount64()+15000;
    static void require(bool ok,int line) {
        if(!ok){std::cerr<<"Sync preview failed at line "<<line<<std::endl;std::exit(426);}
    }
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<SyncPreviewDriver*>(GetPropW(owner,L"SyncPreview"));
        if(!self)return;
        require(GetTickCount64()<self->deadline,__LINE__);
        // The nested file locator pumps this timer too. Its popup has neither
        // the preview controls nor the final transport confirmation.
        if(self->locating)return;
        auto h=GetWindow(owner,GW_ENABLEDPOPUP);
        if(!h || h==owner || !IsWindowVisible(h) || !IsWindowEnabled(h))return;
        auto& step=self->step;
        bool incoming=self->incoming;
        if(GetDlgItem(h,SYNC_FROM)) {
            auto job=reinterpret_cast<GitJob*>(GetWindowLongPtrW(h,DWLP_USER));
            require(step==4 && !self->diverged && job && !job->task.valid() &&
                job->query.value("reviewedTip","")==self->reviewed && job->query.at("originBranch")=="trunk" &&
                job->query.at("op")==(incoming?"pull":"push") && job->account.at("id")=="101" &&
                text(h,INFO).find(wide(self->reviewed))!=std::wstring::npos,__LINE__);
            require(snapshot(h,incoming?L"sync-files-pull-confirm":L"sync-files-push-confirm"),__LINE__);
            ++step;send(h,IDCANCEL,BM_CLICK);return;
        }
        require(GetDlgItem(h,PR_BASE) && !IsWindowVisible(GetDlgItem(h,PR_BASE)),__LINE__);
        auto view=reinterpret_cast<PullPreview*>(GetWindowLongPtrW(h,DWLP_USER));
        if(!view || view->task.valid())return;
        bool other=step==1;
        int active=(incoming!=other)?SYNC_INCOMING:SYNC_OUTGOING;
        require(view->syncing && view->source=="trunk" && view->incoming==(incoming!=other) &&
            IsDlgButtonChecked(h,active)==BST_CHECKED && !view->canCreate() && view->url.empty(),__LINE__);
        if(step==0) {
            self->reviewed=view->reviewedTip;
            require(self->reviewed.size()==40 && view->files.size()==(self->diverged?1:3) &&
                view->summary.at("commits")== (self->diverged?1:2) && IsWindowEnabled(GetDlgItem(h,IDOK)),__LINE__);
            if(self->diverged) {
                require(view->files.front().at("title")=="remote.cpp" && view->syncCommand()==SYNC_INCOMING &&
                    text(h,INFO).find(L"分叉")!=std::wstring::npos && snapshot(h,L"sync-files-diverged"),__LINE__);
            } else {
                previewFileWindows(h,*view,incoming);
                send(h,DIFF_OPTIONS,BM_CLICK);
                send(view->options.panel,DIFF_SPACE,WM_KEYDOWN,VK_F7);
                require(view->patch.reviewing && view->patch.review.edits.size()==2 && !view->options.open() &&
                        !view->verifying && !view->task.valid() && view->reviewedTip==self->reviewed,__LINE__);
                send(h,REVIEW_PREV,BM_CLICK);
                send(h,REVIEW_CLOSE,BM_CLICK);
                require(!view->patch.reviewing && view->reviewedTip==self->reviewed,__LINE__);
                require(view->syncCommand()==(incoming?GIT_PULL:GIT_PUSH) &&
                    view->files.front().at("title")=="src/workspace.cpp" && view->patch.lines.size()>4 &&
                    snapshot(h,incoming?L"sync-files-incoming":L"sync-files-outgoing"),__LINE__);
            }
            ++step;
            require(send(h,active,WM_GETDLGCODE,VK_RIGHT)&DLGC_WANTMESSAGE,__LINE__);
            send(h,active,WM_KEYDOWN,VK_RIGHT);return;
        }
        require(view->reviewedTip==self->reviewed,__LINE__);
        if(step==1) {
            if(self->diverged) {
                require(view->files.size()==1 && view->files.front().at("title")=="local.cpp" &&
                    view->summary.at("commits")==2 && view->syncCommand()==SYNC_OUTGOING,__LINE__);
                step=5;send(h,IDOK,BM_CLICK);return;
            }
            require(view->files.empty() && !view->syncCommand() && !IsWindowEnabled(GetDlgItem(h,IDOK)) &&
                view->summary.at("merge")=="empty",__LINE__);
            ++step;send(h,active,WM_KEYDOWN,VK_LEFT);return;
        }
        if(step==2) {
            ++step;
            self->locating=true;
            FileJumpDriver{L"tests/",L"jump-sync",2,incoming}.run(h);
            self->locating=false;return;
        }
        require(step==3 && view->index==2 && view->files.at(2).at("title")=="tests/workspace.cpp" &&
            view->syncCommand()==(incoming?GIT_PULL:GIT_PUSH),__LINE__);
        require(view->patch.bidi && IsWindowVisible(GetDlgItem(h,DIFF_NOTICE)) &&
            view->patch.lines.back().ending==PatchView::Ending::Missing,__LINE__);
        auto file=view->fileAt(2);
        require(file.valid() && file.available()==!incoming && !file.web.empty()==incoming,__LINE__);
        send(h,DIFF_NOTICE,BM_CLICK);
        require(view->patch.currentDirection==0 && view->syncCommand()==(incoming?GIT_PULL:GIT_PUSH) &&
                !view->task.valid() && !view->verifying,__LINE__);
        ++step;send(h,IDOK,BM_CLICK);
    }
};
void syncPreviewWindows(HWND h,bool incoming,bool diverged,const auto& settle) {
    auto check=SyncPreviewDriver::require;
    auto version=desktop.version;
    auto draft=text(h,LOCAL_SUMMARY);
    auto count=jobs.size();
    auto filter=localView.filters[prefs::pullDiff];
    check(canPreviewSync() && desktop.syncBranch()=="trunk" && selected==0,__LINE__);
    SyncPreviewDriver driver{incoming,diverged};
    SetActiveWindow(h);send(h,SYNC_MORE,BM_CLICK);
    check(syncPanel.open() && IsWindowVisible(GetDlgItem(syncPanel.panel,SYNC_PREVIEW)),__LINE__);
    check(SetPropW(h,L"SyncPreview",&driver) && SetTimer(h,197,40,SyncPreviewDriver::tick),__LINE__);
    send(syncPanel.panel,SYNC_PREVIEW,BM_CLICK);
    KillTimer(h,197);RemovePropW(h,L"SyncPreview");
    check(!syncPanel.open() && driver.step==5 && settle(),__LINE__);
    if(diverged) {
        check(localView.comparing() && localView.compareRemote && localView.compare=="origin/trunk" &&
              !localView.incoming && rows.size()==2,__LINE__);
        send(h,LOCAL_CHANGES,BM_CLICK);check(settle(),__LINE__);
    }
    check(desktop.version==version && selected==0 && text(h,LOCAL_SUMMARY)==draft && jobs.size()==count &&
        localView.filters[prefs::pullDiff]==filter && !std::filesystem::exists(std::filesystem::u8path(desktop.path)/".git"/"FETCH_HEAD"),__LINE__);
    std::cout<<"PASS sync preview: "<<(diverged?"diverged":incoming?"incoming":"outgoing")
             <<", keyboard direction, committed files and reviewed target"<<std::endl;
}
