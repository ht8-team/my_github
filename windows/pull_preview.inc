// Preview a proposed PR without checking out its destination. Neither the
// working copy nor the selected account is passed to the comparison renderer.
bool canPreviewPull() {
    return !desktop.syncBranch().empty() && desktop.origin.contains("repo") && desktop.version.is_object() &&
        desktop.branchTips.contains(desktop.version.value("branch",""));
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
    bool ignore=localView.filters[prefs::pullDiff],verifying=false,upstream=desktop.forkParent().is_object();
    std::wstring message;
    PullPreview() {
        patch.independent=true;patch.sideBySide=localView.splitDiff;
        for(const auto& item:desktop.trackingNames) {
            auto name=item.get<std::string>();
            if(!name.starts_with("origin/"))continue;
            name.erase(0,7);
            if(name==source || name=="HEAD")continue;
            targets.push_back(name);
            if(name==desktop.defaultBranch)base=name;
        }
    }
    int split(HWND h,int width) const {return std::clamp(width/4,px(h,184),px(h,290));}
    bool canCreate() const {
        return !upstream && !task.valid() && !pending.is_object() && summary.value("synced",false) && summary.value("commits",0)>0;
    }
    void layout(HWND h) {
        auto u=[&](int n){return px(h,n);};
        RECT r{};GetClientRect(h,&r);
        int width=r.right,bottom=r.bottom-u(58),middle=split(h,width),top=u(124);
        bool content=!files.empty(),picture=content && pictures.pair.ready();
        bool code=content && !picture && !pictures.module.ready();
        auto place=[&](int id,int x,int y,int w,int height,bool visible=true) {
            auto item=GetDlgItem(h,id);
            if(visible)MoveWindow(item,x,y,std::max(1,w),std::max(1,height),TRUE);
            ShowWindow(item,visible?SW_SHOWNA:SW_HIDE);
        };
        place(PR_BASE,u(99),u(46),std::min(u(225),width/3),u(28));
        place(PR_REFRESH,width-u(78),u(12),u(60),u(26));
        place(LOG_FILES,u(12),top,middle-u(12),bottom-top,content);
        if(!code || verifying)options.close(false);
        int gear=u(diffButtonWidth(ignore));
        place(DIFF_OPTIONS,width-u(18)-gear,u(93),gear,u(24),code);
        int codeTop=top;
        if(code && patch.finding())codeTop=placeDiffSearch(h,middle+1,top,width-u(12));
        else hideDiffSearch(h);
        place(PATCH_VIEW,middle+1,codeTop,width-middle-u(13),bottom-codeTop,code);
        pictures.module.layout(h,middle+1,top,content?width-middle-u(13):0,bottom-top,false);
        place(PIC_VIEW,middle+1,top,width-middle-u(13),bottom-top,content && picture);
        place(INFO,u(42),bottom+u(10),width-u(294),u(19));
        place(PR_FOOTNOTE,u(42),bottom+u(30),width-u(294),u(19));
        place(IDOK,width-u(237),bottom+u(14),u(137),u(30));
        place(IDCANCEL,width-u(92),bottom+u(14),u(75),u(30));
        if(upstream)set(h,IDOK,L"在 GitHub 比较上游");
        enabled(h,IDOK,upstream?!task.valid() && !pullCompareUrl().empty():canCreate());enabled(h,PR_BASE,!targets.empty() && !verifying);
        enabled(h,PR_REFRESH,!base.empty() && !verifying);
        enabled(h,LOG_FILES,!verifying);enabled(h,DIFF_OPTIONS,!verifying);
        set(h,DIFF_OPTIONS,ignore?L"差异选项，已隐藏空白变更":L"差异选项");
        if(options.open())options.sync(patch.split(),ignore);
        set(h,PR_BASE,base.empty()?L"选择目标分支  ▾":wide(base)+L"    ▾");
        patch.extent(h);
        InvalidateRect(h,nullptr,TRUE);
    }
    void paint(HWND h,HDC dc) const {
        auto u=[&](int n){return px(h,n);};
        RECT r{};GetClientRect(h,&r);fill(dc,r,surface);
        int w=r.right,end=r.bottom-u(58),edge=split(h,w);
        glyph(dc,PICKER_PULLS,u(17),u(15),u(19),accent);
        label(dc,{u(45),u(7),w-u(85),u(41)},(upstream?L"比较 origin 分支    ·    ":L"预览拉取请求    ·    ")+wide(repo),heading,ink);
        bool ready=summary.contains("commits");
        auto count=displayCount(summary.value("commits",0));
        label(dc,{u(17),u(43),u(97),u(76)},ready?count+L" 个提交":L"目标分支",compactFont,muted);
        int left=u(110)+std::min(u(225),w/3);
        int right=lineCounts(h,dc,{left+u(95),u(43),w-u(19),u(76)},summary.value("totals",Json(nullptr)));
        label(dc,{left,u(43),right,u(76)},L"←   "+wide(source),compactBold,accent);
        if(!files.empty()) {
            fill(dc,{u(11),u(86),w-u(11),end+1},border());
            fill(dc,{u(12),u(87),w-u(12),u(123)},canvas);
            fill(dc,{edge,u(87),edge+1,end},border());
            label(dc,{u(15),u(87),edge-u(4),u(123)},displayCount(files.size())+L" 个变更文件",compactBold,ink,DT_CENTER);
            if(IsWindowVisible(GetDlgItem(h,DIFF_QUERY))) {
                fill(dc,{edge+1,u(124),w-u(12),u(124)+u(33)},surface);
                drawDiffSearch(h,dc);
            }
            int limit=w-u(pictures.pair.ready() || pictures.module.ready()?22:26+diffButtonWidth(ignore));
            int stop=lineCounts(h,dc,{edge+u(123),u(87),limit,u(123)},stats);
            if(size_t(index)<files.size())pathLabel(dc,{edge+u(10),u(87),stop,u(123)},
                wide(files.at(index).value("title","")),ink,muted,compactBold);
        } else {
            int y=(end+u(86))/2;
            glyph(dc,PICKER_PULLS,(w-u(40))/2,y-u(63),u(40),muted);
            label(dc,{u(12),y-u(12),w-u(12),y+u(18)},message,heading,ink,DT_CENTER);
            label(dc,{u(12),y+u(22),w-u(12),y+u(48)},targets.empty()?L"请先抓取 origin，再选择目标分支。":
                L"只比较已提交的内容，不包含暂存区和工作目录。",compactFont,muted,DT_CENTER);
            fill(dc,{0,end,w,end+1},border());
        }
        auto merge=summary.value("merge","");
        checkIcon(dc,u(17),end+u(12),u(16),task.valid()?"pending":merge=="clean"?"success":
            merge=="conflict"?"failure":"unknown");
    }
    void request(HWND h,bool reset,bool verify=false) {
        if(base.empty() || verifying)return;
        verifying=verify;
        if(reset) {
            summary=Json::object();files=Json::array();index=0;
            send(h,LOG_FILES,LB_RESETCONTENT);
        }
        if(!verify) {
            pictures.pair={};pictures.module.data=nullptr;stats=Json::object();
            patch.load(h,reset?"":"正在读取文件差异…");
        }
        pending={{"op","pullPreview"},{"originBranch",source},{"version",version},{"base",base},{"repo",repo},
                 {"fileIndex",index},{"summary",reset},{"ignoreWhitespace",ignore},{"verifyOnly",verify}};
        if(!reset)pending["baseTip"]=summary.at("baseTip");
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
            summary=Json::object();files=Json::array();
            message=wide(data.value("error","无法比较分支"));set(h,INFO,message);
            send(h,LOG_FILES,LB_RESETCONTENT);layout(h);return;
        }
        if(verify) {
            url=data.at("url").get<std::string>();
            EndDialog(h,IDOK);return;
        }
        if(data.contains("merge")) {
            files=std::move(data["files"]);
            summary={{"baseTip",data.at("baseTip")},{"merge",data.at("merge")},{"commits",data.at("commits")},
                     {"totals",data.at("totals")},{"common",data.at("common")}};
            send(h,LOG_FILES,WM_SETREDRAW,FALSE);send(h,LOG_FILES,LB_RESETCONTENT);
            for(const auto& file:files) {
                auto title=wide(file.value("title",""));
                send(h,LOG_FILES,LB_ADDSTRING,0,(LPARAM)title.c_str());
            }
            if(!files.empty())send(h,LOG_FILES,LB_SETCURSEL,index);
            send(h,LOG_FILES,WM_SETREDRAW,TRUE);
            InvalidateRect(GetDlgItem(h,LOG_FILES),nullptr,TRUE);
        }
        summary["synced"]=data.at("synced");
        stats={{"added",data.value("added",0)},{"removed",data.value("removed",0)}};
        pictures.module.data=data.value("module",Json(nullptr));
        pictures.pair=std::move(result.pictures);
        InvalidateRect(GetDlgItem(h,PIC_VIEW),nullptr,FALSE);
        patch.load(h,data.value("text",""),0,Json::array(),size_t(index)<files.size()?files.at(index).value("title",""):"",false,result.context);
        auto merge=summary.value("merge","");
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
    if((GetWindowLongPtrW(item,GWL_STYLE)&BS_TYPEMASK)==BS_OWNERDRAW && trackButtonHover(item,msg))return TRUE;
    if(id==PATCH_VIEW) {
        auto view=reinterpret_cast<PullPreview*>(GetWindowLongPtrW(h,DWLP_USER));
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
        for(HWND child=GetWindow(h,GW_CHILD);child;child=GetWindow(child,GW_HWNDNEXT)) {
            SetWindowLongPtrW(child,GWL_STYLE,GetWindowLongPtrW(child,GWL_STYLE)|WS_CLIPSIBLINGS);
            SetWindowSubclass(child,previewKeys,4,0);
        }
        send(h,DIFF_QUERY,WM_SETFONT,(WPARAM)bodyFont,TRUE);
        send(h,DIFF_COUNT,WM_SETFONT,(WPARAM)smallFont,TRUE);
        send(h,DIFF_QUERY,EM_SETCUEBANNER,TRUE,(LPARAM)L"在差异中查找");
        SetWindowSubclass(GetDlgItem(h,DIFF_QUERY),darkCue,1,0);
        send(h,INFO,WM_SETFONT,(WPARAM)compactBold,TRUE);
        for(int id:{PR_BASE,PR_REFRESH,IDOK,IDCANCEL,PR_FOOTNOTE})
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
        SetFocus(GetDlgItem(h,view->targets.empty()?IDCANCEL:PR_BASE));return FALSE;
    }
    if(!view)return FALSE;
    view->options.outside(h,msg,w,l);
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
        if(w==DIFF_OPTIONS)diffButton(h,item,view->ignore,canvas);
        else if(w==LOG_FILES)localRow(h,item,&view->files);
        else if(w==PATCH_VIEW)view->patch.draw(h,item);
        else if(w==MODULE_VIEW)view->pictures.module.draw(h,item);
        else if(w==PIC_VIEW)paintPictures(h,item,view->pictures);
        else return FALSE;
        return TRUE;
    }
    if(msg==WM_CLOSE){EndDialog(h,IDCANCEL);return TRUE;}
    if(msg==WM_TIMER && w==1){view->poll(h);return TRUE;}
    if(msg!=WM_COMMAND)return FALSE;
    if(IsWindowVisible(GetDlgItem(h,PATCH_VIEW)) &&
       view->patch.searchCommand(h,LOWORD(w),HIWORD(w),[&]{view->layout(h);}))return TRUE;
    switch(LOWORD(w)) {
        case MODULE_BEFORE:case MODULE_AFTER:case MODULE_WEB:
            view->pictures.module.command(h,LOWORD(w),INFO);return TRUE;
        case PR_BASE:view->choose(h);return TRUE;
        case PR_REFRESH:view->request(h,true);return TRUE;
        case LOG_FILES:
            if(HIWORD(w)==LBN_SELCHANGE && !view->verifying) {
                int i=int(send(h,LOG_FILES,LB_GETCURSEL));
                if(i!=view->index && size_t(i)<view->files.size()) {
                    view->index=i;view->request(h,false);
                }
            }
            return TRUE;
        case DIFF_OPTIONS:
            view->options.toggle(h,view->patch.split(),view->ignore,false);return TRUE;
        case DIFF_UNIFIED:case DIFF_SPLIT:
            if(view->patch.sideBySide!=(LOWORD(w)==DIFF_SPLIT)) {
                view->patch.sideBySide=LOWORD(w)==DIFF_SPLIT;
                view->patch.arrangeRows(h,true);view->layout(h);
            }
            return TRUE;
        case DIFF_SPACE:
            if(!view->files.empty() && !view->verifying) {
                view->ignore=!view->ignore;
                localView.filters[prefs::pullDiff]=view->ignore;
                view->options.remember(prefs::pullDiff);
                view->request(h,false);
            }
            return TRUE;
        case IDOK:
            if(view->upstream && !view->task.valid() && !pullCompareUrl().empty())EndDialog(h,PULL_COMPARE);
            else if(view->canCreate())view->request(h,false,true);
            return TRUE;
        case IDCANCEL:
            if(!l && view->patch.finding() && IsWindowVisible(GetDlgItem(h,DIFF_QUERY))) {
                SendMessageW(h,WM_COMMAND,DIFF_CLOSE,0);return TRUE;
            }
            EndDialog(h,IDCANCEL);return TRUE;
    }
    return FALSE;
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
