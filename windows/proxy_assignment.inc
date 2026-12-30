namespace pool=mygh::pool;
const wchar_t* noListeners=L"未找到可用的独立监听。请在代理程序中选中节点并执行「监听所选」。";

pool::Pool queryListeners(int port) {
#ifdef MYGH_SCREEN_FIXTURE
    if(port==62001)return {};
    if(port==62002)throw std::runtime_error("本地代理 API 不可用");
    return {{"demo-a","http",20001,"192.0.2.11",""},{"demo-b","socks5",20002,"192.0.2.11",""},
            {"demo-c","http",20003,"192.0.2.12",""}};
#else
    return pool::discover(port);
#endif
}

// Only port numbers leave the account layer. The HTTP worker has no
// reference to the editor, account credentials, or any HWND.
std::set<int> occupiedPorts(const std::set<int>& exclude={}) {
    std::set<int> used;
    for(int i=0;i<int(accounts.size());++i)if(!exclude.contains(i)) {
        auto port=pool::binding(accounts[i]).port;
        if(port)used.insert(port);
    }
    return used;
}
void rememberListener(Json& profile,const Json& assigned,const Json& route) {
    auto& source=assigned.is_object()?assigned:profile;
    auto current=pool::binding(source),next=pool::binding(route);
    if(!current.id.empty() && current.mode==next.mode && current.port==next.port &&
       route.value("host","")=="127.0.0.1" && route.value("user","").empty() && route.value("password","").empty())
        profile["listenerId"]=current.id;
    else profile.erase("listenerId");
}
void saveApiPort(int port) {
    if(port==preferences.proxyApiPort)return;
    auto next=preferences;next.proxyApiPort=port;
    next.save(settingsFolder(),preferences);preferences=std::move(next);
}
void beginAssignment(HWND h,Editor& editor) {
    auto port=GetDlgItemInt(h,POOL_PORT,nullptr,FALSE);
    if(!port || port>65535){set(h,INFO,L"请输入 1–65535 之间的只读 API 端口。");return;}
    if(jobs.size()>=6){set(h,INFO,L"请求较多，请稍后重试");return;}
    auto used=occupiedPorts();
    if(accountRoute(h)>0 && text(h,SERVER)==L"127.0.0.1")used.insert(GetDlgItemInt(h,PORT_INPUT,nullptr,FALSE));
    try {
        if(!SetTimer(h,2,75,nullptr))throw std::runtime_error("timer");
        editor.task=std::async(std::launch::async,[used=std::move(used),port]()->Json {
            try {
                auto result=pool::allocate(queryListeners(port),{pool::Binding{}},used);
                if(result.empty())return {{"ok",false},{"error",toUtf8(noListeners)}};
                return {{"ok",true},{"route",pool::route(result.front())},{"apiPort",port}};
            } catch(const std::exception& ex){return {{"ok",false},{"error",ex.what()}};}
        });
        editor.assigning=true;enableFields(h,false);
        set(h,INFO,L"正在读取本机独立监听 · 127.0.0.1:"+std::to_wstring(port));
    } catch(...) {KillTimer(h,2);set(h,INFO,L"无法启动本机代理查询");}
}

struct ProxyAssignment {
    std::vector<int> indices,targets;
    std::shared_ptr<pool::Pool> endpoints=std::make_shared<pool::Pool>();
    std::future<Json> task;
    pool::Pool plan;
    std::wstring outcome;
    int apiPort=0;
    bool loading=false;
    static bool automatic(const Json& p) {
        return p.value("mode","direct")=="direct" || !pool::binding(p).id.empty();
    }
    void defaults(HWND h,bool all) {
        for(int i=0;i<int(indices.size());++i)
            send(h,ITEMS,LB_SETSEL,all || automatic(accounts[indices[i]]),i);
    }
    void preview(HWND h) {
        targets.clear();plan.clear();enabled(h,IDOK,false);
        if(loading || task.valid())return;
        if(!apiPort || apiPort!=GetDlgItemInt(h,POOL_PORT,nullptr,FALSE)) {
            set(h,INFO,L"请核对本机 API 端口，点击「刷新监听」。");
            set(h,POOL_TOTAL,L"");return;
        }
        auto keep=IsDlgButtonChecked(h,POOL_PRESERVE)==BST_CHECKED;
        std::vector<pool::Binding> prior;
        int manual=0;
        for(int i=0;i<int(indices.size());++i)if(send(h,ITEMS,LB_GETSEL,i)>0) {
            int index=indices[i];
            auto& profile=accounts[index];
            targets.push_back(index);
            if(!automatic(profile))++manual;
            prior.push_back(keep?pool::binding(profile):pool::Binding{});
        }
        auto used=occupiedPorts(std::set<int>(targets.begin(),targets.end()));
        plan=pool::allocate(*endpoints,prior,used,IsDlgButtonChecked(h,POOL_DISTINCT)==BST_CHECKED);
        std::set<int> available;
        for(auto& e:*endpoints)available.insert(e.port);
        set(h,POOL_TOTAL,std::to_wstring(available.size())+L" 个监听端口");
        if(available.empty())set(h,INFO,noListeners);
        else if(targets.empty())set(h,INFO,L"单击账号或按空格选择。手动代理默认不选中。");
        else {
            int shared=0,unknown=0;
            for(auto& e:plan) {
                if(!used.insert(e.port).second)++shared;
                if(e.ipv4.empty() && e.ipv6.empty())++unknown;
            }
            std::wstring info=L"已选 "+std::to_wstring(plan.size())+L" 个账号";
            if(shared)info+=L"    ·    复用端口 "+std::to_wstring(shared);
            if(unknown)info+=L"    ·    出口未知 "+std::to_wstring(unknown);
            if(manual)info+=L"    ·    将替换 "+std::to_wstring(manual)+L" 个手动代理及其认证信息";
            set(h,INFO,info);
            enabled(h,IDOK,plan.size()==targets.size());
        }
    }
    void redraw(HWND h) {
        InvalidateRect(GetDlgItem(h,ITEMS),nullptr,TRUE);
    }
    void reload(HWND h) {
        if(task.valid())return;
        auto port=GetDlgItemInt(h,POOL_PORT,nullptr,FALSE);
        apiPort=0;plan.clear();targets.clear();redraw(h);
        enabled(h,IDOK,false);set(h,POOL_TOTAL,L"");
        if(!port || port>65535){set(h,INFO,L"请输入 1–65535 之间的只读 API 端口。");return;}
        if(jobs.size()>=6){set(h,INFO,L"请求较多，请稍后重试");return;}
        try {
            if(!SetTimer(h,17,75,nullptr))throw std::runtime_error("timer");
            auto found=std::make_shared<pool::Pool>();
            task=std::async(std::launch::async,[found,port]()->Json {
                try {*found=queryListeners(port);return {{"ok",true}};}
                catch(const std::exception& ex){return {{"ok",false},{"error",ex.what()}};}
            });
            endpoints=std::move(found);
            enabled(h,POOL_RELOAD,false);enabled(h,POOL_PORT,false);
            set(h,INFO,L"正在读取本机的独立监听与出口信息…");
        } catch(...) {KillTimer(h,17);set(h,INFO,L"无法启动本机代理查询");}
    }
    void poll(HWND h) {
        if(!task.valid() || task.wait_for(0s)!=std::future_status::ready)return;
        KillTimer(h,17);enabled(h,POOL_RELOAD,true);enabled(h,POOL_PORT,true);
        auto result=task.get();
        if(!result.value("ok",false)){set(h,INFO,wide(result.value("error","读取失败")));return;}
        apiPort=GetDlgItemInt(h,POOL_PORT,nullptr,FALSE);
        preview(h);redraw(h);
    }
    void draw(HWND h,const DRAWITEMSTRUCT& d) const {
        if(d.itemID>=indices.size())return;
        auto dc=d.hDC;
        auto u=[&](int n){return px(h,n);};
        int index=indices[d.itemID];
        const auto& p=accounts[index];
        auto r=d.rcItem;
        bool checked=d.itemState&ODS_SELECTED;
        SetDCBrushColor(dc,checked?highlight:surface);
        FillRect(dc,&r,HBRUSH(GetStockObject(DC_BRUSH)));
        SetBkMode(dc,TRANSPARENT);
        auto column=[&](int x,int end,const std::wstring& s,HFONT font,COLORREF color) {
            RECT box{r.left+u(x),r.top,r.left+end,r.bottom};
            auto old=SelectObject(dc,font);
            SetTextColor(dc,color);
            DrawTextW(dc,s.c_str(),-1,&box,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX);
            SelectObject(dc,old);
        };
        column(9,u(29),checked?L"☑":L"☐",bodyFont,checked?accent:muted);
        column(32,u(174),wide(display(p)),compactBold,ink);
        auto current=routeName(p);
        if(p.value("mode","direct")!="direct")current+=L"  "+std::to_wstring(p.value("port",0));
        column(182,u(296),current,compactFont,muted);
        auto pos=std::find(targets.begin(),targets.end(),index)-targets.begin();
        if(size_t(pos)<plan.size()) {
            auto& e=plan[pos];
            auto next=std::wstring(e.mode=="http"?L"HTTP":L"SOCKS5")+L"  "+std::to_wstring(e.port);
            column(300,u(434),L"→   "+next,compactBold,accent);
            auto ip=e.ipv4.empty()?e.ipv6:e.ipv4;
            column(438,r.right-u(6),ip.empty()?L"出口未知":wide(ip),smallFont,muted);
        } else column(300,r.right-u(6),checked?L"等待读取":L"保持原设置",compactFont,muted);
        if(d.itemState&ODS_FOCUS)DrawFocusRect(dc,&r);
    }
    void apply(HWND h) {
        if(!apiPort || task.valid() || plan.empty() || plan.size()!=targets.size() ||
           apiPort!=GetDlgItemInt(h,POOL_PORT,nullptr,FALSE))return;
        size_t saved=0;
        try {
            saveApiPort(apiPort);
            // Check every target before writing. A failed record may never
            // replace a newer credential or silently switch to direct mode.
#ifdef MYGH_SCREEN_FIXTURE
            auto folder=fixtureSettings/L"pool-accounts";
#else
            auto folder=vault::root();
#endif
            saveRoutes(folder,saved);
            outcome=L"已为 "+std::to_wstring(saved)+L" 个账号分配代理，后续连接生效。";
            EndDialog(h,IDOK);
        } catch(...) {
            outcome=L"已保存 "+std::to_wstring(saved)+L" 个账号。其余未修改，请检查档案变化或写入权限。";
            set(h,INFO,outcome);enabled(h,IDOK,false);apiPort=0;
        }
    }
    void saveRoutes(const std::filesystem::path& folder,size_t& saved) const {
        std::vector<vault::fs::path> failed;
        auto disk=vault::load(folder,failed);
        std::map<std::string,const Json*> existing;
        for(auto& profile:disk)existing.emplace(profile.at("id").get<std::string>(),&profile);
        for(int index:targets) {
            auto& before=accounts.at(index);
            auto entry=existing.find(before.at("id").get<std::string>());
            if(entry==existing.end() || *entry->second!=before)throw std::runtime_error("stale profile");
        }
        for(size_t i=0;i<plan.size();++i) {
            auto& before=accounts.at(targets[i]);
            auto next=before;next.update(pool::route(plan[i]));
            if(next!=before){vault::save(next,folder);before=std::move(next);}
            ++saved;
        }
    }
    static INT_PTR CALLBACK window(HWND h,UINT msg,WPARAM w,LPARAM l) {
        auto form=reinterpret_cast<ProxyAssignment*>(GetWindowLongPtrW(h,DWLP_USER));
        if(msg==WM_INITDIALOG) {
            form=reinterpret_cast<ProxyAssignment*>(l);form->loading=true;
            SetWindowLongPtrW(h,DWLP_USER,l);styleDialog(h);
            send(h,POOL_PORT,EM_SETLIMITTEXT,5);SetDlgItemInt(h,POOL_PORT,preferences.proxyApiPort,FALSE);
            CheckDlgButton(h,POOL_DISTINCT,BST_CHECKED);CheckDlgButton(h,POOL_PRESERVE,BST_CHECKED);
            send(h,ITEMS,LB_SETITEMHEIGHT,0,px(h,35));
            for(int i:form->indices)send(h,ITEMS,LB_ADDSTRING,0,LPARAM(wide(display(accounts[i])).c_str()));
            form->defaults(h,false);form->loading=false;
            form->reload(h);
            return TRUE;
        }
        if(!form)return FALSE;
        if(msg==WM_DRAWITEM && w==ITEMS){form->draw(h,*reinterpret_cast<DRAWITEMSTRUCT*>(l));return TRUE;}
        if(msg==WM_TIMER && w==17){form->poll(h);return TRUE;}
        if(msg!=WM_COMMAND || form->loading)return FALSE;
        int id=LOWORD(w);
        if(id==IDCANCEL) {
            if(form->task.valid())jobs.push_back({0,std::move(form->task)});
            EndDialog(h,IDCANCEL);return TRUE;
        }
        if(id==IDOK){form->apply(h);return TRUE;}
        if(id==POOL_RELOAD){form->reload(h);return TRUE;}
        if(id==POOL_PORT && HIWORD(w)==EN_CHANGE)form->apiPort=0;
        if(id==POOL_ALL || id==POOL_DEFAULTS)form->defaults(h,id==POOL_ALL);
        else if(id!=POOL_PRESERVE && id!=POOL_DISTINCT && !(id==ITEMS && HIWORD(w)==LBN_SELCHANGE) &&
                !(id==POOL_PORT && HIWORD(w)==EN_CHANGE))return FALSE;
        form->preview(h);form->redraw(h);return TRUE;
    }
};
