// Exercise native mouse capture, keyboard selection and the actual Unicode
// clipboard on both the main diff and the independent PR dialog.
struct CodeDriver {
    HWND h;
    PatchView& view;
    static void check(bool ok,int line) {
        if(!ok){std::cerr<<"Diff text failed at line "<<line<<std::endl;std::exit(392);}
    }
    int find(const std::wstring& needle,wchar_t kind) const {
        for(int i=0;i<int(view.lines.size());++i)
            if(view.lines[i].kind==kind && view.lines[i].value.find(needle)!=needle.npos)return i;
        check(false,__LINE__);return -1;
    }
    LPARAM point(int i,int offset,bool right=false) const {
        RECT r{};
        check(send(h,PATCH_VIEW,LB_GETITEMRECT,view.rowOf[i],LPARAM(&r))!=LB_ERR,__LINE__);
        auto dc=GetDC(h);auto old=SelectObject(dc,mono);
        SIZE size{};
        const auto& line=view.lines[i];
        if(offset)check(GetTextExtentPoint32W(dc,view.visibleText(line).data(),view.visibleColumn(line,offset),&size)!=FALSE,__LINE__);
        SelectObject(dc,old);ReleaseDC(h,dc);
        return MAKELPARAM((right?view.width(h)/2:0)+view.gutter(h,right)+view.codePadding(h)+size.cx,
            (r.top+r.bottom)/2);
    }
    void drag(LPARAM a,LPARAM b) const {
        send(h,PATCH_VIEW,WM_LBUTTONDOWN,MK_LBUTTON,a);
        check(GetCapture()==GetDlgItem(h,PATCH_VIEW) && view.textDrag && !view.lineDrag.active(),__LINE__);
        send(h,PATCH_VIEW,WM_MOUSEMOVE,MK_LBUTTON,b);
        send(h,PATCH_VIEW,WM_LBUTTONUP,0,b);
        check(GetCapture()!=GetDlgItem(h,PATCH_VIEW) && !view.textDrag,__LINE__);
    }
    void key(int modifier,int key,bool shift=false) const {
        BYTE saved[256]{},keys[256]{};
        keys[modifier]=0x80;
        if(shift)keys[VK_SHIFT]=0x80;
        check(GetKeyboardState(saved) && SetKeyboardState(keys),__LINE__);
        check((send(h,PATCH_VIEW,WM_GETDLGCODE,key)&DLGC_WANTMESSAGE)!=0,__LINE__);
        send(h,PATCH_VIEW,WM_KEYDOWN,key);
        check(SetKeyboardState(saved)!=FALSE,__LINE__);
    }
    void clipboard(const std::wstring& value) const {
        check(OpenClipboard(h)!=FALSE,__LINE__);
        auto data=GetClipboardData(CF_UNICODETEXT);
        auto ptr=data?static_cast<const wchar_t*>(GlobalLock(data)):nullptr;
        bool match=ptr && value==ptr;
        if(ptr)GlobalUnlock(data);
        CloseClipboard();
        check(match,__LINE__);
    }
    void preview() const {
        auto a=find(L"Panel::refresh",L'+'),b=find(L"loadPinned",L'+');
        drag(point(a,5,true),point(b,14,true));
        key(VK_CONTROL,'C');
        clipboard(L"Panel::refresh(int id) {\r\n    repositories.clear();\r\n    loadPinned");
        check(snapshot(h,L"preview-code-selection") && !patchView.hasTextSelection(),__LINE__);
        auto status=text(h,INFO);
        auto selection=view.selectedCode();
        key(VK_CONTROL,VK_INSERT,true);
        clipboard(wide("https://github.com/octo-lab/desktop/blob/"+desktop.version.value("head","")+
                       "/src/workspace.cpp#L3-L5"));
        check(view.selectedCode()==selection && !patchView.hasTextSelection() &&
              text(h,INFO).find(L"修改后第 3–5 行")!=std::wstring::npos && snapshot(h,L"preview-line-link"),__LINE__);
        set(h,INFO,status);
        key(VK_CONTROL,'A');
        auto all=view.selectedCode();
        check(all.find(L"Workspace::")==all.npos && all.find(L"Panel::")!=all.npos &&
            all.find(L"@@")==all.npos && all.find(L"loadRecent")!=all.npos,__LINE__);
        send(h,PATCH_VIEW,WM_KEYDOWN,VK_ESCAPE);
        check(!view.hasTextSelection() && IsWindowVisible(h),__LINE__);
        int recent=find(L"loadRecent",L' ');
        drag(point(recent,8,true),point(recent,4,true));
        key(VK_CONTROL,'F');
        check(view.finding() && view.rightSide && text(h,DIFF_QUERY)==L"load" &&
              text(h,DIFF_COUNT)==L"2 / 2" && view.hits.at(1).line==recent &&
              GetFocus()==GetDlgItem(h,DIFF_QUERY) && snapshot(h,L"preview-find-selection"),__LINE__);
        send(h,DIFF_QUERY,WM_KEYDOWN,VK_ESCAPE);
        check(!view.finding() && IsWindowVisible(h),__LINE__);
    }
    void findSelection(int old,int added,int last) const {
        auto list=GetDlgItem(h,PATCH_VIEW);
        auto query=GetDlgItem(h,DIFF_QUERY);
        auto before=GetClipboardSequenceNumber();
        drag(point(last,8,true),point(last,4,true));
        auto entries=menuEntries(h,MENU_VIEW);
        check(std::any_of(entries.begin(),entries.end(),[](auto& e){
            return e.command==DIFF_FIND && e.enabled && e.title==L"查找所选代码";
        }),__LINE__);
        key(VK_CONTROL,'F');
        check(view.finding() && !view.hasTextSelection() && GetFocus()==query &&
              text(h,DIFF_QUERY)==L"load" && send(h,DIFF_QUERY,EM_GETSEL)==MAKELONG(0,4) &&
              text(h,DIFF_COUNT)==L"3 / 3" && view.rightSide && view.hits.at(2).line==last &&
              view.hits.at(2).offset==4 && send(h,PATCH_VIEW,LB_GETCURSEL)==view.rowOf[last] &&
              snapshot(h,L"find-selection"),__LINE__);
        send(h,DIFF_QUERY,WM_KEYDOWN,VK_F3);
        check(view.currentHit==0 && !view.rightSide && view.hits.front().line==old,__LINE__);
        // Re-select the same term while the finder is already open.
        drag(point(added,4,true),point(added,8,true));
        send(h,DIFF_OPTIONS,BM_CLICK);
        check(diffPanel.open() && text(diffPanel.panel,DIFF_FIND)==L"查找所选代码",__LINE__);
        send(diffPanel.panel,DIFF_FIND,BM_CLICK);
        check(view.currentHit==1 && view.rightSide && GetFocus()==query,__LINE__);
        drag(point(added,4,true),point(added,8,true));
        key(VK_CONTROL,VK_F3,true);
        check(view.currentHit==0 && GetFocus()==list && !view.rightSide,__LINE__);
        drag(point(old,4),point(old,8));
        key(VK_CONTROL,VK_F3);
        check(view.currentHit==1 && GetFocus()==list && view.rightSide,__LINE__);
        // Shared context counts once. The second colon must stay on the right.
        int header=find(L"Workspace::",L' ');
        int second=int(view.lines[header].value.find(L"::"))+1;
        drag(point(header,second,true),point(header,second+1,true));
        key(VK_CONTROL,'F');
        check(text(h,DIFF_QUERY)==L":" && text(h,DIFF_COUNT)==L"2 / 2" && view.rightSide &&
              view.hits.at(1).offset==second && snapshot(h,L"find-selection-context"),__LINE__);
        drag(point(added,0,true),point(added,4,true));
        check(!view.selectedQuery(),__LINE__);
        drag(point(added,4,true),point(last,8,true));
        check(!view.selectedQuery(),__LINE__);
        key(VK_CONTROL,'F');
        check(text(h,DIFF_QUERY)==L":" && view.currentHit==1 && GetFocus()==query &&
              before==GetClipboardSequenceNumber(),__LINE__);
        send(h,DIFF_CLEAR,BM_CLICK);
        send(h,DIFF_QUERY,WM_KEYDOWN,VK_ESCAPE);
        check(!view.finding() && GetFocus()==list && view.hits.empty(),__LINE__);
        std::cout<<"PASS diff selection search: split, anchor, repeat, reverse, clipboard and fallback"<<std::endl;
    }
    void workspace() const {
        auto patch=view.preview;
        auto keys=view.picked();
        auto version=desktop.version;
        int old=find(L"loadAll",L'-'),added=find(L"loadPinned",L'+'),last=find(L"loadRecent",L'+');
        drag(point(last,14),point(added,4));
        check(view.selectedCode()==L"loadPinned();\r\n    loadRecent",__LINE__);
        SendMessageW(h,WM_COMMAND,DIFF_SYNTAX,0);
        check(view.spans.empty() && view.selectedCode()==L"loadPinned();\r\n    loadRecent",__LINE__);
        SendMessageW(h,WM_COMMAND,DIFF_SYNTAX,0);
        check(!view.spans.empty() && view.selectedCode()==L"loadPinned();\r\n    loadRecent",__LINE__);
        key(VK_CONTROL,'C');clipboard(view.selectedCode());
        check(snapshot(h,L"code-selection"),__LINE__);
        key(VK_SHIFT,VK_END);
        check(view.selectedCode()==L"\r\n    loadRecent",__LINE__);
        send(h,PATCH_VIEW,WM_KEYDOWN,VK_ESCAPE);
        send(h,PATCH_VIEW,WM_LBUTTONDBLCLK,MK_LBUTTON,point(added,7));
        check(view.selectedCode()==L"loadPinned",__LINE__);
        send(h,PATCH_VIEW,WM_COPY);clipboard(L"loadPinned");
        auto menu=view.patchMenu({},added);
        check(menu && GetMenuState(menu,PatchView::CopyText,MF_BYCOMMAND)==MF_ENABLED &&
            GetMenuState(menu,PatchView::FindSelection,MF_BYCOMMAND)==MF_ENABLED &&
            GetMenuState(menu,PatchView::DiscardOne,MF_BYCOMMAND)==UINT(-1),__LINE__);
        DestroyMenu(menu);
        auto entries=menuEntries(h,MENU_EDIT);
        check(std::any_of(entries.begin(),entries.end(),[](auto& e){return e.command==DIFF_COPY_TEXT && e.enabled;}),__LINE__);
        menuCommand(h,DIFF_SELECT_TEXT);menuCommand(h,DIFF_COPY_TEXT);
        auto all=view.selectedCode();
        check(all.find(L"loadAll();\r\n    loadPinned();")!=all.npos && all.find(L"@@")==all.npos,__LINE__);
        clipboard(all);
        SendMessageW(h,WM_COMMAND,DIFF_SPLIT,0);
        check(!view.hasTextSelection() && view.split(),__LINE__);
        drag(point(added,4,true),point(last,14,true));
        key(VK_CONTROL,'A');key(VK_CONTROL,'C');
        clipboard(L"void Workspace::refresh() {\r\n    clearList();\r\n    loadPinned();\r\n    loadRecent();\r\n    updateView();\r\n  restoreFocus();\r\n}");
        check(snapshot(h,L"code-selection-split"),__LINE__);
        drag(point(old,4),point(last,6,true));
        check(!view.textRight && view.selectedCode()==L"loadAll();",__LINE__);
        send(h,PATCH_VIEW,WM_LBUTTONDOWN,MK_LBUTTON,point(added,4,true));
        send(h,PATCH_VIEW,WM_CANCELMODE);
        check(!view.textDrag && !view.hasTextSelection() && GetCapture()!=GetDlgItem(h,PATCH_VIEW),__LINE__);
        findSelection(old,added,last);
        SendMessageW(h,WM_COMMAND,DIFF_UNIFIED,0);
        check(keys==view.picked() && version==desktop.version && patch==view.preview && !desktop.task.valid(),__LINE__);
    }
};
