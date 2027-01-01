// Allow room for the three-character filter label, gear, arrow and insets.
constexpr int diffButtonWidth(bool filtered){return filtered?86:42;}
#include "panes.inc"
bool welcome(){return !localMode && selected<0;}
#include "fullscreen.inc"
#include "title_bar.inc"
int toolbarHeight(HWND h){return px(h,titleBar.visible()?78:50);}
enum class NoticeBar { none,fetch,history,conflict };
NoticeBar noticeBar() {
    if(fetchNotice.visible() && !fetchNotice.incoming())return NoticeBar::fetch;
    if(conflictNotice.active())return NoticeBar::conflict;
    if(historyNotice.visible())return NoticeBar::history;
    return fetchNotice.visible()?NoticeBar::fetch:NoticeBar::none;
}
int noticeHeight(HWND h) {
    auto kind=noticeBar();
    if(kind==NoticeBar::fetch)return px(h,46);
    return kind==NoticeBar::none?0:std::max(px(h,32),uiFonts(h).metrics.compact+px(h,10));
}
int contentTop(HWND h){return toolbarHeight(h)+noticeHeight(h)+px(h,localMode?29:44);}
int footerTop(HWND h){RECT r{};GetClientRect(h,&r);return r.bottom-px(h,localMode?22:30);}
struct WelcomeLayout {int split,left,top,width;};
WelcomeLayout welcomeLayout(HWND h,RECT r) {
    int split=r.right*60/100;
    int margin=std::clamp(split/11,px(h,32),px(h,84));
    return {split,margin,std::max(px(h,18),int(r.bottom-px(h,347))/2),
            std::min(px(h,500),split-2*margin)};
}
int labelWidth(HDC dc,const std::wstring& text,HFONT font);
#include "recent_commit.inc"
#include "history_meta.inc"
void refreshDiffHeader(HWND h);
struct SuggestionLayout {
    int left,right,top,first,height,gap,button;
    int titleEnd(HWND h,bool editor) const {
        return right-button-px(h,editor?73:30);
    }
};
SuggestionLayout emptyPanel(HWND h,int split,int width,int bar,int bottom) {
    auto u=[&](int n){return px(h,n);};
    int space=width-split;
    int w=std::min(u(600),space-u(space<u(590)?32:64));
    int x=split+(space-w)/2;
    int count=std::max(1,int(localView.suggestions.size()));
    int gap=u(10),header=u(88);
    int y=bar+u(bottom-bar<u(440)?16:32);
    int height=std::clamp((bottom-y-header-gap-u(12))/count,u(56),u(80));
    int button=u(166),limit=w-u(86);
    auto dc=GetDC(h);
    for(const auto& item:localView.suggestions) {
        int extra=item.compareUrl.empty()?0:u(30);
        button=std::max(button,labelWidth(dc,item.caption,uiFonts(h).compactFont)+u(24)+extra);
        int title=labelWidth(dc,item.title,uiFonts(h).compactBold)+(item.button==TOOL_EDITOR?u(43):0);
        // A long branch name may elide. Reserve room for normal headings
        // and the editor settings link, independent of the editor name.
        limit=std::min(limit,w-u(86)-std::min(title,u(202)));
    }
    ReleaseDC(h,dc);
    return {x,x+w,y,y+header,height,gap,std::min(button,std::clamp(limit,u(158),u(234)))};
}
int composerHeight(HWND h) {
    if(localView.merging())return px(h,96);
    // Keep at least one visible change with the filter, undo and stash rows.
    return std::clamp(footerTop(h)-noticeHeight(h)-px(h,325),px(h,144),px(h,192));
}
bool workspaceInput(int id) {
    return id==LOCAL_SUMMARY || id==LOCAL_BODY || id==CF_QUERY || id==DIFF_QUERY;
}
// Use the same inset for the edit window and its owner-drawn border.
int inputInset(HWND h,int id) {
    if(id==LOCAL_BODY)return px(h,4);
    auto& metrics=uiFonts(h).metrics;
    int line=id==DIFF_QUERY?metrics.body:metrics.compact;
    return std::clamp((px(h,id==COMPARE_QUERY?26:25)-line)/2,1,px(h,4));
}
RECT inputBounds(HWND h,HWND field) {
    RECT rect{};GetWindowRect(field,&rect);
    MapWindowPoints(nullptr,h,reinterpret_cast<POINT*>(&rect),2);
    InflateRect(&rect,px(h,6),inputInset(h,GetDlgCtrlID(field)));
    if(GetDlgCtrlID(field)==DIFF_QUERY){rect.left-=px(h,20);rect.right+=px(h,34);}
    if(GetDlgCtrlID(field)==CF_QUERY)rect.right+=px(h,22);
    if(GetDlgCtrlID(field)==LOCAL_BODY)rect.bottom+=px(h,28);
    if(GetDlgCtrlID(field)==LOCAL_SUMMARY && localView.showSummaryHint())rect.right+=px(h,22);
    return rect;
}
void hideDiffSearch(HWND h) {
    for(int id:{DIFF_QUERY,DIFF_CLEAR,DIFF_CONTEXT,DIFF_COUNT,DIFF_PREV,DIFF_NEXT,DIFF_CLOSE})ShowWindow(GetDlgItem(h,id),SW_HIDE);
}
// Reserve a row above the patch, so the finder never covers the current match.
bool mainHasDiffContext();
bool mainReviewOpen();
int placeReview(HWND h,int left,int top,int right,bool show) {
    int step=px(h,30),height=px(h,29);
    for(int id:{REVIEW_INFO,REVIEW_PREV,REVIEW_NEXT,REVIEW_CLOSE}) {
        HWND control=GetDlgItem(h,id);
        int x=id==REVIEW_INFO?left:right-(REVIEW_CLOSE-id+1)*step;
        if(show)MoveWindow(control,x,top,id==REVIEW_INFO?std::max(1,right-left-3*step):step,height,TRUE);
        ShowWindow(control,show?SW_SHOWNA:SW_HIDE);
    }
    return show?top+height:top;
}
int placeDiffSearch(HWND h,int left,int top,int right,bool context) {
    auto u=[&](int n){return px(h,n);};
    auto place=[&](int id,int x,int y,int w,int height) {
        auto field=GetDlgItem(h,id);
        MoveWindow(field,x,y,std::max(1,w),height,TRUE);
        ShowWindow(field,SW_SHOWNA);
    };
    int countWidth=u(context && right-left<u(490)?64:94);
    int count=right-u(91)-countWidth;
    int x=std::max(left+u(6),right-u(context?570:470)),end=count-u(context?96:2),y=top+u(4);
    int inset=inputInset(h,DIFF_QUERY);
    place(DIFF_QUERY,x+u(26),y+inset,end-x-u(66),u(25)-2*inset);
    place(DIFF_CLEAR,end-u(37),y+u(3),u(34),u(19));
    if(context)place(DIFF_CONTEXT,end+u(5),y,u(88),u(25));
    else ShowWindow(GetDlgItem(h,DIFF_CONTEXT),SW_HIDE);
    place(DIFF_COUNT,count,y,countWidth,u(25));
    place(DIFF_PREV,right-u(90),y,u(27),u(25));
    place(DIFF_NEXT,right-u(62),y,u(27),u(25));
    place(DIFF_CLOSE,right-u(33),y,u(27),u(25));
    return top+u(33);
}
RECT compareBounds(HWND h,int split) {
    auto top=contentTop(h)+px(h,6);
    return {px(h,8),top,split-px(h,localView.choosing?8:39),top+px(h,26)};
}
std::wstring previewName(const Json& row) {
    auto name=wide(row.value("title",""));
    return row.contains("oldPath")?wide(row.value("oldPath",""))+L"  →  "+name:name;
}
const Json* unchangedMove(HWND h,const Json& files) {
    auto i=size_t(send(h,LOG_FILES,LB_GETCURSEL));
    if(i>=files.size())return nullptr;
    const auto& row=files.at(i);
    return row.contains("oldPath") && !row.value("contentChanged",true)?&row:nullptr;
}
int mainDiffNoticeHeight(HWND h);
bool hasCheckoutNotice();
void layoutBranchBadge(HWND h);
void arrange(HWND h) {
    panes.treeGrip=panes.branchGrip=panes.syncGrip={};panes.treeWidth=0;
    bool trees=localMode && (preferences.alwaysTrees || localView.showTrees || localView.worktrees.size()>1);
    if(cloning.job || !trees)
        ShowWindow(GetDlgItem(h,WORKTREE_PICK),SW_HIDE);
    if(!localMode || !localView.syncMenu || cloning.job)ShowWindow(GetDlgItem(h,SYNC_MORE),SW_HIDE);
    bool showChoices=localMode && !cloning.job && !localLog && rows.empty() && !localView.stash &&
        !localView.merging() && !localView.suggestions.empty() && !localView.suggestions.front().compareUrl.empty();
    if(!showChoices)ShowWindow(GetDlgItem(h,EMPTY_PR_MORE),SW_HIDE);
    if(!localMode || cloning.job)ShowWindow(GetDlgItem(h,BRANCH_BADGE),SW_HIDE);
    if(cloning.job){ShowWindow(GetDlgItem(h,LOG_SUBJECT),SW_HIDE);cloning.layout(h);return;}
    titleBar.layout(h);
    RECT r{};GetClientRect(h,&r);
    auto u=[&](int n){return px(h,n);};
    int width=r.right,bottom=footerTop(h),bar=toolbarHeight(h),top=contentTop(h);
    auto place=[&](int id,int x,int y,int w,int height) {
        auto item=GetDlgItem(h,id);
        if(workspaceInput(id)) {
            int inset=inputInset(h,id);
            x+=u(6);y+=inset;w-=2*u(6);height-=2*inset;
        }
        MoveWindow(item,x,y,std::max(w,1),std::max(height,1),TRUE);
        ShowWindow(item,SW_SHOWNA);
    };
    auto hide=[&](int id){ShowWindow(GetDlgItem(h,id),SW_HIDE);};
    bool start=welcome(),online=!start && !localMode;
    bool tabs=online && overviewIndex()>=0;
    bool reading=online && reader.active;
    bool changes=localMode && !localLog;
    bool choosing=localView.choosingBranch(),comparing=localView.comparing() && !choosing;
    bool emptyComparison=localView.comparing() && rows.empty();
    bool disjoint=localMode && localLog && !localView.commits.contiguous();
    if(!disjoint)hide(LOG_FILL);
    bool rangeLinks=localMode && localLog && !rows.empty() && localView.commits.multiple() &&
        localView.summary.rangeInfo.is_object();
    if(!rangeLinks){hide(LOG_INCLUDED);hide(LOG_EXCLUDED);}
    int mergeHeight=!choosing && localView.mergeOffer()?u(70):0;
    if(!choosing)hide(PICKER_LIST);
    if(!comparing && !choosing)hide(COMPARE_END);
    if(!comparing){hide(COMPARE_BEHIND);hide(COMPARE_AHEAD);}
    if(!mergeHeight){hide(COMPARE_MERGE);hide(COMPARE_OPTIONS);}
    bool stash=changes && localView.stash;
    bool hasStash=changes && !localView.stashes.empty();
    bool undo=changes && localView.undo.is_object();
    if(undo)recentCommit.measure(h,panes.fit(h,Pane::sidebar,width));
    else if(!recentCommit.sha.empty()) {
        recentCommit={};
        set(h,LOG_RECENT,L"");
    }
    int composeBottom=bottom-recentCommit.height;
    int composeTop=composeBottom-composerHeight(h);
    int listEnd=composeTop-(hasStash?u(36):0);
    if(!undo)hide(LOG_RECENT);
    if(!undo || !localView.amendSha.empty())hide(LOG_UNDO);
    if(!undo || !localView.undo.contains("message"))hide(LOG_AMEND);
    if(!localView.canContinue())hide(MERGE_OVERVIEW);
    if(!localMode || !localLog || rows.empty() || localView.tagTitle.empty())hide(LOG_TAGS);
    fileDivider={};
    if(!localMode || !localLog || rows.empty()) {
        hide(LOG_ACTIONS);hide(LOG_EXPAND);hide(LOG_SUBJECT);hide(LOG_MESSAGE);hide(LOG_PEOPLE);
    }
    if(!localMode || !localLog || !localView.more || choosing)hide(LOG_MORE);
    for(int id:{STASH_VIEW,STASH_RESTORE,STASH_DROP,STASH_PREV,STASH_NEXT,STASH_CHOOSE,STASH_HINT})hide(id);

    for(int id:{BRAND,EDIT_ACCOUNT,EXPORT_ZIP,AUTHORIZE})hide(id);
    hide(RECENT_LOCAL);
    if(start) {
        auto area=welcomeLayout(h,r);
        int x=area.left,y=area.top,w=area.width;
        int button=(w-u(12))/2;
        place(QUICK_LOGIN,x,y+u(128),button,u(36));
        place(NEW_ACCOUNT,x+button+u(12),y+u(128),button,u(36));
        int action=(w-u(20))/3;
        place(CREATE_REPO,x,y+u(227),action,u(34));
        place(LOCAL_OPEN,x+action+u(10),y+u(227),action,u(34));
        place(GIT_CLONE,x+2*action+u(20),y+u(227),w-2*action-u(20),u(34));
        if(!repoLibrary.paths.empty())place(RECENT_LOCAL,x,y+u(268),w,u(30));
        set(h,ACCOUNT_CENTER,accounts.empty()?L"账号管理":L"切换已保存的账号");
        int footer=r.bottom-u(43);
        place(ACCOUNT_CENTER,x,footer,u(123),u(28));
        place(ROUTE_CENTER,x+u(134),footer,u(78),u(28));
        place(IMPORT_ZIP,x+u(229),footer,u(102),u(28));
        place(APP_OPTIONS,x+w-u(42),footer,u(42),u(28));
    } else for(int id:{GIT_CLONE,LOCAL_OPEN,CREATE_REPO,QUICK_LOGIN,NEW_ACCOUNT,IMPORT_ZIP,ACCOUNT_CENTER,ROUTE_CENTER,APP_OPTIONS})hide(id);
    splitStart=0;splitWidth=std::max(width,1);
    int split=std::clamp(width*splitPercent/100,u(260),std::max(u(260),width-u(360)));
    if(localMode) {
        split=panes.fit(h,Pane::sidebar,width);
        if(hasStash)place(STASH_VIEW,0,listEnd,split,u(36));
        if(undo)recentCommit.layout(h,split,bottom,place);
        int x=u(33),caption=titleBar.visible()?u(28):0;
        for(int id=MENU_FILE;id<=MENU_HELP;++id) {
            if(caption)place(id,x,0,u(50),caption);
            else hide(id);
            x+=u(50);
        }
        if(caption)place(ACCOUNTS,width-titleBar.controlsWidth(h)-u(185),0,u(185),caption);
        else hide(ACCOUNTS);
        int tree=0;
        if(trees) {
            tree=panes.fit(h,Pane::tree,width-split);
            panes.treeGrip={split+tree-u(3),caption,split+tree+u(3),bar};
            place(WORKTREE_PICK,split,caption,tree,bar-caption);
        }
        panes.treeWidth=tree;
        int room=width-split-tree;
        int center=panes.branchWidth=room<2*u(230)?room/2:panes.fit(h,Pane::branch,room);
        int sync=panes.syncWidth=std::min(panes.fit(h,Pane::sync,room-center),room-center);
        int end=split+tree+center;
        panes.branchGrip={end-u(3),caption,end+u(3),bar};
        panes.syncGrip={end+sync-u(3),caption,end+sync+u(3),bar};
        place(REPOSITORY,0,caption,split,bar-caption);
        place(BRANCH_PICK,split+tree,caption,center,bar-caption);
        layoutBranchBadge(h);
        int arrow=localView.syncMenu?u(39):0;
        place(RELOAD,end,caption,sync-arrow,bar-caption);
        if(arrow)place(SYNC_MORE,end+sync-arrow,caption,arrow,bar-caption);
    } else {
        for(int id=MENU_FILE;id<=MENU_HELP;++id)hide(id);
        if(online) {
            int first=std::clamp(split,u(244),std::max(u(244),width-u(505))),last=width-u(186);
            int y=bar-u(50);
            place(REPOSITORY,0,y,first,bar-y);
            place(BRANCH_PICK,first,y,last-first-u(142),bar-y);
            place(RELOAD,last-u(142),y,u(142),bar-y);
            place(ACCOUNTS,last,y,width-last,bar-y);
        } else for(int id:{REPOSITORY,BRANCH_PICK,RELOAD,ACCOUNTS})hide(id);
    }
    auto banner=noticeBar();
    if(banner==NoticeBar::conflict) {
        int notice=noticeHeight(h);
        auto [message,action]=conflictNotice.widths(h,width);
        place(CONFLICT_NOTICE,0,bar,message,notice-1);
        place(CONFLICT_REVIEW,message,bar+u(2),action,notice-u(4));
        bar+=notice;
    } else {
        hide(CONFLICT_NOTICE);hide(CONFLICT_REVIEW);
    }
    if(banner==NoticeBar::history) {
        int notice=noticeHeight(h),y=bar+(notice-u(26))/2,left=width-u(38);
        place(HISTORY_DISMISS,left,y,u(28),u(26));
        if(historyNotice.action) {
            int width=historyNotice.action==UNDO_REBASE?u(96):u(74);
            left-=width+u(8);place(HISTORY_UNDO,left,y,width,u(26));
        }
        else hide(HISTORY_UNDO);
        place(HISTORY_NOTICE,0,bar,left-u(8),notice-1);
        bar+=notice;
    } else for(int id:{HISTORY_NOTICE,HISTORY_UNDO,HISTORY_DISMISS})hide(id);
    if(banner==NoticeBar::fetch) {
        int notice=noticeHeight(h),y=bar+(notice-u(27))/2;
        int left=width-u(136);
        place(FETCH_DISMISS,width-u(37),y,u(29),u(27));
        place(FETCH_ACTION,left,y,u(92),u(27));
        if(fetchNotice.help){left-=u(122);place(FETCH_HELP,left,y,u(114),u(27));}
        else hide(FETCH_HELP);
        place(FETCH_NOTICE,0,bar,left-u(6),notice-1);
        bar+=notice;
    } else for(int id:{FETCH_NOTICE,FETCH_HELP,FETCH_ACTION,FETCH_DISMISS})hide(id);
    int rowHeight=u(!localMode?56:localLog?50:29);
    if(send(h,ITEMS,LB_GETITEMHEIGHT)!=rowHeight)send(h,ITEMS,LB_SETITEMHEIGHT,0,rowHeight);
    if(online) {
        int x=u(10);
        for(int id:{WORKBENCH,NAV,NAV+1,NAV+2,NAV+3,NAV+4}) {
            int w=u(id==WORKBENCH?57:id==NAV+3?113:id==NAV+2?65:85);
            place(id,x,bar,w,u(44));x+=w;
        }
        place(QUERY,x+u(12),bar+u(9),width-x-u(90),u(26));
        place(SEARCH,width-u(72),bar+u(7),u(60),u(30));
        place(BACK_BUTTON,u(10),top+u(7),u(62),u(30));
        place(HEADING,u(84),top+u(4),width-u(186),u(36));
        if(!reading)place(OPEN_ROW,width-u(86),top+u(7),u(74),u(30));else hide(OPEN_ROW);
        top+=u(44);
    } else for(int id:{WORKBENCH,NAV,NAV+1,NAV+2,NAV+3,NAV+4,QUERY,SEARCH,BACK_BUTTON,HEADING,OPEN_ROW})hide(id);
    for(int i=0;i<7;++i) {
        if(tabs)place(REPO_TAB+i,width*i/7,top,width*(i+1)/7-width*i/7,u(38));
        else hide(REPO_TAB+i);
    }
    if(tabs)top+=u(38);
    int x=width-u(10);
    for(int id:{EDIT_BLOB,SOURCE_MODE,COPY_TEXT,GO_LINE,FIND_NEXT}) {
        if(reading && (id!=EDIT_BLOB || reader.edit.is_object()) && (id!=SOURCE_MODE || !reader.parts.empty()) && (id!=GO_LINE || reader.source)) {
            int w=u(id==FIND_NEXT?104:84);
            x-=w;place(id,x,top+u(4),w-u(4),u(30));
        } else hide(id);
    }
    if(reading) {
        place(FIND_TERM,u(14),top+u(5),x-u(20),u(28));top+=u(40);
    } else hide(FIND_TERM);
    for(int id:{LOCAL_INFO,TOOL_EDITOR,TOOL_SETTINGS,EMPTY_ACTION,EMPTY_WEB}) {
        bool present=changes && !stash && rows.empty() && !localView.merging() &&
            std::any_of(localView.suggestions.begin(),localView.suggestions.end(),[&](const auto& item) {
                return item.button==id || (item.button==TOOL_EDITOR && id==TOOL_SETTINGS);
            });
        if(!present)hide(id);
    }
    int sideTop=top+1,patchLeft=split+u(2),patchTop=top+1;
    hide(LOCAL_HUNK);hide(DIFF_REVEAL);
    bool noMatch=changes && !stash && changeList.emptyResult();
    bool multiple=changes && !stash && changeList.multiple();
    bool expandedCommit=localView.readingCommit();
    bool diff=localMode && !expandedCommit && !disjoint && (stash || (!rows.empty() && !noMatch && !multiple));
    if(!noMatch)hide(CF_RESET);
    if(!noMatch || !changeList.relaxId)hide(CF_RELAX);
    if(!changes || stash)hide(CF_TOGGLE_BAR);
    if(!changes || stash || !changeList.open)for(int id:{CF_QUERY,CF_PATH_CLEAR,CF_OPTIONS})hide(id);
    int warning=changes && !stash && changeList.hidden?u(28):0;
    if(warning)place(CF_REVIEW,0,listEnd-warning,split,warning);
    else hide(CF_REVIEW);
    bool picture=diff && imageReview.pair.ready();
    bool module=diff && imageReview.module.ready();
    bool binary=diff && imageReview.binary.ready();
    if(!binary)imageReview.binary.layout(h);
    auto move=diff && (localLog || stash) && !imageReview.ready()?unchangedMove(h,localView.files):nullptr;
    if(!move)hide(MOVE_VIEW);
    bool visual=binary || picture || module || move;
    if(!module)imageReview.module.layout(h);
    if(!picture)hide(PIC_VIEW);
    if(!picture || !imageReview.pair.paired())for(int id=PIC_TWO;id<=PIC_DIFF;++id)hide(id);
    if(!picture || !imageReview.sliding())hide(PIC_RANGE);
    if(!diff)hide(DIFF_COPY);
    if(!diff || visual){hide(DIFF_OPTIONS);placeReview(h,0,0,0,false);}
    if(!diff || visual || !localView.findDiff)hideDiffSearch(h);
    if(!localMode || (!localLog && !stash) || emptyComparison || disjoint || expandedCommit)hide(FILE_JUMP);
    auto placeFiles=[&](int inset=0) {
        localView.filesWidth=panes.fit(h,panes.files(),width-patchLeft);
        place(FILE_JUMP,patchLeft+localView.filesWidth-u(29),patchTop+inset-u(27),u(27),u(25));
        place(LOG_FILES,patchLeft,patchTop+inset,localView.filesWidth,bottom-patchTop-inset);
        patchLeft+=localView.filesWidth;
        fileDivider={patchLeft,patchTop,patchLeft+u(4),bottom};
        patchLeft=fileDivider.right;
    };
    if(localMode) {
        place(LOCAL_CHANGES,0,bar,split/2,top-bar);
        place(LOCAL_HISTORY,split/2,bar,split-split/2,top-bar);
        if(localLog) {
            hide(PICK_ALL);
            int edge=u(8),right=split-edge;
            auto field=compareBounds(h,split);
            int inset=inputInset(h,COMPARE_QUERY);
            place(COMPARE_QUERY,field.left+u(28),field.top+inset,field.right-field.left-u(comparing || choosing?56:36),u(26)-2*inset);
            if(!choosing)place(LOG_JUMP,right-u(26),field.top,u(26),u(26));
            if(comparing || choosing)place(COMPARE_END,field.right-u(25),field.top+u(2),u(22),u(22));
            sideTop=top+u(comparing?73:39);
            if(choosing) {
                if(send(h,PICKER_LIST,LB_GETCOUNT)>0)place(PICKER_LIST,0,sideTop,split,bottom-sideTop);
                else hide(PICKER_LIST);
            }
            if(comparing) {
                place(COMPARE_BEHIND,edge,top+u(39),split/2-edge,u(26));
                place(COMPARE_AHEAD,split/2,top+u(39),right-split/2,u(26));
                if(mergeHeight) {
                    place(COMPARE_MERGE,edge,bottom-u(37),right-edge-u(31),u(28));
                    place(COMPARE_OPTIONS,right-u(31),bottom-u(37),u(31),u(28));
                }
            }
            if(!choosing && localView.more)place(LOG_MORE,u(6),bottom-mergeHeight-u(32),split-u(12),u(26));
            commitLinks.syncMode(h);
            localView.subjectExtra=0;
            if(!rows.empty() && !localView.commits.multiple() && !localView.summary.sha.empty())
                set(h,HEADING,expandedCommit?L"提交详情":localView.summary.title);
            bool many=localView.commits.multiple();
            int titleX=split+u(12),titleY=bar+u(6),titleRoom=std::max(1,width-split-u(many?208:124));
            // Give Rich Edit the real wrapping width before streaming the first
            // subject. Otherwise an invisible zero-width edit can retain a line
            // per character until the user resizes the window.
            auto titleItem=GetDlgItem(h,LOG_SUBJECT);
            RECT priorTitle{};GetWindowRect(titleItem,&priorTitle);
            if(!many && priorTitle.right-priorTitle.left!=titleRoom)
                MoveWindow(titleItem,titleX,bar+u(4),titleRoom,u(96),FALSE);
            if(!rows.empty() && !localView.commits.multiple() && !expandedCommit &&
               commitLinks.single && !commitLinks.subject.content.empty()) {
                int y=bar+u(4);
                auto lines=send(h,LOG_SUBJECT,EM_GETLINECOUNT);
                int height=commitLinks.subject.previewHeight(h);
                place(LOG_SUBJECT,titleX,y,titleRoom,height);
                // Once the scrollbar disappears the last word can fit on
                // the preceding line. Reclaim the unused row immediately.
                if(send(h,LOG_SUBJECT,EM_GETLINECOUNT)!=lines) {
                    height=commitLinks.subject.previewHeight(h);
                    place(LOG_SUBJECT,titleX,y,titleRoom,height);
                }
                localView.subjectExtra=height-u(28);
            } else {
                hide(LOG_SUBJECT);
                place(HEADING,titleX,titleY,titleRoom,u(22));
            }
            patchTop=bar+u(64)+localView.subjectExtra;
            if(!rows.empty()) {
                set(h,LOG_EXPAND,localView.commits.multiple()?(localView.expanded?L"收起列表":L"提交列表"):
                    localView.expanded?L"收起说明":L"展开说明");
                set(h,LOG_ACTIONS,localView.commits.multiple()?L"选择操作  ▾":L"提交操作  ▾");
                place(LOG_EXPAND,width-u(many?184:104),bar+u(5),u(many?75:60),u(25));
                place(LOG_ACTIONS,width-u(many?103:40),bar+u(5),u(many?92:30),u(25));
                historyMeta.measure(h,split,width);
                if(localView.expanded || (commitLinks.single && !commitLinks.content.empty())) {
                    int x=split+u(18),y=bar+u(40)+localView.subjectExtra,room=width-split-u(36);
                    if(expandedCommit)patchTop=bottom-historyMeta.extra;
                    else if(localView.expanded)patchTop=bar+u(169); // Multi-selection list above the range diff.
                    else {
                        // Measure native wrapping at the actual pane width. Keep
                        // the preview scrollable and leave room for the patch.
                        auto item=GetDlgItem(h,LOG_MESSAGE);
                        RECT prior{};GetWindowRect(item,&prior);
                        if(prior.right-prior.left!=room)MoveWindow(item,x,y,room,u(80),FALSE);
                        patchTop=y+commitLinks.previewHeight(h)+u(38);
                    }
                    place(LOG_MESSAGE,x,y,room,patchTop-y-u(38));
                } else hide(LOG_MESSAGE);
                if(many) {
                    hide(LOG_PEOPLE);hide(LOG_TAGS);
                    place(LOG_COPY,split+u(9),patchTop-u(30),u(99),u(22));
                    if(rangeLinks) {
                        int left=split+u(115),available=width-left-u(20);
                        int part=std::min(u(100),available/2);
                        place(LOG_INCLUDED,left,patchTop-u(30),part,u(22));
                        place(LOG_EXCLUDED,left+part,patchTop-u(30),part,u(22));
                    }
                } else {
                    patchTop+=historyMeta.extra;
                    historyMeta.layout(h,patchTop,place,hide);
                }
            } else hide(LOG_COPY);
            localView.historyBottom=patchTop;
            if(expandedCommit)hide(LOG_FILES);
            else if(emptyComparison){hide(LOG_FILES);hide(HEADING);}
            else if(disjoint) {
                hide(LOG_FILES);
                place(LOG_FILL,(split+width-u(148))/2,(patchTop+bottom)/2+u(28),u(148),u(29));
            } else placeFiles(u(29));
            patchTop+=u(29);
        } else {
            int head=top;
            if(!stash && changeList.open) {
                int options=u(53);
                place(CF_OPTIONS,u(6),top+u(5),options,u(25));
                place(CF_QUERY,options+u(10),top+u(5),split-options-u(38),u(25));
                place(CF_PATH_CLEAR,split-u(29),top+u(8),u(20),u(19));
                head+=u(35);
            }
            if(!stash)place(CF_TOGGLE_BAR,split-u(31),head,u(31),u(29));
            place(PICK_ALL,0,head,split-u(stash?0:31),u(29));
            sideTop=head+u(29);
            if(stash) {
                hide(LOCAL_STAGE);
                bool multipleStashes=localView.stashes.size()>1;
                int left=split+u(12),right=width-u(multipleStashes?300:169);
                auto dc=GetDC(h);
                auto title=multipleStashes?STASH_CHOOSE:HEADING;
                int need=labelWidth(dc,text(h,title),uiFonts(h).compactBold)+u(multipleStashes?38:4);
                int hint=labelWidth(dc,text(h,STASH_HINT),uiFonts(h).smallFont)+u(4);
                ReleaseDC(h,dc);
                int span=std::min(need,right-left);
                if(multipleStashes) {
                    hide(HEADING);
                    place(STASH_CHOOSE,left,bar+u(7),span,u(28));
                    place(STASH_PREV,width-u(288),bar+u(8),u(56),u(26));
                    place(STASH_NEXT,width-u(227),bar+u(8),u(56),u(26));
                } else place(HEADING,left,bar+u(10),span,u(23));
                if(left+span+u(15)+hint<=right)
                    place(STASH_HINT,left+span+u(15),bar+u(6),hint,u(30));
                place(STASH_DROP,width-u(157),bar+u(8),u(68),u(26));
                place(STASH_RESTORE,width-u(82),bar+u(8),u(70),u(26));
                patchTop=bar+u(73);
                placeFiles();
            } else if(diff) {
                bool merging=localView.merging();
                bool resolve=localView.canContinue() && size_t(changeList.source(int(send(h,ITEMS,LB_GETCURSEL))))<rows.size() &&
                    rows.at(changeList.source(int(send(h,ITEMS,LB_GETCURSEL)))).value("conflict",false);
                auto source=changeList.source(int(send(h,ITEMS,LB_GETCURSEL)));
                bool whole=visual || (size_t(source)<rows.size() && rows.at(source).value("lfs",false));
                int inset=visual?8:diffButtonWidth(localView.ignoreWhitespace())+14;
                int stage=inset+(resolve?94:80);
                int actions=merging?(resolve?stage:inset):whole?stage:stage+130;
                place(DIFF_COPY,split+u(8),bar+u(2),width-split-u(actions+14),u(25));
                refreshDiffHeader(h);
                if(!whole && !merging)place(localView.ignoreWhitespace()?DIFF_REVEAL:LOCAL_HUNK,width-u(actions),bar+u(2),u(124),u(25));
                if(merging && !resolve)hide(LOCAL_STAGE);
                else place(LOCAL_STAGE,width-u(stage),bar+u(2),u(resolve?94:80),u(25));
            }
            else {hide(LOCAL_STAGE);hide(HEADING);}
        }
        if(diff && (localLog || stash)) {
            int right=width-u(visual?10:14+diffButtonWidth(localView.ignoreWhitespace()));
            place(DIFF_COPY,patchLeft+u(4),patchTop-u(27),right-patchLeft-u(4),u(25));
            refreshDiffHeader(h);
        }
    } else {hide(LOCAL_CHANGES);hide(LOCAL_HISTORY);hide(PICK_ALL);}
    if(!localMode || !localLog || choosing)hide(LOG_JUMP);
    if(!localMode || !localLog)for(int id:{COMPARE_QUERY,LOG_COPY})hide(id);
    if(!stash && (!localMode || !localLog))hide(LOG_FILES);
    if(localView.merging()) {
        if(localView.canContinue())place(MERGE_OVERVIEW,split-u(85),composeTop+u(6),u(78),u(24));
        for(int id:{COMMIT_IDENTITY,LOCAL_SUMMARY,SUMMARY_HINT,LOCAL_BODY,CREDIT_EDIT,COMMIT_OPTIONS})hide(id);
        place(LOCAL_COMMIT,u(10),composeBottom-u(37),split-u(20),u(28));
    } else if(changes) {
        place(COMMIT_IDENTITY,u(7),composeTop+u(9),u(25),u(25));
        bool showHint=localView.showSummaryHint();
        place(LOCAL_SUMMARY,u(36),composeTop+u(9),split-u(44)-(showHint?u(22):0),u(25));
        if(showHint)place(SUMMARY_HINT,split-u(31),composeTop+u(11),u(20),u(21));
        else hide(SUMMARY_HINT);
        place(LOCAL_BODY,u(8),composeTop+u(42),split-u(16),composeBottom-composeTop-u(112));
        place(CREDIT_EDIT,u(12),composeBottom-u(69),split-u(52),u(24));
        place(COMMIT_OPTIONS,split-u(36),composeBottom-u(69),u(24),u(24));
        place(LOCAL_COMMIT,u(8),composeBottom-u(34),split-u(16),u(26));
    } else for(int id:{LOCAL_STAGE,COMMIT_IDENTITY,LOCAL_SUMMARY,SUMMARY_HINT,LOCAL_BODY,CREDIT_EDIT,COMMIT_OPTIONS,LOCAL_COMMIT})hide(id);
    divider={};
    if(!diff)hide(PATCH_VIEW);
    int notice=diff && !visual?mainDiffNoticeHeight(h):0;
    if(!notice)hide(DIFF_NOTICE);
    bool checkoutNotice=diff && changes && !stash && !visual && hasCheckoutNotice();
    if(!checkoutNotice)hide(DIFF_CHECKOUT);
    if(start){hide(ITEMS);hide(DETAIL);hide(GUTTER);}
    else {
        if(!reading) {
            divider={split,localMode?bar:top,split+u(localMode?2:6),bottom};
            if(choosing || emptyComparison)hide(ITEMS);
            else place(ITEMS,0,sideTop,split,(changes?listEnd:composeBottom-mergeHeight-(localMode && localView.more?u(37):0))-sideTop-warning);
        } else hide(ITEMS);
        int left=reading?0:split+u(6), gutter=reading && reader.source?u(62):0;
        if(gutter)place(GUTTER,left,top,gutter,bottom-top);else hide(GUTTER);
        if(move) {
            hide(DETAIL);hide(PATCH_VIEW);
            set(h,MOVE_VIEW,previewName(*move)+L"    内容未变");
            place(MOVE_VIEW,patchLeft,patchTop,width-patchLeft,bottom-patchTop);
            InvalidateRect(GetDlgItem(h,MOVE_VIEW),nullptr,FALSE);
        } else if(binary) {
            hide(DETAIL);hide(PATCH_VIEW);
            imageReview.binary.layout(h,patchLeft,patchTop,width-patchLeft,bottom-patchTop);
        } else if(module) {
            hide(DETAIL);hide(PATCH_VIEW);
            imageReview.module.layout(h,patchLeft,patchTop,width-patchLeft,bottom-patchTop);
        } else if(picture) {
            hide(DETAIL);hide(PATCH_VIEW);
            int room=width-patchLeft;
            if(imageReview.pair.paired()) {
                int tab=std::min(u(77),std::max(1,(room-u(16))/4));
                for(int id=PIC_TWO;id<=PIC_DIFF;++id)
                    place(id,patchLeft+(room-tab*4)/2+tab*(id-PIC_TWO),patchTop+u(12),tab,u(27));
                patchTop+=u(47);
            }
            int end=bottom;
            if(imageReview.sliding()) {
                auto& pair=imageReview.pair;
                int imageWidth=std::max(pair.before.width,pair.after.width);
                int imageHeight=std::max(pair.before.height,pair.after.height);
                int fit=std::min(imageHeight,MulDiv(room-u(36),imageHeight,imageWidth));
                int pad=std::max(0,(bottom-patchTop-fit-u(119))/2);
                int w=std::min(room-u(28),std::clamp(imageWidth,u(190),u(420)));
                patchTop+=pad;end-=pad+u(44);
                place(PIC_RANGE,patchLeft+(room-w)/2,end+u(4),w,u(26));
            }
            place(PIC_VIEW,patchLeft,patchTop,room,end-patchTop);
        } else if(diff) {
            hide(DETAIL);
            set(h,DIFF_OPTIONS,localView.ignoreWhitespace()?L"差异选项，已隐藏空白变更":L"差异选项");
            int gear=u(diffButtonWidth(localView.ignoreWhitespace()));
            place(DIFF_OPTIONS,width-u(8)-gear,patchTop-u(27),gear,u(25));
            if(localView.findDiff)patchTop=placeDiffSearch(h,patchLeft,patchTop,width,mainHasDiffContext());
            patchTop=placeReview(h,patchLeft,patchTop,width,mainReviewOpen());
            if(notice) {
                place(DIFF_NOTICE,patchLeft,patchTop,width-patchLeft,notice);
                patchTop+=notice;
            }
            if(checkoutNotice) {
                place(DIFF_CHECKOUT,patchLeft,patchTop,width-patchLeft,u(31));
                patchTop+=u(31);
            }
            place(PATCH_VIEW,patchLeft,patchTop,width-patchLeft,bottom-patchTop);
        } else if(expandedCommit || multiple || emptyComparison || disjoint || (localView.merging() && rows.empty())) {
            hide(DETAIL);
        } else if(noMatch) {
            hide(DETAIL);
            int y=(bar+bottom)/2+u(65);
            auto dc=GetDC(h);
            auto actionWidth=[&](int id) {
                return labelWidth(dc,text(h,id),uiFonts(h).compactFont)+u(28);
            };
            int reset=actionWidth(CF_RESET);
            int extra=changeList.relaxId?actionWidth(CF_RELAX)+u(10):0;
            ReleaseDC(h,dc);
            int left=(split+width-reset-extra)/2;
            if(extra)place(CF_RELAX,left,y,extra-u(10),u(30));
            place(CF_RESET,left+extra,y,reset,u(30));
        } else if(changes) {
            hide(DETAIL);
            auto panel=emptyPanel(h,split,width,bar,bottom);
            int mid=panel.first+panel.height/2;
            for(const auto& row:localView.suggestions) {
                int arrow=row.compareUrl.empty()?0:u(30);
                place(row.button,panel.right-panel.button-u(16),mid-u(14),panel.button-arrow,u(29));
                if(arrow)place(EMPTY_PR_MORE,panel.right-u(16)-arrow,mid-u(14),arrow,u(29));
                if(row.button==TOOL_EDITOR) {
                    auto dc=GetDC(h);
                    int end=panel.left+u(56)+labelWidth(dc,row.title,uiFonts(h).compactBold);
                    ReleaseDC(h,dc);
                    place(TOOL_SETTINGS,std::min(end,panel.titleEnd(h,true))+u(6),mid-u(22),u(37),u(21));
                }
                mid+=panel.height+(row.button==EMPTY_ACTION?panel.gap:0);
            }
        } else {
            if(localMode){left=patchLeft;top=patchTop;}
            place(DETAIL,left+gutter+u(14),top+u(12),width-left-gutter-u(14),bottom-top-u(16));
        }
    }
    if(start){
        auto a=welcomeLayout(h,r);
        place(STATUS,a.left,a.top+u(301),a.width,u(22));
        InvalidateRect(h,nullptr,TRUE);return;
    }
    int margin=u(14);
    place(STATUS,margin,bottom+1,width-margin-u(10),u(localMode?20:28));
    InvalidateRect(h,nullptr,TRUE);
}
