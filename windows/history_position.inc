// Keep only identifiers and list geometry. A return to History always reads
// fresh commits, branch tips, tracking information and tags from the worktree.
struct HistoryPosition {
    std::string owner,folder,branch,detachedHead,sha,firstVisible;
    Json query;
    size_t depth;
    int offset,file;
    bool expanded;
    bool matches(const std::string& path,const Json& version,const Json& request) const {
        return owner==recentOwner() && folder==path && branch==version.value("branch","") &&
            detachedHead==(version.value("detached",false)?version.value("head",""):"") &&
            query==request;
    }
    void extend(Json& request) const {
        request["restoreCommit"]=sha;
        request["restoreRows"]=depth;
    }
    bool restore(const Json& commits,int& selected,int& top) const {
        int first=-1,found=-1;
        for(int i=0;i<int(commits.size());++i) {
            const auto& id=commits.at(i).at("sha");
            if(id==sha)found=i;
            if(id==firstVisible)first=i;
            if(first>=0 && found>=0)break;
        }
        if(found<0)return false;
        selected=found;
        top=first>=0?first:std::clamp(found-offset,0,int(commits.size())-1);
        return true;
    }
};
Json displayedHistory;
std::optional<HistoryPosition> savedHistory,pendingHistory;
std::optional<HistoryPosition> historyPosition(HWND h) const {
    if(!localMode || !localLog || localView.commits.multiple() || size_t(cursor)>=rows.size() ||
       displayedHistory!=localView.historyRequest())return {};
    int top=int(send(h,ITEMS,LB_GETTOPINDEX));
    if(size_t(top)>=rows.size())top=cursor;
    return HistoryPosition{recentOwner(),path,version.value("branch",""),
        version.value("detached",false)?version.value("head",""):"",
        rows.at(cursor).value("sha",""),rows.at(top).value("sha",""),displayedHistory,
        rows.size(),cursor-top,fileIndex,localView.expanded};
}
