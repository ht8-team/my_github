// The Edit menu may outlive a refresh. Capture value types only, and compare
// the selection again after focus returns from either kind of menu.
struct EditSelection {
    int source=0,index=-1,count=0;
    unsigned page=0,revision=0;
    std::string owner,path;
    bool history=false,batch=false;
    FileTarget file;
    FileBatch files;
    std::set<int> marked;
    std::vector<std::string> commits;
    bool operator==(const EditSelection&) const=default;
    bool changes() const {return source==ITEMS && !history;}
    bool canCopy() const {
        if(history)return !commits.empty();
        return batch?files.canCopy && !files.targets.empty():file.valid();
    }
    static EditSelection read(HWND h,HWND focus) {
        if(!localMode || !focus || GetParent(focus)!=h || !IsWindowVisible(focus) ||
           !IsWindowEnabled(focus) || desktop.busy())return {};
        int source=GetDlgCtrlID(focus);
        bool history=source==ITEMS && localLog && !localView.choosing;
        int list=source==DIFF_COPY?(localLog || localView.stash?LOG_FILES:ITEMS):source;
        if(!history && !fileList(list))return {};
        EditSelection result;
        result.source=source;result.page=generation;result.revision=desktop.revision;
        result.owner=recentOwner();result.path=desktop.path;
        result.index=int(send(h,list,LB_GETCURSEL));
        result.count=int(send(h,list,LB_GETCOUNT));
        result.history=history;
        if(result.index<0 || result.index>=result.count)return result;
        if(history) {
            if(result.index!=desktop.cursor || size_t(result.index)>=rows.size())return result;
            if(localView.commits.multiple()) {
                for(int row:localView.commits.rows) {
                    if(size_t(row)>=rows.size())return {};
                    result.commits.push_back(rows.at(row).value("sha",""));
                }
            } else result.commits.push_back(rows.at(result.index).value("sha",""));
        } else if(list==ITEMS && changeList.multiple()) {
            if(source==DIFF_COPY)return {};
            result.batch=true;result.marked=changeList.marked;result.files=FileBatch::current();
        } else {
            result.file=fileTarget(list,result.index);
            if(source==DIFF_COPY && (!result.file.valid() || diffHeader.path!=wide(result.file.gitPath()) ||
               diffHeader.previous!=wide(result.file.oldPath)))return {};
        }
        return result;
    }
    void copyPath(HWND h,int command) const {
        if(!source || history || index<0)return;
        if(batch)files.perform(h,command);
        else file.perform(h,command);
    }
};
