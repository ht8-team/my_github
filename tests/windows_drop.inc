struct DropDriver {
    bool series=false,seen=false,undoFixture=false;
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<DropDriver*>(GetPropW(owner,L"DropDriver"));
        auto dlg=GetWindow(owner,GW_ENABLEDPOPUP);
        if(!self || self->seen || !dlg || dlg==owner || !IsWindowVisible(dlg))return;
        if(self->series) {
            if(text(dlg,HEADING)!=L"拣选到  stable" || !text(dlg,INFO).starts_with(L"保留当前") ||
               send(dlg,SERIES_LIST,LB_GETCOUNT)!=2 || !snapshot(dlg,self->undoFixture?L"pick-review":L"drop-confirm"))std::exit(347);
            set(dlg,AUTHOR_NAME,self->undoFixture?L"Undo Fixture":L"Review Fixture");
            set(dlg,AUTHOR_EMAIL,self->undoFixture?L"undo@example.invalid":L"review@example.invalid");
        } else if(text(dlg,HEADING)!=L"拣选到  main" || !text(dlg,INFO).starts_with(L"将在当前分支") ||
                  !text(dlg,ROUTE_TITLE).starts_with(L"incoming") || !snapshot(dlg,L"drop-incoming"))std::exit(348);
        self->seen=true;
        send(dlg,self->series?IDOK:IDCANCEL,BM_CLICK);
    }
};
struct CreateDropDriver {
    enum Flow { CancelName,CancelReview,Apply,ApplyWithBases } flow;
    int step=0;
    ULONGLONG deadline=GetTickCount64()+12000;
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<CreateDropDriver*>(GetPropW(owner,L"CreateDropDriver"));
        if(!self)return;
        auto check=[](bool ok,int line){if(!ok){std::cerr<<"Create drop failed at "<<line<<std::endl;std::exit(498);}};
        check(GetTickCount64()<self->deadline,__LINE__);
        auto h=GetWindow(owner,GW_ENABLEDPOPUP);
        if(!h || h==owner || !IsWindowVisible(h))return;
        if(!self->step) {
            ++self->step;
            check(GetFocus()==GetDlgItem(h,QUERY) && IsWindowVisible(GetDlgItem(h,PICK_START)) &&
                !IsWindowVisible(GetDlgItem(h,PICKER_LIST)) && !IsWindowEnabled(GetDlgItem(h,IDOK)) &&
                IsDlgButtonChecked(h,PICK_SWITCH)==(self->flow==CancelName?BST_CHECKED:BST_UNCHECKED),__LINE__);
            set(h,QUERY,L"main");
            check(!IsWindowEnabled(GetDlgItem(h,IDOK)) && text(h,INFO).find(L"同名")!=std::wstring::npos,__LINE__);
            set(h,QUERY,L"bad..name");
            check(!IsWindowEnabled(GetDlgItem(h,IDOK)),__LINE__);
            set(h,QUERY,L"backport/selected");
            check(IsWindowEnabled(GetDlgItem(h,IDOK)) && !historyDrag.panel && !historyDrag.active(),__LINE__);
            RECT area{};GetClientRect(GetDlgItem(h,PICK_START),&area);
            auto height=send(h,PICK_START,LB_GETITEMHEIGHT);
            check(height>0 && area.bottom%height==0 && send(h,PICK_START,LB_GETCURSEL)==0 &&
                send(h,PICK_START,LB_GETITEMDATA,0)==send(h,PICK_START,LB_GETCOUNT)-1,__LINE__);
            if(self->flow==CancelName) {
                check(send(h,PICK_START,LB_GETCOUNT)>10 && send(h,PICK_START,LB_GETITEMDATA,1)==0 &&
                    snapshot(h,L"drop-create-start"),__LINE__);
                send(h,IDCANCEL,BM_CLICK);return;
            }
            if(self->flow==ApplyWithBases) {
                check(send(h,PICK_START,LB_GETCOUNT)==2 && send(h,PICK_START,LB_GETITEMDATA,1)==0 &&
                    IsWindowVisible(GetDlgItem(h,PICKER_ADD)) && snapshot(h,L"pick-create-bases"),__LINE__);
            } else check(send(h,PICK_START,LB_GETCOUNT)==1 && area.bottom==height &&
                !IsWindowVisible(GetDlgItem(h,PICKER_ADD)) && snapshot(h,L"drop-create-parent"),__LINE__);
            send(h,IDOK,BM_CLICK);
        } else if(self->step==1) {
            ++self->step;
            check(text(h,HEADING)==L"新建并拣选到  backport/selected" && send(h,SERIES_LIST,LB_GETCOUNT)==2 &&
                text(h,ROUTE_TITLE).find(L"父提交")!=std::wstring::npos && text(h,INFO).starts_with(L"保留当前") &&
                snapshot(h,self->flow==ApplyWithBases?L"pick-create-review":L"drop-create-confirm"),__LINE__);
            if(self->flow==ApplyWithBases) {
                set(h,AUTHOR_NAME,L"Undo Fixture");set(h,AUTHOR_EMAIL,L"undo@example.invalid");
            }
            send(h,self->flow==CancelReview?IDCANCEL:IDOK,BM_CLICK);
        }
    }
};
struct PickUndoDriver {
    const wchar_t* target;
    bool cancel=false,seen=false;
    ULONGLONG deadline=GetTickCount64()+12000;
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<PickUndoDriver*>(GetPropW(owner,L"PickUndoDriver"));
        if(!self || self->seen)return;
        if(GetTickCount64()>=self->deadline)std::exit(499);
        auto dlg=GetWindow(owner,GW_ENABLEDPOPUP);
        if(!dlg || dlg==owner || !IsWindowVisible(dlg))return;
        auto prompt=text(dlg,HEADING);
        bool creating=std::wstring_view(self->target)==L"backport/selected";
        if(!GetDlgItem(dlg,RESET_RANGE) || prompt.find(L"撤销")==std::wstring::npos ||
           prompt.find(self->target)==std::wstring::npos || GetFocus()!=GetDlgItem(dlg,IDCANCEL) ||
           text(dlg,RESET_RANGE).find(creating?L"删除":L"恢复")==std::wstring::npos ||
           (!self->cancel && !snapshot(dlg,creating?L"pick-create-undo":L"pick-undo"))) {
            std::cerr<<"Unexpected pick undo dialog or focus "<<GetDlgCtrlID(GetFocus())<<std::endl;std::exit(500);
        }
        self->seen=true;
        send(dlg,self->cancel?IDCANCEL:IDOK,BM_CLICK);
    }
};
struct PullDropDriver {
    bool cancel=false;
    int step=0;
    ULONGLONG deadline=GetTickCount64()+12000;
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<PullDropDriver*>(GetPropW(owner,L"PullDropDriver"));
        if(!self)return;
        auto check=[](bool ok,int line){if(!ok){std::cerr<<"PR drop failed at "<<line<<std::endl;std::exit(407);}};
        check(GetTickCount64()<self->deadline,__LINE__);
        auto dlg=GetWindow(owner,GW_ENABLEDPOPUP);
        if(!dlg || dlg==owner || !IsWindowVisible(dlg))return;
        if(self->step==0 && GetDlgItem(dlg,PULL_CHECKS)) {
            ++self->step;
            check(!IsWindowVisible(GetDlgItem(dlg,PULL_TREE)) && text(dlg,NEW_BRANCH)==L"pr-42" && text(dlg,IDOK)==L"抓取并预览" &&
                text(dlg,PULL_ROUTE).find(L"octo-lab/desktop")!=std::wstring::npos &&
                text(dlg,PULL_ROUTE).find(L"SOCKS5")!=std::wstring::npos,__LINE__);
            set(dlg,NEW_BRANCH,L"main");check(!IsWindowEnabled(GetDlgItem(dlg,IDOK)),__LINE__);
            set(dlg,NEW_BRANCH,L"stable");check(!IsWindowEnabled(GetDlgItem(dlg,IDOK)),__LINE__);
            set(dlg,NEW_BRANCH,L"incoming");check(IsWindowEnabled(GetDlgItem(dlg,IDOK)) &&
                text(dlg,INFO).find(L"更新本地分支")!=std::wstring::npos,__LINE__);
            set(dlg,NEW_BRANCH,L"pr-42");
            check(IsWindowEnabled(GetDlgItem(dlg,IDOK)) && text(dlg,INFO).find(L"2 个提交")!=std::wstring::npos &&
                snapshot(dlg,L"drop-pull-review"),__LINE__);
            send(dlg,IDOK,BM_CLICK);
        } else if(self->step==1 && GetDlgItem(dlg,SERIES_LIST)) {
            ++self->step;
            check(text(dlg,HEADING)==L"新建并拣选到  pr-42" && text(dlg,ROUTE_TITLE).find(L"PR #42")!=std::wstring::npos &&
                text(dlg,INFO).starts_with(L"保留当前") && send(dlg,SERIES_LIST,LB_GETCOUNT)==2 &&
                snapshot(dlg,L"drop-pull-confirm"),__LINE__);
            send(dlg,self->cancel?IDCANCEL:IDOK,BM_CLICK);
        }
    }
};
bool dropWindows(HWND h,bool night,const auto& settle) {
    auto fail=[&](int line) {
        std::cerr<<"Branch drop failed at "<<line<<" mode "<<int(historyDrag.mode)<<" over "<<historyDrag.over
            <<" top "<<historyDrag.top<<" status "<<toUtf8(text(h,STATUS))<<std::endl;return false;
    };
    std::string folder=night?"drop-dark":"drop-light";
    desktop.open(h,folder);
    if(!settle() || localLog)return fail(__LINE__);
    send(h,LOCAL_HISTORY,BM_CLICK);
    if(!settle() || rows.size()!=4 || historyDrag.allowed() || !historyDrag.canPick())return fail(__LINE__);
    auto original=desktop.version,prior=desktop.branchTips;
    auto item=GetDlgItem(h,ITEMS);
    auto point=[&](HWND window,int x,int y) {
        POINT p{px(h,x),px(h,y)};
        MapWindowPoints(window,item,&p,1);
        return MAKELPARAM(p.x,p.y);
    };
    auto open=[&] {
        send(h,ITEMS,WM_LBUTTONDOWN,MK_LBUTTON,point(item,48,20));
        send(h,ITEMS,WM_MOUSEMOVE,MK_LBUTTON,point(item,48,57));
        if(historyDrag.slot!=-1 || historyDrag.target!=-1)return false;
        send(h,ITEMS,WM_MOUSEMOVE,MK_LBUTTON,point(GetDlgItem(h,BRANCH_PICK),40,15));
        return GetCapture()==item && historyDrag.panel && IsWindowVisible(historyDrag.panel) && historyDrag.over<0;
    };
    auto create=[&](CreateDropDriver::Flow flow) {
        auto where=point(historyDrag.panel,80,63);
        send(h,ITEMS,WM_MOUSEMOVE,MK_LBUTTON,where);
        if(!historyDrag.overNew || historyDrag.over!=-1 || historyDrag.pulls.active ||
           !snapshot(h,flow==CreateDropDriver::CancelName?L"drop-create":
               flow==CreateDropDriver::ApplyWithBases?L"pick-create":L"drop-create-only"))return false;
        CreateDropDriver driver{flow};
        if(!SetPropW(h,L"CreateDropDriver",&driver) || !SetTimer(h,95,40,CreateDropDriver::tick))return false;
        BYTE saved[256]{},keys[256]{};
        if(!GetKeyboardState(saved))return false;
        if(flow==CreateDropDriver::CancelName)keys[VK_SHIFT]=0x80;
        if(!SetKeyboardState(keys))return false;
        send(h,ITEMS,WM_LBUTTONUP,0,where);
        if(!SetKeyboardState(saved))return false;
        bool done=settle();
        KillTimer(h,95);RemovePropW(h,L"CreateDropDriver");
        return done && driver.step==(flow==CreateDropDriver::CancelName?1:2) &&
            !historyDrag.panel && !historyDrag.overNew && GetCapture()!=item;
    };
    auto drop=[&](bool series,LPARAM where) {
        DropDriver driver{series};driver.undoFixture=folder.starts_with("drop-undo-");
        if(!SetPropW(h,L"DropDriver",&driver) || !SetTimer(h,95,40,DropDriver::tick))return false;
        send(h,ITEMS,WM_LBUTTONUP,0,where);
        bool done=settle();
        KillTimer(h,95);RemovePropW(h,L"DropDriver");
        return done && driver.seen && !historyDrag.panel && GetCapture()!=item && desktop.version==original;
    };
    auto undoAvailable=[&] {
        auto entries=menuEntries(h,MENU_BRANCH);
        return std::any_of(entries.begin(),entries.end(),[](const MenuEntry& entry){
            return entry.command==UNDO_PICK && entry.enabled;
        });
    };
    auto undoPick=[&](const wchar_t* target,bool cancel,bool menu=false) {
        PickUndoDriver driver{target,cancel};
        if(!SetPropW(h,L"PickUndoDriver",&driver) || !SetTimer(h,95,40,PickUndoDriver::tick))return false;
        if(menu)SendMessageW(h,WM_COMMAND,UNDO_PICK,0);
        else send(h,HISTORY_UNDO,BM_CLICK);
        bool done=settle();
        KillTimer(h,95);RemovePropW(h,L"PickUndoDriver");
        return done && driver.seen && desktop.version==original;
    };
    if(!open() || !snapshot(h,L"drop-branches"))return fail(__LINE__);
    send(h,ITEMS,WM_MOUSEWHEEL,MAKEWPARAM(0,-WHEEL_DELTA));
    if(historyDrag.top!=3 || !create(CreateDropDriver::CancelName) || desktop.version!=original ||
       desktop.branchTips!=prior || !open())return fail(__LINE__);
    send(h,ITEMS,WM_MOUSEMOVE,MK_LBUTTON,point(historyDrag.panel,80,63));
    if(!historyDrag.overNew)return fail(__LINE__);
    send(h,ITEMS,WM_KEYDOWN,VK_ESCAPE);
    if(historyDrag.active() || GetCapture()==item || historyDrag.panel || !open())return fail(__LINE__);
    ReleaseCapture();
    if(historyDrag.panel || historyDrag.active() || !open())return fail(__LINE__);
    send(h,ITEMS,WM_LBUTTONUP,0,point(historyDrag.panel,50,20));
    if(desktop.task.valid() || historyDrag.panel || historyDrag.active())return fail(__LINE__);
    desktop.compareHistory(h,"incoming",true,false);
    if(!settle() || rows.size()!=1 || !localView.incoming || !open())return fail(__LINE__);
    for(const auto& d:historyDrag.destinations)if(d.at("name")=="incoming")return fail(__LINE__);
    auto here=point(historyDrag.panel,80,97);
    send(h,ITEMS,WM_MOUSEMOVE,MK_LBUTTON,here);
    if(historyDrag.over!=0 || historyDrag.destinations.at(0).at("name")!="main" ||
       !snapshot(h,L"drop-current") || !drop(false,here) || desktop.branchTips!=prior)return fail(__LINE__);
    desktop.compareHistory(h,"",false,false);
    if(!settle() || !historyClick(h,2,MK_CONTROL) || !settle() ||
       localView.commits.rows!=std::set<int>{0,2} || !open())return fail(__LINE__);
    int index=-1;
    for(int i=0;i<int(historyDrag.destinations.size());++i) {
        auto name=historyDrag.destinations.at(i).at("name");
        if(name=="main")return fail(__LINE__);
        if(name=="stable")index=i;
    }
    if(index<0)return fail(__LINE__);
    while(index>=historyDrag.top+historyDrag.visible) {
        int previous=historyDrag.top;
        send(h,ITEMS,WM_MOUSEWHEEL,MAKEWPARAM(0,-WHEEL_DELTA));
        if(historyDrag.top<=previous)return fail(__LINE__);
    }
    auto stable=point(historyDrag.panel,80,97+(index-historyDrag.top)*34);
    send(h,ITEMS,WM_MOUSEMOVE,MK_LBUTTON,stable);
    if(historyDrag.over!=index || !snapshot(h,L"drop-target") || !drop(true,stable))return fail(__LINE__);
    auto state=mygh::local(folder,{{"op","changes"}});
    if(state.at("version")!=original || !state.at("rows").empty() ||
       state.at("branchTips").at("stable")==prior.at("stable"))return fail(__LINE__);
    if(!historyBanner(h,L"stable") || text(h,HISTORY_NOTICE).find(L"2")==std::wstring::npos)return fail(__LINE__);
    // Advance only the notice clock. Keyboard users must not lose the action.
    SetFocus(GetDlgItem(h,HISTORY_UNDO));
    auto expired=historyNotice.deadline+1;
    historyNotice.tick(h,expired);
    if(GetFocus()!=GetDlgItem(h,HISTORY_UNDO) || historyNotice.deadline!=expired+15000 ||
       !historyBanner(h,L"stable"))return fail(__LINE__);
    SetFocus(GetDlgItem(h,LOCAL_CHANGES));
    historyNotice.tick(h,historyNotice.deadline-1);
    if(!historyNotice.visible())return fail(__LINE__);
    historyNotice.tick(h,historyNotice.deadline+1);
    if(historyNotice.visible() || IsWindowVisible(GetDlgItem(h,HISTORY_UNDO)) || !undoAvailable() ||
       !undoPick(L"stable",true,true) || desktop.branchTips!=state.at("branchTips"))return fail(__LINE__);
    auto receipt=historyNotice.pick;
    desktop.start(h,{{"op","mergePreview"},{"target","release/preview-01"},{"version",desktop.version}});
    if(!settle() || !mergeBanner(h,L"release/preview-01",true) || historyNotice.pick!=receipt ||
       !undoAvailable() || desktop.version!=original)return fail(__LINE__);
    send(h,HISTORY_DISMISS,BM_CLICK);
    if(!mergeBannerHidden(h) || !undoAvailable() || !undoPick(L"stable",true,true))return fail(__LINE__);

    send(h,LOCAL_HISTORY,BM_CLICK);
    if(!settle() || !localLog || desktop.contributionRepo()!="octo-lab/desktop" ||
       !historyClick(h,2,MK_CONTROL) || !settle() || localView.commits.rows!=std::set<int>{0,2})return fail(__LINE__);
    auto tab=[&](int x){send(h,ITEMS,WM_MOUSEMOVE,MK_LBUTTON,point(historyDrag.panel,x,22));};
    auto& pulls=historyDrag.pulls;
    auto reply=[&](Json result) {
        if(!pulls.task.valid())return false;
        pulls.simulated.set_value(std::move(result));
        send(h,ITEMS,WM_TIMER,47);
        return !pulls.task.valid() && historyDrag.panel && GetCapture()==item;
    };
    if(!open() || pulls.task.valid() || pulls.account!="101")return fail(__LINE__);
    send(h,ITEMS,WM_MOUSEMOVE,MK_LBUTTON,point(historyDrag.panel,80,63));
    if(!historyDrag.overNew)return fail(__LINE__);
    tab(260);
    if(historyDrag.overNew || !pulls.active || !pulls.task.valid() || !snapshot(h,L"drop-pull-loading"))return fail(__LINE__);
    tab(40);
    if(pulls.active || !reply(PullDriver::page(42,30)) || pulls.items.size()!=30)return fail(__LINE__);
    tab(260);
    if(!pulls.active || !pulls.more || pulls.page!=1)return fail(__LINE__);
    for(int n=0;n<12 && !pulls.task.valid();++n)send(h,ITEMS,WM_MOUSEWHEEL,MAKEWPARAM(0,-WHEEL_DELTA));
    if(!reply({{"ok",false},{"error","连接中断"}}) || pulls.error.empty() || pulls.items.size()!=30)return fail(__LINE__);
    send(h,ITEMS,WM_MOUSEWHEEL,MAKEWPARAM(0,-WHEEL_DELTA));
    if(!reply(PullDriver::page(13,2)) || pulls.more || pulls.items.size()!=31)return fail(__LINE__);
    send(h,ITEMS,WM_KEYDOWN,VK_ESCAPE);
    if(historyDrag.panel || !open())return fail(__LINE__);
    tab(260);
    if(!pulls.task.valid())return fail(__LINE__);
    if(!reply({{"ok",false},{"error","连接中断，请检查代理设置"}}) || historyDrag.visible ||
       !snapshot(h,L"drop-pull-error"))return fail(__LINE__);
    send(h,ITEMS,WM_MOUSEWHEEL,MAKEWPARAM(0,-WHEEL_DELTA));
    if(!reply(PullDriver::page(0,0)) || !pulls.items.empty() || historyDrag.over>=0 ||
       !snapshot(h,L"drop-pull-empty"))return fail(__LINE__);
    send(h,ITEMS,WM_LBUTTONUP,0,point(historyDrag.panel,60,70));
    if(historyDrag.panel || desktop.task.valid() || !open())return fail(__LINE__);
    tab(260);
    if(!pulls.task.valid())return fail(__LINE__);
    auto delayed=std::move(pulls.simulated);
    pulls.account="other";
    send(h,ITEMS,WM_TIMER,47);
    delayed.set_value(PullDriver::page(42,1));
    if(historyDrag.panel || historyDrag.active() || GetCapture()==item)return fail(__LINE__);
    for(bool cancel:{true,false}) {
        if(!open())return fail(__LINE__);
        tab(260);
        auto result=PullDriver::page(42,6);
        result["pulls"][0]["sha"]=desktop.branchTips.at("incoming");
        result["pulls"][1]["sha"]=desktop.version.at("head");
        if(!reply(std::move(result)))return fail(__LINE__);
        auto row=[&](int i){return point(historyDrag.panel,80,69+46*i);};
        send(h,ITEMS,WM_MOUSEMOVE,MK_LBUTTON,row(1));
        if(historyDrag.over!=-1 || !text(h,STATUS).starts_with(L"此拉取请求"))return fail(__LINE__);
        auto target=row(0);
        send(h,ITEMS,WM_MOUSEMOVE,MK_LBUTTON,target);
        if(historyDrag.over!=0 || !snapshot(h,L"drop-pull-target"))return fail(__LINE__);
        PullDropDriver driver{cancel};
        if(!SetPropW(h,L"PullDropDriver",&driver) || !SetTimer(h,95,40,PullDropDriver::tick))return fail(__LINE__);
        send(h,ITEMS,WM_LBUTTONUP,0,target);
        bool done=settle();
        KillTimer(h,95);RemovePropW(h,L"PullDropDriver");
        if(!done || driver.step!=2 || desktop.version!=original || historyDrag.panel || GetCapture()==item)return fail(__LINE__);
        auto resultState=mygh::local(folder,{{"op","changes"}});
        if(resultState.at("version")!=original || !resultState.at("rows").empty() ||
           resultState.at("branchTips").contains("pr-42")==cancel ||
           resultState.at("branchTips").at("incoming")!=prior.at("incoming"))return fail(__LINE__);
    }
    // With no origin or alternative local branch, only a parent commit
    // can be used. A cancelled preview must leave no new ref behind.
    folder=night?"drop-solo-dark":"drop-solo-light";
    desktop.open(h,folder);
    if(!settle() || localLog || desktop.branchTips.size()!=1 || desktop.origin.contains("repo"))return fail(__LINE__);
    send(h,LOCAL_HISTORY,BM_CLICK);
    if(!settle() || rows.size()!=4 || !historyDrag.canPick() || historyDrag.allowed())return fail(__LINE__);
    original=desktop.version;
    if(!historyClick(h,2,MK_CONTROL) || !settle())return fail(__LINE__);
    for(auto flow:{CreateDropDriver::CancelReview,CreateDropDriver::Apply}) {
        if(localView.commits.rows!=std::set<int>{0,2} || !open() || !historyDrag.offerNew ||
           historyDrag.visible || !historyDrag.destinations.empty() || !create(flow))return fail(__LINE__);
        auto actual=mygh::local(folder,{{"op","changes"}});
        if(actual.at("version")!=original || !actual.at("rows").empty() ||
           actual.at("branchTips").contains("backport/selected")!=(flow==CreateDropDriver::Apply))return fail(__LINE__);
    }
    std::cout<<"PASS create branch drop: pinned row, Shift, cancel, parent base and noncontiguous commits"<<std::endl;
    // Keep the original drop repositories intact for independent Git checks.
    folder=night?"drop-undo-dark":"drop-undo-light";
    desktop.open(h,folder);
    if(!settle() || localLog || desktop.branchTips.size()!=2 || undoAvailable() || historyNotice.visible())return fail(__LINE__);
    original=desktop.version;prior=desktop.branchTips;
    for(bool creating:{false,true}) {
        auto target=creating?L"backport/selected":L"stable";
        auto branch=creating?"backport/selected":"stable";
        send(h,LOCAL_HISTORY,BM_CLICK);
        if(!settle() || !localLog || rows.size()!=4 || !historyClick(h,2,MK_CONTROL) || !settle() ||
           localView.commits.rows!=std::set<int>{0,2} || !open() || !historyDrag.offerNew ||
           historyDrag.destinations.size()!=1 || historyDrag.destinations.front().at("name")!="stable")return fail(__LINE__);
        if(creating) {
            if(!create(CreateDropDriver::ApplyWithBases))return fail(__LINE__);
        } else {
            auto where=point(historyDrag.panel,80,97);
            send(h,ITEMS,WM_MOUSEMOVE,MK_LBUTTON,where);
            if(historyDrag.over!=0 || !drop(true,where))return fail(__LINE__);
        }
        auto applied=mygh::local(folder,{{"op","changes"}});
        if(applied.at("version")!=original || !applied.at("rows").empty() || applied.at("branchTips")!=desktop.branchTips ||
           !desktop.branchTips.contains(branch) || desktop.branchTips.at(branch)==prior.at("stable") ||
           (creating && desktop.branchTips.at("stable")!=prior.at("stable")) ||
           !historyBanner(h,target) || text(h,HISTORY_NOTICE).find(L"2")==std::wstring::npos ||
           !undoAvailable() || !snapshot(h,creating?L"pick-create-success":L"pick-success"))return fail(__LINE__);
        if(!undoPick(target,true) || !historyBanner(h,target) || !undoAvailable() ||
           mygh::local(folder,{{"op","changes"}}).at("branchTips")!=applied.at("branchTips"))return fail(__LINE__);
        if(creating) {
            auto key=std::make_pair(desktop.draftKey.first,std::string(branch));
            desktop.messages[key].title=L"尚未提交的草稿";
            if(!historyNotice.hasDraft(h) || undoPick(target,true) ||
               text(h,STATUS).find(L"草稿")==std::wstring::npos || !historyBanner(h,target) ||
               desktop.messages.at(key).title!=L"尚未提交的草稿" || desktop.branchTips!=applied.at("branchTips"))return fail(__LINE__);
            desktop.messages.erase(key);
        }
        if(!undoPick(target,false) || localLog || desktop.branchTips!=prior || undoAvailable() ||
           !historyBanner(h,L"已撤销",false) || !snapshot(h,creating?L"pick-create-undone":L"pick-undone"))return fail(__LINE__);
        auto restored=mygh::local(folder,{{"op","changes"}});
        if(restored.at("version")!=original || restored.at("branchTips")!=prior || !restored.at("rows").empty())return fail(__LINE__);
        SetFocus(GetDlgItem(h,LOCAL_CHANGES));
        if(creating) {
            SetFocus(GetDlgItem(h,HISTORY_DISMISS));
            if(!(send(h,HISTORY_DISMISS,WM_GETDLGCODE,VK_ESCAPE)&DLGC_WANTMESSAGE))return fail(__LINE__);
            send(h,HISTORY_DISMISS,WM_KEYDOWN,VK_ESCAPE);
        } else historyNotice.tick(h,historyNotice.deadline+1);
        if(historyNotice.visible() || IsWindowVisible(GetDlgItem(h,HISTORY_NOTICE)))return fail(__LINE__);
    }
    std::cout<<"PASS pick undo: focus, timeout, branch menu, cancel, restore existing and remove created branch"<<std::endl;
    return true;
}
