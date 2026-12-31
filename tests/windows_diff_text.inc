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
        drag(point(a,5,true),point(a,5,true));
        key(VK_CONTROL,VK_RIGHT,true);
        check(view.selectedCode()==L"Panel" && view.textRight && !patchView.hasTextSelection(),__LINE__);
        key(VK_CONTROL,VK_LEFT,true);
        check(!view.hasTextSelection() && view.textRight,__LINE__);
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
    void codeSelection() const {
        auto list=GetDlgItem(h,PATCH_VIEW);
        auto keys=view.picked();
        auto patch=view.preview;
        auto version=desktop.version;
        auto changed=find(L"updated",L'+'),name=find(L"editor_theme",L'+'),longRow=find(L"section_060",L'+');
        auto& value=view.lines[changed].value;
        check(value==L"updated cafe\u0301👩🏽‍💻!",__LINE__);
        const auto& icons=view.projections.at(view.lines[changed].projection).icons;
        check(icons.size()==1 && icons[0].start==13 && icons[0].end==int(value.size())-1 &&
              view.visibleText(view.lines[changed])==L"updated cafe\u0301  !" &&
              PatchView::emojiCells(L"© 中文 ✓ ✈︎").empty() &&
              PatchView::emojiCells(L"🚀✈️😀").size()==3,__LINE__);
        auto iconStart=point(changed,icons.front().start),iconEnd=point(changed,icons.front().end);
        int width=LOWORD(iconEnd)-LOWORD(iconStart);
        check(width>0,__LINE__);
        send(h,PATCH_VIEW,WM_LBUTTONDBLCLK,MK_LBUTTON,MAKELPARAM(LOWORD(iconStart)+width*3/4,HIWORD(iconStart)));
        check(view.selectedCode()==L"👩🏽‍💻" && snapshot(h,L"code-emoji-selected"),__LINE__);
        key(VK_CONTROL,'C');clipboard(L"👩🏽‍💻");
        key(VK_SHIFT,VK_RIGHT);
        check(view.selectedCode()==L"👩🏽‍💻!",__LINE__);
        drag(iconEnd,iconStart);
        key(VK_CONTROL,'F');
        check(text(h,DIFF_QUERY)==L"👩🏽‍💻" && view.hits.size()==1 && view.hits[0].offset==13,__LINE__);
        set(h,DIFF_QUERY,L"💻");
        check(view.hits.size()==1 && view.hits[0].offset>13 && snapshot(h,L"code-emoji-find"),__LINE__);
        send(h,DIFF_CLEAR,BM_CLICK);
        send(h,DIFF_QUERY,WM_KEYDOWN,VK_ESCAPE);
        check(!view.finding() && view.hits.empty(),__LINE__);
        std::cout<<"PASS emoji display cells, mouse bounds, full and partial search, keyboard and original clipboard"<<std::endl;
        auto place=[&](int index,int column,bool right=false) {
            auto at=point(index,column,right);
            drag(at,at);
            check(!view.hasTextSelection() && view.textEnd.column==column,__LINE__);
        };
        place(changed,8);
        key(VK_CONTROL,VK_RIGHT,true);
        check(view.selectedCode()==L"cafe\u0301",__LINE__);
        key(VK_SHIFT,VK_LEFT);
        check(view.selectedCode()==L"caf",__LINE__);
        key(VK_SHIFT,VK_RIGHT);
        key(VK_SHIFT,VK_RIGHT);
        check(view.selectedCode()==L"cafe\u0301👩🏽‍💻",__LINE__);
        key(VK_CONTROL,'C');clipboard(L"cafe\u0301👩🏽‍💻");
        key(VK_SHIFT,VK_LEFT);
        key(VK_CONTROL,VK_LEFT,true);
        check(!view.hasTextSelection() && view.textEnd.column==8,__LINE__);
        key(VK_SHIFT,VK_DOWN);
        check(view.textEnd.column==1,__LINE__);
        key(VK_SHIFT,VK_DOWN);
        check(view.textEnd.row==view.rowOf[name] && view.textEnd.column==8,__LINE__);
        key(VK_SHIFT,VK_UP);key(VK_SHIFT,VK_UP);
        check(!view.hasTextSelection() && view.textEnd.column==8,__LINE__);
        place(name,0);
        key(VK_CONTROL,VK_RIGHT,true);
        check(view.selectedCode()==L"editor_theme" && snapshot(h,L"code-word-selection"),__LINE__);
        key(VK_CONTROL,VK_END,true);
        check(view.selectedCode().starts_with(L"editor_theme\r\nsection_001 ") &&
              view.selectedCode().ends_with(L"最后一行"),__LINE__);
        key(VK_CONTROL,VK_HOME,true);
        check(view.selectedCode().starts_with(L"previous\r\nupdated") && view.selectedCode().ends_with(L"x\r\n"),__LINE__);
        // A direction label and punctuation next to an identifier stand alone.
        PatchView::CodeStops map;
        for(const std::wstring cluster:{L"🇨🇳",L"👨‍👩‍👧",L"✈️",L"e\u0301",L"👍🏽"}) {
            int end=1+int(cluster.size());
            map.build(L"x"+cluster+L"!");
            check(map.boundary(2,-1)==1 && map.boundary(2,1)==end && map.boundary(end,-1)==end,__LINE__);
        }
        map.build(L"甲乙，A_2\u2066B");
        check(map.word(0,1,true)==2 && map.word(2,1,true)==3 && map.word(3,1,true)==6 &&
              map.word(6,1,true)==7 && map.word(8,-1,true)==7,__LINE__);
        for(bool split:{false,true}) {
            if(split)SendMessageW(h,WM_COMMAND,DIFF_SPLIT,0);
            check(view.split()==split,__LINE__);
            send(h,PATCH_VIEW,WM_HSCROLL,SB_LEFT);
            auto at=point(longRow,0,split);
            auto outside=MAKELPARAM(view.width(h)+12,HIWORD(at));
            send(h,PATCH_VIEW,WM_LBUTTONDOWN,MK_LBUTTON,at);
            send(h,PATCH_VIEW,WM_MOUSEMOVE,MK_LBUTTON,outside);
            int visible=view.textEnd.column;
            for(int tick=0;tick<4;++tick)send(h,PATCH_VIEW,WM_TIMER,PatchView::scrollTextTimer);
            check(GetScrollPos(list,SB_HORZ)>0 && view.textDrag && view.textEnd.column>visible &&
                  view.textRight==split && GetCapture()==list,__LINE__);
            send(h,PATCH_VIEW,WM_LBUTTONUP,0,outside);
            check(view.selectedCode()==view.lines[longRow].value.substr(0,view.textEnd.column) &&
                  view.selectedCode().starts_with(L"section_001 ") && !view.textDrag,__LINE__);
            key(VK_CONTROL,'C');clipboard(view.selectedCode());
            if(split)check(snapshot(h,L"code-scroll-selection"),__LINE__);
            // Drag back across the gutter and keep holding still at the edge.
            send(h,PATCH_VIEW,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(LOWORD(at)+50,HIWORD(at)));
            auto left=MAKELPARAM(0,HIWORD(at));
            send(h,PATCH_VIEW,WM_MOUSEMOVE,MK_LBUTTON,left);
            for(int tick=0;tick<6;++tick)send(h,PATCH_VIEW,WM_TIMER,PatchView::scrollTextTimer);
            check(GetScrollPos(list,SB_HORZ)==0 && view.textEnd.column==0 && view.textRight==split,__LINE__);
            send(h,PATCH_VIEW,WM_CANCELMODE);
            check(!view.textDrag && !view.hasTextSelection() && GetCapture()!=list,__LINE__);
        }
        place(name,0,true);
        key(VK_CONTROL,VK_HOME,true);
        check(view.selectedCode().starts_with(L"updated") && view.selectedCode().find(L"previous")==std::wstring::npos,__LINE__);
        SendMessageW(h,WM_COMMAND,DIFF_UNIFIED,0);
        check(!view.hasTextSelection() && view.picked()==keys && view.preview==patch && version==desktop.version,__LINE__);
        std::cout<<"PASS Unicode code selection, word and column shortcuts, horizontal drag and split isolation"<<std::endl;
    }
    void findSelection(int old,int added,int last) const {
        auto list=GetDlgItem(h,PATCH_VIEW);
        auto query=GetDlgItem(h,DIFF_QUERY);
        auto before=GetClipboardSequenceNumber();
        drag(point(last,8,true),point(last,4,true));
        for(int menu:{MENU_VIEW,MENU_EDIT}) {
            auto entries=menuEntries(h,menu);
            check(std::any_of(entries.begin(),entries.end(),[](auto& e){
                return e.command==DIFF_FIND && e.enabled && e.title==L"查找所选代码";
            }),__LINE__);
        }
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
