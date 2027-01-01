void forgetHistory(HWND h) {
    historyNotice.dismiss(h);
    historyNotice={};
    desktop.rewriteReceipt=nullptr;
}
bool HistoryNotice::current() const {
    if(!localMode || folder.empty() || folder!=desktop.path || owner!=recentOwner() ||
       checkout!=desktop.checkout || localView.detached || localView.merging() ||
       branch!=desktop.version.value("branch","") || head!=desktop.version.value("head",""))return false;
    if(!pick.is_object())return true;
    auto source=pick.value("source",""),target=pick.value("target","");
    return (branch==source || branch==target) && desktop.branchTips.value(target,"")==pick.value("commit","") &&
        (source==target || desktop.branchTips.value(source,"")==pick.value("sourceHead",""));
}
bool HistoryNotice::canUndo(int command) const {
    if(!current() || fetching.job || cloning.job || !localView.amendSha.empty())return false;
    if(command==UNDO_PICK)return pick.is_object();
    if(command==UNDO_REBASE)return desktop.canUndoRebase();
    const auto& receipt=desktop.rewriteReceipt;
    return command==LOG_UNDO_REWRITE && receipt.is_object() && !receipt.value("rebase",false) &&
        receipt.at("branch")==branch && receipt.at("commit")==head && receipt.at("path")==folder &&
        localView.undo.is_object();
}
bool HistoryNotice::hasDraft(HWND h) const {
    if(!pick.is_object() || !pick.value("created",false))return false;
    auto target=pick.value("target","");
    if(branch==target)return !desktop.draft(h).empty();
    auto it=desktop.messages.find({desktop.draftKey.first,target});
    return it!=desktop.messages.end() && !it->second.empty();
}
void HistoryNotice::stage(HWND h,const std::string& op,const Json& result) {
    dismiss(h);
    *this=HistoryNotice{};
    if((op=="merge" || op=="finishMerge" || op=="rebase" || op=="undoRebase") &&
       (result.contains("warning") || result.value("lfsIncomplete",false) || result.value("lfsPending",0)))return;
    folder=desktop.path;owner=recentOwner();checkout=desktop.checkout;
    branch=desktop.version.value("branch","");
    head=result.value("commit","");
    if(op=="merge" || op=="finishMerge") {
        auto from=wide(result.value("source",""));
        if(from.empty())caption={L"已合并到 ",wide(branch)};
        else if(result.contains("updatedFrom"))caption={L"已从 ",from,L" 更新 ",wide(branch)};
        else if(result.value("mode","")=="fastForward")caption={L"已将 ",wide(branch),L" 快进到 ",from};
        else caption={L"已将 ",from,result.value("mode","")=="squash"?L" 压缩合并到 ":L" 合并到 ",wide(branch)};
        title=caption.text();
    } else if(op=="rebase") {
        auto from=wide(result.value("source",""));
        bool replayed=result.value("count",0)>0;
        caption={replayed?L"已将 ":L"变基完成，已将 ",wide(branch),replayed?L" 变基到 ":L" 快进到 ",from};
        title=caption.text();
        action=UNDO_REBASE;
    } else if(op=="undoRebase") {
        caption={L"已撤销变基，",wide(branch),L" 已恢复到 ",wide(head.substr(0,8))};
        title=caption.text();
    } else if(op=="replay") {
        pick=result.at("pickUndo");
        title=L"已将 "+displayCount(pick.value("count",1))+L" 个提交拣选到 "+wide(pick.value("target",""));
        action=UNDO_PICK;
    } else if(op=="undoPick") {
        branch=result.value("source","");
        title=L"已撤销对 "+wide(result.value("target",""))+L" 的拣选";
        if(result.value("created",false))title+=L"，已删除新建的本地分支";
    } else if(op=="reorder" || op=="squash") {
        title=(op=="reorder"?L"已重排 ":L"已压缩 ")+displayCount(result.value("count",0))+L" 个提交";
        action=LOG_UNDO_REWRITE;
    } else title=op=="undoReorder"?L"已撤销重排，已恢复原提交顺序":L"已撤销压缩，已恢复原提交";
    pending=true;
}
void HistoryNotice::upToDate(HWND h,const Json& result) {
    // A read-only comparison never consumes a valid cherry-pick receipt.
    if(!localMode || localView.detached || localView.merging() || result.value("source","").empty() ||
       result.value("branch","")!=desktop.version.value("branch","") ||
       result.value("head","")!=desktop.version.value("head","")) {
        set(h,STATUS,L"分支已变化，请刷新后重新核对。");return;
    }
    dismiss(h);
    if(!current())*this=HistoryNotice{};
    folder=desktop.path;owner=recentOwner();checkout=desktop.checkout;
    branch=result.value("branch","");head=result.value("head","");
    action=0;pending=false;
    auto from=wide(result.value("source",""));
    caption={L"",wide(branch),L" 已是最新，已包含 ",from,L" 的所有提交"};
    title=caption.text();
    publish(h);arrange(h);
    set(h,STATUS,L"当前分支已经包含 "+from+L" 的所有提交");
}
void HistoryNotice::sync(HWND h) {
    if(folder.empty())return;
    // A pick may have succeeded while its optional checkout failed. Use
    // the refreshed HEAD, never the user's requested switch, for the label.
    if(pending && pick.is_object() && desktop.version.at("branch")==pick.at("source") &&
       pick.at("source")!=pick.at("target"))head=pick.value("sourceHead","");
    else if(pending && pick.is_object())branch=pick.value("target","");
    if(!current()) {
        if(pending && !caption.first.empty())desktop.notice=L"操作后仓库状态已变化，请核对当前分支和提交。";
        dismiss(h);
        *this=HistoryNotice{};
        return;
    }
    if(!pending)return;
    pending=false;
    publish(h);
}
void HistoryNotice::publish(HWND h) {
    if(fetchNotice.visible() && !fetchNotice.incoming()){action=0;return;}
    detail=wide(head.substr(0,8));
    if(caption.first.empty())detail=L"当前分支  "+wide(branch)+L"    ·    "+detail;
    else if(caption.second==detail)detail.clear();
    deadline=GetTickCount64()+(action?15000:5000);
    set(h,HISTORY_NOTICE,detail.empty()?title:title+L"    "+detail);
    set(h,HISTORY_UNDO,action==UNDO_REBASE?L"撤销变基…":L"撤销…");
    NotifyWinEvent(EVENT_OBJECT_NAMECHANGE,GetDlgItem(h,HISTORY_NOTICE),OBJID_CLIENT,CHILDID_SELF);
}
void HistoryNotice::dismiss(HWND h) {
    if(!deadline)return;
    bool restore=button(GetDlgCtrlID(GetFocus()));
    if(listTips.list==GetDlgItem(h,HISTORY_NOTICE))listTips.clear();
    action=0;deadline=0;
    set(h,HISTORY_NOTICE,L"");
    arrange(h);
    if(restore && localMode)SetFocus(GetDlgItem(h,rows.empty()?LOCAL_CHANGES:ITEMS));
}
void HistoryNotice::tick(HWND h,ULONGLONG now) {
    if(!visible())return;
    if(!IsWindowEnabled(h) || historyDrag.active() || GetCapture() || button(GetDlgCtrlID(GetFocus())) ||
       (listTips.visible && listTips.list==GetDlgItem(h,HISTORY_NOTICE)) ||
       (hovered && button(GetDlgCtrlID(hovered))))deadline=now+(action?15000:5000);
    else if(now>=deadline)dismiss(h);
}
void HistoryNotice::invoke(HWND h,int id) {
    if(id==HISTORY_DISMISS){dismiss(h);return;}
    if(id==HISTORY_UNDO && (!visible() || !action))return;
    int command=id==HISTORY_UNDO?action:id;
    if(!canUndo(command) || desktop.task.valid()) {
        set(h,STATUS,L"请等待仓库操作结束并刷新后再撤销");return;
    }
    if(command==UNDO_REBASE){desktop.undoRebase(h);return;}
    bool undoPick=command==UNDO_PICK;
    if(undoPick && hasDraft(h)) {
        set(h,STATUS,L"新建分支有提交草稿，请先处理草稿再撤销拣选。");return;
    }
    auto receipt=undoPick?pick:desktop.rewriteReceipt;
    auto request=receipt;
    request["op"]=undoPick?"undoPick":receipt.value("reorder",false)?"undoReorder":"undoSquash";
    request["version"]=desktop.version;
    if(DialogBoxParamW(app,MAKEINTRESOURCEW(RESET_DIALOG),h,historyMoveProc,(LPARAM)&request)!=IDOK)return;
    if(desktop.task.valid() || !canUndo(command) || request.at("version")!=desktop.version ||
       receipt!=(undoPick?pick:desktop.rewriteReceipt) || (undoPick && hasDraft(h))) {
        set(h,STATUS,L"仓库状态或草稿已变化，请刷新后重新确认");return;
    }
    if(undoPick && checkout.is_object())request["pickCheckout"]=checkout;
    request["confirmed"]=true;
    request["autoLfs"]=preferences.autoLfs;
    dismiss(h);
    desktop.start(h,std::move(request));
}
bool noticeTip(HWND h,HWND item,UINT msg,WPARAM w,LPARAM l,bool conflict) {
    auto info=GetDlgItem(h,conflict?CONFLICT_NOTICE:HISTORY_NOTICE);
    bool hint=listTips.visible && listTips.list==info;
    if(hint && (msg==WM_KILLFOCUS || msg==WM_MOUSELEAVE || msg==WM_LBUTTONDOWN ||
       msg==WM_SHOWWINDOW || msg==WM_SIZE || msg==WM_DESTROY))listTips.clear();
    if(noticeBar()!=(conflict?NoticeBar::conflict:NoticeBar::history))return false;
    if(item==info && msg==WM_MOUSEMOVE && !hint) {
        TRACKMOUSEEVENT event{sizeof event,TME_HOVER|TME_LEAVE,item,450};
        TrackMouseEvent(&event);
    }
    bool key=(msg==WM_GETDLGCODE || msg==WM_KEYDOWN) && w==VK_F1 && GetKeyState(VK_CONTROL)>=0 && GetKeyState(VK_MENU)>=0;
    if(key && (msg==WM_GETDLGCODE || (l&(1L<<30))))return true;
    if(key || (item==info && msg==WM_MOUSEHOVER)) {
        RECT box{};GetClientRect(info,&box);
        listTips.clear();listTips.list=info;
        listTips.show(info,-1,{px(h,12),box.bottom},conflict?conflictNotice.caption.text():
            historyNotice.title+L"\r\n"+wide(historyNotice.head));
        return key;
    }
    return false;
}
void HistoryNotice::Caption::draw(HWND h,HDC dc,RECT r) const {
    const auto& fonts=uiFonts(h);
    auto normal=fonts.compactFont,bold=fonts.compactBold;
    auto previous=SelectObject(dc,normal);
    int room=int(r.right-r.left);
    for(const auto* part:{&lead,&join,&tail}) {
        room-=MatchLabel::width(dc,*part);
        if(room<px(h,52)) {
            SelectObject(dc,previous);
            label(dc,r,text(),normal,ink);return;
        }
    }
    SelectObject(dc,bold);
    int a=MatchLabel::width(dc,first),b=MatchLabel::width(dc,second);
    // Allow a short name to give its remaining width to the longer one.
    int firstRoom=std::min(a,std::max(room/2,room-b));
    int secondRoom=std::min(b,room-firstRoom);
    auto part=[&](const std::wstring& value,HFONT font) {
        if(value.empty())return;
        SelectObject(dc,font);
        MatchLabel::paint(dc,r,value,ink);
        r.left+=MatchLabel::width(dc,value);
    };
    auto left=fitBranchLabel(dc,first,firstRoom),right=fitBranchLabel(dc,second,secondRoom);
    part(lead,normal);part(left,bold);
    part(join,normal);part(right,bold);part(tail,normal);
    SelectObject(dc,previous);
}
void HistoryNotice::draw(HWND h,const DRAWITEMSTRUCT& d,bool hot,bool hit,bool disabled) const {
    auto dc=d.hDC;auto r=d.rcItem;auto id=int(d.CtlID);
    auto u=[&](int n){return px(h,n);};
    int mid=r.bottom/2;
    fill(dc,r,surface);
    if(id==HISTORY_NOTICE) {
        {
            Gdiplus::Graphics g(dc);g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            Gdiplus::SolidBrush dot(rgb(dark?RGB(46,160,67):RGB(26,127,55)));
            g.FillEllipse(&dot,u(14),mid-u(9),u(18),u(18));
        }
        glyph(dc,PICKER_LIST,u(17),mid-u(6),u(12),white);
        if(!caption.first.empty()) {
            caption.draw(h,dc,{u(42),0,r.right-u(3),r.bottom});
            return;
        }
        int split=std::min<int>(r.right,u(42)+labelWidth(dc,title,uiFonts(h).compactBold)+u(2));
        label(dc,{u(42),0,split,r.bottom},title,uiFonts(h).compactBold,ink);
        if(r.right-split>=u(145))
            label(dc,{split+u(16),0,r.right,r.bottom},detail,uiFonts(h).compactFont,muted);
    } else if(id==HISTORY_DISMISS) {
        if(hot || hit)fill(dc,r,highlight);
        glyph(dc,DIFF_CLOSE,(r.right-u(16))/2,mid-u(8),u(16),hot?ink:muted);
    } else {
        auto pen=SelectObject(dc,GetStockObject(DC_PEN)),brush=SelectObject(dc,GetStockObject(DC_BRUSH));
        SetDCPenColor(dc,border());SetDCBrushColor(dc,hit?highlight:hot?canvas:surface);
        RoundRect(dc,0,0,r.right,r.bottom,u(10),u(10));
        SelectObject(dc,brush);SelectObject(dc,pen);
        label(dc,r,text(h,id),uiFonts(h).compactFont,disabled?muted:ink,DT_CENTER);
    }
}
