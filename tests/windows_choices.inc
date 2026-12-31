void choiceWindows(HWND owner) {
    auto check=[](bool ok,int line) {
        if(ok)return;
        std::cerr<<"Win32 choice check failed at "<<line<<std::endl;
        std::exit(452);
    };
    auto original=accounts;
    auto add=[](const std::string& group) {
        auto id=std::to_string(accounts.size()+101);
        accounts.push_back({{"id",id},{"login","demo-"+id},{"mode","direct"},{"group",group}});
    };
    add("Work");add("work");add("Work");add("全部分组");add("未分组");
    const std::string longGroup="Design & Research / 桌面客户端与手机客户端共同维护的跨端设计项目";
    add(longGroup);
    for(int i=0;i<16;++i)add("Team "+std::to_string(i));
    Directory directory;
    auto h=CreateDialogParamW(app,MAKEINTRESOURCEW(DIRECTORY_DIALOG),owner,directoryProc,LPARAM(&directory));
    check(h && directory.visible.size()==accounts.size(),__LINE__);
    ShowWindow(h,SW_SHOW);
    auto box=GetDlgItem(h,FILTER_GROUP);
    SetFocus(box);
    check(send(h,FILTER_GROUP,CB_GETCOUNT)==LRESULT(directory.groups.size()+1) &&
          choices::caption(box,0)==L"全部分组  (24)" && choices::caption(box,1)==L"未分组  (1)",__LINE__);
    auto& names=directory.groups;
    check(std::find(names.begin(),names.end(),"Team 2")<std::find(names.begin(),names.end(),"Team 10"),__LINE__);
    RECT frame{};GetWindowRect(box,&frame);
    auto query=GetDlgItem(h,QUERY);
    DWORD_PTR pad{};
    check(GetWindowSubclass(query,fieldFocus,1,&pad)!=FALSE,__LINE__);
    auto bounds=dialogFieldRect(h,query,pad);
    MapWindowPoints(h,nullptr,reinterpret_cast<POINT*>(&bounds),2);
    check(std::abs(frame.top-bounds.top)<=1 && std::abs(frame.bottom-bounds.bottom)<=2,__LINE__);
    send(h,FILTER_GROUP,CB_SHOWDROPDOWN,TRUE);
    COMBOBOXINFO info{sizeof info};
    check(GetComboBoxInfo(box,&info) && IsWindowVisible(info.hwndList) &&
          send(h,FILTER_GROUP,CB_GETDROPPEDSTATE),__LINE__);
    RECT popup{};GetWindowRect(info.hwndList,&popup);
    check(snapshot(info.hwndList,L"group-options"),__LINE__);
    check(popup.right-popup.left>frame.right-frame.left,__LINE__);
    send(h,FILTER_GROUP,WM_KEYDOWN,VK_ESCAPE,1);
    check(IsWindow(h) && !send(h,FILTER_GROUP,CB_GETDROPPEDSTATE),__LINE__);
    send(h,FILTER_GROUP,WM_KEYDOWN,VK_DOWN,1);
    check(directory.visible==std::vector<int>{1},__LINE__);
    auto choose=[&](const std::string& group) {
        auto it=std::find(directory.groups.begin(),directory.groups.end(),group);
        check(it!=directory.groups.end(),__LINE__);
        int index=1+int(it-directory.groups.begin());
        check(send(h,FILTER_GROUP,CB_SETCURSEL,index)==index,__LINE__);
        SendMessageW(h,WM_COMMAND,MAKEWPARAM(FILTER_GROUP,CBN_SELCHANGE),LPARAM(box));
        return choices::caption(box,index);
    };
    check(choose("Work")==L"Work  (2)" && directory.visible==std::vector<int>{2,4},__LINE__);
    send(h,ITEMS,LB_SETCURSEL,1);
    set(h,QUERY,L"105");
    check(directory.visible==std::vector<int>{4},__LINE__);
    set(h,QUERY,L"");
    check(send(h,ITEMS,LB_GETCURSEL)==1 && snapshot(h,L"group-filter"),__LINE__);
    choose("work");
    check(directory.visible==std::vector<int>{3},__LINE__);
    check(choose("全部分组")==L"分组「全部分组」  (1)" && directory.visible==std::vector<int>{5},__LINE__);
    check(choose("未分组")==L"分组「未分组」  (1)" && directory.visible==std::vector<int>{6},__LINE__);
    choose(longGroup);
    check(directory.visible==std::vector<int>{7} && snapshot(h,L"group-long"),__LINE__);
    set(h,QUERY,L"missing");
    check(directory.visible.empty() && !IsWindowEnabled(GetDlgItem(h,ASSIGN_PROXY)) &&
          !IsWindowEnabled(GetDlgItem(h,ACCOUNT_REPOS)) &&
          !IsWindowEnabled(GetDlgItem(h,IDOK)) && !IsWindowEnabled(GetDlgItem(h,EDIT_ACCOUNT)) &&
          text(h,INFO).starts_with(L"没有匹配") && selected==0,__LINE__);
    DestroyWindow(h);
    accounts=std::move(original);

    Editor e;
    e.data={{"name","Local HTTP"},{"mode","http"},{"host","127.0.0.1"},{"port",61140}};
    auto route=CreateDialogParamW(app,MAKEINTRESOURCEW(ROUTE_DIALOG),owner,routeProc,LPARAM(&e));
    check(route && send(route,PROXY_MODE,CB_GETCURSEL)==0 && snapshot(route,L"proxy-template"),__LINE__);
    SetFocus(GetDlgItem(route,PROXY_MODE));
    send(route,PROXY_MODE,WM_KEYDOWN,VK_DOWN,1);
    check(send(route,PROXY_MODE,CB_GETCURSEL)==1 && text(route,PROXY_MODE)==L"SOCKS5" &&
          text(route,PORT_INPUT)==L"61140" && e.data.at("mode")=="http",__LINE__);
    DestroyWindow(route);
    std::cout<<"PASS Win32 choices, native popup colors, group scope, account selection and proxy protocol"<<std::endl;
}
