// Start in a different repository. Neither the branch set nor the worktree
// path for the modal may come from the active workspace.
struct ListedTreeDriver {
    enum Mode {Missing,Preview,Create,Show,Clipped,Complete} mode;
    std::string source,active;
    int step=0;
    Json reviewed;
    ULONGLONG deadline=GetTickCount64()+18000;
    static void check(bool ok,int line) {
        if(!ok){std::cerr<<"Listed worktree failed at "<<line<<std::endl;std::exit(484);}
    }
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto s=reinterpret_cast<ListedTreeDriver*>(GetPropW(owner,L"ListedTree"));
        if(!s)return;
        auto h=pickerTestPopup(owner);
        auto require=[&](bool ok,int line) {
            if(!ok)std::cerr<<"Listed tree mode "<<s->mode<<" step "<<s->step<<" "
                <<toUtf8(text(h,INFO))<<" "<<toUtf8(text(owner,STATUS))<<std::endl;
            check(ok,line);
        };
        require(GetTickCount64()<s->deadline,__LINE__);
        if(!h || h==owner || !IsWindowVisible(h))return;
        if(GetDlgItem(h,PICKER_LIST)) {
            auto picker=reinterpret_cast<Picker*>(GetWindowLongPtrW(h,DWLP_USER));
            if(!s->step) {
                require(picker->repository() && desktop.path==s->active,__LINE__);
                set(h,QUERY,wide(s->source));
                int i=picker->selectedRow(h);
                require(size_t(i)<picker->entries.size() && picker->entries[i]==wide(s->source),__LINE__);
                ++s->step;
                if(s->mode==Preview || s->mode==Show) {
                    BYTE prior[256]{},keys[256]{};
                    keys[VK_CONTROL]=keys[s->mode==Show?VK_MENU:VK_SHIFT]=0x80;
                    require(GetKeyboardState(prior) && SetKeyboardState(keys),__LINE__);
                    send(h,QUERY,WM_KEYDOWN,'W');
                    require(SetKeyboardState(prior),__LINE__);
                } else SendMessageW(h,WM_COMMAND,s->mode==Clipped?WORKTREE_PICK:TREE_NEW,0);
                return;
            }
            require((s->mode==Show || s->mode==Clipped) && s->step==1 && picker->trees() && desktop.path==s->source &&
                picker->entries.size()==2 && picker->current==picker->selectedRow(h) &&
                desktop.version.at("branch")=="trunk" && desktop.staged==1,__LINE__);
            set(h,QUERY,L"preview/sidebar");
            require(send(h,PICKER_LIST,LB_GETCOUNT)==1 && picker->selectedRow(h)!=picker->current,__LINE__);
            if(s->mode==Clipped) {
                MONITORINFO monitor{sizeof monitor};
                RECT button{},panel{},body{};
                GetWindowRect(GetDlgItem(owner,WORKTREE_PICK),&button);
                GetWindowRect(h,&panel);GetClientRect(owner,&body);
                MapWindowPoints(owner,nullptr,reinterpret_cast<POINT*>(&body),2);
                require(GetMonitorInfoW(MonitorFromWindow(owner,MONITOR_DEFAULTTONEAREST),&monitor) &&
                    body.bottom>monitor.rcWork.bottom && panel.bottom==monitor.rcWork.bottom &&
                    panel.top==button.bottom && panel.left==button.left,__LINE__);
                for(auto shade:{picker->foldout.left,picker->foldout.right}) {
                    RECT r{};
                    require(shade && GetWindowRect(shade,&r) && r.top==panel.top && r.bottom==panel.bottom,__LINE__);
                }
            } else require(snapshot(owner,L"foldout-listed-worktrees"),__LINE__);
            ++s->step;SendMessageW(h,WM_COMMAND,IDCANCEL,0);return;
        }
        if(!GetDlgItem(h,TREE_BRANCHES))return;
        auto form=reinterpret_cast<WorktreeForm*>(GetWindowLongPtrW(h,DWLP_USER));
        if(!form || form->writing || form->pending || form->task.valid())return;
        bool ready=IsWindowEnabled(GetDlgItem(h,IDOK))!=FALSE;
        require(form->listed && form->folder==s->source && desktop.path==s->active &&
                text(owner,LOCAL_SUMMARY)==L"原仓库草稿" && text(h,TREE_SOURCE).ends_with(wide(s->source)),__LINE__);
        if(s->mode==Missing) {
            require(!ready && form->error && !IsWindowEnabled(GetDlgItem(h,TREE_BRANCHES)) &&
                !IsWindowEnabled(GetDlgItem(h,REPO_NAME)) && text(h,IDCANCEL)==L"关闭",__LINE__);
            ++s->step;send(h,IDCANCEL,BM_CLICK);return;
        }
        auto parent=std::filesystem::u8path(s->source).parent_path().wstring();
        auto edit=GetDlgItem(h,NEW_BRANCH),list=GetDlgItem(h,HINT_LIST);
        auto visible=[&]{return IsWindowVisible(list)!=FALSE;};
        auto key=[&](int k) {
            require(send(h,NEW_BRANCH,WM_GETDLGCODE,k)&DLGC_WANTMESSAGE,__LINE__);
            send(h,NEW_BRANCH,WM_KEYDOWN,k,1);
            if(k==VK_TAB || k==VK_RETURN || k==VK_ESCAPE)send(h,NEW_BRANCH,WM_CHAR,k,1);
            send(h,NEW_BRANCH,WM_KEYUP,k,1);
        };
        if(s->mode==Complete) {
            if(s->step==1) {
                send(h,TREE_BRANCHES,BM_CLICK);
                int count=int(send(h,HINT_LIST,LB_GETCOUNT));
                RECT frame{},ok{};
                GetWindowRect(list,&frame);GetWindowRect(GetDlgItem(h,IDOK),&ok);
                require(visible() && GetFocus()==edit && count>64 && frame.bottom<ok.top &&
                    !IsWindowVisible(GetDlgItem(h,REPO_LOCATION)) && snapshot(h,L"worktree-branches-all"),__LINE__);
                require(exerciseBranchScroll(h),__LINE__);
                key(VK_NEXT);require(send(h,HINT_LIST,LB_GETCURSEL)>0,__LINE__);
                key(VK_PRIOR);key(VK_UP);
                require(send(h,HINT_LIST,LB_GETCURSEL)==count-1 && send(h,HINT_LIST,LB_GETTOPINDEX)>0,__LINE__);
                key(VK_ESCAPE);require(!visible() && text(h,NEW_BRANCH).empty() && GetFocus()==edit,__LINE__);
                set(h,NEW_BRANCH,L"contrast-review");
                require(visible() && send(h,HINT_LIST,LB_GETCOUNT)==1,__LINE__);
                key(VK_F1);
                require(form->hints.tip.visible && GetFocus()==edit &&
                    form->hints.tip.content.find(L"settings/large-screen/header")!=std::wstring::npos,__LINE__);
                set(h,NEW_BRANCH,L"no-such-reference");
                require(!visible() && !form->hints.tip.visible,__LINE__);
                key(VK_DOWN);require(visible() && send(h,HINT_LIST,LB_GETCOUNT)==count,__LINE__);
                send(h,NEW_BRANCH,WM_IME_STARTCOMPOSITION);
                set(h,NEW_BRANCH,L"tly");
                require(!visible(),__LINE__);
                send(h,NEW_BRANCH,WM_IME_ENDCOMPOSITION);
                require(visible() && send(h,HINT_LIST,LB_GETCOUNT)==1,__LINE__);
                key(VK_TAB);
                require(!visible() && text(h,NEW_BRANCH)==L"topic/layout" && text(h,REPO_NAME)==L"notes-topic-layout" &&
                    GetFocus()==edit && !IsWindowEnabled(GetDlgItem(h,IDOK)),__LINE__);
                send(h,NEW_BRANCH,WM_UNDO);
                require(visible() && text(h,NEW_BRANCH)==L"tly",__LINE__);
                set(h,REPO_NAME,L"cancel-tree");
                set(h,NEW_BRANCH,L"origin/dual");
                require(visible() && send(h,HINT_LIST,LB_GETCOUNT)==2,__LINE__);
                key(VK_DOWN);
                send(h,NEW_BRANCH,WM_KEYDOWN,VK_RETURN,1);send(h,NEW_BRANCH,WM_CHAR,VK_RETURN,1);
                require(!visible() && form->hints.remoteChoice && text(h,REPO_NAME)==L"cancel-tree" &&
                    !form->writing && !form->task.valid(),__LINE__);
                ++s->step;return;
            }
            if(s->step==2) {
                require(ready && form->request.at("mode")=="origin" && form->request.at("target")=="dual" &&
                    form->request.at("expectedTip")==form->trackingTips.at("origin/dual"),__LINE__);
                // Dialog navigation gets the MSG address. Repeating the very
                // same Enter after the async preview must not confirm it.
                MSG repeat{edit,WM_KEYDOWN,VK_RETURN,1|(1L<<30)};
                require(send(h,NEW_BRANCH,WM_GETDLGCODE,VK_RETURN,LPARAM(&repeat))&DLGC_WANTMESSAGE,__LINE__);
                require(IsDialogMessageW(h,&repeat) && !form->writing && !form->task.valid(),__LINE__);
                MSG translated{};
                while(PeekMessageW(&translated,edit,WM_CHAR,WM_CHAR,PM_REMOVE))DispatchMessageW(&translated);
                send(h,NEW_BRANCH,WM_KEYUP,VK_RETURN,1);
                set(h,NEW_BRANCH,L"dual");
                require(visible() && !IsWindowEnabled(GetDlgItem(h,IDOK)) && send(h,HINT_LIST,LB_GETCOUNT)==2,__LINE__);
                RECT first{};send(h,HINT_LIST,LB_GETITEMRECT,0,(LPARAM)&first);
                auto pt=MAKELPARAM(20,(first.top+first.bottom)/2);
                send(h,HINT_LIST,WM_LBUTTONDOWN,MK_LBUTTON,pt);send(h,HINT_LIST,WM_LBUTTONUP,0,pt);
                require(!visible() && !form->hints.remoteChoice && GetFocus()==edit && text(h,NEW_BRANCH)==L"origin/dual",__LINE__);
                ++s->step;return;
            }
            require(s->step==3 && ready && form->request.at("mode")=="local" &&
                form->request.at("expectedTip")==form->branchTips.at("origin/dual") &&
                form->request.at("expectedTip")!=form->trackingTips.at("origin/dual"),__LINE__);
            send(h,TREE_BRANCHES,BM_CLICK);
            require(visible() && !IsWindowEnabled(GetDlgItem(h,IDOK)),__LINE__);
            SendMessageW(h,WM_COMMAND,IDOK,0);
            require(!form->writing && !form->task.valid(),__LINE__);
            SetFocus(GetDlgItem(h,REPO_NAME));
            require(!visible() && IsWindowVisible(GetDlgItem(h,REPO_LOCATION)) && IsWindowEnabled(GetDlgItem(h,IDOK)),__LINE__);
            ++s->step;send(h,IDCANCEL,BM_CLICK);return;
        }
        if(s->step==1) {
            require(!ready && text(h,CLONE_TARGET)==parent && form->version.value("branch","")=="trunk" &&
                form->branchTips.contains("topic/layout") && !form->branchTips.contains("main") &&
                desktop.branchTips.contains("main") && text(h,REPO_GUIDE)==L"设计原型",__LINE__);
            ++s->step;
            set(h,REPO_NAME,s->mode==Create?L"sidebar":L"cancel-tree");
            if(s->mode==Create) {
                SetFocus(edit);
                for(auto ch:std::wstring_view(L"SdB"))send(h,NEW_BRANCH,WM_CHAR,ch,1);
                require(visible() && send(h,HINT_LIST,LB_GETCOUNT)==2 && !IsWindowEnabled(GetDlgItem(h,IDOK)),__LINE__);
                key(VK_DOWN);
                require(snapshot(h,L"worktree-branches-filtered"),__LINE__);
                key(VK_RETURN);
                require(!visible() && text(h,NEW_BRANCH)==L"origin/preview/sidebar" &&
                    text(h,REPO_NAME)==L"sidebar" && !form->writing,__LINE__);
            } else set(h,NEW_BRANCH,L"main");
            return;
        }
        if(s->mode==Create) {
            require(s->step==2 && ready && form->request.at("mode")=="origin" &&
                form->request.at("expectedTip")==form->trackingTips.at("origin/preview/sidebar") &&
                form->request.at("expectedTip")!=form->version.at("head") && text(h,IDOK)==L"创建并切换" &&
                snapshot(h,L"worktree-listed-origin"),__LINE__);
            ++s->step;send(h,IDOK,BM_CLICK);return;
        }
        if(s->step==2) {
            require(ready && form->request.at("mode")=="new" &&
                form->request.at("expectedTip")==form->version.at("head"),__LINE__);
            ++s->step;set(h,NEW_BRANCH,L"topic");return;
        }
        if(s->step==3) {
            require(!ready && form->error && text(h,INFO).find(L"冲突")!=std::wstring::npos,__LINE__);
            ++s->step;set(h,NEW_BRANCH,L"topic/layout");
            set(h,CLONE_TARGET,std::filesystem::absolute(wide(s->active)).wstring());return;
        }
        if(s->step==4) {
            require(!ready && form->error && text(h,INFO).find(L"当前工作区")!=std::wstring::npos,__LINE__);
            ++s->step;set(h,CLONE_TARGET,parent);return;
        }
        require(s->step==5 && ready && form->request.at("mode")=="local" &&
            form->request.at("expectedTip")==form->branchTips.at("topic/layout") &&
            snapshot(h,L"worktree-listed-local"),__LINE__);
        s->reviewed=form->request;
        int prior=selected;
        accounts.push_back({{"id","908"},{"login","other-profile"},{"mode","direct"}});
        selected=int(accounts.size())-1;
        send(h,IDOK,BM_CLICK);
        selected=prior;accounts.pop_back();
        require(!form->writing && !form->task.valid() && !IsWindowEnabled(GetDlgItem(h,IDOK)),__LINE__);
        ++s->step;send(h,IDCANCEL,BM_CLICK);
    }
};

void listedWorktreeWindows(HWND h,bool night,const auto& settle) {
    using Driver=ListedTreeDriver;
    auto check=Driver::check;
    auto original=repoLibrary;
    auto parent=std::filesystem::absolute(night?"tree-source-dark":"tree-source-light");
    auto source=utfPath(parent/"notes"),missing=utfPath(parent/"missing"/"notes");
    auto active=desktop.path,owner=recentOwner();
    auto version=desktop.version;
    repoLibrary.remember(missing,Json::object());
    repoLibrary.remember(source,{{"repo","design/example"}});
    repoLibrary.aliases[source]="设计原型";
    Json upstream={{"repo","team/prototypes"},{"branch","main"},{"id","203"},{"originId","201"}};
    repoLibrary.setParent(source,"design/example",nullptr,upstream);
    repoLibrary.remember(active,desktop.origin);
    auto initial=repoLibrary;
    set(h,LOCAL_SUMMARY,L"原仓库草稿");
    auto run=[&](Driver::Mode mode,int expected) {
        Driver driver{mode,mode==Driver::Missing?missing:source,active};
        check(SetPropW(h,L"ListedTree",&driver) && SetTimer(h,232,40,Driver::tick),__LINE__);
        pickLocal(h,REPOSITORY);
        check(settle(),__LINE__);
        if((mode==Driver::Show || mode==Driver::Clipped) && driver.step==1) {
            // A dirty checkout finishes its first diff before showing the list.
            MSG cmd{};
            check(PeekMessageW(&cmd,h,WM_COMMAND,WM_COMMAND,PM_REMOVE) && LOWORD(cmd.wParam)==WORKTREE_PICK,__LINE__);
            DispatchMessageW(&cmd);
        }
        KillTimer(h,232);RemovePropW(h,L"ListedTree");
        check(driver.step==expected && recentOwner()==owner && !desktop.treeOpen && !desktop.task.valid(),__LINE__);
        return driver.reviewed;
    };
    auto automatic=std::exchange(preferences.repositoryIndicators,false);
    run(Driver::Missing,2);
    preferences.repositoryIndicators=automatic;
    run(Driver::Complete,4);
    check(initial==repoLibrary && desktop.path==active && desktop.version==version,__LINE__);
    std::cout<<"PASS worktree branch completion, over 50 refs, IME, mouse, keyboard and ambiguous names"<<std::endl;
    auto stale=run(Driver::Preview,6);
    stale["confirmed"]=true;stale["worktreeCheckout"]["admin"]=Json::array();
    auto refused=mygh::local(source,stale);
    check(!refused.value("ok",false) && refused.value("error","").find("来源目录")!=std::string::npos &&
        !std::filesystem::exists(parent/"cancel-tree") && initial==repoLibrary && desktop.path==active &&
        desktop.version==version && text(h,LOCAL_SUMMARY)==L"原仓库草稿",__LINE__);
    run(Driver::Create,3);
    check(desktop.path==utfPath(parent/"sidebar") && desktop.version.at("branch")=="preview/sidebar" &&
        text(h,LOCAL_SUMMARY).empty() && rows.empty() && desktop.staged==0 &&
        desktop.forkParent()==upstream && repoLibrary.recent.front()==desktop.path && localView.worktrees.size()==2,__LINE__);
    desktop.open(h,active);
    check(settle() && text(h,LOCAL_SUMMARY)==L"原仓库草稿" && desktop.version==version,__LINE__);
    RECT previous{};GetWindowRect(h,&previous);
    MONITORINFO monitor{sizeof monitor};
    check(GetMonitorInfoW(MonitorFromWindow(h,MONITOR_DEFAULTTONEAREST),&monitor)!=FALSE,__LINE__);
    auto area=monitor.rcWork;
    for(auto mode:{Driver::Clipped,Driver::Show}) {
        // Test the work-area boundary separately from a fully visible window.
        int height=mode==Driver::Clipped?area.bottom-area.top+64:std::min<int>(680,area.bottom-area.top);
        check(SetWindowPos(h,nullptr,area.left,area.top,std::min<int>(960,area.right-area.left),
            height,SWP_NOZORDER)!=FALSE,__LINE__);
        run(mode,2);
        check(desktop.path==source && desktop.staged==1 && text(h,LOCAL_SUMMARY).empty(),__LINE__);
        desktop.open(h,active);
        check(settle() && desktop.version==version && text(h,LOCAL_SUMMARY)==L"原仓库草稿",__LINE__);
    }
    SetWindowPos(h,nullptr,previous.left,previous.top,previous.right-previous.left,previous.bottom-previous.top,SWP_NOZORDER);
    set(h,LOCAL_SUMMARY,L"");repoLibrary=std::move(original);
    std::cout<<"PASS listed worktree preview, cancellation, checked creation, source fork and show worktrees"<<std::endl;
}
