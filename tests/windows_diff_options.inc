// Exercise the child panel with the actual patch behind it. No menu shortcuts
// or direct mutation of the currently selected view are required.
void diffOptionsWindows(HWND h) {
    auto check=[](bool ok,int line) {
        if(!ok){std::cerr<<"Diff options failed at line "<<line<<std::endl;std::exit(386);}
    };
    auto button=GetDlgItem(h,DIFF_OPTIONS);
    auto patch=patchView.preview;
    auto selectedLines=patchView.picked();
    SetActiveWindow(h);SetFocus(button);
    send(h,DIFF_OPTIONS,BM_CLICK);
    auto panel=diffPanel.panel;
    RECT box{},anchor{};
    GetWindowRect(panel,&box);GetWindowRect(button,&anchor);
    check(diffPanel.open() && diffPanel.interactive && box.right==anchor.right &&
          box.top>anchor.bottom && box.right-box.left==px(h,250),__LINE__);
    check(GetFocus()==GetDlgItem(panel,DIFF_SPACE) && IsDlgButtonChecked(panel,DIFF_UNIFIED)==BST_CHECKED &&
          IsDlgButtonChecked(panel,DIFF_SPACE)==BST_UNCHECKED && snapshot(h,L"diff-options"),__LINE__);
    for(int id:{DIFF_UNIFIED,DIFF_SPLIT}) {
        DWORD_PTR data=0;
        check(GetWindowSubclass(GetDlgItem(panel,id),dialogButton,1,&data)!=FALSE,__LINE__);
    }
    send(panel,DIFF_SPACE,WM_KEYDOWN,VK_TAB);
    check(GetFocus()==GetDlgItem(panel,DIFF_UNIFIED),__LINE__);
    send(panel,DIFF_UNIFIED,WM_KEYDOWN,VK_RIGHT);
    check(GetFocus()==GetDlgItem(panel,DIFF_SPLIT) && IsDlgButtonChecked(panel,DIFF_SPLIT)==BST_CHECKED &&
          prefs::Settings::read(fixtureSettings).split && localView.splitDiff,__LINE__);
    send(panel,DIFF_SPLIT,WM_KEYDOWN,VK_TAB);
    check(GetFocus()==GetDlgItem(panel,DIFF_SYNTAX) && IsDlgButtonChecked(panel,DIFF_SYNTAX)==BST_CHECKED &&
          !patchView.spans.empty(),__LINE__);
    auto before=desktop.version;
    auto row=send(h,PATCH_VIEW,LB_GETCURSEL);
    send(panel,DIFF_SYNTAX,WM_KEYDOWN,VK_RETURN);
    check(diffPanel.open() && IsDlgButtonChecked(panel,DIFF_SYNTAX)==BST_UNCHECKED && patchView.spans.empty() &&
          !prefs::Settings::read(fixtureSettings).highlightCode && snapshot(h,L"diff-options-plain"),__LINE__);
    send(panel,DIFF_SYNTAX,BM_CLICK);
    check(!patchView.spans.empty() && prefs::Settings::read(fixtureSettings).highlightCode && !desktop.task.valid() &&
          patchView.picked()==selectedLines && patchView.preview==patch && desktop.version==before &&
          send(h,PATCH_VIEW,LB_GETCURSEL)==row,__LINE__);
    send(panel,DIFF_SYNTAX,WM_KEYDOWN,VK_TAB);
    check(GetFocus()==GetDlgItem(panel,DIFF_FIND),__LINE__);
    send(panel,DIFF_FIND,WM_KEYDOWN,VK_TAB);
    check(GetFocus()==GetDlgItem(panel,DIFF_REVIEW) && IsWindowEnabled(GetDlgItem(panel,DIFF_REVIEW)),__LINE__);
    send(panel,DIFF_REVIEW,WM_KEYDOWN,VK_RETURN);
    check(!diffPanel.open() && patchView.reviewing && GetFocus()==GetDlgItem(h,PATCH_VIEW) &&
          patchView.picked()==selectedLines && !desktop.task.valid(),__LINE__);
    send(h,REVIEW_CLOSE,BM_CLICK);
    send(h,DIFF_OPTIONS,BM_CLICK);
    send(panel,DIFF_FIND,BM_CLICK);
    check(!diffPanel.open() && localView.findDiff && GetFocus()==GetDlgItem(h,DIFF_QUERY),__LINE__);
    send(h,DIFF_QUERY,WM_KEYDOWN,VK_ESCAPE);
    check(!localView.findDiff,__LINE__);
    send(h,DIFF_OPTIONS,BM_CLICK);
    send(panel,DIFF_SPACE,WM_KEYDOWN,VK_ESCAPE);
    check(!diffPanel.open() && GetFocus()==button,__LINE__);
    send(h,DIFF_OPTIONS,BM_CLICK);send(h,DIFF_OPTIONS,BM_CLICK);
    check(!diffPanel.open(),__LINE__);
    // A stale settings writer must not overwrite another window's settings.
    auto changed=preferences;
    changed.tabs=8;
    changed.save(fixtureSettings,preferences);
    send(h,DIFF_OPTIONS,BM_CLICK);
    send(panel,DIFF_UNIFIED,BM_CLICK);
    check(diffPanel.temporary && !localView.splitDiff && prefs::Settings::read(fixtureSettings)==changed,__LINE__);
    send(panel,DIFF_SYNTAX,BM_CLICK);
    check(diffPanel.temporary && patchView.spans.empty() && prefs::Settings::read(fixtureSettings)==changed,__LINE__);
    send(panel,DIFF_SYNTAX,BM_CLICK);
    preferences.save(fixtureSettings,changed);
    send(panel,DIFF_SPLIT,BM_CLICK);
    check(!diffPanel.temporary && !desktop.task.valid() && patchView.picked()==selectedLines &&
          patchView.preview==patch && snapshot(h,L"diff-options-split"),__LINE__);
    SetFocus(GetDlgItem(h,PATCH_VIEW));
    check(!diffPanel.open(),__LINE__);
}
