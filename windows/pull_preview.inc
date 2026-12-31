// Compare committed trees for PRs and sync without checking out either side.
// The local comparison worker receives no account credentials.
bool canPreviewPull() {
    return !desktop.syncBranch().empty() && desktop.origin.contains("repo") && desktop.version.is_object() &&
        desktop.branchTips.contains(desktop.version.value("branch",""));
}
bool canPreviewSync() {
    return localMode && !fetching.job && !cloning.job && !localView.detached && canPreviewPull() &&
        (desktop.origin.value("ahead",0)>0 || desktop.origin.value("behind",0)>0);
}
struct PullPreview {
    std::string folder=desktop.path,repo=desktop.origin.value("repo",""),source=desktop.syncBranch(),base,url;
    Json version=desktop.version,summary=Json::object(),files=Json::array(),stats=Json::object();
    std::vector<std::string> targets;
    PatchView patch;
    ImageReview pictures;
    std::future<LocalResult> task;
    Json pending;
    int index=0;
    DiffPanel options;
    DiffHeader header;
    ListTips headerTip;
    bool ignore=localView.filters[prefs::pullDiff],verifying=false,upstream=desktop.forkParent().is_object();
    std::wstring message;
    bool syncing,incoming=true;
    std::string owner=recentOwner(),reviewedTip;
    int ahead=desktop.origin.value("ahead",0),behind=desktop.origin.value("behind",0);
    explicit PullPreview(bool syncMode=false):syncing(syncMode) {
        patch.independent=true;patch.sideBySide=localView.splitDiff;patch.highlightCode=patchView.highlightCode;
        if(syncing) {
            base=source;upstream=false;ignore=false;incoming=behind>0;
            return;
        }
        for(const auto& item:desktop.trackingNames) {
            auto name=item.get<std::string>();
            if(!name.starts_with("origin/"))continue;
            name.erase(0,7);
            if(name==source || name=="HEAD")continue;
            targets.push_back(name);
            if(name==desktop.defaultBranch)base=name;
        }
    }
    #include "preview_file_actions.inc"
    bool canCreate() const {
        return !syncing && !upstream && !task.valid() && !pending.is_object() && summary.value("synced",false) && summary.value("commits",0)>0;
    }
    int syncCommand() const {
        if(!syncing || task.valid() || pending.is_object() || reviewedTip.empty() || !summary.value("commits",0))return 0;
        if(summary.value("merge","")=="diverged" || localView.merging() || desktop.hasPausedRebase() ||
           (selected<0?!incoming:accounts.at(selected).contains("sshRepo")))
            return incoming?SYNC_INCOMING:SYNC_OUTGOING;
        return incoming?GIT_PULL:GIT_PUSH;
    }
    void layout(HWND h) {
        auto u=[&](int n){return px(h,n);};
        RECT r{};GetClientRect(h,&r);
        int width=r.right,bottom=r.bottom-u(58),middle=split(h,width),top=u(124);
        bool content=!files.empty(),picture=content && pictures.pair.ready();
        auto move=content && !pictures.ready()?unchangedMove(h,files):nullptr;
        bool code=content && !pictures.ready() && !move;
        auto place=[&](int id,int x,int y,int w,int height,bool visible=true) {
            auto item=GetDlgItem(h,id);
            if(visible)MoveWindow(item,x,y,std::max(1,w),std::max(1,height),TRUE);
            ShowWindow(item,visible?SW_SHOWNA:SW_HIDE);
        };
        place(PR_BASE,u(99),u(46),std::min(u(225),width/3),u(28),!syncing);
        place(SYNC_INCOMING,u(12),u(46),u(105),u(28),syncing);
        place(SYNC_OUTGOING,u(117),u(46),u(105),u(28),syncing);
        place(PR_REFRESH,width-u(syncing?100:78),u(12),u(syncing?82:60),u(26));
        place(PR_FILE_ACTIONS,middle-u(31),u(92),u(26),u(26),content);
        place(FILE_JUMP,middle-u(58),u(92),u(26),u(26),content);
        enabled(h,PR_FILE_ACTIONS,!verifying);
        enabled(h,FILE_JUMP,!verifying);
        grip=content?RECT{middle-u(4),top,middle+1,bottom}:RECT{};
        place(LOG_FILES,u(12),top,grip.left-u(12),bottom-top,content);
        if(!code || verifying)options.close(false);
        int gear=u(diffButtonWidth(ignore));
        place(DIFF_OPTIONS,width-u(18)-gear,u(93),gear,u(24),code);
        place(DIFF_COPY,middle+u(6),u(92),width-middle-u(28)-(code?gear:0),u(26),content);
        header.update(h,size_t(index)<files.size()?&files.at(index):nullptr,false,{},stats);
        enabled(h,DIFF_COPY,!verifying);
        int codeTop=top;
        if(code && patch.finding())codeTop=placeDiffSearch(h,middle+1,top,width-u(12),!patch.gaps.empty());
        else hideDiffSearch(h);
        codeTop=placeReview(h,middle+1,codeTop,width-u(12),code && patch.reviewing);
        int notice=code?patch.warningHeight(h):0;
        place(DIFF_NOTICE,middle+1,codeTop,width-middle-u(13),notice,notice!=0);
        codeTop+=notice;
        place(PATCH_VIEW,middle+1,codeTop,width-middle-u(13),bottom-codeTop,code);
        pictures.binary.layout(h,middle+1,top,content?width-middle-u(13):0,bottom-top,!verifying);
        pictures.module.layout(h,middle+1,top,content?width-middle-u(13):0,bottom-top,false);
        place(PIC_VIEW,middle+1,top,width-middle-u(13),bottom-top,content && picture);
        if(move)set(h,MOVE_VIEW,previewName(*move)+L"    内容未变");
        place(MOVE_VIEW,middle+1,top,width-middle-u(13),bottom-top,move!=nullptr);
        if(move)InvalidateRect(GetDlgItem(h,MOVE_VIEW),nullptr,FALSE);
        place(INFO,u(42),bottom+u(10),width-u(294),u(19));
        place(PR_FOOTNOTE,u(42),bottom+u(30),width-u(294),u(19));
        place(IDOK,width-u(237),bottom+u(14),u(137),u(30));
        place(IDCANCEL,width-u(92),bottom+u(14),u(75),u(30));
        if(syncing) {
            set(h,SYNC_INCOMING,L"待拉取  "+displayCount(behind));
            set(h,SYNC_OUTGOING,L"待推送  "+displayCount(ahead));
            CheckDlgButton(h,SYNC_INCOMING,incoming?BST_CHECKED:BST_UNCHECKED);
            CheckDlgButton(h,SYNC_OUTGOING,incoming?BST_UNCHECKED:BST_CHECKED);
            int command=syncCommand();
            set(h,IDOK,command==GIT_PULL?L"确认快进拉取…":command==GIT_PUSH?L"确认推送…":L"查看提交");
            enabled(h,IDOK,command!=0);
        } else {
            if(upstream)set(h,IDOK,L"在 GitHub 比较上游");
            enabled(h,IDOK,upstream?!task.valid() && !pullCompareUrl().empty():canCreate());
        }
        enabled(h,PR_BASE,!targets.empty() && !verifying);
        enabled(h,PR_REFRESH,!base.empty() && !verifying);
        enabled(h,LOG_FILES,!verifying);enabled(h,DIFF_OPTIONS,!verifying);
        set(h,DIFF_OPTIONS,ignore?L"差异选项，已隐藏空白变更":L"差异选项");
        if(options.open())options.sync(patch.split(),ignore,patch.highlightCode);
        set(h,PR_BASE,base.empty()?L"选择目标分支  ▾":wide(base)+L"    ▾");
        patch.extent(h);
        InvalidateRect(h,nullptr,TRUE);
    }
    void paint(HWND h,HDC dc) const {
        auto u=[&](int n){return px(h,n);};
        RECT r{};GetClientRect(h,&r);fill(dc,r,surface);
        int w=r.right,end=r.bottom-u(58),edge=split(h,w);
        int icon=syncing?(incoming?GIT_PULL:GIT_PUSH):PICKER_PULLS;
        glyph(dc,icon,u(17),u(15),u(19),accent);
        auto title=syncing?L"预览同步文件":upstream?L"比较 origin 分支":L"预览拉取请求";
        label(dc,{u(45),u(7),w-u(syncing?108:85),u(41)},title+std::wstring(L"    ·    ")+wide(repo),heading,ink);
        int left=syncing?u(238):u(110)+std::min(u(225),w/3);
        int right=lineCounts(h,dc,{left+u(95),u(43),w-u(19),u(76)},summary.value("totals",Json(nullptr)));
        if(syncing) {
            auto remote=L"origin/"+wide(source),local=wide(version.value("branch",""));
            label(dc,{left,u(43),right,u(76)},incoming?remote+L"   →   "+local:local+L"   →   "+remote,compactBold,accent);
        } else {
            auto count=displayCount(summary.value("commits",0));
            label(dc,{u(17),u(43),u(97),u(76)},summary.contains("commits")?count+L" 个提交":L"目标分支",compactFont,muted);
            label(dc,{left,u(43),right,u(76)},L"←   "+wide(source),compactBold,accent);
        }
        if(!files.empty()) {
            fill(dc,{u(11),u(86),w-u(11),end+1},border());
            fill(dc,{u(12),u(87),w-u(12),u(123)},canvas);
            // Centered previews leave the surrounding pane to the dialog.
            fill(dc,{edge+1,u(124),w-u(12),end},surface);
            fill(dc,{edge,u(87),edge+1,end},border());
            fill(dc,grip,dragging?accent:canvas);
            fill(dc,{grip.left,grip.top,grip.left+1,grip.bottom},dragging?accent:border());
            label(dc,{u(15),u(87),edge-u(58),u(123)},displayCount(files.size())+L" 个变更文件",compactBold,ink,DT_CENTER);
            if(IsWindowVisible(GetDlgItem(h,DIFF_QUERY))) {
                drawDiffSearch(h,dc);
            }
        } else {
            int y=(end+u(86))/2;
            glyph(dc,icon,(w-u(40))/2,y-u(63),u(40),muted);
            label(dc,{u(12),y-u(12),w-u(12),y+u(18)},message,heading,ink,DT_CENTER);
            label(dc,{u(12),y+u(22),w-u(12),y+u(48)},!syncing && targets.empty()?L"请先抓取 origin，再选择目标分支。":
                L"只比较已提交的内容，不包含暂存区和工作目录。",compactFont,muted,DT_CENTER);
            fill(dc,{0,end,w,end+1},border());
        }
        auto merge=summary.value("merge","");
        checkIcon(dc,u(17),end+u(12),u(16),task.valid()?"pending":merge=="clean"?"success":
            merge=="conflict"?"failure":"unknown");
    }
    void request(HWND h,bool reset,bool verify=false) {
        if(base.empty() || verifying)return;
        finishResize(h,false);
        ++fileRevision;
        verifying=verify;
        if(reset) {
            summary=Json::object();files=Json::array();index=0;publishedTip.clear();
            send(h,LOG_FILES,LB_RESETCONTENT);
        }
        if(!verify) {
            pictures.replace(h);stats=Json::object();
            if(reset)patch.load(h,"");
            else patch.switchFile(h,true);
        }
        pending={{"op","pullPreview"},{"originBranch",source},{"version",version},{"base",base},{"repo",repo},
                 {"fileIndex",index},{"summary",reset},{"ignoreWhitespace",ignore},{"verifyOnly",verify}};
        if(syncing) {
            pending["op"]="syncPreview";pending["incoming"]=incoming;
            if(!reviewedTip.empty())pending["baseTip"]=reviewedTip;
        } else if(!reset)pending["baseTip"]=summary.at("baseTip");
        message=verify?L"正在复核分支…":L"正在比较已提交的更改…";
        set(h,INFO,message);set(h,PR_FOOTNOTE,L"");
        layout(h);startNext();
    }
    void startNext() {
        if(task.valid() || !pending.is_object())return;
        task=readLocalAsync(folder,std::exchange(pending,Json(nullptr)));
    }
    void poll(HWND h) {
        if(!task.valid() || task.wait_for(0s)!=std::future_status::ready)return;
        auto result=task.get();
        if(pending.is_object()){startNext();return;}
        auto& data=result.data;
        bool verify=std::exchange(verifying,false);
        if(!data.value("ok",false)) {
            patch.load(h,"");
            summary=Json::object();files=Json::array();
            message=wide(data.value("error","无法比较分支"));set(h,INFO,message);
            send(h,LOG_FILES,LB_RESETCONTENT);layout(h);return;
        }
        if(verify) {
            url=data.at("url").get<std::string>();
            EndDialog(h,IDOK);return;
        }
        if(data.contains("merge")) {
            if(syncing) {
                ahead=data.at("ahead").get<int>();behind=data.at("behind").get<int>();
                reviewedTip=data.value("baseTip","");
            }
            files=std::move(data["files"]);
            summary={{"baseTip",data.at("baseTip")},{"merge",data.at("merge")},{"commits",data.at("commits")},
                     {"totals",data.at("totals")},{"common",data.at("common")}};
            send(h,LOG_FILES,WM_SETREDRAW,FALSE);send(h,LOG_FILES,LB_RESETCONTENT);
            for(const auto& file:files) {
                auto title=previewName(file);
                send(h,LOG_FILES,LB_ADDSTRING,0,(LPARAM)title.c_str());
            }
            if(!files.empty())send(h,LOG_FILES,LB_SETCURSEL,index);
            send(h,LOG_FILES,WM_SETREDRAW,TRUE);
            InvalidateRect(GetDlgItem(h,LOG_FILES),nullptr,TRUE);
        }
        summary["synced"]=data.at("synced");
        publishedTip=(syncing?incoming:data.at("synced").get<bool>())?data.value("sha",""):"";
        stats={{"added",data.value("added",0)},{"removed",data.value("removed",0)}};
        pictures.metadata(data);
        pictures.pair=std::move(result.pictures);
        InvalidateRect(GetDlgItem(h,PIC_VIEW),nullptr,FALSE);
        patch.load(h,data.value("text",""),0,Json::array(),size_t(index)<files.size()?files.at(index).value("title",""):"",false,result.context);
        patch.bindLines(data,repo,publishedTip);
        auto merge=summary.value("merge","");
        if(syncing) {
            message=merge=="empty"?(incoming?L"没有待拉取的提交":L"没有待推送的提交"):L"这些提交没有产生文件差异";
            auto range=wide(data.value("common","").substr(0,8))+L"  →  "+wide(data.value("sha","").substr(0,8));
            set(h,INFO,merge=="diverged"?L"分支已分叉，分别显示从共同祖先开始的更改":
                merge=="empty"?message:displayCount(summary.value("commits",0))+L" 个提交    ·    仅含已提交的更改");
            set(h,PR_FOOTNOTE,range+L"    ·    基于本地记录的远程分支");
            layout(h);return;
        }
        message=merge=="empty"?L"目标分支已包含当前分支的所有提交":L"没有文件差异";
        std::wstring status=merge=="empty"?L"没有可合入的新提交":merge=="clean"?L"本地预检未发现冲突":
            merge=="conflict"?L"本地预检发现合并冲突":L"无法判断能否自动合并";
        if(!data.value("synced",false))status+=L"    ·    请先同步当前分支";
        set(h,PR_FOOTNOTE,L"仅含已提交更改    ·    "+wide(data.at("baseTip").get<std::string>().substr(0,8))+
            L"    ·    origin/"+wide(base));
        set(h,INFO,status);layout(h);
    }
    void choose(HWND h) {
        if(verifying || targets.empty())return;
        Picker picker{PR_BASE};
        for(auto& name:targets) {
            if(name==base)picker.current=int(picker.entries.size());
            picker.entries.push_back(wide(name));
        }
        if(DialogBoxParamW(app,MAKEINTRESOURCEW(PICKER_DIALOG),h,pickerProc,(LPARAM)&picker)==IDOK &&
           size_t(picker.choice)<targets.size()) {
            base=targets[picker.choice];request(h,true);
        }
    }
};
// The preview is modal. Claim search keystrokes before the dialog manager
// treats Enter as Create on GitHub or Escape as Cancel.
LRESULT CALLBACK previewKeys(HWND item,UINT msg,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR) {
    auto h=GetParent(item);
    int id=GetDlgCtrlID(item);
    if(id==DIFF_COPY) {
        auto view=reinterpret_cast<PullPreview*>(GetWindowLongPtrW(h,DWLP_USER));
        if(view && DiffHeader::input(h,item,msg,w,l,view->headerTip))
            return msg==WM_GETDLGCODE?DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l):0;
    }
    if((GetWindowLongPtrW(item,GWL_STYLE)&BS_TYPEMASK)==BS_OWNERDRAW && trackButtonHover(item,msg))return TRUE;
    if(locatorKey(h,id,msg,w,l,FILE_JUMP,'L'))
        return msg==WM_GETDLGCODE?DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l):0;
    if(id==LOG_FILES || id==PR_FILE_ACTIONS) {
        auto view=reinterpret_cast<PullPreview*>(GetWindowLongPtrW(h,DWLP_USER));
        if(view && view->fileInput(h,id,msg,w,l))
            return msg==WM_GETDLGCODE?DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l):0;
    }
    if(id==SYNC_INCOMING || id==SYNC_OUTGOING) {
        if(msg==WM_CHAR && w==VK_RETURN)return 0;
        if((msg==WM_GETDLGCODE || msg==WM_KEYDOWN) && (w==VK_LEFT || w==VK_RIGHT || w==VK_RETURN)) {
            if(msg==WM_GETDLGCODE)return DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l);
            int target=w==VK_RETURN?id:id==SYNC_INCOMING?SYNC_OUTGOING:SYNC_INCOMING;
            SetFocus(GetDlgItem(h,target));send(h,target,BM_CLICK);return 0;
        }
    }
    if(id==PATCH_VIEW || (id>=REVIEW_PREV && id<=REVIEW_CLOSE)) {
        auto view=reinterpret_cast<PullPreview*>(GetWindowLongPtrW(h,DWLP_USER));
        if(view && !view->verifying && view->patch.reviewKey(h,item,msg,w,l))
            return msg==WM_GETDLGCODE?DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l):0;
    }
    if((id==DIFF_NOTICE || id==DIFF_CONTEXT) && PatchView::noticeKey(item,msg,w,l))
        return msg==WM_GETDLGCODE?DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l):0;
    if(id==PATCH_VIEW) {
        auto view=reinterpret_cast<PullPreview*>(GetWindowLongPtrW(h,DWLP_USER));
        if(view && view->patch.transition.handle(item,msg,w))return TRUE;
        if(view && view->patch.contextInput(h,item,msg,w,l))
            return msg==WM_GETDLGCODE?DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l):0;
    }
    if(id==DIFF_QUERY && (msg==WM_SETFOCUS || msg==WM_KILLFOCUS)) {
        auto rect=inputBounds(h,item);InflateRect(&rect,2,2);
        InvalidateRect(h,&rect,TRUE);
    }
    if(id==DIFF_QUERY && msg==WM_CHAR && (w==VK_RETURN || w==VK_ESCAPE || w==6))return 0;
    if((msg==WM_KEYDOWN || msg==WM_GETDLGCODE) && IsWindowVisible(GetDlgItem(h,PATCH_VIEW))) {
        bool open=IsWindowVisible(GetDlgItem(h,DIFF_QUERY));
        int cmd=0;
        if(w=='F' && GetKeyState(VK_CONTROL)<0 && GetKeyState(VK_SHIFT)>=0)cmd=DIFF_FIND;
        if(w==VK_F3 || (id==DIFF_QUERY && w==VK_RETURN))
            cmd=!open?DIFF_FIND:GetKeyState(VK_SHIFT)<0?DIFF_PREV:DIFF_NEXT;
        if(open && w==VK_ESCAPE)cmd=DIFF_CLOSE;
        if(cmd) {
            if(msg==WM_GETDLGCODE)return DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l);
            SendMessageW(h,WM_COMMAND,cmd,0);
            return 0;
        }
    }
    auto result=DefSubclassProc(item,msg,w,l);
    if(id==PATCH_VIEW && msg==LB_SETCURSEL) {
        auto view=reinterpret_cast<PullPreview*>(GetWindowLongPtrW(h,DWLP_USER));
        if(view)view->patch.updateReview(h);
    }
    if(id==PATCH_VIEW && (msg==WM_HSCROLL || msg==WM_MOUSEHWHEEL))InvalidateRect(item,nullptr,FALSE);
    return result;
}
INT_PTR CALLBACK previewProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    auto view=reinterpret_cast<PullPreview*>(GetWindowLongPtrW(h,DWLP_USER));
    if(msg==WM_MEASUREITEM && (w==LOG_FILES || w==PATCH_VIEW)) {
        reinterpret_cast<MEASUREITEMSTRUCT*>(l)->itemHeight=px(h,w==LOG_FILES?29:19);return TRUE;
    }
    if(msg==WM_INITDIALOG) {
        view=reinterpret_cast<PullPreview*>(l);SetWindowLongPtrW(h,DWLP_USER,l);
        styleDialog(h);
        view->headerTip.init(h);
        for(HWND child=GetWindow(h,GW_CHILD);child;child=GetWindow(child,GW_HWNDNEXT)) {
            SetWindowLongPtrW(child,GWL_STYLE,GetWindowLongPtrW(child,GWL_STYLE)|WS_CLIPSIBLINGS);
            SetWindowSubclass(child,previewKeys,4,0);
        }
        send(h,DIFF_QUERY,WM_SETFONT,(WPARAM)bodyFont,TRUE);
        send(h,DIFF_COUNT,WM_SETFONT,(WPARAM)smallFont,TRUE);
        send(h,DIFF_QUERY,EM_SETCUEBANNER,TRUE,(LPARAM)L"在差异中查找");
        SetWindowSubclass(GetDlgItem(h,DIFF_QUERY),darkCue,1,0);
        send(h,INFO,WM_SETFONT,(WPARAM)compactBold,TRUE);
        if(view->syncing) {
            SetWindowTextW(h,L"预览同步文件");set(h,PR_REFRESH,L"刷新本地");set(h,IDCANCEL,L"关闭");
        }
        for(int id:{PR_BASE,PR_REFRESH,IDOK,IDCANCEL,PR_FOOTNOTE,SYNC_INCOMING,SYNC_OUTGOING})
            send(h,id,WM_SETFONT,(WPARAM)compactFont,TRUE);
        RECT owner{};GetWindowRect(GetParent(h),&owner);
        auto u=[&](int n){return px(h,n);};
        MONITORINFO monitor{sizeof monitor};
        GetMonitorInfoW(MonitorFromWindow(h,MONITOR_DEFAULTTONEAREST),&monitor);
        auto work=monitor.rcWork;
        int width=std::min<int>(work.right-work.left,std::max<int>(u(710),owner.right-owner.left-u(64)));
        int height=std::min<int>(work.bottom-work.top,std::max<int>(u(420),owner.bottom-owner.top-u(64)));
        int x=std::clamp<int>((owner.left+owner.right-width)/2,work.left,work.right-width);
        int y=std::clamp<int>((owner.top+owner.bottom-height)/2,work.top,work.bottom-height);
        SetWindowPos(h,nullptr,x,y,width,height,SWP_NOZORDER);
        if(!SetTimer(h,1,60,nullptr)){EndDialog(h,IDCANCEL);return TRUE;}
        if(view->base.empty()) {
            view->message=view->targets.empty()?L"没有可选的远程目标分支":L"请选择要合入的目标分支";
            set(h,INFO,L"将使用本地记录的 origin 分支进行比较。");view->layout(h);
        } else view->request(h,true);
        SetFocus(GetDlgItem(h,view->syncing?(view->incoming?SYNC_INCOMING:SYNC_OUTGOING):view->targets.empty()?IDCANCEL:PR_BASE));return FALSE;
    }
    if(!view)return FALSE;
    view->options.outside(h,msg,w,l);
    if(view->resizeInput(h,msg,w,l))return TRUE;
    if(msg==WM_ACTIVATE && LOWORD(w)==WA_INACTIVE)view->headerTip.clear();
    if(msg==WM_CONTEXTMENU && HWND(w)==GetDlgItem(h,DIFF_COPY)) {
        view->headerAction(h,true,l);return TRUE;
    }
    if(msg==WM_CONTEXTMENU && HWND(w)==GetDlgItem(h,LOG_FILES)) {
        view->showFileActions(h,l,false);return TRUE;
    }
    if(msg==WM_GETMINMAXINFO) {
        auto bounds=reinterpret_cast<MINMAXINFO*>(l);
        bounds->ptMinTrackSize={px(h,670),px(h,375)};return TRUE;
    }
    if(msg==WM_LBUTTONDOWN && IsWindowVisible(GetDlgItem(h,DIFF_QUERY))) {
        auto field=GetDlgItem(h,DIFF_QUERY);
        auto rect=inputBounds(h,field);
        if(PtInRect(&rect,POINT{short(LOWORD(l)),short(HIWORD(l))})){SetFocus(field);return TRUE;}
    }
    if(msg==WM_SIZE && w!=SIZE_MINIMIZED){view->layout(h);return TRUE;}
    if(msg==WM_ERASEBKGND || msg==WM_PRINTCLIENT){view->paint(h,HDC(w));return TRUE;}
    if(msg==WM_DRAWITEM) {
        const auto& item=*reinterpret_cast<DRAWITEMSTRUCT*>(l);
        if(diffSearchButton(h,item))return TRUE;
        if(w==FILE_JUMP || w==PR_FILE_ACTIONS)fileJumpButton(h,item);
        else if(w==DIFF_OPTIONS)diffButton(h,item,view->ignore,canvas);
        else if(w==DIFF_COPY)view->header.draw(h,item);
        else if(w==LOG_FILES)localRow(h,item,&view->files);
        else if(w==PATCH_VIEW)view->patch.draw(h,item);
        else if(w==DIFF_NOTICE)view->patch.drawNotice(h,item);
        else if(w==BINARY_VIEW)view->pictures.binary.draw(h,item);
        else if(w==MODULE_VIEW)view->pictures.module.draw(h,item);
        else if(w==MOVE_VIEW)drawMove(h,item,view->files);
        else if(w==PIC_VIEW)paintPictures(h,item,view->pictures);
        else return FALSE;
        return TRUE;
    }
    if(msg==WM_CLOSE){EndDialog(h,IDCANCEL);return TRUE;}
    if(msg==WM_TIMER && w==1){view->poll(h);view->patch.transition.tick(h);return TRUE;}
    if(msg!=WM_COMMAND)return FALSE;
    if(LOWORD(w)==PATCH_VIEW && HIWORD(w)==LBN_SELCHANGE){view->patch.updateReview(h);return TRUE;}
    if(view->verifying && LOWORD(w)>=DIFF_REVIEW && LOWORD(w)<=REVIEW_CLOSE)return TRUE;
    if(IsWindowVisible(GetDlgItem(h,PATCH_VIEW)) &&
       view->patch.searchCommand(h,LOWORD(w),HIWORD(w),[&]{view->layout(h);}))return TRUE;
    switch(LOWORD(w)) {
        case DIFF_NOTICE:
            if(HIWORD(w)==BN_CLICKED)view->patch.nextDirection(h,GetKeyState(VK_SHIFT)<0);
            return TRUE;
        case BINARY_COPY:
            if(!view->verifying)view->pictures.binary.command(h,BINARY_COPY,INFO);
            return TRUE;
        case MODULE_BEFORE:case MODULE_AFTER:case MODULE_WEB:
            view->pictures.module.command(h,LOWORD(w),INFO);return TRUE;
        case FILE_COPY_FULL:
            if(HWND(l)==GetDlgItem(h,DIFF_COPY))view->headerAction(h,false,-1,true);
            return TRUE;
        case DIFF_COPY:
            if(HIWORD(w)==BN_CLICKED)view->headerAction(h,false,-1);
            return TRUE;
        case PR_FILE_ACTIONS:view->showFileActions(h,-1,true);return TRUE;
        case FILE_JUMP:
            if(!view->verifying)jumpToFile(h,view->files);
            return TRUE;
        case PR_BASE:view->choose(h);return TRUE;
        case PR_REFRESH:view->reviewedTip.clear();view->request(h,true);return TRUE;
        case SYNC_INCOMING:case SYNC_OUTGOING:
            if(view->syncing && view->incoming!=(LOWORD(w)==SYNC_INCOMING)) {
                view->incoming=!view->incoming;view->request(h,true);
            }
            return TRUE;
        case LOG_FILES:
            if(HIWORD(w)==LBN_SELCHANGE && !view->verifying) {
                int i=int(send(h,LOG_FILES,LB_GETCURSEL));
                if(i!=view->index && size_t(i)<view->files.size()) {
                    view->index=i;view->request(h,false);
                }
            }
            return TRUE;
        case DIFF_OPTIONS:
            view->options.toggle(h,view->patch,view->ignore,false);return TRUE;
        case DIFF_SYNTAX:
            view->patch.toggleColors(h);
            view->options.sync(view->patch.split(),view->ignore,view->patch.highlightCode);
            return TRUE;
        case DIFF_UNIFIED:case DIFF_SPLIT:
            if(view->patch.sideBySide!=(LOWORD(w)==DIFF_SPLIT)) {
                view->patch.sideBySide=LOWORD(w)==DIFF_SPLIT;
                view->patch.arrangeRows(h,true);view->layout(h);
            }
            return TRUE;
        case DIFF_SPACE:
            if(!view->files.empty() && !view->verifying) {
                view->ignore=!view->ignore;
                if(!view->syncing) {
                    localView.filters[prefs::pullDiff]=view->ignore;
                    view->options.remember(prefs::pullDiff);
                }
                view->request(h,false);
            }
            return TRUE;
        case IDOK:
            if(view->syncing) {
                if(view->syncCommand())EndDialog(h,IDOK);
            } else if(view->upstream && !view->task.valid() && !pullCompareUrl().empty())EndDialog(h,PULL_COMPARE);
            else if(view->canCreate())view->request(h,false,true);
            return TRUE;
        case IDCANCEL:
            if(view->dragging){view->finishResize(h,false);return TRUE;}
            if(!l && view->patch.finding() && IsWindowVisible(GetDlgItem(h,DIFF_QUERY))) {
                SendMessageW(h,WM_COMMAND,DIFF_CLOSE,0);return TRUE;
            }
            EndDialog(h,IDCANCEL);return TRUE;
    }
    return FALSE;
}
void previewSync(HWND h) {
    if(!canPreviewSync() || desktop.task.valid()){set(h,STATUS,L"请先抓取 origin，确认有待同步的提交");return;}
    PullPreview view(true);
    auto answer=DialogBoxParamW(app,MAKEINTRESOURCEW(PR_PREVIEW_DIALOG),h,previewProc,(LPARAM)&view);
    if(view.task.valid()) {
        desktop.operation="discardPreview";desktop.task=std::move(view.task);desktop.controls(h);return;
    }
    if(answer!=IDOK || !canPreviewSync() || desktop.task.valid() || recentOwner()!=view.owner ||
       desktop.path!=view.folder || desktop.version!=view.version || desktop.syncBranch()!=view.source ||
       desktop.origin.value("repo","")!=view.repo)return;
    int command=view.syncCommand();
    if(command==GIT_PULL || command==GIT_PUSH)desktop.sync(h,command,view.reviewedTip);
    else if(command)desktop.compareHistory(h,"origin/"+view.source,view.incoming,true);
}
void previewPull(HWND h) {
    if(!canPreviewPull()){set(h,STATUS,L"请先打开有 GitHub HTTPS origin 的本地分支");return;}
    PullPreview view;
    auto answer=DialogBoxParamW(app,MAKEINTRESOURCEW(PR_PREVIEW_DIALOG),h,previewProc,(LPARAM)&view);
    if(view.task.valid()) {
        desktop.operation="discardPreview";desktop.task=std::move(view.task);desktop.controls(h);
    }
    if(answer==PULL_COMPARE && desktop.path==view.folder && desktop.version==view.version &&
       desktop.origin.value("repo","")==view.repo && desktop.forkParent().is_object())SendMessageW(h,WM_COMMAND,PULL_COMPARE,0);
    if(answer==IDOK && !view.url.empty() && desktop.path==view.folder && desktop.version==view.version &&
       desktop.origin.value("repo","")==view.repo)browser(h,view.url);
}
