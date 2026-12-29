void submoduleWindows(HWND h,bool night,const auto& settle) {
    auto& data=imageReview.module.data;
    auto require=[&](bool ok,int line) {
        if(!ok) {
            std::cerr<<"Submodule failed at "<<line<<" rows="<<rows.dump()<<" module="<<data.dump()<<std::endl;
            std::exit(481);
        }
    };
    auto visible=[&](int id){return IsWindowVisible(GetDlgItem(h,id))!=FALSE;};
    auto copied=[&](int id,const std::string& sha) {
        send(h,id,BM_CLICK);
        if(!OpenClipboard(h))return false;
        auto memory=GetClipboardData(CF_UNICODETEXT);
        auto value=memory?static_cast<const wchar_t*>(GlobalLock(memory)):nullptr;
        bool matches=value && sha.size()==40 && wide(sha)==value;
        if(value)GlobalUnlock(memory);
        EmptyClipboard();CloseClipboard();
        return matches;
    };
    desktop.open(h,night?"modules-dark":"modules-light");
    require(settle() && visible(MODULE_VIEW) && visible(MODULE_OPEN) && visible(MODULE_WEB) &&
            !visible(DIFF_OPTIONS) && !visible(LOCAL_HUNK) && !visible(PIC_VIEW) && !visible(PATCH_VIEW),__LINE__);
    auto from=data.value("before",""),to=data.value("after","");
    require(from!=to && data.value("modified",false) && data.value("untracked",false) &&
            data.value("repo","")=="octo-lab/widget" && snapshot(h,L"submodule-changes"),__LINE__);
    require(copied(MODULE_BEFORE,from) && copied(MODULE_AFTER,to),__LINE__);
    send(h,LOCAL_STAGE,BM_CLICK);
    require(settle() && desktop.staged==1 && rows.size()==2,__LINE__);
    auto selectRow=[&](bool staged) {
        int i=rows.front().value("staged",false)==staged?0:1;
        send(h,ITEMS,LB_SETCURSEL,i);
        SendMessageW(h,WM_COMMAND,MAKEWPARAM(ITEMS,LBN_SELCHANGE),LPARAM(GetDlgItem(h,ITEMS)));
        require(settle() && visible(MODULE_VIEW),__LINE__);
    };
    selectRow(false);
    require(!IsWindowEnabled(GetDlgItem(h,LOCAL_STAGE)) && !localView.selectable(rows.at(desktop.cursor)) &&
            data.at("before")==to && data.at("after")==to && snapshot(h,L"submodule-internal"),__LINE__);
    selectRow(true);
    require(IsWindowEnabled(GetDlgItem(h,LOCAL_STAGE)) && !data.value("working",true),__LINE__);
    send(h,LOCAL_STAGE,BM_CLICK);
    require(settle() && desktop.staged==0 && rows.size()==1,__LINE__);
    send(h,LOCAL_HISTORY,BM_CLICK);
    require(settle() && localLog && localView.files.size()==2,__LINE__);
    int i=localView.files.front().value("title","")=="plugins/widget"?0:1;
    send(h,LOG_FILES,LB_SETCURSEL,i);
    SendMessageW(h,WM_COMMAND,MAKEWPARAM(LOG_FILES,LBN_SELCHANGE),LPARAM(GetDlgItem(h,LOG_FILES)));
    require(settle() && visible(MODULE_VIEW) && !visible(MODULE_BEFORE) && data.at("after")==from &&
            !data.value("modified",true) && !data.value("untracked",true),__LINE__);
    SetWindowPos(h,nullptr,0,0,840,560,SWP_NOZORDER);
    require(snapshot(h,L"submodule-history"),__LINE__);
    SetWindowPos(h,nullptr,0,0,1160,768,SWP_NOZORDER);
    send(h,LOCAL_CHANGES,BM_CLICK);
    require(settle() && visible(MODULE_OPEN) && data.at("after")==to,__LINE__);
    send(h,MODULE_OPEN,BM_CLICK);
    require(settle() && desktop.version.at("head")==to && rows.size()==2 && !visible(MODULE_VIEW) &&
            !visible(MODULE_OPEN) && visible(PATCH_VIEW),__LINE__);
    std::cout<<"PASS submodule preview, clipboard, stage, history and open checkout"<<std::endl;
}
