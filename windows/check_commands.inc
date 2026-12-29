    // Keep activation and the poll timer from dismissing or changing the
    // selection while a context menu or confirmation owns the input loop.
    bool confirming=false,writing=false;
    std::wstring notice;
    std::string destination,submittedJob,submittedRun;
    int followUps=0;
    const Json* chosen(HWND h) const {
        auto pos=size_t(send(h,CI_LIST,LB_GETCURSEL));
        if(pos>=rows.size() || !data.contains("items"))return nullptr;
        for(const auto& item:data.at("items"))if(item.at("id")==rows[pos].id)return &item;
        return nullptr;
    }
    std::string location(HWND h) const {
        auto item=chosen(h);
        if(!item || !item->contains("job"))return url;
        auto link="https://github.com/"+base+"/actions/runs/"+item->value("run","")+"/job/"+item->value("job","");
        auto step=rows.at(size_t(send(h,CI_LIST,LB_GETCURSEL))).step;
        if(step>0)link+="#step:"+std::to_string(step)+":1";
        return link;
    }
    bool runnable(HWND h) const {
        auto item=chosen(h);
        return item && item->value("completed",false) && !task.valid() && !failed && !retired &&
            !confirming && submittedJob.empty() && notice.empty();
    }
    void buttons(HWND h) const {
        auto item=chosen(h);
        bool job=item && item->contains("job");
        set(h,PULL_WEB,job?(rows.at(size_t(send(h,CI_LIST,LB_GETCURSEL))).step>0?L"查看步骤日志":L"查看任务日志"):L"在 GitHub 查看");
        enabled(h,CI_RERUN,runnable(h));
    }
    void rerun(HWND h) {
        if(!runnable(h) || !bound())return;
        auto& item=*chosen(h);
        auto& account=accounts.at(selected);
        bool failures=false;
        for(auto& other:data.at("items"))
            if(other.value("run","")==item.value("run","") && other.at("state")=="failure")failures=true;
        CheckConfirmation review{query,L"@"+wide(account.value("login",""))+L"  ·  "+routeName(account),failures};
        review.plan.update({{"op","rerunCheck"},{"check",item.at("id")},{"name",item.at("name")},
            {"job",item.at("job")},{"run",item.at("run")},{"sha",data.at("sha")},{"confirmedId",target.owner}});
        confirming=true;
        auto answer=DialogBoxParamW(app,MAKEINTRESOURCEW(CI_CONFIRM),h,confirmCheckProc,(LPARAM)&review);
        confirming=false;
        if(answer!=IDOK || !bound() || !runnable(h) || chosen(h)!=&item)return;
        next=0;writing=true;submittedJob=item.value("job","");submittedRun=item.value("run","");
#ifdef MYGH_SCREEN_FIXTURE
        simulatedPlan=review.plan;
        simulated=std::promise<Json>{};task=simulated.get_future();
#else
        task=::request(accounts.at(selected),std::move(review.plan));
#endif
        status(h);
    }
    void submitted(HWND h,const Json& reply) {
        writing=false;
        if(reply.value("ok",false) && reply.value("accepted",false)) {
            notice=L"GitHub 已接受重跑请求，正在等待新结果…";
            followUps=5;next=GetTickCount64()+3000;
        } else {
            submittedJob.clear();
            notice=wide(reply.value("error","无法确认重跑结果"))+L"  ·  F5 刷新后核对";
        }
        status(h);
    }
    void follow(bool changed) {
        if(submittedJob.empty()) {notice.clear();return;}
        bool old=false,started=false;
        if(data.contains("items"))for(auto& item:data.at("items")) {
            if(item.value("job","")==submittedJob)old=true;
            if(item.value("run","")==submittedRun && item.at("state")=="pending")started=true;
        }
        if(changed || retired || !old || started || !followUps) {
            notice.clear();submittedJob.clear();followUps=0;
        } else {
            if(--followUps)next=GetTickCount64()+5000;
            else notice=L"重跑已受理，结果尚未更新。按 F5 核对最新状态";
        }
    }
    void menu(HWND h,LPARAM l) {
        auto list=GetDlgItem(h,CI_LIST);
        POINT point{short(LOWORD(l)),short(HIWORD(l))};
        RECT box{};
        if(l==-1) {
            auto pos=send(h,CI_LIST,LB_GETCURSEL);
            if(send(h,CI_LIST,LB_GETITEMRECT,pos,(LPARAM)&box)==LB_ERR)return;
            point={px(h,35),box.bottom};ClientToScreen(list,&point);
        } else {
            auto local=point;ScreenToClient(list,&local);
            auto hit=send(h,CI_LIST,LB_ITEMFROMPOINT,0,MAKELPARAM(local.x,local.y));
            if(HIWORD(hit) || send(h,CI_LIST,LB_GETITEMRECT,LOWORD(hit),(LPARAM)&box)==LB_ERR || !PtInRect(&box,local))return;
            send(h,CI_LIST,LB_SETCURSEL,LOWORD(hit));buttons(h);
        }
        if(!chosen(h))return;
        auto popup=CreatePopupMenu();
        AppendMenuW(popup,MF_STRING,CI_OPEN,(text(h,PULL_WEB)+L"\tCtrl+Enter").c_str());
        AppendMenuW(popup,MF_STRING,CI_COPY,L"复制链接\tCtrl+C");
        AppendMenuW(popup,MF_STRING,CI_PR,L"查看拉取请求的全部检查");
        AppendMenuW(popup,MF_SEPARATOR,0,nullptr);
        AppendMenuW(popup,MF_STRING|(runnable(h)?MF_ENABLED:MF_GRAYED),CI_RERUN,L"重新运行…");
        confirming=true;
        int id=TrackPopupMenu(popup,TPM_RETURNCMD|TPM_NONOTIFY,point.x,point.y,0,h,nullptr);
        confirming=false;DestroyMenu(popup);
        if(id && bound())SendMessageW(h,WM_COMMAND,id,0);
    }
