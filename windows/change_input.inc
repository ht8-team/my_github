bool filterButton(int id) {
    return id==CF_OPTIONS || id==CF_PATH_CLEAR || id==CF_TOGGLE_BAR ||
           id==CF_REVIEW || id==CF_RELAX || id==CF_RESET;
}
std::wstring filterButtonHint(HWND h,int id) {
    if(filterPanel.open())return {};
    auto note=text(h,id);
    if(id==CF_OPTIONS)note+=L"    Alt+↓";
    if(id==CF_TOGGLE_BAR)note=changeList.open?L"收起筛选栏并清除条件    Ctrl+L":L"筛选变更文件    Ctrl+L";
    if(id==CF_RELAX)note+=L"\r\n保留其余条件和勾选，不改变 Git 暂存区";
    return note;
}
// Keep the native listbox cursor for navigation and assistive technology.
// The extra selected rows only exist on the Changes tab.
void selectVisibleChanges(HWND h) {
    if(localView.merging() || !fileList(ITEMS) || desktop.busy() || changeList.indices.empty())return;
    std::set<int> all;
    for(int i=0;i<int(changeList.indices.size());++i)all.insert(i);
    auto current=std::max(0,int(send(h,ITEMS,LB_GETCURSEL)));
    SetFocus(GetDlgItem(h,ITEMS));
    desktop.markFiles(h,current,std::move(all),current);
}

bool changeInput(HWND h,HWND item,UINT msg,WPARAM w,LPARAM l) {
    auto& list=changeList;
    if(list.indices.empty() || desktop.busy())return false;
    if(localView.merging()) {
        if(msg==WM_KEYDOWN && w==VK_RETURN && GetKeyState(VK_CONTROL)>=0) {
            if(!(l&(1L<<30)))desktop.command(h,LOCAL_STAGE,0);
            return true;
        }
        return msg==WM_CHAR && w=='\r';
    }
    if(msg==WM_GETDLGCODE)return w==VK_ESCAPE && list.multiple();
    // TranslateMessage can also send a character for a shortcut already
    // processed below. It must not start the listbox's type-to-select.
    if(msg==WM_CHAR)return w==' ' || w=='\r' || w==1 || w==3;
    if(msg!=WM_KEYDOWN && msg!=WM_LBUTTONDOWN)return false;
    int current=int(send(h,ITEMS,LB_GETCURSEL));
    if(current<0)return false;
    bool mouse=msg==WM_LBUTTONDOWN;
    bool ctrl=mouse?(w&MK_CONTROL)!=0:GetKeyState(VK_CONTROL)<0;
    bool shift=mouse?(w&MK_SHIFT)!=0:GetKeyState(VK_SHIFT)<0;
    int next=current;
    if(mouse) {
        auto hit=send(h,ITEMS,LB_ITEMFROMPOINT,0,l);
        RECT r{};
        next=LOWORD(hit);
        if(HIWORD(hit) || list.source(next)<0 || send(h,ITEMS,LB_GETITEMRECT,next,(LPARAM)&r)==LB_ERR ||
           !PtInRect(&r,POINT{short(LOWORD(l)),short(HIWORD(l))}))return false;
        if(LOWORD(l)<px(h,30)) {
            // A physical checkbox always addresses exactly one file.
            if(!list.multiple())return false;
            SetFocus(item);
            desktop.updateSelection(h,list.source(next));
            return true;
        }
        if(!ctrl && !shift && !list.multiple())return false;
        SetFocus(item);
    } else {
        if(GetKeyState(VK_MENU)<0)return false;
        if(!ctrl && !shift && w==VK_DELETE) {
            if(!(l&(1L<<30)))SendMessageW(h,WM_COMMAND,DISCARD_SELECTED,0);
            return true;
        }
        if(ctrl && !shift && w=='A'){selectVisibleChanges(h);return true;}
        if(w==VK_ESCAPE && list.multiple()){desktop.markFiles(h,current,{},-1);return true;}
        if(!ctrl && (w==VK_SPACE || w==VK_RETURN)) {
            if(!(l&(1L<<30)))desktop.command(h,LOCAL_TOGGLE,0);
            return true;
        }
        if(!shift && !list.multiple())return false;
        int last=int(list.indices.size())-1;
        RECT r{};GetClientRect(item,&r);
        int page=std::max(1,int(r.bottom)/std::max(1,int(send(h,ITEMS,LB_GETITEMHEIGHT)))-1);
        switch(w) {
            case VK_UP:--next;break;
            case VK_DOWN:++next;break;
            case VK_HOME:next=0;break;
            case VK_END:next=last;break;
            case VK_PRIOR:next-=page;break;
            case VK_NEXT:next+=page;break;
            default:return false;
        }
        next=std::clamp(next,0,last);
    }
    int anchor=next;
    std::set<int> marked;
    if(shift) {
        anchor=list.anchor<0?current:list.anchor;
        if(ctrl)marked=list.marked;
        for(int i=std::min(anchor,next);i<=std::max(anchor,next);++i)marked.insert(i);
    } else if(ctrl && mouse) {
        marked=list.marked;
        if(marked.empty())marked.insert(current);
        if(!marked.erase(next))marked.insert(next);
        else if(!marked.empty())next=marked.contains(current)?current:*marked.begin();
        anchor=next;
    }
    desktop.markFiles(h,next,std::move(marked),anchor);
    return true;
}
