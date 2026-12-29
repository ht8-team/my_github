// The native listbox keeps caret, focus and scrolling. Only its gutter
// owns the drag gesture. The preview never writes to the Git index.
bool lineInput(HWND h,HWND item,UINT msg,WPARAM w,LPARAM l) {
    auto& view=patchView;
    if(msg==WM_CAPTURECHANGED || msg==WM_CANCELMODE) {
        if(view.dragStart>=0) {
            view.dragStart=view.dragEnd=-1;
            InvalidateRect(item,nullptr,FALSE);
        }
        return false;
    }
    if(localView.splitDiff && msg==WM_KEYDOWN && (w==VK_LEFT || w==VK_RIGHT) && view.dragStart<0) {
        view.side(w==VK_RIGHT);
        InvalidateRect(item,nullptr,FALSE);
        return true;
    }
    if(!desktop.canPickLines())return false;
    if(msg==WM_KEYDOWN && w==VK_SPACE && GetKeyState(VK_CONTROL)<0 && GetKeyState(VK_SHIFT)<0) {
        if(view.changeRange(0,int(view.lines.size())-1,false))desktop.linesChanged(h);
        return true;
    }
    if(msg==WM_KEYDOWN && w==VK_SPACE) {
        if(!(l&(1L<<30)) && view.toggle(int(send(h,PATCH_VIEW,LB_GETCURSEL)),GetKeyState(VK_SHIFT)<0))
            desktop.linesChanged(h);
        return true;
    }
    if(msg==WM_KEYDOWN && w=='A' && GetKeyState(VK_CONTROL)<0 && GetKeyState(VK_SHIFT)>=0) {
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
        if((right && line.kind==L'@') || x-(right?mid:0)>=view.gutter(h) ||
           (!line.key && line.kind!=L'@'))return false;
        SetFocus(item);
        send(h,PATCH_VIEW,LB_SETCURSEL,row);
        if(line.kind==L'@' || (w&MK_SHIFT)) {
            if(view.toggle(row,(w&MK_SHIFT)!=0))desktop.linesChanged(h);
        } else {
            view.dragStart=view.dragEnd=view.anchor=row;
            view.adding=!line.included;
            SetCapture(item);
            InvalidateRect(item,nullptr,FALSE);
        }
        return true;
    }
    if((msg==WM_MOUSEMOVE || msg==WM_LBUTTONUP) && view.dragStart>=0 && GetCapture()==item) {
        RECT client{};GetClientRect(item,&client);
        int y=short(HIWORD(l));
        if(y<0 || y>=client.bottom)SendMessageW(item,WM_VSCROLL,y<0?SB_LINEUP:SB_LINEDOWN,0);
        y=std::clamp(y,0,std::max(0,int(client.bottom)-1));
        auto height=std::max(1,int(send(h,PATCH_VIEW,LB_GETITEMHEIGHT)));
        int row=std::clamp(int(send(h,PATCH_VIEW,LB_GETTOPINDEX))+y/height,0,int(view.display.size())-1);
        if(row!=view.dragEnd) {
            view.dragEnd=row;
            InvalidateRect(item,nullptr,FALSE);
        }
        if(msg==WM_LBUTTONUP) {
            bool changed=view.range(view.dragStart,row,view.adding);
            view.dragStart=view.dragEnd=-1;
            ReleaseCapture();
            send(h,PATCH_VIEW,LB_SETCURSEL,row);
            if(changed)desktop.linesChanged(h);
            else desktop.controls(h);
        }
        return true;
    }
    return false;
}

void diffCommand(HWND h,int id,int notification) {
    if(!IsWindowVisible(GetDlgItem(h,PATCH_VIEW)))return;
    if(id==DIFF_OPTIONS) {
        diffPanel.toggle(h,localView.splitDiff,localView.ignoreWhitespace(),
                         !localLog && !localView.stash && !localView.merging() && !localView.detached,true);
        return;
    }
    if(id==DIFF_FIND || id==DIFF_CLOSE) {
        localView.findDiff=id==DIFF_FIND;
        arrange(h);
        patchView.search(h);
        SetFocus(GetDlgItem(h,localView.findDiff?DIFF_QUERY:PATCH_VIEW));
        if(localView.findDiff)send(h,DIFF_QUERY,EM_SETSEL,0,-1);
    } else if(id==DIFF_QUERY) {
        if(notification!=EN_CHANGE || !localView.findDiff)return;
        patchView.search(h);
    } else if(id==DIFF_PREV || id==DIFF_NEXT) {
        patchView.locate(h,id==DIFF_PREV?-1:1);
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
            diffPanel.remember(localView.diffPage(),true);
            patchView.arrangeRows(h,true);
            arrange(h);
        }
        if(!diffPanel.open())SetFocus(GetDlgItem(h,PATCH_VIEW));
    }
    if(diffPanel.open())diffPanel.sync(localView.splitDiff,localView.ignoreWhitespace());
    desktop.controls(h);
}
