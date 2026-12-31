// Exercise the two sides of a diverged branch. The published file and
// outgoing one have identical paths, but only one may expose web actions.
bool historyLinkChecks(HWND h,bool published) {
    if(rows.size()!=1 || localView.files.size()!=1 || rows.front().at("onOrigin")!=published)return false;
    auto target=fileTarget(LOG_FILES,0);
    if(!target.valid() || target.gitPath()!="file.txt")return false;
    auto file=target.menu(),commit=commitMenu(0);
    bool ok=true;
    for(auto menu:{file,commit}) {
        for(int id:{LOG_WEB,LOG_COPY_WEB}) {
            auto state=GetMenuState(menu,id,MF_BYCOMMAND);
            if(state==UINT(-1) || bool(state&MF_GRAYED)==published)ok=false;
        }
        DestroyMenu(menu);
    }
    if(!ok || patchView.currentSource(h)!=published)return false;
    auto hint=ListTips::describe(ITEMS,0);
    if(!published)return target.web.empty() && hint.find(L"未包含在 origin")!=hint.npos &&
        snapshot(h,L"history-outgoing");
    auto url="https://github.com/octo-lab/desktop/commit/"+rows.front().value("sha","");
    auto removed=target;
    removed.deleted=true;
    auto deletedMenu=removed.menu();
    bool webOnly=GetMenuState(deletedMenu,LOG_WEB,MF_BYCOMMAND)==MF_ENABLED &&
        (GetMenuState(deletedMenu,FILE_EDITOR,MF_BYCOMMAND)&MF_GRAYED);
    DestroyMenu(deletedMenu);
    if(!webOnly)return false;
    if(!target.web.starts_with(url+"#diff-") || target.web.size()!=url.size()+70 ||
       hint.find(L"已包含在 origin")==hint.npos)return false;
    auto matches=[&](const std::string& expected) {
        if(!Reader::acquireClipboard(h))return false;
        auto data=GetClipboardData(CF_UNICODETEXT);
        auto str=data?static_cast<const wchar_t*>(GlobalLock(data)):nullptr;
        bool same=str && wide(expected)==str;
        if(str)GlobalUnlock(data);
        CloseClipboard();
        return same;
    };
    CodeDriver driver{h,patchView};
    int added=driver.find(L"incoming",L'+'),removedLine=driver.find(L"base",L'-');
    int row=patchView.rowOf[added];
    auto link=patchView.lineLink(row,patchView.split());
    auto prior=patchView.lineLink(patchView.rowOf[removedLine],false);
    auto prefix=std::string("https://github.com/octo-lab/desktop/blob/");
    if(link.url!=prefix+rows.front().value("sha","")+"/file.txt#L1" || !prior.before ||
       prior.url!=prefix+patchView.lineSource.base+"/file.txt#L1" || prior.url==link.url)return false;
    auto popup=patchView.patchMenu({},added,-1,false,&link);
    bool enabledLink=GetMenuState(popup,PatchView::CopyLineLink,MF_BYCOMMAND)==MF_ENABLED;
    DestroyMenu(popup);
    if(!enabledLink)return false;
    auto sequence=GetClipboardSequenceNumber();
    send(h,LOG_FILES,LB_SETCURSEL,-1);
    patchView.copyLineLink(h,row,patchView.split(),link.url);
    send(h,LOG_FILES,LB_SETCURSEL,0);
    patchView.copyLineLink(h,row,patchView.split(),prior.url);
    if(sequence!=GetClipboardSequenceNumber())return false;
    patchView.copyLineLink(h,row,patchView.split(),link.url);
    if(!matches(link.url) || !snapshot(h,L"history-line-link"))return false;
    std::cout<<"PASS published history line links: both revisions, menu, clipboard and stale targets"<<std::endl;
    SendMessageW(h,WM_COMMAND,LOG_COPY_WEB,0);
    if(!matches(url))return false;
    target.perform(h,LOG_COPY_WEB);
    return matches(target.web) && snapshot(h,L"history-web");
}
// Check native menus and the actual Unicode clipboard on the synthetic repo.
// Do not launch Explorer on the unattended runner.
bool fileMenuChecks(HWND h,int id,const std::filesystem::path& file,bool deleted) {
    POINT pt{};
    auto row=contextRow(h,id,-1,pt);
    auto fail=[&](const char* step,int command=0) {
        std::cerr<<"File menu check failed: "<<step<<" control="<<id<<" row="<<row<<" deleted="<<deleted
                 <<" stash="<<localView.stash<<" command="<<command<<std::endl;
        return false;
    };
    if(row<0)return fail("selection");
    auto target=fileTarget(id,row);
    auto full=std::filesystem::absolute(file).lexically_normal();
    if(!target.valid() || target.root/target.relative!=full || target.deleted!=deleted ||
       target.available()==deleted || fileTarget(id,-1).valid())return fail("target or availability");
    auto menu=target.menu();
    bool valid=GetMenuState(menu,FILE_COPY_RELATIVE,MF_BYCOMMAND)==MF_ENABLED &&
        GetMenuState(menu,FILE_COPY_FULL,MF_BYCOMMAND)==MF_ENABLED &&
        bool(GetMenuState(menu,FILE_EDITOR,MF_BYCOMMAND)&MF_GRAYED)==deleted &&
        bool(GetMenuState(menu,FILE_EDITOR_ONCE,MF_BYCOMMAND)&MF_GRAYED)==deleted &&
        bool(GetMenuState(menu,FILE_DEFAULT_APP,MF_BYCOMMAND)&MF_GRAYED)==deleted &&
        bool(GetMenuState(menu,FILE_REVEAL,MF_BYCOMMAND)&MF_GRAYED)==deleted;
    DestroyMenu(menu);
    if(!valid)return fail("menu states");
    externalTools.document.clear();
    target.perform(h,FILE_DEFAULT_APP);
    if(deleted?!externalTools.document.empty():externalTools.document!=full)return fail("default document");
    externalTools.document.clear();
    auto checkCopy=[&](int command,const std::wstring& expected) {
        target.perform(h,command);
        if(text(h,STATUS)!=(command==FILE_COPY_FULL?L"已复制完整路径":L"已复制相对路径"))return fail("clipboard write",command);
        if(!Reader::acquireClipboard(h))return fail("clipboard open",command);
        auto memory=GetClipboardData(CF_UNICODETEXT);
        auto value=memory?static_cast<const wchar_t*>(GlobalLock(memory)):nullptr;
        bool ok=value && expected==value;
        if(value)GlobalUnlock(memory);
        CloseClipboard();
        return ok || fail("clipboard value",command);
    };
    return checkCopy(FILE_COPY_RELATIVE,L"assets\\lake.png") && checkCopy(FILE_COPY_FULL,full.native());
}
