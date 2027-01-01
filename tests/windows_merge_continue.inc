// Exercise a real, interrupted Git merge on disk in both desktop themes.
struct ContinueDriver {
    bool finish,cancel,seen=false;
    ULONGLONG deadline=GetTickCount64()+15000;
    static void CALLBACK tick(HWND h,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<ContinueDriver*>(GetPropW(h,L"ContinueDriver"));
        if(!self)return;
        if(GetTickCount64()>self->deadline)std::exit(358);
        auto dialog=GetWindow(h,GW_ENABLEDPOPUP);
        if(!dialog || h==dialog || !IsWindowVisible(dialog) || self->seen)return;
        if(self->finish) {
            if(!GetDlgItem(dialog,BODY_INPUT) || text(dialog,IDOK)!=L"完成合并" ||
               text(dialog,BODY_INPUT)!=L"合并布局修改" || GetFocus()!=GetDlgItem(dialog,IDCANCEL) ||
               !text(dialog,MERGE_NOTE).starts_with(L"提交全部 3 项"))std::exit(359);
            set(dialog,AUTHOR_NAME,L"Merge Reviewer");set(dialog,AUTHOR_EMAIL,L"review@example.invalid");
            set(dialog,BODY_INPUT,L"合并布局修改\r\n\r\n保留手工调整");
            if(!snapshot(dialog,L"merge-continue-confirm"))std::exit(360);
        } else {
            std::wstring content;
            if(!GetDlgItem(dialog,CONFLICT_EDITOR) || text(dialog,IDOK)!=L"保存并暂存" ||
               !conflictText(dialog,content) || !content.starts_with(L"// hand-edited") ||
               content.find(L"<<<<<<<")==content.npos || !snapshot(dialog,L"merge-continue-editor"))std::exit(361);
            send(dialog,IDOK,BM_CLICK);
            if(!text(dialog,INFO).starts_with(L"还有冲突标记"))std::exit(362);
            send(dialog,CONFLICT_EDITOR,EM_SETSEL,0,-1);
            send(dialog,CONFLICT_EDITOR,EM_REPLACESEL,TRUE,(LPARAM)L"// hand-edited\rint width = 360;\r");
        }
        self->seen=true;send(dialog,self->cancel?IDCANCEL:IDOK,BM_CLICK);
    }
};
bool continueWindows(HWND h,bool night,const auto& settle) {
    std::string folder=night?"continue-dark":"continue-light";
    auto fail=[&](int line) {
        std::cerr<<"Merge continuation failed at "<<line<<": "<<toUtf8(text(h,STATUS))<<" "<<localView.mergeState.dump()<<std::endl;
        return false;
    };
    auto run=[&](bool finish,bool cancel) {
        ContinueDriver driver{finish,cancel};
        if(!SetPropW(h,L"ContinueDriver",&driver) || !SetTimer(h,97,40,ContinueDriver::tick))return false;
        if(!finish && !cancel)SendMessageW(h,WM_COMMAND,MAKEWPARAM(ITEMS,LBN_DBLCLK),0);
        else send(h,LOCAL_COMMIT,BM_CLICK);
        bool ok=settle();
        KillTimer(h,97);RemovePropW(h,L"ContinueDriver");
        return ok && driver.seen;
    };
    desktop.open(h,folder);
    if(!settle() || !localView.canContinue() || localView.remaining()!=2 || rows.size()!=5 ||
       desktop.staged!=1 || rows.at(0).at("path")!="layout.cpp" || rows.at(1).at("path")!="legacy.txt" ||
       !IsWindowVisible(GetDlgItem(h,LOCAL_STAGE)) || IsWindowVisible(GetDlgItem(h,LOCAL_SUMMARY)) ||
       patchView.lines.empty() || patchView.lines.front().value!=L"// hand-edited" ||
       !snapshot(h,L"merge-continue"))return fail(__LINE__);
    auto original=desktop.version;
    auto head=localView.mergeState.at("head");
    auto call=[&](const Json& q){return mygh::local(folder,q);};
    Json q={{"op","mergeFilePreview"},{"version",original},{"mergeHead",head},{"path","layout.cpp"}};
    auto preview=call(q);
    if(!preview.value("ok",false))return fail(__LINE__);
    q["op"]="resolveMergeFile";q["digest"]=preview.at("item").at("digest");q["answer"]={{"choice","edit"},{"content","bad"}};
    if(call(q).value("ok",false))return fail(__LINE__);
    q["confirmed"]=true;
    auto reject=[&](Json request,const std::string& why) {
        auto result=call(request);
        if(!result.value("ok",false) && result.value("error","").find(why)!=why.npos)return true;
        std::cerr<<"Expected "<<why<<" got "<<result.dump()<<std::endl;return false;
    };
    auto bad=q;bad["mergeHead"]="stale";
    if(!reject(bad,"合并来源"))return fail(__LINE__);
    bad=q;bad["version"]["index"]="stale";
    if(!reject(bad,"暂存区"))return fail(__LINE__);
    bad=q;bad["answer"]["content"]="text\n||||||| base\n";
    if(!reject(bad,"冲突标记"))return fail(__LINE__);
    bad=q;bad["op"]="finishMerge";
    if(!reject(bad,"逐个解决"))return fail(__LINE__);
    bad=q;bad["op"]="stage";
    if(!reject(bad,"仅支持查看"))return fail(__LINE__);
    auto autoStash=folder+"/.git/MERGE_AUTOSTASH";
    std::ofstream(autoStash)<<original.value("head","")<<"\n";
    if(!reject(q,"自动搁置") || !call({{"op","changes"}}).at("mergeState").contains("blocked") ||
       !std::filesystem::remove(autoStash))return fail(__LINE__);
    auto lock=folder+"/.git/index.lock";
    std::ofstream(lock)<<"busy";
    if(!reject(q,"正被使用") || !std::filesystem::remove(lock))return fail(__LINE__);
    auto file=folder+"/layout.cpp";
    std::ofstream(file,std::ios::binary)<<"later";
    if(!reject(q,"编辑期间"))return fail(__LINE__);
    std::string value;std::getline(std::ifstream(file),value);
    if(value!="later")return fail(__LINE__);
    std::ofstream(file,std::ios::binary)<<preview.at("item").value("content","");
    if(!run(false,true) || call({{"op","changes"}}).at("version")!=original || !run(false,false) ||
       desktop.version.at("head")!=original.at("head") || localView.remaining()!=1 || desktop.staged!=2 ||
       !reject(q,"暂存区"))return fail(__LINE__);
    desktop.open(h,folder);
    if(!settle() || localView.remaining()!=1 || rows.at(0).at("path")!="legacy.txt")return fail(__LINE__);
    q["op"]="mergeFilePreview";q["path"]="legacy.txt";q["version"]=desktop.version;
    auto removal=call(q);
    if(!removal.value("ok",false) || removal.at("item").at("theirs")!=false)return fail(__LINE__);
    q["op"]="resolveMergeFile";q["answer"]={{"choice","theirs"}};q["digest"]=removal.at("item").at("digest");
    desktop.start(h,q);
    if(!settle() || !localView.canContinue() || localView.remaining()!=0 || desktop.staged!=3 ||
       text(h,LOCAL_COMMIT)!=L"继续合并…" || !snapshot(h,L"merge-continue-ready"))return fail(__LINE__);
    auto ready=desktop.version;
    auto draft=desktop.draft(h);
    Json finish={{"op","finishMerge"},{"version",ready},{"mergeHead",head},{"confirmed",true},{"originalMessage","stale"}};
    if(!reject(finish,"原合并说明"))return fail(__LINE__);
    if(!run(true,true) || desktop.version!=ready || !mergeBannerHidden(h) || desktop.draft(h)!=draft ||
       !run(true,false) || desktop.version.at("head")==original.at("head") ||
       localView.merging() || rows.size()!=2 || desktop.staged || !IsWindowVisible(GetDlgItem(h,LOCAL_SUMMARY)) ||
       desktop.draft(h)!=draft || !mergeBanner(h,L"") || historyNotice.title.find(L"incoming")!=std::wstring::npos ||
       !snapshot(h,L"merge-continue-success"))
        return fail(__LINE__);
    auto finished=desktop.version;
    send(h,HISTORY_DISMISS,BM_CLICK);
    if(!mergeBannerHidden(h) || desktop.version!=finished || desktop.draft(h)!=draft)return fail(__LINE__);
    std::cout<<"PASS external Git merge continuation"<<std::endl;
    return true;
}
