bool FetchNotice::current() const {
    return visible() && !fetching.job && !cloning.job && owner==recentOwner() &&
        folder==desktop.path && repo==desktop.origin.value("repo","") &&
        branch==desktop.version.value("branch","") && target==desktop.syncBranch() &&
        (!incoming() || (desktop.origin.value("behind",0)>0 && desktop.trackingTips.value("origin/"+target,"")==tip));
}
void FetchNotice::show(HWND h,const Json& result,bool changed) {
    bool success=result.value("ok",false);
    if(success && (!changed || desktop.origin.value("behind",0)<=0 || desktop.syncBranch().empty() ||
        localView.detached || localView.merging()))return;
    folder=desktop.path;owner=recentOwner();repo=desktop.origin.value("repo","");
    branch=desktop.version.value("branch","");target=desktop.syncBranch();
    auto route=selected<0?std::wstring(L"匿名访问"):profileTitle(selected)+L"  ·  "+routeName(accounts.at(selected));
    auto context=wide(repo)+L"  ·  "+route;
    help=0;
    if(success) {
        action=SYNC_INCOMING;tip=desktop.trackingTips.value("origin/"+target,"");
        title=L"有 "+displayCount(desktop.origin.value("behind",0))+L" 个待拉取的提交";
        detail=L"origin/"+wide(target)+L"  →  "+wide(branch)+L"    ·    "+context;
    } else {
        historyNotice.dismiss(h);
        auto issue=result.value("fetchIssue","");
        bool refresh=issue=="configuration" || issue=="workspace" || issue=="references";
        action=refresh?RELOAD:GIT_FETCH;
        if(issue=="configuration" || issue=="origin")help=REPOSITORY_SETTINGS;
        else if(issue=="access")help=accounts.empty()?QUICK_LOGIN:REPO_ACCOUNT;
        else if(issue=="network" && selected>=0)help=EDIT_ACCOUNT;
        title=L"抓取失败    ·    "+context;
        detail=wide(result.value("error","请检查网络或仓库设置后再试"));
    }
    set(h,FETCH_NOTICE,title+L"    "+detail);
    set(h,FETCH_ACTION,incoming()?L"查看提交":action==RELOAD?L"刷新本地":L"重试抓取");
    set(h,FETCH_HELP,help==REPOSITORY_SETTINGS?L"仓库设置…":help==REPO_ACCOUNT?L"切换仓库账号…":
        help==EDIT_ACCOUNT?L"账号与代理…":help==QUICK_LOGIN?L"登录 GitHub…":L"");
}
void FetchNotice::dismiss(HWND h,bool focus) {
    if(!action)return;
    bool restore=focus && GetFocus() && button(GetDlgCtrlID(GetFocus()));
    clear(h);
    arrange(h);
    if(restore)SetFocus(GetDlgItem(h,RELOAD));
}
void FetchNotice::invoke(HWND h,int id) {
    if(!visible())return;
    if(id==FETCH_DISMISS || !current()){dismiss(h,true);return;}
    // Do not queue a generic Git command across a profile switch.
    if(desktop.task.valid()){set(h,STATUS,L"正在读取本地仓库，请稍后重试");return;}
    if(id==FETCH_HELP) {
        if(help)SendMessageW(h,WM_COMMAND,help,0);
        return;
    }
    auto command=action;
    auto remote="origin/"+target;
    dismiss(h,true);
    if(command==SYNC_INCOMING)desktop.compareHistory(h,remote,true,true);
    else SendMessageW(h,WM_COMMAND,command,0);
}
COLORREF FetchNotice::background() const {
    return incoming()?(dark?RGB(18,40,62):RGB(221,244,255)):(dark?RGB(57,30,36):RGB(255,235,233));
}
void FetchNotice::draw(HWND h,const DRAWITEMSTRUCT& d,bool hot,bool hit,bool disabled) const {
    auto dc=d.hDC;auto r=d.rcItem;auto id=int(d.CtlID);
    auto u=[&](int n){return px(h,n);};
    int mid=r.bottom/2;
    fill(dc,r,background());
    auto tone=incoming()?(dark?RGB(121,192,255):RGB(9,105,218)):(dark?RGB(255,143,136):RGB(181,32,42));
    if(id==FETCH_NOTICE) {
        glyph(dc,incoming()?GIT_PULL:FETCH_NOTICE,u(13),mid-u(9),u(18),tone);
        label(dc,{u(40),u(4),r.right-u(8),mid+u(1)},title,uiFonts(h).compactBold,ink);
        label(dc,{u(40),mid,r.right-u(8),r.bottom-u(4)},detail,uiFonts(h).smallFont,ink);
    } else if(id==FETCH_DISMISS) {
        if(hot || hit)fill(dc,r,highlight);
        glyph(dc,DIFF_CLOSE,(r.right-u(16))/2,mid-u(8),u(16),ink);
    } else {
        bool primary=id==FETCH_ACTION;
        auto bg=disabled?canvas:primary?(hit?actionDown:hot?actionHover:blue):hot || hit?highlight:surface;
        auto pen=SelectObject(dc,GetStockObject(DC_PEN)),brush=SelectObject(dc,GetStockObject(DC_BRUSH));
        SetDCPenColor(dc,primary?bg:border());SetDCBrushColor(dc,bg);
        RoundRect(dc,0,0,r.right,r.bottom,u(10),u(10));
        SelectObject(dc,brush);SelectObject(dc,pen);
        label(dc,r,text(h,id),uiFonts(h).compactFont,disabled?muted:primary?white:ink,DT_CENTER);
    }
}
