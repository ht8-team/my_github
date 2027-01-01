// Exercise modal controls without depending on the catalog's worker or data model.
// Git records the unfiltered reflog IDs before this window opens.
struct StashCatalogDriver {
    enum Action { SearchCancel,SelectFile,Reopen,Keep,Discard } action;
    int step=0;
    bool done=false;
    ULONGLONG deadline=GetTickCount64()+15000;
    static void check(bool ok,int line) {
        if(ok)return;
        std::cerr<<"Stash catalog failed at "<<line<<" entries="<<localView.stashes.size()
                 <<" position="<<desktop.stashPosition<<" file="<<desktop.fileIndex<<std::endl;
        std::exit(513);
    }
    static void copy(HWND dlg,int button,const std::wstring& value) {
        check(IsWindowVisible(GetDlgItem(dlg,button)) && IsWindowEnabled(GetDlgItem(dlg,button)),__LINE__);
        auto sequence=GetClipboardSequenceNumber();
        send(dlg,button,BM_CLICK);
        check(GetClipboardSequenceNumber()!=sequence && copiedText(dlg,value),__LINE__);
    }
    void drop(HWND dlg) {
        check(GetFocus()==GetDlgItem(dlg,IDCANCEL) && text(dlg,IDOK).find(L"丢弃")!=std::wstring::npos &&
              IsWindowVisible(GetDlgItem(dlg,IDOK)) && IsWindowEnabled(GetDlgItem(dlg,IDOK)) &&
              IsWindowVisible(GetDlgItem(dlg,STASH_DROP_FILES)) && send(dlg,STASH_DROP_FILES,LB_GETCOUNT)==2,__LINE__);
        done=true;
        if(action==Keep) {
            check(snapshot(dlg,L"stash-drop"),__LINE__);
            check(send(dlg,STASH_DROP_FILES,LB_SETCURSEL,0)==0,__LINE__);
            copy(dlg,FILE_COPY_RELATIVE,L"src/layout.cpp");
            check(send(dlg,STASH_DROP_FILES,LB_SETCURSEL,1)==1,__LINE__);
            copy(dlg,FILE_COPY_RELATIVE,L"docs/restore-notes.md");
        }
        send(dlg,action==Keep?IDCANCEL:IDOK,BM_CLICK);
    }
    void catalog(HWND dlg) {
        auto sha=[](size_t i){return wide(localView.stashes.at(i).at("sha").get<std::string>());};
        auto count=send(dlg,ITEMS,LB_GETCOUNT);
        if(!step) {
            if(count==0 || !IsWindowEnabled(GetDlgItem(dlg,IDOK)))return; // Wait for the first page.
            check(GetFocus()==GetDlgItem(dlg,QUERY) && count==3 && send(dlg,ITEMS,LB_GETCURSEL)==(action==Reopen?1:0) &&
                  !text(dlg,RANGE_COUNT).empty() && !IsWindowVisible(GetDlgItem(dlg,RANGE_MORE)) &&
                  IsWindowVisible(GetDlgItem(dlg,ITEMS)) && IsWindowEnabled(GetDlgItem(dlg,IDOK)),__LINE__);
            if(action==Reopen) {
                done=true;
                copy(dlg,RANGE_COPY,sha(1));
                send(dlg,IDCANCEL,BM_CLICK);return;
            }
            if(action==SearchCancel) {
                check(snapshot(dlg,L"stash-catalog"),__LINE__);
                copy(dlg,RANGE_COPY,sha(0));
                step=1;set(dlg,QUERY,L"external.txt");return;
            }
            step=2;set(dlg,QUERY,L"restore-notes.md");return;
        }
        if(step==1) {
            if(count==3)return;
            check(count==0 && IsWindowVisible(GetDlgItem(dlg,OPT_EMPTY)) &&
                  !IsWindowEnabled(GetDlgItem(dlg,IDOK)) && !IsWindowEnabled(GetDlgItem(dlg,RANGE_COPY)),__LINE__);
            step=2;set(dlg,QUERY,sha(2).substr(0,12));return;
        }
        if(count==0 || count==3)return;
        check(count==1 && send(dlg,ITEMS,LB_GETCURSEL)==0 && !IsWindowVisible(GetDlgItem(dlg,OPT_EMPTY)) &&
              IsWindowVisible(GetDlgItem(dlg,ITEMS)) && IsWindowEnabled(GetDlgItem(dlg,IDOK)),__LINE__);
        done=true;
        if(action==SelectFile)check(snapshot(dlg,L"stash-catalog-filter"),__LINE__);
        copy(dlg,RANGE_COPY,sha(action==SearchCancel?2:1));
        send(dlg,action==SearchCancel?IDCANCEL:IDOK,BM_CLICK);
    }
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<StashCatalogDriver*>(GetPropW(owner,L"StashCatalogDriver"));
        if(!self)return;
        auto dlg=pickerTestPopup(owner);
        if(GetTickCount64()>=self->deadline) {
            std::cerr<<"Stash dialog timeout, action="<<self->action<<" step="<<self->step
                     <<" focus="<<GetDlgCtrlID(GetFocus())<<std::endl;
            check(false,__LINE__);
        }
        if(self->done || !dlg || dlg==owner || !IsWindowVisible(dlg))return;
        if(self->action==Keep || self->action==Discard) {
            if(GetDlgItem(dlg,STASH_DROP_FILES))self->drop(dlg);
        } else if(GetDlgItem(dlg,RANGE_COUNT) && GetDlgItem(dlg,QUERY))self->catalog(dlg);
    }
    void run(HWND h,const auto& settle) {
        int button=action==Keep || action==Discard?STASH_DROP:STASH_CHOOSE;
        check(IsWindowVisible(GetDlgItem(h,button)) && IsWindowEnabled(GetDlgItem(h,button)),__LINE__);
        check(SetPropW(h,L"StashCatalogDriver",this) && SetTimer(h,293,40,tick),__LINE__);
        if(action==Reopen) {
            SetFocus(GetDlgItem(h,LOG_FILES));
            BYTE prior[256]{},keys[256]{};keys[VK_CONTROL]=keys[VK_MENU]=0x80;
            check(GetKeyboardState(prior) && SetKeyboardState(keys),__LINE__);
            send(h,LOG_FILES,WM_SYSKEYDOWN,'H');
            check(SetKeyboardState(prior),__LINE__);
            if(!done) {
                MSG msg{};
                check(PeekMessageW(&msg,h,WM_COMMAND,WM_COMMAND,PM_REMOVE) && LOWORD(msg.wParam)==STASH_CHOOSE,__LINE__);
                DispatchMessageW(&msg);
            }
        } else send(h,button,BM_CLICK);
        check(settle() && done,__LINE__);
        KillTimer(h,293);RemovePropW(h,L"StashCatalogDriver");
    }
};
void stashCatalogWindows(HWND h,bool night,const auto& settle) {
    using Driver=StashCatalogDriver;
    auto check=Driver::check;
    const auto root=std::filesystem::absolute(night?"stash-catalog-dark":"stash-catalog-light");
    std::ifstream ids(root/".git"/"catalog-ids");
    std::string latest,external,middle,oldest;
    check(bool(ids>>latest>>external>>middle>>oldest) && external!=middle,__LINE__);
    desktop.open(h,utfPath(root));
    check(settle() && localMode && !localLog && !localView.stash && rows.empty() &&
          desktop.version.at("branch")=="main" && localView.stashes.size()==3 &&
          localView.stashes.at(0).at("sha")==latest && localView.stashes.at(1).at("sha")==middle &&
          localView.stashes.at(2).at("sha")==oldest && IsWindowVisible(GetDlgItem(h,STASH_VIEW)) &&
          !IsWindowVisible(GetDlgItem(h,STASH_CHOOSE)),__LINE__);
    set(h,LOCAL_SUMMARY,L"调整仓库侧栏");
    set(h,LOCAL_BODY,L"保留选中的文件和滚动位置");
    const auto draft=desktop.draft(h);
    check(draft.title==L"调整仓库侧栏" && draft.body==L"保留选中的文件和滚动位置",__LINE__);
    const auto original=localView.stashes,version=desktop.version;
    auto unchanged=[&]{return desktop.version==version && desktop.draft(h)==draft && rows.empty() && !localLog;};
    auto newest=[&] {
        return unchanged() && localView.stash && localView.stashes==original && desktop.stashPosition==0 &&
            text(h,STASH_CHOOSE).find(L"1 / 3")!=std::wstring::npos && localView.files.size()==1 &&
            localView.files.at(0).at("title")=="src/sidebar.cpp";
    };
    auto selectedNotes=[&] {
        return unchanged() && localView.stash && localView.stashes==original && desktop.stashPosition==1 &&
            text(h,STASH_CHOOSE).find(L"2 / 3")!=std::wstring::npos && localView.files.size()==2 &&
            desktop.fileIndex==1 && send(h,LOG_FILES,LB_GETCURSEL)==1 &&
            localView.files.at(1).at("title")=="docs/restore-notes.md" && IsWindowVisible(GetDlgItem(h,PATCH_VIEW)) &&
            std::any_of(patchView.lines.begin(),patchView.lines.end(),[](const auto& line) {
                return line.kind==L'+' && line.value==L"保留选中的文件，并恢复侧栏位置。";
            });
    };
    send(h,STASH_VIEW,BM_CLICK);
    check(settle() && newest(),__LINE__);
    // The worker may already be done, but the UI has not consumed its result yet.
    auto requestStep=[&](int button) {
        const auto position=desktop.stashPosition;
        const auto file=desktop.fileIndex;
        const auto files=localView.files;
        check(IsWindowVisible(GetDlgItem(h,button)) && IsWindowEnabled(GetDlgItem(h,button)),__LINE__);
        send(h,button,BM_CLICK);
        check(desktop.task.valid() && desktop.operation=="stashPreview" && desktop.stashPosition==position &&
              desktop.fileIndex==file && localView.files==files,__LINE__);
    };
    requestStep(STASH_NEXT);
    check(settle() && unchanged() && desktop.stashPosition==1 && desktop.fileIndex==0 &&
          localView.files.size()==2 && localView.files.at(0).at("title")=="src/layout.cpp" &&
          send(h,LOG_FILES,LB_GETCURSEL)==0 && text(h,STASH_CHOOSE).find(L"2 / 3")!=std::wstring::npos,__LINE__);
    // Return from a nonzero file index to catch a premature reset to the first file.
    check(send(h,LOG_FILES,LB_SETCURSEL,1)==1,__LINE__);
    SendMessageW(h,WM_COMMAND,MAKEWPARAM(LOG_FILES,LBN_SELCHANGE),(LPARAM)GetDlgItem(h,LOG_FILES));
    check(settle() && selectedNotes(),__LINE__);
    requestStep(STASH_PREV);
    check(settle() && newest() && desktop.fileIndex==0 && send(h,LOG_FILES,LB_GETCURSEL)==0,__LINE__);
    Driver{Driver::SearchCancel}.run(h,settle);
    check(newest(),__LINE__);
    Driver{Driver::SelectFile}.run(h,settle);
    check(selectedNotes() && snapshot(h,L"stash-selected"),__LINE__);
    Driver{Driver::Reopen}.run(h,settle);
    check(selectedNotes(),__LINE__);
    Driver{Driver::Keep}.run(h,settle);
    check(selectedNotes(),__LINE__);
    Driver{Driver::Discard}.run(h,settle);
    check(unchanged() && !localView.stash && !IsWindowVisible(GetDlgItem(h,STASH_CHOOSE)) &&
          localView.stashes.size()==2 && localView.stashes.at(0).at("sha")==latest &&
          localView.stashes.at(1).at("sha")==oldest && IsWindowVisible(GetDlgItem(h,STASH_VIEW)),__LINE__);
    std::cout<<"PASS stash search, SHA copy, keyboard reopen, draft preservation and selective drop"<<std::endl;
}
