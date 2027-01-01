// These helpers are part of Picker. Headers occupy the top of the first
// list item in a group and have no independent keyboard selection.
struct Item {
    enum class Match { Title,Remote,Folder,Commit };
    std::wstring group,folded,description;
    std::wstring title,sortName,remote,remoteKey,context;
    bool alias=false,pinned=false;
    std::wstring worktreePath;
    std::string branchHead;
    bool unavailable=false;
    Match match=Match::Title;
};
std::vector<Item> items;
std::vector<int> order,lastUsed,pinRows;
std::map<std::string,int> byPath;
// A recent repository can appear again in its owner group. Decoration belongs
// to the visible row, while LB_GETITEMDATA always points to the original entry.
std::vector<std::wstring> headings;
int hot=-1,pressed=-1;
bool pinHot=false,pinPressed=false,lastClickPinned=false;
std::string proposed;
ChangeList search;
RepositoryTip repoTips;
RepositoryStatus status;
const BranchPullIndex::Badge* pullBadge(size_t index) const {
    if(!branchPanel() || branchPulls.entries.empty() || index>=entries.size())return nullptr;
    auto name=toUtf8(entries[index]);
    auto ref=hasRemote && index>=localCount && name.starts_with("origin/")?name.substr(7):desktop.originBranches.value(name,"");
    return branchPulls.find(ref);
}
#include "branch_details.inc"
#include "worktree_details.inc"
void describeRepository(HWND h,int row,bool keys=false) {
    auto index=send(h,PICKER_LIST,LB_GETITEMDATA,row);
    RECT r{};
    if(size_t(index)>=items.size() || send(h,PICKER_LIST,LB_GETITEMRECT,row,(LPARAM)&r)==LB_ERR)return;
    auto& item=items[index];
    if(keys && (directories() || branchPanel())) {
        RECT view{};GetClientRect(GetDlgItem(h,PICKER_LIST),&view);
        if(r.bottom<=0 || r.top>=view.bottom) {
            send(h,PICKER_LIST,LB_SETTOPINDEX,row);
            if(send(h,PICKER_LIST,LB_GETITEMRECT,row,LPARAM(&r))==LB_ERR)return;
        }
    }
    if(branchPanel()) {
        showBranchDetails(h,int(index),row,r,keys);
        return;
    }
    if(repository()) {
        if(status.owner!=recentOwner()){repoTips.clear();return;}
        repoTips.details(entries[index],item.remote,item.alias?item.title:L"",index==current,status,int(index));
        if(item.pinned)repoTips.add(LIB_UNPIN,L"置顶",L"已置顶    ·    Ctrl+D 取消置顶",accent);
        repoTips.present(h,row,r,keys);
        return;
    }
    if(trees())showTreeDetails(h,int(index),row,r,keys);
}
ToolbarFoldout foldout;
bool trees() const {return anchor==WORKTREE_PICK;}
bool directories() const {return repository() || trees();}
bool toolbar() const {
    return localMode && !merge && !deleting && (anchor==REPOSITORY || anchor==BRANCH_PICK || trees());
}
bool branchPanel() const {return toolbar() && anchor==BRANCH_PICK && !pullTab;}
bool repository() const {return anchor==REPOSITORY || anchor==RECENT_LOCAL;}
bool canCreate() const {return anchor==BRANCH_PICK && !merge && !deleting && canNewBranch();}
int rowHeight(HWND h) const {return px(h,repository()?29:30);}
int headerHeight(HWND h) const {return px(h,26);}
// Pins are a view of existing entries, so a pending status read and the
// account menu both retain their original path and index across reordering.
void syncPins() {
    for(int i:pinRows)items[i].pinned=false;
    pinRows.clear();lastUsed.clear();
    for(const auto& path:repoLibrary.pinned) {
        auto found=byPath.find(path);
        if(found==byPath.end())continue;
        items[found->second].pinned=true;
        pinRows.push_back(found->second);
    }
    if(entries.size()>7)for(const auto& path:repoLibrary.recent) {
        auto found=byPath.find(path);
        if(found!=byPath.end() && found->second!=current && !items[found->second].pinned)
            lastUsed.push_back(found->second);
        if(lastUsed.size()==3)break;
    }
    std::stable_sort(lastUsed.begin(),lastUsed.end(),[&](int a,int b){return items[a].sortName<items[b].sortName;});
}
void prepare() {
    std::vector<int> defaults,other,remote;
    std::map<std::wstring,std::vector<int>> owners;
    std::vector<int> recent(desktop.recentBranches.size(),-1);
    std::map<std::wstring,int> duplicates;
    std::map<std::pair<std::string,std::wstring>,int> perOwner;
    std::map<std::string,const Json*> occupied;
    if(branchPanel())detailScope=BranchTarget{};
    if(branchPanel())for(const auto& tree:localView.worktrees) {
        if(tree.value("current",false))continue;
        auto name=tree.contains("identity")?tree.at("identity").value("branch",""):tree.value("reservedBranch","");
        if(!name.empty())occupied.emplace(name,&tree);
    }
    if(trees())treeRows=localView.worktrees;
    if(directories()) {
        status.automatic=repository() && preferences.repositoryIndicators;
        status.owner=recentOwner();
        status.values.resize(entries.size());
    }
    items.resize(entries.size());
    for(int i=0;i<int(entries.size());++i) {
        auto& item=items[i];
        item.folded=ChangeList::fold(entries[i]);
        if(trees()) {
            const auto& tree=treeRows.at(i);
            item.title=folderName(tree.value("path",""));
            item.sortName=ChangeList::fold(item.title);
            item.group=tree.value("main",false)?L"主工作树":L"关联工作树";
            if(tree.value("unavailable",false)) {
                item.unavailable=true;
                item.description=tree.contains("missingTree")?L"目录缺失":L"目录不可用";
                if(tree.contains("reservedBranch"))item.description+=L"  ·  "+wide(tree.value("reservedBranch",""));
            }
            else {
                auto& key=tree.at("identity");
                auto branch=key.value("branch","");
                item.branchHead=key.value("head","");
                item.description=branch.empty()?L"分离 HEAD  "+wide(item.branchHead.substr(0,8)):wide(branch);
            }
            if(tree.value("locked",false))item.description=L"已锁定  ·  "+item.description;
            item.remote=item.description;
            item.remoteKey=ChangeList::fold(item.description);
            order.push_back(i);continue;
        }
        if(merge) {
            auto& tips=size_t(i)>=localCount?desktop.trackingTips:desktop.branchTips;
            if(size_t(i)<sources.size() && tips.contains(sources[i]))
                item.description=wide(tips.value(sources[i],"").substr(0,8));
            order.push_back(i);continue;
        }
        if(repository()) {
            auto path=toUtf8(entries[i]);
            byPath.emplace(path,i);
            item.title=repositoryTitle(path);item.alias=repoLibrary.aliases.contains(path);
            item.sortName=ChangeList::fold(item.title);
            item.remote=wide(repositoryRemote(path));item.remoteKey=ChangeList::fold(item.remote);
            ++duplicates[item.sortName];
            auto owner=repoLibrary.owners.find(path);
            if(owner==repoLibrary.owners.end())other.push_back(i);
            else {
                owners[wide(owner->second)].push_back(i);
                ++perOwner[{owner->second,item.sortName}];
            }
            continue;
        }
        bool tracking=hasRemote && size_t(i)>=localCount;
        if(hasRemote && (branchPanel() || anchor==LOG_COMPARE) && entries[i].starts_with(L"origin/"))
            item.context=tracking?L"远程":L"本地";
        auto name=utfPath(entries[i]);
        std::string tip;
        if(tracking) {
            auto index=i-localCount;
            if(anchor!=LOG_COMPARE && index<desktop.remoteBranches.size())tip=desktop.remoteBranches.at(index).value("tip","");
            remote.push_back(i);
        } else {
            if(anchor==LOG_COMPARE && name==desktop.version.value("branch",""))continue;
            tip=desktop.branchTips.value(name,"");
            auto it=std::find(desktop.recentBranches.begin(),desktop.recentBranches.end(),name);
            if(name==(anchor==PR_BASE?desktop.defaultBranch:desktop.displayDefault))defaults.push_back(i);
            else if(it!=desktop.recentBranches.end())recent[size_t(it-desktop.recentBranches.begin())]=i;
            else other.push_back(i);
        }
        if(branchPanel())item.branchHead=(tracking?desktop.trackingTips:desktop.branchTips).value(name,"");
        auto found=occupied.find(name);
        if(!tracking && found!=occupied.end()) {
            const auto& tree=*found->second;
            item.worktreePath=wide(tree.value("path",""));
            item.unavailable=tree.value("unavailable",false);
            item.description=item.unavailable?(tree.value("locked",false)?L"工作树已锁定":
                tree.contains("missingTree")?L"工作树缺失":L"工作树不可用"):folderName(tree.value("path",""));
        } else if(anchor!=PR_BASE && anchor!=LOG_COMPARE && desktop.tipDates.contains(tip))
            item.description=relativeTime(Json{{"time",desktop.tipDates.at(tip)}});
    }
    auto append=[&](const std::vector<int>& group,const std::wstring& caption){
        for(int index:group)if(index>=0){items[index].group=caption;order.push_back(index);}
    };
    if(repository()) {
        syncPins();
        for(auto& [path,index]:byPath) {
            auto& item=items[index];
            if(duplicates[item.sortName]<2)continue;
            auto owner=repoLibrary.owners.find(path);
            if(owner!=repoLibrary.owners.end() && perOwner.at({owner->second,item.sortName})==1)
                item.context=wide(owner->second)+L"/";
            else item.context=std::filesystem::path(entries[index]).parent_path().filename().wstring()+L"\\";
        }
        auto byName=[&](std::vector<int>& group) {
            std::stable_sort(group.begin(),group.end(),[&](int a,int b){return items[a].sortName<items[b].sortName;});
        };
        for(auto& [owner,group]:owners){byName(group);append(group,owner);}
        byName(other);append(other,L"本地仓库");
    } else if(!merge && !trees()) {
        append(defaults,L"默认分支");
        append(recent,L"最近使用");
        append(other,anchor==PR_BASE?L"远程分支 · origin":L"其他分支");
        append(remote,L"远程分支 · origin");
    }
}
#include "picker_search.inc"
void layout(HWND h) const {
    auto u=[&](int n){return px(h,n);};
    auto parent=GetParent(h);
    RECT at{},body{};
    auto button=GetDlgItem(parent,anchor);
    bool welcome=anchor==RECENT_LOCAL && IsWindowVisible(button);
    GetWindowRect(anchor==RECENT_LOCAL && !welcome?GetDlgItem(parent,REPOSITORY):button,&at);
    GetClientRect(parent,&body);MapWindowPoints(parent,nullptr,reinterpret_cast<POINT*>(&body),2);
    MONITORINFO monitor{sizeof monitor};
    GetMonitorInfoW(MonitorFromRect(&at,MONITOR_DEFAULTTONEAREST),&monitor);
    auto work=monitor.rcWork;
    int top=tabHeight(h);
    int width=at.right-at.left,height=body.bottom-at.bottom;
    if(!repository() || !toolbar())width=std::max(width,u(repository()?306:365));
    width=std::min<int>(width,work.right-work.left);
    if(!toolbar()) {
        // Welcome, comparison and confirmation dialogs retain a compact list.
        int limit=welcome?u(360):std::clamp<int>(height,u(270),u(575));
        int content=u(repository()?51:110)+top;
        if(!pinRows.empty())content+=headerHeight(h)+int(pinRows.size())*rowHeight(h);
        if(!lastUsed.empty())content+=headerHeight(h)+int(lastUsed.size())*rowHeight(h);
        std::wstring_view group;
        for(int i:order) {
            if(items[i].pinned)continue;
            if(group!=items[i].group){content+=headerHeight(h);group=items[i].group;}
            content+=rowHeight(h);
            if(content>=limit)break;
        }
        height=std::clamp(content,u(270),limit);
    }
    height=std::clamp<int>(height,1,work.bottom-work.top);
    int x=std::clamp<int>(at.left,work.left,work.right-width);
    if(toolbar() && body.right-body.left>=width && x+width>body.right && body.right-width>=work.left)
        x=body.right-width;
    int y=at.bottom;
    if(!toolbar() && y+height>work.bottom && at.top-height>=work.top)y=at.top-height;
    if(toolbar() && work.bottom-y>=u(270))height=std::min<int>(height,work.bottom-y);
    y=std::clamp<int>(y,work.top,work.bottom-height);
    SetWindowPos(h,nullptr,x,y,width,height,SWP_NOZORDER|SWP_NOACTIVATE);
    RECT r{};GetClientRect(h,&r);
    auto place=[&](int id,int left,int top,int w,int size){
        MoveWindow(GetDlgItem(h,id),left,top,w,size,TRUE);
        send(h,id,WM_SETFONT,(WPARAM)uiFonts(h).compactFont,TRUE);
    };
    for(int id:{PICKER_BRANCHES,PICKER_PULLS})ShowWindow(GetDlgItem(h,id),tabs()?SW_SHOWNA:SW_HIDE);
    if(tabs()) {
        place(PICKER_BRANCHES,0,0,r.right/2,top);
        place(PICKER_PULLS,r.right/2,0,r.right-r.right/2,top);
    }
    ShowWindow(GetDlgItem(h,PULL_MORE),SW_HIDE);
    int add=u(actionWidth()),edge=r.right-u(10)-add;
    send(h,QUERY,WM_SETFONT,(WPARAM)uiFonts(h).compactFont,TRUE);
    layoutSearch(h,true);
    place(PICKER_ADD,edge,top+u(10),add,u(29));
    int bottom=r.bottom-(directories() || (branchPanel() && !canCreate())?0:u(49));
    int offset=scopeHeight(h);
    ShowWindow(GetDlgItem(h,PULL_SCOPE_CLEAR),offset?SW_SHOWNA:SW_HIDE);
    if(offset)place(PULL_SCOPE_CLEAR,r.right-u(90),top+u(56),u(80),u(24));
    place(PICKER_LIST,0,top+u(49)+offset,r.right,bottom-top-u(49)-offset);
    place(INFO,u(12),(r.bottom+top-u(36))/2,r.right-u(24),u(50));
    if(directories()) {
        for(int id:{CREATE_REPO,PICKER_EXTRA,IDOK,INFO})ShowWindow(GetDlgItem(h,id),SW_HIDE);
        return;
    } else if(branchPanel()) {
        place(PICKER_EXTRA,u(10),bottom+u(10),r.right-u(20),u(28));
        ShowWindow(GetDlgItem(h,PICKER_EXTRA),canCreate()?SW_SHOWNA:SW_HIDE);
        // Keep the native default command for Enter. With no matching rows
        // it becomes the action in the middle of the empty state.
        int center=(top+u(49)+bottom)/2;
        place(INFO,u(12),center-u(7),r.right-u(24),u(22));
        place(IDOK,u(30),center+u(28),r.right-u(60),u(29));
        return;
    } else if(anchor==PR_BASE || deleting)ShowWindow(GetDlgItem(h,PICKER_EXTRA),SW_HIDE);
    else if(pullTab) {
        place(PICKER_EXTRA,u(10),bottom+u(10),u(116),u(28));
        place(PULL_MORE,u(134),bottom+u(10),u(87),u(28));
    } else place(PICKER_EXTRA,u(10),bottom+u(10),r.right-u(117),u(28));
    place(IDOK,r.right-u(98),bottom+u(10),u(88),u(28));
}
void background(HWND h,HDC dc) const {
    auto u=[&](int n){return px(h,n);};
    RECT r{};GetClientRect(h,&r);fill(dc,r,surface);
    int top=tabHeight(h);
    inputFrame(h,dc,searchFrame(h),GetFocus()==GetDlgItem(h,QUERY) || GetFocus()==GetDlgItem(h,PICKER_CLEAR));
    glyph(dc,QUERY,u(18),top+u(17),u(15),muted);
    fill(dc,{0,top+u(49)-1,r.right,top+u(49)},border());
    if(trees()) {
        if(headings.empty()) {
            int center=(r.bottom+u(49))/2;
            glyph(dc,WORKTREE_PICK,r.right/2-u(13),center-u(48),u(26),muted);
            label(dc,{0,center-u(15),r.right,center+u(12)},L"没有匹配的工作树",uiFonts(h).compactBold,ink,DT_CENTER);
            label(dc,{0,center+u(11),r.right,center+u(36)},L"尝试其他目录名或分支，或按 F5 刷新",uiFonts(h).compactFont,muted,DT_CENTER);
        }
        return;
    }
    if(repository()) {
        if(headings.empty())emptyRepositories(h,dc,r);
        return;
    }
    if(scopeHeight(h)) {
        int y=top+u(49);
        fill(dc,{0,y,r.right,y+u(38)},canvas);
        glyph(dc,BRANCH_PICK,u(12),y+u(11),u(16),accent);
        label(dc,{u(35),y,r.right-u(97),y+u(38)},L"origin/"+wide(scopeRef),uiFonts(h).compactBold,ink);
        fill(dc,{0,y+u(38)-1,r.right,y+u(38)},border());
    }
    if(pullTab && headings.empty())drawEmptyPulls(h,dc,r);
    if(branchPanel() && headings.empty()) {
        int bottom=r.bottom-(canCreate()?u(49):0),cx=r.right/2;
        int cy=(top+u(49)+bottom)/2;
        bool create=canCreate() && !search.query.empty();
        if(bottom-top>u(305)) {
            int y=cy-u(83);
            {
                Gdiplus::Graphics g(dc);g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
                Gdiplus::SolidBrush halo(rgb(highlight));
                Gdiplus::Pen path(rgb(border()),float(u(2)));
                g.DrawLine(&path,cx-u(96),y+u(9),cx+u(96),y+u(9));
                g.DrawBezier(&path,cx-u(70),y+u(9),cx-u(50),y+u(9),cx-u(55),y-u(15),cx-u(32),y-u(15));
                g.DrawLine(&path,cx-u(32),y-u(15),cx+u(70),y-u(15));
                g.FillEllipse(&halo,cx-u(32),y-u(32),u(64),u(64));
                for(int sign:{-1,1}) {
                    g.DrawEllipse(&path,cx+sign*u(100)-u(4),y+u(5),u(8),u(8));
                    g.DrawEllipse(&path,cx+sign*u(74)-u(4),y-u(19),u(8),u(8));
                }
            }
            glyph(dc,BRANCH_PICK,cx-u(16),y-u(16),u(32),accent);
        }
        label(dc,{u(12),cy-u(35),r.right-u(12),cy-u(9)},L"没有匹配的分支",uiFonts(h).heading,ink,DT_CENTER);
        if(create && cy+u(95)<bottom)
            label(dc,{u(10),cy+u(69),r.right-u(10),cy+u(93)},L"按 Ctrl+Shift+N 快速新建分支",uiFonts(h).compactFont,muted,DT_CENTER);
    }
    if(branchPanel() && !canCreate())return;
    if(!pullTab || !headings.empty() || more)fill(dc,{0,r.bottom-u(49),r.right,r.bottom-u(49)+1},border());
}
void filter(HWND h,int keep=-1) {
    repoTips.clear();
    layoutSearch(h);
    auto query=text(h,anchor==LOG_COMPARE?COMPARE_QUERY:QUERY);
    if(branchPanel())query=trimCommitField(std::move(query));
    search.query=ChangeList::fold(std::move(query));
    if(pullTab){pullSelection.clear();filterPulls(h);return;}
    std::vector<std::pair<int,int>> matches;
    for(auto i:order) {
        auto& item=items[i];
        item.match=Item::Match::Title;
        auto score=item.folded==search.query?70000:search.rank(item.folded);
        if(directories() && !search.query.empty()) {
            int name=search.rank(item.sortName),remote=search.rank(item.remoteKey);
            if(std::max(remote,score)>name)
                item.match=remote>=score?Item::Match::Remote:Item::Match::Folder;
            score=std::max({score,name,remote});
            if(trees() && search.query.size()>=4 && wide(item.branchHead).starts_with(search.query)) {
                if(score<60000)item.match=Item::Match::Commit;
                score=std::max(score,60000);
            }
        }
        if(score)matches.emplace_back(score,i);
    }
    if(!search.query.empty())std::stable_sort(matches.begin(),matches.end(),[](auto a,auto b){return a.first>b.first;});
    hot=pressed=-1;pinHot=pinPressed=false;
    send(h,PICKER_LIST,WM_SETREDRAW,FALSE);
    send(h,PICKER_LIST,LB_RESETCONTENT);
    int selection=-1;
    headings.clear();
    std::wstring group;
    auto insert=[&](int i,const std::wstring& section) {
        auto accessible=trees()?items[i].title+L"    "+items[i].description+L"    "+entries[i]:entries[i];
        if(items[i].match==Item::Match::Commit)accessible+=L"    HEAD "+wide(items[i].branchHead);
        if(repository()) {
            auto& item=items[i];
            auto name=item.remote.empty()?item.title:item.remote;
            if(item.alias && !item.remote.empty())name+=L"    别名 "+item.title;
            accessible=name+L"    "+entries[i];
            if(item.pinned)accessible+=L"    已置顶";
        } else if(!items[i].context.empty())accessible+=L"    "+items[i].context+L"分支";
        if(auto pr=pullBadge(i))accessible+=L"    拉取请求 "+pr->caption();
        if(!items[i].worktreePath.empty())accessible+=L"    "+items[i].description+L"    "+items[i].worktreePath;
        auto pos=send(h,PICKER_LIST,LB_ADDSTRING,0,(LPARAM)accessible.c_str());
        if(pos<0)return;
        bool header=!merge && group!=section;
        headings.push_back(header?section:L"");
        group=section;
        send(h,PICKER_LIST,LB_SETITEMDATA,pos,i);
        if(!merge)send(h,PICKER_LIST,LB_SETITEMHEIGHT,pos,rowHeight(h)+matchHeight(h,items[i])+(header?headerHeight(h):0));
        if(selection<0 && (keep>=0?i==keep:i==current && search.query.empty()))selection=int(pos);
    };
    if(search.query.empty()) {
        for(int i:pinRows)insert(i,L"置顶");
        for(int i:lastUsed)insert(i,L"最近使用");
    }
    auto results=L"搜索结果  ·  "+displayCount(matches.size());
    for(auto [score,i]:matches)
        if(!search.query.empty() || !items[i].pinned)insert(i,search.query.empty()?items[i].group:results);
    int count=int(send(h,PICKER_LIST,LB_GETCOUNT));
    if(count)send(h,PICKER_LIST,LB_SETCURSEL,std::max(0,selection));
    send(h,PICKER_LIST,WM_SETREDRAW,TRUE);
    InvalidateRect(GetDlgItem(h,PICKER_LIST),nullptr,TRUE);
    if(anchor==LOG_COMPARE || anchor==LOG_PICK)return;
    if(merge){selectSource(h);return;}
    bool create=!count && canCreate() && !search.query.empty();
    set(h,INFO,repository()?L"没有匹配的仓库":create?L"没有匹配的分支\r\n按 Enter 继续新建分支":L"没有匹配的分支");
    ShowWindow(GetDlgItem(h,INFO),count || directories()?SW_HIDE:SW_SHOWNA);
    if(branchPanel()) {
        set(h,INFO,create?L"要用输入的名称新建分支吗？":L"换个名称试试。");
        ShowWindow(GetDlgItem(h,IDOK),create?SW_SHOWNA:SW_HIDE);
    }
    if(directories() || branchPanel())InvalidateRect(h,nullptr,TRUE);
    ShowWindow(GetDlgItem(h,PICKER_LIST),count?SW_SHOWNA:SW_HIDE);
    set(h,IDOK,create?L"新建分支…":deleting?L"核对删除…":anchor==PR_BASE?L"选择目标":repository()?L"打开":L"切换");
    enabled(h,IDOK,count || create);
}
void pinSelected(HWND h,int id) {
    auto index=selectedRow(h);
    if(!repository() || size_t(index)>=items.size() || status.owner!=recentOwner())return;
    auto& item=items[index];
    if(id==LIB_PIN_UP || id==LIB_PIN_DOWN) {
        if(!search.query.empty() || !item.pinned || pinRows.empty() ||
           (id==LIB_PIN_UP?pinRows.front():pinRows.back())==index)return;
    } else if(item.pinned==(id==LIB_PIN))return;
    if(!changeRepositoryPin(GetWindow(h,GW_OWNER),id,toUtf8(entries[index]))) {
        EndDialog(h,IDCANCEL);return;
    }
    syncPins();
    filter(h,index);
}
bool pinHit(HWND h,int row,LPARAM point) const {
    if(!repository() || size_t(row)>=headings.size())return false;
    RECT r{};
    if(send(h,PICKER_LIST,LB_GETITEMRECT,row,(LPARAM)&r)==LB_ERR)return false;
    if(!headings[row].empty())r.top+=headerHeight(h);
    r.bottom=r.top+rowHeight(h);r.left=r.right-px(h,30);
    return PtInRect(&r,POINT{short(LOWORD(point)),short(HIWORD(point))});
}
int hitRow(HWND h,LPARAM point) const {
    auto hit=send(h,PICKER_LIST,LB_ITEMFROMPOINT,0,point);
    RECT r{};
    auto index=LOWORD(hit);
    if(HIWORD(hit) || send(h,PICKER_LIST,LB_GETITEMRECT,index,(LPARAM)&r)==LB_ERR)return -1;
    auto data=send(h,PICKER_LIST,LB_GETITEMDATA,index);
    if(size_t(data)>=(pullTab?pulls.size():items.size()))return -1;
    if(index>=headings.size())return -1;
    if(!headings[index].empty())r.top+=headerHeight(h);
    return PtInRect(&r,POINT{short(LOWORD(point)),short(HIWORD(point))})?index:-1;
}
void draw(HWND h,const DRAWITEMSTRUCT& d) const {
    if(d.itemID==UINT(-1) || d.itemData>=(pullTab?pulls.size():items.size()))return;
    auto u=[&](int n){return px(h,n);};
    RECT r=d.rcItem;
    auto dc=d.hDC;
    if(d.itemID<headings.size() && !headings[d.itemID].empty()) {
        auto end=r.top+headerHeight(h);
        fill(dc,{0,r.top,r.right,end},toolbar()?surface:canvas);
        label(dc,{u(10),r.top,r.right-u(8),end},headings[d.itemID],uiFonts(h).compactBold,muted);
        r.top=end;
    }
    if(pullTab){drawPull(h,d,r);return;}
    auto& item=items[d.itemData];
    bool picked=(d.itemState&ODS_SELECTED)!=0;
    bool active=picked && (GetFocus()==d.hwndItem || (anchor==LOG_COMPARE && GetFocus()==GetDlgItem(h,COMPARE_QUERY)));
    bool checked=int(d.itemData)==current;
    auto fg=active?white:ink,secondary=active?white:muted;
    fill(dc,r,active?blue:picked?highlight:int(d.itemID)==hot?canvas:surface);
    if(auto height=matchHeight(h,item)) {
        auto subtitle=r;
        r.bottom-=height;
        subtitle.left+=u(31);subtitle.right-=u(10);
        subtitle.top=r.bottom-u(5);subtitle.bottom-=u(3);
        drawMatch(h,dc,subtitle,int(d.itemData),active);
    }
    int mid=(r.top+r.bottom)/2;
    int icon=checked?PICKER_LIST:(trees() || !item.worktreePath.empty())?WORKTREE_PICK:!repository()?BRANCH_PICK:item.remote.empty()?LOCAL_OPEN:REPOSITORY;
    if(trees() && item.unavailable)icon=FETCH_NOTICE;
    glyph(dc,icon,u(10),mid-u(8),u(16),checked && !active?accent:
        trees() && item.unavailable && !active?RepositoryTip::warning():secondary);
    r.left=u(31);r.right-=u(10);
    const auto& value=directories()?item.title:entries[d.itemData];
    if(trees()) {
        const auto& summary=status.values.at(d.itemData);
        if(summary.is_object() && summary.value("ok",false))
            drawRepositoryIndicators(h,dc,r,0,0,summary.value("changed",size_t{})!=0,active,picked);
    }
    if(repository()) {
        if(item.pinned || picked || int(d.itemID)==hot) {
            auto color=active?white:(item.pinned || (int(d.itemID)==hot && pinHot))?accent:muted;
            glyph(dc,item.pinned?LIB_UNPIN:LIB_PIN,r.right-u(13),mid-u(8),u(16),color);
            r.right-=u(21);
        }
        auto& summary=status.values.at(d.itemData);
        if(status.automatic && summary.is_null())status.wake(h);
        bool fallback=status.automatic && checked && summary.is_null();
        if(fallback || (summary.is_object() && summary.value("ok",false))) {
            auto& comparison=fallback?desktop.origin:summary;
            drawRepositoryIndicators(h,dc,r,comparison.value("ahead",size_t{}),comparison.value("behind",size_t{}),
                fallback?desktop.changeCount!=0:summary.value("changed",size_t{})!=0,active,picked);
        } else if(summary.is_object() && !summary.value("skipped",false)) {
            auto color=active?white:dark?RGB(255,183,86):RGB(146,84,0);
            label(dc,{r.right-u(52),r.top,r.right,r.bottom},L"不可用",uiFonts(h).smallFont,color,DT_RIGHT);
            r.right-=u(54);
        }
        if(!item.context.empty() && (!search.query.empty() || d.itemID<pinRows.size()+lastUsed.size() || item.context.back()==L'\\')) {
            auto width=std::min<int>(labelWidth(dc,item.context,uiFonts(h).compactFont),(r.right-r.left)/2);
            label(dc,{r.left,r.top,r.left+width,r.bottom},item.context,uiFonts(h).compactFont,secondary);
            r.left+=width;
        }
    }
    if(!repository() && !item.context.empty() && !search.query.empty()) {
        int width=labelWidth(dc,item.context,uiFonts(h).smallFont);
        label(dc,{r.right-width,r.top,r.right,r.bottom},item.context,uiFonts(h).smallFont,secondary,DT_RIGHT);
        r.right-=width+u(10);
    }
    if(auto pr=pullBadge(d.itemData)) {
        auto badge=pr->caption();
        auto width=labelWidth(dc,badge,uiFonts(h).compactBold)+u(9);
        if(r.right-r.left>width+u(135)) {
            label(dc,{r.right-width,r.top,r.right,r.bottom},badge,uiFonts(h).compactBold,active?white:accent,DT_RIGHT);
            r.right-=width+u(4);
        }
    }
    if(!item.description.empty() && !(trees() && item.match==Item::Match::Remote)) {
        int w=labelWidth(dc,item.description,uiFonts(h).smallFont);
        if(!item.worktreePath.empty()) {
            w=std::min(w,int(r.right-r.left)*2/5);
            if(item.unavailable && !active)secondary=dark?RGB(255,183,86):RGB(146,84,0);
        } else if(trees()) {
            int room=int(r.right-r.left);
            int name=labelWidth(dc,item.title,checked?uiFonts(h).compactBold:uiFonts(h).compactFont)+u(12);
            w=std::min(w,std::max(room/2,room-name));
            if(item.unavailable && !active)
                secondary=dark?RGB(255,183,86):RGB(146,84,0);
        }
        label(dc,{r.right-w,r.top,r.right,r.bottom},item.description,uiFonts(h).smallFont,secondary,DT_RIGHT);
        r.right-=w+u(10);
    }
    ChangeList::Spans spans;
    auto font=item.alias?uiFonts(h).aliasFont:checked?uiFonts(h).compactBold:uiFonts(h).compactFont;
    if(!search.query.empty() && search.rank(directories()?item.sortName:item.folded,&spans)) {
        if(labelWidth(dc,value,font)>r.right-r.left || checked || item.alias) {
            drawHits(dc,r,value,font,fg,active,spans);
            return;
        }
        if(directories() || branchPanel() || anchor==LOG_COMPARE || anchor==LOG_PICK) {
            int start=0;
            auto segment=[&](int end,HFONT face) {
                if(end<=start)return;
                auto part=value.substr(start,end-start);
                label(dc,r,part,face,fg);
                r.left+=labelWidth(dc,part,face);start=end;
            };
            for(auto [begin,end]:spans){segment(begin,font);segment(end,uiFonts(h).compactBold);}
            segment(int(value.size()),font);
            return;
        }
        for(auto [begin,end]:spans) {
            int left=r.left+labelWidth(dc,value.substr(0,begin),font);
            int right=r.left+labelWidth(dc,value.substr(0,end),font);
            fill(dc,{left,mid-u(9),right,mid+u(9)},active?RGB(8,70,145):dark?RGB(109,83,25):RGB(255,231,153));
        }
    }
    label(dc,r,value,font,fg);
}
