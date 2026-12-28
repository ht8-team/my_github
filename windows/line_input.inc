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
    if(!desktop.canPickLines())return false;
    if(msg==WM_KEYDOWN && w==VK_SPACE) {
        if(!(l&(1L<<30)) && view.toggle(int(send(h,PATCH_VIEW,LB_GETCURSEL)),GetKeyState(VK_SHIFT)<0))
            desktop.linesChanged(h);
        return true;
    }
    if(msg==WM_KEYDOWN && w=='A' && GetKeyState(VK_CONTROL)<0) {
        if(view.changeRange(0,int(view.lines.size())-1,GetKeyState(VK_SHIFT)>=0))desktop.linesChanged(h);
        return true;
    }
    if(msg==WM_LBUTTONDOWN || msg==WM_LBUTTONDBLCLK) {
        auto hit=SendMessageW(item,LB_ITEMFROMPOINT,0,l);
        int row=LOWORD(hit);
        RECT bounds{};
        if(HIWORD(hit) || size_t(row)>=view.lines.size() ||
           SendMessageW(item,LB_GETITEMRECT,row,(LPARAM)&bounds)==LB_ERR ||
           short(HIWORD(l))>=bounds.bottom || short(LOWORD(l))>=bounds.left+px(h,111))return false;
        const auto& line=view.lines[row];
        if(!line.key && line.kind!=L'@')return false;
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
        int row=std::clamp(int(send(h,PATCH_VIEW,LB_GETTOPINDEX))+y/height,0,int(view.lines.size())-1);
        if(row!=view.dragEnd) {
            view.dragEnd=row;
            InvalidateRect(item,nullptr,FALSE);
        }
        if(msg==WM_LBUTTONUP) {
            bool changed=view.changeRange(view.dragStart,row,view.adding);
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
