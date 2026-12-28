// A branch tip is a snapshot. Accepting the dialog passes the full ref identity
// and object ID to the core, including when the switch needs a second prompt.
struct BranchStart {
    struct Choice {
        Json base;
        std::wstring title,role;
    };
    std::vector<Choice> choices;
    std::string name,current=desktop.version.value("branch",""),path=desktop.path;
    Json version=desktop.version,parent=desktop.forkParent();
    std::string repo=desktop.origin.value("repo","");
    int index=0;
    explicit BranchStart(std::string proposed):name(std::move(proposed)) {
        if(parent.is_object()) {
            auto branch=parent.value("branch","");
            choices.push_back({{{"kind","parent"},{"name",branch},{"tip",""},{"repo",repo},{"parent",parent}},
                wide(parent.value("repo","")+":"+branch),L"上游默认分支"});
        }
        auto preferred=desktop.displayDefault;
        auto add=[&](const std::string& key,bool remote) {
            auto& tips=remote?desktop.trackingTips:desktop.branchTips;
            if(key.empty() || !tips.contains(key))return;
            auto branch=remote?key.substr(7):key;
            auto role=remote?L"远程跟踪分支":key==current?
                (key==preferred?L"当前 · 默认分支":L"当前分支"):key==preferred?L"默认分支":L"本地分支";
            Json base={{"kind",remote?"origin":"local"},{"name",branch},{"tip",tips.at(key)}};
            if(remote)base["repo"]=repo;
            choices.push_back({std::move(base),wide(key),role});
        };
        bool remoteDefault=!preferred.empty() && !desktop.branchTips.contains(preferred);
        if(remoteDefault)add("origin/"+preferred,true);
        else add(preferred,false);
        if(current!=preferred)add(current,false);
        for(const auto& [key,tip]:desktop.branchTips.items())
            if(key!=preferred && key!=current)add(key,false);
        for(const auto& [key,tip]:desktop.trackingTips.items())
            if(!remoteDefault || key!="origin/"+preferred)add(key,true);
    }
    bool needsFetch() const {return choices.at(index).base.value("tip","").empty();}
    bool matches() const {
        return localMode && !desktop.task.valid() && desktop.path==path && desktop.version==version &&
            desktop.origin.value("repo","")==repo && desktop.forkParent()==parent;
    }
    void update(HWND h) {
        index=int(send(h,PICK_START,LB_GETCURSEL));
        if(size_t(index)>=choices.size()){enabled(h,IDOK,false);return;}
        name=readField(h,NEW_BRANCH);
        auto problem=branchNameProblem(name);
        bool fetch=needsFetch();
        const auto& choice=choices[index];
        std::wstring hint;
        if(fetch) {
            GitJob job;
            if(selected>=0)job.account=accounts.at(selected);
            hint=job.route()+L"\r\n抓取后请核对上游提交，再创建分支。";
        } else if(problem && !name.empty())hint=problem;
        else if(desktop.trackingTips.contains("origin/"+name))
            hint=L"origin 已有同名分支。仅创建本地分支，不设置跟踪关系。";
        else if(choice.base.at("tip")==version.at("head"))
            hint=L"起点与当前提交相同。工作区和暂存区的更改将保留。";
        else if(desktop.changeCount)hint=L"起点不同，下一步可选择带走更改或搁置在原分支。";
        else if(choice.base.at("kind")=="origin")hint=L"将使用上次抓取的提交，不设置跟踪关系或推送。";
        else hint=L"仅创建本地分支，原分支保持不变。";
        set(h,INFO,hint);
        set(h,IDOK,fetch?L"抓取上游…":L"创建并切换");
        enabled(h,IDOK,fetch || !problem);
    }
    void fetch(HWND h) {
        if(!matches())return;
        GitJob job;
        if(selected>=0)job.account=accounts.at(selected);
        job.title=L"抓取上游默认分支";job.path=path;
        job.query={{"op","fetchParentBase"},{"repo",repo},{"parent",parent},{"version",version},
            {"confirmed",true},{"confirmedId",job.account.value("id","")}};
        if(DialogBoxParamW(app,MAKEINTRESOURCEW(SYNC_DIALOG),h,syncProc,(LPARAM)&job)!=IDOK)return;
        if(!job.result.value("ok",false)) {
            set(h,INFO,wide(job.result.value("error","抓取失败，请重试或选择本地起点")));return;
        }
        choices.front().base["tip"]=job.result.at("sha");
        InvalidateRect(GetDlgItem(h,PICK_START),nullptr,FALSE);
        update(h);SetFocus(GetDlgItem(h,NEW_BRANCH));
    }
    void draw(HWND h,const DRAWITEMSTRUCT& item) const {
        if(item.itemID>=choices.size())return;
        auto& choice=choices[item.itemID];
        auto dc=item.hDC;
        auto r=item.rcItem;
        auto u=[&](int n){return px(h,n);};
        bool picked=(item.itemState&ODS_SELECTED)!=0,active=picked && GetFocus()==item.hwndItem;
        auto secondary=active?white:muted;
        fill(dc,r,active?blue:picked?highlight:surface);
        glyph(dc,picked?PICKER_LIST:BRANCH_PICK,u(17),(r.top+r.bottom)/2-u(8),u(16),picked && !active?accent:secondary);
        r.left=u(43);r.right-=u(17);
        auto tip=wide(choice.base.value("tip","").substr(0,8));
        auto detail=choice.role+L"    "+(tip.empty()?L"待抓取":tip);
        int width=labelWidth(dc,detail,smallFont);
        label(dc,{r.right-width,r.top,r.right,r.bottom},detail,smallFont,secondary,DT_RIGHT);
        r.right-=width+u(10);
        label(dc,r,choice.title,picked?compactBold:compactFont,active?white:ink);
    }
};
INT_PTR CALLBACK branchStartProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    auto view=reinterpret_cast<BranchStart*>(GetWindowLongPtrW(h,DWLP_USER));
    if(msg==WM_MEASUREITEM && w==PICK_START) {
        reinterpret_cast<MEASUREITEMSTRUCT*>(l)->itemHeight=px(h,35);return TRUE;
    }
    if(msg==WM_INITDIALOG) {
        view=reinterpret_cast<BranchStart*>(l);SetWindowLongPtrW(h,DWLP_USER,l);
        styleDialog(h);
        for(int id:{HEADING,PICK_NEW_TITLE})send(h,id,WM_SETFONT,(WPARAM)compactBold,TRUE);
        send(h,INFO,WM_SETFONT,(WPARAM)smallFont,TRUE);
        set(h,HEADING,L"选择起点    ·    当前分支 "+wide(view->current));
        send(h,NEW_BRANCH,EM_SETCUEBANNER,TRUE,(LPARAM)L"例如 feature/navigation");
        for(const auto& choice:view->choices) {
            auto text=choice.title+L"    "+choice.role;
            send(h,PICK_START,LB_ADDSTRING,0,(LPARAM)text.c_str());
        }
        fitDialogRows(h,PICK_START,view->choices.size());
        send(h,PICK_START,LB_SETCURSEL,0);
        if(!view->name.empty())set(h,NEW_BRANCH,wide(view->name));
        view->update(h);SetFocus(GetDlgItem(h,NEW_BRANCH));return FALSE;
    }
    if(!view)return FALSE;
    if(msg==WM_DRAWITEM) {
        if(w!=PICK_START)return repositoryDivider(w,l);
        view->draw(h,*reinterpret_cast<DRAWITEMSTRUCT*>(l));return TRUE;
    }
    if(msg!=WM_COMMAND)return FALSE;
    auto id=LOWORD(w);
    if(id==IDCANCEL){EndDialog(h,IDCANCEL);return TRUE;}
    if((id==NEW_BRANCH && HIWORD(w)==EN_CHANGE) || (id==PICK_START && HIWORD(w)==LBN_SELCHANGE)) {
        view->update(h);return TRUE;
    }
    if(id!=IDOK)return FALSE;
    view->update(h);
    if(!IsWindowEnabled(GetDlgItem(h,IDOK)))return TRUE;
    if(view->needsFetch())view->fetch(h);
    else EndDialog(h,IDOK);
    return TRUE;
}
void chooseBranchStart(HWND h,std::string proposed) {
    BranchStart view(std::move(proposed));
    if(view.choices.empty() || DialogBoxParamW(app,MAKEINTRESOURCEW(BRANCH_BASE_DIALOG),h,
        branchStartProc,(LPARAM)&view)!=IDOK)return;
    if(!view.matches()){set(h,STATUS,L"仓库已变化，请重新选择分支起点");return;}
    desktop.start(h,{{"op","checkout"},{"version",view.version},{"target",view.name},
        {"branchBase",view.choices.at(view.index).base},{"confirmed",true}});
}
