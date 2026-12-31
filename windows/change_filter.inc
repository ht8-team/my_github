// The listbox contains a projection of the complete change set. Commit and
// patch operations always use the original row, including its index/worktree side.
struct ChangeList {
    std::vector<int> indices;
    // The shared native list keeps the focused row. Extra highlights are
    // positions in the current projection, never Git paths or commit choices.
    std::set<int> marked;
    int anchor=-1;
    bool multiple() const {return marked.size()>1;}
    void resetMarks() {marked.clear();anchor=-1;}
    std::vector<bool> shown;
    int checked=0,eligible=0,hidden=0;
    bool partial=false,open=false,settingText=false;
    std::wstring query;
    int inclusion=0,kind=0,layer=0;
    int counts[CF_WORKTREE-CF_INCLUDED+1]{};
    int relaxId=0,relaxCount=0;

    int source(int listIndex) const {
        if(localLog)return listIndex;
        return size_t(listIndex)<indices.size()?indices[listIndex]:-1;
    }
    bool visible(size_t sourceIndex) const {return sourceIndex<shown.size() && shown[sourceIndex];}
    bool emptyResult() const {return !rows.empty() && indices.empty();}
    bool active() const {return inclusion || kind || layer || !query.empty();}
    bool all() const {return checked && checked==eligible && !partial;}
    void clearPath(HWND h) {
        query.clear();
        settingText=true;
        set(h,CF_QUERY,L"");
        settingText=false;
    }
    void clear(HWND h) {
        inclusion=kind=layer=0;
        clearPath(h);
    }
    void choose(int id) {
        auto& group=id<=CF_EXCLUDED?inclusion:id<=CF_CONFLICT?kind:layer;
        group=group==id?0:id;
    }
    using Spans=std::vector<std::pair<int,int>>;
    std::vector<std::wstring> paths;
    static std::wstring fold(std::wstring value) {
        std::replace(value.begin(),value.end(),L'\\',L'/');
        if(!value.empty())CharLowerBuffW(value.data(),DWORD(value.size()));
        return value;
    }
    // Prefer exact basenames and contiguous matches, then favor compact
    // ordered matches. Preserve Git order for ties and staged pairs.
    int rank(std::wstring_view path,Spans* hits=nullptr) const {
        if(query.empty())return 1;
        auto base=path.rfind(L'/')+1;
        auto mark=[&](size_t pos,size_t end) {
            if(!hits)return;
            if(!hits->empty() && hits->back().second==int(pos))hits->back().second=int(end);
            else hits->emplace_back(int(pos),int(end));
        };
        auto at=path.find(query,base);
        if(at==path.npos)at=path.find(query);
        if(at!=path.npos) {
            mark(at,at+query.size());
            if(at==base && path.size()-base==query.size())return 60000;
            if(at==base || at==0)return 50000;
            return at>base?40000:30000;
        }
        auto scan=[&](size_t from) {
            size_t pos=from,first=from;
            for(size_t i=0;i<query.size();) {
                size_t length=IS_HIGH_SURROGATE(query[i]) && i+1<query.size() && IS_LOW_SURROGATE(query[i+1])?2:1;
                auto found=path.find(std::wstring_view(query).substr(i,length),pos);
                if(found==path.npos){if(hits)hits->clear();return 0;}
                if(!i)first=found;
                pos=found+length;mark(found,pos);
                i+=length;
            }
            return 10000-std::min(9999,int(pos-first-query.size()));
        };
        if(auto score=scan(base))return 10000+score;
        return base?scan(0):0;
    }
    static const wchar_t* title(int id) {
        switch(id) {
            case CF_INCLUDED:return L"已勾选";
            case CF_EXCLUDED:return L"未勾选";
            case CF_NEW:return L"新增";
            case CF_MODIFIED:return L"修改";
            case CF_DELETED:return L"删除";
            case CF_CONFLICT:return L"冲突";
            case CF_STAGED:return L"暂存";
            case CF_WORKTREE:return L"工作区";
            default:return L"筛选";
        }
    }
    static const wchar_t* optionName(int id) {
        switch(id) {
            case CF_INCLUDED:return L"已勾选的变更";
            case CF_EXCLUDED:return L"未勾选的变更";
            case CF_NEW:return L"新增文件";
            case CF_MODIFIED:return L"修改文件";
            case CF_DELETED:return L"删除文件";
            case CF_CONFLICT:return L"冲突文件";
            case CF_STAGED:return L"已暂存版本";
            case CF_WORKTREE:return L"工作区版本";
            default:return title(id);
        }
    }
    int groups() const {return int(inclusion!=0)+int(kind!=0)+int(layer!=0);}
    bool selectedOption(int id) const {return id==inclusion || id==kind || id==layer;}
    std::wstring caption() const {
        std::wstring result;
        for(int id:{inclusion,kind,layer})if(id) {
            if(!result.empty())result+=L" · ";
            result+=title(id);
        }
        return result;
    }
    HMENU menu() const {
        auto result=CreatePopupMenu();
        for(int id=CF_INCLUDED;id<=CF_WORKTREE;++id) {
            if(id==CF_NEW || id==CF_STAGED)AppendMenuW(result,MF_SEPARATOR,0,nullptr);
            auto label=std::wstring(title(id))+L"\t"+displayCount(counts[id-CF_INCLUDED]);
            bool on=selectedOption(id);
            AppendMenuW(result,MF_STRING|(on?MF_CHECKED:0),id,label.c_str());
        }
        AppendMenuW(result,MF_SEPARATOR,0,nullptr);
        AppendMenuW(result,MF_STRING|(active()?0:MF_GRAYED),CF_CLEAR,L"清除所有筛选条件");
        return result;
    }
    // Compute counts against the other groups so switching a category never
    // hides how many results its alternatives would yield.
    bool rebuild(HWND h,bool initial) {
        std::vector<int> next,score;
        if(initial)paths.clear();
        if(!query.empty()) {
            if(paths.empty()) {
                paths.reserve(rows.size());
                for(const auto& row:rows)paths.push_back(fold(wide(row.value("path",""))));
            }
            score.reserve(paths.size());
            for(const auto& name:paths)score.push_back(rank(name));
        }
        checked=eligible=hidden=0;partial=false;
        int withoutPath=0;
        shown.assign(rows.size(),false);
        std::fill(std::begin(counts),std::end(counts),0);
        for(size_t i=0;i<rows.size();++i) {
            const auto& row=rows.at(i);
            bool chosen=localView.chosen(row);
            bool match=true;
            if(open) {
                auto status=row.value("kind","");
                int type=status=="新增"?CF_NEW:status=="删除"?CF_DELETED:status=="冲突"?CF_CONFLICT:CF_MODIFIED;
                int side=row.value("staged",false)?CF_STAGED:CF_WORKTREE;
                int selection=chosen?CF_INCLUDED:CF_EXCLUDED;
                bool name=query.empty() || score[i]!=0;
                bool a=!inclusion || inclusion==selection,b=!kind || kind==type,c=!layer || layer==side;
                if(a && b && c)++withoutPath;
                if(name && b && c)++counts[selection-CF_INCLUDED];
                if(name && a && c)++counts[type-CF_INCLUDED];
                if(name && a && b)++counts[side-CF_INCLUDED];
                match=name && a && b && c;
            }
            if(!match) {if(chosen)++hidden;continue;}
            shown[i]=true;next.push_back(int(i));
            if(localView.selectable(row)) {
                ++eligible;
                if(chosen)++checked;
                if(row.contains("pickedLines"))partial=true;
            }
        }
        // A group partitions the rows. Its counts already include every
        // other condition, so their sum predicts exactly one removal.
        relaxId=relaxCount=0;
        if(next.empty() && groups()+int(!query.empty())>1) {
            auto offer=[&](int id,int n) {
                if(id && n && (!relaxCount || n<relaxCount)){relaxId=id;relaxCount=n;}
            };
            auto total=[&](int first,int last) {
                int n=0;
                for(int id=first;id<=last;++id)n+=counts[id-CF_INCLUDED];
                return n;
            };
            offer(layer,total(CF_STAGED,CF_WORKTREE));
            offer(kind,total(CF_NEW,CF_CONFLICT));
            offer(inclusion,total(CF_INCLUDED,CF_EXCLUDED));
            if(!query.empty())offer(CF_PATH_CLEAR,withoutPath);
        }
        if(relaxId) {
            std::wstring action=relaxId==CF_PATH_CLEAR?L"清空路径":L"移除「"+std::wstring(title(relaxId))+L"」筛选";
            set(h,CF_RELAX,action+L" · 显示 "+displayCount(relaxCount)+L" 项");
        }
        if(!query.empty())
            std::stable_sort(next.begin(),next.end(),[&](int left,int right){return score[left]>score[right];});
        bool changed=initial || next!=indices;
        if(changed) {
            resetMarks();
            send(h,ITEMS,WM_SETREDRAW,FALSE);
            send(h,ITEMS,LB_RESETCONTENT);
            indices=std::move(next);
            for(int index:indices)send(h,ITEMS,LB_ADDSTRING,0,(LPARAM)wide(rows.at(index).value("title","")).c_str());
            send(h,ITEMS,WM_SETREDRAW,TRUE);
        }
        auto count=displayCount(rows.size());
        if(indices.size()!=rows.size())count=L"显示 "+displayCount(indices.size())+L" / "+count;
        else count+=L" 项变更";
        set(h,PICK_ALL,localView.merging()?count+L"   ·   "+displayCount(localView.remaining())+L" 个冲突":count+L"   ·   已勾选 "+displayCount(localView.selection));
        auto categories=caption();
        set(h,CF_OPTIONS,categories.empty()?L"筛选条件":L"筛选条件  "+categories);
        InvalidateRect(GetDlgItem(h,CF_OPTIONS),nullptr,FALSE);
        set(h,CF_REVIEW,L"另有 "+displayCount(hidden)+L" 项将提交    查看已勾选 ›");
        InvalidateRect(GetDlgItem(h,ITEMS),nullptr,FALSE);
        InvalidateRect(GetDlgItem(h,PICK_ALL),nullptr,FALSE);
        return changed;
    }
} changeList;
