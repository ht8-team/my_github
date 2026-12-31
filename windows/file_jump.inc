// Search a snapshot of the list. Keep the original Git indexes even when
// the same path appears in several stash layers or the ranking changes.
struct FileJump {
    struct Entry {
        std::wstring path,group,oldPath;
        std::string kind;
    };
    std::vector<Entry> entries;
    ChangeList search,previous;
    int current,choice=-1;
    explicit FileJump(const Json& files,int index):current(index) {
        entries.reserve(files.size());search.paths.reserve(files.size());previous.paths.reserve(files.size());
        for(const auto& row:files) {
            auto path=wide(row.value("title",""));
            search.paths.push_back(ChangeList::fold(path));
            auto oldPath=wide(row.value("oldPath",""));
            previous.paths.push_back(ChangeList::fold(oldPath));
            entries.push_back({std::move(path),wide(row.value("group","")),std::move(oldPath),row.value("kind","")});
        }
    }
    int selectedIndex(HWND h) const {
        auto row=send(h,ITEMS,LB_GETCURSEL);
        return size_t(row)<search.indices.size()?search.indices[row]:-1;
    }
    void filter(HWND h) {
        previous.query=search.query=ChangeList::fold(text(h,QUERY));
        auto& order=search.indices;
        send(h,ITEMS,WM_SETREDRAW,FALSE);
        send(h,ITEMS,LB_RESETCONTENT);
        order.clear();
        std::vector<int> scores(entries.size());
        for(int i=0;i<int(entries.size());++i) {
            // Prefer a destination over an equally good source match.
            scores[i]=2*search.rank(search.paths[i]);
            if(!previous.paths[i].empty() && !search.query.empty())
                scores[i]=std::max(scores[i],2*previous.rank(previous.paths[i])-1);
            if(scores[i])order.push_back(i);
        }
        if(!search.query.empty())std::stable_sort(order.begin(),order.end(),
            [&](int a,int b){return scores[a]>scores[b];});
        send(h,ITEMS,LB_INITSTORAGE,order.size(),0);
        int focus=0;
        for(int row=0;row<int(order.size());++row) {
            int i=order[row];
            if(search.query.empty() && i==current)focus=row;
            auto& file=entries[i];
            auto name=file.path+L"    "+file.group+L"  "+wide(file.kind);
            if(!file.oldPath.empty())name=file.oldPath+L"  →  "+name;
            if(send(h,ITEMS,LB_ADDSTRING,0,(LPARAM)name.c_str())!=row) {
                order.resize(row);break;
            }
        }
        if(!order.empty())send(h,ITEMS,LB_SETCURSEL,size_t(focus)<order.size()?focus:0);
        send(h,ITEMS,WM_SETREDRAW,TRUE);
        ShowWindow(GetDlgItem(h,ITEMS),order.empty()?SW_HIDE:SW_SHOWNA);
        ShowWindow(GetDlgItem(h,OPT_EMPTY),order.empty()?SW_SHOWNA:SW_HIDE);
        set(h,FILE_JUMP_COUNT,displayCount(order.size())+L" / "+displayCount(entries.size()));
        enabled(h,IDOK,!order.empty());
        RedrawWindow(h,nullptr,nullptr,RDW_ALLCHILDREN|RDW_INVALIDATE|RDW_ERASE);
    }
    void draw(HWND h,const DRAWITEMSTRUCT& d) const {
        auto u=[&](int n){return px(h,n);};
        auto r=d.rcItem;auto dc=d.hDC;
        bool picked=(d.itemState&ODS_SELECTED)!=0;
        bool focused=picked && GetFocus()==d.hwndItem;
        fill(dc,r,focused?blue:picked?highlight:surface);
        if(d.itemID>=search.indices.size())return;
        int i=search.indices[d.itemID];
        auto& file=entries[i];
        int mid=(r.top+r.bottom)/2;
        if(picked)fill(dc,{r.left,r.top,r.left+u(3),r.bottom},blue);
        fileStatus(h,dc,u(10),mid,file.kind,focused);
        auto detail=file.group.empty()?wide(file.kind):file.group+L"  ·  "+wide(file.kind);
        int right=r.right-u(12);
        int edge=right-labelWidth(dc,detail,compactFont);
        label(dc,{edge,r.top,right,r.bottom},detail,compactFont,focused?white:muted);
        previewPaths(h,dc,{u(35),r.top,edge-u(14),r.bottom},file.oldPath,file.path,focused?white:ink,
            focused?white:muted,compactBold,i,focused,search,previous);
        if(!picked)fill(dc,{r.left,r.bottom-1,r.right,r.bottom},border());
    }
    static LRESULT CALLBACK keys(HWND item,UINT msg,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR letter) {
        auto h=GetParent(item);
        bool field=GetDlgCtrlID(item)==QUERY;
        if(!field && (msg==WM_SETFOCUS || msg==WM_KILLFOCUS)) {
            InvalidateRect(item,nullptr,FALSE);InvalidateRect(h,nullptr,TRUE);
        }
        if(msg==WM_LBUTTONDBLCLK && !field) {
            auto hit=send(h,ITEMS,LB_ITEMFROMPOINT,0,l);
            RECT r{};
            if(HIWORD(hit) || send(h,ITEMS,LB_GETITEMRECT,LOWORD(hit),(LPARAM)&r)==LB_ERR ||
               !PtInRect(&r,POINT{short(LOWORD(l)),short(HIWORD(l))}))return 0;
            send(h,ITEMS,LB_SETCURSEL,LOWORD(hit));
            SendMessageW(h,WM_COMMAND,IDOK,0);return 0;
        }
        bool ctrl=GetKeyState(VK_CONTROL)<0 && GetKeyState(VK_MENU)>=0 && GetKeyState(VK_SHIFT)>=0;
        if(!field && letter=='J' && ctrl && w=='C') {
            if(msg==WM_GETDLGCODE)return DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l);
            if(msg==WM_KEYDOWN){SendMessageW(h,WM_COMMAND,RANGE_COPY,0);return 0;}
        }
        bool find=w==letter && ctrl;
        if((msg==WM_GETDLGCODE || msg==WM_KEYDOWN) && (find || (field && (w==VK_DOWN || w==VK_UP)))) {
            if(msg==WM_GETDLGCODE)return DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l);
            if(find){SetFocus(GetDlgItem(h,QUERY));send(h,QUERY,EM_SETSEL,0,-1);}
            else {
                int count=int(send(h,ITEMS,LB_GETCOUNT));
                int row=int(send(h,ITEMS,LB_GETCURSEL));
                if(count>0)send(h,ITEMS,LB_SETCURSEL,(row+(w==VK_DOWN?1:count-1))%count);
            }
            return 0;
        }
        return DefSubclassProc(item,msg,w,l);
    }
    static INT_PTR CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l) {
        auto self=reinterpret_cast<FileJump*>(GetWindowLongPtrW(h,DWLP_USER));
        if(msg==WM_MEASUREITEM && w==ITEMS) {
            reinterpret_cast<MEASUREITEMSTRUCT*>(l)->itemHeight=px(h,32);return TRUE;
        }
        if(msg==WM_INITDIALOG) {
            self=reinterpret_cast<FileJump*>(l);SetWindowLongPtrW(h,DWLP_USER,l);
            styleDialog(h);
            for(int id:{QUERY,ITEMS})SetWindowSubclass(GetDlgItem(h,id),keys,1,'L');
            send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
            send(h,QUERY,WM_SETFONT,(WPARAM)bodyFont,TRUE);
            send(h,QUERY,EM_SETCUEBANNER,TRUE,(LPARAM)L"输入文件名、新路径或原路径");
            for(int id:{FILE_JUMP_COUNT,INFO,OPT_EMPTY})send(h,id,WM_SETFONT,(WPARAM)compactFont,TRUE);
            fitDialogRows(h,ITEMS,std::max<size_t>(4,self->entries.size()));
            RECT r{};GetWindowRect(GetDlgItem(h,ITEMS),&r);
            MapWindowPoints(nullptr,h,reinterpret_cast<POINT*>(&r),2);
            MoveWindow(GetDlgItem(h,OPT_EMPTY),r.left,r.top,r.right-r.left,r.bottom-r.top,FALSE);
            self->filter(h);SetFocus(GetDlgItem(h,QUERY));return FALSE;
        }
        if(!self)return FALSE;
        if(msg==WM_DRAWITEM && w==ITEMS){self->draw(h,*reinterpret_cast<DRAWITEMSTRUCT*>(l));return TRUE;}
        if(msg==WM_CLOSE){EndDialog(h,IDCANCEL);return TRUE;}
        if(msg!=WM_COMMAND)return FALSE;
        if(LOWORD(w)==QUERY && HIWORD(w)==EN_CHANGE){self->filter(h);return TRUE;}
        if(LOWORD(w)==IDCANCEL){EndDialog(h,IDCANCEL);return TRUE;}
        if(LOWORD(w)==IDOK) {
            self->choice=self->selectedIndex(h);
            if(self->choice>=0)EndDialog(h,IDOK);
            return TRUE;
        }
        return FALSE;
    }
};
bool locatorKey(HWND h,int id,UINT msg,WPARAM w,LPARAM l,int command,WPARAM letter) {
    if(msg==WM_CHAR && w==letter-'A'+1)return true;
    if(msg!=WM_KEYDOWN && msg!=WM_GETDLGCODE)return false;
    bool shortcut=w==letter && GetKeyState(VK_CONTROL)<0 && GetKeyState(VK_SHIFT)>=0 && GetKeyState(VK_MENU)>=0;
    if(!shortcut && !(id==command && w==VK_RETURN))return false;
    if(msg==WM_KEYDOWN && !(l&(1L<<30)))SendMessageW(h,WM_COMMAND,command,0);
    return true;
}
bool canJumpToFile(HWND h) {
    return IsWindowVisible(GetDlgItem(h,LOG_FILES)) && IsWindowEnabled(GetDlgItem(h,LOG_FILES)) &&
        send(h,LOG_FILES,LB_GETCOUNT)>0;
}
void jumpToFile(HWND h,const Json& files) {
    if(!canJumpToFile(h) || size_t(send(h,LOG_FILES,LB_GETCOUNT))!=files.size())return;
    FileJump picker(files,int(send(h,LOG_FILES,LB_GETCURSEL)));
    auto opened=generation;
    if(DialogBoxParamW(app,MAKEINTRESOURCEW(FILE_JUMP_DIALOG),h,FileJump::proc,(LPARAM)&picker)!=IDOK)return;
    int index=picker.choice;
    if(opened!=generation || !canJumpToFile(h) || size_t(index)>=files.size() || files.size()!=picker.entries.size())return;
    const auto& row=files.at(index);
    const auto& match=picker.entries[index];
    if(wide(row.value("title",""))!=match.path || wide(row.value("group",""))!=match.group ||
       wide(row.value("oldPath",""))!=match.oldPath || row.value("kind","")!=match.kind)return;
    auto item=GetDlgItem(h,LOG_FILES);
    SetFocus(item);
    if(index!=send(h,LOG_FILES,LB_GETCURSEL) && send(h,LOG_FILES,LB_SETCURSEL,index)!=LB_ERR)
        SendMessageW(h,WM_COMMAND,MAKEWPARAM(LOG_FILES,LBN_SELCHANGE),LPARAM(item));
}
