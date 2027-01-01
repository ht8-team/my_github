// Git creates the stopped operation and resumes it after the window exits.
// The client may resolve one index entry, but must never advance the sequencer.
struct ExternalPickDriver {
    enum Action { Review,Cancel,Edit,Take,Keep,Ready,Empty } action;
    bool batch,seen=false,nested=false;
    HWND parent=nullptr;
    ULONGLONG deadline=GetTickCount64()+15000;
    static void check(bool ok,int line) {
        if(!ok){std::cerr<<"External pick dialog failed at "<<line<<std::endl;std::exit(511);}
    }
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<ExternalPickDriver*>(GetPropW(owner,L"ExternalPickDriver"));
        if(!self)return;
        check(GetTickCount64()<self->deadline,__LINE__);
        if(self->nested || (self->seen && !self->parent))return;
        auto parent=self->parent?self->parent:owner;
        auto dlg=GetWindow(parent,GW_ENABLEDPOPUP);
        if(!dlg || dlg==parent || !IsWindowVisible(dlg))return;
        if(self->parent) {
            if(self->action==Take || self->action==Keep) {
                check(GetDlgItem(dlg,IDYES) && GetDlgItem(dlg,IDNO),__LINE__);
                self->nested=true;send(dlg,IDYES,BM_CLICK);return;
            }
            check(GetDlgItem(dlg,QUEUE_STEPS)!=nullptr,__LINE__);
            auto count=send(dlg,QUEUE_STEPS,LB_GETCOUNT);
            if(!count)return; // The queue is read asynchronously.
            self->nested=true;
            auto source=wide(localView.mergeState.value("head","")),next=wide(desktop.branchTips.value("feature/layout",""));
            check(count==2 && send(dlg,QUEUE_STEPS,LB_GETCURSEL)==0 && text(dlg,INFO).ends_with(source) &&
                  next.size()==40 && snapshot(dlg,L"external-pick-queue"),__LINE__);
            send(dlg,QUEUE_STEPS,LB_SETCURSEL,1);
            SendMessageW(dlg,WM_COMMAND,MAKEWPARAM(QUEUE_STEPS,LBN_SELCHANGE),(LPARAM)GetDlgItem(dlg,QUEUE_STEPS));
            check(text(dlg,INFO).ends_with(next),__LINE__);
            send(dlg,QUEUE_CURRENT,BM_CLICK);
            check(send(dlg,QUEUE_STEPS,LB_GETCURSEL)==0 && text(dlg,INFO).ends_with(source),__LINE__);
            send(dlg,IDCANCEL,BM_CLICK);return;
        }
        self->seen=true;
        if(self->action==Empty) {
            auto seq=GetClipboardSequenceNumber();
            check(send(dlg,MERGE_FILES,LB_GETCOUNT)==0 && !IsWindowVisible(GetDlgItem(dlg,IDOK)) &&
                  !IsWindowVisible(GetDlgItem(dlg,MERGE_ABORT)) && IsWindowVisible(GetDlgItem(dlg,TOOL_SHELL)) &&
                  text(dlg,INFO).find(L"没有暂存差异")!=std::wstring::npos && snapshot(dlg,L"external-pick-empty"),__LINE__);
            SendMessageW(dlg,WM_COMMAND,IDOK,0);
            check(IsWindow(dlg) && GetClipboardSequenceNumber()==seq,__LINE__);
            send(dlg,IDCANCEL,BM_CLICK);return;
        }
        if(self->action==Review || self->action==Ready) {
            auto heading=text(dlg,HEADING);
            check(heading.find(L"拣选")!=heading.npos && heading.find(L"main")!=heading.npos &&
                  text(dlg,ROUTE_TITLE).find(L"调整布局宽度")!=std::wstring::npos &&
                  !IsWindowVisible(GetDlgItem(dlg,MERGE_ABORT)) && IsWindowVisible(GetDlgItem(dlg,TOOL_SHELL)) &&
                  bool(IsWindowVisible(GetDlgItem(dlg,QUEUE_OPEN)))==self->batch && send(dlg,MERGE_FILES,LB_GETCOUNT)==2,__LINE__);
            if(self->action==Ready) {
                if(!self->batch)check(snapshot(dlg,L"external-pick-ready"),__LINE__);
                auto sequence=GetClipboardSequenceNumber();
                send(dlg,IDOK,BM_CLICK);
                check(IsWindow(dlg) && GetClipboardSequenceNumber()!=sequence && copiedText(dlg,L"git cherry-pick --continue"),__LINE__);
                send(dlg,TOOL_SHELL,BM_CLICK);return;
            }
            if(self->batch) {
                check(snapshot(dlg,L"external-pick-overview"),__LINE__);
                self->parent=dlg;send(dlg,QUEUE_OPEN,BM_CLICK);check(self->nested,__LINE__);
            }
            send(dlg,IDCANCEL,BM_CLICK);return;
        }
        std::wstring file;
        check(text(dlg,CHOOSE_OURS)==L"使用当前版本" && text(dlg,CHOOSE_THEIRS)==L"使用拣选版本" &&
              !IsWindowVisible(GetDlgItem(dlg,REBASE_PAUSE)) && conflictText(dlg,file) &&
              file.starts_with(L"// local edit") && file.find(L"<<<<<<<")!=file.npos,__LINE__);
        if(self->action==Take || self->action==Keep) {
            self->parent=dlg;send(dlg,self->action==Keep?CHOOSE_OURS:CHOOSE_THEIRS,BM_CLICK);check(self->nested,__LINE__);return;
        }
        if(self->action==Edit)check(snapshot(dlg,L"external-pick-editor"),__LINE__);
        send(dlg,IDOK,BM_CLICK); // Unresolved markers must keep the editor open.
        check(IsWindow(dlg) && IsWindowEnabled(GetDlgItem(dlg,IDOK)),__LINE__);
        send(dlg,CONFLICT_EDITOR,EM_SETSEL,0,-1);
        send(dlg,CONFLICT_EDITOR,EM_REPLACESEL,TRUE,(LPARAM)L"// local edit\rwidth = 360\r");
        send(dlg,self->action==Cancel?IDCANCEL:IDOK,BM_CLICK);
    }
};
bool externalPickWindows(HWND h,bool night,const std::string& mode,const auto& settle) {
    using Driver=ExternalPickDriver;
    bool batch=mode=="batch";
    auto root=std::filesystem::absolute("external-pick-"+mode+(night?"-dark":"-light"));
    auto folder=utfPath(root);
    auto fail=[&](int line) {
        std::cerr<<"External pick failed at "<<line<<" "<<folder<<" "<<toUtf8(text(h,STATUS))
                 <<" "<<localView.mergeState.dump()<<std::endl;return false;
    };
    auto run=[&](Driver::Action action,int id) {
        Driver driver{action,batch};
        if(!SetPropW(h,L"ExternalPickDriver",&driver))return false;
        bool started=SetTimer(h,201,40,Driver::tick)!=0;
        if(started)send(h,id,BM_CLICK);
        bool ok=started && settle() && driver.seen;
        KillTimer(h,201);RemovePropW(h,L"ExternalPickDriver");return ok;
    };
    desktop.open(h,folder);
    if(mode=="empty") {
        if(!settle() || !localView.externalPick() || localView.remaining()!=1 || desktop.staged ||
           !run(Driver::Keep,LOCAL_STAGE) || !localView.canContinue() || localView.remaining() || desktop.staged ||
           !conflictBannerHidden(h) || !run(Driver::Empty,LOCAL_COMMIT))return fail(__LINE__);
        std::cout<<"PASS empty external cherry-pick stays with Git"<<std::endl;
        return true;
    }
    if(!settle() || !localView.externalPick() || !localView.canContinue() || localView.detached ||
       !localView.mergeState.value("externalPick",false) || localView.remaining()!=1 || desktop.staged!=1 ||
       !checkConflictBanner(h,L"main",1) || patchView.lines.empty() || patchView.lines.front().value!=L"// local edit" ||
       (!batch && !snapshot(h,L"external-pick")))return fail(__LINE__);
    auto original=desktop.version,state=localView.mergeState,step=state.at("pickState");
    auto source=step.value("source","");
    auto menu=menuEntries(h,MENU_BRANCH);
    if(source.size()!=40 || source!=state.value("head","") || step.at("branch")!="main" || step.at("title")!="调整布局宽度" ||
       step.at("total")!=(batch?2:1) || step.at("sequence")!=batch || menu.empty() || menu.front().command!=MERGE_OVERVIEW ||
       std::any_of(menu.begin(),menu.end(),[](auto& e){return e.command==MERGE_ABORT || e.command==UNDO_PICK;}) ||
       !run(Driver::Review,CONFLICT_REVIEW) || !run(Driver::Cancel,LOCAL_COMMIT) || desktop.version!=original ||
       localView.mergeState!=state || !checkConflictBanner(h,L"main",1))return fail(__LINE__);

    auto call=[&](const Json& request){return mygh::local(folder,request);};
    Json preview={{"op","mergeFilePreview"},{"path","layout.txt"},{"version",original},{"mergeHead",source},{"pickState",step}};
    auto before=call(preview);
    if(!before.value("ok",false) || !before.at("item").value("externalPick",false))return fail(__LINE__);
    auto resolve=preview;
    resolve["op"]="resolveMergeFile";resolve["digest"]=before.at("item").at("digest");
    resolve["confirmed"]=true;resolve["answer"]={{"choice","ours"}};
    auto diff=preview;diff["op"]="diff";diff["conflict"]=true;
    auto shown=call(diff);
    if(!shown.value("ok",false) || shown.at("text").get<std::string>()!=before.at("item").at("content").get<std::string>())
        return fail(__LINE__);
    for(auto request:{preview,diff,resolve}) {
        request.erase("pickState");
        if(call(request).value("ok",false))return fail(__LINE__);
    }
    for(auto op:{"abortMergePreview","abortMerge","finishMerge","stage","commit"}) {
        auto request=resolve;request["op"]=op;
        if(call(request).value("ok",false))return fail(__LINE__);
    }
    // Git may change the message or reorder later picks while a dialog is open.
    // Leave the current source and index unchanged to isolate the state check.
    auto metadata=root/".git"/(batch?"sequencer/todo":"MERGE_MSG");
    auto read=[](const auto& path) {
        std::ifstream input(path,std::ios::binary);
        return std::string((std::istreambuf_iterator<char>(input)),{});
    };
    auto saved=read(metadata);
    if(saved.empty() || (batch && saved.find('\n')==saved.npos))return fail(__LINE__);
    auto changed=batch?saved.substr(0,saved.find('\n')+1)+"pick "+desktop.branchTips.value("before-pick","")+" replacement\n":
        saved+"\nrevised\n";
    Json queue={{"op","externalPickQueue"},{"version",original},{"pickState",step}};
    if(batch && !call(queue).value("ok",false))return fail(__LINE__);
    std::ofstream(metadata,std::ios::binary)<<changed;
    auto current=call({{"op","changes"}});
    bool stale=current.value("ok",false) && current.at("version")==original && current.at("mergeState").contains("pickState") &&
        current.at("mergeState").at("pickState")!=step && !call(resolve).value("ok",false) &&
        (!batch || !call(queue).value("ok",false));
    std::ofstream(metadata,std::ios::binary)<<saved;
    if(!stale)return fail(__LINE__);
    auto marker=root/".git"/"CHERRY_PICK_HEAD";
    auto bytes=read(marker);
    if(!bytes.starts_with(source))return fail(__LINE__);
    std::ofstream(marker,std::ios::binary)<<"invalid\n";
    desktop.start(h,{{"op","changes"}});
    bool stopped=settle() && localView.mergeState.contains("blocked") && !localView.canContinue() &&
        conflictBannerHidden(h) && !call(resolve).value("ok",false);
    std::ofstream(marker,std::ios::binary)<<bytes;
    if(!stopped)return fail(__LINE__);
    desktop.open(h,folder);
    if(!settle() || localView.mergeState!=state || desktop.version!=original ||
       !run(batch?Driver::Take:Driver::Edit,LOCAL_STAGE))return fail(__LINE__);
    externalTools.captured={};
    if(!localView.externalPick() || !localView.canContinue() || localView.remaining()!=0 || desktop.staged!=2 ||
       !conflictBannerHidden(h) || text(h,LOCAL_COMMIT)!=L"核对拣选步骤…" || !run(Driver::Ready,LOCAL_COMMIT) ||
       externalTools.captured.directory!=root || externalTools.captured.command.find(L"cherry-pick")!=std::wstring::npos ||
       desktop.version.at("head")!=original.at("head") || !mergeBannerHidden(h) || historyNotice.pick.is_object() ||
       historyNotice.canUndo(UNDO_PICK) || call(resolve).value("ok",false))return fail(__LINE__);
    std::cout<<"PASS external "<<(batch?"batch":"single")<<" cherry-pick conflict and Git handoff"<<std::endl;
    return true;
}
