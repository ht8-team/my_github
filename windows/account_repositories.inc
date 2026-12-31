// This editor never changes the selected account or opens a worktree.
// A review includes changes hidden by the filter and is rechecked on save.
struct AccountRepositories {
    struct Profile {int index;std::string id;std::wstring title;};
    Profile target;
    std::vector<Profile> sources;
    int source=0;
    repositories::Membership model;
    std::vector<size_t> visible;
    std::future<Json> task;
    std::shared_ptr<std::atomic_bool> cancelled=std::make_shared<std::atomic_bool>(false);
    Json review;
    repositories::Names requested;
    bool ready=false;
    std::wstring outcome;
    using Row=repositories::Membership::Row;
    explicit AccountRepositories(int index):target{index,profileId(index),profileTitle(index)} {
        sources.push_back({-2,"",L"仅此账号的仓库"});
        for(int i=-1;i<int(accounts.size());++i)
            if(profileId(i)!=target.id)sources.push_back({i,profileId(i),profileTitle(i)});
    }
    static bool matches(const Profile& p) {
        return p.index==-2 || (p.index>=-1 && p.index<int(accounts.size()) &&
            profileId(p.index)==p.id && profileTitle(p.index)==p.title);
    }
    std::string active() const {return localMode && target.id==recentOwner()?desktop.path:"";}
    bool current() const {
        return matches(target) && matches(sources.at(source)) && active()==model.current &&
            !desktop.task.valid() && !cloning.job;
    }
    static std::wstring title(const Row& row) {
        return row.alias.empty()?folderName(row.path):wide(row.alias);
    }
    static std::wstring description(const Row& row) {
        return row.repo.empty()?L"本地仓库":wide(row.repo);
    }
    static std::wstring state(const Row& row) {
        if(row.active)return L"正在使用";
        if(row.pending)return L"标签待发布";
        if(row.changed())return row.chosen?L"将添加":L"将移除";
        return row.present?L"已登记":L"未登记";
    }
    void controls(HWND h) {
        size_t chosen=0,added=0,removed=0;
        for(auto& row:model.rows) {
            chosen+=row.chosen;
            if(row.changed())row.chosen?++added:++removed;
        }
        bool changed=added || removed,checking=task.valid(),editing=review.is_null() && !checking;
        auto count=review.is_null()?L"已选 "+std::to_wstring(chosen)+L" / "+std::to_wstring(model.rows.size()):
            L"共 "+std::to_wstring(added+removed)+L" 项更改";
        set(h,MANAGED_TOTAL,count+L"    ·    添加 "+std::to_wstring(added)+L"    ·    移除 "+std::to_wstring(removed));
        enabled(h,MANAGED_SOURCE,editing && !changed);
        enabled(h,QUERY,editing);
        enabled(h,MANAGED_CLEAR,editing && !text(h,QUERY).empty());
        for(int id:{MANAGED_ALL,MANAGED_NONE})enabled(h,id,editing && !visible.empty());
        enabled(h,MANAGED_BACK,!checking && (changed || !ready));
        bool incomplete=!review.is_null() && visible.size()!=added+removed;
        enabled(h,IDOK,ready && changed && !checking && !incomplete);
        set(h,IDOK,checking?L"检查中…":review.is_null()?L"核对更改":L"保存更改");
        set(h,MANAGED_BACK,!ready?L"重新读取":review.is_null()?L"重置选择":L"返回修改");
        if(!ready)return;
        if(incomplete)set(h,INFO,L"未能显示全部更改，请返回修改后重试。");
        else if(checking)set(h,INFO,L"正在核对本机工作区和仓库来源…");
        else if(!review.is_null())set(h,INFO,L"只更新此账号的列表。移除会清除该项的别名和仓库选项，磁盘文件和远程仓库保留。\r\n新登记的目录共用文件与暂存区，来源账号的记录保持不变。");
        else if(changed)set(h,INFO,L"筛选不会清除其他选择。核对时会列出全部更改。\r\n更换来源前请先保存或重置选择。正在使用或有待发布标签的仓库将保留。");
        else set(h,INFO,L"勾选要保留的仓库，取消勾选可从此账号移除。\r\n从右上角选择来源，可添加其他档案的本地目录。不会切换账号或修改 Git 配置。");
        InvalidateRect(GetDlgItem(h,ITEMS),nullptr,FALSE);
    }
    void filter(HWND h) {
        auto query=text(h,QUERY);
        bool editing=review.is_null();
        for(int id:{QUERY,MANAGED_CLEAR,MANAGED_SOURCE,MANAGED_ALL,MANAGED_NONE})
            ShowWindow(GetDlgItem(h,id),editing?SW_SHOWNA:SW_HIDE);
        ShowWindow(GetDlgItem(h,MANAGED_REVIEW),editing?SW_HIDE:SW_SHOWNA);
        if(!editing)set(h,MANAGED_REVIEW,L"请核对全部更改（含筛选外的仓库）"+
            (requested.empty()?std::wstring{}:L"    ·    添加来源  "+sources.at(source).title));
        InvalidateRect(h,nullptr,TRUE);
        auto match=[&](const std::wstring& name) {
            return FindStringOrdinal(FIND_FROMSTART,name.c_str(),-1,query.c_str(),-1,TRUE)>=0;
        };
        send(h,ITEMS,WM_SETREDRAW,FALSE);send(h,ITEMS,LB_RESETCONTENT);visible.clear();
        for(size_t i=0;i<model.rows.size();++i) {
            auto& row=model.rows[i];
            if(!editing && !row.changed())continue;
            if(editing && !query.empty() && !match(title(row)) && !match(wide(row.path)) && !match(wide(row.repo)))continue;
            auto value=title(row)+L"    "+description(row)+L"    "+wide(row.path)+L"    "+state(row);
            auto index=send(h,ITEMS,LB_ADDSTRING,0,LPARAM(value.c_str()));
            if(index<0)continue;
            visible.push_back(i);send(h,ITEMS,LB_SETSEL,row.chosen,index);
        }
        send(h,ITEMS,WM_SETREDRAW,TRUE);
        set(h,OPT_EMPTY,!ready?L"无法读取仓库列表":model.rows.empty()?L"此列表中还没有本地仓库":L"没有匹配的仓库");
        ShowWindow(GetDlgItem(h,ITEMS),visible.empty()?SW_HIDE:SW_SHOWNA);
        ShowWindow(GetDlgItem(h,OPT_EMPTY),visible.empty()?SW_SHOWNA:SW_HIDE);
        controls(h);
    }
    void load(HWND h,int index) {
        if(size_t(index)>=sources.size() || task.valid() || !review.is_null())return;
        if(std::any_of(model.rows.begin(),model.rows.end(),[](const Row& row){return row.changed();})) {
            send(h,MANAGED_SOURCE,CB_SETCURSEL,source);return;
        }
        source=index;ready=false;model={};
        try {
            if(matches(target) && matches(sources.at(index))) {
                model.load(recentFolder(),target.id,sources.at(index).id,active());
                ready=true;
            }
        } catch(const std::exception&) {}
        filter(h);
        if(!ready)set(h,INFO,L"读取失败，请检查档案后重新读取。未修改任何列表。");
    }
    void select(HWND h,int command) {
        for(size_t i=0;i<visible.size();++i) {
            auto& row=model.rows[visible[i]];
            if(review.is_null() && !task.valid() && !row.locked())
                row.chosen=command==MANAGED_ALL || (command==ITEMS && send(h,ITEMS,LB_GETSEL,i)>0);
            if((send(h,ITEMS,LB_GETSEL,i)>0)!=row.chosen)send(h,ITEMS,LB_SETSEL,row.chosen,i);
        }
        controls(h);
    }
    void verify(HWND h) {
        if(!ready || task.valid() || !IsWindowEnabled(GetDlgItem(h,IDOK)))return;
        if(!current()){set(h,INFO,L"账号或当前工作区已变化，请关闭后重新打开。");return;}
        requested=model.additions();
        try {
            task=std::async(std::launch::async,[paths=requested,stop=cancelled] {
                Json checks=Json::object();
                for(auto& [path,repo]:paths) {
                    if(stop->load())return Json(nullptr);
                    auto result=mygh::local(path,{{"op","registrationCandidate"}});
                    if(!result.value("ok",false) || result.value("repo","")!=repo)
                        return Json{{"invalid",path}};
                    checks[path]=result.at("checkout");
                }
                return checks;
            });
            controls(h);
        } catch(...) {set(h,INFO,L"无法开始本地检查，请稍后重试。");}
    }
    void poll(HWND h) {
        if(!task.valid() || task.wait_for(0s)!=std::future_status::ready)return;
        try {
            auto checked=task.get();
            if(!current() || checked.is_null())throw std::runtime_error("档案已变化");
            if(checked.contains("invalid") || (!review.is_null() && review!=checked)) {
                review=nullptr;filter(h);
                auto name=checked.contains("invalid")?folderName(checked.value("invalid","")):L"工作区";
                set(h,INFO,L"无法核对目录或来源，请先在来源档案中重新打开，或取消勾选。\r\n"+name);
                return;
            }
            if(review.is_null()) {
                review=std::move(checked);filter(h);
                SetFocus(GetDlgItem(h,MANAGED_BACK));return;
            }
            auto result=model.save(recentFolder(),requested);
            if(target.id==recentOwner())repoLibrary=std::move(result);
            outcome=L"已更新 "+target.title+L" 的仓库列表";
            EndDialog(h,IDOK);
        } catch(const std::exception&) {
            review=nullptr;ready=false;model={};filter(h);
            set(h,INFO,L"档案、仓库列表或存储状态已变化。未保存本次更改，请重新读取。");
        }
    }
    void draw(HWND h,const DRAWITEMSTRUCT& d) const {
        if(d.itemID>=visible.size())return;
        const auto& row=model.rows[visible[d.itemID]];
        auto u=[&](int n){return px(h,n);};
        auto dc=d.hDC;auto r=d.rcItem;
        bool focus=(d.itemState&ODS_FOCUS) && GetFocus()==d.hwndItem;
        int mid=(r.top+r.bottom)/2,x=r.left+u(10),y=mid-u(8),end=r.right-u(86);
        fill(dc,r,focus?highlight:surface);
        if(review.is_null()) {
            auto color=row.locked()?muted:row.chosen?blue:border();
            auto pen=CreatePen(PS_SOLID,1,color);
            auto previous=SelectObject(dc,pen),brush=SelectObject(dc,GetStockObject(DC_BRUSH));
            SetDCBrushColor(dc,row.chosen?color:surface);
            RoundRect(dc,x,y,x+u(16),y+u(16),u(5),u(5));
            if(row.chosen) {
                auto tick=CreatePen(PS_SOLID,u(2),RGB(255,255,255));SelectObject(dc,tick);
                MoveToEx(dc,x+u(3),y+u(8),nullptr);LineTo(dc,x+u(7),y+u(12));LineTo(dc,x+u(13),y+u(4));
                SelectObject(dc,pen);DeleteObject(tick);
            }
            SelectObject(dc,previous);SelectObject(dc,brush);DeleteObject(pen);
        } else glyph(dc,REPOSITORY,x,y,u(16),muted);
        auto name=title(row);
        if(!row.repo.empty())name+=L"    ·    "+wide(row.repo);
        label(dc,{x+u(26),r.top+u(3),end,mid+u(2)},name,compactBold,ink);
        label(dc,{end, r.top,r.right-u(10),r.bottom},state(row),smallFont,
            row.changed()?(row.chosen?accent:dark?RGB(255,123,114):RGB(180,35,42)):muted,DT_RIGHT);
        RECT path{x+u(26),mid,end,r.bottom-u(3)};
        auto old=SelectObject(dc,smallFont);SetTextColor(dc,muted);SetBkMode(dc,TRANSPARENT);
        DrawTextW(dc,wide(row.path).c_str(),-1,&path,DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX|DT_PATH_ELLIPSIS);
        SelectObject(dc,old);
        if(focus)DrawFocusRect(dc,&r);
    }
    static INT_PTR CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l) {
        auto f=reinterpret_cast<AccountRepositories*>(GetWindowLongPtrW(h,DWLP_USER));
        if(msg==WM_INITDIALOG) {
            f=reinterpret_cast<AccountRepositories*>(l);SetWindowLongPtrW(h,DWLP_USER,l);
            styleDialog(h);
            send(h,HEADING,WM_SETFONT,WPARAM(heading),TRUE);
            send(h,INFO,WM_SETFONT,WPARAM(smallFont),TRUE);
            set(h,HEADING,L"管理 "+f->target.title+L" 的本地仓库");
            send(h,QUERY,EM_SETCUEBANNER,TRUE,LPARAM(L"筛选名称、别名、路径或所有者"));
            send(h,ITEMS,LB_SETITEMHEIGHT,0,px(h,48));
            for(auto& p:f->sources) {
                auto name=p.index==-2?p.title:L"同时显示    "+p.title;
                if(send(h,MANAGED_SOURCE,CB_ADDSTRING,0,LPARAM(name.c_str()))<0){EndDialog(h,IDCANCEL);return TRUE;}
            }
            send(h,MANAGED_SOURCE,CB_SETCURSEL,0);
            if(!SetTimer(h,17,40,nullptr)){EndDialog(h,IDCANCEL);return TRUE;}
            f->load(h,0);return TRUE;
        }
        if(!f)return FALSE;
        if(msg==WM_DRAWITEM) {
            if(w!=ITEMS)return repositoryDivider(w,l);
            f->draw(h,*reinterpret_cast<DRAWITEMSTRUCT*>(l));return TRUE;
        }
        if(msg==WM_TIMER && w==17){f->poll(h);return TRUE;}
        if(msg==WM_DESTROY) {
            KillTimer(h,17);f->cancelled->store(true);CloneForm::discard(f->task);return TRUE;
        }
        if(msg!=WM_COMMAND)return FALSE;
        int id=LOWORD(w);
        if(id==IDCANCEL){EndDialog(h,IDCANCEL);return TRUE;}
        if(id==ITEMS && HIWORD(w)==LBN_SELCHANGE){f->select(h,id);return TRUE;}
        if(f->task.valid())return TRUE;
        if(id==IDOK){f->verify(h);return TRUE;}
        if(id==MANAGED_BACK) {
            if(!f->ready)f->load(h,f->source);
            else {
                if(f->review.is_null())for(auto& row:f->model.rows)row.chosen=row.present;
                f->review=nullptr;f->filter(h);
            }
            SetFocus(GetDlgItem(h,QUERY));return TRUE;
        }
        if(!f->review.is_null())return TRUE;
        if(id==MANAGED_SOURCE && HIWORD(w)==CBN_SELCHANGE)f->load(h,int(send(h,id,CB_GETCURSEL)));
        else if(id==QUERY && HIWORD(w)==EN_CHANGE)f->filter(h);
        else if(id==MANAGED_CLEAR){set(h,QUERY,L"");SetFocus(GetDlgItem(h,QUERY));}
        else if(id==MANAGED_ALL || id==MANAGED_NONE)f->select(h,id);
        else return FALSE;
        return TRUE;
    }
};
void manageAccountRepositories(HWND h,int index) {
    if(index<0 || index>=int(accounts.size()))return;
    AccountRepositories form(index);
    if(DialogBoxParamW(app,MAKEINTRESOURCEW(ACCOUNT_REPOS_DIALOG),h,AccountRepositories::proc,LPARAM(&form))==IDOK)
        set(h,INFO,form.outcome);
}
