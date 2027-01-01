// Keep the full set of conflicted and staged paths independent of the user's
// Changes filter. A list position is never sent to Git as a file identifier.
struct MergeOverview {
    std::vector<int> sources;
    int selectedRow=-1;
    Json abortRequest;
    std::string root=desktop.path,owner=recentOwner();
    Json version=desktop.version,merge=localView.mergeState,checkout=desktop.checkout;

    bool picking() const {return merge.value("externalPick",false);}
    bool external() const {return picking() || merge.value("externalRebase",false);}
    const Json& step() const {return merge.at(picking()?"pickState":"rebaseState");}
    bool hasQueue() const {return external() && (!picking() || step().value("sequence",false));}
    bool emptyPick() const {return picking() && sources.empty();}
    std::wstring continueCommand() const {return picking()?L"git cherry-pick --continue":L"git rebase --continue";}
    bool current() const {
        return localView.canContinue() && !desktop.task.valid() && root==desktop.path && checkout==desktop.checkout &&
            owner==recentOwner() && desktop.version==version && localView.mergeState==merge;
    }
    bool confirmAbort(HWND h) {
        if(!current() || external())return false;
        DiscardForm form;
        form.aborting=true;
        form.query={{"op","abortMergePreview"},{"version",version},{"owner",owner},{"recovery",recoveryFolder()},
            {"mergeHead",merge.at("head")},{"originalMessage",merge.at("message")}};
        if(DialogBoxParamW(app,MAKEINTRESOURCEW(MERGE_ABORT_DIALOG),h,DiscardForm::proc,(LPARAM)&form)!=IDOK ||
           !current())return false;
        abortRequest=std::move(form.query);
        abortRequest["op"]="abortMerge";abortRequest["confirmed"]=true;
        return true;
    }
    void update(HWND h) {
        int pos=int(send(h,MERGE_FILES,LB_GETCURSEL));
        selectedRow=size_t(pos)<sources.size()?sources[pos]:-1;
        bool conflict=selectedRow>=0 && rows.at(selectedRow).value("conflict",false);
        bool ready=!localView.remaining();
        enabled(h,FILE_EDITOR,selectedRow>=0 && fileTarget(ITEMS,selectedRow,true).available());
        if(emptyPick()) {
            set(h,INFO,L"本步没有暂存差异。请在原工具中核对是否跳过或保留空提交。");
            ShowWindow(GetDlgItem(h,MERGE_FILES),SW_HIDE);
            ShowWindow(GetDlgItem(h,IDOK),SW_HIDE);
            ShowWindow(GetDlgItem(h,FILE_EDITOR),SW_HIDE);
            return;
        }
        if(ready && external()) {
            set(h,IDOK,L"复制命令");
            set(h,INFO,L"核对暂存内容后，在仓库终端运行 "+continueCommand());
            return;
        }
        set(h,IDOK,ready?L"继续合并…":conflict?L"解决冲突…":L"查看差异");
        enabled(h,IDOK,ready || selectedRow>=0);
        set(h,INFO,sources.empty()?L"与当前提交的文件一致，仍可创建合并提交。":
            ready?L"双击可查看暂存差异。继续合并时保留未暂存的修改。":
            conflict?L"编辑后保存并暂存，或在外部编辑器中处理后返回。":L"该文件已暂存。请先解决剩余冲突。");
    }
    static std::wstring state(const Json& row) {
        return row.value("conflict",false)?wide(row.value("detail","冲突")):L"已暂存  ·  "+wide(row.value("kind",""));
    }
    static void draw(HWND h,const DRAWITEMSTRUCT& d,const Json& row) {
        auto dc=d.hDC;auto r=d.rcItem;
        auto u=[&](int v){return px(h,v);};
        bool picked=(d.itemState&ODS_SELECTED)!=0,focused=picked && GetFocus()==d.hwndItem;
        bool conflict=row.value("conflict",false);
        auto secondary=focused?white:muted;
        fill(dc,r,focused?blue:picked?highlight:surface);
        fileStatus(h,dc,u(19),(r.top+r.bottom)/2,row.value("kind",""),focused);
        pathLabel(dc,{u(46),r.top,r.right-u(158),r.bottom},wide(row.value("path","")),
            focused?white:ink,secondary,compactFont);
        auto tone=conflict?(dark?RGB(255,183,86):RGB(146,84,0)):muted;
        label(dc,{r.right-u(152),r.top,r.right-u(20),r.bottom},state(row),compactFont,focused?white:tone,DT_RIGHT);
        if(!focused)fill(dc,{0,r.bottom-1,r.right,r.bottom},border());
    }
    static INT_PTR CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l) {
        if(msg==WM_MEASUREITEM && w==MERGE_FILES) {
            reinterpret_cast<MEASUREITEMSTRUCT*>(l)->itemHeight=px(h,36);return TRUE;
        }
        auto self=reinterpret_cast<MergeOverview*>(GetWindowLongPtrW(h,DWLP_USER));
        if(msg==WM_INITDIALOG) {
            self=reinterpret_cast<MergeOverview*>(l);SetWindowLongPtrW(h,DWLP_USER,l);
            for(size_t i=0;i<rows.size();++i)if(rows.at(i).value("conflict",false) || rows.at(i).value("staged",false))
                self->sources.push_back(int(i));
            fitDialogRows(h,MERGE_FILES,std::max(size_t(1),self->sources.size()));
            styleDialog(h);
            send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
            send(h,INFO,WM_SETFONT,(WPARAM)compactFont,TRUE);
            auto count=localView.remaining();
            set(h,HEADING,L"合并到  "+wide(self->version.value("branch","")));
            set(h,ROUTE_TITLE,L"当前  "+wide(self->version.value("head","").substr(0,8))+
                L"    ·    来源  "+wide(self->merge.value("head","").substr(0,8)));
            set(h,MERGE_NOTE,(count?std::to_wstring(count)+L" 个文件待解决":std::wstring(L"没有待解决的冲突"))+
                L"    ·    "+std::to_wstring(desktop.staged)+L" 项已暂存");
            if(self->external()) {
                const auto& step=self->step();
                SetWindowTextW(h,localView.overviewTitle());
                if(self->hasQueue())fitConflictLabel(h,HEADING,QUEUE_OPEN);
                if(self->picking())set(h,QUEUE_OPEN,L"拣选队列…");
                set(h,HEADING,localView.operationProgress()+L"    ·    "+wide(step.value("branch","")));
                set(h,ROUTE_TITLE,(self->picking()?L"拣选  ":L"重放  ")+wide(step.value("source","").substr(0,8))+L"    "+wide(step.value("title","")));
                auto target=self->picking()?L"当前  "+wide(step.value("head","").substr(0,8)):L"基底  "+wide(step.value("onto","").substr(0,8));
                set(h,MERGE_NOTE,target+L"    ·    "+
                    std::to_wstring(count)+L" 个冲突    ·    "+std::to_wstring(desktop.staged)+L" 项已暂存");
                ShowWindow(GetDlgItem(h,MERGE_ABORT),SW_HIDE);
                ShowWindow(GetDlgItem(h,TOOL_SHELL),SW_SHOW);
            }
            int initial=0;
            for(auto i:self->sources) {
                auto& row=rows.at(i);
                auto accessible=wide(row.value("path",""))+L"   "+state(row);
                auto added=send(h,MERGE_FILES,LB_ADDSTRING,0,(LPARAM)accessible.c_str());
                if(added<0){EndDialog(h,IDCANCEL);return TRUE;}
                if(i==desktop.cursor && (!count || row.value("conflict",false)))initial=int(added);
            }
            send(h,MERGE_FILES,LB_SETCURSEL,initial);
            self->update(h);
            SetFocus(GetDlgItem(h,self->emptyPick()?TOOL_SHELL:self->sources.empty()?IDCANCEL:MERGE_FILES));return FALSE;
        }
        if(msg==WM_DRAWITEM) {
            if(w!=MERGE_FILES)return repositoryDivider(w,l);
            auto& d=*reinterpret_cast<const DRAWITEMSTRUCT*>(l);
            if(self && d.itemID<self->sources.size())draw(h,d,rows.at(self->sources[d.itemID]));
            return TRUE;
        }
        if(msg!=WM_COMMAND || !self)return FALSE;
        int id=LOWORD(w);
        if(id==IDCANCEL){EndDialog(h,id);return TRUE;}
        if(self->external()) {
            if(id==QUEUE_OPEN && self->hasQueue() && self->current()) {
                RebaseQueue::external(self->root,self->version,self->step(),self->checkout).open(h);
                return TRUE;
            }
            if(id==TOOL_SHELL && self->current()){EndDialog(h,TOOL_SHELL);return TRUE;}
            if(id==IDOK && !localView.remaining()) {
                if(!self->emptyPick() && self->current())set(h,INFO,Reader::copyUnicode(h,self->continueCommand())?
                    L"已复制 "+self->continueCommand()+L"。请在仓库终端中核对后执行。":L"无法复制命令，请重试。");
                return TRUE;
            }
        }
        if(id==MERGE_ABORT) {
            if(self->confirmAbort(h))EndDialog(h,MERGE_ABORT);
            return TRUE;
        }
        if(id==MERGE_FILES && HIWORD(w)==LBN_SELCHANGE){self->update(h);return TRUE;}
        bool open=id==MERGE_FILES && HIWORD(w)==LBN_DBLCLK;
        if(id!=IDOK && id!=FILE_EDITOR && !open)return FALSE;
        if(!open && !IsWindowEnabled(GetDlgItem(h,id)))return TRUE;
        if(id==FILE_EDITOR)EndDialog(h,FILE_EDITOR);
        else if(!open && !localView.remaining())EndDialog(h,LOCAL_COMMIT);
        else if(self->selectedRow>=0)EndDialog(h,rows.at(self->selectedRow).value("conflict",false)?LOCAL_STAGE:MERGE_FILES);
        return TRUE;
    }
};

void showMergeOverview(HWND h,int command) {
    if(!localView.canContinue())return;
    if(desktop.task.valid()) {
        if(desktop.operation=="diff")desktop.deferred=command;
        return;
    }
    MergeOverview form;
    auto answer=command==MERGE_ABORT?(form.confirmAbort(h)?MERGE_ABORT:IDCANCEL):
        DialogBoxParamW(app,MAKEINTRESOURCEW(MERGE_OVERVIEW_DIALOG),h,MergeOverview::proc,(LPARAM)&form);
    if(!form.current() || answer==IDCANCEL)return;
    int row=form.selectedRow;
    if(answer==TOOL_SHELL && form.external())openWorkspaceTool(h,TOOL_SHELL,form.root);
    else if(answer==MERGE_ABORT)desktop.start(h,std::move(form.abortRequest));
    else if(answer==LOCAL_COMMIT)desktop.resumeMerge(h,false);
    else if(size_t(row)<rows.size()) {
        if(answer==FILE_EDITOR)fileTarget(ITEMS,row,true).perform(h,FILE_EDITOR);
        else if(answer==LOCAL_STAGE)desktop.start(h,{{"op","mergeFilePreview"},{"version",form.version},
            {"mergeHead",form.merge.at("head")},{"path",rows.at(row).at("path")}});
        else if(answer==MERGE_FILES) {
            changeList.clear(h);changeList.open=false;desktop.cursor=row;
            desktop.filterChanges(h,true);desktop.preview(h);arrange(h);SetFocus(GetDlgItem(h,ITEMS));
        }
    }
}
