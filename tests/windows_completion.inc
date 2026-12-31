void completionWindows(HWND h) {
    auto check=[](bool ok,int line) {
        if(!ok){std::cerr<<"Commit completion failed at line "<<line<<std::endl;std::exit(372);}
    };
    auto visible=[&]{return IsWindowVisible(GetDlgItem(h,HINT_LIST))!=FALSE;};
    auto dimensions=[&](int width) {
        RECT list{},title{};
        GetWindowRect(GetDlgItem(h,HINT_LIST),&list);
        GetWindowRect(GetDlgItem(h,HINT_TITLE),&title);
        return list.right-list.left==px(h,width) && list.left==title.left && list.right==title.right &&
            list.top==title.bottom && send(h,HINT_LIST,LB_GETITEMHEIGHT)==px(h,29);
    };
    auto write=[&](int id,const std::wstring& value) {
        SetFocus(GetDlgItem(h,id));set(h,id,value);send(h,id,EM_SETSEL,value.size(),value.size());
    };
    auto type=[&](int id,std::wstring_view value) {
        for(auto c:value)send(h,id,WM_CHAR,c,1);
    };
    auto select=[&](int id,int key) {
        check(send(h,id,WM_GETDLGCODE,key)&DLGC_WANTMESSAGE,__LINE__);
        send(h,id,WM_KEYDOWN,key,1);send(h,id,WM_CHAR,key,1);
    };
    auto begin=[&](CommitCompletion::Directory& data,const std::string& op,const std::string& repo) {
        completion.due=0;completion.poll(h);
        check(data.task.valid() && data.query==Json{{"op",op},{"repo",repo}} && !visible(),__LINE__);
    };
    auto issues=Json::array({{{"key","165"},{"label","保留仓库筛选条件"},{"pull",true}},
        {{"key","42"},{"label","修复导航栏图标在高分辨率屏幕上的显示"}},
        {{"key","41"},{"label","更新导航菜单"},{"pull",true}},
        {{"key","86"},{"label","切换仓库后恢复草稿"}}});
    auto resolve=[&](CommitCompletion::Directory& data,const Json& rows) {
        data.simulated.set_value(Json{{"ok",true},{"items",rows}});
        completion.poll(h);
    };
    auto& refs=completion.issues;auto& users=completion.mentions;
    auto start=desktop.draft(h);
    check(selected==0 && desktop.contributionRepo()=="octo-lab/desktop",__LINE__);
    write(LOCAL_SUMMARY,L"修复导航栏 ");type(LOCAL_SUMMARY,L"#");
    begin(refs,"commitIssues","octo-lab/desktop");
    resolve(refs,issues);
    check(visible() && dimensions(300) && send(h,HINT_LIST,LB_GETCOUNT)==4 && GetFocus()==GetDlgItem(h,LOCAL_SUMMARY),__LINE__);
    send(h,LOCAL_SUMMARY,WM_KEYDOWN,VK_DOWN,1);
    check(send(h,HINT_LIST,LB_GETCURSEL)==1 && snapshot(h,L"completion-issues"),__LINE__);
    send(h,LOCAL_SUMMARY,WM_KEYDOWN,VK_F1,1);
    check(listTips.visible && listTips.content.find(L"#42")!=std::wstring::npos,__LINE__);
    select(LOCAL_SUMMARY,VK_TAB);
    check(!visible() && !listTips.visible && text(h,LOCAL_SUMMARY)==L"修复导航栏 #42 " &&
          GetFocus()==GetDlgItem(h,LOCAL_SUMMARY),__LINE__);
    send(h,LOCAL_SUMMARY,WM_UNDO);
    check(text(h,LOCAL_SUMMARY)==L"修复导航栏 #",__LINE__);
    check(send(h,LOCAL_SUMMARY,EM_REDO) && text(h,LOCAL_SUMMARY)==L"修复导航栏 #42 " && !visible(),__LINE__);
    check(send(h,LOCAL_SUMMARY,EM_UNDO) && text(h,LOCAL_SUMMARY)==L"修复导航栏 #",__LINE__);
    send(h,LOCAL_SUMMARY,EM_SETSEL,text(h,LOCAL_SUMMARY).size(),text(h,LOCAL_SUMMARY).size());
    type(LOCAL_SUMMARY,L"4");
    check(visible() && !refs.task.valid() && send(h,HINT_LIST,LB_GETCOUNT)==2,__LINE__);
    select(LOCAL_SUMMARY,VK_RETURN);
    check(text(h,LOCAL_SUMMARY)==L"修复导航栏 #42 ",__LINE__);
    write(LOCAL_BODY,L"感谢 ，已合并。");send(h,LOCAL_BODY,EM_SETSEL,3,3);
    type(LOCAL_BODY,L"@");
    begin(users,"commitMentions","octo-lab/desktop");
    auto names=Json::array({{{"key","octo-lin"},{"label","Lin Chen"}},{{"key","sam-lee"},{"label","Sam Lee"}}});
    resolve(users,names);
    check(visible() && dimensions(220) && snapshot(h,L"completion-mentions"),__LINE__);
    RECT second{};send(h,HINT_LIST,LB_GETITEMRECT,1,(LPARAM)&second);
    auto point=MAKELPARAM(20,(second.top+second.bottom)/2);
    send(h,HINT_LIST,WM_LBUTTONDOWN,MK_LBUTTON,point);send(h,HINT_LIST,WM_LBUTTONUP,0,point);
    check(!visible() && text(h,LOCAL_BODY)==L"感谢 @sam-lee，已合并。" && GetFocus()==GetDlgItem(h,LOCAL_BODY),__LINE__);
    write(LOCAL_BODY,L"发布说明\r\n");type(LOCAL_BODY,L":");
    check(visible() && dimensions(200) && send(h,HINT_LIST,LB_GETCOUNT)==25 && snapshot(h,L"completion-emoji"),__LINE__);
    type(LOCAL_BODY,L"rock");select(LOCAL_BODY,VK_RETURN);
    check(!visible() && text(h,LOCAL_BODY)==L"发布说明\r\n🚀 ",__LINE__);
    type(LOCAL_BODY,L":bug");select(LOCAL_BODY,VK_ESCAPE);
    check(!visible() && text(h,LOCAL_BODY).ends_with(L":bug"),__LINE__);
    write(LOCAL_BODY,L"mail");type(LOCAL_BODY,L"@sam");check(!completion.field,__LINE__);
    write(LOCAL_BODY,L"");type(LOCAL_BODY,L"#");
    send(h,LOCAL_BODY,WM_IME_STARTCOMPOSITION);
    check(!visible(),__LINE__);
    send(h,LOCAL_BODY,WM_IME_ENDCOMPOSITION);
    check(visible(),__LINE__);
    SetFocus(GetDlgItem(h,LOCAL_SUMMARY));check(!visible(),__LINE__);
    auto library=repoLibrary;
    repoLibrary.setParent(desktop.path,"octo-lab/desktop",nullptr,
        {{"originId","101"},{"id","202"},{"repo","studio/desktop"},{"branch","main"}});
    write(LOCAL_SUMMARY,L"引用 ");type(LOCAL_SUMMARY,L"#4");
    begin(refs,"commitIssues","studio/desktop");
    selected=1;resolve(refs,issues);
    check(!visible() && !completion.field && text(h,LOCAL_SUMMARY)==L"引用 #4",__LINE__);
    selected=0;type(LOCAL_SUMMARY,L"2");
    begin(refs,"commitIssues","studio/desktop");resolve(refs,issues);
    check(visible() && text(h,HINT_TITLE).find(L"studio/desktop")!=std::wstring::npos && snapshot(h,L"completion-upstream"),__LINE__);
    send(h,LOCAL_SUMMARY,WM_KEYDOWN,VK_F1,1);
    check(listTips.visible && listTips.content.find(L"studio/desktop#42")!=std::wstring::npos,__LINE__);
    select(LOCAL_SUMMARY,VK_RETURN);
    check(text(h,LOCAL_SUMMARY)==L"引用 studio/desktop#42 ",__LINE__);
    type(LOCAL_SUMMARY,L"@");begin(users,"commitMentions","studio/desktop");
    users.simulated.set_value(Json{{"ok",false}});completion.poll(h);
    check(!visible() && text(h,HINT_TITLE).find(L"重试")!=std::wstring::npos,__LINE__);
    completion.update(h,LOCAL_SUMMARY,true);begin(users,"commitMentions","studio/desktop");
    select(LOCAL_SUMMARY,VK_ESCAPE);resolve(users,names);
    check(!completion.field && !visible() && text(h,LOCAL_SUMMARY).ends_with(L"@"),__LINE__);
    repoLibrary=std::move(library);
    completion.reset(h);SetFocus(GetDlgItem(h,ITEMS));desktop.restoreDraft(h,start);
}
