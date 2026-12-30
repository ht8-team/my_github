// One read per return to the application. The worker owns a checkout reference
// and a read-only query. It never sees credentials, HWNDs or mutable UI state.
struct FocusRefresh {
    struct View {
        unsigned page,revision;
        std::string owner,path;
        bool log;
        bool current() const {
            return localMode && !localView.stash && generation==page && desktop.revision==revision &&
                localLog==log && recentOwner()==owner && desktop.path==path && desktop.checkout.is_object() &&
                desktop.checkout.value("path","")==path && preferences.refreshOnFocus;
        }
    };
    struct Snapshot {
        Json result;
        size_t changes=0;
    };
    std::optional<View> pending;
    std::future<Snapshot> worker;
    bool away=false;
    ULONGLONG due=0;
    unsigned serial=0,running=0;
    size_t runningDepth=0;
    std::string runningCommit;
    static bool available(HWND h) {
        return IsWindowEnabled(h) && !IsIconic(h) && !GetCapture() && !desktop.task.valid() &&
            !desktop.older.valid() && !fetching.job && !cloning.job && !titleBar.openMenu &&
            !localView.choosing && !syncPanel.open() && !filterPanel.open() && !diffPanel.open() && !whitespaceHint.open() &&
            !completion.field && !completion.composing && historyDrag.mode==HistoryDrag::Idle &&
            !localView.commits.multiple() && !changeList.multiple() && localView.amendSha.empty();
    }
    void activate(bool active) {
        if(!active) {
            ++serial;pending.reset();away=true;due=0;
            if(localMode && !localView.stash && preferences.refreshOnFocus && desktop.checkout.is_object())
                pending=View{generation,desktop.revision,recentOwner(),desktop.path,localLog};
        } else if(std::exchange(away,false) && pending)due=GetTickCount64()+250;
    }
    static Snapshot read(const std::string& path,const Json& reference,Json history) {
        auto changes=mygh::local(path,{{"op","changes"},{"branchActivity",true},{"fileTimes",history.is_null()},{"restoreCheckout",reference}});
        if(!changes.value("ok",false) || history.is_null())return {std::move(changes)};
        history["restoreCheckout"]=reference;history["branchActivity"]=true;
        if(history.value("incoming",false))history["mergeStatus"]=true;
        auto log=mygh::local(path,history);
        if(!log.value("ok",false) || log.at("version")!=changes.at("version"))return {};
        return {std::move(log),changes.at("rows").size()};
    }
    static bool keepCursor(const Json& next) {
        if(size_t(desktop.cursor)>=rows.size())return false;
        const auto& prior=rows.at(desktop.cursor);
        int fallback=-1;
        for(int i=0;i<int(next.size());++i) {
            const auto& row=next.at(i);
            if(row.at("path")!=prior.at("path"))continue;
            if(row.value("staged",false)!=prior.value("staged",false)){fallback=i;continue;}
            desktop.cursor=i;return true;
        }
        desktop.cursor=fallback>=0?fallback:std::clamp(desktop.cursor,0,std::max(0,int(next.size())-1));
        return false;
    }
    // Do not silently widen a draft when an editor creates a new path. A
    // changed partial patch will also be revalidated by the diff reader.
    static bool reconcile(HWND h,const Json& next,const Json& stamps,bool indexChanged) {
        bool restrictNew=!desktop.draft(h).empty() || localView.mixed || changeList.active();
        std::set<std::pair<std::string,bool>> prior;
        for(const auto& row:rows) {
            prior.emplace(row.at("path").get<std::string>(),row.value("staged",false));
            if(localView.selectable(row) && !localView.chosen(row))restrictNew=true;
        }
        bool cleared=false;
        if(indexChanged) {
            cleared=!localView.parts.empty() || !localView.toStage.empty();
            for(const auto& [name,part]:localView.parts)localView.choices[name]=false;
            localView.parts.clear();localView.toStage.clear();
        }
        for(const auto& row:next) {
            auto path=row.at("path").get<std::string>();
            auto old=prior.find({path,row.value("staged",false)});
            if(old==prior.end() && restrictNew && localView.selectable(row))localView.choices[path]=false;
            if(row.value("staged",false))continue;
            if(old!=prior.end() && stamps.contains(path) && desktop.fileTimes.contains(path) &&
               desktop.fileTimes.at(path)==stamps.at(path))continue;
            if(localView.toStage.erase(path))cleared=true;
            auto part=localView.parts.find(path);
            if(part!=localView.parts.end() && !part->second.staged) {
                localView.parts.erase(part);localView.choices[path]=false;cleared=true;
            }
        }
        return cleared;
    }
    static void apply(HWND h,Snapshot snapshot) {
        auto& data=snapshot.result;
        if(!data.is_object() || !data.value("ok",false) || !data.contains("version") ||
           data.value("checkoutReference",Json(nullptr))!=desktop.checkout) {
            set(h,STATUS,L"无法自动刷新，已保留当前视图。请按 F5 重新核对仓库。");return;
        }
        if(localLog && desktop.changeCount!=snapshot.changes) {
            desktop.changeCount=snapshot.changes;
            set(h,LOCAL_CHANGES,L"变更  "+displayCount(snapshot.changes));
        }
        bool same=desktop.viewKey==Desktop::snapshotKey(data);
        if(localLog) {
            if(same && data.at("rows")==rows && data.at("page")==desktop.nextPage)return;
            if(rows.size()>mygh::historyRestoreLimit) {
                set(h,STATUS,L"已加载超过 2,000 条提交，已保留当前列表。按 F5 刷新历史记录。");return;
            }
            desktop.render(h,data,true,desktop.historyPosition(h));return;
        }
        if(same)return;
        auto top=int(send(h,ITEMS,LB_GETTOPINDEX));
        auto selected=int(send(h,ITEMS,LB_GETCURSEL));
        const auto& next=data.at("rows");
        const auto& version=data.at("version");
        bool preserve=!localView.merging() && !data.contains("mergeState") &&
            desktop.version.at("head")==version.at("head") && desktop.version.at("branch")==version.at("branch");
        bool cleared=preserve && reconcile(h,next,data.at("fileTimes"),desktop.version!=version);
        bool retained=keepCursor(next);
        desktop.render(h,data,false,{},preserve);
        int row=int(send(h,ITEMS,LB_GETCURSEL));
        if(retained && top>=0 && selected>=top && row>=0)
            send(h,ITEMS,LB_SETTOPINDEX,std::max(0,row-(selected-top)));
        if(cleared)set(h,STATUS,L"文件已在外部修改，已取消过期的行选择。请重新核对。");
    }
    void poll(HWND h) {
        if(pending && !pending->current())pending.reset();
        if(worker.valid()) {
            if(worker.wait_for(0s)!=std::future_status::ready)return;
            if(pending && running==serial && !available(h))return;
            Snapshot snapshot;
            try {snapshot=worker.get();}catch(const std::exception&) {}
            if(pending && running==serial) {
                // Paging and single selection can change during a background
                // walk. Never replace newly loaded pages with a shorter read.
                auto position=desktop.historyPosition(h);
                if(localLog && (rows.size()!=runningDepth || (position && position->sha!=runningCommit)))
                    due=GetTickCount64()+1;
                else {pending.reset();apply(h,std::move(snapshot));}
            }
        }
        if(!pending || away || !due || GetTickCount64()<due || !available(h))return;
        running=serial;due=0;
        try {
            auto request=localLog?localView.historyRequest():Json(nullptr);
            runningDepth=rows.size();runningCommit.clear();
            if(auto position=desktop.historyPosition(h)) {
                runningCommit=position->sha;
                if(runningDepth<=mygh::historyRestoreLimit)position->extend(request);
            }
            worker=std::async(std::launch::async,read,desktop.path,desktop.checkout,std::move(request));
        } catch(const std::exception&) {
            pending.reset();set(h,STATUS,L"无法启动自动刷新，请按 F5 重试。");
        }
    }
} focusRefresh;
