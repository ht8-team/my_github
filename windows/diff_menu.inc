// The clicked side, the original hunk, and the checkboxes are distinct
// targets. Never infer a discard range from the selection used for a commit.
struct DiscardTarget {
    int line=0;
    std::vector<int> block,checked;
    bool empty() const {return !line && block.empty() && checked.empty();}
};
DiscardTarget discardTarget(int row,bool right,bool keyboard) const {
    DiscardTarget result;
    if(independent || !total || lineDrag.active() || !canDiscardLines())return result;
    int index=logical(row,right,keyboard);
    if(index<0 || lines[index].gap>=0)return result;
    auto& line=lines[index];
    if(!line.key && line.kind!=L'@')return result;
    result.line=line.key;
    int start=index;
    while(start>0 && lines[start].kind!=L'@')--start;
    if(lines[start].kind==L'@') {
        for(int i=start+1;size_t(i)<lines.size() && lines[i].kind!=L'@';++i)
            if(lines[i].key)result.block.push_back(lines[i].key);
    }
    if(partial() && line.included)result.checked=picked();
    return result;
}
#include "diff_links.inc"
enum PatchMenu {OpenAll=1,CloseAll,DiscardOne,DiscardBlock,DiscardChecked,CopyText,SelectText,CopyLine,ToggleGroup,DiscardGroup,FindSelection,CopyLineLink};
HMENU patchMenu(const DiscardTarget& target,int code=-1,int group=-1,bool handle=false,const LineLink* link=nullptr) const {
    bool grouped=size_t(group)<groups.size();
    bool reading=code>=0 || hasTextSelection();
    if(gaps.empty() && target.empty() && !reading && !grouped)return nullptr;
    auto menu=CreatePopupMenu();
    if(!menu)return nullptr;
    if(grouped) {
        const auto& edit=groups[group];
        auto count=std::to_wstring(edit.size())+L" 行";
        auto title=std::wstring(edit.full()?L"取消勾选这组修改（":L"勾选这组修改（")+count+L"）\tEnter";
        AppendMenuW(menu,MF_STRING,ToggleGroup,title.c_str());
        if(canDiscardLines() && (handle || (edit.size()>1 && size_t(edit.size())!=target.block.size())))
            AppendMenuW(menu,MF_STRING,DiscardGroup,(L"丢弃这组修改（"+count+L"）…\tShift+Del").c_str());
        if(handle)return menu;
        if(reading || !gaps.empty() || !target.empty())AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
    }
    if(reading) {
        if(hasTextSelection())AppendMenuW(menu,MF_STRING,CopyText,L"复制所选代码\tCtrl+C");
        else AppendMenuW(menu,MF_STRING,CopyLine,L"复制此行");
        if(link) {
            auto label=link->url.empty()?std::wstring(L"复制 GitHub 行链接"):L"复制 GitHub 链接 · "+link->caption();
            AppendMenuW(menu,MF_STRING|(link->url.empty()?MF_GRAYED:MF_ENABLED),CopyLineLink,
                        (label+L"\tCtrl+Shift+Insert").c_str());
        }
        if(selectedQuery())AppendMenuW(menu,MF_STRING,FindSelection,L"查找所选代码\tCtrl+F");
        AppendMenuW(menu,MF_STRING,SelectText,split()?L"全选此栏代码":L"全选差异代码");
        if(!gaps.empty() || !target.empty())AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
    }
    if(!gaps.empty()) {
        bool more=false,expanded=false;
        for(const auto& gap:gaps){more|=gap.hidden()>0;expanded|=gap.hidden()!=gap.count;}
        AppendMenuW(menu,MF_STRING|(more?0:MF_GRAYED),OpenAll,L"展开整个文件\tNum +");
        AppendMenuW(menu,MF_STRING|(expanded?0:MF_GRAYED),CloseAll,beforeFull?L"恢复展开前的视图\tNum −":L"收起已展开的行\tNum −");
        if(!target.empty())AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
    }
    if(target.line)AppendMenuW(menu,MF_STRING,DiscardOne,
        target.line>0?L"丢弃此新增行…\tDel":L"恢复此删除行…\tDel");
    if(!target.block.empty() && (!target.line || target.block.size()>1))
        AppendMenuW(menu,MF_STRING,DiscardBlock,(L"丢弃此变更块（"+std::to_wstring(target.block.size())+
            (target.line?L" 行）…":L" 行）…\tDel")).c_str());
    if(target.checked.size()>1 && target.checked!=target.block &&
       (!grouped || target.checked!=groupKeys(group)))
        AppendMenuW(menu,MF_STRING,DiscardChecked,(L"丢弃已勾选的 "+std::to_wstring(target.checked.size())+L" 行…").c_str());
    return menu;
}
bool showPatchMenu(HWND h,HWND item,LPARAM l) {
    int row=int(send(h,PATCH_VIEW,LB_GETCURSEL));
    bool right=rightSide,handle=false;
    POINT p{short(LOWORD(l)),short(HIWORD(l))};
    if(l==-1) {
        RECT rect{};
        send(h,PATCH_VIEW,LB_GETITEMRECT,row,LPARAM(&rect));
        p={px(h,12)+(right && split()?width(h)/2:0),std::max(0L,rect.bottom)};
        ClientToScreen(item,&p);
    } else {
        auto point=p;ScreenToClient(item,&point);
        RECT area{};GetClientRect(item,&area);
        if(!PtInRect(&area,point))return false;
        int height=std::max(1,int(send(h,PATCH_VIEW,LB_GETITEMHEIGHT)));
        row=int(send(h,PATCH_VIEW,LB_GETTOPINDEX))+point.y/height;
        right=split() && point.x>=area.right/2;
        handle=groupHit(h,row,point.x)>=0;
    }
    int code=codeLine(row,right);
    auto target=hasTextSelection()?DiscardTarget{}:discardTarget(row,right,l==-1);
    int group=!independent && !hasTextSelection() && (handle || code>=0 || l==-1)?groupAt(row):-1;
    bool published=currentSource(h);
    auto link=published?lineLink(row,right):LineLink{};
    auto menu=patchMenu(target,code,group,handle,published?&link:nullptr);
    if(!menu)return false;
    auto stamp=revision;
    auto cmd=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON|TPM_NONOTIFY,p.x,p.y,0,h,nullptr);
    DestroyMenu(menu);
    if(!cmd || revision!=stamp || !IsWindowVisible(item))return true;
    if(cmd==ToggleGroup) {
        SetFocus(item);send(h,PATCH_VIEW,LB_SETCURSEL,row);
        side(right && logical(row,true)>=0);togglePatchGroup(h,group);
    } else if(cmd==DiscardGroup)discardPatchLines(h,groupKeys(group));
    else if(cmd==CopyText)copyCode(h);
    else if(cmd==CopyLineLink && !link.url.empty())copyLineLink(h,row,right,link.url);
    else if(cmd==FindSelection && selectedQuery())SendMessageW(h,WM_COMMAND,DIFF_FIND,0);
    else if(cmd==SelectText){SetFocus(item);selectCode(item,hasTextSelection()?textRight:right);}
    else if(cmd==CopyLine && code>=0) {
        SetFocus(item);resetText(item);side(right);textRight=right;
        textStart={row,0};textEnd={row,int(lines[code].value.size())};
        InvalidateRect(item,nullptr,FALSE);copyCode(h);
    }
    else if(cmd==OpenAll || cmd==CloseAll)changeContext(h,cmd==OpenAll?Expansion::All:Expansion::Collapse);
    else if(cmd==DiscardOne)discardPatchLines(h,{target.line});
    else if(cmd==DiscardBlock)discardPatchLines(h,target.block);
    else if(cmd==DiscardChecked)discardPatchLines(h,target.checked);
    return true;
}
