// Commands are scoped to one popup. The worker regenerates the rules from the
// current changes before writing, so a stale menu cannot apply a different rule.
using IgnoreOption=mygh::gitdetail::IgnoreOption;
struct IgnoreReview {
    const IgnoreOption& option;
    std::string root;
    static void fitRules(HWND h) {
        auto field=GetDlgItem(h,IGNORE_RULES);
        auto box=dialogFieldRect(h,field,0);
        auto dc=GetDC(field);
        auto old=SelectObject(dc,mono);
        TEXTMETRICW metrics{};GetTextMetricsW(dc,&metrics);
        SelectObject(dc,old);ReleaseDC(field,dc);
        int lines=int(send(h,IGNORE_RULES,EM_GETLINECOUNT));
        int height=std::clamp(lines,1,8)*metrics.tmHeight+px(h,4);
        int shift=height-(box.bottom-box.top);
        SetWindowPos(field,nullptr,0,0,box.right-box.left,height,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
        updateBodyScroll(h,IGNORE_RULES);
        for(int id:{INFO,REPO_DIVIDER,IDCANCEL,IDOK}) {
            auto item=GetDlgItem(h,id);
            auto r=dialogFieldRect(h,item,0);
            SetWindowPos(item,nullptr,r.left,r.top+shift,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
        }
        RECT r{};GetWindowRect(h,&r);
        SetWindowPos(h,nullptr,r.left,r.top-shift/2,r.right-r.left,r.bottom-r.top+shift,SWP_NOZORDER|SWP_NOACTIVATE);
    }
    static INT_PTR CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l) {
        if(msg==WM_INITDIALOG) {
            auto& review=*reinterpret_cast<const IgnoreReview*>(l);
            const auto& plan=review.option;
            styleDialog(h);
            send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
            send(h,IGNORE_RULES,WM_SETFONT,(WPARAM)mono,TRUE);
            send(h,IGNORE_SCOPE,WM_SETFONT,(WPARAM)compactFont,TRUE);
            send(h,INFO,WM_SETFONT,(WPARAM)smallFont,TRUE);
            set(h,HEADING,plan.kind==IgnoreOption::folder?L"忽略文件夹及其内容":
                plan.kind==IgnoreOption::extension?L"忽略所有 "+wide(plan.label)+L" 文件":
                L"忽略 "+std::to_wstring(plan.rules.size())+L" 个文件");
            set(h,IGNORE_SCOPE,repositoryTitle(review.root)+L"   /   .gitignore");
            std::wstring lines;
            for(const auto& rule:plan.rules) {
                if(!lines.empty())lines+=L"\r\n";
                lines+=wide(rule);
            }
            set(h,IGNORE_RULES,lines);
            fitRules(h);
            bool intact=GetWindowTextLengthW(GetDlgItem(h,IGNORE_RULES))==int(lines.size());
            set(h,INFO,!intact?L"无法完整显示规则，请减少所选文件后再试。":
                plan.kind==IgnoreOption::extension?L"规则适用于仓库中所有目录。已跟踪的文件仍会显示变更。":
                L"文件会保留在磁盘上。已跟踪的文件仍会显示变更。");
            enabled(h,IDOK,intact);
            SetFocus(GetDlgItem(h,intact?IDOK:IDCANCEL));return FALSE;
        }
        if(msg==WM_DRAWITEM)return repositoryDivider(w,l);
        if(msg==WM_COMMAND && (LOWORD(w)==IDCANCEL || LOWORD(w)==IDOK)) {
            if(IsWindowEnabled(GetDlgItem(h,LOWORD(w))))EndDialog(h,LOWORD(w));
            return TRUE;
        }
        return FALSE;
    }
};
struct IgnoreMenu {
    std::vector<std::string> paths;
    std::vector<IgnoreOption> options;
    std::string root=desktop.path;
    Json version=desktop.version;
    void add(HMENU menu) {
        if(paths.empty())return;
        options=mygh::gitdetail::ignoreOptions(paths);
        if(options.empty())return;
        auto count=options.front().rules.size();
        auto title=paths.size()==1?std::wstring(L"忽略文件（添加到 .gitignore）…"):
            L"忽略 "+std::to_wstring(count)+L" 个选中文件（添加到 .gitignore）…";
        AppendMenuW(menu,MF_STRING|(count?MF_ENABLED:MF_GRAYED),FILE_IGNORE_FIRST,title.c_str());
        HMENU folders=nullptr;
        for(size_t i=1;i<options.size();++i) {
            auto& option=options[i];
            if(option.kind==IgnoreOption::folder) {
                if(!folders) {
                    folders=CreatePopupMenu();
                    AppendMenuW(menu,MF_POPUP,(UINT_PTR)folders,L"忽略文件夹");
                }
                AppendMenuW(folders,MF_STRING,FILE_IGNORE_FIRST+i,menuText(wide(option.label)).c_str());
            } else {
                auto label=L"忽略所有 "+wide(option.label)+L" 文件…";
                AppendMenuW(menu,MF_STRING,FILE_IGNORE_FIRST+i,menuText(label).c_str());
            }
        }
        AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
    }
    bool perform(HWND h,int command) const {
        auto choice=size_t(command-FILE_IGNORE_FIRST);
        if(choice>=options.size())return false;
        auto& option=options[choice];
        if(option.rules.empty() || !fileList(ITEMS) || desktop.busy())return true;
        IgnoreReview review{option,root};
        if(DialogBoxParamW(app,MAKEINTRESOURCEW(IGNORE_DIALOG),h,IgnoreReview::proc,(LPARAM)&review)!=IDOK)return true;
        if(!fileList(ITEMS) || desktop.task.valid() || root!=desktop.path || version!=desktop.version) {
            set(h,STATUS,L"工作区正在变化，请稍后重新选择");return true;
        }
        desktop.start(h,{{"op","appendIgnore"},{"paths",paths},{"choice",choice},{"rules",option.rules},
            {"version",version},{"confirmed",true}});
        return true;
    }
};
