// Dispatch selections without consuming the completed Git future. Advance
// only the paint deadline, independent of machine speed and timer cadence.
void diffTransitionWindows(HWND h,const auto& settle) {
    auto check=[](bool ok,int line) {
        if(!ok){std::cerr<<"Diff transition failed at line "<<line<<std::endl;std::exit(431);}
    };
    auto choose=[&](int i) {
        send(h,ITEMS,LB_SETCURSEL,i);
        SendMessageW(h,WM_COMMAND,MAKEWPARAM(ITEMS,LBN_SELCHANGE),0);
    };
    auto& waiting=patchView.transition;
    auto before=desktop.version;
    auto selectedLines=patchView.picked();
    auto original=patchView.preview;
    auto list=GetDlgItem(h,PATCH_VIEW);
    check(!original.empty() && !waiting.deadline && desktop.cursor==1,__LINE__);
    patchView.selectCode(list,false);
    check(patchView.hasTextSelection(),__LINE__);
    choose(0);
    auto deadline=waiting.deadline;
    auto frame=waiting.frame.get();
    check(deadline && frame && desktop.task.valid() && desktop.cursor==0 &&
        patchView.lines.empty() && patchView.preview.empty() && patchView.headers.empty() &&
        !patchView.hasTextSelection() && patchView.hits.empty() && !patchView.total &&
        !IsWindowEnabled(GetDlgItem(h,LOCAL_HUNK)) && !IsWindowEnabled(GetDlgItem(h,LOCAL_STAGE)),__LINE__);
    waiting.tick(h,deadline-1);
    check(!waiting.slow && waiting.frame.get()==frame && snapshot(h,L"diff-switch"),__LINE__);
    send(h,PATCH_VIEW,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(14,35));
    send(h,PATCH_VIEW,WM_LBUTTONUP,0,MAKELPARAM(14,35));
    for(int key:{VK_SPACE,VK_RETURN,VK_DELETE})send(h,PATCH_VIEW,WM_KEYDOWN,key);
    check(!desktop.deferred && !desktop.canPickLines() && GetCapture()!=list &&
        GetFocus()==GetDlgItem(h,ITEMS) && patchView.discardTarget(1,false,true).empty(),__LINE__);
    choose(1);choose(2);
    check(desktop.previewQueued && desktop.cursor==2 && waiting.deadline==deadline &&
        waiting.frame.get()==frame && text(h,DIFF_COPY).find(L"workspace.hpp")!=std::wstring::npos,__LINE__);
    checkDiffHeader(h,L"src/workspace.hpp",listTips);
    waiting.tick(h,deadline);
    check(waiting.slow && !waiting.frame && snapshot(h,L"diff-loading"),__LINE__);
    check(settle() && !waiting.deadline && !waiting.frame && !desktop.previewQueued &&
        desktop.cursor==2 && !patchView.lines.empty() &&
        std::any_of(patchView.lines.begin(),patchView.lines.end(),[](const auto& line) {
            return line.kind==L'+' && line.value.starts_with(L"void loadPinned(");
        }),__LINE__);
    choose(1);
    check(waiting.frame && !waiting.slow && settle() && !waiting.deadline && !waiting.frame &&
        patchView.preview==original && patchView.picked()==selectedLines &&
        desktop.version==before && desktop.staged==1 && IsWindowEnabled(GetDlgItem(h,LOCAL_HUNK)),__LINE__);
    std::cout<<"PASS diff switching: read-only frame, delay, latest selection and original line keys"<<std::endl;
}
