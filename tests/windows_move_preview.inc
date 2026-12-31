// Use the real native locator and clipboard. A match on an old path must
// select the new file without sending an obsolete path to the editor.
void movePreviewWindows(HWND h,const auto& settle) {
    auto require=[](bool ok,int line) {
        if(!ok){std::cerr<<"Move preview failed at "<<line<<std::endl;std::exit(430);}
    };
    desktop.open(h,"moves-desktop");
    require(settle() && rows.empty(),__LINE__);
    auto before=desktop.version;
    send(h,LOCAL_HISTORY,BM_CLICK);
    require(settle() && localLog && localView.files.size()==4 &&
            localView.summary.totals==Json{{"added",2},{"removed",2}},__LINE__);
    auto find=[&](const char* name) {
        int i=0;
        for(const auto& row:localView.files) {
            if(row.at("title")==name)return i;
            ++i;
        }
        require(false,__LINE__);return -1;
    };
    int exact=find("文档/指南.md"),edited=find("src/workspace.cpp"),copy=find("backup.txt");
    auto visible=[&](int id){return IsWindowVisible(GetDlgItem(h,id))!=FALSE;};
    auto clip=[&](int command,const wchar_t* expected) {
        auto target=fileTarget(LOG_FILES,desktop.fileIndex);
        auto menu=target.menu();
        require(GetMenuState(menu,command,MF_BYCOMMAND)==MF_ENABLED,__LINE__);
        DestroyMenu(menu);
        target.perform(h,command);
        require(OpenClipboard(h)!=FALSE,__LINE__);
        auto data=GetClipboardData(CF_UNICODETEXT);
        auto value=data?static_cast<const wchar_t*>(GlobalLock(data)):nullptr;
        bool same=value && std::wstring_view(expected)==value;
        if(value)GlobalUnlock(data);CloseClipboard();
        require(same,__LINE__);
    };
    FileJumpDriver{L"docs/guide.md",L"jump-old-name",exact,true}.run(h);
    require(settle() && desktop.fileIndex==exact && visible(MOVE_VIEW) && !visible(PATCH_VIEW) &&
       !visible(DIFF_OPTIONS) && text(h,MOVE_VIEW).find(L"文档/指南.md")!=std::wstring::npos &&
       snapshot(h,L"move-unchanged"),__LINE__);
    checkDiffHeader(h,L"文档/指南.md",listTips,true);
    require(text(h,DIFF_COPY).find(L"docs/guide.md")!=std::wstring::npos,__LINE__);
    SetFocus(GetDlgItem(h,DIFF_COPY));
    SendMessageW(h,WM_COMMAND,MENU_EDIT,0);
    require(editMenuAt(FILE_COPY_RELATIVE),__LINE__);
    send(h,MENU_PANE,WM_KEYDOWN,VK_DOWN);
    send(h,MENU_PANE,WM_KEYDOWN,VK_DOWN);
    require(editMenuAt(FILE_COPY_OLD),__LINE__);
    send(h,MENU_PANE,WM_KEYDOWN,VK_RETURN);
    require(copiedText(h,L"docs\\guide.md") && desktop.fileIndex==exact,__LINE__);
    auto tip=ListTips::describe(LOG_FILES,exact);
    require(tip.find(L"docs/guide.md")!=tip.npos && tip.find(L"文档/指南.md")!=tip.npos &&
            tip.find(L"100%")!=tip.npos && tip.find(L"内容未变")!=tip.npos,__LINE__);
    clip(FILE_COPY_OLD,L"docs\\guide.md");clip(FILE_COPY_RELATIVE,L"文档\\指南.md");
    fileActivationWindows(h,LOG_FILES,true);
    FileJumpDriver{L"src\\panel",L"jump-renamed-source",edited,false}.run(h);
    require(settle() && desktop.fileIndex==edited && !visible(MOVE_VIEW) && visible(PATCH_VIEW) &&
        visible(DIFF_OPTIONS) && localView.summary.file==Json{{"added",1},{"removed",1}} &&
        ListTips::describe(LOG_FILES,edited).find(L"内容已修改")!=std::wstring::npos &&
        !patchView.gaps.empty() && snapshot(h,L"move-edited"),__LINE__);
    require(std::any_of(patchView.lines.begin(),patchView.lines.end(),[](const auto& line){
        return line.kind==L'+' && line.newLine==30 && line.value==L"void registerWorkspace();";
    }),__LINE__);
    SetFocus(GetDlgItem(h,PATCH_VIEW));
    send(h,PATCH_VIEW,WM_KEYDOWN,VK_F7);
    require(patchView.reviewing && patchView.activeEdit==0 && !patchView.total && visible(REVIEW_INFO) &&
            text(h,REVIEW_INFO)==L"1 / 1    旧 30   →    新 30" && snapshot(h,L"review-history"),__LINE__);
    SendMessageW(h,WM_COMMAND,DIFF_FIND,0);
    set(h,DIFF_QUERY,L"registerPanel5();");
    require(visible(DIFF_CONTEXT) && patchView.hits.empty() && patchView.hiddenHits==1,__LINE__);
    send(h,DIFF_CONTEXT,BM_CLICK);
    require(patchView.beforeFull && patchView.hits.size()==1 &&
            patchView.lines.at(patchView.hits.front().line).newLine==5,__LINE__);
    set(h,DIFF_QUERY,L"");send(h,DIFF_CLOSE,BM_CLICK);
    SendMessageW(h,WM_COMMAND,DIFF_SPACE,0);
    require(settle() && !patchView.reviewing && !visible(REVIEW_INFO) && !patchView.beforeFull && !visible(DIFF_CONTEXT) && desktop.fileIndex==edited && localView.files.at(edited).at("oldPath")=="src/panel.cpp" &&
        localView.summary.totals==Json{{"added",2},{"removed",2}},__LINE__);
    SendMessageW(h,WM_COMMAND,DIFF_SPACE,0);
    require(settle(),__LINE__);
    FileJumpDriver{L"backup.txt",L"jump-copy",copy,true}.run(h);
    require(settle() && desktop.fileIndex==copy && visible(MOVE_VIEW) &&
        localView.files.at(copy).at("kind")=="复制" && snapshot(h,L"move-copy"),__LINE__);
    clip(FILE_COPY_OLD,L"source.txt");
    // The source was edited, so its current name outranks the copy's old path.
    int source=find("source.txt");
    FileJumpDriver{L"source.txt",L"jump-both-names",source,true}.run(h);
    require(settle() && desktop.fileIndex==source && !visible(MOVE_VIEW) && visible(PATCH_VIEW),__LINE__);
    auto menu=fileTarget(LOG_FILES,source).menu();
    require(GetMenuState(menu,FILE_COPY_OLD,MF_BYCOMMAND)==UINT(-1),__LINE__);
    DestroyMenu(menu);
    send(h,LOCAL_CHANGES,BM_CLICK);
    require(settle() && !localLog && !visible(MOVE_VIEW) && desktop.version==before && rows.empty(),__LINE__);
    std::cout<<"PASS file moves: original and new names, clipboard, editor, copy, net changes and whitespace"<<std::endl;
}
