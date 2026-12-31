// Native modal controllers. Dialog state belongs to the invoking window.
struct Directory {
    bool routes=false,pick=false,forAuthorization=false;
    int choice=-1;
    std::vector<Json> library;
    std::vector<vault::fs::path> failed;
    std::vector<int> visible;
    // Index zero means all accounts. An empty group name means ungrouped.
    std::vector<std::string> groups;
    const std::vector<Json>& items() const {return routes?library:accounts;}
};
void drawDirectory(HWND h,const Directory& directory,const DRAWITEMSTRUCT& item);
std::wstring routeName(const Json& profile) {
    auto mode=profile.value("mode","direct");
    return mode=="socks5"?L"SOCKS5":mode=="http"?L"HTTP":L"直连";
}
vault::fs::path routeFolder() {return vault::root().parent_path()/L"proxies";}

int accountRoute(HWND h) {
    for(int i=NET_DIRECT;i<=NET_SOCKS;++i)if(IsDlgButtonChecked(h,i)==BST_CHECKED)return i-NET_DIRECT;
    return -1;
}
void fillRoute(HWND h,const Json& p,bool allowDirect) {
    auto mode=p.value("mode","direct");
    if(allowDirect)CheckRadioButton(h,NET_DIRECT,NET_SOCKS,mode=="http"?NET_HTTP:mode=="socks5"?NET_SOCKS:NET_DIRECT);
    else send(h,PROXY_MODE,CB_SETCURSEL,mode=="socks5"?1:0);
    set(h,SERVER,wide(p.value("host","")));
    set(h,USER_INPUT,wide(p.value("user","")));
    set(h,PASS_INPUT,wide(p.value("password","")));
    if(p.value("port",0))SetDlgItemInt(h,PORT_INPUT,p.value("port",0),FALSE);
    else set(h,PORT_INPUT,L"");
}

INT_PTR CALLBACK routeProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    auto e=reinterpret_cast<Editor*>(GetWindowLongPtrW(h,DWLP_USER));
    if(msg==WM_INITDIALOG) {
        styleDialog(h);
        SetWindowLongPtrW(h,DWLP_USER,l);
        e=reinterpret_cast<Editor*>(l);
        set(h,ROUTE_NAME,wide(e->data.value("name","")));
        for(auto name:{L"HTTP",L"SOCKS5"})if(send(h,PROXY_MODE,CB_ADDSTRING,0,LPARAM(name))<0) {
            EndDialog(h,IDCANCEL);return TRUE;
        }
        fillRoute(h,e->data,false);
        ShowWindow(GetDlgItem(h,DELETE_ACCOUNT),e->data.contains("id")?SW_SHOW:SW_HIDE);
        return TRUE;
    }
    if(!e)return FALSE;
    auto fields=[&](bool ready){
        for(int id:{ROUTE_NAME,SERVER,PORT_INPUT,PROXY_MODE,USER_INPUT,PASS_INPUT,TEST_BUTTON,IDOK,DELETE_ACCOUNT})
            enabled(h,id,ready);
    };
    if(msg==WM_TIMER && e->task.valid() && e->task.wait_for(0s)==std::future_status::ready) {
        auto response=e->task.get();
        KillTimer(h,8);fields(true);
        if(response.value("ok",false))set(h,INFO,L"已连接 GitHub · "+std::to_wstring(response.value("ms",0)) + L" ms");
        else set(h,INFO,wide(response.value("error","测试失败")));
        return TRUE;
    }
    if(msg!=WM_COMMAND)return FALSE;
    int id=LOWORD(w);
    if(id==IDCANCEL) {
        if(e->task.valid())jobs.push_back({0,std::move(e->task)});
        EndDialog(h,IDCANCEL);return TRUE;
    }
    if(e->task.valid())return FALSE;
    try {
        if(id==DELETE_ACCOUNT) {
            if(MessageBoxW(h,L"删除此模板？已经使用它的账号会保留自己的副本。",L"代理管理",MB_YESNO|MB_DEFBUTTON2)==IDYES){
                vault::fs::remove(vault::file(e->data,routeFolder()));
                EndDialog(h,DELETE_ACCOUNT);
            }
            return TRUE;
        }
        if(id!=IDOK && id!=TEST_BUTTON)return FALSE;
        auto port=GetDlgItemInt(h,PORT_INPUT,nullptr,FALSE);
        if(!port || port>65535 || text(h,SERVER).empty()) {
            set(h,INFO,L"请检查主机和端口（1–65535）");return TRUE;
        }
        auto mode=send(h,PROXY_MODE,CB_GETCURSEL);
        if(mode!=0 && mode!=1){set(h,INFO,L"请选择连接方式");return TRUE;}
        Json route={{"name",readField(h,ROUTE_NAME)},{"host",readField(h,SERVER)},{"port",port},
            {"mode",mode==0?"http":"socks5"},
            {"user",readField(h,USER_INPUT)},{"password",readField(h,PASS_INPUT)}};
        if(id==TEST_BUTTON) {
            fields(false);set(h,INFO,L"正在通过代理连接 GitHub…");
            e->task=request(route,{{"op","proxyCheck"}});SetTimer(h,8,100,nullptr);return TRUE;
        }
        if(route.value("name","").empty()){set(h,INFO,L"请填写配置名称");return TRUE;}
        auto stamp=std::chrono::system_clock::now().time_since_epoch().count();
        route["id"]=e->data.value("id",std::to_string(stamp));
        vault::save(route,routeFolder());e->data=std::move(route);
        EndDialog(h,IDOK);
    } catch(...) {set(h,INFO,L"无法保存或移除代理配置");}
    return TRUE;
}

void enableFields(HWND,bool);
#include "proxy_assignment.inc"

bool loadGroups(HWND h,Directory& d) {
    std::map<std::string,size_t> counts;
    for(const auto& account:accounts)++counts[account.value("group","")];
    auto add=[&](const std::wstring& label,size_t count,size_t index) {
        auto name=label+L"  ("+std::to_wstring(count)+L")";
        return send(h,FILTER_GROUP,CB_ADDSTRING,0,LPARAM(name.c_str()))==LRESULT(index);
    };
    d.groups.clear();
    if(!add(L"全部分组",accounts.size(),0))return false;
    std::vector<std::pair<std::wstring,std::string>> names;
    for(const auto& [name,count]:counts)names.emplace_back(wide(name),name);
    // Sort for display only. Keep distinct keys even if the locale considers them equal.
    std::stable_sort(names.begin(),names.end(),[](const auto& a,const auto& b) {
        if(a.second.empty() || b.second.empty())return !b.second.empty();
        return CompareStringEx(LOCALE_NAME_USER_DEFAULT,SORT_DIGITSASNUMBERS|NORM_IGNORECASE,
            a.first.c_str(),-1,b.first.c_str(),-1,nullptr,nullptr,0)==CSTR_LESS_THAN;
    });
    for(const auto& [title,name]:names) {
        auto label=name.empty()?L"未分组":title;
        if(name=="全部分组" || name=="未分组" || label.starts_with(L"分组「"))label=L"分组「"+label+L"」";
        if(!add(label,counts.at(name),d.groups.size()+1))return false;
        d.groups.push_back(name);
    }
    return send(h,FILTER_GROUP,CB_SETCURSEL,0)==0;
}

void manageAccountRepositories(HWND,int);
void filterDirectory(HWND h,Directory& d) {
    auto search=text(h,QUERY);
    auto row=send(h,ITEMS,LB_GETCURSEL);
    int prior=!d.routes && size_t(row)<d.visible.size()?d.visible[row]:-1;
    int group=d.routes || d.forAuthorization?0:int(send(h,FILTER_GROUP,CB_GETCURSEL));
    send(h,ITEMS,LB_RESETCONTENT);d.visible.clear();
    for(int i=0;i<static_cast<int>(d.items().size());++i) {
        const auto& p=d.items()[i];
        if(d.forAuthorization && (p.contains("sshRepo") || p.value("login","").empty()))continue;
        if(group && (size_t(group)>d.groups.size() || p.value("group","")!=d.groups[group-1]))continue;
        std::string name;
        if(d.routes)name=p.value("name","")+"   ·   "+p.value("host","")+":"+std::to_string(p.value("port",0));
        else {
            name=display(p);
            if(i==selected)name+="  [当前]";
            for(auto attr:{"group","note"})if(!p.value(attr,"").empty())name+="   ·   "+p.value(attr,"");
        }
        auto label=wide(name)+L"   ·   "+routeName(p);
        if(!search.empty() && FindStringOrdinal(FIND_FROMSTART,label.c_str(),-1,search.c_str(),-1,TRUE)<0)continue;
        if(send(h,ITEMS,LB_ADDSTRING,0,LPARAM(label.c_str()))<0) {
            send(h,ITEMS,LB_RESETCONTENT);d.visible.clear();break;
        }
        d.visible.push_back(i);
    }
    if(!d.visible.empty()) {
        auto found=std::find(d.visible.begin(),d.visible.end(),prior);
        if(found==d.visible.end() && !d.routes)found=std::find(d.visible.begin(),d.visible.end(),selected);
        send(h,ITEMS,LB_SETCURSEL,found==d.visible.end()?0:int(found-d.visible.begin()));
    }
    InvalidateRect(GetDlgItem(h,ITEMS),nullptr,TRUE);
    enabled(h,ASSIGN_PROXY,!d.visible.empty());
    enabled(h,ACCOUNT_REPOS,!d.routes && !d.forAuthorization && !d.visible.empty());
    enabled(h,IDOK,!d.visible.empty());enabled(h,EDIT_ACCOUNT,!d.visible.empty());
    auto info=std::to_wstring(d.visible.size())+(d.routes?L" 个代理配置":L" 个账号");
    if(d.visible.empty() && (!search.empty() || group))
        info=d.routes?L"没有匹配的代理配置，请调整搜索内容。":L"没有匹配的账号，请调整分组或搜索内容。";
    if(!d.failed.empty())info+=L" · 部分配置不可用";
    set(h,INFO,info);
}

INT_PTR CALLBACK directoryProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    auto d=reinterpret_cast<Directory*>(GetWindowLongPtrW(h,DWLP_USER));
    if(msg==WM_INITDIALOG) {
        styleDialog(h);
        d=reinterpret_cast<Directory*>(l);
        SetWindowLongPtrW(h,DWLP_USER,l);
        send(h,ITEMS,LB_SETITEMHEIGHT,0,MulDiv(54,GetDpiForWindow(h),96));
        if(!d->routes) {
            set(h,NEW_ROUTE,L"添加账号");
            ShowWindow(GetDlgItem(h,ACCOUNT_REPOS),SW_SHOWNA);
            ShowWindow(GetDlgItem(h,ASSIGN_PROXY),SW_SHOWNA);
        }
        ShowWindow(GetDlgItem(h,FILTER_GROUP),d->routes?SW_HIDE:SW_SHOW);
        if(d->routes) {
            auto query=GetDlgItem(h,QUERY);
            RECT r{},list{};GetWindowRect(query,&r);GetWindowRect(GetDlgItem(h,ITEMS),&list);
            SetWindowPos(query,nullptr,0,0,list.right-r.left-px(h,8),r.bottom-r.top,SWP_NOMOVE|SWP_NOZORDER);
            SetWindowTextW(h,d->pick?L"选择代理 · 复制到当前档案":L"代理管理");
            set(h,IDOK,d->pick?L"使用":L"编辑");
            ShowWindow(GetDlgItem(h,EDIT_ACCOUNT),d->pick?SW_SHOW:SW_HIDE);
            send(h,QUERY,EM_SETCUEBANNER,TRUE,(LPARAM)L"搜索配置名称、主机或类型");
        } else {
            send(h,QUERY,EM_SETCUEBANNER,TRUE,(LPARAM)L"搜索账号、分组或备注");
            if(!loadGroups(h,*d)){EndDialog(h,IDCANCEL);return TRUE;}
        }
        filterDirectory(h,*d);return TRUE;
    }
    if(msg==WM_DRAWITEM && w==ITEMS && d) {
        drawDirectory(h,*d,*reinterpret_cast<DRAWITEMSTRUCT*>(l));return TRUE;
    }
    if(!d || msg!=WM_COMMAND)return FALSE;
    int id=LOWORD(w);
    if(id==IDCANCEL){EndDialog(h,IDCANCEL);return TRUE;}
    if((id==QUERY && HIWORD(w)==EN_CHANGE) || (id==FILTER_GROUP && (HIWORD(w)==CBN_SELCHANGE || HIWORD(w)==CBN_CLOSEUP))) {
        filterDirectory(h,*d);return TRUE;
    }
    if(id==ASSIGN_PROXY && !d->routes && !d->visible.empty()) {
        ProxyAssignment form;
        form.indices=d->visible;
        DialogBoxParamW(app,MAKEINTRESOURCEW(PROXY_POOL_DIALOG),h,ProxyAssignment::window,LPARAM(&form));
        filterDirectory(h,*d);
        if(!form.outcome.empty())set(h,INFO,form.outcome);
        return TRUE;
    }
    if(id==NEW_ROUTE && !d->routes){EndDialog(h,QUICK_LOGIN);return TRUE;}
    if(id==ACCOUNT_REPOS && !d->routes && !d->forAuthorization) {
        auto row=size_t(send(h,ITEMS,LB_GETCURSEL));
        if(row<d->visible.size())manageAccountRepositories(h,d->visible[row]);
        return TRUE;
    }
    if(id==ITEMS && HIWORD(w)==LBN_DBLCLK)id=IDOK;
    if(id!=NEW_ROUTE && id!=EDIT_ACCOUNT && id!=IDOK)return FALSE;
    auto index=send(h,ITEMS,LB_GETCURSEL);
    if(id!=NEW_ROUTE && (index<0 || static_cast<size_t>(index)>=d->visible.size()))return TRUE;
    d->choice=id==NEW_ROUTE?-1:d->visible.at(static_cast<size_t>(index));
    if(!d->routes || (d->pick && id==IDOK)){EndDialog(h,id);return TRUE;}
    Editor e;e.data=d->choice<0?Json::object():d->library.at(d->choice);
    auto result=DialogBoxParamW(app,MAKEINTRESOURCEW(ROUTE_DIALOG),h,routeProc,(LPARAM)&e);
    if(result==IDOK || result==DELETE_ACCOUNT) {
        if(result==DELETE_ACCOUNT)d->library.erase(d->library.begin()+d->choice);
        else if(d->choice<0)d->library.push_back(e.data);
        else d->library[d->choice]=e.data;
        if(result==IDOK && d->pick && id==NEW_ROUTE) {
            d->choice=static_cast<int>(d->library.size())-1;
            EndDialog(h,IDOK);return TRUE;
        }
        filterDirectory(h,*d);
    }
    return TRUE;
}

void openRoutes(HWND h,bool pick) {
    try {
        Directory d;d.routes=true;d.pick=pick;
        d.library=vault::load(routeFolder(),d.failed);
        if(DialogBoxParamW(app,MAKEINTRESOURCEW(DIRECTORY_DIALOG),h,directoryProc,(LPARAM)&d)==IDOK && pick)
            fillRoute(h,d.library.at(d.choice),true);
    } catch(...) {MessageBoxW(h,L"无法读取代理配置",L"MyGitHub",MB_ICONWARNING);}
}
