void togglePatchGroup(HWND h,int id) {
    auto& view=patchView;
    if(!desktop.canPickLines() || desktop.previewQueued || view.lineDrag.active() || view.textDrag ||
       view.hasTextSelection() || !view.toggleGroup(id))return;
    auto group=view.groups[id];
    desktop.linesChanged(h);
    set(h,STATUS,std::wstring(group.full()?L"已勾选":L"已取消勾选")+L"这组 "+displayCount(group.size())+
        L" 行变更    ·    回车切换整组，空格切换单行");
}
// Run before dialog accelerators while the gutter owns capture. Changes
// remain a preview until mouse-up, including in the file and group counts.
bool dragLineInput(HWND h,HWND item,UINT msg,WPARAM w,LPARAM l) {
    auto& view=patchView;
    auto& drag=view.lineDrag;
    bool timer=msg==WM_TIMER && w==PatchView::scrollLinesTimer;
    bool escape=msg==WM_KEYDOWN && w==VK_ESCAPE;
    if(escape || msg==WM_CAPTURECHANGED || msg==WM_CANCELMODE || msg==WM_KILLFOCUS ||
       msg==WM_DESTROY || (msg==WM_SHOWWINDOW && !w) || !desktop.canPickLines() ||
       desktop.previewQueued || GetCapture()!=item) {
        view.endLineDrag(item);
        return escape || timer || msg==WM_LBUTTONUP;
    }
    if(msg==WM_GETDLGCODE || msg==WM_KEYDOWN || msg==WM_CHAR || msg==WM_CONTEXTMENU ||
       msg==WM_LBUTTONDOWN || msg==WM_LBUTTONDBLCLK || msg==WM_RBUTTONDOWN)return true;
    if(!timer && msg!=WM_MOUSEMOVE && msg!=WM_LBUTTONUP)return false;
    if(!timer)view.dragPoint={short(LOWORD(l)),short(HIWORD(l))};
    RECT client{};GetClientRect(item,&client);
    int y=view.dragPoint.y;
    if(timer) {
        if(y>=0 && y<client.bottom)return true;
        // Keep scrolling when the pointer is stationary beyond an edge.
        SendMessageW(item,WM_VSCROLL,y<0?SB_LINEUP:SB_LINEDOWN,0);
    }
    y=std::clamp(y,0,std::max(0,int(client.bottom)-1));
    int height=std::max(1,int(send(h,PATCH_VIEW,LB_GETITEMHEIGHT)));
    int row=int(send(h,PATCH_VIEW,LB_GETTOPINDEX))+y/height;
    bool right=view.split() && view.dragPoint.x>=client.right/2;
    // An unpaired insertion or deletion has only one meaningful side.
    // Headers, context and fold controls never become range endpoints.
    int index=view.logical(row,right,true);
    if(index>=0 && view.lines[index].key && index!=drag.last) {
        drag.last=index;
        desktop.showLineCount(h);
    }
    if(msg==WM_LBUTTONUP) {
        int end=drag.last;
        view.anchor=drag.first;
        bool changed=view.changeRange(drag.first,end,drag.adding);
        view.endLineDrag(item);
        int target=view.rowOf[end];
        view.side(view.split() && view.display[target].right==end);
        send(h,PATCH_VIEW,LB_SETCURSEL,target);
        if(changed)desktop.linesChanged(h);
        else desktop.controls(h);
    }
    return true;
}
// The native listbox keeps caret, focus and scrolling. Only its gutter
// owns the drag gesture. The preview never writes to the Git index.
bool lineInput(HWND h,HWND item,UINT msg,WPARAM w,LPARAM l) {
    auto& view=patchView;
    if(localView.splitDiff && msg==WM_KEYDOWN && (w==VK_LEFT || w==VK_RIGHT)) {
        view.side(w==VK_RIGHT);
        InvalidateRect(item,nullptr,FALSE);
        return true;
    }
    if(msg==WM_MOUSELEAVE || msg==WM_VSCROLL || msg==WM_MOUSEWHEEL || msg==WM_KILLFOCUS) {
        if(view.hotGroup>=0){view.hotGroup=-1;InvalidateRect(item,nullptr,FALSE);}
    }
    if(!desktop.canPickLines()) {
        bool keyboard=(msg==WM_KEYDOWN || msg==WM_GETDLGCODE) && (w==VK_RETURN || w==VK_SPACE) &&
            GetKeyState(VK_CONTROL)>=0 && GetKeyState(VK_SHIFT)>=0 && GetKeyState(VK_MENU)>=0;
        if((!keyboard && msg!=WM_LBUTTONDOWN) || !localMode || localLog || localView.stash ||
           localView.merging() || localView.detached || !localView.ignoreWhitespace() ||
           desktop.task.valid() || desktop.previewQueued || view.hasTextSelection() ||
           !IsWindowVisible(GetDlgItem(h,DIFF_REVEAL)))return false;
        int row=int(send(h,PATCH_VIEW,LB_GETCURSEL));
        bool right=view.rightSide;
        if(!keyboard) {
            POINT p{short(LOWORD(l)),short(HIWORD(l))};
            RECT client{};GetClientRect(item,&client);
            right=view.split() && p.x>=client.right/2;
            if(!PtInRect(&client,p) || p.x-(right?client.right/2:0)>=view.gutter(h,right))return false;
            row=int(send(h,PATCH_VIEW,LB_GETTOPINDEX))+p.y/std::max(1,int(send(h,PATCH_VIEW,LB_GETITEMHEIGHT)));
        }
        int index=view.logical(row,right,keyboard);
        if(index<0 || (view.lines[index].kind!=L'+' && view.lines[index].kind!=L'-'))return false;
        if(msg!=WM_GETDLGCODE && (!keyboard || !(l&(1L<<30))))whitespaceHint.show(h,row,index,right);
        return true;
    }
    if(msg==WM_MOUSEMOVE || msg==WM_SETCURSOR || msg==WM_LBUTTONDOWN || msg==WM_LBUTTONDBLCLK) {
        POINT p{short(LOWORD(l)),short(HIWORD(l))};
        if(msg==WM_SETCURSOR){GetCursorPos(&p);ScreenToClient(item,&p);}
        RECT client{};GetClientRect(item,&client);
        int height=std::max(1,int(send(h,PATCH_VIEW,LB_GETITEMHEIGHT)));
        int row=int(send(h,PATCH_VIEW,LB_GETTOPINDEX))+p.y/height;
        int group=PtInRect(&client,p)?view.groupHit(h,row,p.x):-1;
        if(msg==WM_MOUSEMOVE && group!=view.hotGroup) {
            view.hotGroup=group;
            if(group>=0) {
                TRACKMOUSEEVENT track{sizeof(track),TME_LEAVE,item,0};
                TrackMouseEvent(&track);
            }
            InvalidateRect(item,nullptr,FALSE);
        }
        if(group>=0) {
            if(msg==WM_SETCURSOR){SetCursor(LoadCursorW(nullptr,IDC_HAND));return true;}
            if(msg==WM_LBUTTONDOWN) {
                SetFocus(item);send(h,PATCH_VIEW,LB_SETCURSEL,row);
                view.side(view.split() && view.logical(row,true)>=0);
                togglePatchGroup(h,group);
            }
            return true;
        }
    }
    if(msg==WM_KEYDOWN && w==VK_SPACE && GetKeyState(VK_CONTROL)<0 && GetKeyState(VK_SHIFT)<0) {
        view.anchor=-1;
        if(view.changeRange(0,int(view.lines.size())-1,false))desktop.linesChanged(h);
        return true;
    }
    if(msg==WM_KEYDOWN && w==VK_SPACE) {
        if(!(l&(1L<<30)) && view.toggle(int(send(h,PATCH_VIEW,LB_GETCURSEL)),GetKeyState(VK_SHIFT)<0))
            desktop.linesChanged(h);
        return true;
    }
    if(msg==WM_KEYDOWN && w=='A' && GetKeyState(VK_CONTROL)<0 && GetKeyState(VK_SHIFT)>=0) {
        view.anchor=-1;
        if(view.changeRange(0,int(view.lines.size())-1,true))desktop.linesChanged(h);
        return true;
    }
    if(msg==WM_LBUTTONDOWN || msg==WM_LBUTTONDBLCLK) {
        int x=short(LOWORD(l)),y=short(HIWORD(l));
        int height=std::max(1,int(send(h,PATCH_VIEW,LB_GETITEMHEIGHT)));
        int row=int(send(h,PATCH_VIEW,LB_GETTOPINDEX))+y/height;
        if(x<0 || y<0 || size_t(row)>=view.display.size())return false;
        int mid=view.width(h)/2;
        bool right=localView.splitDiff && x>=mid;
        int index=view.logical(row,right);
        if(index<0)return true;
        const auto& line=view.lines[index];
        view.side(right);
        if((right && line.kind==L'@') || x-(right?mid:0)>=view.gutter(h,right) ||
           (!line.key && line.kind!=L'@'))return false;
        SetFocus(item);
        send(h,PATCH_VIEW,LB_SETCURSEL,row);
        if(line.kind==L'@' || (w&MK_SHIFT)) {
            if(view.toggle(row,(w&MK_SHIFT)!=0))desktop.linesChanged(h);
        } else {
            if(desktop.previewQueued)return true;
            SetCapture(item);
            if(GetCapture()==item) {
                view.hotGroup=-1;
                view.lineDrag.begin(view.lines,index);
                view.dragPoint={x,y};
                SetTimer(item,PatchView::scrollLinesTimer,60,nullptr);
                desktop.stageControls(h);
                desktop.showLineCount(h);
            }
        }
        return true;
    }
    return false;
}

void diffCommand(HWND h,int id,int notification) {
    if(!IsWindowVisible(GetDlgItem(h,PATCH_VIEW)))return;
    if(id==DIFF_OPTIONS) {
        diffPanel.toggle(h,localView.splitDiff,localView.ignoreWhitespace(),patchView.highlightCode,
                         !localLog && !localView.stash && !localView.merging() && !localView.detached);
        return;
    }
    if(patchView.searchCommand(h,id,notification,[&]{arrange(h);})) {
        if(id!=DIFF_QUERY || notification==EN_CHANGE)desktop.controls(h);
        return;
    }
    if(id==DIFF_SYNTAX) {
        patchView.toggleColors(h);
        diffPanel.remember(localView.diffPage(),id);
    } else if(id==DIFF_SPACE && !desktop.task.valid()) {
        auto page=localView.diffPage();
        localView.filters[page]=!localView.filters[page];
        diffPanel.remember(page);
        if(localView.stash)desktop.showStash(h,desktop.stashPosition,desktop.fileIndex);
        else desktop.preview(h);
        arrange(h);
        set(h,STATUS,!localView.ignoreWhitespace()?L"已显示全部差异":
            localLog || localView.stash?L"当前预览已隐藏空白变更。":
            L"已隐藏空白变更，暂停按行和按块操作。整文件操作仍包括空白，原来的行选择保留。");
    } else if(id==DIFF_UNIFIED || id==DIFF_SPLIT) {
        if(localView.splitDiff!=(id==DIFF_SPLIT)) {
            localView.splitDiff=id==DIFF_SPLIT;
            diffPanel.remember(localView.diffPage(),id);
            patchView.arrangeRows(h,true);
            arrange(h);
        }
        if(!diffPanel.open())SetFocus(GetDlgItem(h,PATCH_VIEW));
    }
    if(diffPanel.open())diffPanel.sync(localView.splitDiff,localView.ignoreWhitespace(),patchView.highlightCode);
    desktop.controls(h);
}
