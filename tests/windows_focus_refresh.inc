void focusRefreshWindows(HWND h,const std::filesystem::path& root,const auto& tick,const auto& settle) {
    auto check=[](bool ok,int line) {
        if(!ok){std::cerr<<"Focus refresh check failed at "<<line<<std::endl;std::exit(429);}
    };
    auto leave=[&]{SendMessageW(h,WM_ACTIVATEAPP,FALSE,0);};
    auto back=[&]{SendMessageW(h,WM_ACTIVATEAPP,TRUE,0);};
    auto folder=desktop.path;
    auto before=desktop.version;
    auto originalLibrary=repoLibrary;
    auto file=root/L"review.txt",another=root/L"added.txt";
    check(!std::filesystem::exists(file) && !std::filesystem::exists(another),__LINE__);
    leave();
    std::ofstream(file)<<"old line\nretain me\n";
    back();
    check(focusRefresh.pending && !focusRefresh.worker.valid(),__LINE__);
    leave();back();tick();
    check(rows.size()==1 && patchView.total==2 && patchView.checked==2 &&
        patchView.preview.find("old line")!=std::string::npos,__LINE__);
    set(h,LOCAL_SUMMARY,L"保留编辑中的草稿");
    set(h,LOCAL_BODY,L"保留说明");
    desktop.filterCommand(h,CF_TOGGLE_BAR);
    set(h,CF_QUERY,L"txt");
    SetFocus(GetDlgItem(h,LOCAL_SUMMARY));
    send(h,LOCAL_SUMMARY,EM_SETSEL,1,4);
    auto draft=desktop.draft(h);
    auto rev=patchView.revision;
    leave();back();tick();
    check(patchView.revision==rev && desktop.draft(h)==draft,__LINE__);
    leave();
    std::ofstream(another)<<"outside\n";
    back();tick();
    check(rows.size()==2 && desktop.cursor==1 && rows.at(1).at("path")=="review.txt" &&
        !localView.chosen(rows.at(0)) && localView.chosen(rows.at(1)) && changeList.query==L"txt" &&
        desktop.draft(h)==draft && GetFocus()==GetDlgItem(h,LOCAL_SUMMARY) &&
        send(h,LOCAL_SUMMARY,EM_GETSEL)==MAKELONG(1,4),__LINE__);
    auto key=std::find_if(patchView.lines.begin(),patchView.lines.end(),[](const auto& line){return line.key!=0;});
    check(key!=patchView.lines.end(),__LINE__);
    int index=int(key-patchView.lines.begin());
    check(patchView.changeRange(index,index,false),__LINE__);
    desktop.linesChanged(h);
    check(localView.parts.contains("review.txt") && patchView.checked==1,__LINE__);
    leave();
    std::ofstream(file)<<"new line\nretain me\n";
    back();tick();
    check(patchView.preview.find("new line")!=std::string::npos && !patchView.checked &&
        !localView.parts.contains("review.txt") && desktop.draft(h)==draft && desktop.version==before &&
        snapshot(h,L"focus-refresh"),__LINE__);
    std::cout<<"PASS focus refresh preserved filter, caret, draft and file, excluded a new file and cleared stale lines"<<std::endl;

    preferences.refreshOnFocus=false;
    leave();std::filesystem::remove(another);back();tick();
    check(rows.size()==2,__LINE__);
    preferences.refreshOnFocus=true;
    leave();back();
    focusRefresh.due=1;
    EnableWindow(h,FALSE);focusRefresh.poll(h);
    check(!focusRefresh.worker.valid() && focusRefresh.pending,__LINE__);
    EnableWindow(h,TRUE);focusRefresh.poll(h);
    check(focusRefresh.worker.valid(),__LINE__);
    // An explicit tab switch wins even if the background read finishes first.
    desktop.command(h,LOCAL_HISTORY,0);tick();
    check(localLog && !rows.empty() && localView.files.size()>=2,__LINE__);
    send(h,LOG_FILES,LB_SETCURSEL,1);
    desktop.command(h,LOG_FILES,LBN_SELCHANGE);
    check(settle() && desktop.fileIndex==1,__LINE__);
    localView.expanded=true;arrange(h);
    const auto sha=rows.at(desktop.cursor).at("sha");
    Json tag={{"op","createTag"},{"version",desktop.version},{"name","focus-test"},{"sha",sha},{"confirmed",true}};
    leave();
    check(mygh::local(folder,tag).value("ok",false),__LINE__);
    back();tick();
    check(localLog && desktop.changeCount==1 && localView.tagNames.contains("focus-test") &&
        rows.at(desktop.cursor).at("sha")==sha && desktop.fileIndex==1 && localView.expanded,__LINE__);
    tag["op"]="deleteTag";tag["target"]=sha;
    leave();
    check(mygh::local(folder,tag).value("ok",false) && std::filesystem::remove(file),__LINE__);
    back();tick();
    check(localLog && !desktop.changeCount && !localView.tagNames.contains("focus-test") &&
        desktop.version==before && originalLibrary==repoLibrary,__LINE__);
    desktop.command(h,LOCAL_CHANGES,0);
    check(settle() && rows.empty() && desktop.draft(h)==draft,__LINE__);
    if(changeList.open)desktop.filterCommand(h,CF_TOGGLE_BAR);
    desktop.restoreDraft(h,{});
    std::cout<<"PASS focus refresh ignored stale work, deferred during modal UI, followed history tags and preserved commit file"<<std::endl;
}

void historyPositionWindows(HWND h,const auto& settle) {
    auto check=[](bool ok,int line) {
        if(!ok){std::cerr<<"History position check failed at "<<line<<std::endl;std::exit(430);}
    };
    auto choose=[&](int index) {
        send(h,ITEMS,LB_SETCURSEL,index);
        SendMessageW(h,WM_COMMAND,MAKEWPARAM(ITEMS,LBN_SELCHANGE),0);
        check(settle() && desktop.cursor==index,__LINE__);
    };
    auto activate=[&] {
        SendMessageW(h,WM_ACTIVATEAPP,TRUE,0);
        check(focusRefresh.pending.has_value(),__LINE__);
        focusRefresh.due=1;
        for(int i=0;i<500 && (focusRefresh.pending || focusRefresh.worker.valid() || desktop.task.valid());++i) {
            Sleep(10);desktop.poll(h);focusRefresh.poll(h);
        }
        check(!focusRefresh.pending && !focusRefresh.worker.valid() && !desktop.task.valid(),__LINE__);
    };
    check(desktop.checkout.is_object() && preferences.refreshOnFocus,__LINE__);
    choose(105);
    check(localView.files.size()==2,__LINE__);
    send(h,LOG_FILES,LB_SETCURSEL,1);
    desktop.command(h,LOG_FILES,LBN_SELCHANGE);
    check(settle() && desktop.fileIndex==1,__LINE__);
    localView.expanded=true;arrange(h);
    send(h,ITEMS,LB_SETTOPINDEX,102);
    const auto sha=rows.at(105).value("sha","");
    auto verify=[&](int line) {
        check(localLog && rows.size()==200 && desktop.nextPage.at("offset")==200,line);
        check(desktop.cursor==105 && localView.summary.sha==sha && send(h,ITEMS,LB_GETTOPINDEX)==102 &&
            send(h,ITEMS,LB_GETCURSEL)==105 && localView.expanded && !localView.commits.multiple(),line);
        // History diffs are read-only. The staging buffer is intentionally empty.
        check(desktop.fileIndex==1 && send(h,LOG_FILES,LB_GETCURSEL)==1 &&
            localView.files.at(1).at("title")=="review.txt" &&
            std::any_of(patchView.lines.begin(),patchView.lines.end(),[](const auto& row) {
                return row.kind==L'+' && row.value==L"review";
            }),line);
    };
    verify(__LINE__);
    auto position=desktop.historyPosition(h);
    check(position.has_value(),__LINE__);
    auto shifted=rows;
    shifted.insert(shifted.begin(),Json{{"sha","new-tip"}});
    int index=-1,top=-1;
    check(position->restore(shifted,index,top) && index==106 && top==103,__LINE__);
    shifted.erase(shifted.begin()+index);
    check(!position->restore(shifted,index,top),__LINE__);
    auto other=localView.historyRequest();
    other["compare"]="base";
    check(!position->matches(desktop.path,desktop.version,other),__LINE__);
    auto query=localView.historyRequest();
    query["restoreCommit"]=sha;query["restoreRows"]=100;
    auto extra=mygh::local(desktop.path,query);
    check(extra.value("ok",false) && extra.at("rows")==rows && extra.at("page")==desktop.nextPage,__LINE__);
    auto rev=patchView.revision;
    SendMessageW(h,WM_ACTIVATEAPP,FALSE,0);activate();
    check(rev==patchView.revision,__LINE__);
    verify(__LINE__);
    Json tag={{"op","createTag"},{"version",desktop.version},{"name","history-refresh"},{"sha",sha},{"confirmed",true}};
    SendMessageW(h,WM_ACTIVATEAPP,FALSE,0);
    check(mygh::local(desktop.path,tag).value("ok",false),__LINE__);
    activate();
    verify(__LINE__);
    check(localView.tagNames.contains("history-refresh"),__LINE__);
    tag["op"]="deleteTag";tag["target"]=sha;
    check(mygh::local(desktop.path,tag).value("ok",false),__LINE__);
    SendMessageW(h,WM_COMMAND,RELOAD,0);
    check(settle() && !localView.tagNames.contains("history-refresh"),__LINE__);
    verify(__LINE__);
    send(h,LOCAL_CHANGES,BM_CLICK);
    check(settle() && !localLog && rows.empty(),__LINE__);
    send(h,LOCAL_HISTORY,BM_CLICK);
    check(settle(),__LINE__);
    verify(__LINE__);
    check(snapshot(h,L"history-position"),__LINE__);
    send(h,LOG_EXPAND,BM_CLICK);
    choose(0);
    std::cout<<"PASS history position restored page, top commit, selected SHA, file and details across focus, F5 and tab changes"<<std::endl;
}
