// The workflow pauses the real Git sequencer on step two and completes it
// with Git only after checking both the index and the untouched state files.
struct ExternalRebaseDriver {
    enum Action { Inspect,Review,Cancel,Resolve,Ready } action;
    bool seen=false;
    ULONGLONG deadline=GetTickCount64()+15000;
    static void CALLBACK tick(HWND h,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<ExternalRebaseDriver*>(GetPropW(h,L"ExternalRebaseDriver"));
        if(!self || self->seen)return;
        if(GetTickCount64()>self->deadline)std::exit(392);
        auto dlg=GetWindow(h,GW_ENABLEDPOPUP);
        if(!dlg || dlg==h || !IsWindowVisible(dlg))return;
        auto require=[&](bool valid,int line) {
            if(!valid) {
                std::cerr<<"External rebase UI failed at "<<line<<" "<<toUtf8(text(dlg,INFO))<<std::endl;
                std::exit(393);
            }
        };
        self->seen=true;
        if(self->action==Inspect || self->action==Review || self->action==Ready) {
            require(text(dlg,HEADING)==L"变基  2 / 3    ·    feature/layout" &&
                text(dlg,ROUTE_TITLE).find(L"调整布局宽度")!=std::wstring::npos &&
                !IsWindowVisible(GetDlgItem(dlg,MERGE_ABORT)) && IsWindowVisible(GetDlgItem(dlg,TOOL_SHELL)) &&
                send(dlg,MERGE_FILES,LB_GETCOUNT)==3,__LINE__);
            if(self->action!=Ready) {
                require(text(dlg,IDOK)==L"解决冲突…" && text(dlg,MERGE_NOTE).ends_with(L"2 个冲突    ·    1 项已暂存"),__LINE__);
                if(self->action==Inspect) {
                    require(snapshot(dlg,L"external-rebase-overview"),__LINE__);
                    inspectQueue(dlg,true);
                }
                send(dlg,IDCANCEL,BM_CLICK);return;
            }
            require(text(dlg,IDOK)==L"复制命令" && snapshot(dlg,L"external-rebase-ready"),__LINE__);
            send(dlg,IDOK,BM_CLICK);
            require(text(dlg,INFO).starts_with(L"已复制") && OpenClipboard(dlg),__LINE__);
            auto data=GetClipboardData(CF_UNICODETEXT);
            auto ptr=data?static_cast<const wchar_t*>(GlobalLock(data)):nullptr;
            bool matches=ptr && std::wstring_view(ptr)==L"git rebase --continue";
            if(ptr)GlobalUnlock(data);
            EmptyClipboard();CloseClipboard();
            require(matches,__LINE__);
            send(dlg,TOOL_SHELL,BM_CLICK);return;
        }
        std::wstring file;
        require(text(dlg,IDOK)==L"保存并暂存" && text(dlg,CHOOSE_OURS)==L"使用新基底版本" &&
            text(dlg,CHOOSE_THEIRS)==L"使用重放版本" && !IsWindowVisible(GetDlgItem(dlg,REBASE_PAUSE)) &&
            !IsWindowVisible(GetDlgItem(dlg,CONFLICT_TOGGLE)) && conflictText(dlg,file) &&
            file.starts_with(L"// local edit") && file.find(L"<<<<<<<")!=file.npos &&
            snapshot(dlg,L"external-rebase-editor"),__LINE__);
        send(dlg,IDOK,BM_CLICK);
        require(text(dlg,INFO).starts_with(L"还有冲突标记"),__LINE__);
        send(dlg,CONFLICT_EDITOR,EM_SETSEL,0,-1);
        send(dlg,CONFLICT_EDITOR,EM_REPLACESEL,TRUE,(LPARAM)L"// local edit\rwidth = 360\r");
        if(self->action==Cancel) {
            inspectQueue(dlg,true);
            require(conflictText(dlg,file) && file==L"// local edit\rwidth = 360\r",__LINE__);
        }
        send(dlg,self->action==Cancel?IDCANCEL:IDOK,BM_CLICK);
    }
};
bool externalRebaseWindows(HWND h,bool night,const auto& settle) {
    using Driver=ExternalRebaseDriver;
    std::string folder=night?"external-rebase-dark":"external-rebase-light";
    auto fail=[&](int line) {
        std::cerr<<"External rebase failed at "<<line<<" "<<toUtf8(text(h,STATUS))<<" "<<localView.mergeState.dump()<<std::endl;
        return false;
    };
    auto run=[&](Driver::Action action,int id) {
        if(id==CONFLICT_REVIEW) {
            SetFocus(GetDlgItem(h,id));
            if(GetFocus()!=GetDlgItem(h,id) || !(send(h,id,WM_GETDLGCODE,VK_RETURN)&DLGC_WANTMESSAGE))return false;
        }
        Driver driver{action};
        if(!SetPropW(h,L"ExternalRebaseDriver",&driver) || !SetTimer(h,117,40,Driver::tick))return false;
        if(id==CONFLICT_REVIEW)send(h,id,WM_KEYDOWN,VK_RETURN);
        else SendMessageW(h,WM_COMMAND,id,0);
        bool ok=settle();
        KillTimer(h,117);RemovePropW(h,L"ExternalRebaseDriver");
        return ok && driver.seen;
    };
    desktop.open(h,folder);
    if(!settle() || !localView.externalRebase() || !localView.canContinue() || !localView.detached ||
       localView.remaining()!=2 || desktop.staged!=1 || rows.size()!=4 || rows.at(0).at("path")!="layout.txt" ||
       rows.at(1).at("detail")!="重放提交已删除" || !IsWindowEnabled(GetDlgItem(h,LOCAL_STAGE)) ||
       text(h,BRANCH_PICK)!=L"feature/layout" || !checkConflictBanner(h,L"feature/layout",2) || !snapshot(h,L"external-rebase") ||
       !run(Driver::Inspect,BRANCH_PICK))return fail(__LINE__);
    auto menu=menuEntries(h,MENU_BRANCH);
    if(menu.empty() || menu.front().command!=MERGE_OVERVIEW ||
       std::any_of(menu.begin(),menu.end(),[](auto& e){return e.command==MERGE_ABORT;}))return fail(__LINE__);
    auto state=localView.mergeState,original=desktop.version;
    if(!run(Driver::Review,CONFLICT_REVIEW) || desktop.version!=original || localView.mergeState!=state ||
       !checkConflictBanner(h,L"feature/layout",2))return fail(__LINE__);
    SetFocus(GetDlgItem(h,CONFLICT_REVIEW));
    if(!(send(h,CONFLICT_REVIEW,WM_GETDLGCODE,VK_ESCAPE)&DLGC_WANTMESSAGE))return fail(__LINE__);
    send(h,CONFLICT_REVIEW,WM_KEYDOWN,VK_ESCAPE);
    if(GetFocus()!=GetDlgItem(h,ITEMS) || !checkConflictBanner(h,L"feature/layout",2))return fail(__LINE__);
    auto call=[&](const Json& q){return mygh::local(folder,q);};
    Json q={{"op","mergeFilePreview"},{"version",original},{"mergeHead",state.at("head")},
        {"rebaseState",state.at("rebaseState")},{"path","layout.txt"}};
    auto queue=q;queue["op"]="externalRebaseQueue";
    if(!call(queue).value("ok",false))return fail(__LINE__);
    for(auto field:{"done","todo","source","position"}) {
        auto altered=queue;altered["rebaseState"][field]="stale";
        if(call(altered).value("ok",false))return fail(__LINE__);
    }
    // Extend only the CI fixture. Restore the exact bytes before handing it
    // back to Git, which checks the original sequencer hashes independently.
    {
        auto dir=folder+"/.git/rebase-merge/";
        auto read=[&](const char* name) {
            std::ifstream input(dir+name,std::ios::binary);
            return std::string((std::istreambuf_iterator<char>(input)),{});
        };
        auto todo=read("git-rebase-todo"),end=read("end");
        std::string extended=todo+"\n";
        for(int i=0;i<49;++i)extended+="exec private-text\n";
        std::ofstream(dir+"git-rebase-todo",std::ios::binary)<<extended;
        if(call(queue).value("ok",false))return fail(__LINE__);
        std::ofstream(dir+"end",std::ios::binary)<<"52\n";
        auto newer=call({{"op","changes"}});
        auto paged=RebaseQueue::external(folder,newer.at("version"),newer.at("mergeState").at("rebaseState"));
        inspectQueue(h,true,&paged);
        std::ofstream(dir+"git-rebase-todo",std::ios::binary)<<todo;
        std::ofstream(dir+"end",std::ios::binary)<<end;
        if(!call(queue).value("ok",false))return fail(__LINE__);
    }
    queue["version"]["head"]="stale";
    if(call(queue).value("ok",false))return fail(__LINE__);
    auto before=call(q);
    if(!before.value("ok",false))return fail(__LINE__);
    q["op"]="resolveMergeFile";q["digest"]=before.at("item").at("digest");
    q["confirmed"]=true;q["answer"]={{"choice","ours"}};
    for(auto op:{"abortMergePreview","abortMerge","finishMerge","stage","commit"}) {
        auto changed=q;changed["op"]=op;
        if(call(changed).value("ok",false))return fail(__LINE__);
    }
    for(auto field:{"branch","source","onto","todo","done","original","position","total"}) {
        auto changed=q;changed["rebaseState"][field]="outdated";
        if(call(changed).value("ok",false))return fail(__LINE__);
    }
    auto stale=q;stale.erase("rebaseState");
    if(call(stale).value("ok",false))return fail(__LINE__);
    auto progress=folder+"/.git/rebase-merge/msgnum";
    auto progressBytes=[&] {
        std::ifstream input(progress,std::ios::binary);
        return std::string((std::istreambuf_iterator<char>(input)),{});
    }();
    std::ofstream(progress,std::ios::binary)<<"0\n";
    auto blocked=call({{"op","changes"}});
    bool rejected=blocked.at("mergeState").contains("blocked") && !call(q).value("ok",false);
    desktop.start(h,{{"op","changes"}});
    bool hidden=settle() && localView.mergeState.contains("blocked") && conflictBannerHidden(h);
    std::ofstream(progress,std::ios::binary)<<progressBytes;
    if(!rejected || !hidden)return fail(__LINE__);
    desktop.start(h,{{"op","changes"}});
    if(!settle() || !checkConflictBanner(h,L"feature/layout",2))return fail(__LINE__);
    if(!run(Driver::Cancel,LOCAL_COMMIT) || desktop.version!=original || !checkConflictBanner(h,L"feature/layout",2) ||
       call({{"op","changes"}}).at("version")!=original || !run(Driver::Resolve,LOCAL_STAGE) ||
       desktop.staged!=2 || localView.remaining()!=1 || desktop.version.at("head")!=original.at("head") ||
       !checkConflictBanner(h,L"feature/layout",1) || call(q).value("ok",false))return fail(__LINE__);
    desktop.open(h,folder);
    if(!settle() || !localView.externalRebase() || !localView.canContinue() ||
       !checkConflictBanner(h,L"feature/layout",1) || !snapshot(h,L"external-rebase-conflict-banner"))return fail(__LINE__);
    q["op"]="mergeFilePreview";q["path"]="legacy.txt";q["version"]=desktop.version;
    auto removal=call(q);
    if(!removal.value("ok",false) || removal.at("item").at("theirs")!=false)return fail(__LINE__);
    q["digest"]=removal.at("item").at("digest");q["answer"]={{"choice","theirs"}};q["op"]="resolveMergeFile";
    desktop.start(h,std::move(q));
    externalTools.captured={};
    if(!settle() || !localView.canContinue() || localView.remaining()!=0 || desktop.staged!=3 ||
       !conflictBannerHidden(h) || text(h,LOCAL_COMMIT)!=L"核对变基步骤…" || !run(Driver::Ready,LOCAL_COMMIT) ||
       externalTools.captured.directory!=std::filesystem::absolute(folder) ||
       externalTools.captured.command.find(L"rebase")!=std::wstring::npos ||
       desktop.version.at("head")!=original.at("head"))return fail(__LINE__);
    std::cout<<"PASS Git rebase conflict staging and sequencer handoff"<<std::endl;
    return true;
}
