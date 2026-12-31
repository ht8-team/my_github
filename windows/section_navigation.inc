// Inside Desktop. A section shortcut can wait for a diff and then a tab
// read. Only the initiating view may claim focus when either read completes.
struct SectionJump {
    int target;
    unsigned page,revision;
    std::string owner,folder,branch;
    HWND focus;
    bool current(HWND h,const Desktop& view) const {
        return localMode && page==generation && revision==view.revision && owner==recentOwner() &&
            folder==view.path && view.pendingPath.empty() && branch==view.version.value("branch","") &&
            IsWindowEnabled(h) && GetActiveWindow()==h && GetFocus()==focus;
    }
};
std::optional<SectionJump> sectionJump;
static constexpr int afterDiffNavigation=-1;
bool canFocusSummary() const {
    return localMode && !localView.detached && !localView.merging() && !busy();
}
void focusSection(HWND h,int target) const {
    if(!localMode || (target==LOCAL_HISTORY)!=localLog || localView.stash)return;
    auto focus=[&](int id) {
        auto field=GetDlgItem(h,id);
        if(!IsWindowVisible(field) || !IsWindowEnabled(field))return false;
        SetFocus(field);
        return GetFocus()==field;
    };
    if(target==LOCAL_SUMMARY && canFocusSummary() && focus(LOCAL_SUMMARY)) {
        send(h,LOCAL_SUMMARY,EM_SCROLLCARET);
        return;
    }
    if(send(h,ITEMS,LB_GETCOUNT)>0 && focus(ITEMS))return;
    if(!localLog && changeList.open && focus(CF_QUERY))return;
    focus(localLog?LOCAL_HISTORY:LOCAL_CHANGES);
}
void navigateSection(HWND h,int target) {
    if(!localMode || busy() || !pendingPath.empty() || historyDrag.active() || patchView.lineDrag.active())return;
    if(target==LOCAL_SUMMARY && !canFocusSummary())return;
    if(deferred==afterDiffNavigation){deferred=0;sectionJump.reset();}
    if(deferred || queuedDrop.is_object() || queuedTag)return;
    dismissCompareSearch(h);
    bool log=target==LOCAL_HISTORY;
    if(log==localLog && !localView.stash) {
        focusSection(h,target);
        return;
    }
    searchAfterHistory=false;
    if(task.valid())deferred=afterDiffNavigation;
    else command(h,log?LOCAL_HISTORY:LOCAL_CHANGES,0);
    sectionJump=SectionJump{target,generation,revision,recentOwner(),path,version.value("branch",""),GetFocus()};
}

// A filtered list index has no meaning after a round trip to History.
// Remember the actual path and which version of a partially staged file it was.
struct ChangePosition {
    std::string owner,folder,branch,detachedHead,file;
    bool staged;
    int offset;
    int find(const std::string& path,const Json& result) const {
        const auto& next=result.at("version");
        if(path!=folder || owner!=recentOwner() || next.value("branch","")!=branch ||
           (next.value("detached",false)?next.value("head",""):"")!=detachedHead ||
           result.contains("mergeState"))return -1;
        const auto& changes=result.at("rows");
        for(int i=0;i<int(changes.size());++i) {
            const auto& row=changes.at(i);
            if(row.value("staged",false)==staged && row.value("path","")==file)return i;
        }
        return -1;
    }
};
std::optional<ChangePosition> savedChange;
std::optional<ChangePosition> changePosition(HWND h) const {
    if(!localMode || localLog || localView.stash || localView.merging())return {};
    int selectedRow=int(send(h,ITEMS,LB_GETCURSEL)),source=changeList.source(selectedRow);
    if(size_t(source)>=rows.size())return {};
    const auto& row=rows.at(source);
    return ChangePosition{recentOwner(),path,version.value("branch",""),
        localView.detached?version.value("head",""):"",row.value("path",""),row.value("staged",false),
        std::max(0,selectedRow-int(send(h,ITEMS,LB_GETTOPINDEX)))};
}
