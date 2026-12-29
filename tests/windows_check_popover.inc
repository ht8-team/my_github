struct CheckPopoverDriver {
    bool seen=false;
    ULONGLONG deadline=GetTickCount64()+12000;
    static Json response(const Json& query,char head,bool complete=false) {
        auto raw=Json::parse(R"({"data":{"repository":{"pullRequest":{
            "number":72,"state":"OPEN","headRefName":"main","headRepository":{"nameWithOwner":"Octo-Lab/Desktop"},
            "commits":{"nodes":[{"commit":{"statusCheckRollup":{"state":"FAILURE","contexts":{"totalCount":4,"nodes":[
                {"id":"linux","name":"Native CI / Linux","status":"COMPLETED","conclusion":"SUCCESS"},
                {"id":"win","name":"Native CI / Windows x64","status":"COMPLETED","conclusion":"FAILURE",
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
        send(h,CI_LIST,WM_KEYDOWN,VK_F5);
        finish({{"ok",false}});
        check(state.failed && !state.next && state.rows.size()==8 && snapshot(h,L"ci-popover-retry"),__LINE__);
        send(h,CI_REFRESH,BM_CLICK);
        finish(response(state.query,'b',true));
        check(!state.failed && !state.next && state.passed==4 && state.expanded.empty() &&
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
    RECT r=branchPulls.hit;
    auto point=MAKELPARAM((r.left+r.right)/2,(r.top+r.bottom)/2);
    send(h,BRANCH_PICK,WM_LBUTTONDOWN,MK_LBUTTON,point);
    send(h,BRANCH_PICK,WM_LBUTTONUP,0,point);
    MSG cmd{};
    if(PeekMessageW(&cmd,h,WM_COMMAND,WM_COMMAND,PM_REMOVE) && LOWORD(cmd.wParam)==BRANCH_CHECKS)DispatchMessageW(&cmd);
    KillTimer(h,133);RemovePropW(h,L"CheckPopoverDriver");
    if(!driver.seen || branchPulls.current() || desktop.staged!=1 || text(h,LOCAL_SUMMARY)!=L"当前分支草稿")return false;
    std::cout<<"PASS CI popover steps, automatic refresh, retry, new head and retired PR"<<std::endl;
    return true;
}
