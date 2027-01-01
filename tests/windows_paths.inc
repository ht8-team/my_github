// Exercise GDI text measurement at the active DPI. The view can elide a
// directory or the middle of a filename without changing the underlying path.
template<class Settle>
void pathWindows(HWND h,Settle settle) {
    auto check=[](bool ok,int line) {
        if(!ok){std::cerr<<"Path layout failed at line "<<line<<std::endl;std::exit(243);}
    };
    auto dc=GetDC(h);
    std::wstring name=L"windows/navigation/changes/controls/状态😀/选中行.cpp";
    auto shortName=fitPath(dc,name,compactFont,labelWidth(dc,L"windows…\\选中行.cpp",compactFont));
    check(shortName.text.starts_with(L"win") && shortName.text.ends_with(L"…\\选中行.cpp") &&
          shortName.text.substr(shortName.directory)==L"选中行.cpp" && shortName.displayIndex(1)==1 &&
          shortName.displayIndex(15)==-1 && shortName.displayIndex(int(name.size())-1)==int(shortName.text.size())-1,__LINE__);
    auto full=fitPath(dc,L"src/file.cpp",compactFont,px(h,190));
    check(full.text==L"src\\file.cpp" && full.directory==4,__LINE__);
    std::wstring longFile=L"多语言😀界面😀选中多个文件后的快捷键说明与操作示例.md";
    auto narrow=fitPath(dc,longFile,compactFont,px(h,110));
    check(narrow.text.find(L'…')!=narrow.text.npos && narrow.text.ends_with(L".md") && narrow.directory==0,__LINE__);
    for(int i=0;i<=260;++i) {
        auto path=fitPath(dc,longFile,compactFont,i);
        check(labelWidth(dc,path.text,compactFont)<=i && wide(toUtf8(path.text))==path.text,__LINE__);
    }
    // Measure and render with real Windows fonts. The last hit must remain
    // visible even when the preceding emoji comes from a fallback font.
    auto old=SelectObject(dc,compactBold);
    std::wstring title=L"更新工具栏和仓库切换面板中的分支选择方式，同时保留展开区域中已有的输入与光标位置 🔎 精确命中";
    int end=int(title.size()),start=end-4;
    auto minimum=MatchLabel::width(dc,L"…精确命中");
    for(int width=minimum;width<=minimum+px(h,260);width+=3) {
        auto layout=MatchLabel::fit(dc,title,width,{{start,end}});
        check(layout.text.ends_with(L"精确命中") && layout.last==end && layout.first<=start &&
              layout.text.substr(layout.position(start))==L"精确命中" &&
              wide(toUtf8(layout.text))==layout.text && MatchLabel::width(dc,layout.text)<=width,__LINE__);
    }
    auto middle=std::wstring(60,L'前')+L"😀入口/工作树😀"+std::wstring(60,L'后');
    int room=MatchLabel::width(dc,L"…😀入口/工作树😀…")+px(h,5);
    auto group=MatchLabel::fit(dc,middle,room,{{62,64},{65,68}});
    check(group.text.starts_with(L"…") && group.text.ends_with(L"…") &&
          group.text.substr(group.position(62),6)==L"入口/工作树" && wide(toUtf8(group.text))==group.text,__LINE__);
    auto partial=MatchLabel::fit(dc,title,minimum,{{0,end}});
    check(!partial.text.empty() && partial.text.ends_with(L"…") && partial.first==0 &&
        MatchLabel::width(dc,partial.text)<=minimum,__LINE__);
    auto separated=MatchLabel::fit(dc,title,minimum,{{0,2},{start,end}});
    check(separated.text.starts_with(L"更新") && separated.text.ends_with(L"…"),__LINE__);
    int width=px(h,278),height=px(h,24);
    auto layout=MatchLabel::fit(dc,title,width,{{start,end}});
    auto bitmap=CreateCompatibleBitmap(dc,width,height*3);
    auto scratch=CreateCompatibleDC(dc);
    auto before=SelectObject(scratch,bitmap);
    RECT cell{0,0,width,height};
    fill(scratch,cell,surface);
    drawHits(scratch,cell,title,compactBold,ink,false,{{start,end}});
    int marked=MatchLabel::width(dc,layout.text)-2;
    check(marked>0 && marked<width &&
          GetPixel(scratch,marked,0)==(dark?RGB(109,83,25):RGB(255,231,153)),__LINE__);
    // Compare the actual banner and toolbar suffix pixels with a single
    // unelided DrawText run. A correct string can still be elided at paint time.
    auto face=uiFonts(h).compactBold;
    auto originalFont=SelectObject(scratch,face);
    const std::wstring ref=L"release/桌面😀/preview/navigation/keyboard/toolbar/accessibility/review-2027";
    int suffix=MatchLabel::width(scratch,L"…/review-2027");
    for(int available=0;available<=width;++available) {
        auto fitted=fitBranchLabel(scratch,ref,available);
        check(MatchLabel::width(scratch,fitted)<=available && wide(toUtf8(fitted))==fitted,__LINE__);
        if(available>=suffix)check(fitted.ends_with(L"…/review-2027") &&
            std::count(fitted.begin(),fitted.end(),L'…')==1,__LINE__);
    }
    auto shownRef=fitBranchLabel(scratch,ref,width);
    int extent=MatchLabel::width(scratch,shownRef);
    check(extent>suffix && extent<=width && fitBranchLabel(scratch,ref,MatchLabel::width(scratch,ref))==ref,__LINE__);
    fill(scratch,{0,0,width,3*height},surface);
    RECT sample{0,0,extent,height};
    SetTextColor(scratch,ink);SetBkMode(scratch,TRANSPARENT);
    DrawTextW(scratch,shownRef.data(),int(shownRef.size()),&sample,DT_SINGLELINE|DT_NOPREFIX|DT_VCENTER);
    HistoryNotice::Caption caption{L"",ref};
    caption.draw(h,scratch,{0,height,extent,2*height});
    branchLabel(scratch,{0,2*height,extent,3*height},ref,face,ink);
    bool visible=false;
    int digits=MatchLabel::width(scratch,L"2027");
    for(int x=extent-digits;x<extent;++x)for(int y=0;y<height;++y) {
        auto expected=GetPixel(scratch,x,y);
        visible|=expected!=surface;
        check(expected!=CLR_INVALID && expected==GetPixel(scratch,x,y+height) &&
              expected==GetPixel(scratch,x,y+2*height),__LINE__);
    }
    check(visible && caption.text()==ref,__LINE__);
    SelectObject(scratch,originalFont);
    std::cout<<"PASS branch suffix pixels in result banner and toolbar at exact width"<<std::endl;
    SelectObject(scratch,before);DeleteObject(bitmap);DeleteDC(scratch);
    SelectObject(dc,old);
    ReleaseDC(h,dc);
    desktop.open(h,"path-layout");
    check(settle() && rows.size()==5 && localView.selection==1,__LINE__);
    SetFocus(GetDlgItem(h,ITEMS));
    std::wstring shown;
    auto headingFits=[&] {
        auto field=GetDlgItem(h,DIFF_COPY);
        RECT box{};GetClientRect(field,&box);
        auto dc=GetDC(field);
        auto bounds=diffHeader.measure(h,dc,box);
        auto room=bounds.name.right-bounds.name.left;
        shown=fitPath(dc,diffHeader.path,uiFonts(h).compactBold,room).text;
        auto width=labelWidth(dc,shown,uiFonts(h).compactBold);
        auto count=labelWidth(dc,diffHeader.detail,uiFonts(h).compactFont);
        ReleaseDC(field,dc);
        return IsWindowVisible(field) && width<=room && bounds.copy+px(h,16)<bounds.note.left &&
            count<=bounds.note.right-bounds.note.left && text(h,DIFF_COPY).find(L"1 行将提交")!=std::wstring::npos;
    };
    check(headingFits() && shown.find(L".md")!=std::wstring::npos && snapshot(h,L"changes-paths"),__LINE__);
    send(h,CF_TOGGLE_BAR,BM_CLICK);
    set(h,CF_QUERY,L"cpp");
    check(settle() && changeList.indices.size()==3,__LINE__);
    auto& entry=rows.at(changeList.source(0));
    auto original=wide(entry.value("path",""));
    check(ListTips::describe(ITEMS,0).starts_with(original) && original.find(L"…")==original.npos,__LINE__);
    auto sidebar=panes.side;
    panes.resize(h,Pane::sidebar,450);
    check(headingFits() && shown.find(L"ChangeList.cpp")!=std::wstring::npos &&
        shown.find(L'…')!=std::wstring::npos && snapshot(h,L"changes-paths-wide"),__LINE__);
    checkDiffHeader(h,original,listTips,true);
    auto current=fileTarget(ITEMS,0);
    auto stale=current;stale.relative=L"stale.cpp";
    check(headerCommand(h,diffHeader,stale,false,-1)==0 &&
          headerCommand(h,diffHeader,current,false,-1)==FILE_COPY_RELATIVE,__LINE__);
    panes.resize(h,Pane::sidebar,220);
    check(headingFits() && shown.starts_with(L"windows\\navigation\\") &&
        snapshot(h,L"changes-paths-compact"),__LINE__);
    set(h,CF_QUERY,L"controls");
    check(settle() && changeList.indices.size()==3 &&
          ListTips::describe(ITEMS,0).find(L"controls/")!=std::wstring::npos &&
          snapshot(h,L"changes-paths-match"),__LINE__);
    set(h,CF_QUERY,L"cpp");
    check(settle() && changeList.indices.size()==3,__LINE__);
    panes.resize(h,Pane::sidebar,sidebar);
    // Visit both versions of the partially staged path in a filtered list.
    SetActiveWindow(h);SetFocus(GetDlgItem(h,ITEMS));
    int versions=0;
    for(int index=0;index<3;++index) {
        auto source=changeList.source(index);
        if(!rows.at(source).value("partial",false))continue;
        send(h,ITEMS,LB_SETCURSEL,index);
        SendMessageW(h,WM_COMMAND,MAKEWPARAM(ITEMS,LBN_SELCHANGE),0);
        check(settle() && desktop.cursor==source,__LINE__);
        auto position=desktop.changePosition(h);
        auto side=rows.at(source).value("staged",false);
        auto projected=Json{{"version",desktop.version},{"rows",rows}};
        check(position && position->find(desktop.path,projected)==source,__LINE__);
        projected["rows"].erase(size_t(source));
        check(position->find(desktop.path,projected)==-1,__LINE__);
        projected["rows"]=rows;
        projected["version"]["branch"]="other-branch";
        check(position->find(desktop.path,projected)==-1,__LINE__);
        check(sectionKey(h,'2') && settle() && localLog && sectionKey(h,'1') && settle() &&
              !localLog && desktop.cursor==source && send(h,ITEMS,LB_GETCURSEL)==index &&
              rows.at(source).value("staged",false)==side && changeList.query==L"cpp",__LINE__);
        ++versions;
    }
    check(versions==2,__LINE__);
    std::cout<<"PASS section navigation restores both filtered versions of a partially staged file"<<std::endl;
    selectVisibleChanges(h);
    check(changeList.marked.size()==3 && FileBatch::current().targets.size()==2 &&
          !IsWindowVisible(GetDlgItem(h,DIFF_COPY)),__LINE__);
    auto batch=FileBatch::current();
    auto choices=localView.choices;
    auto markedRows=changeList.marked;
    auto paths=[&](bool absolute) {
        std::wstring result;
        for(const auto& item:batch.targets) {
            if(!result.empty())result+=L"\r\n";
            result+=(absolute?item.root/item.relative:item.relative).native();
        }
        return result;
    };
    check(pathShortcut(h,ITEMS,false) && copiedText(h,paths(false)),__LINE__);
    SendMessageW(h,WM_COMMAND,MENU_EDIT,0);
    check(editMenuAt(FILE_COPY_RELATIVE),__LINE__);
    send(h,MENU_PANE,WM_KEYDOWN,VK_DOWN);
    check(editMenuAt(FILE_COPY_FULL) && snapshot(h,L"menu-edit-files"),__LINE__);
    send(h,MENU_PANE,WM_KEYDOWN,VK_RETURN);
    check(GetFocus()==GetDlgItem(h,ITEMS) && copiedText(h,paths(true)),__LINE__);
    SendMessageW(h,WM_COMMAND,MENU_EDIT,0);
    check(editMenuAt(FILE_COPY_RELATIVE),__LINE__);
    send(h,MENU_PANE,WM_KEYDOWN,VK_RETURN);
    check(copiedText(h,paths(false)) && pathShortcut(h,ITEMS) && copiedText(h,paths(true)) &&
          localView.choices==choices && changeList.marked==markedRows,__LINE__);
    auto seq=GetClipboardSequenceNumber();
    auto snapshotSelection=EditSelection::read(h,GetFocus());
    ++snapshotSelection.revision;
    menuCommand(h,FILE_COPY_RELATIVE,&snapshotSelection);
    --snapshotSelection.revision;
    snapshotSelection.marked.erase(1);
    menuCommand(h,LOCAL_TOGGLE,&snapshotSelection);
    check(seq==GetClipboardSequenceNumber() && localView.choices==choices,__LINE__);
    std::cout<<"PASS Edit menu file paths, duplicate rows, shortcuts and stale selections"<<std::endl;
    SendMessageW(h,WM_COMMAND,DIFF_COPY,0);
    check(seq==GetClipboardSequenceNumber(),__LINE__);
    auto context=[&](int row) {
        RECT bounds{};
        check(send(h,ITEMS,LB_GETITEMRECT,row,(LPARAM)&bounds)!=LB_ERR,__LINE__);
        POINT point{px(h,40),(bounds.top+bounds.bottom)/2},where{};
        ClientToScreen(GetDlgItem(h,ITEMS),&point);
        return contextRow(h,ITEMS,MAKELPARAM(point.x,point.y),where);
    };
    check(context(1)==1 && changeList.marked.size()==3,__LINE__);
    desktop.markFiles(h,0,{0,2},0);
    check(context(1)==1 && !changeList.multiple() && settle() && IsWindowVisible(GetDlgItem(h,PATCH_VIEW)),__LINE__);
    selectVisibleChanges(h);
    send(h,LOCAL_HISTORY,BM_CLICK);
    check(settle() && localLog && !changeList.multiple() && rows.size()==1,__LINE__);
}
