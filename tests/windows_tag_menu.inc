// The second tag is a packed ref. Exercise the same action captured by the
// native popup after the menu has been destroyed and the diff has finished.
void checkTagMenu(HWND h,const auto& runHistory,const auto& settle) {
    auto require=[](bool ok,int line) {
        if(!ok){std::cerr<<"Named tag menu failed at "<<line<<std::endl;std::exit(456);}
    };
    auto side=panes.side;
    panes.resize(h,Pane::sidebar,220);
    SetFocus(GetDlgItem(h,ITEMS));
    send(h,ITEMS,WM_KEYDOWN,VK_F1);
    require(listTips.visible && listTips.index==1 && listTips.content.find(L"轻量标签  v0.8.0")!=std::wstring::npos &&
        listTips.content.find(L"轻量标签  v0.9.0")!=std::wstring::npos,__LINE__);
    send(h,ITEMS,WM_KEYDOWN,VK_ESCAPE);
    require(!listTips.visible && desktop.cursor==1 && snapshot(h,L"history-tag-stack"),__LINE__);
    panes.resize(h,Pane::sidebar,side);
    std::cout<<"PASS stacked history badges, named F1 tooltip and compact tag dialogs"<<std::endl;
    CommitTagMenu tags;
    auto menu=commitMenu(1,tags);
    std::map<int,TagChoice> second;
    require(tags.choices.size()==8 && GetMenuState(menu,LOG_COPY_TAGS,MF_BYCOMMAND)==MF_ENABLED,__LINE__);
    for(int i=0;i<GetMenuItemCount(menu);++i) {
        auto sub=GetSubMenu(menu,i);
        if(!sub)continue;
        auto id=GetMenuItemID(sub,1);
        if(!tags.choices.contains(id))continue;
        const auto& target=tags.choices.at(id);
        wchar_t label[64]{};
        require(GetMenuItemCount(sub)==2 && GetMenuStringW(sub,1,label,64,MF_BYPOSITION) &&
            std::wstring_view(label).starts_with(L"v0.9.0") && target.tag.at("name")=="v0.9.0" &&
            tags.choices.at(GetMenuItemID(sub,0)).tag.at("name")=="v0.8.0",__LINE__);
        require(bool(GetMenuState(sub,id,MF_BYCOMMAND)&MF_GRAYED)==(target.action==TAG_PUSH),__LINE__);
        second.emplace(target.action,target);
    }
    DestroyMenu(menu);
    require(second.size()==4,__LINE__);
    auto copy=second.at(LOG_COPY_TAGS);
    auto stale=copy;
    auto seq=GetClipboardSequenceNumber();
    stale.tag["target"]=std::string(40,'0');
    desktop.chooseTag(h,stale);
    stale=copy;++stale.accountGeneration;desktop.chooseTag(h,stale);
    stale=copy;++stale.viewRevision;desktop.chooseTag(h,stale);
    require(seq==GetClipboardSequenceNumber(),__LINE__);
    desktop.chooseTag(h,copy);
    require(Reader::acquireClipboard(h),__LINE__);
    auto data=GetClipboardData(CF_UNICODETEXT);
    auto name=data?static_cast<const wchar_t*>(GlobalLock(data)):nullptr;
    bool matched=name && std::wstring_view(name)==L"v0.9.0";
    if(name)GlobalUnlock(data);
    CloseClipboard();
    require(matched,__LINE__);

    auto synthetic=copy.tag;
    synthetic["name"]="发布&A";
    CommitTagMenu special;
    menu=CreatePopupMenu();
    special.append(menu,Json::array({synthetic}),LOG_COPY_TAGS,L"复制标签名",true,desktop.revision);
    wchar_t label[64]{};
    require(GetMenuStringW(menu,LOG_COPY_TAGS,label,64,MF_BYCOMMAND) &&
        std::wstring_view(label).ends_with(L"发布&&A") && special.choices.at(LOG_COPY_TAGS).tag==synthetic,__LINE__);
    Json many=Json::array();
    for(int i=0;i<=CommitTagMenu::limit;++i)many.push_back(synthetic);
    special.append(menu,many,TAG_DELETE,L"删除本地标签",true,desktop.revision);
    require(GetMenuState(menu,TAG_DELETE,MF_BYCOMMAND)==MF_ENABLED && special.choices.size()==1,__LINE__);
    DestroyMenu(menu);

    desktop.preview(h);
    desktop.chooseTag(h,second.at(TAG_DELETE));
    require(desktop.queuedTag.has_value(),__LINE__);
    desktop.selectCommits(h,0,{},0);
    require(!desktop.queuedTag && settle(),__LINE__);
    desktop.selectCommits(h,1,{},1);
    require(runHistory(LOG_TAGS,true,&second.at(LOG_TAGS)),__LINE__);
    require(runHistory(TAG_DELETE,true,&second.at(TAG_DELETE)) && localView.tagNames.size()==2,__LINE__);
    require(runHistory(TAG_DELETE,false,&second.at(TAG_DELETE)) && localView.tagNames.size()==1,__LINE__);
    std::cout<<"PASS named tag submenus, clipboard, stale choices, deferred details and packed ref deletion"<<std::endl;
}
