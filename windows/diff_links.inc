// Bind a patch to immutable tree objects. Publication is established by
// the owning window, independently of the local diff worker.
struct LineSource {
    std::string repo,tip,path,base,oldPath;
    bool after=false;
} lineSource;
void bindLines(const Json& data,const std::string& repo,const std::string& tip) {
    lineSource={};
    if(repo.empty() || tip.empty() || !data.contains("lineSource"))return;
    const auto& source=data.at("lineSource");
    if(source.value("tip","")!=tip)return;
    lineSource={repo,tip,source.value("path",""),source.value("base",""),
                source.value("oldPath",""),source.value("after",false)};
}
bool currentSource(HWND h) const;
struct LineLink {
    std::string url;
    bool before=false;
    int first=0,last=0;
    std::wstring caption() const {
        auto range=std::to_wstring(first);
        if(first!=last)range+=L"–"+std::to_wstring(last);
        return std::wstring(before?L"修改前":L"修改后")+L"第 "+range+L" 行";
    }
};
LineLink lineLink(int row,bool right) const {
    if(lineSource.repo.empty() || textDrag || lineDrag.active())return {};
    int end=row;
    if(hasTextSelection()) {
        auto [a,b]=std::minmax(textStart,textEnd);
        row=a.row;end=b.row;right=textRight;
        // A selection ending at column zero excludes the next line.
        if(end>row && !b.column)--end;
    }
    if(row<0 || end<row || size_t(end)>=display.size())return {};
    int oldFirst=0,oldLast=0,newFirst=0,newLast=0;
    bool oldSide=!split() || !right,newSide=!split() || right;
    auto extend=[](int n,int& first,int& last) {
        if(n<1 || (last && n-1!=last))return false;
        if(!first)first=n;
        last=n;return true;
    };
    for(;row<=end;++row) {
        int index=logical(row,right);
        if(index<0)continue; // Empty alignment cell opposite an insertion or deletion.
        if(codeLine(row,right)<0)return {}; // Fold, hunk header or metadata.
        const auto& line=lines[index];
        oldSide=oldSide && extend(line.oldLine,oldFirst,oldLast);
        newSide=newSide && extend(line.newLine,newFirst,newLast);
        if(!oldSide && !newSide)return {};
    }
    const auto& s=lineSource;
    if(newSide && newFirst && s.after)
        return {mygh::snapshotLines(s.repo,s.tip,s.path,newFirst,newLast),false,newFirst,newLast};
    if(oldSide && oldFirst)
        return {mygh::snapshotLines(s.repo,s.base,s.oldPath,oldFirst,oldLast),true,oldFirst,oldLast};
    return {};
}
void copyLineLink(HWND h,int row,bool right,const std::string& expected) const {
    if(!currentSource(h))return;
    auto link=lineLink(row,right);
    if(link.url!=expected)return;
    auto status=independent?INFO:STATUS;
    if(link.url.empty()) {
        set(h,status,L"请在同一版本中选择连续代码行，避开折叠区和差异标题");return;
    }
    if(Reader::copyUnicode(h,wide(link.url)))set(h,status,L"已复制 GitHub 链接 · "+link.caption());
    else set(h,status,L"无法写入剪贴板");
}
