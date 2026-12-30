// Each tab owns its path. A profile change invalidates both tabs, including
// any pending catalog response and any selection made against the old account.
struct CloneForm {
    GitJob& job;
    int profile=selected;
    std::optional<CloneRecovery> recovery;
    bool url=false,updating=false,more=false,valid=false;
    int page=0,requested=0;
    std::wstring error;
    struct Destination {
        std::filesystem::path parent;
        std::wstring value;
        bool custom=false;
    } targets[2];
    RepositoryLocations locations;
    RepositorySuggestion suggestion;
    bool inactive=false;
    void resetTargets() {
        locations.load(profile);
        for(auto& target:targets)target={locations.initial(),{},false};
    }
    std::string repository;
    std::future<Json> catalog,checking;
    ULONGLONG due=0;
    unsigned revision=0,examining=0;
    struct Entry {
        std::wstring name,owner,folded;
        bool personal,privateRepo,fork,archived;
    };
    std::map<std::wstring,Entry> entries;
    struct Row {const Entry* item;std::wstring heading;};
    std::vector<Row> visible;
    ChangeList search;
    std::map<int,RECT> bounds;
    RECT window{};
#ifdef MYGH_SCREEN_FIXTURE
    std::promise<Json> response;
#endif
    bool signedIn() const {return profile>=0 && !job.account.contains("sshRepo");}
    static void discard(std::future<Json>& task) {
        if(task.valid())jobs.push_back({0,std::move(task)});
    }
    void close(HWND h) {
        KillTimer(h,13);discard(catalog);discard(checking);
    }
    void resize(HWND h) {
        MONITORINFO monitor{sizeof monitor};
        GetMonitorInfoW(MonitorFromWindow(h,MONITOR_DEFAULTTONEAREST),&monitor);
        int full=window.bottom-window.top;
        int available=monitor.rcWork.bottom-monitor.rcWork.top-px(h,12);
        int cut=url?bounds[CLONE_RULE].top-bounds[CLONE_NOTE].bottom-px(h,12):
            std::clamp(full-available,0,std::max(0,int(bounds[ITEMS].bottom-bounds[ITEMS].top)-px(h,94)));
        auto width=window.right-window.left;
        int top=(window.top+window.bottom-full+cut)/2;
        top=std::max<int>(monitor.rcWork.top,std::min<int>(top,monitor.rcWork.bottom-full+cut));
        SetWindowPos(h,nullptr,window.left,top,width,full-cut,SWP_NOZORDER|SWP_NOACTIVATE);
        for(auto [id,r]:bounds) {
            if(id==CLONE_NOTE)continue;
            if(id==ITEMS)r.bottom-=url?0:cut;
            else {
                int offset=(id==CLONE_EMPTY || id==QUICK_LOGIN)?cut/2:cut;
                OffsetRect(&r,0,-offset);
            }
            MoveWindow(GetDlgItem(h,id),r.left,r.top,r.right-r.left,r.bottom-r.top,TRUE);
        }
        InvalidateRect(h,nullptr,TRUE);
    }
    static LRESULT CALLBACK keys(HWND item,UINT msg,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR data) {
        auto& form=*reinterpret_cast<CloneForm*>(data);
        auto h=GetParent(item);
        if(GetDlgCtrlID(item)==QUERY && (w==VK_DOWN || w==VK_UP) && !form.visible.empty()) {
            if(msg==WM_GETDLGCODE)return DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l);
            if(msg==WM_KEYDOWN) {
                auto list=GetDlgItem(h,ITEMS);
                auto i=int(send(h,ITEMS,LB_GETCURSEL));
                if(i<0)i=w==VK_DOWN?0:int(form.visible.size())-1;
                else i=std::clamp(i+(w==VK_DOWN?1:-1),0,int(form.visible.size())-1);
                SetFocus(list);send(h,ITEMS,LB_SETCURSEL,i);
                form.source(h);return 0;
            }
        }
        if(GetDlgCtrlID(item)==ITEMS && (msg==WM_LBUTTONDOWN || msg==WM_LBUTTONDBLCLK)) {
            auto hit=SendMessageW(item,LB_ITEMFROMPOINT,0,l);
            auto i=LOWORD(hit);RECT r{};
            if(HIWORD(hit) || i>=form.visible.size() || SendMessageW(item,LB_GETITEMRECT,i,(LPARAM)&r)==LB_ERR)return 0;
            if(!form.visible[i].heading.empty())r.top+=px(h,26);
            if(!PtInRect(&r,POINT{short(LOWORD(l)),short(HIWORD(l))}))return 0;
        }
        return DefSubclassProc(item,msg,w,l);
    }
    void draw(HWND h,const DRAWITEMSTRUCT& d) const {
        auto dc=d.hDC;RECT r=d.rcItem;
        auto u=[&](int n){return px(h,n);};
        if(d.CtlID==REPO_BADGE){fill(dc,r,surface);glyph(dc,GIT_CLONE,0,0,u(19),muted);return;}
        if(d.CtlID!=ITEMS){fill(dc,r,border());return;}
        fill(dc,r,surface);
        if(d.itemID>=visible.size())return;
        const auto& row=visible[d.itemID];
        if(!row.heading.empty()) {
            int end=r.top+u(26);
            fill(dc,{0,r.top,r.right,end},canvas);
            label(dc,{u(19),r.top,r.right-u(10),end},row.heading,compactBold,muted);
            r.top=end;
        }
        bool picked=(d.itemState&ODS_SELECTED)!=0;
        bool active=picked && GetFocus()==d.hwndItem;
        fill(dc,r,active?blue:picked?highlight:surface);
        auto fg=active?white:ink,secondary=active?white:muted;
        auto& repo=*row.item;
        int mid=(r.top+r.bottom)/2;
        glyph(dc,repo.privateRepo?CLONE_LOCK:repo.fork?CLONE_FORK:REPOSITORY,u(19),mid-u(8),u(16),secondary);
        r.left=u(44);r.right-=u(16);
        if(repo.archived) {
            RECT badge{r.right-u(50),mid-u(10),r.right,mid+u(10)};
            SetDCBrushColor(dc,active?white:border());FrameRect(dc,&badge,(HBRUSH)GetStockObject(DC_BRUSH));
            label(dc,badge,L"已归档",smallFont,secondary,DT_CENTER);r.right=badge.left-u(8);
        }
        ChangeList::Spans hits;
        if(!search.query.empty() && labelWidth(dc,repo.name,bodyFont)<=r.right-r.left && search.rank(repo.folded,&hits))
            for(auto [a,b]:hits) {
                int left=r.left+labelWidth(dc,repo.name.substr(0,a),bodyFont);
                int right=r.left+labelWidth(dc,repo.name.substr(0,b),bodyFont);
                fill(dc,{left,mid-u(9),right,mid+u(9)},active?RGB(8,70,145):dark?RGB(109,83,25):RGB(255,231,153));
            }
        label(dc,r,repo.name,bodyFont,fg);
    }
    void checkPath(HWND h) {
        ++revision;due=0;valid=false;enabled(h,IDOK,false);
        suggestion.show(h);
        auto destination=std::filesystem::path(targets[url].value);
        auto leaf=destination.filename().wstring();
        set(h,CLONE_FOLDER_NAME,repository.empty() || leaf.empty()?L"":L"目标文件夹    ·    "+leaf);
        job.query.erase("repo");job.path.clear();
        if(job.account.contains("sshRepo")){set(h,INFO,L"请选择 OAuth 或 Token 账号进行 HTTPS 克隆。");return;}
        if(repository.empty()) {
            set(h,INFO,url?L"请输入 owner/repo 或 GitHub HTTPS 地址。":signedIn()?L"请选择要克隆的仓库。":L"也可以在 URL 页克隆公开仓库。");return;
        }
        if(!destination.is_absolute()){set(h,INFO,L"请输入完整的本地路径。");return;}
        if(recovery) {
            if(destination.lexically_normal()!=destination) {
                set(h,INFO,L"请使用完整目录，不要包含 . 或 .. 路径段。");return;
            }
            if(!recovery->matches(repoLibrary,utfPath(destination))) {
                set(h,INFO,L"目标已登记或原记录已变化，请核对账号和仓库路径。");return;
            }
        }
        set(h,INFO,L"正在检查本地路径…");due=GetTickCount64()+120;
    }
    void suggest(HWND h) {
        auto& target=targets[url];
        if(!target.custom) {
            auto path=target.parent;
            if(!repository.empty())path/=wide(repository.substr(repository.find('/')+1));
            target.value=path.wstring();
        }
        updating=true;
        if(text(h,CLONE_TARGET)!=target.value) {
            set(h,CLONE_TARGET,target.value);
            send(h,CLONE_TARGET,EM_SETSEL,target.value.size(),target.value.size());
            send(h,CLONE_TARGET,EM_SCROLLCARET);
        }
        updating=false;checkPath(h);
    }
    void source(HWND h) {
        repository.clear();
        if(url) {
            try {
                auto name=mygh::githubRepository(readField(h,CLONE_SOURCE));
                if(!name.ends_with(".git"))repository=std::move(name);
            }
            catch(const std::runtime_error&) {}
        } else {
            auto i=send(h,ITEMS,LB_GETCURSEL);
            if(size_t(i)<visible.size())repository=toUtf8(visible[i].item->name);
        }
        suggest(h);
    }
    void pollPath(HWND h) {
        if(checking.valid()) {
            if(checking.wait_for(0s)!=std::future_status::ready)return;
            auto result=checking.get();
            if(examining==revision) {
                valid=result.value("ok",false);enabled(h,IDOK,valid);
                if(!valid) {
                    set(h,INFO,wide(result.value("error","无法读取目标目录")));
                    suggestion.show(h,result.value("alternative",""));
                } else {
                    job.query["repo"]=repository;job.path=result.at("path").get<std::string>();
                    if(recovery)set(h,INFO,L"克隆成功后更新此账号的仓库位置，保留别名和贡献目标。");
                    else set(h,INFO,profile!=selected?L"克隆成功后切换到 "+wide(display(job.account)):wide(repository));
                }
            }
        }
        if(!due || GetTickCount64()<due)return;
        due=0;examining=revision;
        checking=std::async(std::launch::async,[value=targets[url].value]() -> Json {
            try {
                auto path=std::filesystem::path(value);
                auto result=mygh::gitdetail::previewRepositoryTarget(path);
                result["ok"]=result.contains("path");
                return result;
            } catch(const std::filesystem::filesystem_error&) {
                return {{"ok",false},{"error","无法访问目标目录，请检查路径和权限"}};
            } catch(const std::exception& e){return {{"ok",false},{"error",e.what()}};}
        });
    }
    void status(HWND h) {
        bool loading=catalog.valid(),show=!url && signedIn();
        auto count=std::to_wstring(visible.size())+L" / "+std::to_wstring(entries.size())+L" 个仓库";
        set(h,CLONE_STATUS,loading?L"正在加载仓库…":!error.empty()?error:more?count+L"    ·    还有更多":count);
        set(h,CLONE_EMPTY,!signedIn()?L"登录 GitHub.com 后可浏览你的仓库。":
            loading?L"正在从 GitHub 获取仓库…":!error.empty()?error:
            !search.query.empty()?L"已加载的仓库中没有匹配项。":L"此账号暂无可见仓库。");
        for(int id:{QUERY,CLONE_REFRESH,CLONE_STATUS})ShowWindow(GetDlgItem(h,id),show?SW_SHOWNA:SW_HIDE);
        ShowWindow(GetDlgItem(h,ITEMS),show && !visible.empty()?SW_SHOWNA:SW_HIDE);
        ShowWindow(GetDlgItem(h,CLONE_EMPTY),!url && visible.empty()?SW_SHOWNA:SW_HIDE);
        ShowWindow(GetDlgItem(h,QUICK_LOGIN),!url && !signedIn()?SW_SHOWNA:SW_HIDE);
        ShowWindow(GetDlgItem(h,CLONE_MORE),show && (more || !error.empty())?SW_SHOWNA:SW_HIDE);
        enabled(h,CLONE_REFRESH,!loading);enabled(h,CLONE_MORE,!loading);
        set(h,CLONE_MORE,error.empty()?L"加载更多":L"重试");
    }
    void filter(HWND h) {
        auto previous=send(h,ITEMS,LB_GETCURSEL);
        std::wstring keep=size_t(previous)<visible.size()?visible[previous].item->folded:L"";
        search.query=ChangeList::fold(text(h,QUERY));
        std::vector<std::pair<int,const Entry*>> matches;
        for(auto& [key,item]:entries) {
            int rank=search.rank(item.folded);
            if(rank)matches.emplace_back(rank,&item);
        }
        if(!search.query.empty())std::stable_sort(matches.begin(),matches.end(),[](auto a,auto b){return a.first>b.first;});
        send(h,ITEMS,WM_SETREDRAW,FALSE);send(h,ITEMS,LB_RESETCONTENT);visible.clear();
        std::wstring group;
        int selection=-1;
        for(auto [rank,item]:matches) {
            auto next=search.query.empty()?(item->personal?std::wstring(L"我的仓库"):item->owner):L"搜索结果";
            auto pos=send(h,ITEMS,LB_ADDSTRING,0,(LPARAM)item->name.c_str());
            if(pos<0)continue;
            visible.push_back({item,group==next?L"":next});
            send(h,ITEMS,LB_SETITEMHEIGHT,pos,px(h,group==next?31:57));
            if(keep==item->folded)selection=int(pos);
            group=next;
        }
        if(selection<0 && !visible.empty() && !search.query.empty())selection=0;
        send(h,ITEMS,LB_SETCURSEL,selection);
        send(h,ITEMS,WM_SETREDRAW,TRUE);
        InvalidateRect(GetDlgItem(h,ITEMS),nullptr,TRUE);
        status(h);if(!url)source(h);
    }
    void resetList(HWND h) {
        discard(catalog);
        visible.clear();entries.clear();send(h,ITEMS,LB_RESETCONTENT);
        error.clear();more=false;page=requested=0;
    }
    void fetchPage(HWND h,int number) {
        if(!signedIn() || catalog.valid())return;
        if(number==1)resetList(h);
        requested=number;error.clear();
        if(!url)source(h);
#ifdef MYGH_SCREEN_FIXTURE
        response=std::promise<Json>{};catalog=response.get_future();
#else
        catalog=request(job.account,{{"op","cloneRepositories"},{"page",number}});
#endif
        status(h);
    }
    void poll(HWND h) {
        if(catalog.valid() && catalog.wait_for(0s)==std::future_status::ready) {
            auto result=catalog.get();
            if(!result.value("ok",false)) {
                error=wide(result.value("error","无法获取仓库，请重试"));status(h);
            } else {
                page=requested;more=result.value("more",false) && page<10000;
                auto me=ChangeList::fold(wide(job.account.value("login","")));
                for(const auto& repo:result.at("repositories")) {
                    auto name=wide(repo.at("repo").get<std::string>()),folded=ChangeList::fold(name);
                    auto owner=name.substr(0,name.find(L'/'));
                    bool personal=ChangeList::fold(owner)==me;
                    auto key=(personal?L"0/":L"1/")+folded;
                    entries.try_emplace(key,Entry{name,owner,folded,personal,repo.at("private"),repo.at("fork"),repo.at("archived")});
                }
                filter(h);
            }
        }
        pollPath(h);
    }
    void tab(HWND h,bool byURL) {
        url=byURL;
        CheckRadioButton(h,CLONE_GITHUB,CLONE_URL,url?CLONE_URL:CLONE_GITHUB);
        for(int id:{CLONE_SOURCE,CLONE_URL_LABEL,CLONE_NOTE})ShowWindow(GetDlgItem(h,id),url?SW_SHOWNA:SW_HIDE);
        resize(h);
        if(!url && signedIn() && !page && !catalog.valid() && error.empty())fetchPage(h,1);
        status(h);source(h);
        SetFocus(GetDlgItem(h,url?CLONE_SOURCE:signedIn()?QUERY:QUICK_LOGIN));
    }
    void selectProfile(HWND h,int index) {
        if(index<0 || size_t(index)>=accounts.size() || accounts.at(index).contains("sshRepo"))return;
        resetList(h);discard(checking);
        profile=index;job.account=accounts.at(index);
        updating=true;set(h,QUERY,L"");set(h,CLONE_SOURCE,L"");updating=false;
        resetTargets();
        set(h,CLONE_ACCOUNT,job.route());tab(h,url);
    }
    void chooseAccount(HWND h,bool login) {
        if(!login) {
            auto menu=CreatePopupMenu();
            for(int i=0;i<int(accounts.size());++i) {
                const auto& p=accounts.at(i);
                if(p.contains("sshRepo"))continue;
                auto title=wide(display(p))+L"    ·    "+routeName(p);
                AppendMenuW(menu,MF_STRING|(i==profile?MF_CHECKED:0),i+1,title.c_str());
            }
            if(GetMenuItemCount(menu))AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
            AppendMenuW(menu,MF_STRING,accounts.size()+1,L"登录 GitHub.com…");
            auto result=popup(h,CLONE_ACCOUNT,menu);
            if(!result)return;
            if(result<=int(accounts.size())) {
                if(result-1!=profile)selectProfile(h,result-1);
                return;
            }
        }
        Editor editor;editor.data=Json::object();editor.quick=true;editor.forClone=true;
        if(editAccount(h,editor)==IDOK) {
            accounts.push_back(std::move(editor.data));selectProfile(h,int(accounts.size())-1);
        }
    }
    void init(HWND h) {
        styleDialog(h);GetWindowRect(h,&window);
        if(recovery) {
            send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
            for(int id:{CLONE_NOTE,REPO_GUIDE,CLONE_FOLDER_NAME,INFO})send(h,id,WM_SETFONT,(WPARAM)smallFont,TRUE);
            set(h,HEADING,L"重新克隆    ·    "+repositoryTitle(recovery->original));
            set(h,CLONE_SOURCE,L"https://github.com/"+wide(recovery->repo)+L".git");
            set(h,REPO_GUIDE,job.route());
            url=true;repository=recovery->repo;
            resetTargets();
            targets[1].value=wide(recovery->original);targets[1].custom=true;
            suggest(h);
            SetFocus(GetDlgItem(h,CLONE_TARGET));
            send(h,CLONE_TARGET,EM_SETSEL,0,-1);return;
        }
        for(int id:{ITEMS,CLONE_EMPTY,QUICK_LOGIN,CLONE_NOTE,CLONE_STATUS,CLONE_MORE,CLONE_RULE,
                    CLONE_PATH_LABEL,CLONE_FOLDER_NAME,CLONE_TARGET,REPO_RECENT,CLONE_PICK,INFO,REPO_ALTERNATIVE,REPO_DIVIDER,IDOK,IDCANCEL})
            bounds[id]=dialogFieldRect(h,GetDlgItem(h,id),0);
        send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
        for(int id:{CLONE_NOTE,CLONE_STATUS,CLONE_FOLDER_NAME,INFO})send(h,id,WM_SETFONT,(WPARAM)smallFont,TRUE);
        for(int id:{QUERY,ITEMS})SetWindowSubclass(GetDlgItem(h,id),keys,1,DWORD_PTR(this));
        send(h,QUERY,EM_SETCUEBANNER,TRUE,(LPARAM)L"筛选仓库");
        send(h,CLONE_SOURCE,EM_SETCUEBANNER,TRUE,(LPARAM)L"https://github.com/owner/repo.git");
        send(h,CLONE_TARGET,EM_SETCUEBANNER,TRUE,(LPARAM)L"完整的本地仓库路径");
        set(h,CLONE_ACCOUNT,job.account.contains("sshRepo")?L"请选择 GitHub 账号":job.route());
        resetTargets();
        auto input=wide(job.query.value("repo",""));
        set(h,CLONE_SOURCE,input);
        tab(h,!input.empty() || profile<0);
    }
};

INT_PTR CALLBACK cloneProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    auto form=reinterpret_cast<CloneForm*>(GetWindowLongPtrW(h,DWLP_USER));
    if(msg==WM_MEASUREITEM && w==ITEMS) {
        reinterpret_cast<MEASUREITEMSTRUCT*>(l)->itemHeight=px(h,31);return TRUE;
    }
    if(msg==WM_INITDIALOG) {
        form=reinterpret_cast<CloneForm*>(l);
        form->init(h);SetWindowLongPtrW(h,DWLP_USER,l);
        if(!SetTimer(h,13,50,nullptr)){EndDialog(h,IDCANCEL);return TRUE;}
        return FALSE;
    }
    if(!form)return FALSE;
    if(msg==WM_DRAWITEM){form->draw(h,*reinterpret_cast<DRAWITEMSTRUCT*>(l));return TRUE;}
    if(msg==WM_ACTIVATE) {
        if(LOWORD(w)==WA_INACTIVE)form->inactive=true;
        else if(std::exchange(form->inactive,false))form->checkPath(h);
        return FALSE;
    }
    if(msg==WM_TIMER && w==13){form->poll(h);return TRUE;}
    if(msg==WM_DESTROY){form->close(h);return FALSE;}
    if(msg==WM_CLOSE){EndDialog(h,IDCANCEL);return TRUE;}
    if(msg!=WM_COMMAND || form->updating)return FALSE;
    int id=LOWORD(w),event=HIWORD(w);
    if(id==IDCANCEL){EndDialog(h,IDCANCEL);return TRUE;}
    if(form->recovery && (id==CLONE_GITHUB || id==CLONE_URL || id==CLONE_ACCOUNT || id==QUICK_LOGIN ||
       id==CLONE_REFRESH || id==CLONE_MORE || id==QUERY || id==ITEMS || id==CLONE_SOURCE))return TRUE;
    if(id==CLONE_GITHUB || id==CLONE_URL)form->tab(h,id==CLONE_URL);
    else if(id==CLONE_ACCOUNT || id==QUICK_LOGIN)form->chooseAccount(h,id==QUICK_LOGIN);
    else if(id==CLONE_REFRESH)form->fetchPage(h,1);
    else if(id==CLONE_MORE)form->fetchPage(h,form->page+1);
    else if(id==REPO_ALTERNATIVE && !form->suggestion.target.empty()) {
        SetFocus(GetDlgItem(h,CLONE_TARGET));
        set(h,CLONE_TARGET,form->suggestion.target.wstring());
    } else if(id==CLONE_PICK || id==REPO_RECENT) {
        auto folder=id==REPO_RECENT?form->locations.choose(h):chooseDirectory(h,L"选择父目录，将自动加上仓库名称");
        if(!folder.empty()) {
            auto& target=form->targets[form->url];
            target.parent=folder;target.custom=false;form->suggest(h);
        }
    } else if(id==QUERY && event==EN_CHANGE)form->filter(h);
    else if(id==CLONE_SOURCE && event==EN_CHANGE)form->source(h);
    else if(id==CLONE_TARGET && event==EN_CHANGE) {
        auto& target=form->targets[form->url];
        target.value=text(h,id);target.custom=true;form->checkPath(h);
    } else if(id==ITEMS && event==LBN_SELCHANGE)form->source(h);
    else if(id==IDOK && form->valid && !form->due && !form->checking.valid()) {
        if(form->recovery && !form->recovery->accepts(form->job)) {
            enabled(h,IDOK,false);set(h,INFO,L"账号、代理或仓库记录已变化，请重新选择。");return TRUE;
        }
        EndDialog(h,IDOK);
    }
    else return FALSE;
    return TRUE;
}
