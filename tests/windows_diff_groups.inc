struct GroupDiscardDriver {
    bool restore,cancel,seen=false;
    ULONGLONG deadline=GetTickCount64()+12000;
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<GroupDiscardDriver*>(GetPropW(owner,L"GroupDiscard"));
        if(!self || self->seen)return;
        auto check=DiscardDriver::check;
        check(GetTickCount64()<self->deadline,__LINE__);
        auto dlg=GetWindow(owner,GW_ENABLEDPOPUP);
        if(!dlg || dlg==owner || !GetDlgItem(dlg,DISCARD_LIST) || !IsWindowVisible(dlg))return;
        check(text(dlg,IDCANCEL)!=L"关闭",__LINE__);
        if(!IsWindowEnabled(GetDlgItem(dlg,IDOK)))return;
        self->seen=true;
        auto body=text(dlg,DISCARD_LIST);
        check(GetFocus()==GetDlgItem(dlg,IDCANCEL) && body.find(L"panel.cpp")!=body.npos &&
              text(dlg,HEADING).find(L"2 行")!=body.npos,__LINE__);
        if(!self->restore) {
            check(body.find(L"+5    ")!=body.npos && body.find(L"+6    ")!=body.npos &&
                  body.find(L"extraA();")!=body.npos && body.find(L"extraB();")!=body.npos &&
                  body.find(L"updated();")==body.npos && body.find(L"obsolete();")==body.npos &&
                  body.find(L"first();")==body.npos && body.find(L"second();")==body.npos,__LINE__);
            if(self->cancel)check(snapshot(dlg,L"groups-discard"),__LINE__);
        }
        send(dlg,self->cancel?IDCANCEL:IDOK,BM_CLICK);
    }
    void run(HWND h) {
        auto check=DiscardDriver::check;
        check(SetPropW(h,L"GroupDiscard",this) && SetTimer(h,207,40,tick),__LINE__);
        if(restore)SendMessageW(h,WM_COMMAND,DISCARD_RESTORE,0);
        else CodeDriver{h,patchView}.key(VK_SHIFT,VK_DELETE);
        KillTimer(h,207);RemovePropW(h,L"GroupDiscard");
        check(seen,__LINE__);
    }
};
// A single Git hunk with a 2 -> 1 replacement, two insertions and a deletion.
// The workflow reads the index with Git after the last native button click.
void groupWindows(HWND h,bool night,auto& settle) {
    auto& view=patchView;
    auto check=[&](bool ok,int line) {
        if(ok)return;
        std::cerr<<"Group check failed at "<<line<<" groups="<<view.groups.size()
                 <<" checked="<<view.checked<<" total="<<view.total<<" split="<<view.split()<<std::endl;
        std::exit(433);
    };
    auto action=[&](int id){SendMessageW(h,WM_COMMAND,id,0);};
    bool split=view.split();
    desktop.open(h,night?"groups-dark":"groups-light");
    check(settle() && rows.size()==1 && !localLog,__LINE__);
    bool hidden=localView.ignoreWhitespace();
    if(hidden){action(DIFF_SPACE);check(settle(),__LINE__);}
    action(DIFF_UNIFIED);
    auto version=desktop.version;
    auto patch=view.preview;
    std::vector<int> replacement{-3,-4,3},added{5,6},removed{-8};
    check(view.headers.size()==1 && view.groups.size()==3 && view.total==6 && view.checked==6 &&
          view.groupKeys(0)==replacement && view.groupKeys(1)==added && view.groupKeys(2)==removed,__LINE__);
    auto rowFor=[&](int key) {
        for(size_t i=0;i<view.lines.size();++i)if(view.lines[i].key==key)return view.rowOf.at(i);
        check(false,__LINE__);return -1;
    };
    auto click=[&](int key,bool group=true) {
        RECT r{};
        int row=rowFor(key);
        check(send(h,PATCH_VIEW,LB_GETITEMRECT,row,LPARAM(&r))!=LB_ERR,__LINE__);
        bool right=view.split() && (group || key>0);
        int x=(right?view.width(h)/2:0)+px(h,11)+(group?0:view.groupWidth(h,right));
        auto pt=MAKELPARAM(x,(r.top+r.bottom)/2);
        send(h,PATCH_VIEW,WM_MOUSEMOVE,0,pt);
        if(group)check(view.hotGroup==view.groupAt(row),__LINE__);
        send(h,PATCH_VIEW,WM_LBUTTONDOWN,MK_LBUTTON,pt);
        send(h,PATCH_VIEW,WM_LBUTTONUP,0,pt);
        check(!desktop.task.valid() && !view.lineDrag.active() && desktop.version==version && patch==view.preview,__LINE__);
    };
    auto pointFor=[&](int key) {
        RECT r{};
        check(send(h,PATCH_VIEW,LB_GETITEMRECT,rowFor(key),LPARAM(&r))!=LB_ERR,__LINE__);
        bool right=view.split() && key>0;
        int x=(right?view.width(h)/2:0)+view.groupWidth(h,right)+px(h,9);
        return MAKELPARAM(x,(r.top+r.bottom)/2);
    };
    auto startDrag=[&](int from,int to) {
        send(h,PATCH_VIEW,WM_LBUTTONDOWN,MK_LBUTTON,pointFor(from));
        check(view.lineDrag.active() && !view.textDrag && GetCapture()==GetDlgItem(h,PATCH_VIEW) &&
              !IsWindowEnabled(GetDlgItem(h,LOCAL_STAGE)) && !IsWindowEnabled(GetDlgItem(h,LOCAL_HUNK)) &&
              text(h,LOCAL_HUNK)==L"松开确认选择",__LINE__);
        send(h,PATCH_VIEW,WM_MOUSEMOVE,MK_LBUTTON,pointFor(to));
        check(view.lines.at(view.lineDrag.last).key==to,__LINE__);
    };
    auto finishDrag=[&](int key) {
        int expected=view.previewCount();
        send(h,PATCH_VIEW,WM_LBUTTONUP,0,pointFor(key));
        check(!view.lineDrag.active() && GetCapture()!=GetDlgItem(h,PATCH_VIEW) &&
              view.checked==expected && view.rightSide==(view.split() && key>0) &&
              !desktop.task.valid() && view.preview==patch && desktop.version==version,__LINE__);
    };
    auto reviewKey=[&](int key) {
        check(send(h,PATCH_VIEW,WM_GETDLGCODE,key)&DLGC_WANTMESSAGE,__LINE__);
        send(h,PATCH_VIEW,WM_KEYDOWN,key);
    };
    auto list=GetDlgItem(h,PATCH_VIEW);
    SetFocus(list);send(h,PATCH_VIEW,LB_SETCURSEL,view.rowOf.at(view.headers.front()));
    check(view.review.edits.size()==3 && view.tabRows.size()==3 && !IsWindowVisible(GetDlgItem(h,REVIEW_INFO)),__LINE__);
    reviewKey(VK_TAB);
    check(send(h,PATCH_VIEW,LB_GETCURSEL)==rowFor(-3) && !view.reviewing,__LINE__);
    reviewKey(VK_TAB);
    check(send(h,PATCH_VIEW,LB_GETCURSEL)==rowFor(5),__LINE__);
    CodeDriver{h,view}.key(VK_SHIFT,VK_TAB);
    check(send(h,PATCH_VIEW,LB_GETCURSEL)==rowFor(-3),__LINE__);
    reviewKey(VK_F7);
    check(view.reviewing && view.activeEdit==1 && text(h,REVIEW_INFO)==L"2 / 3    新 5–6" &&
          IsWindowVisible(GetDlgItem(h,REVIEW_INFO)) && GetFocus()==list && snapshot(h,L"review-added"),__LINE__);
    send(h,PATCH_VIEW,WM_KEYDOWN,VK_F7,1L<<30);
    check(view.activeEdit==1,__LINE__);
    send(h,REVIEW_NEXT,BM_CLICK);
    check(view.activeEdit==2 && text(h,REVIEW_INFO)==L"3 / 3    旧 8" &&
          !(send(h,PATCH_VIEW,WM_GETDLGCODE,VK_TAB)&DLGC_WANTMESSAGE),__LINE__);
    reviewKey(VK_F7);
    check(view.activeEdit==0 && text(h,REVIEW_INFO)==L"1 / 3    旧 3–4   →    新 3",__LINE__);
    CodeDriver{h,view}.key(VK_SHIFT,VK_F7);
    check(view.activeEdit==2,__LINE__);
    action(DIFF_SPLIT);send(h,REVIEW_NEXT,BM_CLICK);
    check(view.activeEdit==0 && !view.rightSide && send(h,PATCH_VIEW,LB_GETCURSEL)==rowFor(-3) &&
          snapshot(h,L"review-split"),__LINE__);
    send(h,PATCH_VIEW,LB_SETCURSEL,rowFor(-4));
    reviewKey(VK_F7);
    check(view.activeEdit==1 && view.rightSide && view.checked==6 && view.preview==patch &&
          !desktop.task.valid() && desktop.version==version,__LINE__);
    reviewKey(VK_ESCAPE);
    check(!view.reviewing && !IsWindowVisible(GetDlgItem(h,REVIEW_INFO)) && GetFocus()==list,__LINE__);
    action(DIFF_UNIFIED);
    auto wideGutter=view.gutter(h);
    OptionDriver{OPT_MARKS}.run(h,5);
    check(!preferences.showDiffCheckMarks,__LINE__);
    check(view.gutter(h)<wideGutter && view.groupWidth(h,false)==px(h,14),__LINE__);
    click(-4,false);
    check(view.groups[0].selected==2 && snapshot(h,L"groups-no-marks"),__LINE__);
    action(DIFF_SPLIT);
    click(5);
    check(view.checked==3 && !view.groups[1].selected && snapshot(h,L"groups-no-marks-split"),__LINE__);
    send(h,PATCH_VIEW,WM_KEYDOWN,VK_RETURN);
    check(view.groups[1].full() && view.checked==5,__LINE__);
    action(DIFF_UNIFIED);
    OptionDriver{OPT_MARKS}.run(h,5);
    check(preferences.showDiffCheckMarks,__LINE__);
    check(view.gutter(h)==wideGutter && view.preview==patch && desktop.version==version,__LINE__);
    check(view.groups[0].selected==2 && view.groups[1].full() && view.groups[2].full() &&
          snapshot(h,L"groups-mixed"),__LINE__);
    click(3);
    check(view.checked==6 && view.groups[0].full(),__LINE__);
    click(5);click(-8);
    check(view.picked()==replacement && localView.mixed && snapshot(h,L"groups-unified"),__LINE__);
    action(DIFF_SPLIT);
    check(view.logical(rowFor(-4),true)<0 && view.groupAt(rowFor(-4))==0,__LINE__);
    click(-4);
    check(!view.checked && !view.groups[0].selected,__LINE__);
    check((send(h,PATCH_VIEW,WM_GETDLGCODE,VK_RETURN)&DLGC_WANTMESSAGE)!=0,__LINE__);
    send(h,PATCH_VIEW,WM_KEYDOWN,VK_RETURN);
    send(h,PATCH_VIEW,WM_KEYDOWN,VK_RETURN,1L<<30);
    check(view.picked()==replacement && view.groups[0].full(),__LINE__);
    click(-8);click(6);
    check(view.checked==6,__LINE__);
    click(-8);click(5);
    check(view.picked()==replacement && snapshot(h,L"groups-split"),__LINE__);
    // A 2 -> 1 replacement occupies two rows on screen, three lines in Git.
    // Drag in both directions, including a blank cell and mixed selection.
    auto title=text(h,DIFF_COPY);
    startDrag(-4,5);
    check(view.picked()==replacement && view.previewCount()==1 && view.groups[0].full() &&
          text(h,DIFF_COPY).find(L"预览 1/6 行")!=std::wstring::npos &&
          (send(h,PATCH_VIEW,WM_GETDLGCODE,VK_ESCAPE)&DLGC_WANTMESSAGE) &&
          snapshot(h,L"groups-drag-remove"),__LINE__);
    action(LOCAL_HUNK);action(LOCAL_STAGE);
    check(!desktop.task.valid() && view.lineDrag.active(),__LINE__);
    send(h,PATCH_VIEW,WM_KEYDOWN,VK_SPACE);
    send(h,PATCH_VIEW,WM_KEYDOWN,VK_ESCAPE);
    check(!view.lineDrag.active() && !GetCapture() && view.picked()==replacement && text(h,DIFF_COPY)==title,__LINE__);
    check(IsWindowEnabled(GetDlgItem(h,LOCAL_STAGE)) && IsWindowEnabled(GetDlgItem(h,LOCAL_HUNK)) &&
          text(h,LOCAL_HUNK)==L"暂存 3 行",__LINE__);
    startDrag(3,-4);
    SetCapture(h);
    check(GetCapture()==h && !view.lineDrag.active() && view.picked()==replacement,__LINE__);
    ReleaseCapture();
    startDrag(3,-4);finishDrag(-4);
    check(view.picked()==std::vector<int>{-3},__LINE__);
    startDrag(-4,6);
    check(view.previewCount()==5 && view.checked==1 && snapshot(h,L"groups-drag-add"),__LINE__);
    // Moving back shrinks the preview. The unpaired deletion has a blank
    // right cell and must still resolve to the left deletion.
    auto emptyCell=MAKELPARAM(view.width(h)/2+px(h,100),HIWORD(pointFor(-4)));
    send(h,PATCH_VIEW,WM_MOUSEMOVE,MK_LBUTTON,emptyCell);
    check(view.previewCount()==2 && view.lines.at(view.lineDrag.last).key==-4,__LINE__);
    send(h,PATCH_VIEW,WM_MOUSEMOVE,MK_LBUTTON,pointFor(3));
    finishDrag(3);
    check(view.picked()==replacement,__LINE__);
    startDrag(3,-3);finishDrag(-3);
    check(!view.checked && !localView.selection,__LINE__);
    click(-3,false);
    send(h,PATCH_VIEW,WM_KEYDOWN,VK_RIGHT);
    CodeDriver{h,view}.key(VK_SHIFT,VK_SPACE);
    check(view.picked()==replacement && view.groups[0].full(),__LINE__);
    auto menu=view.patchMenu({},-1,1,true);
    check(menu && GetMenuItemCount(menu)==2 && GetMenuItemID(menu,0)==PatchView::ToggleGroup &&
          GetMenuItemID(menu,1)==PatchView::DiscardGroup,__LINE__);
    DestroyMenu(menu);
    auto target=view.discardTarget(rowFor(3),true,false);
    check(target.block.size()==6 && target.checked==replacement && view.groupKeys(1)==added,__LINE__);
    action(DIFF_SPACE);
    check(settle() && view.groups.empty() && !view.total && view.hotGroup==-1,__LINE__);
    int filtered=CodeDriver{h,view}.find(L"extraB",L'+');
    int row=view.rowOf.at(filtered);
    RECT rect{};
    check(send(h,PATCH_VIEW,LB_GETITEMRECT,row,LPARAM(&rect))!=LB_ERR,__LINE__);
    auto point=MAKELPARAM(view.width(h)/2+px(h,9),(rect.top+rect.bottom)/2);
    send(h,PATCH_VIEW,WM_LBUTTONDOWN,MK_LBUTTON,point);
    send(h,PATCH_VIEW,WM_LBUTTONUP,0,point);
    check(whitespaceHint.open() && snapshot(h,L"groups-filtered"),__LINE__);
    send(whitespaceHint.panel,IDOK,WM_KEYDOWN,VK_ESCAPE);
    check(!whitespaceHint.open() && localView.ignoreWhitespace() && !desktop.task.valid(),__LINE__);
    view.side(true);send(h,PATCH_VIEW,LB_SETCURSEL,row);
    send(h,PATCH_VIEW,WM_KEYDOWN,VK_SPACE);
    check(whitespaceHint.open(),__LINE__);
    send(whitespaceHint.panel,IDOK,BM_CLICK);
    check(settle() && view.groups.size()==3 && view.groups[0].full() && !view.groups[1].selected &&
          !view.groups[2].selected && view.picked()==replacement && text(h,LOCAL_HUNK)==L"暂存 3 行",__LINE__);
    check(!whitespaceHint.open() && view.rightSide && send(h,PATCH_VIEW,LB_GETCURSEL)==rowFor(6),__LINE__);
    // The cursor is on the unselected insertions. The checked replacement and
    // the deletion in the same hunk must be excluded from the discard review.
    GroupDiscardDriver{false,true}.run(h);
    check(!desktop.task.valid() && view.preview==patch && view.picked()==replacement,__LINE__);
    GroupDiscardDriver{false,false}.run(h);
    check(settle() && view.groups.size()==2 && view.groupKeys(0)==replacement &&
          view.groupKeys(1)==removed && !view.checked && desktop.version==version,__LINE__);
    auto bytes=[&] {
        std::ifstream input(std::filesystem::path(desktop.path)/"panel.cpp",std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(input),{});
    };
    check(bytes()=="void refresh() {\n    prepare();\n    updated();\n    layout();\n    draw();\n"
                   "    focus();\n    finish();\n}\n",__LINE__);
    GroupDiscardDriver{true,false}.run(h);
    check(settle() && view.preview==patch && view.groups.size()==3 && !view.checked && desktop.version==version,__LINE__);
    startDrag(-3,3);finishDrag(3);
    check(view.picked()==replacement && text(h,LOCAL_HUNK)==L"暂存 3 行",__LINE__);
    send(h,LOCAL_HUNK,BM_CLICK);
    check(settle() && desktop.staged==1 && rows.size()==2,__LINE__);
    if(!split)action(DIFF_UNIFIED);
    if(hidden){action(DIFF_SPACE);check(settle(),__LINE__);}
    std::cout<<"PASS bidirectional split drag, cancellation, contiguous edits, split empty cells, mixed state, group discard and restore, keyboard and partial staging"<<std::endl;
}
