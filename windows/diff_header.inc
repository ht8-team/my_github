int pathCopyKey(UINT msg,WPARAM w) {
    if((msg!=WM_GETDLGCODE && msg!=WM_KEYDOWN && msg!=WM_SYSKEYDOWN) ||
       w!='C' || GetKeyState(VK_CONTROL)>=0 || GetKeyState(VK_SHIFT)<0)return 0;
    return GetKeyState(VK_MENU)<0?FILE_COPY_FULL:FILE_COPY_RELATIVE;
}
// The button owns display strings, never a pointer into the current file list.
// Resolve actions against the live selection, not the painted abbreviation.
struct DiffHeader {
    std::wstring path,previous,detail;
    std::string kind;
    Json counts;
    bool worktree=false;
    std::wstring caption() const {
        if(path.empty())return {};
        auto title=previous.empty()?path:previous+L"  →  "+path;
        if(!kind.empty())title+=L"    ·    "+wide(kind);
        if(!detail.empty())title+=L"    ·    "+detail;
        return L"复制相对路径    "+title;
    }
    void update(HWND h,const Json* row,bool changes,std::wstring extra={},const Json& stats=nullptr) {
        auto button=GetDlgItem(h,DIFF_COPY);
        path=row?wide(row->value(changes?"path":"title","")):L"";
        previous=row?wide(row->value("oldPath","")):L"";
        kind=row?row->value("kind",""):"";
        worktree=changes;detail=std::move(extra);counts=stats;
        auto title=caption();
        if(text(h,DIFF_COPY)!=title)set(h,DIFF_COPY,title);
        ShowWindow(button,path.empty()?SW_HIDE:SW_SHOWNA);
        InvalidateRect(button,nullptr,FALSE);
    }
    struct Layout {
        RECT name{},note{};
        int copy=0;
    };
    Layout measure(HWND h,HDC dc,RECT r) const {
        auto u=[&](int n){return px(h,n);};
        Layout result;
        auto& fonts=uiFonts(h);
        r.left+=u(28);r.right-=u(4);
        if(!detail.empty()) {
            int desired=labelWidth(dc,detail,fonts.compactFont);
            int room=std::max(0,int(r.right-r.left)-u(88));
            if(room>=u(40)) {
                result.note=r;result.note.left=r.right-std::min(desired,room);
                r.right=result.note.left-u(12);
            }
        }
        r.right-=u(25);
        result.name=r;
        auto width=[&](std::wstring name) {
            std::replace(name.begin(),name.end(),L'/',L'\\');
            return labelWidth(dc,name,fonts.compactBold);
        };
        int size=width(path);
        if(!previous.empty())size+=u(21)+width(previous);
        result.copy=std::min(int(r.left)+size,int(r.right))+u(6);
        return result;
    }
    void draw(HWND h,const DRAWITEMSTRUCT& item) const {
        auto dc=item.hDC;auto r=item.rcItem;
        auto u=[&](int n){return px(h,n);};
        bool disabled=item.itemState&ODS_DISABLED;
        bool hot=!disabled && (hovered==item.hwndItem || (item.itemState&ODS_FOCUS));
        fill(dc,r,(item.itemState&ODS_SELECTED)?highlight:worktree?surface:canvas);
        if(path.empty() || r.right<u(55))return;
        int mid=r.bottom/2;
        fileStatus(h,dc,u(4),mid,kind,false);
        if(counts.is_object())r.right=lineCounts(h,dc,{u(142),0,r.right,r.bottom},counts);
        auto layout=measure(h,dc,r);
        auto& fonts=uiFonts(h);
        if(!IsRectEmpty(&layout.note))label(dc,layout.note,detail,fonts.compactFont,muted,DT_RIGHT);
        previewPaths(h,dc,layout.name,previous,path,hot?accent:ink,muted,fonts.compactBold);
        glyph(dc,LOG_COPY,layout.copy,mid-u(8),u(16),hot?accent:muted);
        if(item.itemState&ODS_FOCUS)DrawFocusRect(dc,&item.rcItem);
    }
    static bool input(HWND h,HWND item,UINT msg,WPARAM w,LPARAM l,ListTips& tip) {
        bool showing=tip.list==item && tip.visible;
        if(showing && (msg==WM_MOUSELEAVE || msg==WM_KILLFOCUS || msg==WM_LBUTTONDOWN ||
           msg==WM_RBUTTONDOWN || msg==WM_SETTEXT || msg==WM_SHOWWINDOW || msg==WM_DESTROY ||
           msg==WM_ENABLE || msg==WM_SIZE))tip.clear();
        if(msg==WM_MOUSEMOVE && hovered!=item) {
            TRACKMOUSEEVENT track{sizeof track,TME_LEAVE|TME_HOVER,item,450};
            TrackMouseEvent(&track);
        }
        if(msg==WM_CHAR && (w==VK_RETURN || w==3))return true;
        bool key=msg==WM_KEYDOWN || msg==WM_GETDLGCODE;
        auto pathCommand=pathCopyKey(msg,w);
        bool copy=pathCommand || (key && w==VK_RETURN && GetKeyState(VK_MENU)>=0 &&
            GetKeyState(VK_SHIFT)>=0 && GetKeyState(VK_CONTROL)>=0);
        if(msg!=WM_MOUSEHOVER && !copy && !(key && (w==VK_F1 || (w==VK_ESCAPE && showing))))return false;
        if(msg==WM_GETDLGCODE)return true;
        tip.clear();
        if(!IsWindowVisible(item) || !IsWindowEnabled(item))return true;
        if(copy) {
            if(!(l&(1L<<30))) {
                if(pathCommand==FILE_COPY_FULL)SendMessageW(h,WM_COMMAND,FILE_COPY_FULL,LPARAM(item));
                else SendMessageW(item,BM_CLICK,0,0);
            }
        } else if(msg==WM_MOUSEHOVER || w==VK_F1) {
            RECT box{};GetClientRect(item,&box);
            tip.list=item;
            tip.show(item,-1,{px(h,12),box.bottom},text(h,DIFF_COPY)+L"\r\nCtrl+Alt+C 复制完整路径    ·    右键查看文件操作");
        }
        return true;
    }
} diffHeader;
