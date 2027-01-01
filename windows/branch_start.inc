// A branch tip is a snapshot. Accepting the dialog passes the full ref identity
// and object ID to the core, including when the switch needs a second prompt.
struct BranchStart {
    struct Choice {
        Json base;
        std::wstring title,role;
        std::wstring folded=ChangeList::fold(title),sha=wide(base.value("tip",""));
    };
    std::vector<Choice> choices;
    ChangeList search;
    ListTips details;
    bool composing=false;
    std::string owner=recentOwner();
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
    bool selectSource(const std::string& source,bool tracking) {
        auto title=wide(source);
        for(int i=0;i<int(choices.size());++i)
            if(choices[i].title==title && choices[i].base.at("kind")==(tracking?"origin":"local")) {
                index=i;return true;
            }
        return false;
    }
    bool needsFetch() const {return size_t(index)<choices.size() && choices[index].base.at("kind")=="parent" && choices[index].sha.empty();}
    bool matches() const {
        return localMode && !desktop.task.valid() && owner==recentOwner() && desktop.path==path && desktop.version==version &&
            desktop.origin.value("repo","")==repo && desktop.forkParent()==parent;
    }
    void update(HWND h) {
        int row=int(send(h,PICK_START,LB_GETCURSEL));
        index=row<0?-1:int(send(h,PICK_START,LB_GETITEMDATA,row));
        if(size_t(index)>=choices.size()) {
            set(h,INFO,L"清空筛选可重新查看所有起点。");
            set(h,IDOK,L"创建并切换");enabled(h,IDOK,false);return;
        }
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
    #include "branch_start_search.inc"
    void receivedParent(HWND h,int source,const std::string& sha) {
        if(!matches() || index!=source || !needsFetch()) {
            set(h,INFO,L"账号、仓库或起点已变化，请重新选择起点。");return;
        }
        auto& choice=choices.at(source);
        choice.base["tip"]=sha;
        choice.sha=wide(sha);
        filter(h,true);SetFocus(GetDlgItem(h,NEW_BRANCH));
    }
    void fetch(HWND h) {
        if(!matches() || !needsFetch())return;
        int source=index;
        GitJob job;
        if(selected>=0)job.account=accounts.at(selected);
        job.title=L"抓取上游默认分支";job.path=path;
        job.query={{"op","fetchParentBase"},{"repo",repo},{"parent",parent},{"version",version},
            {"confirmed",true},{"confirmedId",job.account.value("id","")}};
        if(DialogBoxParamW(app,MAKEINTRESOURCEW(SYNC_DIALOG),h,syncProc,(LPARAM)&job)!=IDOK)return;
        if(!job.result.value("ok",false)) {
            set(h,INFO,wide(job.result.value("error","抓取失败，请重试或选择本地起点")));return;
        }
        receivedParent(h,source,job.result.at("sha").get<std::string>());
    }
    void draw(HWND h,const DRAWITEMSTRUCT& item) const {
        if(item.itemID==UINT(-1) || item.itemData>=choices.size())return;
        auto& choice=choices[item.itemData];
        auto dc=item.hDC;
        auto r=item.rcItem;
        auto u=[&](int n){return px(h,n);};
        bool picked=(item.itemState&ODS_SELECTED)!=0,active=picked && GetFocus()==item.hwndItem;
        auto secondary=active?white:muted;
        fill(dc,r,active?blue:picked?highlight:surface);
        glyph(dc,picked?PICKER_LIST:BRANCH_PICK,u(17),(r.top+r.bottom)/2-u(8),u(16),picked && !active?accent:secondary);
        r.left=u(43);r.right-=u(17);
        auto tip=choice.sha.empty()?L"待抓取":choice.sha.substr(0,8);
        int width=labelWidth(dc,tip,smallFont);
        RECT hash{r.right-width,r.top,r.right,r.bottom};
        if(hashMatch(choice))drawHits(dc,hash,tip,smallFont,secondary,active,{{0,std::min(8,int(search.query.size()))}});
        else label(dc,hash,tip,smallFont,secondary,DT_RIGHT);
        r.right=hash.left-u(16);
        auto size=labelWidth(dc,choice.role,smallFont);
        label(dc,{r.right-size,r.top,r.right,r.bottom},choice.role,smallFont,secondary,DT_RIGHT);
        r.right-=size+u(12);
        ChangeList::Spans hits;
        if(!search.query.empty())search.rank(choice.folded,&hits);
        drawHits(dc,r,choice.title,picked?compactBold:compactFont,active?white:ink,active,hits);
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
        for(int id:{INFO,RANGE_COUNT})send(h,id,WM_SETFONT,(WPARAM)smallFont,TRUE);
        set(h,HEADING,L"选择起点    ·    当前分支 "+wide(view->current));
        send(h,NEW_BRANCH,EM_SETCUEBANNER,TRUE,(LPARAM)L"例如 feature/navigation");
        send(h,QUERY,EM_SETCUEBANNER,TRUE,(LPARAM)L"筛选分支名或提交 ID 前缀    Ctrl+F");
        for(int id:{NEW_BRANCH,QUERY,PICK_START,PICKER_CLEAR,IDOK,IDCANCEL})
            SetWindowSubclass(GetDlgItem(h,id),BranchStart::input,1,(DWORD_PTR)view);
        fitDialogRows(h,PICK_START,view->choices.size());
        RECT list{};GetWindowRect(GetDlgItem(h,PICK_START),&list);
        MapWindowPoints(nullptr,h,reinterpret_cast<POINT*>(&list),2);
        MoveWindow(GetDlgItem(h,OPT_EMPTY),list.left,list.top,list.right-list.left,list.bottom-list.top,FALSE);
        auto proposed=std::move(view->name);
        view->filter(h);
        if(!proposed.empty())set(h,NEW_BRANCH,wide(proposed));
        view->update(h);SetFocus(GetDlgItem(h,NEW_BRANCH));return FALSE;
    }
    if(!view)return FALSE;
    if(msg==WM_DESTROY && view->details.window){DestroyWindow(view->details.window);view->details.window=nullptr;}
    if(msg==WM_DRAWITEM) {
        if(w!=PICK_START)return repositoryDivider(w,l);
        view->draw(h,*reinterpret_cast<DRAWITEMSTRUCT*>(l));return TRUE;
    }
    if(msg!=WM_COMMAND)return FALSE;
    auto id=LOWORD(w);
    if(id==IDCANCEL){EndDialog(h,IDCANCEL);return TRUE;}
    if(id==QUERY && HIWORD(w)==EN_CHANGE){view->filter(h);return TRUE;}
    if(id==PICKER_CLEAR){view->clear(h);return TRUE;}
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
void chooseBranchStart(HWND h,std::string proposed,const std::string& source={},bool tracking=false) {
    BranchStart view(std::move(proposed));
    if(!source.empty() && !view.selectSource(source,tracking)) {
        set(h,STATUS,L"起点分支已变化，请刷新仓库后重试");return;
    }
    if(view.choices.empty() || DialogBoxParamW(app,MAKEINTRESOURCEW(BRANCH_BASE_DIALOG),h,
        branchStartProc,(LPARAM)&view)!=IDOK)return;
    if(!view.matches()){set(h,STATUS,L"仓库已变化，请重新选择分支起点");return;}
    desktop.start(h,{{"op","checkout"},{"version",view.version},{"target",view.name},
        {"branchBase",view.choices.at(view.index).base},{"confirmed",true}});
}
