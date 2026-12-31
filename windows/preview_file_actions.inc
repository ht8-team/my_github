// Part of PullPreview. Never use the main window's file index or current
// branch when resolving a file in this independent comparison.
std::string publishedTip;
unsigned fileRevision=0;
RECT grip{};
bool dragging=false;
int startX=0,initial=0,displayed=0;
Pane filePane() const {return syncing?Pane::syncFiles:Pane::pullFiles;}
int split(HWND h,int width) const {
    return px(h,16)+panes.fit(h,filePane(),width-px(h,29));
}
void resizeFiles(HWND h,int wanted) {
    RECT rect{};GetClientRect(h,&rect);
    auto pane=filePane();
    auto spec=PaneWidths::spec(pane);
    int room=unpx(h,rect.right-px(h,29+spec.reserve));
    int high=std::clamp(room,spec.minimum,PaneWidths::limit);
    int next=std::clamp(wanted,spec.minimum,high);
    if(panes.value(pane)!=next){panes.value(pane)=next;layout(h);}
}
void stepFiles(HWND h,int step) {
    if(files.empty() || verifying || dragging)return;
    auto pane=filePane();
    if(step) {
        int current=unpx(h,grip.left-px(h,12));
        if(step>0 && current<panes.value(pane))return;
        resizeFiles(h,current+step);
    } else {panes.value(pane)=PaneWidths::spec(pane).standard;layout(h);}
    panes.save(pane);
}
void finishResize(HWND h,bool save) {
    if(!std::exchange(dragging,false))return;
    if(GetCapture()==h)ReleaseCapture();
    if(save)panes.save(filePane());
    else panes.value(filePane())=initial;
    layout(h);
}
bool resizeInput(HWND h,UINT msg,WPARAM w,LPARAM l) {
    if(msg==WM_SETCURSOR && HWND(w)==h && !verifying) {
        POINT p{};GetCursorPos(&p);ScreenToClient(h,&p);
        if(dragging || PtInRect(&grip,p)) {
            SetCursor(LoadCursorW(nullptr,IDC_SIZEWE));SetWindowLongPtrW(h,DWLP_MSGRESULT,TRUE);return true;
        }
    }
    if(dragging) {
        if(msg==WM_CANCELMODE || msg==WM_CAPTURECHANGED || msg==WM_CLOSE || msg==WM_SIZE)finishResize(h,false);
        if(msg==WM_MOUSEMOVE || msg==WM_LBUTTONUP) {
            int dx=short(LOWORD(l))-startX;
            if(dx)resizeFiles(h,unpx(h,displayed+dx));
            else if(panes.value(filePane())!=initial){panes.value(filePane())=initial;layout(h);}
            if(msg==WM_LBUTTONUP)finishResize(h,true);
            return true;
        }
    }
    if(!verifying && (msg==WM_LBUTTONDOWN || msg==WM_LBUTTONDBLCLK)) {
        POINT p{short(LOWORD(l)),short(HIWORD(l))};
        if(!PtInRect(&grip,p))return false;
        if(msg==WM_LBUTTONDBLCLK){stepFiles(h,0);return true;}
        initial=panes.value(filePane());startX=p.x;displayed=grip.left-px(h,12);
        SetCapture(h);dragging=GetCapture()==h;
        InvalidateRect(h,&grip,TRUE);return true;
    }
    return false;
}
FileTarget fileAt(int row) const {
    if(verifying || size_t(row)>=files.size() || folder!=desktop.path || owner!=recentOwner())return {};
    auto target=workspaceFile(folder,files.at(row),FileTarget::View::Comparison);
    if(target.valid() && !target.deleted && !publishedTip.empty())
        target.web=mygh::snapshotUrl(repo,publishedTip,target.gitPath());
    return target;
}
void showFileActions(HWND h,LPARAM point,bool toolbar) {
    if(verifying || dragging || !canJumpToFile(h))return;
    POINT anchor{};
    int row=menuRowAt(h,LOG_FILES,point,anchor);
    if(row<0)return;
    if(toolbar) {
        RECT r{};GetWindowRect(GetDlgItem(h,PR_FILE_ACTIONS),&r);
        anchor={r.left,r.bottom};
    }
    if(row!=index) {
        if(send(h,LOG_FILES,LB_SETCURSEL,row)==LB_ERR)return;
        SendMessageW(h,WM_COMMAND,MAKEWPARAM(LOG_FILES,LBN_SELCHANGE),LPARAM(GetDlgItem(h,LOG_FILES)));
    }
    auto target=fileAt(row);
    if(!target.valid()){set(h,INFO,L"无法将该文件名转换为 Windows 路径");return;}
    auto opened=fileRevision;
    auto menu=target.menu();
    auto command=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY|TPM_RIGHTBUTTON,
                                anchor.x,anchor.y,0,h,nullptr);
    DestroyMenu(menu);
    if(!command || opened!=fileRevision || row!=index || row!=send(h,LOG_FILES,LB_GETCURSEL) ||
       target!=fileAt(row))return;
    if(command==PR_RESET_FILES)stepFiles(h,0);
    else target.perform(h,command);
}
bool fileInput(HWND h,int id,UINT msg,WPARAM w,LPARAM l) {
    if(id==LOG_FILES && msg==WM_LBUTTONDBLCLK) {
        if(verifying || (w&(MK_CONTROL|MK_SHIFT)))return true;
        int row=listRowAt(h,id,l);
        if(row<0 || row!=index || row!=send(h,id,LB_GETCURSEL))return true;
        auto target=fileAt(row);
        if(target.available(true))target.perform(h,FILE_EDITOR);
        else set(h,INFO,L"当前工作区中没有可打开的文件");
        return true;
    }
    if(msg==WM_CHAR && ((id==LOG_FILES && w==3) || (id==PR_FILE_ACTIONS && w==VK_RETURN)))return true;
    if(id==LOG_FILES)if(auto command=pathCopyKey(msg,w)) {
        if(msg!=WM_GETDLGCODE && !(l&(1L<<30)) && !verifying && !dragging && index==send(h,id,LB_GETCURSEL))
            fileAt(index).perform(h,command);
        return true;
    }
    if(msg!=WM_GETDLGCODE && msg!=WM_KEYDOWN)return false;
    bool ctrl=GetKeyState(VK_CONTROL)<0;
    if(GetKeyState(VK_SHIFT)<0 || GetKeyState(VK_MENU)<0)return false;
    bool menu=id==PR_FILE_ACTIONS && w==VK_RETURN && !ctrl;
    if(!menu && !(ctrl && id==LOG_FILES && (w=='8' || w=='9')))return false;
    if(msg==WM_GETDLGCODE || verifying || dragging)return true;
    if(menu) {
        if(!(l&(1L<<30)))showFileActions(h,-1,true);
    } else stepFiles(h,w=='9'?5:-5);
    return true;
}
void headerAction(HWND h,bool menu,LPARAM location,bool full=false) {
    if(verifying || dragging || index!=send(h,LOG_FILES,LB_GETCURSEL))return;
    auto target=fileAt(index);
    auto opened=fileRevision;
    auto command=headerCommand(h,header,target,menu,location,full);
    if(!command || opened!=fileRevision || index!=send(h,LOG_FILES,LB_GETCURSEL) || target!=fileAt(index))return;
    if(command==PR_RESET_FILES)stepFiles(h,0);
    else target.perform(h,command);
}
