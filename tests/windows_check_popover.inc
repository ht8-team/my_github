struct CheckPopoverDriver {
    bool seen=false;
    ULONGLONG deadline=GetTickCount64()+12000;
    static Json response(const Json& query,char head,bool complete=false) {
        auto raw=Json::parse(R"({"data":{"repository":{"pullRequest":{
            "number":72,"state":"OPEN","headRefName":"main","headRepository":{"nameWithOwner":"Octo-Lab/Desktop"},
            "commits":{"nodes":[{"commit":{"statusCheckRollup":{"state":"FAILURE","contexts":{"totalCount":4,"nodes":[
                {"id":"linux","name":"Native CI / Linux","status":"COMPLETED","conclusion":"SUCCESS"},
                {"id":"win","name":"Native CI / Windows x64","status":"COMPLETED","conclusion":"FAILURE",
                 "detailsUrl":"https://github.com/octo-lab/desktop/actions/runs/52493376973/job/162396878586",
                 "checkSuite":{"app":{"slug":"github-actions"}},
                 "steps":{"totalCount":4,"nodes":[
                    {"number":1,"name":"Set up job","status":"COMPLETED","conclusion":"SUCCESS","secondsToCompletion":2},
                    {"number":2,"name":"Checkout repository","status":"COMPLETED","conclusion":"SUCCESS","secondsToCompletion":5},
                    {"number":3,"name":"Build MyGitHub","status":"COMPLETED","conclusion":"SUCCESS","secondsToCompletion":147},
                    {"number":4,"name":"Run UI tests","status":"COMPLETED","conclusion":"FAILURE","secondsToCompletion":39}]}},
                {"id":"android","name":"Native CI / Android ARM64","status":"IN_PROGRESS","conclusion":null},
                {"id":"legacy","context":"License review","state":"SUCCESS"}
            ]}}}}]}
        }}}})");
        auto& pr=raw["data"]["repository"]["pullRequest"];
        auto& commit=pr["commits"]["nodes"][0]["commit"];
        commit["oid"]=pr["headRefOid"]=std::string(40,head);
        if(complete) {
            auto& rollup=commit["statusCheckRollup"];
            rollup["state"]="SUCCESS";
            auto& nodes=rollup["contexts"]["nodes"];
            nodes[1]["conclusion"]="SUCCESS";
            nodes[1]["steps"]["nodes"][3]["conclusion"]="SUCCESS";
            nodes[2]["status"]="COMPLETED";nodes[2]["conclusion"]="SUCCESS";
        }
        auto result=mygh::checkResults(query,raw);
        result["ok"]=true;return result;
    }
    struct ConfirmDriver {
        bool cancel=false,seen=false;
        ULONGLONG deadline=GetTickCount64()+5000;
        static void CALLBACK tick(HWND popover,UINT,UINT_PTR,DWORD) {
            auto driver=reinterpret_cast<ConfirmDriver*>(GetPropW(popover,L"CIReviewDriver"));
            if(!driver || driver->seen)return;
            if(GetTickCount64()>=driver->deadline)std::exit(425);
            auto h=pickerTestPopup(popover);
            if(!h || !IsWindowVisible(h) || !GetDlgItem(h,CI_WORKFLOW))return;
            driver->seen=true;
            if(IsDlgButtonChecked(h,CI_JOB)!=BST_CHECKED || !IsWindowEnabled(GetDlgItem(h,CI_FAILED)) ||
               text(h,PULL_META).find(L"#72")==std::wstring::npos || text(h,PULL_ROUTE).find(L"162396878586")==std::wstring::npos)
                std::exit(426);
            if(driver->cancel){send(h,IDCANCEL,BM_CLICK);return;}
            send(h,CI_FAILED,BM_CLICK);
            if(!snapshot(h,L"ci-popover-rerun"))std::exit(427);
            send(h,IDOK,BM_CLICK);
        }
    };
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<CheckPopoverDriver*>(GetPropW(owner,L"CheckPopoverDriver"));
        if(!self || self->seen)return;
        auto h=pickerTestPopup(owner);
        auto check=[&](bool ok,int line){
            if(ok)return;
            std::cerr<<"CI popover failed at "<<line<<" "<<toUtf8(text(owner,STATUS))<<" "<<toUtf8(text(h,INFO))<<std::endl;
            std::exit(424);
        };
        check(GetTickCount64()<self->deadline,__LINE__);
        if(!h || h==owner || !IsWindowVisible(h) || !GetDlgItem(h,CI_LIST))return;
        self->seen=true;
        auto& state=*reinterpret_cast<CheckPopover*>(GetWindowLongPtrW(h,DWLP_USER));
        auto finish=[&](Json value) {
            check(state.task.valid(),__LINE__);
            state.simulated.set_value(std::move(value));SendMessageW(h,WM_TIMER,1,0);
        };
        check(state.url=="https://github.com/octo-lab/desktop/pull/72/checks" && state.query.at("headRef")=="main" &&
              !IsWindowEnabled(GetDlgItem(h,CI_REFRESH)),__LINE__);
        finish(response(state.query,'a'));
        check(state.rows.size()==4 && state.rows.front().id=="win" && state.next && state.pending==1 &&
              state.passed==2 && state.errors==1 && branchPulls.current()->state=="failure",__LINE__);
        auto point=MAKELPARAM(18,12);
        send(h,CI_LIST,WM_LBUTTONDOWN,MK_LBUTTON,point);
        send(h,CI_LIST,WM_LBUTTONUP,0,point);
        check(state.rows.size()==8 && state.rows[3].note==L"2 分 27 秒" && snapshot(h,L"ci-popover-steps"),__LINE__);
        send(h,CI_LIST,WM_KEYDOWN,VK_LEFT);
        check(state.rows.size()==4,__LINE__);
        send(h,CI_LIST,WM_KEYDOWN,VK_RETURN);
        send(h,CI_LIST,LB_SETCURSEL,3);
        state.next=1;SendMessageW(h,WM_TIMER,1,0);
        finish(response(state.query,'a'));
        check(send(h,CI_LIST,LB_GETCURSEL)==3 && state.expanded.contains("win"),__LINE__);
        check(state.location(h)=="https://github.com/octo-lab/desktop/actions/runs/52493376973/job/162396878586#step:3:1" &&
              IsWindowEnabled(GetDlgItem(h,CI_RERUN)) && text(h,PULL_WEB)==L"查看步骤日志",__LINE__);
        SendMessageW(h,WM_COMMAND,CI_COPY,0);
        check(OpenClipboard(h),__LINE__);
        auto memory=GetClipboardData(CF_UNICODETEXT);
        auto link=memory?static_cast<const wchar_t*>(GlobalLock(memory)):nullptr;
        check(link && wide(state.location(h))==link,__LINE__);
        GlobalUnlock(memory);EmptyClipboard();CloseClipboard();
        auto confirm=[&](bool cancel) {
            ConfirmDriver driver{cancel};
            check(SetPropW(h,L"CIReviewDriver",&driver) && SetTimer(h,134,40,ConfirmDriver::tick),__LINE__);
            send(h,CI_RERUN,BM_CLICK);
            KillTimer(h,134);RemovePropW(h,L"CIReviewDriver");
            check(driver.seen && state.writing!=cancel && state.task.valid()!=cancel,__LINE__);
        };
        confirm(true);confirm(false);
        check(state.simulatedPlan.at("scope")=="failed" && state.simulatedPlan.at("confirmedId")==recentOwner() &&
            state.simulatedPlan.at("job")=="162396878586" && state.simulatedPlan.at("sha")==std::string(40,'a') &&
            !IsWindowEnabled(GetDlgItem(h,CI_RERUN)),__LINE__);
        finish({{"ok",true},{"accepted",true}});
        check(state.next && !state.writing && !state.runnable(h) && snapshot(h,L"ci-popover-accepted"),__LINE__);
        state.next=1;SendMessageW(h,WM_TIMER,1,0);
        finish(response(state.query,'a'));
        check(!state.runnable(h) && state.followUps==4,__LINE__);
        send(h,CI_LIST,WM_KEYDOWN,VK_F5);
        finish({{"ok",false}});
        check(state.failed && !state.next && !state.runnable(h) && state.rows.size()==8 && snapshot(h,L"ci-popover-retry"),__LINE__);
        send(h,CI_REFRESH,BM_CLICK);
        finish(response(state.query,'b',true));
        check(!state.failed && !state.next && !state.runnable(h) && state.location(h)==state.url && state.passed==4 && state.expanded.empty() &&
              branchPulls.current()->sha==std::string(40,'b') && snapshot(h,L"ci-popover-success"),__LINE__);
        send(h,CI_LIST,WM_KEYDOWN,VK_F5);
        finish({{"ok",true},{"retired",true}});
        check(!branchPulls.current() && state.rows.empty() && !IsWindowEnabled(GetDlgItem(h,PULL_WEB)) &&
              snapshot(h,L"ci-popover-retired"),__LINE__);
        SendMessageW(h,WM_COMMAND,IDCANCEL,0);
    }
};
bool checkPopoverWindows(HWND h) {
    CheckPopoverDriver driver;
    if(!branchPulls.canInspect() || !SetPropW(h,L"CheckPopoverDriver",&driver) || !SetTimer(h,133,40,driver.tick))return false;
    if(!branchBadgeReady(h))return false;
    if(dark) {
        SetFocus(GetDlgItem(h,BRANCH_BADGE));
        if(!(send(h,BRANCH_BADGE,WM_GETDLGCODE,VK_RETURN)&DLGC_WANTMESSAGE))return false;
        send(h,BRANCH_BADGE,WM_KEYDOWN,VK_RETURN);
    } else {
        RECT r{};GetClientRect(GetDlgItem(h,BRANCH_BADGE),&r);
        auto point=MAKELPARAM(r.right/2,r.bottom/2);
        send(h,BRANCH_BADGE,WM_LBUTTONDOWN,MK_LBUTTON,point);
        send(h,BRANCH_BADGE,WM_LBUTTONUP,0,point);
    }
    KillTimer(h,133);RemovePropW(h,L"CheckPopoverDriver");
    if(!driver.seen || branchPulls.current() || IsWindowVisible(GetDlgItem(h,BRANCH_BADGE)) || desktop.staged!=1 || text(h,LOCAL_SUMMARY)!=L"当前分支草稿")return false;
    std::cout<<"PASS CI popover steps, automatic refresh, retry, new head and retired PR"<<std::endl;
    return true;
}
