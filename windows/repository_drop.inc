// A drop belongs to the profile that received it. Resolve only the supplied
// directories, then compare a fresh inspection before editing its library.
struct RepositoryDrop {
    struct Entry {
        std::string path;
        std::wstring status;
        bool open=false,add=false;
    };
    std::vector<std::string> paths;
    std::string owner=recentOwner();
    std::vector<Entry> entries;
    std::future<Json> task;
    Json preview;
    size_t target=0;
    std::shared_ptr<std::atomic_bool> stopped=std::make_shared<std::atomic_bool>(false);

    void scan(HWND h) {
        enabled(h,IDOK,false);
        set(h,INFO,preview.is_null()?L"正在检查拖入的目录…":L"正在重新核对工作区…");
        try {
            task=std::async(std::launch::async,[input=paths,cancel=stopped] {
                Json results=Json::array();
                for(const auto& path:input) {
                    if(cancel->load())break;
                    results.push_back(mygh::local(path,{{"op","droppedFolder"}}));
                }
                return results;
            });
        } catch(...) {set(h,INFO,L"无法开始检查，请关闭后重试。");}
    }
    void displayResults(HWND h,Json results,bool changed) {
        preview=std::move(results);
        send(h,ITEMS,LB_RESETCONTENT);
        entries.clear();target=paths.size();
        size_t added=0,listed=0;
        std::set<Json> seen;
        for(size_t i=0;i<paths.size();++i) {
            auto& row=preview.at(i);
            auto kind=row.value("kind","");
            Entry entry{paths[i],L"无法读取"};
            if(kind=="worktree") {
                entry.path=LocalFolder::normalize(wide(row.at("root").get<std::string>()));
                auto& identity=row.at("checkout");
                if(entry.path.empty() || !identity.is_object())entry.status=L"无法核对工作区";
                else if(!seen.insert(identity.at("directory")).second)entry.status=L"重复仓库";
                else {
                    entry.open=true;target=std::min(target,i);
                    entry.add=!repoLibrary.contains(entry.path);
                    if(entry.add){++added;entry.status=L"将添加";}
                    else {++listed;entry.status=L"已在列表";}
                }
            } else if(kind=="plain")entry.status=L"普通文件夹";
            else if(kind=="bare")entry.status=L"裸仓库";
            else if(kind=="unsafe")entry.status=L"所有权待核对";
            else if(kind=="unavailable")entry.status=L"非目录或已移除";
            else if(kind=="invalid")entry.status=L"无效工作区";
            entries.push_back(std::move(entry));
            auto& item=entries.back();
            auto label=item.status+L"    "+repositoryTitle(item.path)+L"    "+wide(paths[i]);
            send(h,ITEMS,LB_ADDSTRING,0,LPARAM(label.c_str()));
        }
        auto count=added+listed;
        set(h,LIB_TITLE,L"新增 "+std::to_wstring(added)+L"    ·    已有 "+std::to_wstring(listed)+
            L"    ·    跳过 "+std::to_wstring(paths.size()-count));
        set(h,IDOK,added?L"添加并打开":L"打开仓库");
        enabled(h,IDOK,count!=0);
        set(h,INFO,!count?L"没有可打开的本地工作区。普通文件夹可单独拖入并选择初始化。":
            changed?L"目录或仓库来源已变化，请重新核对列表。":
            L"选中有效仓库可更改打开项    ·    将打开 "+repositoryTitle(entries[target].path));
        send(h,ITEMS,LB_SETCURSEL,count?target:0);
        InvalidateRect(GetDlgItem(h,ITEMS),nullptr,TRUE);
    }
    void choose(HWND h) {
        auto row=size_t(send(h,ITEMS,LB_GETCURSEL));
        if(task.valid() || row>=entries.size() || target>=entries.size() || !IsWindowEnabled(GetDlgItem(h,IDOK)))return;
        if(entries[row].open)target=row;
        set(h,INFO,(entries[row].open?L"确认后打开    ·    ":L"此项将跳过，仍将打开    ·    ")+repositoryTitle(entries[target].path));
    }
    void poll(HWND h) {
        if(!task.valid() || task.wait_for(0s)!=std::future_status::ready)return;
        auto results=task.get();
        if(recentOwner()!=owner || desktop.task.valid() || cloning.job) {
            set(h,INFO,L"账号或工作区已变化，请关闭后重新拖入。");return;
        }
        if(results==preview){EndDialog(h,IDOK);return;}
        displayResults(h,std::move(results),!preview.is_null());
    }
    void draw(HWND h,const DRAWITEMSTRUCT& d) const {
        if(d.itemID>=entries.size())return;
        const auto& item=entries[d.itemID];
        auto r=d.rcItem;
        auto dc=d.hDC;
        auto u=[&](int n){return px(h,n);};
        fill(dc,r,(d.itemState&ODS_SELECTED)?highlight:surface);
        int middle=(r.top+r.bottom)/2,end=r.right-u(132);
        auto label=[&](RECT box,const std::wstring& value,HFONT font,COLORREF color,UINT format) {
            auto old=SelectObject(dc,font);
            SetBkMode(dc,TRANSPARENT);SetTextColor(dc,color);
            DrawTextW(dc,value.c_str(),-1,&box,DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX|format);
            SelectObject(dc,old);
        };
        label({r.left+u(12),r.top+u(3),end,middle+u(2)},repositoryTitle(item.path),compactBold,ink,DT_END_ELLIPSIS);
        label({r.left+u(12),middle,end,r.bottom-u(3)},wide(paths[d.itemID]),smallFont,muted,DT_PATH_ELLIPSIS);
        label({end+u(4),r.top,r.right-u(12),r.bottom},item.status,compactFont,item.open?accent:muted,DT_RIGHT|DT_END_ELLIPSIS);
        if(d.itemState&ODS_FOCUS)DrawFocusRect(dc,&r);
    }
    static INT_PTR CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l) {
        auto form=reinterpret_cast<RepositoryDrop*>(GetWindowLongPtrW(h,DWLP_USER));
        if(msg==WM_INITDIALOG) {
            form=reinterpret_cast<RepositoryDrop*>(l);SetWindowLongPtrW(h,DWLP_USER,l);
            styleDialog(h);
            send(h,LIB_TITLE,WM_SETFONT,WPARAM(heading),TRUE);
            send(h,INFO,WM_SETFONT,WPARAM(smallFont),TRUE);
            set(h,HEADING,L"目标档案    "+profileTitle(selected));
            send(h,ITEMS,LB_SETITEMHEIGHT,0,px(h,48));
            if(!SetTimer(h,14,40,nullptr)){EndDialog(h,IDCANCEL);return TRUE;}
            form->scan(h);return TRUE;
        }
        if(!form)return FALSE;
        if(msg==WM_DRAWITEM) {
            if(w!=ITEMS)return repositoryDivider(w,l);
            form->draw(h,*reinterpret_cast<DRAWITEMSTRUCT*>(l));return TRUE;
        }
        if(msg==WM_TIMER && w==14){form->poll(h);return TRUE;}
        if(msg==WM_DESTROY) {
            KillTimer(h,14);form->stopped->store(true);CloneForm::discard(form->task);return TRUE;
        }
        if(msg==WM_COMMAND && LOWORD(w)==ITEMS && HIWORD(w)==LBN_SELCHANGE){form->choose(h);return TRUE;}
        if(msg==WM_COMMAND && LOWORD(w)==IDCANCEL){EndDialog(h,IDCANCEL);return TRUE;}
        if(msg==WM_COMMAND && LOWORD(w)==IDOK) {
            if(!form->task.valid() && IsWindowEnabled(GetDlgItem(h,IDOK)))form->scan(h);
            return TRUE;
        }
        return FALSE;
    }
    void apply(HWND h) const {
        if(target>=entries.size() || owner!=recentOwner() || desktop.task.valid() || cloning.job)return;
        if(!editLibrary(h,[&](repositories::Library& list){
            for(size_t i=0;i<entries.size();++i) {
                const auto& item=entries[i];
                if(!item.open)continue;
                if(!item.add) {
                    if(!list.contains(item.path))throw std::runtime_error("仓库列表已变化");
                    continue;
                }
                list.addUnopened(item.path,preview.at(i).at("origin"));
            }
        }))return;
        auto reference=preview.at(target).at("checkout");
        reference["path"]=entries[target].path;
        desktop.relocating.clear();desktop.pendingPath=entries[target].path;
        desktop.start(h,{{"op","changes"},{"restoreCheckout",reference}});
    }
};
void dropRepositories(HWND h,HDROP drop) {
    RepositoryDrop form;
    {
        struct Release {HDROP value;~Release(){DragFinish(value);}} release{drop};
        if(!IsWindowEnabled(h))return;
        if(desktop.task.valid()){set(h,STATUS,L"仓库仍在读取，请稍后再试");return;}
        auto count=DragQueryFileW(drop,0xffffffff,nullptr,0);
        for(UINT i=0;i<count;++i) {
            auto length=DragQueryFileW(drop,i,nullptr,0);
            std::wstring name(size_t(length)+1,0);
            if(!length || DragQueryFileW(drop,i,name.data(),UINT(name.size()))!=length)continue;
            name.resize(length);
            auto path=LocalFolder::normalize(name);
            if(!path.empty())form.paths.push_back(std::move(path));
        }
    }
    if(form.paths.empty()){set(h,STATUS,L"请拖入本地仓库文件夹");return;}
    if(form.paths.size()==1){desktop.promptFolder(h,form.paths.front(),{},true);return;}
    if(DialogBoxParamW(app,MAKEINTRESOURCEW(DROP_REPOS_DIALOG),h,RepositoryDrop::proc,LPARAM(&form))==IDOK)
        form.apply(h);
}
