std::wstring menuText(std::wstring name);

// Directory history belongs to the account opening the repository, which
// can differ from both the active account and the first commit's author.
struct RepositoryLocations {
    int owner=-2;
    std::vector<std::string> recent;
    std::wstring documents;
    RepositoryLocations() {
        PWSTR path=nullptr;
        if(SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Documents,KF_FLAG_DONT_VERIFY,nullptr,&path)))
            documents=path;
        CoTaskMemFree(path);
    }
    void load(int index) {
        owner=index;recent.clear();
        if(index==selected)recent=repoLibrary.locations;
        else try {recent=repositories::Library::read(recentFolder(),profileId(index)).locations;}
        catch(const std::exception&) {} // Never fall back to another account's history.
    }
    std::wstring initial() const {return recent.empty()?documents:wide(recent.front());}
    std::wstring choose(HWND h) const {
        auto menu=CreatePopupMenu();
        for(size_t i=0;i<recent.size();++i)
            AppendMenuW(menu,MF_STRING,i+1,menuText(wide(recent[i])).c_str());
        if(!recent.empty())AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
        AppendMenuW(menu,MF_STRING|(documents.empty()?MF_GRAYED:0),recent.size()+1,L"文档");
        int choice=popup(h,REPO_RECENT,menu);
        if(choice<=0)return {};
        return size_t(choice)<=recent.size()?wide(recent[choice-1]):documents;
    }
};
struct RepositorySuggestion {
    std::filesystem::path target;
    void show(HWND h,const std::string& alternative={}) {
        target=std::filesystem::u8path(alternative);
        auto button=GetDlgItem(h,REPO_ALTERNATIVE);
        if(!target.empty())set(h,REPO_ALTERNATIVE,L"改用 "+target.filename().wstring());
        if(GetDlgItem(h,REPO_NAME))ShowWindow(GetDlgItem(h,INFO),target.empty()?SW_SHOWNA:SW_HIDE);
        ShowWindow(button,target.empty()?SW_HIDE:SW_SHOWNA);
    }
};
