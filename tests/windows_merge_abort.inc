struct AbortDriver {
    enum Mode {ViewStaged,Cancel,Abort,Recover} mode;
    HWND overview=nullptr;
    int step=0;
    ULONGLONG deadline=GetTickCount64()+15000;
    static void check(bool ok,int line) {
        if(!ok){std::cerr<<"Merge overview window failed at "<<line<<std::endl;std::exit(364);}
    }
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto s=reinterpret_cast<AbortDriver*>(GetPropW(owner,L"AbortDriver"));
        if(!s || s->step==3)return;
        check(GetTickCount64()<s->deadline,__LINE__);
        auto parent=s->step==1?s->overview:owner;
        auto h=GetWindow(parent,GW_ENABLEDPOPUP);
        if(!h || h==parent || !IsWindowVisible(h))return;
        if(GetDlgItem(h,MERGE_FILES)) {
            if(s->step==2) {
                check(h==s->overview && IsWindowEnabled(h),__LINE__);
                s->step=3;send(h,IDCANCEL,BM_CLICK);return;
            }
            if(s->step)return;
            RECT box{};GetClientRect(GetDlgItem(h,MERGE_FILES),&box);
            check(send(h,MERGE_FILES,LB_GETCOUNT)==4 && box.bottom==4*send(h,MERGE_FILES,LB_GETITEMHEIGHT) &&
                text(h,MERGE_NOTE)==L"1 个文件待解决    ·    3 项已暂存" &&
                text(h,IDOK)==L"解决冲突…" && IsWindowEnabled(GetDlgItem(h,FILE_EDITOR)),__LINE__);
            if(s->mode==ViewStaged) {
                check(snapshot(h,L"merge-overview"),__LINE__);
                send(h,MERGE_FILES,LB_SETCURSEL,1);
                SendMessageW(h,WM_COMMAND,MAKEWPARAM(MERGE_FILES,LBN_SELCHANGE),0);
                check(text(h,IDOK)==L"查看差异",__LINE__);
                s->step=3;send(h,IDOK,BM_CLICK);return;
            }
            s->overview=h;s->step=1;PostMessageW(h,WM_COMMAND,MERGE_ABORT,0);return;
        }
        if(!GetDlgItem(h,DISCARD_LIST))return;
        if(!IsWindowEnabled(GetDlgItem(h,IDOK))) {
            if(text(h,IDCANCEL)==L"关闭") {
                std::cerr<<"Abort preview failed: "<<toUtf8(text(h,DISCARD_LIST))<<std::endl;check(false,__LINE__);
            }
            return;
        }
        auto body=text(h,DISCARD_LIST);
        check(GetFocus()==GetDlgItem(h,IDCANCEL) && body.find(L"notes.txt")==body.npos &&
            body.find(L"draft.md")==body.npos && body.find(L"src/colour.cpp")!=body.npos &&
            body.find(L"src/layout.cpp")!=body.npos && std::count(body.begin(),body.end(),L'\n')==3,__LINE__);
        if(s->mode==Recover) {
            check(text(h,IDOK)==L"恢复变更" && body.find(L"重建   theme.txt")!=body.npos &&
                snapshot(h,L"merge-restore"),__LINE__);
        } else {
            check(text(h,IDOK)==L"中止合并" && body.find(L"移除   theme.txt")!=body.npos &&
                body.find(L"重建   unused.txt")!=body.npos && snapshot(h,L"merge-abort"),__LINE__);
        }
        s->step=s->mode==Cancel?2:3;
        send(h,s->mode==Cancel?IDCANCEL:IDOK,BM_CLICK);
    }
};

bool abortWindows(HWND h,bool night,const auto& settle) {
    std::string folder=night?"abort-dark":"abort-light";
    auto fail=[&](int line) {
        std::cerr<<"Merge abort failed at "<<line<<": "<<toUtf8(text(h,STATUS))<<std::endl;return false;
    };
    desktop.open(h,folder);
    if(!settle() || !localView.canContinue() || localView.remaining()!=1 || desktop.staged!=3 ||
       !IsWindowVisible(GetDlgItem(h,MERGE_OVERVIEW)) || !snapshot(h,L"merge-overview-entry"))return fail(__LINE__);
    auto menu=menuEntries(h,MENU_BRANCH);
    if(menu.size()!=4 || menu.front().command!=MERGE_OVERVIEW || menu.back().command!=MERGE_ABORT ||
       !menu.back().enabled)return fail(__LINE__);
    auto run=[&](AbortDriver::Mode mode) {
        AbortDriver driver{mode};
        if(!SetPropW(h,L"AbortDriver",&driver) || !SetTimer(h,106,40,AbortDriver::tick))return false;
        if(mode==AbortDriver::Recover)SendMessageW(h,WM_COMMAND,DISCARD_RESTORE,0);
        else send(h,mode==AbortDriver::ViewStaged?CONFLICT_REVIEW:MERGE_OVERVIEW,BM_CLICK);
        KillTimer(h,106);RemovePropW(h,L"AbortDriver");
        return driver.step==3 && settle();
    };
    auto original=desktop.version;
    auto call=[&](const Json& query){return mygh::local(folder,query);};
    Json q={{"op","abortMergePreview"},{"version",original},{"owner",recentOwner()},{"recovery",recoveryFolder()},
        {"mergeHead",localView.mergeState.at("head")},{"originalMessage",localView.mergeState.at("message")}};
    auto preview=call(q);
    if(!preview.value("ok",false)) {
        std::cerr<<"Abort plan: "<<preview.dump()<<std::endl;return fail(__LINE__);
    }
    if(preview.at("files").size()!=4)return fail(__LINE__);
    q["op"]="abortMerge";q["review"]=preview.at("review");
    auto reject=[&](const Json& request,const std::string& reason) {
        auto result=call(request);
        if(!result.value("ok",false) && result.value("error","").find(reason)!=reason.npos)return true;
        std::cerr<<"Expected "<<reason<<" got "<<result.dump()<<std::endl;return false;
    };
    if(!reject(q,"先确认"))return fail(__LINE__);
    q["confirmed"]=true;
    auto wrong=q;wrong["mergeHead"]="different";
    if(!reject(wrong,"合并来源"))return fail(__LINE__);
    wrong=q;wrong["version"]["index"]="stale";
    if(!reject(wrong,"暂存区"))return fail(__LINE__);
    auto file=folder+"/src/layout.cpp";
    std::ofstream(file,std::ios::binary)<<"later\n";
    if(!reject(q,"确认期间"))return fail(__LINE__);
    std::string line;std::getline(std::ifstream(file),line);
    if(line!="later")return fail(__LINE__);
    std::ofstream(file,std::ios::binary)<<"hand edit\n";
    auto staged=folder+"/theme.txt";
    std::ofstream(staged,std::ios::binary)<<"newer\n";
    if(!reject(q,"暂存后文件又有修改"))return fail(__LINE__);
    std::ofstream(staged,std::ios::binary)<<"new\n";
    // A write failure after earlier files were changed must roll those files
    // back, leave Git in the merge, and not retain a partial recovery entry.
    auto readonly=wide(staged);
    if(!SetFileAttributesW(readonly.c_str(),FILE_ATTRIBUTE_READONLY))return fail(__LINE__);
    bool stopped=!call(q).value("ok",false);
    if(!SetFileAttributesW(readonly.c_str(),FILE_ATTRIBUTE_NORMAL) || !stopped)return fail(__LINE__);
    q["op"]="abortMergePreview";
    auto again=call(q);
    if(!again.value("ok",false) || again.at("review")!=preview.at("review"))return fail(__LINE__);
    send(h,CF_TOGGLE_BAR,BM_CLICK);set(h,CF_QUERY,L"notes.txt");
    if(!settle() || changeList.indices.size()!=1 || !checkConflictBanner(h,L"main",1) ||
       !snapshot(h,L"merge-conflict-filtered"))return fail(__LINE__);
    SetFocus(GetDlgItem(h,CONFLICT_REVIEW));
    if(!(send(h,CONFLICT_REVIEW,WM_GETDLGCODE,VK_F1)&DLGC_WANTMESSAGE))return fail(__LINE__);
    send(h,CONFLICT_REVIEW,WM_KEYDOWN,VK_F1);
    if(!listTips.visible || listTips.list!=GetDlgItem(h,CONFLICT_NOTICE) ||
       listTips.content!=text(h,CONFLICT_NOTICE))return fail(__LINE__);
    if(!run(AbortDriver::ViewStaged) || listTips.visible ||
       !rows.at(desktop.cursor).value("staged",false) || changeList.active())return fail(__LINE__);
    if(!run(AbortDriver::Cancel) || !localView.canContinue() || desktop.version!=original ||
       !run(AbortDriver::Abort) || localView.merging() || desktop.staged || rows.size()!=2 ||
       !conflictBannerHidden(h) || IsWindowVisible(GetDlgItem(h,MERGE_OVERVIEW)) ||
       desktop.version.at("head")!=original.at("head"))return fail(__LINE__);
    if(night && (!run(AbortDriver::Recover) || desktop.staged!=3 || localView.merging() ||
       desktop.version.at("head")!=original.at("head")))return fail(__LINE__);
    std::cout<<"PASS merge overview, abort and rollback"<<std::endl;return true;
}
