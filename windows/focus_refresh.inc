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
    static bool available(HWND h) {
        return IsWindowEnabled(h) && !IsIconic(h) && !GetCapture() && !desktop.task.valid() &&
            !desktop.older.valid() && !fetching.job && !cloning.job && !titleBar.openMenu &&
            !localView.choosing && !syncPanel.open() && !diffPanel.open() && !whitespaceHint.open() &&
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
        auto changes=mygh::local(path,{{"op","changes"},{"branchActivity",true},{"restoreCheckout",reference}});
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
            if(localLog) {
                if(row.at("sha")!=prior.at("sha"))continue;
            } else {
                if(row.at("path")!=prior.at("path"))continue;
                if(row.value("staged",false)!=prior.value("staged",false)){fallback=i;continue;}
            }
            desktop.cursor=i;return true;
        }
        desktop.cursor=fallback>=0?fallback:localLog?0:std::clamp(desktop.cursor,0,std::max(0,int(next.size())-1));
        return false;
    }
    // Do not silently widen a draft when an editor creates a new path. A
    // changed partial patch will also be revalidated by the diff reader.
    static bool reconcile(HWND h,const Json& next,bool indexChanged) {
        bool restrictNew=!desktop.draft(h).empty() || localView.mixed || changeList.active();
        std::map<std::pair<std::string,bool>,const Json*> prior;
        for(const auto& row:rows) {
            prior[{row.at("path").get<std::string>(),row.value("staged",false)}]=&row;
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
            if(old!=prior.end() && old->second->contains("worktreeTime") &&
               old->second->at("worktreeTime")==row.value("worktreeTime",uint64_t{}) &&
               old->second->at("worktreeBytes")==row.value("worktreeBytes",uint64_t{}))continue;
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
        if(desktop.viewKey==Desktop::snapshotKey(data))return;
        auto top=int(send(h,ITEMS,LB_GETTOPINDEX));
        auto selected=int(send(h,ITEMS,LB_GETCURSEL));
        const auto& next=data.at("rows");
        const auto& version=data.at("version");
        bool preserve=!localLog && !localView.merging() && !data.contains("mergeState") &&
            desktop.version.at("head")==version.at("head") && desktop.version.at("branch")==version.at("branch");
        bool cleared=preserve && reconcile(h,next,desktop.version!=version);
        bool retained=keepCursor(next);
        desktop.render(h,data,localLog,localLog && retained,preserve);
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
                pending.reset();apply(h,std::move(snapshot));
            }
        }
        if(!pending || away || !due || GetTickCount64()<due || !available(h))return;
        running=serial;due=0;
        try {
            worker=std::async(std::launch::async,read,desktop.path,desktop.checkout,
                localLog?localView.historyRequest():Json(nullptr));
        } catch(const std::exception&) {
            pending.reset();set(h,STATUS,L"无法启动自动刷新，请按 F5 重试。");
        }
    }
} focusRefresh;
