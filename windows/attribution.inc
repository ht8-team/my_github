// All display data comes from the immutable commit, never from the active
// GitHub account. Keep fallback rows usable while switching repositories.
const Json& commitPeople(const Json& row) {
    static const Json empty=Json::array();
    auto it=row.find("people");
    return it!=row.end() && it->is_array()?*it:empty;
}
std::wstring personName(const Json& person) {
    auto name=wide(person.value("name",""));
    return name.empty()?wide(person.value("email","")):name;
}
std::wstring personIdentity(const Json& person) {
    auto name=personName(person),email=wide(person.value("email",""));
    return email.empty() || email==name?name:name+L" <"+email+L">";
}
std::wstring personRole(const Json& person) {
    bool author=person.value("author",false),coauthor=person.value("coauthor",false);
    std::wstring role=author?L"作者":coauthor?L"共同作者":L"";
    if(person.value("committer",false))role+=role.empty()?L"提交者":L" · 提交者";
    return role;
}
std::wstring creditCaption(const Json& row) {
    const auto& people=commitPeople(row);
    if(people.empty())return wide(row.value("author",""));
    if(row.value("partialPeople",false))return displayCount(people.size())+L"+ 人";
    if(people.size()==1)return personName(people.front());
    if(people.size()==2)return personName(people.front())+L"、"+personName(people.back());
    return displayCount(people.size())+L" 人";
}
std::wstring creditTip(const Json& row) {
    const auto& people=commitPeople(row);
    if(people.empty())return wide(row.value("author",""));
    std::wstring text;
    for(size_t i=0;i<people.size() && i<6;++i) {
        if(i)text+=L"\r\n";
        text+=personRole(people.at(i))+L"    "+personName(people.at(i));
    }
    if(people.size()>6)text+=L"\r\n另有 "+displayCount(people.size()-6)+L" 人";
    if(row.value("webCommitter",false))text+=L"\r\n提交者    GitHub 网页";
    if(row.contains("authoredAt") && row.at("authoredAt")!=row.at("time"))
        text+=L"\r\n创作时间    "+commitTime(Json{{"time",row.at("authoredAt")}});
    if(row.value("partialPeople",false))text+=L"\r\n部分署名未显示";
    return text;
}
std::wstring creditDetails(const Json& row,const std::string& email) {
    std::wstring text=L"作者    "+wide(row.value("author",""))+L" <"+wide(email)+L">";
    for(const auto& person:commitPeople(row)) {
        if(person.value("author",false))continue;
        if(person.value("coauthor",false))text+=L"\r共同作者    "+personIdentity(person);
        if(person.value("committer",false))text+=L"\r提交者    "+personIdentity(person);
    }
    if(row.value("webCommitter",false))text+=L"\r提交者    GitHub <noreply@github.com>";
    if(row.value("partialPeople",false))text+=L"\r部分署名未显示，请核对原始提交。";
    if(row.contains("authoredAt") && row.at("authoredAt")!=row.at("time"))
        text+=L"\r创作时间    "+commitTime(Json{{"time",row.at("authoredAt")}});
    text+=L"\r提交时间    "+commitTime(row)+L"\r提交 ID    "+wide(row.value("sha",""));
    const auto& meta=localView.summary;
    if(meta.sha==row.value("sha","") && meta.totals.is_object()) {
        auto added=meta.totals.value("added",0ULL),removed=meta.totals.value("removed",0ULL);
        if(added || removed)text+=L"\r变更    新增 "+displayCount(added)+L" 行    删除 "+displayCount(removed)+L" 行";
    }
    if(auto tags=localView.commitTags(row)) {
        size_t length=0,shown=0;
        for(const auto& tag:*tags) {
            auto name=wide(tag.value("name",""));
            if(shown>=24 || length+name.size()>2048)break;
            text+=L"\r标签    "+name;
            ++shown;length+=name.size();
        }
        if(shown<tags->size())text+=L"\r另有 "+displayCount(tags->size()-shown)+L" 个标签，点击标签查看";
    }
    return text;
}
