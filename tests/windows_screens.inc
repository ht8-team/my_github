// Compiled into the test executable only. Print just the app client area,
// with vault loading disabled and no access to the runner desktop bitmap.

#include <iostream>
#include <cstring>
#include <cstdlib>
bool snapshot(HWND window,const wchar_t* name);
HMENU commitMenu(size_t row) {
    CommitTagMenu tags;
    return commitMenu(row,tags);
}
struct HistoryDriver {
    int command,step=0;
    ULONGLONG deadline=GetTickCount64()+10000;
    bool cancel=false,switched=false,byName=false;
    RECT originalConfirm{};
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto state=reinterpret_cast<HistoryDriver*>(GetPropW(owner,L"HistoryDriver"));
        if(!state)return;
        if(GetTickCount64()>state->deadline)std::exit(95);
        auto dlg=GetWindow(owner,GW_ENABLEDPOPUP);
        if(!dlg || dlg==owner || !IsWindowVisible(dlg))return;
        if(state->command==TAG_CREATE && GetDlgItem(dlg,TAG_NAME)) {
            if(IsWindowEnabled(GetDlgItem(dlg,IDOK)) || text(dlg,TAG_SAMPLE_FIRST)!=L"v0.9.0" ||
               !IsWindowVisible(GetDlgItem(dlg,TAG_SAMPLE_FIRST)) || IsWindowVisible(GetDlgItem(dlg,TAG_SAMPLE_EMPTY)))std::exit(180);
            set(dlg,TAG_NAME,L"0.9");
            if(!IsWindowVisible(GetDlgItem(dlg,TAG_SAMPLE_FIRST)) || !snapshot(dlg,L"tag-suggestions"))std::exit(461);
            send(dlg,TAG_SAMPLE_FIRST,BM_CLICK);
            DWORD begin{},end{};
            send(dlg,TAG_NAME,EM_GETSEL,(WPARAM)&begin,(LPARAM)&end);
            if(begin!=5 || end!=6 || GetFocus()!=GetDlgItem(dlg,TAG_NAME) ||
               text(dlg,TAG_NAME)!=L"v0.9.0" || IsWindowEnabled(GetDlgItem(dlg,IDOK)))std::exit(462);
            send(dlg,TAG_NAME,EM_REPLACESEL,TRUE,(LPARAM)L"1");
            if(text(dlg,TAG_NAME)!=L"v0.9.1" || !IsWindowEnabled(GetDlgItem(dlg,IDOK)) ||
               !IsWindowVisible(GetDlgItem(dlg,TAG_SAMPLE_EMPTY)) || IsWindowVisible(GetDlgItem(dlg,TAG_SAMPLE_FIRST)))std::exit(463);
            for(auto bad:{L"bad..tag",L"bad name",L"v0.9.0"}) {
                set(dlg,TAG_NAME,bad);
                if(IsWindowEnabled(GetDlgItem(dlg,IDOK)))std::exit(181);
            }
            bool light=text(dlg,HEADING)==L"初始化工作区";
            set(dlg,TAG_NAME,light?L"v0.8.0":L"v1.0.0");
            if(!IsWindowEnabled(GetDlgItem(dlg,IDOK)) || text(dlg,INFO).find(L"轻量")==std::wstring::npos)std::exit(182);
            if(light){++state->step;send(dlg,IDOK,BM_CLICK);return;}
            send(dlg,TAG_MESSAGE,EM_REPLACESEL,TRUE,(LPARAM)L"第一行\r\n第二行\r\n第三行\r\n第四行\r\n第五行\r\n第六行");
            if(!(GetWindowLongPtrW(GetDlgItem(dlg,TAG_MESSAGE),GWL_STYLE)&WS_VSCROLL))std::exit(464);
            send(dlg,TAG_MESSAGE,EM_SETSEL,0,-1);
            send(dlg,TAG_MESSAGE,EM_REPLACESEL,TRUE,(LPARAM)L"");
            if(GetWindowLongPtrW(GetDlgItem(dlg,TAG_MESSAGE),GWL_STYLE)&WS_VSCROLL)std::exit(465);
            send(dlg,TAG_MESSAGE,EM_REPLACESEL,TRUE,(LPARAM)L"发布首个稳定版本。\r\n保留置顶仓库顺序。");
            if(text(dlg,INFO).find(L"附注作者")==std::wstring::npos ||
               text(dlg,INFO).find(L"Lin Chen  <fixture@example.invalid>")==std::wstring::npos ||
               !IsWindowEnabled(GetDlgItem(dlg,IDOK)) || !snapshot(dlg,L"tag-create"))std::exit(183);
            ++state->step;send(dlg,state->cancel?IDCANCEL:IDOK,BM_CLICK);
        } else if(GetDlgItem(dlg,TAG_CHOICE)) {
            bool publish=state->command==TAG_PUSH,remove=state->command==TAG_DELETE;
            if(state->byName) {
                if(send(dlg,TAG_CHOICE,CB_GETCOUNT)!=1 || IsWindowVisible(GetDlgItem(dlg,TAG_CHOICE)) ||
                   IsWindowVisible(GetDlgItem(dlg,TAG_COPY_ALL)))std::exit(457);
                if(!IsWindowEnabled(GetDlgItem(dlg,IDOK)))return;
                auto detail=text(dlg,TAG_DETAILS);
                RECT box{};GetClientRect(dlg,&box);
                if(box.bottom>=px(dlg,400) || text(dlg,HEADING).find(L"v0.9.0")==std::wstring::npos ||
                   (GetWindowLongPtrW(GetDlgItem(dlg,TAG_DETAILS),GWL_STYLE)&WS_VSCROLL) ||
                   text(dlg,ROUTE_TITLE).find(L"初始化工作区")==std::wstring::npos)std::exit(466);
                if(detail.find(L"v0.9.0")==detail.npos || detail.find(L"v0.8.0")!=detail.npos ||
                   detail.find(L"轻量标签")==detail.npos || (remove && GetFocus()!=GetDlgItem(dlg,IDCANCEL)) ||
                   !snapshot(dlg,remove?L"tag-named-delete":L"tag-named-details"))std::exit(458);
                ++state->step;send(dlg,state->cancel?IDCANCEL:IDOK,BM_CLICK);return;
            }
            if(send(dlg,TAG_CHOICE,CB_GETCOUNT)==2 && !state->switched) {
                state->switched=true;
                GetWindowRect(GetDlgItem(dlg,IDOK),&state->originalConfirm);
                send(dlg,TAG_CHOICE,CB_SETCURSEL,1);
                SendMessageW(dlg,WM_COMMAND,MAKEWPARAM(TAG_CHOICE,CBN_SELCHANGE),(LPARAM)GetDlgItem(dlg,TAG_CHOICE));
                if(IsWindowEnabled(GetDlgItem(dlg,IDOK)))std::exit(194);
                return;
            }
            if(!IsWindowEnabled(GetDlgItem(dlg,IDOK)))return;
            auto detail=text(dlg,TAG_DETAILS);
            if(state->switched) {
                RECT current{};GetWindowRect(GetDlgItem(dlg,IDOK),&current);
                if(!EqualRect(&current,&state->originalConfirm) || text(dlg,HEADING).find(L"v0.9.0")==std::wstring::npos)std::exit(467);
                if(detail.find(L"v0.9.0")==std::wstring::npos || detail.find(L"轻量")==std::wstring::npos ||
                   bool(IsWindowVisible(GetDlgItem(dlg,TAG_COPY_ALL)))==remove || publish)std::exit(195);
                if(!remove && !snapshot(dlg,L"tag-multiple"))std::exit(198);
                ++state->step;send(dlg,state->cancel?IDCANCEL:remove?IDOK:TAG_COPY_ALL,BM_CLICK);return;
            }
            if(send(dlg,TAG_CHOICE,CB_GETCOUNT)!=1 || detail.find(L"v1.0.0")==std::wstring::npos ||
               detail.find(L"标签对象")==std::wstring::npos || detail.find(L"Lin Chen")==std::wstring::npos ||
               detail.find(L"发布首个稳定版本。\r\n保留置顶仓库顺序。")==std::wstring::npos ||
               IsWindowVisible(GetDlgItem(dlg,TAG_COPY_ALL)))std::exit(184);
            if((publish || remove) && GetFocus()!=GetDlgItem(dlg,IDCANCEL))std::exit(185);
            if(publish && (detail.find(L"octo-lab/desktop")==std::wstring::npos ||
               text(dlg,ROUTE_TITLE).find(L"@lin-demo")==std::wstring::npos ||
               text(dlg,ROUTE_TITLE).find(L"SOCKS5")==std::wstring::npos))std::exit(186);
            if(!snapshot(dlg,publish?L"tag-publish":remove?L"tag-delete":L"tag-details"))std::exit(187);
            ++state->step;send(dlg,publish || state->cancel?IDCANCEL:IDOK,BM_CLICK);
        } else if(state->command==LOCAL_COMMIT && GetDlgItem(dlg,BODY_INPUT)) {
            if(text(dlg,BODY_INPUT).find(L"仅选 2 / 3 行")==std::wstring::npos ||
               !IsWindowEnabled(GetDlgItem(dlg,IDOK)) || !snapshot(dlg,L"line-confirm"))std::exit(131);
            ++state->step;send(dlg,state->cancel?IDCANCEL:IDOK,BM_CLICK);
        } else if(state->command==LOG_BRANCH && GetDlgItem(dlg,NEW_BRANCH)) {
            if(text(dlg,HEADING).find(L"初始化工作区")==std::wstring::npos)std::exit(124);
            set(dlg,NEW_BRANCH,L"feature/from-history");
            if(!IsWindowEnabled(GetDlgItem(dlg,IDOK)) || !snapshot(dlg,L"branch-from-commit"))std::exit(125);
            ++state->step;send(dlg,state->cancel?IDCANCEL:IDOK,BM_CLICK);
        } else if(GetDlgItem(dlg,PICK_SWITCH) && state->step==0) {
            if(send(dlg,PICKER_LIST,LB_GETCOUNT)!=1 || IsDlgButtonChecked(dlg,PICK_SWITCH)!=BST_CHECKED ||
               !IsWindowVisible(GetDlgItem(dlg,PICK_SWITCH)) ||
               !snapshot(dlg,L"pick-target"))std::exit(96);
            send(dlg,PICKER_ADD,BM_CLICK);
            if(send(dlg,PICK_START,LB_GETCOUNT)!=2 || !IsWindowVisible(GetDlgItem(dlg,PICK_START)) ||
               IsWindowEnabled(GetDlgItem(dlg,IDOK)))std::exit(294);
            for(auto name:{L"release",L"release/preview/topic"}) {
                set(dlg,QUERY,name);
                if(IsWindowEnabled(GetDlgItem(dlg,IDOK)) || text(dlg,INFO).find(L"路径")==std::wstring::npos)std::exit(302);
            }
            set(dlg,QUERY,L"release/preview");
            if(IsWindowEnabled(GetDlgItem(dlg,IDOK)) || text(dlg,INFO).find(L"同名")==std::wstring::npos)std::exit(295);
            send(dlg,PICKER_ADD,BM_CLICK);
            if(!IsWindowVisible(GetDlgItem(dlg,PICKER_LIST)) || !IsWindowEnabled(GetDlgItem(dlg,IDOK)))std::exit(296);
            ++state->step;send(dlg,IDOK,BM_CLICK);
        } else if(GetDlgItem(dlg,BODY_INPUT) && GetDlgItem(dlg,MERGE_NOTE)) {
            bool pick=state->command==LOG_PICK;
            if(state->step!=(pick?1:0) || !IsWindowEnabled(GetDlgItem(dlg,IDOK)) ||
               text(dlg,BODY_INPUT).find(pick?L"保留置顶仓库":L"This reverts commit")==std::wstring::npos ||
               !snapshot(dlg,pick?L"cherry-pick":L"revert"))std::exit(97);
            ++state->step;send(dlg,state->cancel?IDCANCEL:IDOK,BM_CLICK);
        } else if(state->command==LOG_AMEND && GetDlgItem(dlg,BODY_INPUT)) {
            if(text(dlg,BODY_INPUT).find(L"只修改提交说明")==std::wstring::npos ||
               text(dlg,BODY_INPUT).find(L"Lin Chen")==std::wstring::npos ||
               !IsWindowEnabled(GetDlgItem(dlg,IDOK)) || !snapshot(dlg,L"amend-confirm"))std::exit(106);
            ++state->step;send(dlg,state->cancel?IDCANCEL:IDOK,BM_CLICK);
        } else if(state->command==LOG_CHECKOUT && GetDlgItem(dlg,RESET_RANGE)) {
            if(text(dlg,HEADING).find(L"检出")==std::wstring::npos ||
               text(dlg,RESET_RANGE).find(L"初始化工作区")==std::wstring::npos ||
               text(dlg,INFO).find(L"分离 HEAD")==std::wstring::npos ||
               GetFocus()!=GetDlgItem(dlg,IDCANCEL) || !snapshot(dlg,L"checkout-confirm"))std::exit(304);
            ++state->step;send(dlg,state->cancel?IDCANCEL:IDOK,BM_CLICK);
        } else if(state->command==LOCAL_COMMIT && GetDlgItem(dlg,NEW_BRANCH)) {
            if(!localView.detached || text(dlg,HEADING).find(L"HEAD")==std::wstring::npos)std::exit(305);
            set(dlg,NEW_BRANCH,L"review/old");
            if(!IsWindowEnabled(GetDlgItem(dlg,IDOK)) || !snapshot(dlg,L"checkout-create"))std::exit(306);
            ++state->step;send(dlg,IDOK,BM_CLICK);
        } else if(state->command==LOG_RESET && GetDlgItem(dlg,RESET_RANGE)) {
            if(text(dlg,HEADING).find(L"2 个提交")==std::wstring::npos ||
               text(dlg,RESET_RANGE).find(L"初始化工作区")==std::wstring::npos ||
               text(dlg,INFO).find(L"ORIG_HEAD")==std::wstring::npos ||
               GetFocus()!=GetDlgItem(dlg,IDCANCEL) || !snapshot(dlg,L"reset-confirm"))std::exit(274);
            ++state->step;send(dlg,state->cancel?IDCANCEL:IDOK,BM_CLICK);
        } else if(state->command==LOG_UNDO && GetDlgItem(dlg,ROUTE_TITLE)) {
            if(!snapshot(dlg,L"undo"))std::exit(98);
            ++state->step;send(dlg,IDOK,BM_CLICK);
        }
    }
};

// Drive the modal production dialogs while DialogBox runs its own message loop.
// Bound the wait even if Windows fails to focus one of the expected controls.
struct MergeDriver {
    int step=0;
    bool cancel=false;
    ULONGLONG deadline=0;
    bool picking=false;
    bool create=false;
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto state=reinterpret_cast<MergeDriver*>(GetPropW(owner,L"MergeDriver"));
        if(!state)return;
        auto& driver=*state;
        if(GetTickCount64()>driver.deadline)std::exit(75);
        auto dlg=GetWindow(owner,GW_ENABLEDPOPUP);
        if(!dlg || dlg==owner || !IsWindowVisible(dlg))return;
        if(driver.picking && driver.step<0 && GetDlgItem(dlg,PICKER_LIST)) {
            if(GetFocus()!=GetDlgItem(dlg,QUERY) || send(dlg,PICKER_LIST,LB_GETCOUNT)!=(driver.create?3:4) ||
               !IsWindowVisible(GetDlgItem(dlg,PICK_CURRENT)) || IsWindowVisible(GetDlgItem(dlg,PICK_SWITCH)) ||
               text(dlg,ROUTE_TITLE).find(L"origin/incoming")==std::wstring::npos ||
               !snapshot(dlg,L"pick-incoming"))std::exit(278);
            set(dlg,QUERY,L"bad..branch");
            if(IsWindowEnabled(GetDlgItem(dlg,IDOK)) || !IsWindowVisible(GetDlgItem(dlg,INFO)) ||
               !IsWindowVisible(GetDlgItem(dlg,PICK_START)))std::exit(279);
            if(driver.create) {
                set(dlg,QUERY,L"backport/issue-42");
                send(dlg,QUERY,WM_KEYDOWN,VK_DOWN);
                auto base=send(dlg,PICK_START,LB_FINDSTRINGEXACT,-1,(LPARAM)L"release/preview");
                if(base<0 || GetFocus()!=GetDlgItem(dlg,PICK_START) ||
                   send(dlg,PICK_START,LB_GETCURSEL)!=send(dlg,PICK_START,LB_FINDSTRINGEXACT,-1,(LPARAM)L"main"))std::exit(297);
                send(dlg,PICK_START,WM_KEYDOWN,VK_HOME);
                for(int i=0;i<base;++i)send(dlg,PICK_START,WM_KEYDOWN,VK_DOWN);
                if(send(dlg,PICK_START,LB_GETCURSEL)!=base)std::exit(303);
                send(dlg,PICK_SWITCH,BM_CLICK);
                if(!IsWindowEnabled(GetDlgItem(dlg,IDOK)) || IsWindowVisible(GetDlgItem(dlg,PICKER_LIST)) ||
                   !snapshot(dlg,L"pick-new"))std::exit(298);
                driver.step=0;send(dlg,IDOK,BM_CLICK);return;
            }
            set(dlg,QUERY,L"rlprv");
            if(send(dlg,PICKER_LIST,LB_GETCOUNT)!=1 || !IsWindowVisible(GetDlgItem(dlg,PICK_SWITCH)) ||
               text(dlg,IDOK).find(L"release/preview")==std::wstring::npos || !snapshot(dlg,L"pick-filtered"))std::exit(280);
            set(dlg,QUERY,L"");
            int row=int(send(dlg,PICKER_LIST,LB_GETCURSEL));
            auto key=row==0?VK_DOWN:VK_UP;
            send(dlg,QUERY,WM_KEYDOWN,key);
            if(!IsWindowVisible(GetDlgItem(dlg,PICK_SWITCH)))std::exit(281);
            send(dlg,QUERY,WM_KEYDOWN,key==VK_DOWN?VK_UP:VK_DOWN);
            if(!IsWindowVisible(GetDlgItem(dlg,PICK_CURRENT)) ||
               text(dlg,IDOK).find(L"main")==std::wstring::npos)std::exit(282);
            driver.step=0;send(dlg,IDOK,BM_CLICK);
        } else if(driver.step<0 && GetDlgItem(dlg,PICKER_LIST)) {
            if(text(dlg,IDCANCEL)!=L"取消" || GetDlgItem(dlg,PICKER_ADD))std::exit(92);
            if(driver.step==-4){driver.step=3;send(dlg,IDCANCEL,BM_CLICK);return;}
            if(driver.step==-3 && IsWindowEnabled(GetDlgItem(dlg,IDOK))) {
                if(text(dlg,INFO).find(L"1 个文件冲突")==std::wstring::npos || !snapshot(dlg,L"merge-source"))std::exit(88);
                set(dlg,QUERY,L"stable");
                if(IsWindowEnabled(GetDlgItem(dlg,IDOK)))std::exit(89);
                ++driver.step;
            } else if(driver.step==-2 && text(dlg,INFO).find(L"已包含")!=std::wstring::npos) {
                if(IsWindowEnabled(GetDlgItem(dlg,IDOK)))std::exit(90);
                set(dlg,QUERY,L"incoming");++driver.step;
            } else if(driver.step==-1 && IsWindowEnabled(GetDlgItem(dlg,IDOK))) {
                ++driver.step;send(dlg,IDOK,BM_CLICK);
            }
        } else if(driver.step==0 && GetDlgItem(dlg,CONFLICT_EDITOR)) {
            std::wstring source;
            CHARRANGE selection{};
            send(dlg,CONFLICT_EDITOR,EM_EXGETSEL,0,(LPARAM)&selection);
            if(!conflictText(dlg,source) || source.find(L"current")==std::wstring::npos ||
               source.find(L"incoming")==std::wstring::npos || selection.cpMin!=selection.cpMax)std::exit(76);
            if(driver.picking && (text(dlg,ROUTE_TITLE).find(L"origin/incoming")==std::wstring::npos ||
               !snapshot(dlg,driver.create?L"pick-new-conflict":L"pick-conflict")))std::exit(283);
            send(dlg,CONFLICT_EDITOR,EM_SETSEL,0,-1);
            send(dlg,CONFLICT_EDITOR,EM_REPLACESEL,TRUE,(LPARAM)(driver.create?L"新分支的解决结果\r":L"已合并两侧内容\r"));
            ++driver.step;
            send(dlg,IDOK,BM_CLICK);
        } else if(driver.step==1 && GetDlgItem(dlg,MERGE_NOTE)) {
            if(driver.create && (text(dlg,INFO).find(L"release/preview")==std::wstring::npos ||
               text(dlg,HEADING).find(L"backport/issue-42")==std::wstring::npos ||
               text(dlg,IDOK)!=L"新建并拣选" || !snapshot(dlg,L"pick-new-confirm")))std::exit(299);
            if(driver.picking && !driver.create && (text(dlg,INFO).find(L"更新工作区")==std::wstring::npos ||
               text(dlg,ROUTE_TITLE).find(L"origin/incoming")==std::wstring::npos ||
               text(dlg,MERGE_NOTE).find(L"Lin Chen")==std::wstring::npos ||
               !snapshot(dlg,L"pick-confirm")))std::exit(284);
            ++driver.step;
            send(dlg,driver.cancel?IDCANCEL:IDOK,BM_CLICK);
        }
    }
};

// Outside modal dialogs the fixture drives controls synchronously. Service the
// paint queue without consuming commands, simulated input, or driver timers.
void pumpFixturePaint() {
    MSG msg{};
    for(int i=0;i<64 && PeekMessageW(&msg,nullptr,WM_PAINT,WM_PAINT,PM_REMOVE);++i) {
        if(msg.message==WM_QUIT){PostQuitMessage(int(msg.wParam));break;}
        DispatchMessageW(&msg);
    }
}
#include "windows_foldout.inc"
#include "windows_scrollbars.inc"
bool snapshot(HWND window,const wchar_t* name) {
    if(!IsZoomed(window) && !std::wstring_view(name).starts_with(L"foldout-") && std::wstring_view(name)!=L"group-options")ShowWindow(window,SW_SHOWNOACTIVATE);
    pumpFixturePaint();
    RedrawWindow(window,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_ALLCHILDREN|RDW_UPDATENOW);
    RECT rect{};
    GetClientRect(window,&rect);
    auto dc=GetDC(window);
    auto target=CreateCompatibleDC(dc);
    auto image=CreateCompatibleBitmap(dc,rect.right,rect.bottom);
    auto previous=SelectObject(target,image);
    bool ok=PrintWindow(window,target,PW_CLIENTONLY)!=FALSE;
    auto screen=std::wstring_view(name);
    if(ok && (screen==L"completion-emoji" || screen==L"code-emoji-selected" || screen==L"code-emoji-find")) {
        // Neither the selected background nor monochrome text should have
        // warm skin-tone pixels. Inspect only the glyph, not adjacent syntax.
        bool list=screen==L"completion-emoji";
        int id=list?HINT_LIST:PATCH_VIEW;
        RECT cell{};
        if(list) {
            send(window,id,LB_GETITEMRECT,0,LPARAM(&cell));
            cell.left+=px(window,10);cell.right=cell.left+px(window,20);
        } else {
            auto& projection=patchView.projections.at(0);
            const auto& icon=projection.icons.at(0);
            auto& line=patchView.lines.at(projection.line);
            send(window,id,LB_GETITEMRECT,patchView.rowOf[projection.line],LPARAM(&cell));
            auto coord=[&](int offset) {
                auto prefix=patchView.visibleText(line).substr(0,patchView.visibleColumn(line,offset));
                return patchView.gutter(window)+patchView.codePadding(window)+labelWidth(target,prefix,uiFonts(window).mono);
            };
            cell.left=coord(icon.start);cell.right=coord(icon.end);
        }
        MapWindowPoints(GetDlgItem(window,id),window,reinterpret_cast<POINT*>(&cell),2);
        int warm=0;
        for(int y=cell.top;y<cell.bottom;++y)for(int x=cell.left;x<cell.right;++x) {
            auto color=GetPixel(target,x,y);
            if(GetRValue(color)>GetBValue(color)+36 && GetRValue(color)>GetGValue(color)+8)++warm;
        }
        std::cout<<"Color glyph warm pixels="<<warm<<" completion="<<list<<std::endl;
        if(warm<3){std::cerr<<"Missing color glyph in native window"<<std::endl;ok=false;}
    }
    if(ok && (screen==L"worktree-branches-all" || screen==L"worktree-branches-hover" ||
              screen==L"worktree-branches-end"))
        ok=checkScrollImage(window,target,HINT_LIST,true,screen==L"worktree-branches-hover");
    if(ok && screen==L"menu-compact")ok=checkScrollImage(window,target,MENU_PANE,true);
    if(ok && screen==L"stash-search")ok=checkScrollImage(window,target,PATCH_VIEW,false);
    if(ok && screen==L"repository-settings-scroll")ok=checkScrollImage(window,target,RULES_EDITOR,true);
    if(ok && (screen==L"commit-profiles" || screen==L"commit-profiles-warning" || screen==L"commit-profiles-repository")) {
        auto checkbox=GetDlgItem(window,OPT_CUSTOM);
        RECT r{};GetClientRect(checkbox,&r);
        POINT point{px(window,4),r.bottom/2-px(window,3)};
        MapWindowPoints(checkbox,window,&point,1);
        bool checked=screen!=L"commit-profiles-repository";
        if((IsDlgButtonChecked(window,OPT_CUSTOM)==BST_CHECKED)!=checked ||
           GetPixel(target,point.x,point.y)!=(checked?blue:surface)) {
            std::cerr<<"Commit identity checkbox appearance differs from state"<<std::endl;ok=false;
        }
    }
    bool savingIdentity=screen==L"repository-settings" || screen==L"repository-settings-inherit";
    bool removeTree=screen.starts_with(L"worktree-remove"),restoreTree=screen.starts_with(L"worktree-restore");
    bool deleteTag=screen==L"tag-named-delete" || screen==L"tag-delete";
    bool tagPrimary=screen==L"tag-publish" || screen==L"tag-details" || screen==L"tag-named-details";
    if(ok && (deleteTag || tagPrimary || removeTree || restoreTree || screen==L"branch-delete" || savingIdentity || screen==L"rebase-fast-forward" || screen==L"rebase-undo" || screen==L"merge-abort")) {
        POINT point{px(window,12),px(window,12)};
        MapWindowPoints(GetDlgItem(window,IDOK),window,&point,1);
        auto expected=(tagPrimary || restoreTree || savingIdentity || screen==L"rebase-fast-forward")?blue:RGB(199,34,53);
        if(GetPixel(target,point.x,point.y)!=expected) {
            std::cerr<<"Unexpected confirmation color"<<std::endl;ok=false;
        }
    }
    if(ok && (screen==L"account-switch" || screen==L"proxy-template" || screen==L"tag-multiple")) {
        auto box=GetDlgItem(window,screen==L"account-switch"?FILTER_GROUP:screen==L"proxy-template"?PROXY_MODE:TAG_CHOICE);
        RECT r{};GetClientRect(box,&r);
        POINT point{px(window,5),r.bottom/2};MapWindowPoints(box,window,&point,1);
        if(GetPixel(target,point.x,point.y)!=surface) {
            std::cerr<<"Unexpected combo background"<<std::endl;ok=false;
        }
    }
    if(ok && (screen==L"changes-paths" || screen==L"history-file" || screen==L"preview-pull")) {
        auto button=GetDlgItem(window,DIFF_COPY);
        RECT r{};GetClientRect(button,&r);
        MapWindowPoints(button,window,reinterpret_cast<POINT*>(&r),2);
        int mid=(r.top+r.bottom)/2;
        bool green=false,amber=false;
        for(int x=r.left+px(window,4);x<r.left+px(window,20);++x)
            for(int y=mid-px(window,8);y<mid+px(window,8);++y) {
                auto c=GetPixel(target,x,y);
                if(GetRValue(c)>GetGValue(c)+24 && GetGValue(c)>GetBValue(c)+40)amber=true;
                if(GetGValue(c)>GetRValue(c)+32 && GetGValue(c)>GetBValue(c)+15)green=true;
            }
        if(!green && !(screen==L"preview-pull" && amber)){std::cerr<<"Missing diff file status icon"<<std::endl;ok=false;}
    }
    if(ok && screen==L"group-long") {
        auto box=GetDlgItem(window,FILTER_GROUP);
        RECT r{};GetClientRect(box,&r);
        MapWindowPoints(box,window,reinterpret_cast<POINT*>(&r),2);
        bool count=false;
        for(int x=r.right-px(window,40);x<r.right-px(window,32);++x)
            for(int y=r.top+px(window,5);y<r.bottom-px(window,5);++y)
                if(GetPixel(target,x,y)==muted)count=true;
        if(!count){std::cerr<<"Missing account count beside long group name"<<std::endl;ok=false;}
    }
    if(ok && screen==L"group-options") {
        RECT first{},second{};
        SendMessageW(window,LB_GETITEMRECT,0,LPARAM(&first));
        SendMessageW(window,LB_GETITEMRECT,1,LPARAM(&second));
        int x=px(window,6);
        auto a=GetPixel(target,x,(first.top+first.bottom)/2),b=GetPixel(target,x,(second.top+second.bottom)/2);
        if(a!=highlight || b!=surface) {
            std::cerr<<"Unexpected group colors "<<a<<" / "<<b<<" expected "<<highlight<<" / "<<surface<<std::endl;
            ok=false;
        }
    }
    if(ok && restoreTree) {
        auto combo=GetDlgItem(window,TREE_ARCHIVES);
        RECT r{};GetClientRect(combo,&r);
        POINT point{px(window,5),r.bottom/2};MapWindowPoints(combo,window,&point,1);
        if(!IsWindowVisible(GetDlgItem(window,LIB_REVEAL)) || GetPixel(target,point.x,point.y)!=surface) {
            std::cerr<<"Unexpected recovery selector or folder button"<<std::endl;ok=false;
        }
    }
    if(ok && (screen==L"drag-squash" || screen==L"drag-reorder" || screen==L"reorder-keyboard")) {
        bool squash=screen==L"drag-squash";
        RECT row{};
        if(send(window,ITEMS,LB_GETITEMRECT,squash?0:1,LPARAM(&row))==LB_ERR)return false;
        POINT p{squash?1L:row.right/2,squash?(row.top+row.bottom)/2:row.bottom-1};
        MapWindowPoints(GetDlgItem(window,ITEMS),window,&p,1);
        auto pixel=GetPixel(target,p.x,p.y);
        if(pixel!=accent) {
            std::cerr<<"Missing drop indicator at "<<p.x<<","<<p.y<<" got "<<pixel<<" expected "<<accent<<std::endl;
            ok=false;
        }
    }
    if(ok && screen==L"repository-drop") {
        auto button=GetDlgItem(window,IDOK);
        RECT box{};GetClientRect(button,&box);
        POINT p{px(window,9),box.bottom/2};
        MapWindowPoints(button,window,&p,1);
        if(GetPixel(target,p.x,p.y)!=blue) {
            std::cerr<<"Repository drop should have a primary action"<<std::endl;ok=false;
        }
    }
    if(ok && screen==L"checkout-progress") {
        auto button=GetDlgItem(window,BRANCH_PICK);
        RECT box{};GetClientRect(button,&box);
        int edge=1+(box.right-2)*branchProgress.percent/100;
        POINT mark{edge,box.bottom-1};MapWindowPoints(button,window,&mark,1);
        if(GetPixel(target,mark.x-3,mark.y)!=RGB(111,190,255) || GetPixel(target,mark.x+3,mark.y)!=toolbar) {
            std::cerr<<"Missing checkout progress strip at "<<branchProgress.percent<<"%"<<std::endl;ok=false;
        }
    }
    if(ok && (screen==L"drop-target" || screen==L"drop-current" || screen==L"drop-pull-target" ||
              screen==L"drop-create" || screen==L"drop-create-only")) {
        int y=historyDrag.overNew?px(window,46):historyDrag.rowsTop(window)+(historyDrag.over-historyDrag.top)*historyDrag.rowHeight(window);
        POINT p{px(window,6),y+px(window,16)};
        MapWindowPoints(historyDrag.panel,window,&p,1);
        if(GetPixel(target,p.x,p.y)!=blue) {
            std::cerr<<"Missing branch highlight at "<<p.x<<","<<p.y<<std::endl;
            ok=false;
        }
    }
    if(ok && screen.starts_with(L"foldout-")) {
        auto panel=HWND(GetPropW(GetDlgItem(window,REPOSITORY),L"MyGitHub.Foldout"));
        if(!panel)panel=HWND(GetPropW(GetDlgItem(window,BRANCH_PICK),L"MyGitHub.Foldout"));
        if(!panel)panel=HWND(GetPropW(GetDlgItem(window,WORKTREE_PICK),L"MyGitHub.Foldout"));
        ok=panel && printFoldout(window,target,panel);
    }
    if(ok && screen.starts_with(L"menu-")) {
        // Verify both hit testing and the actual dialog image, including
        // sibling clipping. A highlighted caption alone is insufficient.
        HWND list=menuPane.list;
        RECT box{},row{};
        GetWindowRect(list,&box);
        MapWindowPoints(nullptr,window,reinterpret_cast<POINT*>(&box),2);
        int n=menuPane.current();
        ok=titleBar.openMenu && IsWindowVisible(list) && menuPane.selectable(n) &&
           send(window,MENU_PANE,LB_GETITEMRECT,n,LPARAM(&row))!=LB_ERR;
        POINT sample{row.left+4,row.top+4};
        MapWindowPoints(list,window,&sample,1);
        auto hit=ChildWindowFromPointEx(window,sample,CWP_SKIPINVISIBLE);
        auto color=GetPixel(target,sample.x,sample.y);
        ok=ok && hit==list && color==blue;
        if(!ok)std::cerr<<"Menu overlay "<<titleBar.openMenu<<" row "<<n<<" hit "<<GetDlgCtrlID(hit)
                        <<" bounds "<<box.left<<","<<box.top<<","<<box.right<<","<<box.bottom
                        <<" pixel "<<color<<" expected "<<blue<<std::endl;
    }
    if(ok && (screen==L"binary-pull" || screen==L"binary-sync")) {
        POINT sample{-px(window,8),px(window,12)};
        MapWindowPoints(GetDlgItem(window,BINARY_VIEW),window,&sample,1);
        if(GetPixel(target,sample.x,sample.y)!=surface) {
            std::cerr<<"Binary preview pane background mismatch"<<std::endl;ok=false;
        }
    }
    if(ok && screen.starts_with(L"preview-search-")) {
        RECT bar{};
        GetWindowRect(GetDlgItem(window,DIFF_QUERY),&bar);
        MapWindowPoints(nullptr,window,reinterpret_cast<POINT*>(&bar),2);
        // The margin just outside the text field should share its paper color.
        if(GetPixel(target,bar.left-px(window,29),(bar.top+bar.bottom)/2)!=surface) {
            std::cerr<<"PR search bar background mismatch"<<std::endl;ok=false;
        }
    }
    if(ok && screen==L"title-hover") {
        auto color=GetPixel(target,rect.right-px(window,8),px(window,12));
        if(color!=RGB(232,17,35)) {
            std::cerr<<"Close hover mismatch "<<color<<std::endl;
            ok=false;
        }
    }
    if(ok && (screen==L"changes-multiple" || screen==L"changes-multiple-lines")) {
        auto list=GetDlgItem(window,ITEMS);
        for(int i=0;i<3;++i) {
            RECT row{};
            if(send(window,ITEMS,LB_GETITEMRECT,i,(LPARAM)&row)==LB_ERR){ok=false;break;}
            POINT sample{row.left+2,row.top+2};
            MapWindowPoints(list,window,&sample,1);
            auto color=GetPixel(target,sample.x,sample.y);
            if((color==blue)!=(i!=1)) {
                std::cerr<<"Unexpected highlight in Changes row "<<i<<" color "<<color<<std::endl;
                ok=false;
            }
        }
    }
    if(ok && screen==L"clone-progress") {
        int y=rect.bottom*2/5+px(window,2);
        ok=GetPixel(target,rect.right/2-px(window,100),y)==blue &&
           GetPixel(target,rect.right/2+px(window,220),y)==border();
    }
    if(ok && screen==L"history-tag-stack") {
        RECT row{};
        ok=send(window,ITEMS,LB_GETITEMRECT,1,(LPARAM)&row)!=LB_ERR;
        MapWindowPoints(GetDlgItem(window,ITEMS),window,reinterpret_cast<POINT*>(&row),2);
        auto mid=(row.top+row.bottom)/2;
        int edge=row.right-px(window,12)-(rows.at(1).value("onOrigin",true)?0:px(window,28));
        auto back=GetPixel(target,edge-px(window,3),mid);
        auto gap=GetPixel(target,edge-px(window,6),mid);
        auto front=GetPixel(target,edge-px(window,9),mid);
        if(back==CLR_INVALID || back!=front || gap==back) {
            std::cerr<<"Missing stacked tag indicator "<<front<<" / "<<gap<<" / "<<back<<std::endl;ok=false;
        }
    }
    if(ok && screen==L"tag-pending-history") {
        RECT row{};
        ok=send(window,ITEMS,LB_GETITEMRECT,1,(LPARAM)&row)!=LB_ERR;
        POINT point{row.right-px(window,18),(row.top+row.bottom)/2};
        MapWindowPoints(GetDlgItem(window,ITEMS),window,&point,1);
        auto badge=GetPixel(target,point.x,point.y);
        ok=ok && badge!=CLR_INVALID && badge!=surface && badge!=canvas;
    }
    if(ok && (screen==L"history-outgoing" || screen==L"history-web" || screen==L"history-tags-narrow")) {
        auto list=GetDlgItem(window,ITEMS);
        RECT row{};
        ok=send(window,ITEMS,LB_GETITEMRECT,0,(LPARAM)&row)!=LB_ERR;
        POINT sample[]={{row.left+px(window,4),(row.top+row.bottom)/2},
                        {row.right-px(window,18),(row.top+row.bottom)/2}};
        MapWindowPoints(list,window,sample,2);
        auto first=GetPixel(target,sample[0].x,sample[0].y);
        auto badge=GetPixel(target,sample[1].x,sample[1].y);
        ok=ok && first!=CLR_INVALID && badge!=CLR_INVALID && (first!=badge)==(screen!=L"history-web");
        if(!ok)std::cerr<<"Unexpected outgoing commit badge "<<first<<" / "<<badge<<std::endl;
    }
    if(ok && (screen==L"history-range" || screen==L"history-disjoint")) {
        int n=screen==L"history-range"?2:3;
        for(int i=0;i<n;++i) {
            RECT row{};
            if(send(window,ITEMS,LB_GETITEMRECT,i,(LPARAM)&row)==LB_ERR){ok=false;break;}
            POINT sample{row.left+2,row.top+2};
            MapWindowPoints(GetDlgItem(window,ITEMS),window,&sample,1);
            if((GetPixel(target,sample.x,sample.y)==blue)!=(n==2 || i!=1))ok=false;
        }
    }
    if(ok && (screen==L"history" || screen==L"history-file")) {
        for(int id:{ITEMS,LOG_FILES}) {
            auto list=GetDlgItem(window,id);
            RECT row{};
            auto selected=send(window,id,LB_GETCURSEL);
            if(selected<0 || send(window,id,LB_GETITEMRECT,selected,(LPARAM)&row)==LB_ERR){ok=false;break;}
            POINT sample{row.left+2,row.top+2};
            MapWindowPoints(list,window,&sample,1);
            bool focused=id==(screen==L"history"?ITEMS:LOG_FILES);
            if(GetPixel(target,sample.x,sample.y)!=(focused?blue:highlight)) {
                std::cerr<<"History focus mismatch for list "<<id<<std::endl;
                ok=false;
            }
        }
    }
    if(ok && (screen==L"picture-swipe" || screen==L"picture-blend" || screen==L"picture-difference")) {
        auto bounds=imageReview.bounds;
        POINT origin{bounds.left,bounds.top};
        MapWindowPoints(GetDlgItem(window,PIC_VIEW),window,&origin,1);
        auto sample=[&](int x,int y,COLORREF expected) {
            auto actual=GetPixel(target,origin.x+x,origin.y+y);
            if(actual!=expected) {
                std::cerr<<"Image pixel "<<x<<","<<y<<" is "<<actual<<" expected "<<expected<<std::endl;
                ok=false;
            }
        };
        if(screen==L"picture-swipe") {
            sample(145,45,RGB(82,176,219));sample(205,45,RGB(238,137,111));
        } else if(screen==L"picture-blend")sample(180,45,RGB(144,160,176));
        else {sample(180,45,RGB(156,39,108));sample(180,75,RGB(0,0,0));}
    }
    if(ok && std::wstring_view(name)==L"stash-search") {
        auto list=GetDlgItem(window,PATCH_VIEW);
        RECT item{};
        auto row=patchView.rowOf.at(patchView.hits.at(0).line);
        if(SendMessageW(list,LB_GETITEMRECT,row,(LPARAM)&item)==LB_ERR)std::exit(179);
        POINT origin{};
        MapWindowPoints(list,window,&origin,1);
        int mid=origin.x+patchView.width(window)/2;
        int y=origin.y+item.top+3;
        if(GetScrollPos(list,SB_HORZ)<=0 || GetPixel(target,mid,y)!=border() ||
           GetPixel(target,mid+patchView.gutter(window),y)!=border()) {
            std::cerr<<"Scrolled split gutter mismatch at "<<mid<<","<<y
                <<" scroll="<<GetScrollPos(list,SB_HORZ)<<" color="<<GetPixel(target,mid,y)
                <<" expected="<<border()<<std::endl;
            ok=false;
        }
    }
    SelectObject(target,previous);
    {
        Gdiplus::Bitmap bitmap(image,nullptr);
        CLSID png{0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
        auto path=std::wstring(L"screenshots/")+(dark?L"dark-":L"light-")+name+L".png";
        ok=bitmap.Save(path.c_str(),&png,nullptr)==Gdiplus::Ok && ok;
    }
    DeleteObject(image);DeleteDC(target);ReleaseDC(window,dc);
    return ok;
}

bool mergeBannerHidden(HWND h) {
    return !historyNotice.visible() && !IsWindowVisible(GetDlgItem(h,HISTORY_NOTICE)) &&
        !IsWindowVisible(GetDlgItem(h,HISTORY_UNDO)) && !IsWindowVisible(GetDlgItem(h,HISTORY_DISMISS));
}
bool mergeBanner(HWND h,std::wstring_view from,bool current=false) {
    // A cleanup or LFS warning must never be obscured by a success message.
    auto status=text(h,STATUS);
    for(auto warning:{L"清理合并状态失败",L"未完成 LFS 检查",L"LFS 原件待检出"})
        if(status.find(warning)!=status.npos)return false;
    auto title=historyNotice.title,caption=text(h,HISTORY_NOTICE);
    if(localView.merging() || !historyNotice.visible() || !historyNotice.current() || historyNotice.action ||
       !IsWindowVisible(GetDlgItem(h,HISTORY_NOTICE)) || !IsWindowVisible(GetDlgItem(h,HISTORY_DISMISS)) ||
       !IsWindowEnabled(GetDlgItem(h,HISTORY_DISMISS)) || IsWindowVisible(GetDlgItem(h,HISTORY_UNDO)) ||
       !caption.starts_with(title) || (title.find(L"已是最新")!=title.npos)!=current)return false;
    if(!from.empty()) {
        auto source=title.find(from);
        if(source==title.npos)return false;
        // "main" within "origin/main" alone is not a destination label.
        title.erase(source,from.size());
    }
    auto branch=wide(desktop.version.value("branch",""));
    return !branch.empty() && title.find(branch)!=title.npos;
}

#include "windows_diff_header.inc"
#include "windows_section_navigation.inc"
#include "windows_file_jump.inc"
#include "windows_history_range.inc"
#include "windows_commit_jump.inc"
#include "windows_tag_menu.inc"
#include "windows_pending_tags.inc"
#include "windows_range_details.inc"
#include "windows_move_preview.inc"
#include "windows_pick_series.inc"
#include "windows_squash.inc"
#include "windows_reorder.inc"
#include "windows_rebase_queue.inc"
#include "windows_rebase.inc"
#include "windows_merge_continue.inc"
#include "windows_external_rebase.inc"
#include "windows_external_pick.inc"
#include "windows_worktrees.inc"
#include "windows_remove_worktree.inc"
#include "windows_branch_worktree.inc"
#include "windows_branch_actions.inc"
#include "windows_merge_abort.inc"
#include "windows_picker.inc"
#include "windows_check_popover.inc"
#include "windows_branch_pulls.inc"
#include "windows_pull_worktree.inc"
#include "windows_drop.inc"
#include "windows_repository_settings.inc"
#include "windows_listed_settings.inc"
#include "windows_listed_worktrees.inc"
#include "windows_branch_start.inc"
#include "windows_compare.inc"
#include "windows_add_local.inc"
#include "windows_repository_drop.inc"
#include "windows_account_repositories.inc"
#include "windows_diff_text.inc"
#include "windows_patch_text.inc"
#include "windows_preview_files.inc"
#include "windows_preview.inc"
#include "windows_new_repository.inc"
#include "windows_repository_profiles.inc"
#include "windows_repository_account.inc"
#include "windows_listed_account.inc"
#include "windows_account_worktree.inc"
#include "windows_repository_status.inc"
#include "windows_tracking_sync.inc"
#include "windows_sync_panel.inc"
#include "windows_sync_preview.inc"
#include "windows_fetch_progress.inc"
#include "windows_automatic_fetch.inc"
#include "windows_reclone.inc"
#include "windows_clone.inc"
#include "windows_signin.inc"
#include "windows_preferences.inc"
#include "windows_prompts.inc"
#include "windows_stash_catalog.inc"
#include "windows_tools.inc"
#include "windows_panes.inc"
#include "windows_commit.inc"
#include "windows_commit_button.inc"
#include "windows_commit_address.inc"
#include "windows_commit_push.inc"
#include "windows_completion.inc"
#include "windows_draft_edits.inc"
#include "windows_filter.inc"
#include "windows_paths.inc"
#include "windows_ignore.inc"
#include "windows_discard.inc"
#include "windows_file_menu.inc"
#include "windows_images.inc"
#include "windows_binary.inc"
#include "windows_large_files.inc"
#include "windows_submodule.inc"
#include "windows_title.inc"
#include "windows_fullscreen.inc"
#include "windows_zoom.inc"
#include "windows_branch_badge.inc"
#include "windows_checkout_progress.inc"
#include "windows_clean_pull.inc"
#include "windows_recent_commit.inc"
#include "windows_proxy_assignment.inc"
#include "windows_choices.inc"
#include "windows_menu.inc"
#include "windows_shortcuts.inc"
#include "windows_diff_options.inc"
#include "windows_diff_transition.inc"
#include "windows_commit_links.inc"
#include "windows_history_subject.inc"
#include "windows_context.inc"
#include "windows_diff_groups.inc"
#include "windows_default_update.inc"
int captureWindows(bool night,int rebasePhase=0) {
    if(FAILED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)))return 228;
    struct FixtureApartment {~FixtureApartment(){CoUninitialize();}} apartment;
    app=GetModuleHandleW(nullptr);
    // Never let PrintWindow receive a frozen replacement window on a slow VM.
    DisableProcessWindowsGhosting();
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    InitCommonControls();
    if(!LoadLibraryW(L"Msftedit.dll"))return 20;
    ULONG_PTR token=0;
    Gdiplus::GdiplusStartupInput options;
    if(Gdiplus::GdiplusStartup(&token,&options,nullptr)!=Gdiplus::Ok)return 21;
    externalTools.editors={{L"Visual Studio Code",L"C:\\Program Files\\Microsoft VS Code\\Code.exe"},
                           {L"Sublime Text",L"C:\\Program Files\\Sublime Text\\sublime_text.exe"}};
    fixtureSystemDark=night;dark=night;applyPalette();
    auto h=CreateDialogW(app,MAKEINTRESOURCEW(MAIN),nullptr,mainProc);
    if(!h)return 22;
    SetWindowPos(h,nullptr,0,0,1160,768,SWP_NOZORDER);
    auto settle=[&] {
        for(int i=0;i<500 && desktop.task.valid();++i){pumpFixturePaint();Sleep(10);desktop.poll(h);}
        return !desktop.task.valid();
    };
    if(rebasePhase) {
        ShowWindow(h,SW_SHOWNOACTIVATE);
        accounts={Json{{"id","101"},{"login","lin-demo"},{"mode","direct"}}};
        selectAccount(h,0);
        bool ok=rebaseWindows(h,night,settle,rebasePhase);
        DestroyWindow(h);Gdiplus::GdiplusShutdown(token);
        return ok?0:349;
    }
    if(!snapshot(h,L"welcome") || !titleWindows(h,false))return 23;
    SetWindowPos(h,nullptr,0,0,840,560,SWP_NOZORDER);
    if(!snapshot(h,L"welcome-small"))return 23;
    SetWindowPos(h,nullptr,0,0,1160,768,SWP_NOZORDER);
    OptionsForm emptyOptions;
    auto optionsWindow=CreateDialogParamW(app,MAKEINTRESOURCEW(OPTIONS_DIALOG),h,optionsProc,(LPARAM)&emptyOptions);
    if(!optionsWindow || !snapshot(optionsWindow,L"options-empty") || IsWindowVisible(GetDlgItem(optionsWindow,ITEMS)) ||
       !IsWindowVisible(GetDlgItem(optionsWindow,OPT_EMPTY)) || IsWindowEnabled(GetDlgItem(optionsWindow,TEST_BUTTON)))return 251;
    DestroyWindow(optionsWindow);
    signInWindows(h);
    Editor editor;editor.data=Json::object();editor.quick=true;
    auto dialog=CreateDialogParamW(app,MAKEINTRESOURCEW(ACCOUNT),h,editProc,(LPARAM)&editor);
    if(!dialog || !snapshot(dialog,L"account"))return 24;
    auto shown=[&](int id){return IsWindowVisible(GetDlgItem(dialog,id))!=FALSE;};
    if(!shown(WEB_HINT) || shown(TOKEN_INPUT) || shown(SERVER) || !shown(NETWORK_HINT) ||
       IsDlgButtonChecked(dialog,AUTH_WEB)!=BST_CHECKED || editor.task.valid())return 254;
    bool setup=mygh::exchangeOrigin().empty() && mygh::defaultClient().empty();
    if(shown(WEB_SETUP_HINT)!=setup || shown(DEVICE_LOGIN)==setup ||
       (setup && text(dialog,IDOK).find(L"设置")==std::wstring::npos))return 225;
    SetActiveWindow(dialog);
    send(dialog,NET_HTTP,BM_CLICK);
    if(accountRoute(dialog)!=1 || !shown(PORT_INPUT))return 255;
    send(dialog,NET_SOCKS,BM_CLICK);
    send(dialog,TEST_BUTTON,BM_CLICK);
    if(editor.task.valid() || text(dialog,INFO).find(L"端口")==std::wstring::npos || !shown(SERVER))return 255;
    set(dialog,SERVER,L"127.0.0.1");set(dialog,PORT_INPUT,L"1080");
    send(dialog,AUTH_TOKEN,BM_CLICK);
    if(!shown(TOKEN_INPUT) || shown(WEB_HINT) || shown(WEB_SETUP_HINT) || !shown(AUTH_VERIFY) ||
       !snapshot(dialog,L"account-token"))return 201;
    send(dialog,SSH_MODE,BM_CLICK);
    if(!shown(SSH_REPO) || shown(TOKEN_INPUT) || shown(AUTH_VERIFY) || !snapshot(dialog,L"account-ssh"))return 202;
    send(dialog,AUTH_WEB,BM_CLICK);
    if(!shown(WEB_HINT) || shown(SSH_REPO) || shown(TOKEN_INPUT) || text(dialog,SERVER)!=L"127.0.0.1" ||
       accountRoute(dialog)!=2 || !snapshot(dialog,L"account-proxy"))return 203;
    fillRoute(dialog,{{"mode","http"},{"host","localhost"},{"port",8080}},true);
    if(accountRoute(dialog)!=1 || text(dialog,PORT_INPUT)!=L"8080")return 209;
    send(dialog,NET_DIRECT,BM_CLICK);
    if(accountRoute(dialog)!=0 || shown(USER_INPUT) || !shown(NETWORK_HINT))return 210;
    editor.data["client"]="example_client_id";
    updateMode(dialog,editor.data);
    if(!shown(DEVICE_LOGIN) || shown(WEB_SETUP_HINT) || text(dialog,IDOK)!=L"继续登录 GitHub.com")return 229;
    DestroyWindow(dialog);
    DeviceFlow setupFlow;
    auto setupDialog=CreateDialogParamW(app,MAKEINTRESOURCEW(DEVICE_DIALOG),h,deviceProc,(LPARAM)&setupFlow);
    if(!setupDialog || IsWindowEnabled(GetDlgItem(setupDialog,IDOK)) ||
       !snapshot(setupDialog,L"oauth-setup"))return 226;
    set(setupDialog,OAUTH_FIELD,L"invalid id");
    SendMessageW(setupDialog,WM_COMMAND,IDOK,0);
    if(IsWindowEnabled(GetDlgItem(setupDialog,IDOK)) || setupFlow.task.valid())return 227;
    set(setupDialog,OAUTH_FIELD,L"example_client_id");
    if(!IsWindowEnabled(GetDlgItem(setupDialog,IDOK)) || setupFlow.task.valid())return 228;
    // Switch to the preset view without actually posting the automatic network request.
    setupFlow.automatic=true;
    setupFlow.route={{"mode","socks5"}};
    setupFlow.devicePage(setupDialog,false);
    if(IsWindowVisible(GetDlgItem(setupDialog,OAUTH_FIELD)) || IsWindowVisible(GetDlgItem(setupDialog,REGISTER_APP)) ||
       !IsWindowVisible(GetDlgItem(setupDialog,DEVICE_TIME)) || IsWindowVisible(GetDlgItem(setupDialog,LOGIN_LINK)))return 293;
    std::promise<Json> deviceReply;
    setupFlow.task=deviceReply.get_future();
    deviceReply.set_value(Json{{"ok",true},{"device","synthetic"},{"code","DEMO-CODE"},{"expires",600},{"interval",60}});
    SendMessageW(setupDialog,WM_TIMER,5,0);
    if(IsWindowVisible(GetDlgItem(setupDialog,OAUTH_FIELD)) || IsWindowVisible(GetDlgItem(setupDialog,REGISTER_APP)) ||
       !IsWindowVisible(GetDlgItem(setupDialog,VERIFY_CODE)) || text(setupDialog,VERIFY_CODE)!=L"DEMO-CODE" ||
       text(setupDialog,DEVICE_TIME).find(L"10:00")==std::wstring::npos ||
       text(setupDialog,INFO).find(L"SOCKS5")==std::wstring::npos ||
       !snapshot(setupDialog,L"oauth-code"))return 248;
    if(!IsWindowVisible(GetDlgItem(setupDialog,LOGIN_LINK)) || !IsWindowVisible(GetDlgItem(setupDialog,COPY_DEVICE)))return 292;
    send(setupDialog,COPY_DEVICE,BM_CLICK);
    checkLoginClipboard(setupDialog,L"DEMO-CODE");
    send(setupDialog,LOGIN_LINK,BM_CLICK);
    checkLoginClipboard(setupDialog,L"https://github.com/login/device");
    setupFlow.end=GetTickCount64();
    auto sequence=GetClipboardSequenceNumber();
    send(setupDialog,COPY_DEVICE,BM_CLICK);
    if(GetClipboardSequenceNumber()!=sequence)return 294;
    SendMessageW(setupDialog,WM_TIMER,5,0);
    if(IsWindowVisible(GetDlgItem(setupDialog,LOGIN_LINK)) || IsWindowVisible(GetDlgItem(setupDialog,OAUTH_FIELD)) ||
       IsWindowVisible(GetDlgItem(setupDialog,REGISTER_APP)) || !IsWindowEnabled(GetDlgItem(setupDialog,IDOK)) ||
       IsWindowVisible(GetDlgItem(setupDialog,COPY_DEVICE)) || IsWindowVisible(GetDlgItem(setupDialog,VERIFY_CODE)) ||
       !text(setupDialog,VERIFY_CODE).empty() || text(setupDialog,IDOK)!=L"重新获取" ||
       text(setupDialog,INFO).find(L"已过期")==std::wstring::npos || !snapshot(setupDialog,L"oauth-expired"))return 249;
    DestroyWindow(setupDialog);
    accounts={Json{{"id","101"},{"login","lin-demo"},{"mode","socks5"},{"host","proxy.example.invalid"},{"port",1080},{"group","研发"}},
              Json{{"id","102"},{"login","cloud-demo"},{"mode","direct"}}};
    places["101"]={{"id","101"},{"pins",Json::array({"ht8-team/my_github","octo-lab/desktop"})},
        {"recent",Json::array({"mity/md4c","curl/curl","libgit2/libgit2"})}};
    selectAccount(h,0);
    preferencesWindows(h);
    proxyAssignmentWindows(h);
    accountRepositoriesWindows(h);
    if(!snapshot(h,L"home"))return 25;
    Directory directory;
    auto picker=CreateDialogParamW(app,MAKEINTRESOURCEW(DIRECTORY_DIALOG),h,directoryProc,(LPARAM)&directory);
    if(!picker || directory.visible.size()!=2 || send(picker,ITEMS,LB_GETCURSEL)!=0 ||
       !snapshot(picker,L"account-switch"))return 204;
    set(picker,QUERY,L"cloud");
    if(directory.visible!=std::vector<int>{1} || send(picker,ITEMS,LB_GETCURSEL)!=0)return 205;
    DestroyWindow(picker);
    choiceWindows(h);
    SetWindowPos(h,nullptr,0,0,840,560,SWP_NOZORDER);
    if(!snapshot(h,L"compact"))return 26;
    SetWindowPos(h,nullptr,0,0,1160,768,SWP_NOZORDER);
    history.push_back({{"op","repo"},{"repo","ht8-team/my_github"},{"ref","main"}});
    reset(h);
    set(h,HEADING,L"ht8-team/my_github");
    auto repo=mygh::render(history.back(),{{"description","Windows 与 Android 原生 GitHub 客户端"},
        {"language","C++"},{"stargazers_count",128},{"forks_count",16}});
    repo.erase("preview");repo["ok"]=true;repo["ms"]=83;
    show(h,repo);
    std::string md="# MyGitHub\n\nWindows 和 Android 共用一套原生 C++ 核心。\n\n## 快速开始\n\n- 打开账号菜单，添加 GitHub 账号。\n- 选择仓库，浏览文件和提交记录。\n- 使用 **Ctrl + K** 搜索仓库。\n\n## 开发环境\n\n项目使用 `C++20` 和 Win32 原生控件。";
    reader.open(h,{{"text",md},{"runs",mygh::markdown(md)}});
    reader.active=false;arrange(h);
    if(!snapshot(h,L"repo"))return 27;
    cloneWindows(h);
    auto waitForGit=[&] {return settle() && localMode && !rows.empty();};
    auto diffAction=[&](int id){SendMessageW(h,WM_COMMAND,id,0);};
    desktop.open(h,"sample-desktop");
    if(!waitForGit() || localLog || patchView.lines.empty())return 28;
    if(desktop.syncAction()!=GIT_FETCH || text(h,RELOAD)!=L"抓取 origin")return 56;
    syncTimeWindows(h);
    desktop.origin["ahead"]=1;
    if(desktop.syncAction()!=GIT_PUSH)return 57;
    desktop.origin["behind"]=1;
    if(desktop.syncAction()!=MERGE_ORIGIN)return 58;
    desktop.origin["ahead"]=0;
    if(desktop.syncAction()!=GIT_PULL)return 71;
    desktop.origin.erase("ahead");desktop.origin.erase("behind");
    send(h,ITEMS,LB_SETCURSEL,1);
    SendMessageW(h,WM_COMMAND,MAKEWPARAM(ITEMS,LBN_SELCHANGE),0);
    if(!waitForGit() || !rows.at(desktop.cursor).value("staged",false))return 31;
    if(patchView.language!=syntax::Language::Cpp)return 31;
    for(auto tone:{syntax::Tone::Keyword,syntax::Tone::Quoted,syntax::Tone::Literal,syntax::Tone::Call,syntax::Tone::Comment})
        if(std::none_of(patchView.spans.begin(),patchView.spans.end(),[=](auto span){return span.tone==tone;}))return 31;
    if(std::none_of(patchView.lines.begin(),patchView.lines.end(),[](const auto& line) {
        return line.kind==L'+' && line.newLine>0 && !line.oldLine;
    }))return 32;
    if(px(h,250)!=divider.left || send(h,ITEMS,LB_GETITEMHEIGHT)!=px(h,29) || localView.selection!=1)return 36;
    if(!text(h,LOCAL_SUMMARY).empty() || desktop.summary(h)!=L"更新 workspace.cpp" ||
       !IsWindowEnabled(GetDlgItem(h,LOCAL_COMMIT)) || text(h,LOCAL_COMMIT)!=L"提交 1 个文件到 main" ||
       !snapshot(h,L"commit-suggestion"))return 36;
    SetActiveWindow(h);completionWindows(h);draftEditWindows(h);
    auto originalVersion=desktop.version;
    send(h,PICK_ALL,BM_CLICK);
    if(localView.selection!=int(rows.size()) || !desktop.summary(h).empty() || IsWindowEnabled(GetDlgItem(h,LOCAL_COMMIT)))return 37;
    commitButtonWindows(h,false);
    send(h,PICK_ALL,BM_CLICK);
    if(localView.selection!=0 || !desktop.summary(h).empty() || IsWindowEnabled(GetDlgItem(h,LOCAL_COMMIT)))return 38;
    commitButtonWindows(h,true);
    SendMessageW(h,WM_COMMAND,LOCAL_TOGGLE,0);
    if(localView.selection!=1 || desktop.version!=originalVersion || !localView.chosen(rows.at(1)))return 39;
    set(h,LOCAL_SUMMARY,L"调整仓库列表的显示顺序");
    auto commitBody=GetDlgItem(h,LOCAL_BODY);
    set(h,LOCAL_BODY,L"1\r\n2\r\n3\r\n4\r\n5\r\n6\r\n7\r\n8\r\n9\r\n10");
    if(!(GetWindowLongPtrW(commitBody,GWL_STYLE)&WS_VSCROLL))return 206;
    set(h,LOCAL_BODY,L"先显示置顶项目，再显示最近访问。");
    if(GetWindowLongPtrW(commitBody,GWL_STYLE)&WS_VSCROLL)return 207;
    auto bounds=inputBounds(h,commitBody);
    SetActiveWindow(h);
    SendMessageW(h,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(bounds.left+2,bounds.top+2));
    if(GetFocus()!=commitBody || !snapshot(h,L"commit-focus"))return 208;
    SetFocus(GetDlgItem(h,ITEMS));
    if(!snapshot(h,L"changes"))return 29;
    diffTransitionWindows(h,settle);
    sectionNavigationWindows(h,settle);
    if(!titleWindows(h,true) || !menuWindows(h))return 29;
    fullScreenWindows(h);
    zoomWindows(h);
    shortcutsWindows(h);
    // Hover the first row without disturbing the selected second row.
    auto hoverAt=MAKELPARAM(px(h,42),px(h,10));
    send(h,ITEMS,WM_MOUSEMOVE,0,hoverAt);
    send(h,ITEMS,WM_MOUSEHOVER,0,hoverAt);
    if(!listTips.visible || !IsWindowVisible(listTips.window) || listTips.content.find(L"README.md")!=0 ||
       send(h,ITEMS,LB_GETCURSEL)!=1 || desktop.cursor!=1)return 203;
    send(h,ITEMS,WM_MOUSEMOVE,0,MAKELPARAM(px(h,42),px(h,133)));
    if(listTips.visible || listTips.list || IsWindowVisible(listTips.window))return 204;
    desktop.changeDraft(h,{{"branch","another-branch"}});
    if(!text(h,LOCAL_SUMMARY).empty() || !text(h,LOCAL_BODY).empty())return 45;
    desktop.changeDraft(h,desktop.version);
    if(text(h,LOCAL_SUMMARY)!=L"调整仓库列表的显示顺序")return 46;
    Json confirm={{"version",desktop.version},{"message","调整仓库列表的显示顺序"},{"count",1},
        {"author","Lin Chen"},{"email","fixture@example.invalid"}};
    auto check=CreateDialogParamW(app,MAKEINTRESOURCEW(COMMIT_DIALOG),h,confirmCommit,(LPARAM)&confirm);
    if(!check || text(check,BODY_INPUT).find(L"src/workspace.cpp")==std::wstring::npos || !snapshot(check,L"commit"))return 35;
    DestroyWindow(check);
    if(!IsWindowEnabled(GetDlgItem(h,LOCAL_HUNK)) || patchView.selected(h)!=0)return 59;
    send(h,LOCAL_HUNK,BM_CLICK);
    if(!waitForGit() || desktop.staged!=0)return 33;
    send(h,LOCAL_HUNK,BM_CLICK);
    if(!waitForGit() || desktop.staged!=1)return 60;
    send(h,LOCAL_STAGE,BM_CLICK);
    if(!waitForGit() || desktop.staged!=0)return 61;
    send(h,LOCAL_STAGE,BM_CLICK);
    if(!waitForGit() || desktop.staged!=1)return 34;
    Json choose={{"version",desktop.version},{"target","feature/pins"}};
    auto switching=CreateDialogParamW(app,MAKEINTRESOURCEW(SWITCH_DIALOG),h,switchProc,(LPARAM)&choose);
    if(!switching || IsDlgButtonChecked(switching,SWITCH_LEAVE)!=BST_CHECKED ||
       text(switching,SWITCH_BRING).find(L"feature/pins")==std::wstring::npos || !snapshot(switching,L"switch"))return 64;
    send(switching,SWITCH_BRING,BM_CLICK);
    if(IsDlgButtonChecked(switching,SWITCH_BRING)!=BST_CHECKED)return 65;
    DestroyWindow(switching);
    Json conflict={{"path","src/workspace.cpp"},{"ours",true},{"theirs",true},
        {"caption","冲突 1 / 1    ·    当前 main    ·    来源 feature/pins"},
        {"content","void Workspace::refresh() {\n<<<<<<< CURRENT\n    loadRecent();\n||||||| BASE\n    clear();\n=======\n    loadPinned();\n>>>>>>> INCOMING\n    updateView();\n}\n"}};
    ConflictContext conflictContext{conflict};
    auto edit=CreateDialogParamW(app,MAKEINTRESOURCEW(CONFLICT_DIALOG),h,conflictProc,(LPARAM)&conflictContext);
    if(!edit || !IsWindowEnabled(GetDlgItem(edit,IDOK)) || !snapshot(edit,L"conflict"))return 72;
    send(edit,IDOK,BM_CLICK);
    if(conflict.contains("answer") || text(edit,INFO).find(L"还有冲突标记")==std::wstring::npos)return 73;
    DestroyWindow(edit);
    Json merge={{"version",desktop.version},{"target","feature/pins"},{"targetHead","ac92cd8044"},
        {"commits",3},{"mode","merge"},{"answers",{{"src/workspace.cpp","edit"}}},
        {"author","Lin Chen"},{"email","fixture@example.invalid"}};
    auto confirmMergeWindow=CreateDialogParamW(app,MAKEINTRESOURCEW(MERGE_DIALOG),h,mergeProc,(LPARAM)&merge);
    if(!confirmMergeWindow || text(confirmMergeWindow,SUBJECT_INPUT).empty() || !snapshot(confirmMergeWindow,L"merge"))return 74;
    DestroyWindow(confirmMergeWindow);
    merge["mode"]="fastForward";merge["answers"]=Json::object();
    auto fast=CreateDialogParamW(app,MAKEINTRESOURCEW(MERGE_FAST_DIALOG),h,mergeProc,(LPARAM)&merge);
    if(!fast || GetDlgItem(fast,SUBJECT_INPUT) || text(fast,IDOK)!=L"快进合并" ||
       text(fast,ROUTE_TITLE).find(L"冲突")!=std::wstring::npos || !snapshot(fast,L"fast-forward"))return 91;
    DestroyWindow(fast);
    desktop.start(h,{{"op","stash"},{"version",desktop.version}});
    if(!settle() || !rows.empty() || localView.stashes.size()!=1 || !IsWindowVisible(GetDlgItem(h,STASH_VIEW)))return 66;
    send(h,STASH_VIEW,BM_CLICK);
    if(!settle() || !localView.stash || localView.files.size()!=4 || !IsWindowVisible(GetDlgItem(h,PATCH_VIEW)) ||
       patchView.lines.empty() || !snapshot(h,L"stash"))return 67;
    SetActiveWindow(h);SetFocus(GetDlgItem(h,LOG_FILES));
    auto stashDraft=desktop.draft(h);
    if(!sectionKey(h,'G') || !settle() || localView.stash || !rows.empty() ||
       GetFocus()!=GetDlgItem(h,LOCAL_SUMMARY) || desktop.draft(h)!=stashDraft || localView.stashes.size()!=1)return 482;
    send(h,STASH_VIEW,BM_CLICK);
    if(!settle() || !localView.stash || localView.files.size()!=4 || !paneWindows(h))return 252;
    FileJumpDriver{L"workspace.cpp",L"jump-stash",3,false}.run(h);
    if(!patchView.transition.frame || !patchView.lines.empty())return 68;
    if(!settle() || patchView.transition.deadline || desktop.fileIndex!=3 || text(h,DIFF_COPY).find(L"未跟踪")==std::wstring::npos)return 68;
    checkDiffHeader(h,wide(localView.files.at(desktop.fileIndex).value("title","")),listTips);
    fileActivationWindows(h,LOG_FILES,false);
    SetWindowPos(h,nullptr,0,0,840,560,SWP_NOZORDER);
    if(!snapshot(h,L"stash-small"))return 69;
    send(h,DIFF_OPTIONS,BM_CLICK);
    if(!diffPanel.open() || diffPanel.interactive || !snapshot(h,L"stash-diff-options"))return 380;
    send(diffPanel.panel,DIFF_SPLIT,BM_CLICK);
    send(diffPanel.panel,DIFF_SPACE,BM_CLICK);
    if(!settle() || !diffPanel.open() || !localView.ignoreWhitespace() ||
       prefs::Settings::read(fixtureSettings).hideSpace!=prefs::Filters{false,false,true,false})return 381;
    send(diffPanel.panel,DIFF_SPACE,WM_KEYDOWN,VK_ESCAPE);
    if(!settle() || desktop.fileIndex!=3 || !localView.stash || patchView.total)return 163;
    diffAction(DIFF_FIND);set(h,DIFF_QUERY,L"testPinnedOrder");
    if(patchView.hits.size()!=1 || !snapshot(h,L"stash-search"))return 164;
    auto patchList=GetDlgItem(h,PATCH_VIEW);
    auto dc=GetDC(patchList);
    auto oldFont=SelectObject(dc,mono);
    SIZE hitEnd{};
    GetTextExtentPoint32W(dc,L"void testPinnedOrder",20,&hitEnd);
    SelectObject(dc,oldFont);ReleaseDC(patchList,dc);
    if(hitEnd.cx-GetScrollPos(patchList,SB_HORZ)+patchView.gutter(h)+patchView.codePadding(h)>patchView.width(h)/2)return 178;
    diffAction(DIFF_CLOSE);diffAction(DIFF_UNIFIED);diffAction(DIFF_SPACE);
    if(!settle() || desktop.fileIndex!=3)return 165;
    SetWindowPos(h,nullptr,0,0,1160,768,SWP_NOZORDER);
    send(h,STASH_RESTORE,BM_CLICK);
    if(!waitForGit() || localView.stash || !localView.stashes.empty() || rows.size()!=4 || desktop.staged!=1 ||
       text(h,LOCAL_SUMMARY)!=L"调整仓库列表的显示顺序")return 70;
    send(h,LOCAL_HISTORY,BM_CLICK);
    if(!waitForGit() || !localLog)return 30;
    SetActiveWindow(h);SetFocus(GetDlgItem(h,ITEMS));
    if(!snapshot(h,L"history") || localView.summary.totals!=Json{{"added",8},{"removed",0}} ||
       localView.summary.file!=Json{{"added",7},{"removed",0}} ||
       localView.summary.sha!=desktop.version.value("head",""))return 30;
    if(localView.subjectExtra || send(h,LOG_SUBJECT,EM_GETLINECOUNT)!=1 ||
       !IsWindowVisible(GetDlgItem(h,LOG_SUBJECT)) || IsWindowVisible(GetDlgItem(h,LOG_MESSAGE))) {
        std::cerr<<"First history subject has extra space: "<<localView.subjectExtra
                 <<" lines="<<send(h,LOG_SUBJECT,EM_GETLINECOUNT)<<std::endl;
        return 473;
    }
    send(h,ITEMS,WM_KEYDOWN,VK_F1);
    if(!listTips.visible || !IsWindowVisible(listTips.window) ||
       listTips.content.find(L"Lin Chen")==std::wstring::npos ||
       listTips.content.find(wide(localView.summary.sha))==std::wstring::npos)return 205;
    send(h,ITEMS,WM_KEYDOWN,VK_ESCAPE);
    if(listTips.visible || !IsWindow(h))return 209;
    {
        auto original=preferences;
        preferences.absolute=true;
        preferences.formats={"dd.MM.yyyy","h:mm:ss aaa","#,##0.0"};
        refreshDisplayFormats(h);
        const auto& when=localView.summary.when;
        if(when!=commitTime(rows.at(0)) || when.size()<21 || when[2]!=L'.' || when[5]!=L'.' ||
           (!when.ends_with(L" am") && !when.ends_with(L" pm")) ||
           ListTips::describe(ITEMS,0).find(when)==std::wstring::npos ||
           !snapshot(h,L"history-formatting"))return 405;
        preferences=original;refreshDisplayFormats(h);
    }
    send(h,LOG_COPY,BM_CLICK);
    if(text(h,STATUS)!=L"已复制提交 ID")return 201;
    // Queue a second selection before polling the first worker. The title
    // and full clipboard ID must already refer to the highlighted commit.
    for(int position:{1,0,1}) {
        send(h,ITEMS,LB_SETCURSEL,position);
        SendMessageW(h,WM_COMMAND,MAKEWPARAM(ITEMS,LBN_SELCHANGE),0);
    }
    if(!desktop.previewQueued || desktop.cursor!=1 || localView.summary.sha!=rows.at(1).value("sha","") ||
       text(h,HEADING)!=wide(rows.at(1).value("title","")))return 211;
    {
        BYTE saved[256]{},ctrl[256]{};
        ctrl[VK_CONTROL]=0x80;
        if(!GetKeyboardState(saved) || !SetKeyboardState(ctrl))return 212;
        send(h,ITEMS,WM_KEYDOWN,'C');
        if(!SetKeyboardState(saved) || !OpenClipboard(h))return 213;
        auto buffer=GetClipboardData(CF_UNICODETEXT);
        auto copied=buffer?static_cast<const wchar_t*>(GlobalLock(buffer)):nullptr;
        bool matches=copied && wide(rows.at(1).value("sha",""))==copied;
        if(copied)GlobalUnlock(buffer);
        CloseClipboard();
        if(!matches || !waitForGit() || desktop.previewQueued || localView.summary.totals.value("added",0)!=1)return 214;
    }
    send(h,ITEMS,LB_SETCURSEL,0);
    SendMessageW(h,WM_COMMAND,MAKEWPARAM(ITEMS,LBN_SELCHANGE),0);
    if(!waitForGit() || localView.summary.totals.value("added",0)!=8)return 215;
    if(!historyRangeWindows(h,waitForGit))return 313;
    panes.step(h,panes.active(LOG_FILES),5);
    if(panes.history!=255 || panes.stash!=250 || localView.filesWidth!=px(h,255))return 253;
    panes.step(h,Pane::history,0);
    if(localView.files.size()!=2 || send(h,ITEMS,LB_GETITEMHEIGHT)!=px(h,50))return 40;
    FileJumpDriver{L"SRC\\wshpp",L"jump-history",1,true}.run(h);
    if(!waitForGit() || desktop.fileIndex!=1 || patchView.lines.empty())return 41;
    fileActivationWindows(h,LOG_FILES,true);
    SetFocus(GetDlgItem(h,LOG_FILES));
    checkDiffHeader(h,L"src/workspace.hpp",listTips,true);
    if(localView.summary.totals!=Json{{"added",8},{"removed",0}} ||
       localView.summary.file!=Json{{"added",1},{"removed",0}} || !snapshot(h,L"history-file"))return 202;
    send(h,LOG_FILES,WM_KEYDOWN,VK_F1);
    if(!listTips.visible || listTips.content.find(L"src/workspace.hpp")!=0)return 210;
    send(h,LOG_FILES,WM_KEYDOWN,VK_ESCAPE);
    diffAction(DIFF_OPTIONS);
    if(!diffPanel.open() || diffPanel.interactive || !snapshot(h,L"history-diff-options"))return 382;
    send(diffPanel.panel,DIFF_SPLIT,BM_CLICK);send(diffPanel.panel,DIFF_SPACE,BM_CLICK);
    if(!waitForGit() || !diffPanel.open() ||
       prefs::Settings::read(fixtureSettings).hideSpace!=prefs::Filters{false,true,false,false})return 383;
    SetFocus(GetDlgItem(h,LOG_FILES));
    if(diffPanel.open())return 384;
    if(!waitForGit() || desktop.fileIndex!=1 || !localLog || patchView.total)return 166;
    diffAction(DIFF_FIND);set(h,DIFF_QUERY,L"loadRecent");
    if(patchView.hits.size()!=1 || !snapshot(h,L"history-search"))return 167;
    diffAction(DIFF_CLOSE);diffAction(DIFF_UNIFIED);diffAction(DIFF_SPACE);
    if(!waitForGit() || desktop.fileIndex!=1)return 168;
    desktop.compareHistory(h,"feature/pins",true,false);
    if(!settle() || !rows.empty() || !localView.incoming || localView.behind!=0 || localView.ahead!=1 ||
       IsWindowVisible(GetDlgItem(h,LOG_FILES)) || IsWindowVisible(GetDlgItem(h,COMPARE_MERGE)) ||
       IsWindowVisible(GetDlgItem(h,PATCH_VIEW)) || !snapshot(h,L"compare-empty"))return 253;
    send(h,COMPARE_BEHIND,WM_KEYDOWN,VK_RIGHT);
    if(!waitForGit() || rows.size()!=1 || localView.incoming || !snapshot(h,L"compare"))return 42;
    desktop.compareHistory(h,"missing-branch",true,false);
    if(!waitForGit() || localView.compare!="feature/pins" || localView.incoming || rows.size()!=1)return 254;
    send(h,COMPARE_END,BM_CLICK);
    if(!waitForGit() || localView.comparing() || rows.size()<2 || IsWindowVisible(GetDlgItem(h,COMPARE_AHEAD)))return 255;
    SetWindowPos(h,nullptr,0,0,840,560,SWP_NOZORDER);
    if(!snapshot(h,L"history-small"))return 47;
    SetWindowPos(h,nullptr,0,0,1160,768,SWP_NOZORDER);
    if(auto error=pickerWindows(h))return error;
    if(auto error=localFolderWindows(h))return error;
    desktop.open(h,utfPath(std::filesystem::absolute("clean-desktop")));
    if(!settle() || !rows.empty() || !IsWindowVisible(GetDlgItem(h,LOCAL_INFO)) ||
       text(h,LOCAL_SUMMARY)!=L"保留当前工作区草稿")return 48;
    repositoryDropWindows(h,settle);
    recloneWindows(h);
    desktop.restoreDraft(h,{});
    if(IsWindowVisible(GetDlgItem(h,EMPTY_PR_MORE)) || !snapshot(h,L"clean"))return 48;
    toolsWindows(h,settle);
    desktop.open(h,"sample-desktop");
    if(!waitForGit() || text(h,LOCAL_SUMMARY)!=L"调整仓库列表的显示顺序" || repoLibrary.recent.size()!=2)return 49;
    desktop.open(h,"preview-desktop");
    if(!settle() || !rows.empty() || !canPreviewPull() || !snapshot(h,L"clean-pull"))return 230;
    SetWindowPos(h,nullptr,0,0,820,530,SWP_NOZORDER);
    if(!snapshot(h,L"clean-small"))return 246;
    RECT buttons{},link{},frame{};
    GetWindowRect(GetDlgItem(h,TOOL_EDITOR),&buttons);GetWindowRect(GetDlgItem(h,TOOL_SETTINGS),&link);
    GetWindowRect(GetDlgItem(h,STATUS),&frame);
    if(link.right>=buttons.left)return 246;
    {
        RECT client{};GetClientRect(h,&client);
        auto panel=emptyPanel(h,panes.fit(h,Pane::sidebar,client.right),client.right,toolbarHeight(h),footerTop(h));
        MapWindowPoints(nullptr,h,reinterpret_cast<POINT*>(&link),2);
        auto dc=GetDC(h);
        bool fits=false;
        for(auto& item:localView.suggestions)if(item.button==TOOL_EDITOR) {
            int end=panel.left+px(h,56)+labelWidth(dc,item.title,compactBold);
            fits=end<=panel.titleEnd(h,true) && link.left==end+px(h,6) &&
                labelWidth(dc,item.caption,compactFont)<panel.button;
        }
        ReleaseDC(h,dc);
        if(!fits)return 246;
    }
    GetWindowRect(GetDlgItem(h,EMPTY_WEB),&buttons);
    if(buttons.bottom>=frame.top)return 246;
    cleanPullWindows(h);
    SetWindowPos(h,nullptr,0,0,1160,768,SWP_NOZORDER);
    if(auto error=previewWindows(h))return error;
    const std::string folder=night?"merge-dark":"merge-light";
    desktop.open(h,folder);
    if(!settle() || !rows.empty() || desktop.syncAction()!=MERGE_ORIGIN)return 77;
    auto oldHead=desktop.version.at("head");
    if(int problem=compareSearchWindows(h,waitForGit))return problem;
    if(!waitForGit() || !localView.mergeOffer() || !localView.compareRemote || localView.compare!="origin/main" ||
       localView.ahead!=1 || localView.behind!=1 || localView.mergeStatus!="conflict" || rows.size()!=1 || rows.front().at("title")!="incoming" ||
       localView.files.empty() || !IsWindowVisible(GetDlgItem(h,COMPARE_MERGE)) || !snapshot(h,L"compare-behind"))return 259;
    if(text(h,RELOAD).find(L"↓ 1")==std::wstring::npos || text(h,RELOAD).find(L"↑ 1")==std::wstring::npos ||
       text(h,STATUS).find(L"1 / 1")!=std::wstring::npos)return 272;
    auto incomingMenu=commitMenu(0);
    if(GetMenuState(incomingMenu,LOG_PICK,MF_BYCOMMAND)&MF_GRAYED)return 285;
    for(int cmd:{LOG_REVERT,LOG_BRANCH,TAG_CREATE})
        if(!(GetMenuState(incomingMenu,cmd,MF_BYCOMMAND)&MF_GRAYED))return 260;
    DestroyMenu(incomingMenu);
    if(!historyLinkChecks(h,true))return 315;
    send(h,COMPARE_AHEAD,BM_CLICK);
    if(!waitForGit() || rows.front().at("title")!="current" || localView.mergeOffer())return 261;
    if(!historyLinkChecks(h,false))return 316;
    send(h,COMPARE_AHEAD,WM_KEYDOWN,VK_LEFT);
    if(!waitForGit() || !localView.mergeOffer())return 262;
    desktop.command(h,RELOAD,0);
    if(!waitForGit() || !localView.mergeOffer() || !localView.compareRemote)return 263;
    MergeDriver cancelPreview{0,true,GetTickCount64()+10000};
    if(!SetPropW(h,L"MergeDriver",&cancelPreview) || !SetTimer(h,88,40,MergeDriver::tick))return 264;
    send(h,COMPARE_MERGE,BM_CLICK);
    bool cancelled=settle();
    KillTimer(h,88);RemovePropW(h,L"MergeDriver");
    if(!cancelled || cancelPreview.step!=2 || !localView.mergeOffer() || !mergeBannerHidden(h) ||
       mygh::local(folder,{{"op","changes"}}).at("version")!=desktop.version)return 265;
    send(h,COMPARE_END,BM_CLICK);
    if(!waitForGit() || localView.comparing())return 266;
    send(h,LOCAL_CHANGES,BM_CLICK);
    if(!settle() || !rows.empty() || desktop.version.at("head")!=oldHead)return 267;
    MergeDriver dismiss{-4,true,GetTickCount64()+10000};
    if(!SetPropW(h,L"MergeDriver",&dismiss) || !SetTimer(h,88,40,MergeDriver::tick))return 93;
    SendMessageW(h,WM_COMMAND,BRANCH_SQUASH,0);
    KillTimer(h,88);RemovePropW(h,L"MergeDriver");
    if(!settle() || dismiss.step!=3 || desktop.version.at("head")!=oldHead || !rows.empty() || !mergeBannerHidden(h))return 94;
    set(h,LOCAL_SUMMARY,L"保留提交草稿");
    auto mergeDraft=desktop.draft(h);
    for(bool cancel:{true,false}) {
        MergeDriver driver{cancel?-3:0,cancel,GetTickCount64()+10000};
        if(!SetPropW(h,L"MergeDriver",&driver) || !SetTimer(h,88,40,MergeDriver::tick))return 78;
        if(cancel)SendMessageW(h,WM_COMMAND,BRANCH_MERGE,0);
        else send(h,RELOAD,BM_CLICK);
        bool done=settle();
        KillTimer(h,88);RemovePropW(h,L"MergeDriver");
        if(!done || driver.step!=2 || !rows.empty() || desktop.draft(h)!=mergeDraft)return 79;
        auto actual=mygh::local(folder,{{"op","changes"}});
        if(!actual.value("ok",false) || actual.at("version")!=desktop.version || !actual.at("rows").empty())return 80;
        std::ifstream file(folder+"/file.txt");
        std::string line;std::getline(file,line);
        if(cancel && (line!="current" || desktop.version.at("head")!=oldHead || !mergeBannerHidden(h)))return 81;
        if(!cancel && (line!="已合并两侧内容" || desktop.version.at("head")==oldHead || desktop.syncAction()!=GIT_PUSH))return 82;
    }
    if(!mergeBanner(h,L"origin/main") || !snapshot(h,L"merge-success"))return 506;
    auto merged=desktop.version;
    send(h,HISTORY_DISMISS,BM_CLICK);
    if(!mergeBannerHidden(h) || desktop.version!=merged || desktop.draft(h)!=mergeDraft)return 507;
    SendMessageW(h,WM_COMMAND,MERGE_ORIGIN,0);
    if(!settle() || desktop.version!=merged || desktop.draft(h)!=mergeDraft ||
       !mergeBanner(h,L"origin/main",true))return 508;
    send(h,HISTORY_DISMISS,BM_CLICK);
    if(!mergeBannerHidden(h))return 509;
    BranchForm form{true,"main"};
    auto rename=CreateDialogParamW(app,MAKEINTRESOURCEW(BRANCH_DIALOG),h,branchProc,(LPARAM)&form);
    if(!rename || text(rename,NEW_BRANCH)!=L"main" || IsWindowEnabled(GetDlgItem(rename,IDOK)))return 83;
    for(auto invalid:{L"incoming",L"bad..branch",L"bad name"}) {
        set(rename,NEW_BRANCH,invalid);
        if(IsWindowEnabled(GetDlgItem(rename,IDOK)))return 84;
    }
    set(rename,NEW_BRANCH,L"feature/summary");
    if(!IsWindowEnabled(GetDlgItem(rename,IDOK)) || !snapshot(rename,L"rename"))return 85;
    DestroyWindow(rename);
    auto mergedHead=desktop.version.at("head");
    desktop.start(h,{{"op","renameBranch"},{"target",form.name},{"version",desktop.version},{"confirmed",true}});
    if(!settle() || desktop.version.at("branch")!="feature/summary" || desktop.version.at("head")!=mergedHead ||
       text(h,LOCAL_SUMMARY)!=L"保留提交草稿" || desktop.branchTips.contains("main"))return 86;
    desktop.start(h,{{"op","deleteBranch"},{"target","incoming"},{"targetHead",desktop.branchTips.at("incoming")},
        {"version",desktop.version},{"confirmed",true}});
    if(!settle() || desktop.branchTips.contains("incoming") || desktop.version.at("head")!=mergedHead)return 87;
    if(int error=pickComparisonWindows(h,night,settle))return error;
    if(!seriesWindows(h,night,settle))return 318;
    if(!squashWindows(h,settle))return 331;
    if(!reorderWindows(h,settle))return 337;
    if(!dropWindows(h,night,settle))return 346;
    if(!rebaseWindows(h,night,settle))return 349;
    if(!externalRebaseWindows(h,night,settle))return 391;
    for(auto mode:{"single","batch","empty"})if(!externalPickWindows(h,night,mode,settle))return 510;
    if(!worktreeWindows(h,night,settle))return 415;
    if(!renameTreeWindows(h,night,settle))return 419;
    if(!archiveTreeWindows(h,settle))return 420;
    if(!branchTreeWindows(h,settle))return 421;
    switchPolicyWindows(h,night,settle);
    stashCatalogWindows(h,night,settle);
    if(!checkoutProgressWindows(h,night,settle))return 505;
    if(!branchActionsWindows(h,night,settle))return 422;
    if(!branchPullWindows(h))return 423;
    if(!createTreeWindows(h,night,settle))return 417;
    if(!pullTreeWindows(h,night,settle))return 418;
    if(!continueWindows(h,night,settle))return 357;
    if(!abortWindows(h,night,settle))return 363;
    if(!repositorySettingsWindows(h,night,settle))return 367;
    listedSettingsWindows(h,night);
    listedWorktreeWindows(h,night,settle);
    if(!branchStartWindows(h,night,settle))return 371;
    desktop.open(h,utfPath(std::filesystem::absolute(night?"history-dark":"history-light")));
    if(!settle() || !IsWindowVisible(GetDlgItem(h,LOG_UNDO)) || !snapshot(h,L"undo-bar"))return 99;
    recentCommitWindows(h,settle);
    auto runHistory=[&](int command,bool cancel=false,const TagChoice* target=nullptr) {
        HistoryDriver driver{command};driver.cancel=cancel;driver.byName=target!=nullptr;
        if(!SetPropW(h,L"HistoryDriver",&driver) || !SetTimer(h,89,40,HistoryDriver::tick))return false;
        if(target)desktop.chooseTag(h,*target);
        else if(command==LOG_AMEND)send(h,LOCAL_COMMIT,BM_CLICK);
        else if(command==LOG_TAGS)send(h,LOG_TAGS,BM_CLICK);
        else if(command==LOG_UNDO)send(h,LOG_UNDO,BM_CLICK);
        else SendMessageW(h,WM_COMMAND,command,0);
        bool done=settle();
        KillTimer(h,89);RemovePropW(h,L"HistoryDriver");
        return done && driver.step==(command==LOG_PICK?2:1);
    };
    send(h,LOCAL_HISTORY,BM_CLICK);
    if(!waitForGit() || rows.size()!=2 || !IsWindowVisible(GetDlgItem(h,LOG_ACTIONS)))return 100;
    auto actions=commitMenu(0);
    if(GetMenuState(actions,LOG_UNDO,MF_BYCOMMAND)==UINT(-1) || !(GetMenuState(actions,LOG_COPY_TAGS,MF_BYCOMMAND)&MF_GRAYED) ||
       (GetMenuState(actions,LOG_PICK,MF_BYCOMMAND)&MF_GRAYED))return 101;
    DestroyMenu(actions);
    auto beforeEdit=desktop.version;
    if(localView.tagLabel(rows.at(1))!=L"v0.9.0" || !runHistory(TAG_CREATE,true) ||
       localView.tagNames.size()!=1 || IsWindowVisible(GetDlgItem(h,LOG_TAGS)))return 188;
    if(!runHistory(TAG_CREATE) || !localView.tagNames.contains("v1.0.0") || !localView.undo.is_null() ||
       !IsWindowVisible(GetDlgItem(h,LOG_TAGS)) || !snapshot(h,L"history-tags"))return 189;
    {
        auto sidebar=panes.side;
        panes.resize(h,Pane::sidebar,220);
        SetFocus(GetDlgItem(h,ITEMS));
        if(rows.front().at("onOrigin")!=false || rows.back().at("onOrigin")!=true ||
           !snapshot(h,L"history-tags-narrow"))return 317;
        panes.resize(h,Pane::sidebar,sidebar);
    }
    actions=commitMenu(0);
    wchar_t deleteLabel[96]{};
    if(!GetMenuStringW(actions,TAG_DELETE,deleteLabel,96,MF_BYCOMMAND) ||
       std::wstring_view(deleteLabel).find(L"v1.0.0")==std::wstring_view::npos)return 459;
    if(GetMenuState(actions,LOG_UNDO,MF_BYCOMMAND)!=UINT(-1) || GetMenuState(actions,LOG_AMEND,MF_BYCOMMAND)!=UINT(-1) ||
       (GetMenuState(actions,LOG_COPY_TAGS,MF_BYCOMMAND)&MF_GRAYED) ||
       (GetMenuState(actions,TAG_PUSH,MF_BYCOMMAND)&MF_GRAYED) || (GetMenuState(actions,TAG_DELETE,MF_BYCOMMAND)&MF_GRAYED))return 190;
    DestroyMenu(actions);
    SendMessageW(h,WM_COMMAND,LOG_COPY_TAGS,0);
    if(text(h,STATUS)!=L"已复制标签名")return 200;
    SendMessageW(h,WM_COMMAND,RELOAD,0);
    if(!waitForGit() || localView.tagTitle!=L"v1.0.0" || !runHistory(LOG_TAGS) ||
       !runHistory(TAG_PUSH,true) || !runHistory(TAG_DELETE,true) || !localView.undo.is_null())return 191;
    pendingTagsWindows(h,waitForGit);
    if(!runHistory(TAG_DELETE) || !localView.pendingTags.empty() || !desktop.pendingTagTargets().empty() ||
       localView.tagNames.size()!=1 || !localView.undo.contains("message") ||
       IsWindowVisible(GetDlgItem(h,LOG_TAGS)) || desktop.version!=beforeEdit || desktop.cursor!=0)return 192;
    set(h,LOCAL_SUMMARY,L"保留普通草稿");set(h,LOCAL_BODY,L"原来的说明");
    SendMessageW(h,WM_COMMAND,LOG_AMEND,0);
    if(!settle() || localLog || text(h,LOCAL_SUMMARY)!=L"按更新时间排列仓库" ||
       text(h,LOCAL_BODY)!=L"保留置顶仓库的原有顺序。" || IsWindowEnabled(GetDlgItem(h,LOCAL_COMMIT)) ||
       IsWindowVisible(GetDlgItem(h,LOG_UNDO)))return 107;
    if(commitButton.state!=CommitButton::Unchanged)return 449;
    send(h,LOCAL_SUMMARY,WM_KEYDOWN,VK_F1);
    if(!IsWindowVisible(GetDlgItem(h,COMMIT_HELP)) || !snapshot(h,L"commit-help-amend"))return 449;
    send(h,LOCAL_SUMMARY,WM_KEYDOWN,VK_ESCAPE);
    send(h,LOG_AMEND,BM_CLICK);
    if(text(h,LOCAL_SUMMARY)!=L"保留普通草稿" || text(h,LOCAL_BODY)!=L"原来的说明" ||
       !localView.amendSha.empty() || desktop.version!=beforeEdit)return 108;
    send(h,LOG_AMEND,BM_CLICK);
    // WM_SETTEXT skips EN_CHANGE for multiline edits. Exercise the same edit
    // notifications as typing or pasting in the production control.
    send(h,LOCAL_BODY,EM_SETSEL,0,-1);
    send(h,LOCAL_BODY,EM_REPLACESEL,TRUE,(LPARAM)L"保留置顶仓库的原有顺序。📌 参见 #128 和 octo-lab/tools#9。\r\n按最近更新时间排列其余仓库。");
    if(!snapshot(h,L"amend") || !desktop.messageChanged(h))return 112;
    if(!IsWindowEnabled(GetDlgItem(h,LOCAL_COMMIT)))return 113;
    if(!runHistory(LOG_AMEND,true) || desktop.version!=beforeEdit || localView.amendSha.empty())return 109;
    if(!runHistory(LOG_AMEND) || desktop.version==beforeEdit || !rows.empty() ||
       text(h,LOCAL_SUMMARY)!=L"保留普通草稿" || text(h,LOCAL_BODY)!=L"原来的说明" ||
       !localView.amendSha.empty() || !IsWindowVisible(GetDlgItem(h,LOG_UNDO)))return 110;
    send(h,LOCAL_HISTORY,BM_CLICK);
    if(!waitForGit() || rows.size()!=2)return 111;
    commitReadingWindows(h);
    send(h,LOG_EXPAND,BM_CLICK);
    auto body=text(h,LOG_MESSAGE);
    if(!IsWindowVisible(GetDlgItem(h,LOG_MESSAGE)) || body.find(L"按最近更新时间排列其余仓库。")==std::wstring::npos ||
       body.find(wide(desktop.version.value("head","")))==std::wstring::npos ||
       !snapshot(h,L"commit-detail"))return 114;
    commitLinksWindows(h);
    send(h,LOG_EXPAND,BM_CLICK);
    if(localView.expanded || !IsWindowVisible(GetDlgItem(h,LOG_MESSAGE)) || !IsWindowVisible(GetDlgItem(h,PATCH_VIEW)) ||
       text(h,LOG_MESSAGE).find(wide(desktop.version.value("head","")))!=std::wstring::npos)return 115;
    auto sourceHead=desktop.version.at("head");
    if(!runHistory(LOG_PICK,true) || desktop.version.at("head")!=sourceHead || !localLog)return 102;
    if(!runHistory(LOG_PICK) || desktop.version.at("branch")!="release/preview" || !rows.empty() ||
       desktop.branchTips.at("main")!=sourceHead || !IsWindowVisible(GetDlgItem(h,LOG_UNDO)))return 103;
    auto picked=desktop.version.at("head");
    send(h,LOCAL_HISTORY,BM_CLICK);
    if(!waitForGit() || !runHistory(LOG_REVERT) || desktop.version.at("head")==picked || !rows.empty())return 104;
    if(!runHistory(LOG_UNDO) || desktop.version.at("head")!=picked || desktop.staged || rows.size()!=1 ||
       !text(h,LOCAL_SUMMARY).starts_with(L"Revert") || text(h,LOCAL_BODY).find(L"This reverts commit")==std::wstring::npos ||
       !snapshot(h,L"undone"))return 105;
    desktop.open(h,night?"reset-dark":"reset-light");
    if(!waitForGit() || localLog)return 275;
    set(h,LOCAL_SUMMARY,L"保留这份草稿");
    send(h,LOCAL_HISTORY,BM_CLICK);
    if(!waitForGit() || rows.size()!=3)return 276;
    auto resetFrom=desktop.version,resetTo=rows.at(2).at("sha");
    auto canReset=[](size_t index) {
        auto menu=commitMenu(index);
        auto state=GetMenuState(menu,LOG_RESET,MF_BYCOMMAND);
        DestroyMenu(menu);return state!=UINT(-1) && !(state&MF_GRAYED);
    };
    if(canReset(0) || !canReset(2))return 277;
    send(h,ITEMS,LB_SETCURSEL,2);
    SendMessageW(h,WM_COMMAND,MAKEWPARAM(ITEMS,LBN_SELCHANGE),0);
    if(!waitForGit() || !runHistory(LOG_RESET,true) || desktop.version!=resetFrom ||
       !localLog || desktop.cursor!=2)return 278;
    if(!runHistory(LOG_RESET) || localLog || desktop.version.at("head")!=resetTo ||
       desktop.staged || rows.size()!=1 || text(h,LOCAL_SUMMARY)!=L"保留这份草稿" ||
       !snapshot(h,L"reset-changes"))return 279;
    desktop.open(h,night?"checkout-dark":"checkout-light");
    if(!settle() || localLog || !rows.empty())return 307;
    set(h,LOCAL_SUMMARY,L"当前分支的草稿");
    auto originalHead=desktop.version.at("head");
    auto selectOld=[&] {
        send(h,LOCAL_HISTORY,BM_CLICK);
        if(!waitForGit() || rows.size()!=2)return false;
        for(size_t i:{0,1}) {
            auto menu=commitMenu(i);
            auto state=GetMenuState(menu,LOG_CHECKOUT,MF_BYCOMMAND);
            DestroyMenu(menu);
            if(state==UINT(-1) || bool(state&MF_GRAYED)!=(i==0))return false;
        }
        send(h,ITEMS,LB_SETCURSEL,1);
        SendMessageW(h,WM_COMMAND,MAKEWPARAM(ITEMS,LBN_SELCHANGE),0);
        return waitForGit() && desktop.cursor==1;
    };
    if(!selectOld() || !runHistory(LOG_CHECKOUT,true) || !localLog || desktop.version.at("head")!=originalHead)return 308;
    auto historicalHead=rows.at(1).value("sha","");
    if(!runHistory(LOG_CHECKOUT) || localLog || !localView.detached || desktop.version.at("head")!=historicalHead ||
       desktop.branchTips.at("main")!=originalHead || text(h,BRANCH_PICK)!=wide(historicalHead.substr(0,8)) ||
       desktop.returnBranch!="main" || !rows.empty() || !text(h,LOCAL_SUMMARY).empty() ||
       IsWindowEnabled(GetDlgItem(h,LOCAL_SUMMARY)) || !snapshot(h,L"checkout-detached"))return 309;
    SendMessageW(h,WM_COMMAND,RELOAD,0);
    if(!settle() || desktop.returnBranch!="main" || !IsWindowVisible(GetDlgItem(h,EMPTY_ACTION)))return 310;
    send(h,EMPTY_ACTION,BM_CLICK);
    if(!settle() || localView.detached || desktop.version.at("branch")!="main" ||
       desktop.version.at("head")!=originalHead || text(h,LOCAL_SUMMARY)!=L"当前分支的草稿")return 311;
    if(!selectOld() || !runHistory(LOG_CHECKOUT) || !localView.detached || !runHistory(LOCAL_COMMIT) ||
       localView.detached || desktop.version.at("branch")!="review/old" ||
       desktop.version.at("head")!=historicalHead || desktop.branchTips.at("main")!=originalHead)return 312;
    desktop.open(h,night?"branch-dark":"branch-light");
    if(!settle() || localLog || !rows.empty())return 126;
    send(h,LOCAL_HISTORY,BM_CLICK);
    if(!waitForGit() || rows.size()!=2)return 127;
    send(h,ITEMS,LB_SETCURSEL,1);
    SendMessageW(h,WM_COMMAND,MAKEWPARAM(ITEMS,LBN_SELCHANGE),0);
    if(!waitForGit() || desktop.cursor!=1)return 128;
    auto initialTip=rows.at(0).at("sha"),startPoint=rows.at(1).at("sha");
    if(!runHistory(TAG_CREATE) || localView.tagTitle!=L"v0.8.0  +1" || desktop.cursor!=1 ||
       !runHistory(LOG_TAGS) || !OpenClipboard(h))return 196;
    auto copiedTags=GetClipboardData(CF_UNICODETEXT);
    auto names=copiedTags?static_cast<const wchar_t*>(GlobalLock(copiedTags)):nullptr;
    bool copied=names && std::wstring_view(names)==L"v0.8.0 v0.9.0";
    if(names)GlobalUnlock(copiedTags);
    CloseClipboard();
    if(!copied)return 197;
    if(!runHistory(TAG_DELETE,true) || localView.tagNames.size()!=2)return 460;
    checkTagMenu(h,runHistory,settle);
    if(desktop.cursor!=1 || localView.tagTitle!=L"v0.8.0" ||
       localView.tagNames.contains("v0.9.0"))return 199;
    if(!runHistory(LOG_BRANCH,true) || !localLog || desktop.version.at("head")!=initialTip)return 129;
    if(!runHistory(LOG_BRANCH) || localLog || !rows.empty() || desktop.version.at("head")!=startPoint ||
       desktop.version.at("branch")!="feature/from-history" || desktop.branchTips.at("main")!=initialTip)return 130;
    auto selectLines=[&](int first,int last) {
        auto point=[&](int key) {
            for(size_t i=0;i<patchView.lines.size();++i)if(patchView.lines[i].key==key) {
                RECT rect{};
                if(send(h,PATCH_VIEW,LB_GETITEMRECT,patchView.rowOf[i],(LPARAM)&rect)==LB_ERR)std::exit(133);
                return MAKELPARAM(px(h,13)+patchView.groupWidth(h,key>0)+(localView.splitDiff && key>0?patchView.width(h)/2:0),(rect.top+rect.bottom)/2);
            }
            std::exit(134);
        };
        send(h,PATCH_VIEW,WM_LBUTTONDOWN,MK_LBUTTON,point(first));
        send(h,PATCH_VIEW,WM_MOUSEMOVE,MK_LBUTTON,point(last));
        send(h,PATCH_VIEW,WM_LBUTTONUP,0,point(last));
    };
    defaultUpdateWindows(h,night,settle);
    groupWindows(h,night,waitForGit);
    contextWindows(h,night,waitForGit);
    desktop.open(h,night?"review-dark":"review-light");
    if(!waitForGit() || patchView.total!=5 || patchView.checked!=5)return 147;
    CodeDriver{h,patchView}.workspace();
    diffOptionsWindows(h);
    if(!localView.splitDiff || patchView.display.size()+2!=patchView.lines.size())return 148;
    for(const auto& line:patchView.lines) {
        if(line.key==3 || line.key==-3) {
            if(line.markCount!=1)return 169;
            auto range=patchView.marks.at(line.firstMark);
            if(line.value.substr(range.start,range.end-range.start)!=(line.key==3?L"Pinned":L"All"))return 170;
        }
    }
    send(h,PICK_ALL,BM_CLICK);
    selectLines(-3,-3);
    if(patchView.picked()!=std::vector<int>{-3})return 149;
    send(h,PATCH_VIEW,WM_KEYDOWN,VK_RIGHT);
    send(h,PATCH_VIEW,WM_KEYDOWN,VK_SPACE);
    std::vector<int> replacement{-3,3};
    if(patchView.picked()!=replacement)return 150;
    selectLines(3,4);
    if(patchView.picked()!=std::vector<int>{-3})return 151;
    selectLines(3,3);
    diffAction(DIFF_FIND);set(h,DIFF_QUERY,L"LOAD");
    if(patchView.hits.size()!=3 || !IsWindowVisible(GetDlgItem(h,DIFF_QUERY)))return 152;
    send(h,DIFF_QUERY,WM_KEYDOWN,VK_F3);
    if(text(h,DIFF_COUNT)!=L"2 / 3" || !patchView.rightSide || !snapshot(h,L"split-search"))return 153;
    send(h,DIFF_PREV,BM_CLICK);send(h,DIFF_PREV,BM_CLICK);
    if(patchView.currentHit!=2)return 154;
    diffAction(DIFF_SYNTAX);
    if(!patchView.spans.empty() || patchView.currentHit!=2 || patchView.hits.size()!=3 || patchView.picked()!=replacement)return 463;
    diffAction(DIFF_SYNTAX);
    if(patchView.spans.empty() || patchView.currentHit!=2 || desktop.task.valid())return 464;
    diffAction(DIFF_UNIFIED);
    if(patchView.picked()!=replacement || patchView.currentHit!=2 || patchView.display.size()!=patchView.lines.size())return 155;
    set(h,DIFF_QUERY,L"notPresent");
    if(IsWindowEnabled(GetDlgItem(h,DIFF_NEXT)) || !patchView.hits.empty())return 156;
    send(h,DIFF_CLEAR,BM_CLICK);
    if(!text(h,DIFF_QUERY).empty() || !text(h,DIFF_COUNT).empty() || patchView.picked()!=replacement ||
       GetFocus()!=GetDlgItem(h,DIFF_QUERY))return 388;
    set(h,DIFF_QUERY,L"load");diffAction(DIFF_OPTIONS);
    send(diffPanel.panel,DIFF_SPLIT,BM_CLICK);send(diffPanel.panel,DIFF_SPACE,BM_CLICK);
    if(!waitForGit() || !diffPanel.open() || !localView.ignoreWhitespace() || desktop.canPickLines() ||
       prefs::Settings::read(fixtureSettings).hideSpace!=prefs::Filters{true,false,false,true} ||
       !snapshot(h,L"diff-options-filtered"))return 385;
    RECT gear{},stage{};
    GetWindowRect(GetDlgItem(h,DIFF_OPTIONS),&gear);
    GetWindowRect(GetDlgItem(h,LOCAL_STAGE),&stage);
    auto toolbarDC=GetDC(h);
    int needed=labelWidth(toolbarDC,L"已过滤",compactFont)+px(h,39);
    ReleaseDC(h,toolbarDC);
    if(gear.right-gear.left<needed || gear.left<stage.right+px(h,4))return 387;
    send(diffPanel.panel,DIFF_SPACE,WM_KEYDOWN,VK_ESCAPE);
    if(!waitForGit() || patchView.total || patchView.hits.size()!=3 || !localView.mixed ||
       IsWindowVisible(GetDlgItem(h,LOCAL_HUNK)) || !snapshot(h,L"filtered"))return 157;
    for(const auto& line:patchView.lines)
        if(line.value.find(L"restoreFocus")!=std::wstring::npos && line.kind!=L' ')return 158;
    SetWindowPos(h,nullptr,0,0,840,560,SWP_NOZORDER);
    if(!snapshot(h,L"split-small"))return 159;
    SetWindowPos(h,nullptr,0,0,1160,768,SWP_NOZORDER);
    send(h,DIFF_QUERY,WM_KEYDOWN,VK_ESCAPE);
    if(localView.findDiff || !patchView.hits.empty())return 160;
    send(h,DIFF_REVEAL,BM_CLICK);
    if(!waitForGit() || patchView.picked()!=replacement || !localView.mixed)return 161;
    send(h,LOCAL_HUNK,BM_CLICK);
    if(!waitForGit() || desktop.staged!=1 || patchView.checked!=2 || !snapshot(h,L"split-staged"))return 162;
    auto showVersion=[&](int index) {
        send(h,ITEMS,LB_SETCURSEL,index);
        SendMessageW(h,WM_COMMAND,MAKEWPARAM(ITEMS,LBN_SELCHANGE),0);
        return waitForGit() && desktop.cursor==index;
    };
    selectLines(3,3);
    if(!showVersion(1) || patchView.checked || patchView.total!=3)return 172;
    selectLines(4,4);
    if(patchView.picked()!=std::vector<int>{4} || text(h,LOCAL_HUNK)!=L"暂存 1 行")return 173;
    diffAction(DIFF_SPACE);
    if(!waitForGit() || patchView.total)return 174;
    send(h,DIFF_REVEAL,BM_CLICK);
    if(!waitForGit() || patchView.picked()!=std::vector<int>{4})return 175;
    if(!showVersion(0) || patchView.picked()!=std::vector<int>{-3} || text(h,LOCAL_HUNK)!=L"取消暂存 1 行")return 176;
    if(!showVersion(1) || patchView.picked()!=std::vector<int>{4} || localView.selection!=1 ||
       !localView.mixed || !snapshot(h,L"split-worktree"))return 177;
    diffAction(DIFF_UNIFIED);
    diffAction(DIFF_FIND);set(h,DIFF_QUERY,L"Workspace");
    desktop.open(h,night?"lines-dark":"lines-light");
    if(!waitForGit() || rows.size()!=1 || patchView.total!=3 || patchView.checked!=3)return 132;
    if(localView.findDiff || !text(h,DIFF_QUERY).empty() || !patchView.hits.empty() || !localView.toStage.empty())return 171;
    auto beforeLines=desktop.version;
    send(h,PICK_ALL,BM_CLICK);
    if(patchView.checked || localView.selection)return 135;
    selectLines(3,4);
    if(patchView.checked!=2 || !localView.mixed || desktop.version!=beforeLines ||
       text(h,LOCAL_HUNK)!=L"暂存 2 行")return 136;
    send(h,LOCAL_HUNK,BM_CLICK);
    if(!waitForGit() || desktop.staged!=1 || patchView.total!=2 || rows.size()!=2)return 137;
    selectLines(4,4);
    if(patchView.checked!=1 || text(h,LOCAL_HUNK)!=L"取消暂存 1 行")return 138;
    send(h,LOCAL_HUNK,BM_CLICK);
    if(!waitForGit() || patchView.total!=1 || rows.size()!=2)return 139;
    send(h,LOCAL_STAGE,BM_CLICK);
    if(!waitForGit() || desktop.staged || patchView.total!=3 || patchView.checked!=3)return 140;
    {
        BYTE savedKeys[256]{},keys[256]{};
        keys[VK_CONTROL]=keys[VK_SHIFT]=0x80;
        if(!GetKeyboardState(savedKeys) || !SetKeyboardState(keys))return 140;
        send(h,PATCH_VIEW,WM_KEYDOWN,VK_SPACE);
        bool cleared=!patchView.checked && !localView.selection;
        keys[VK_SHIFT]=0;
        bool changed=SetKeyboardState(keys)!=FALSE;
        if(changed)send(h,PATCH_VIEW,WM_KEYDOWN,'A');
        if(!SetKeyboardState(savedKeys) || !cleared || !changed || patchView.checked!=3)return 140;
    }
    selectLines(5,5);
    if(patchView.checked!=2 || rows.front().value("pickedLines",0)!=2)return 141;
    send(h,PATCH_VIEW,WM_KEYDOWN,VK_SPACE);
    if(patchView.checked!=3 || localView.mixed)return 142;
    send(h,PATCH_VIEW,WM_KEYDOWN,VK_SPACE);
    set(h,LOCAL_SUMMARY,L"加载置顶仓库和最近访问");
    set(h,LOCAL_BODY,L"保留调试输出供本地使用。");
    if(!snapshot(h,L"line-selection") || patchView.checked!=2)return 143;
    send(h,LOCAL_HISTORY,BM_CLICK);
    if(!waitForGit() || patchView.total || !localLog)return 144;
    send(h,LOCAL_CHANGES,BM_CLICK);
    if(!waitForGit() || patchView.checked!=2 || !localView.mixed || !runHistory(LOCAL_COMMIT,true) ||
       desktop.version.at("head")!=beforeLines.at("head") || patchView.checked!=2)return 145;
    if(!runHistory(LOCAL_COMMIT) || desktop.version.at("head")==beforeLines.at("head") || rows.size()!=1 ||
       desktop.staged || patchView.total!=1 || patchView.preview.find("+    debugWorkspace();")==std::string::npos)return 146;
    commitWindows(h,night,settle);
    commitAddressWindows(h,night,settle);
    commitPushWindows(h,night,settle);
    if(int failure=filterWindows(h,night))return failure;
    pathWindows(h,settle);
    ignoreWindows(h,night,settle);
    discardWindows(h,night,settle);
    largeWindows(h,night,settle);
    submoduleWindows(h,night,settle);
    binaryWindows(h,night,settle);
    if(int failure=imageWindows(h,night))return failure;
    if(changeList.open || changeList.active() || !text(h,CF_QUERY).empty())return 251;
    historySubjectWindows(h,settle);
    desktop.open(h,utfPath(std::filesystem::absolute("long-history")));
    if(!settle() || localLog || !rows.empty())return 116;
    send(h,LOCAL_HISTORY,BM_CLICK);
    if(!waitForGit() || rows.size()!=100 || !IsWindowVisible(GetDlgItem(h,LOG_MORE)) ||
       rows.front().at("title")!="Revision 205" || rows.back().at("title")!="Revision 106")return 117;
    auto waitOlder=[&] {
        for(int i=0;i<500 && desktop.older.valid();++i){Sleep(10);desktop.poll(h);}
        return !desktop.older.valid();
    };
    auto invalidPage=desktop.nextPage;
    invalidPage["after"]="stale";
    if(mygh::local(desktop.path,{{"op","history"},{"page",invalidPage}}).value("ok",false))return 118;
    send(h,ITEMS,LB_SETTOPINDEX,93);
    send(h,ITEMS,WM_VSCROLL,SB_LINEDOWN);
    if(!waitOlder() || rows.size()!=200 || rows.at(100).at("title")!="Revision 105" ||
       send(h,ITEMS,LB_GETCURSEL)!=0 || !localView.more)return 119;
    historyPositionWindows(h,settle);
    send(h,LOG_MORE,BM_CLICK);
    SendMessageW(h,WM_COMMAND,LOG_COMPARE,0);
    if(!waitOlder() || !compareSearch.picker || IsWindowVisible(GetDlgItem(h,LOG_JUMP)) || IsWindowVisible(GetDlgItem(h,ITEMS)) ||
       !IsWindowVisible(GetDlgItem(h,PICKER_LIST)))return 274;
    if(!compareScrollWindows(h))return 277;
    send(h,COMPARE_QUERY,WM_KEYDOWN,VK_ESCAPE);
    if(compareSearch.picker || !IsWindowVisible(GetDlgItem(h,ITEMS)) || rows.size()!=205 || rows.back().at("title")!="Revision 1" ||
       IsWindowVisible(GetDlgItem(h,LOG_MORE)))return 120;
    if(localView.tagLabel(rows.at(105))!=L"page-two" || commitPeople(rows.at(105)).empty() ||
       commitPeople(rows.at(204)).empty())return 193;
    if(!historyGapsWindows(h,waitForGit))return 314;
    for(auto action:{CommitJumpDriver::Cancel,CommitJumpDriver::Stale,CommitJumpDriver::Locate})
        CommitJumpDriver{action}.run(h,waitForGit);
    localView.compare="base";send(h,LOCAL_HISTORY,BM_CLICK);
    if(!waitForGit() || rows.size()!=100 || !localView.more || localView.commits.multiple())return 121;
    auto wrongSide=localView.historyRequest();
    wrongSide["incoming"]=true;wrongSide["page"]=desktop.nextPage;
    if(mygh::local(desktop.path,wrongSide).value("ok",false))return 268;
    send(h,LOG_MORE,BM_CLICK);
    send(h,COMPARE_BEHIND,BM_CLICK);
    if(!settle() || !waitOlder() || !rows.empty() || !localView.incoming || localView.more)return 269;
    send(h,COMPARE_AHEAD,BM_CLICK);
    if(!waitForGit() || rows.size()!=100 || !localView.more)return 270;
    CommitJumpDriver{CommitJumpDriver::Compare}.run(h,waitForGit);
    if(!waitOlder() || rows.size()!=200 || localView.more || rows.back().at("title")!="Revision 6")return 122;
    send(h,LOCAL_HISTORY,BM_CLICK);
    if(!waitForGit())return 123;
    send(h,LOG_MORE,BM_CLICK);
    SendMessageW(h,WM_COMMAND,LOG_COMPARE,0);
    if(!compareSearch.picker || !compareSearch.worker.valid())return 275;
    selectAccount(h,1);
    for(int i=0;i<500 && compareSearch.worker.valid();++i){Sleep(10);compareSearch.poll(h);}
    if(compareSearch.picker || compareSearch.worker.valid() || localView.choosing ||
       !text(h,COMPARE_QUERY).empty() || IsWindowVisible(GetDlgItem(h,PICKER_LIST)))return 276;
    if(!waitOlder() || localMode || !repoLibrary.recent.empty() || !repoLibrary.owners.empty() || rows.size()>=100)return 50;
    if(auto error=newRepositoryWindows(h))return error;
    if(!repositoryAccountWindows(h,settle))return 403;
    if(auto error=publishWindows(h))return error;
    accountWorktreeWindows(h,night,settle);
    repositoryStatusWindows(h,night);
    listedAccountWindows(h,night,settle);
    patchTextWindows(h,night,settle);
    movePreviewWindows(h,settle);
    rangeDetailsWindows(h,settle);
    largeFileJumpWindows(h,settle);
    for(bool incoming:{true,false}) {
        std::wstring name=incoming?L"sync-incoming-":L"sync-outgoing-";
        desktop.open(h,utfPath(std::filesystem::absolute(name+(night?L"dark":L"light"))));
        if(!settle())return 427;
        syncPreviewWindows(h,incoming,false,settle);
    }
    trackingSyncWindows(h,night,settle);
    syncPanelWindows(h,settle);
    syncPreviewWindows(h,true,true,settle);
    automaticFetchWindows(h);
    fetchProgressWindows(h,settle);
    std::filesystem::remove_all(fixtureSettings);
    DestroyWindow(h);
    Gdiplus::GdiplusShutdown(token);
    return 0;
}
