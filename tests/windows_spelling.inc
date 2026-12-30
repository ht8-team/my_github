// Exercise native controls with deterministic suggestions even on a Server
// image without optional dictionaries. --spelling probes the actual COM API.
void spellingWindows(HWND h) {
    auto check=CreditDriver::check;
    auto summary=GetDlgItem(h,LOCAL_SUMMARY),body=GetDlgItem(h,LOCAL_BODY);
    std::wstring title=L"Fix speling in settings",note=L"更新提示文案\r\nKeep the mesage clear.";
    auto data=[&] {
        return winspelling::Result{L"en-US",{
            {LOCAL_SUMMARY,{title.find(L"speling"),L"speling"},{L"spelling",L"spieling"}},
            {LOCAL_BODY,{note.find(L"mesage"),L"mesage"},{L"message"}}}};
    };
    spelling.testing=true;
    spelling.poll(h);
    set(h,LOCAL_SUMMARY,title);set(h,LOCAL_BODY,note);
    SetFocus(summary);send(h,LOCAL_SUMMARY,EM_SETSEL,0,0);
    auto start=[&] {
        spelling.due=0;spelling.poll(h);check(spelling.worker.valid(),__LINE__);
    };
    start();
    set(h,LOCAL_SUMMARY,L"Different");
    spelling.simulated.set_value(data());spelling.poll(h);
    check(!spelling.ready && spelling.result.marks.empty(),__LINE__);
    set(h,LOCAL_SUMMARY,title);
    send(h,LOCAL_SUMMARY,WM_IME_STARTCOMPOSITION);
    spelling.due=0;spelling.poll(h);
    check(!spelling.worker.valid(),__LINE__);
    send(h,LOCAL_SUMMARY,WM_IME_ENDCOMPOSITION);
    set(h,LOCAL_SUMMARY,title);
    start();
    spelling.simulated.set_value(data());spelling.poll(h);
    send(h,LOCAL_SUMMARY,EM_SETSEL,0,0);
    check(spelling.ready && spelling.result.marks.size()==2 && snapshot(h,L"commit-spelling"),__LINE__);
    auto pos=send(h,LOCAL_SUMMARY,EM_POSFROMCHAR,5);
    POINT point{short(LOWORD(pos))+1,short(HIWORD(pos))+4};
    check(spelling.hit(h,LOCAL_SUMMARY,&point).has_value(),__LINE__);
    point.x=-1;check(!spelling.hit(h,LOCAL_SUMMARY,&point),__LINE__);
    send(h,LOCAL_SUMMARY,WM_KEYDOWN,VK_F7);
    auto target=spelling.context(h,LOCAL_SUMMARY);
    check(target.mark && target.range.first==4 && target.range.last==11,__LINE__);
    auto popup=spelling.menu(h,target);
    check(GetMenuState(popup,CommitSpelling::First,MF_BYCOMMAND)!=UINT(-1) &&
          (GetMenuState(popup,COMMIT_SPELLING,MF_BYCOMMAND)&MF_CHECKED) &&
          GetMenuState(popup,CommitSpelling::Copy,MF_BYCOMMAND)==MF_ENABLED,__LINE__);
    DestroyMenu(popup);
    send(h,LOCAL_SUMMARY,WM_KEYDOWN,VK_F7);
    check(GetFocus()==body && spelling.selection(h,LOCAL_BODY).first==note.find(L"mesage"),__LINE__);
    spelling.jump(h,LOCAL_BODY,true);
    check(GetFocus()==summary && spelling.context(h,LOCAL_SUMMARY).mark.has_value(),__LINE__);
    auto previous=selected;selected=previous?0:1;
    spelling.apply(h,target,CommitSpelling::First);selected=previous;
    check(text(h,LOCAL_SUMMARY)==title,__LINE__);
    spelling.apply(h,target,CommitSpelling::First);
    check(text(h,LOCAL_SUMMARY)==L"Fix spelling in settings" && text(h,LOCAL_BODY)==note &&
        send(h,LOCAL_SUMMARY,EM_CANUNDO) && spelling.result.marks.empty(),__LINE__);
    send(h,LOCAL_SUMMARY,WM_UNDO);
    check(text(h,LOCAL_SUMMARY)==title,__LINE__);
    send(h,LOCAL_SUMMARY,EM_SETSEL,4,11);
    spelling.apply(h,target,CommitSpelling::First);
    check(text(h,LOCAL_SUMMARY)==title,__LINE__);
    start();spelling.simulated.set_value(data());spelling.poll(h);
    spelling.apply(h,spelling.context(h,LOCAL_SUMMARY),CommitSpelling::Ignore);
    check(spelling.result.marks.size()==1 && text(h,LOCAL_SUMMARY)==title,__LINE__);
    desktop.toggleCommitOption(h,COMMIT_SPELLING);
    auto options=commitOptionsMenu();
    check(!preferences.commitSpelling && !prefs::Settings::read(settingsFolder()).commitSpelling &&
          !(GetMenuState(options,COMMIT_SPELLING,MF_BYCOMMAND)&MF_CHECKED) && spelling.result.marks.empty(),__LINE__);
    DestroyMenu(options);
    spelling.apply(h,spelling.context(h,LOCAL_SUMMARY),COMMIT_SPELLING);
    check(preferences.commitSpelling && prefs::Settings::read(settingsFolder()).commitSpelling,__LINE__);
    start();spelling.simulated.set_value({});spelling.poll(h);
    send(h,LOCAL_SUMMARY,WM_KEYDOWN,VK_F7);
    check(text(h,STATUS).find(L"词典不可用")!=std::wstring::npos &&
          IsWindowEnabled(GetDlgItem(h,LOCAL_COMMIT)) && text(h,LOCAL_BODY)==note,__LINE__);
    spelling.testing=false;
    set(h,LOCAL_SUMMARY,L"");set(h,LOCAL_BODY,L"");set(h,STATUS,L"");
}
