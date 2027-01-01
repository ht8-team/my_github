struct BranchStartDriver {
    bool first,done=false;
    enum Source { Standard,Local,Remote } source=Standard;
    bool picked=false;
    ULONGLONG deadline=GetTickCount64()+12000;
    static void check(bool ok,int line) {
        if(!ok){std::cerr<<"Branch start dialog failed at "<<line<<std::endl;std::exit(370);}
    }
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto driver=reinterpret_cast<BranchStartDriver*>(GetPropW(owner,L"BranchStartDriver"));
        if(!driver || driver->done)return;
        check(GetTickCount64()<driver->deadline,__LINE__);
        auto h=pickerTestPopup(owner);
        if(!h || h==owner || !IsWindowVisible(h))return;
        if(driver->source!=Standard && !driver->picked && GetDlgItem(h,PICKER_LIST)) {
            auto picker=reinterpret_cast<Picker*>(GetWindowLongPtrW(h,DWLP_USER));
            check(picker && picker->branchPanel(),__LINE__);
            set(h,QUERY,L"origin/stable");
            check(send(h,PICKER_LIST,LB_GETCOUNT)==2,__LINE__);
            auto list=GetDlgItem(h,PICKER_LIST);
            SetFocus(list);
            send(h,PICKER_LIST,LB_SETCURSEL,driver->source==Remote?1:0);
            auto target=picker->branchTarget(picker->selectedRow(h));
            auto menu=target.menu(false);
            check(target.tracking==(driver->source==Remote) && target.name=="origin/stable" &&
                  GetMenuState(menu,BRANCH_FROM,MF_BYCOMMAND)==MF_ENABLED,__LINE__);
            DestroyMenu(menu);
            driver->picked=true;
            if(driver->source==Local)SendMessageW(h,WM_COMMAND,BRANCH_FROM,0);
            else {
                BYTE saved[256]{},keys[256]{};keys[VK_CONTROL]=keys[VK_SHIFT]=0x80;
                check(GetKeyboardState(saved) && SetKeyboardState(keys),__LINE__);
                check(send(h,PICKER_LIST,WM_GETDLGCODE,'N')&DLGC_WANTMESSAGE,__LINE__);
                send(h,PICKER_LIST,WM_KEYDOWN,'N');
                check(SetKeyboardState(saved),__LINE__);
            }
            return;
        }
        if(!GetDlgItem(h,NEW_BRANCH))return;
        auto ready=[&]{return IsWindowEnabled(GetDlgItem(h,IDOK))!=FALSE;};
        check(!ready(),__LINE__);
        if(driver->first) {
            check(text(h,NEW_BRANCH)==L"main",__LINE__);
            set(h,NEW_BRANCH,L"trunk");
            check(ready() && snapshot(h,L"branch-initial"),__LINE__);
        } else {
            RECT bounds{};GetClientRect(GetDlgItem(h,PICK_START),&bounds);
            auto height=send(h,PICK_START,LB_GETITEMHEIGHT);
            check(height>0 && bounds.bottom>=height && bounds.bottom%height==0 &&
                  bounds.bottom<=5*height && send(h,PICK_START,LB_GETCOUNT)==5,__LINE__);
            auto view=reinterpret_cast<BranchStart*>(GetWindowLongPtrW(h,DWLP_USER));
            check(view && view->choices.size()==5 && GetFocus()==GetDlgItem(h,NEW_BRANCH),__LINE__);
            if(driver->source!=Standard) {
                bool remote=driver->source==Remote;
                auto selected=[&] {
                    if(size_t(view->index)>=view->choices.size())return false;
                    const auto& base=view->choices.at(view->index).base;
                    return base.at("kind")==(remote?"origin":"local") && base.at("name")==(remote?"stable":"origin/stable") &&
                        base.at("tip")==(remote?desktop.trackingTips:desktop.branchTips).at("origin/stable");
                };
                check(driver->picked && selected() && text(h,NEW_BRANCH).empty(),__LINE__);
                set(h,NEW_BRANCH,L"cancelled-start");
                set(h,QUERY,L"  ORIGIN/stable　");
                check(ready() && selected() && text(h,RANGE_COUNT)==L"2 / 5",__LINE__);
                if(remote) {
                    SetFocus(GetDlgItem(h,PICK_START));
                    check(send(h,PICK_START,WM_GETDLGCODE,VK_RETURN)&DLGC_WANTMESSAGE,__LINE__);
                    send(h,PICK_START,WM_KEYDOWN,VK_RETURN);
                    check(GetFocus()==GetDlgItem(h,NEW_BRANCH) && selected(),__LINE__);
                    check(send(h,NEW_BRANCH,WM_GETDLGCODE,VK_ESCAPE)&DLGC_WANTMESSAGE,__LINE__);
                    send(h,NEW_BRANCH,WM_KEYDOWN,VK_ESCAPE);
                    MSG repeat{GetDlgItem(h,QUERY),WM_KEYDOWN,VK_ESCAPE,1L<<30};
                    check(send(h,QUERY,WM_GETDLGCODE,VK_ESCAPE,LPARAM(&repeat))&DLGC_WANTMESSAGE,__LINE__);
                    send(h,QUERY,WM_KEYDOWN,VK_ESCAPE,repeat.lParam);
                } else send(h,PICKER_CLEAR,BM_CLICK);
                check(selected() && text(h,QUERY).empty() && text(h,NEW_BRANCH)==L"cancelled-start",__LINE__);
                auto ownerId=view->owner;
                view->owner="changed-profile";
                check(!view->matches(),__LINE__);
                view->owner=ownerId;
                driver->done=true;send(h,IDCANCEL,BM_CLICK);return;
            }
            check(view->index==0 &&
                  view->choices.at(0).base.at("name")=="main" && view->choices.at(1).base.at("name")=="work/topic",__LINE__);
            for(auto name:{L"refs/heads/no",L"@",L"main",L"work",L"work/topic/other"}) {
                set(h,NEW_BRANCH,name);check(!ready(),__LINE__);
            }
            set(h,NEW_BRANCH,L"stable");
            check(ready() && text(h,INFO).find(L"同名")!=std::wstring::npos,__LINE__);
            set(h,NEW_BRANCH,L"feature/navigation");
            check(ready() && snapshot(h,L"branch-start"),__LINE__);
            SetFocus(GetDlgItem(h,PICK_START));
            send(h,PICK_START,WM_KEYDOWN,VK_DOWN,0);
            check(view->index==1 && text(h,INFO).find(L"相同")!=std::wstring::npos,__LINE__);
            BYTE saved[256]{},keys[256]{};keys[VK_CONTROL]=0x80;
            check(GetKeyboardState(saved) && SetKeyboardState(keys),__LINE__);
            send(h,PICK_START,WM_KEYDOWN,'F');
            check(SetKeyboardState(saved) && GetFocus()==GetDlgItem(h,QUERY),__LINE__);
            set(h,QUERY,L"界面布局");
            check(send(h,PICK_START,LB_GETCOUNT)==1 && view->choices.at(view->index).title.ends_with(L"/界面布局") &&
                  snapshot(h,L"branch-start-tail"),__LINE__);
            send(h,QUERY,WM_KEYDOWN,VK_F1);
            check(view->details.visible && view->details.content.find(L"design/navigation/desktop")!=std::wstring::npos,__LINE__);
            send(h,QUERY,WM_KEYDOWN,VK_ESCAPE);
            check(!view->details.visible && text(h,QUERY)==L"界面布局",__LINE__);
            set(h,QUERY,L"no-such-source");
            check(!ready() && view->index==-1 && IsWindowVisible(GetDlgItem(h,OPT_EMPTY)) &&
                  snapshot(h,L"branch-start-empty"),__LINE__);
            SendMessageW(h,WM_COMMAND,IDOK,0);
            check(IsWindowVisible(h) && text(h,NEW_BRANCH)==L"feature/navigation",__LINE__);
            auto tip=wide(desktop.trackingTips.value("origin/stable",""));
            set(h,QUERY,tip.substr(0,12));
            check(text(h,RANGE_COUNT)==L"1 / 5" && view->index==4 && ready() &&
                  snapshot(h,L"branch-start-id"),__LINE__);
            send(h,QUERY,WM_KEYDOWN,VK_ESCAPE);
            check(text(h,QUERY).empty() && view->index==4 && text(h,NEW_BRANCH)==L"feature/navigation",__LINE__);
            set(h,QUERY,L"  ORG/stbl　");
            check(send(h,PICK_START,LB_GETCOUNT)==2 && view->index==4,__LINE__);
            send(h,QUERY,WM_KEYDOWN,VK_UP);
            check(view->choices.at(view->index).base.at("kind")=="local" && view->index!=0,__LINE__);
            send(h,QUERY,WM_KEYDOWN,VK_DOWN);
            check(view->index==4 && view->choices.at(4).base.at("kind")=="origin" &&
                ready() && snapshot(h,L"branch-start-filter"),__LINE__);
            send(h,QUERY,WM_KEYDOWN,VK_RETURN);
            check(GetFocus()==GetDlgItem(h,NEW_BRANCH) && IsWindowVisible(h) && view->index==4,__LINE__);
            send(h,NEW_BRANCH,WM_KEYDOWN,VK_RETURN,1L<<30);
            send(h,NEW_BRANCH,WM_KEYUP,VK_RETURN);
            check(IsWindowVisible(h) && snapshot(h,L"branch-origin"),__LINE__);
        }
        driver->done=true;send(h,IDOK,BM_CLICK);
    }
};
bool branchStartWindows(HWND h,bool night,const auto& settle) {
    auto fail=[](int line){std::cerr<<"Branch start flow failed at "<<line<<std::endl;return false;};
    for(bool first:{true,false}) {
        desktop.open(h,std::string(first?"initial-":"base-")+(night?"dark":"light"));
        if(!settle() || first!=initialBranch() || !canNewBranch())return fail(__LINE__);
        if(first)set(h,LOCAL_SUMMARY,L"首次提交草稿");
        auto before=desktop.version;
        if(!first)for(auto source:{BranchStartDriver::Local,BranchStartDriver::Remote}) {
            auto draft=desktop.draft(h);
            BranchStartDriver probe{false};probe.source=source;
            if(!SetPropW(h,L"BranchStartDriver",&probe) || !SetTimer(h,111,40,BranchStartDriver::tick))return fail(__LINE__);
            SendMessageW(h,WM_COMMAND,BRANCH_PICK,0);
            KillTimer(h,111);RemovePropW(h,L"BranchStartDriver");
            if(!probe.done || desktop.task.valid() || desktop.version!=before || desktop.draft(h)!=draft)return fail(__LINE__);
        }
        BranchStartDriver driver{first};
        if(!SetPropW(h,L"BranchStartDriver",&driver) || !SetTimer(h,111,40,BranchStartDriver::tick))return fail(__LINE__);
        menuCommand(h,NEW_BRANCH);
        KillTimer(h,111);RemovePropW(h,L"BranchStartDriver");
        if(!driver.done || !settle())return fail(__LINE__);
        if(first) {
            if(desktop.version.at("branch")!="trunk" || !initialBranch() || desktop.version.at("index")!=before.at("index") ||
               text(h,LOCAL_SUMMARY)!=L"首次提交草稿")return fail(__LINE__);
            set(h,LOCAL_SUMMARY,L"");
        } else if(desktop.version.at("branch")!="feature/navigation" || desktop.version.at("head")!=desktop.trackingTips.at("origin/stable") ||
                  desktop.branchTips.at("work/topic")!=before.at("head") || !rows.empty())return fail(__LINE__);
    }
    std::cout<<"PASS branch start: picker source, search, long paths, short IDs and same-name refs"<<std::endl;
    return true;
}
