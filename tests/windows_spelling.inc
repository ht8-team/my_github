struct DictionaryDriver {
    enum Action {Cancel,Save,Stale,Remove} action;
    bool done=false;
    ULONGLONG deadline=GetTickCount64()+12000;
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<DictionaryDriver*>(GetPropW(owner,L"DictionaryDriver"));
        if(!self || self->done)return;
        auto check=CreditDriver::check;
        check(GetTickCount64()<self->deadline,__LINE__);
        auto h=GetWindow(owner,GW_ENABLEDPOPUP);
        if(!h || h==owner || !IsWindowVisible(h) || !GetDlgItem(h,DICTIONARY_COUNT))return;
        self->done=true;
        auto active=[&](int id){return IsWindowEnabled(GetDlgItem(h,id))!=FALSE;};
        check(!active(IDOK) && !active(DICTIONARY_ADD) && GetFocus()==GetDlgItem(h,QUERY),__LINE__);
        if(self->action==Remove) {
            check(send(h,ITEMS,LB_GETCOUNT)==3,__LINE__);
            set(h,QUERY,L"LIB");
            check(send(h,ITEMS,LB_GETCOUNT)==1 && active(DICTIONARY_REMOVE),__LINE__);
            send(h,DICTIONARY_REMOVE,BM_CLICK);
            check(IsWindowVisible(GetDlgItem(h,OPT_EMPTY)) && !active(DICTIONARY_REMOVE),__LINE__);
            set(h,QUERY,L"");
            check(send(h,ITEMS,LB_GETCOUNT)==2,__LINE__);
            send(h,DICTIONARY_REMOVE,BM_CLICK);send(h,DICTIONARY_REMOVE,BM_CLICK);
            check(active(IDOK) && !active(DICTIONARY_REMOVE) && snapshot(h,L"commit-dictionary-empty"),__LINE__);
            send(h,IDOK,BM_CLICK);return;
        }
        check(send(h,ITEMS,LB_GETCOUNT)==1,__LINE__);
        set(h,QUERY,L"Speling");check(!active(DICTIONARY_ADD),__LINE__);
        set(h,QUERY,L"words.txt");check(!active(DICTIONARY_ADD) && !active(DICTIONARY_REMOVE),__LINE__);
        set(h,QUERY,std::wstring(49,L'a'));check(!active(DICTIONARY_ADD),__LINE__);
        for(auto value:{L"Libgit",L"protobuf"}) {
            set(h,QUERY,value);check(active(DICTIONARY_ADD),__LINE__);
            send(h,DICTIONARY_ADD,BM_CLICK);
            check(active(IDOK) && text(h,QUERY).empty(),__LINE__);
        }
        check(send(h,ITEMS,LB_GETCOUNT)==3,__LINE__);
        if(self->action==Save)check(snapshot(h,L"commit-dictionary"),__LINE__);
        set(h,QUERY,L"PROTOBUF");
        check(!active(DICTIONARY_ADD) && send(h,ITEMS,LB_GETCOUNT)==1,__LINE__);
        if(self->action==Stale) {
            auto previous=selected;selected=previous?0:1;
            send(h,IDOK,BM_CLICK);selected=previous;
        } else send(h,self->action==Cancel?IDCANCEL:IDOK,BM_CLICK);
    }
    void run(HWND h) {
        auto check=CreditDriver::check;
        check(SetPropW(h,L"DictionaryDriver",this) && SetTimer(h,287,40,tick),__LINE__);
        if(action==Cancel)spelling.apply(h,spelling.context(h,LOCAL_SUMMARY),COMMIT_DICTIONARY);
        else desktop.toggleCommitOption(h,COMMIT_DICTIONARY);
        KillTimer(h,287);RemovePropW(h,L"DictionaryDriver");
        check(done,__LINE__);
    }
};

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
          GetMenuState(popup,CommitSpelling::Learn,MF_BYCOMMAND)==MF_ENABLED &&
          GetMenuState(popup,COMMIT_DICTIONARY,MF_BYCOMMAND)==MF_ENABLED &&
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
    check(send(h,LOCAL_SUMMARY,EM_REDO) && text(h,LOCAL_SUMMARY)==L"Fix spelling in settings",__LINE__);
    check(send(h,LOCAL_SUMMARY,EM_UNDO) && text(h,LOCAL_SUMMARY)==title,__LINE__);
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
    start();spelling.simulated.set_value(data());spelling.poll(h);
    send(h,LOCAL_SUMMARY,EM_SETSEL,4,11);
    auto learn=spelling.context(h,LOCAL_SUMMARY);
    auto before=preferences;
    auto owner=settingsOwner();
    check(learn.mark && preferences.dictionary(owner).empty(),__LINE__);
    selected=previous?0:1;
    spelling.apply(h,learn,CommitSpelling::Learn);
    check(preferences==before,__LINE__);
    selected=previous;
    optionsUnavailable=true;spelling.apply(h,learn,CommitSpelling::Learn);optionsUnavailable=false;
    check(preferences==before && spelling.result.marks.size()==2,__LINE__);
    spelling.apply(h,learn,CommitSpelling::Learn);
    auto learned=preferences;
    check(learned.dictionary(owner)==mygh::spelling::Dictionary{"speling"} &&
        prefs::Settings::read(settingsFolder())==learned && text(h,LOCAL_SUMMARY)==title &&
        text(h,LOCAL_BODY)==note && spelling.result.marks.empty(),__LINE__);
    set(h,LOCAL_SUMMARY,L"Speling");set(h,LOCAL_BODY,L"speling");
    spelling.due=0;spelling.poll(h);
    check(spelling.ready && !spelling.worker.valid() && spelling.result.marks.empty(),__LINE__);
    DictionaryDriver{DictionaryDriver::Cancel}.run(h);
    DictionaryDriver{DictionaryDriver::Stale}.run(h);
    check(preferences==learned && prefs::Settings::read(settingsFolder())==learned,__LINE__);
    DictionaryDriver{DictionaryDriver::Save}.run(h);
    check(preferences.dictionary(owner)==mygh::spelling::Dictionary{"speling","libgit","protobuf"} &&
        prefs::Settings::read(settingsFolder())==preferences,__LINE__);
    DictionaryDriver{DictionaryDriver::Remove}.run(h);
    check(preferences==before && prefs::Settings::read(settingsFolder())==before &&
        text(h,LOCAL_SUMMARY)==L"Speling" && text(h,LOCAL_BODY)==L"speling",__LINE__);
    start();spelling.simulated.set_value({});spelling.poll(h);
    std::cout<<"PASS native commit dictionary learning, filtering, account changes and removal"<<std::endl;
    set(h,LOCAL_SUMMARY,title);set(h,LOCAL_BODY,note);
    start();spelling.simulated.set_value({});spelling.poll(h);
    send(h,LOCAL_SUMMARY,WM_KEYDOWN,VK_F7);
    check(text(h,STATUS).find(L"词典不可用")!=std::wstring::npos &&
          IsWindowEnabled(GetDlgItem(h,LOCAL_COMMIT)) && text(h,LOCAL_BODY)==note,__LINE__);
    spelling.testing=false;
    set(h,LOCAL_SUMMARY,L"");set(h,LOCAL_BODY,L"");set(h,STATUS,L"");
}
