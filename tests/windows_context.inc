#include "windows_line_discard.inc"
// Drive real listbox rows. The workflow independently compares HEAD, index
// and worktree after applying the second hunk in the expanded file.
void contextWindows(HWND h,bool night,auto& waitForGit) {
    auto check=[](bool ok,int line) {
        if(!ok){std::cerr<<"Context failed at line "<<line<<std::endl;std::exit(391);}
    };
    auto& view=patchView;
    desktop.open(h,night?"syntax-dark":"syntax-light");
    check(waitForGit() && view.highlightCode && view.language==syntax::Language::Go,__LINE__);
    auto originalKeys=view.picked();
    auto unchanged=std::find_if(view.lines.begin(),view.lines.end(),[](const auto& line){
        return line.kind==L' ' && line.value.find(L"for i :=")!=line.value.npos;
    });
    check(unchanged!=view.lines.end() && originalKeys==std::vector<int>{-4,4,-10,10},__LINE__);
    SendMessageW(h,WM_COMMAND,DIFF_SPLIT,0);
    auto before=view.colors(*unchanged,false),after=view.colors(*unchanged,true);
    check(before.size()==1 && before.front().tone==syntax::Tone::Comment &&
          after.size()==3 && after.front().tone==syntax::Tone::Keyword && snapshot(h,L"syntax-split"),__LINE__);
    SendMessageW(h,WM_COMMAND,DIFF_UNIFIED,0);
    check(view.colors(*unchanged,false).size()==3 && originalKeys==view.picked() && !desktop.task.valid(),__LINE__);
    desktop.open(h,night?"context-dark":"context-light");
    check(waitForGit() && view.gaps.size()==3 && view.headers.size()==2,__LINE__);
    SetFocus(GetDlgItem(h,PATCH_VIEW));
    menuCommand(h,DIFF_SELECT_TEXT);
    auto visible=view.selectedCode();
    check(visible.find(L"updateRow(060)")==visible.npos && visible.find(L"@@")==visible.npos &&
        visible.find(L"refreshRow(030)")!=visible.npos && visible.find(L"refreshRow(090)")!=visible.npos,__LINE__);
    send(h,PATCH_VIEW,WM_KEYDOWN,VK_ESCAPE);
    auto headers=view.headers;
    auto patch=view.preview;
    auto version=desktop.version;
    auto keys=view.picked();
    check(keys==std::vector<int>{-30,30,-90,90} && view.gaps[0].hidden()==26 &&
          view.gaps[1].hidden()==53 && view.gaps[2].hidden()==27,__LINE__);
    auto syntaxCheck=[&] {
        for(int n=0;n<2;++n) {
            auto expected=n?syntax::Tone::Quoted:syntax::Tone::Comment;
            for(int offset:{1,4,5,6}) {
                const auto& line=view.lines.at(headers[n]+offset);
                auto spans=view.colors(line,line.kind!=L'-');
                check(spans.size()==1 && spans.front().tone==expected && spans.front().start==0 &&
                      size_t(spans.front().end)==line.value.size(),__LINE__);
            }
            const auto& close=view.lines.at(headers[n]+7);
            auto tokens=view.colors(close,true);
            check(tokens.size()==2 && tokens.front().tone==expected && tokens.back().tone==syntax::Tone::Call,__LINE__);
        }
    };
    syntaxCheck();
    auto focus=[&](int index) {
        SetFocus(GetDlgItem(h,PATCH_VIEW));
        send(h,PATCH_VIEW,LB_SETCURSEL,view.rowOf.at(index));
        SendMessageW(h,WM_COMMAND,MAKEWPARAM(PATCH_VIEW,LBN_SELCHANGE),0);
    };
    auto click=[&](int id,bool right) {
        int row=view.rowOf.at(view.gaps[id].marker);
        send(h,PATCH_VIEW,LB_SETTOPINDEX,std::max(0,row-5));
        RECT r{};
        check(send(h,PATCH_VIEW,LB_GETITEMRECT,row,LPARAM(&r))!=LB_ERR,__LINE__);
        int x=right?view.width(h)-px(h,48):px(h,48);
        send(h,PATCH_VIEW,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(x,(r.top+r.bottom)/2));
        send(h,PATCH_VIEW,WM_LBUTTONUP,0,MAKELPARAM(x,(r.top+r.bottom)/2));
    };
    auto key=[&](int k){send(h,PATCH_VIEW,WM_KEYDOWN,k);};
    auto action=[&](int id){SendMessageW(h,WM_COMMAND,id,0);};
    focus(view.gaps.front().marker);
    key(VK_TAB);
    check(view.caretLine(h)==headers[0]+4,__LINE__);
    key(VK_TAB);
    check(view.caretLine(h)==view.gaps[1].marker && view.tabRows.size()==5,__LINE__);
    focus(view.gaps[1].marker);
    check(view.selected(h)==-1 && !IsWindowEnabled(GetDlgItem(h,LOCAL_HUNK)) && snapshot(h,L"context-folded"),__LINE__);
    int removed=headers[0]+4;
    check(view.lines.at(removed).key==-30,__LINE__);
    focus(removed);key(VK_SPACE);
    auto partial=view.picked();
    check(partial==std::vector<int>{30,-90,90},__LINE__);
    click(0,false);click(2,false);
    check(view.gaps[0].up==20 && view.gaps[2].down==20,__LINE__);
    click(1,false);
    check(view.gaps[1].down==20 && view.gaps[1].hidden()==33,__LINE__);
    action(DIFF_SPLIT);
    click(1,true);
    check(view.gaps[1].up==20 && view.gaps[1].hidden()==13 && snapshot(h,L"context-partial"),__LINE__);
    syntaxCheck();
    int row=view.rowOf[removed];
    auto left=view.discardTarget(row,false,false),right=view.discardTarget(row,true,false);
    check(left.line==-30 && right.line==30 && right.block==std::vector<int>{-30,30} &&
          right.checked==partial && left.checked.empty(),__LINE__);
    auto menu=view.patchMenu(right);
    for(int id:{PatchView::DiscardOne,PatchView::DiscardBlock,PatchView::DiscardChecked,PatchView::OpenAll})
        check(menu && GetMenuState(menu,id,MF_BYCOMMAND)==MF_ENABLED,__LINE__);
    DestroyMenu(menu);
    focus(removed);key(VK_RIGHT);
    LineDiscardDriver{true,false,true,L"discard-added-line"}.run(h);
    check(view.picked()==partial && !desktop.task.valid() && view.preview==patch,__LINE__);
    action(DIFF_FIND);set(h,DIFF_QUERY,L"updateRow(060)");
    check(view.hits.empty() && view.hiddenHits==1 && text(h,DIFF_COUNT)==L"可见 0" &&
          IsWindowVisible(GetDlgItem(h,DIFF_CONTEXT)) && text(h,DIFF_CONTEXT)==L"展开 1 处" &&
          !IsWindowEnabled(GetDlgItem(h,DIFF_NEXT)) && snapshot(h,L"context-hidden-search"),__LINE__);
    auto priorTop=send(h,PATCH_VIEW,LB_GETTOPINDEX),priorCaret=send(h,PATCH_VIEW,LB_GETCURSEL);
    bool priorSide=view.rightSide;
    send(h,DIFF_CONTEXT,BM_CLICK);
    check(view.beforeFull && view.hits.size()==1 && !view.hiddenHits && view.display.size()==122 &&
          view.lines.at(view.hits.front().line).newLine==60 && view.picked()==partial && !desktop.task.valid() &&
          GetFocus()==GetDlgItem(h,DIFF_QUERY) && text(h,DIFF_CONTEXT)==L"恢复视图" &&
          snapshot(h,L"context-search-full"),__LINE__);
    action(DIFF_UNIFIED);action(DIFF_SPLIT);key(VK_ADD);
    send(h,DIFF_CONTEXT,BM_CLICK);
    check(!view.beforeFull && view.gaps[0].up==20 && view.gaps[2].down==20 &&
          view.gaps[1].up==20 && view.gaps[1].down==20 && view.gaps[1].hidden()==13 &&
          view.hits.empty() && view.hiddenHits==1 && view.picked()==partial &&
          send(h,PATCH_VIEW,LB_GETTOPINDEX)==priorTop && send(h,PATCH_VIEW,LB_GETCURSEL)==priorCaret &&
          view.rightSide==priorSide,__LINE__);
    set(h,DIFF_QUERY,L"updateRow");send(h,DIFF_NEXT,BM_CLICK);
    check(view.currentHit==1 && view.hiddenHits==26 && text(h,DIFF_CONTEXT)==L"展开 26 处",__LINE__);
    auto priorHit=view.hits.at(1);
    send(h,DIFF_CONTEXT,BM_CLICK);
    check(view.currentHit==0 && view.lines.at(view.hits.front().line).newLine==1 && !view.hiddenHits,__LINE__);
    send(h,DIFF_CONTEXT,BM_CLICK);
    check(view.currentHit==1 && view.hits.at(1).line==priorHit.line && view.hiddenHits==26,__LINE__);
    CodeDriver code{h,view};
    int visibleRow=code.find(L"updateRow(031)",L' ');
    send(h,PATCH_VIEW,LB_SETTOPINDEX,view.rowOf[visibleRow]-2);
    code.drag(code.point(visibleRow,4,true),code.point(visibleRow,13,true));
    code.key(VK_CONTROL,'F');
    check(view.currentHit>1 && view.hits.at(view.currentHit).line==visibleRow && view.rightSide &&
          view.hiddenHits==26 && text(h,DIFF_QUERY)==L"updateRow",__LINE__);
    send(h,DIFF_CONTEXT,BM_CLICK);
    check(view.beforeFull && !view.hiddenHits && view.currentHit==0,__LINE__);
    send(h,DIFF_CONTEXT,BM_CLICK);
    check(view.currentHit>1 && view.hits.at(view.currentHit).line==visibleRow && view.rightSide &&
          view.hiddenHits==26 && view.picked()==partial,__LINE__);
    int repeated=code.find(L"updateRow(111)",L' ');
    send(h,PATCH_VIEW,LB_SETTOPINDEX,view.rowOf[repeated]-2);
    code.drag(code.point(repeated,15),code.point(repeated,17));
    code.key(VK_CONTROL,'F');
    check(text(h,DIFF_QUERY)==L"11" && view.currentHit>=0 && view.hits.at(view.currentHit).line==repeated &&
          view.hits.at(view.currentHit).offset==15 && !view.rightSide,__LINE__);
    set(h,DIFF_QUERY,L"updateRow(060)");
    focus(view.gaps[1].marker);key(VK_RETURN);
    check(!view.gaps[1].hidden() && view.hits.size()==1 && view.lines.at(view.hits.front().line).newLine==60 &&
          view.caretLine(h)==view.gaps[2].marker && view.tabRows.size()==4,__LINE__);
    key(VK_ADD);
    check(view.hits.size()==1 && view.display.size()==122 && view.picked()==partial &&
          view.selected(h)==-1 && snapshot(h,L"context-expanded"),__LINE__);
    key(VK_F7);
    check(view.activeEdit==1 && view.caretLine(h)==headers[1]+4 && view.currentHit==0 &&
          view.hits.size()==1 && view.display.size()==122 && text(h,DIFF_COUNT)==L"1 / 1" &&
          snapshot(h,L"review-and-search"),__LINE__);
    action(DIFF_UNIFIED);action(DIFF_SPLIT);
    check(view.activeEdit==1 && view.caretLine(h)==headers[1]+4 && view.picked()==partial,__LINE__);
    send(h,REVIEW_CLOSE,BM_CLICK);
    check(!view.reviewing && view.finding() && view.beforeFull,__LINE__);
    // Drag beyond the lower edge and hold still. Only the timer advances
    // through the expanded context, all of which has no staging keys.
    auto list=GetDlgItem(h,PATCH_VIEW);
    send(h,PATCH_VIEW,LB_SETTOPINDEX,view.rowOf[removed]-2);
    RECT bounds{},start{};
    GetClientRect(list,&bounds);
    check(send(h,PATCH_VIEW,LB_GETITEMRECT,view.rowOf[removed],LPARAM(&start))!=LB_ERR,__LINE__);
    send(h,PATCH_VIEW,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(px(h,10),(start.top+start.bottom)/2));
    auto outside=MAKELPARAM(bounds.right-15,bounds.bottom+20);
    send(h,PATCH_VIEW,WM_MOUSEMOVE,MK_LBUTTON,outside);
    auto firstTop=send(h,PATCH_VIEW,LB_GETTOPINDEX);
    for(int n=0;n<120 && view.lineDrag.active() && view.lines.at(view.lineDrag.last).key!=90;++n)
        send(h,PATCH_VIEW,WM_TIMER,PatchView::scrollLinesTimer);
    check(view.lineDrag.active() && send(h,PATCH_VIEW,LB_GETTOPINDEX)>firstTop &&
          view.lines.at(view.lineDrag.last).key==90 && view.previewCount()==4 &&
          view.picked()==partial && !desktop.task.valid(),__LINE__);
    send(h,PATCH_VIEW,WM_CANCELMODE);
    check(!view.lineDrag.active() && GetCapture()!=list && view.picked()==partial && view.hits.size()==1,__LINE__);
    menuCommand(h,DIFF_SELECT_TEXT);
    check(view.selectedCode().find(L"updateRow(060)")!=patch.npos && view.picked()==partial,__LINE__);
    key(VK_SUBTRACT);
    check(!view.hasTextSelection() && !view.beforeFull && view.hits.size()==1 &&
          view.gaps[0].hidden()==6 && !view.gaps[1].hidden() && view.gaps[2].hidden()==7,__LINE__);
    key(VK_SUBTRACT);
    syntaxCheck();
    check(view.hits.empty() && view.gaps[1].hidden()==53 && view.picked()==partial,__LINE__);
    set(h,DIFF_QUERY,L"");action(DIFF_CLOSE);action(DIFF_UNIFIED);
    focus(removed);key(VK_SPACE);key(VK_ADD);
    check(view.picked()==keys && view.preview==patch && view.headers==headers && desktop.version==version,__LINE__);
    focus(view.gaps[1].marker+1);
    key(VK_SPACE);
    check(view.selected(h)==-1 && view.picked()==keys && !IsWindowEnabled(GetDlgItem(h,LOCAL_HUNK)),__LINE__);
    check(view.discardTarget(view.rowOf[view.gaps[1].marker+1],false,false).empty(),__LINE__);
    focus(headers[0]);
    LineDiscardDriver{false,false,false,L"discard-hunk"}.run(h);
    check(waitForGit() && desktop.version==version && view.total==2 && !view.checked &&
          view.preview.find("refreshRow(030)")==patch.npos && view.preview.find("refreshRow(090)")!=patch.npos,__LINE__);
    LineDiscardDriver{false,true,false,L"restore-hunk"}.run(h);
    check(waitForGit() && view.preview==patch && desktop.version==version && view.headers==headers && !view.checked,__LINE__);
    send(h,PICK_ALL,BM_CLICK);
    check(view.picked()==keys,__LINE__);
    key(VK_ADD);
    focus(headers[1]);
    check(view.selected(h)==1 && IsWindowEnabled(GetDlgItem(h,LOCAL_HUNK)),__LINE__);
    send(h,LOCAL_HUNK,BM_CLICK);
    check(waitForGit() && desktop.staged==1 && rows.size()==2,__LINE__);
    int staged=rows[0].at("staged")==true?0:1;
    send(h,ITEMS,LB_SETCURSEL,staged);
    SendMessageW(h,WM_COMMAND,MAKEWPARAM(ITEMS,LBN_SELCHANGE),0);
    check(waitForGit() && desktop.cursor==staged && !view.beforeFull && !canDiscardLines(),__LINE__);
}
