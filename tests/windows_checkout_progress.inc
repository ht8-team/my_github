// Enter through the real branch menu and cancel the dirty-worktree prompt.
struct CheckoutCancelDriver {
    int step=0;
    ULONGLONG deadline=GetTickCount64()+12000;
    static void CALLBACK tick(HWND h,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<CheckoutCancelDriver*>(GetPropW(h,L"CheckoutCancelDriver"));
        if(!self)return;
        if(GetTickCount64()>=self->deadline)std::exit(501);
        auto dlg=pickerTestPopup(h);
        if(!dlg || dlg==h || !IsWindowVisible(dlg))return;
        if(!self->step && GetDlgItem(dlg,PICKER_LIST)) {
            auto picker=reinterpret_cast<Picker*>(GetWindowLongPtrW(dlg,DWLP_USER));
            if(!picker || !picker->branchPanel())std::exit(502);
            set(dlg,QUERY,L"feature/toolbar");
            auto index=picker->selectedRow(dlg);
            if(size_t(index)>=picker->entries.size() || picker->entries[index]!=L"feature/toolbar")std::exit(503);
            ++self->step;send(dlg,QUERY,WM_KEYDOWN,VK_RETURN);
        } else if(self->step==1 && GetDlgItem(dlg,SWITCH_BRING)) {
            if(text(dlg,SWITCH_BRING).find(L"feature/toolbar")==std::wstring::npos ||
               IsDlgButtonChecked(dlg,SWITCH_LEAVE)!=BST_CHECKED)std::exit(504);
            ++self->step;send(dlg,IDCANCEL,BM_CLICK);
        }
    }
};

// Only pause a real libgit2 file callback, never inject a percentage. Both
// sides have deadlines, and the worker owns a copy of the shared state.
struct CheckoutFrame {
    std::atomic_bool ready{false},release{false},expired{false};
    size_t done=0,total=0;
    void observe(mygh::CheckoutPhase phase,size_t n,size_t count) {
        if(phase!=mygh::CheckoutPhase::CheckingOut || ready || !n || n>=count || n*2<count)return;
        done=n;total=count;ready=true;
        auto deadline=GetTickCount64()+10000;
        while(!release && GetTickCount64()<deadline)Sleep(2);
        if(!release)expired=true;
    }
};
bool checkoutProgressWindows(HWND h,bool night,const auto& settle) {
    auto fail=[&](int line) {
        std::cerr<<"Checkout progress failed at "<<line<<" percent="<<branchProgress.percent
                 <<" branch="<<toUtf8(text(h,BRANCH_PICK))<<" status="<<toUtf8(text(h,STATUS))<<std::endl;
        return false;
    };
    auto restored=[&](const std::wstring& label) {
        return !branchProgress.visible() && !desktop.task.valid() && IsWindowEnabled(GetDlgItem(h,BRANCH_PICK)) &&
            IsWindowEnabled(GetDlgItem(h,REPOSITORY)) && text(h,BRANCH_PICK)==label;
    };
    auto shortcut=[&](int key,int command,bool enabled) {
        BYTE saved[256]{},keys[256]{};keys[VK_CONTROL]=0x80;
        if(!GetKeyboardState(saved) || !SetKeyboardState(keys))return false;
        send(h,ITEMS,WM_KEYDOWN,key);
        if(!SetKeyboardState(saved))return false;
        MSG msg{};
        if(!PeekMessageW(&msg,h,WM_COMMAND,WM_COMMAND,PM_NOREMOVE))return !enabled;
        if(msg.wParam!=WPARAM(command))return false;
        return PeekMessageW(&msg,h,WM_COMMAND,WM_COMMAND,PM_REMOVE) && enabled;
    };
    desktop.open(h,night?"checkout-progress-dark":"checkout-progress-light");
    if(!settle() || !restored(L"main") || localLog || rows.size()!=1 || rows.front().at("path")!="notes.txt")return fail(__LINE__);
    auto initial=desktop.version;
    set(h,LOCAL_SUMMARY,L"主分支草稿");
    CheckoutCancelDriver cancel;
    if(!SetPropW(h,L"CheckoutCancelDriver",&cancel) || !SetTimer(h,299,40,CheckoutCancelDriver::tick))return fail(__LINE__);
    SendMessageW(h,WM_COMMAND,BRANCH_PICK,0);
    bool cancelled=settle();
    KillTimer(h,299);RemovePropW(h,L"CheckoutCancelDriver");
    if(!cancelled || cancel.step!=2 || !restored(L"main") || desktop.version!=initial ||
       text(h,LOCAL_SUMMARY)!=L"主分支草稿" || !localView.stashes.empty())return fail(__LINE__);

    // Bind an actual upstream and a parsed PR so hiding a badge is observable.
    constexpr auto repo="octo-lab/desktop";
    auto pulls=mygh::render({{"op","reviewPulls"},{"repo",repo}},Json::array({
        BranchPullDriver::row(72,repo,"main","release"),BranchPullDriver::row(73,repo,"feature/toolbar")}));
    std::vector<Picker::PullRow> loaded;
    for(const auto& item:pulls.at("pulls"))loaded.push_back({item});
    branchPulls.record(h,"",loaded,Json::object());
    if(!branchBadgeReady(h) || text(h,BRANCH_BADGE).find(L"#72")==std::wstring::npos)return fail(__LINE__);
    auto frame=std::make_shared<CheckoutFrame>();
    branchProgress.probe=[frame](mygh::CheckoutPhase phase,size_t done,size_t total){frame->observe(phase,done,total);};
    desktop.start(h,{{"op","checkout"},{"version",initial},{"target","feature/toolbar"},{"strategy","bring"},
        {"expectedTip",desktop.branchTips.at("feature/toolbar")}});
    branchProgress.probe={};
    auto deadline=GetTickCount64()+10000;
    while(!frame->ready && desktop.task.valid() && desktop.task.wait_for(0s)!=std::future_status::ready &&
          GetTickCount64()<deadline){pumpFixturePaint();Sleep(2);}
    branchProgress.tick(h);
    int percent=branchProgress.percent;
    auto amount=std::to_wstring(percent)+L"%",caption=text(h,BRANCH_PICK);
    bool captured=frame->ready && branchProgress.visible() && branchProgress.target==L"feature/toolbar" &&
        percent>0 && percent<100 && percent==int((100*frame->done+frame->total/2)/frame->total) &&
        branchProgress.title.find(amount)!=std::wstring::npos && caption.find(amount)!=std::wstring::npos &&
        caption.find(branchProgress.target)!=std::wstring::npos && !IsWindowVisible(GetDlgItem(h,BRANCH_BADGE)) &&
        !IsWindowEnabled(GetDlgItem(h,BRANCH_PICK)) && !IsWindowEnabled(GetDlgItem(h,REPOSITORY)) &&
        !IsWindowEnabled(GetDlgItem(h,RELOAD)) && shortcut('B',BRANCH_PICK,false) &&
        shortcut('T',REPOSITORY,false) && snapshot(h,L"checkout-progress");
    POINT pos{9,9};MapWindowPoints(GetDlgItem(h,BRANCH_PICK),h,&pos,1);
    auto xy=MAKELPARAM(pos.x,pos.y);
    SendMessageW(h,WM_MOUSEMOVE,0,xy);
    SendMessageW(h,WM_MOUSEHOVER,0,xy);
    captured=captured && listTips.visible && listTips.list==GetDlgItem(h,BRANCH_PICK) &&
        listTips.content==L"feature/toolbar";
    SendMessageW(h,WM_MOUSELEAVE,0,0);
    captured=captured && !listTips.visible;
    frame->release=true;
    if(!captured)std::cerr<<"Checkout frame ready="<<frame->ready.load()<<" percent="<<percent
        <<" caption="<<toUtf8(caption)<<" status="<<toUtf8(text(h,STATUS))<<std::endl;
    bool finished=settle();
    if(!captured || frame->expired || !finished || !restored(L"feature/toolbar") ||
       !shortcut('B',BRANCH_PICK,true) || !shortcut('T',REPOSITORY,true) ||
       !branchBadgeReady(h) || text(h,BRANCH_BADGE).find(L"#73")==std::wstring::npos ||
       desktop.version.at("head")!=desktop.branchTips.at("feature/toolbar") || rows.size()!=1 ||
       rows.front().at("path")!="notes.txt" || !text(h,LOCAL_SUMMARY).empty())return fail(__LINE__);

    set(h,LOCAL_SUMMARY,L"工具栏草稿");
    auto topic=desktop.version;
    desktop.start(h,{{"op","checkout"},{"version",topic},{"target","main"},{"strategy","bring"},
        {"expectedTip",topic.at("head")}});
    bool checking=branchProgress.visible() && branchProgress.target==L"main";
    if(!settle() || !checking || !restored(L"feature/toolbar") || desktop.version!=topic || !branchBadgeReady(h) ||
       text(h,STATUS).find(L"目标分支已更新")==std::wstring::npos || text(h,LOCAL_SUMMARY)!=L"工具栏草稿")return fail(__LINE__);
    // Leave the local edit behind, detach at the parent, then restore from
    // the actual stash UI after returning to the branch that owns the edit.
    auto previous=initial.value("head","");
    auto shortId=wide(previous.substr(0,8));
    desktop.start(h,{{"op","checkoutCommit"},{"target",previous},{"version",topic},{"strategy","leave"},{"confirmed",true}});
    bool detaching=branchProgress.visible() && branchProgress.target==shortId;
    if(!settle() || !detaching || !restored(shortId) ||
       !localView.detached || desktop.version.at("head")!=previous || desktop.returnBranch!="feature/toolbar" ||
       !rows.empty() || IsWindowVisible(GetDlgItem(h,BRANCH_BADGE)))return fail(__LINE__);
    desktop.returnToBranch(h);
    if(!settle() || !restored(L"feature/toolbar") || localView.detached || !rows.empty() ||
       localView.stashes.size()!=1 || text(h,LOCAL_SUMMARY)!=L"工具栏草稿")return fail(__LINE__);
    send(h,STASH_VIEW,BM_CLICK);
    if(!settle() || !localView.stash || localView.files.size()!=1)return fail(__LINE__);
    send(h,STASH_RESTORE,BM_CLICK);
    if(!settle() || !restored(L"feature/toolbar") || rows.size()!=1 || rows.front().at("path")!="notes.txt" ||
       !localView.stashes.empty() || text(h,LOCAL_SUMMARY)!=L"工具栏草稿")return fail(__LINE__);
    std::cout<<"PASS native checkout progress "<<percent<<"%, Ctrl+B/T, PR badge, cancellation, stale tip, detach and stash restore"<<std::endl;
    return true;
}
