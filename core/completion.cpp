#include "completion.hpp"
#include <algorithm>
#include <set>
#include <stdexcept>

namespace mygh {
namespace {
bool boundary(wchar_t c) {
    return std::wstring_view(L" \t\r\n　([（【").find(c)!=std::wstring_view::npos;
}
bool word(wchar_t c) {
    return (c>=L'a' && c<=L'z') || (c>=L'A' && c<=L'Z') || (c>=L'0' && c<=L'9') ||
        c==L'-' || c==L'_' || c==L'+';
}
bool queryChar(wchar_t trigger,wchar_t c) {
    if(word(c))return true;
    if(trigger!=L'#' || c<128 || boundary(c))return false;
    return std::wstring_view(L"、，。；：！？（）【】《》“”‘’…").find(c)==std::wstring_view::npos;
}
template<typename String> String fold(String text) {
    for(auto& c:text)if(c>='A' && c<='Z')c+='a'-'A';
    return text;
}
std::string caption(const Json& row,const char* key) {
    if(!row.contains(key) || !row.at(key).is_string())return {};
    auto value=row.at(key).get<std::string>();
    if(value.size()>4096)return {};
    for(auto& c:value)if(static_cast<unsigned char>(c)<32 || c==127)c=' ';
    return value;
}
}

CommitToken commitToken(std::wstring_view text,size_t caret) {
    if(!caret || caret>text.size())return {};
    size_t start=caret;
    while(start && !boundary(text[start-1])) {
        if(caret-start>64)return {};
        --start;
    }
    if(start==caret)return {};
    auto trigger=text[start];
    if(trigger!=L'#' && trigger!=L'@' && trigger!=L':')return {};
    // Never silently replace the prefix of a word when editing in the middle.
    if(caret<text.size() && (queryChar(trigger,text[caret]) || (trigger==L':' && text[caret]==L':')))return {};
    auto q=text.substr(start+1,caret-start-1);
    for(auto c:q)if(!queryChar(trigger,c))return {};
    return {trigger,start,caret,std::wstring(q)};
}

const std::vector<CommitHint>& commitEmoji() {
    static const std::vector<CommitHint> values={
        {L"+1",L"👍"},{L"tada",L"🎉"},{L"rocket",L"🚀"},{L"bug",L"🐛"},{L"sparkles",L"✨"},
        {L"memo",L"📝"},{L"art",L"🎨"},{L"wrench",L"🔧"},{L"fire",L"🔥"},{L"zap",L"⚡"},
        {L"white_check_mark",L"✅"},{L"warning",L"⚠️"},{L"lock",L"🔒"},{L"construction",L"🚧"},
        {L"package",L"📦"},{L"recycle",L"♻️"},{L"broom",L"🧹"},{L"books",L"📚"},{L"bulb",L"💡"},
        {L"hammer",L"🔨"},{L"test_tube",L"🧪"},{L"mag",L"🔍"},{L"pencil2",L"✏️"},{L"eyes",L"👀"},
        {L"heart",L"❤️"},{L"smile",L"😄"},{L"wave",L"👋"},{L"clap",L"👏"},{L"thinking",L"🤔"},
        {L"laughing",L"😆"},{L"sob",L"😭"},{L"star",L"⭐"},{L"ok_hand",L"👌"},{L"muscle",L"💪"},
        {L"link",L"🔗"},{L"globe_with_meridians",L"🌐"},{L"heavy_plus_sign",L"➕"},{L"heavy_minus_sign",L"➖"},
        {L"boom",L"💥"},{L"rewind",L"⏪"},{L"truck",L"🚚"},{L"computer",L"💻"},{L"iphone",L"📱"},
        {L"thumbsup",L"👍"},{L"-1",L"👎"},{L"heart_eyes",L"😍"},{L"pray",L"🙏"},{L"100",L"💯"}
    };
    return values;
}

std::vector<size_t> rankCommitHints(const std::vector<CommitHint>& items,std::wstring query) {
    query=fold(std::move(query));
    std::vector<std::pair<int,size_t>> ranked;
    for(size_t i=0;i<items.size();++i) {
        auto key=fold(items[i].key);
        int score=query.empty() || key==query?0:key.starts_with(query)?1:key.find(query)!=key.npos?2:
            fold(items[i].label).find(query)!=key.npos?3:4;
        if(score<4)ranked.emplace_back(score,i);
    }
    std::sort(ranked.begin(),ranked.end());
    std::vector<size_t> result;
    for(auto [score,i]:ranked) {
        result.push_back(i);
        if(result.size()==25)break;
    }
    return result;
}

namespace {
bool validId(std::wstring_view id) {
    return !id.empty() && id.front()!=L'0' && id.size()<=10 && id.find_first_not_of(L"0123456789")==id.npos;
}
}

bool validGitHubLogin(std::wstring_view login) {
    return !login.empty() && login.size()<=39 && login.front()!=L'-' && login.back()!=L'-' &&
        login.find(L"--")==login.npos &&
        login.find_first_not_of(L"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-")==login.npos;
}
std::wstring creditAddress(const CommitHint& user) {
    auto& id=user.userId;
    auto& login=user.key;
    if(!validId(id) || !validGitHubLogin(login))return {};
    return id+L"+"+login+L"@users.noreply.github.com";
}

EmailConflict creditConflict(const CommitHint& user,std::wstring_view email) {
    constexpr std::wstring_view domain=L"@users.noreply.github.com";
    if(!validId(user.userId) || !validGitHubLogin(user.key) || email.size()<=domain.size() ||
       email.size()>domain.size()+50 || fold(std::wstring(email.substr(email.size()-domain.size())))!=domain)
        return EmailConflict::none;
    auto address=email.substr(0,email.size()-domain.size());
    auto plus=address.find(L'+');
    if(plus==address.npos)
        return validGitHubLogin(address) && fold(std::wstring(address))!=fold(user.key)?
            EmailConflict::differentLogin:EmailConflict::none;
    // A GitHub rename can change the login while retaining the same ID.
    auto id=address.substr(0,plus);
    return validId(id) && validGitHubLogin(address.substr(plus+1)) && id!=user.userId?
        EmailConflict::differentId:EmailConflict::none;
}

Json mentionQuery(const std::string& repo) {
    if(githubRepository(repo)!=repo)throw std::runtime_error("仓库名称无效");
    auto slash=repo.find('/');
    return {{"query","query CommitMentions($owner:String!,$name:String!){repository(owner:$owner,name:$name){"
        "mentionableUsers(first:100){nodes{login name databaseId}}}}"},
        {"variables",{{"owner",repo.substr(0,slash)},{"name",repo.substr(slash+1)}}}};
}

Json coauthorQuery(const std::string& login) {
    if(login.size()>39 || !validGitHubLogin(std::wstring(login.begin(),login.end())))
        throw std::runtime_error("请输入完整的 GitHub 用户名");
    return {{"query","query CommitCoauthor($login:String!){viewer{databaseId} user(login:$login){login name databaseId}}"},
            {"variables",{{"login",login}}}};
}

Json coauthorResult(const Json& response,const std::string& login,const std::string& accountId) {
    auto userId=[](const Json& row) {
        const auto& id=row.at("databaseId");
        if(!id.is_number_integer() || id<=0 || id>2147483647)
            throw std::runtime_error("无法核对 GitHub 用户 ID");
        return id.dump();
    };
    const auto& data=response.at("data");
    if(userId(data.at("viewer"))!=accountId)throw std::runtime_error("请重新验证当前账号");
    const auto& user=data.at("user");
    if(response.contains("errors")) {
        const auto& errors=response.at("errors");
        if(!user.is_null() || !errors.is_array() || errors.size()!=1 ||
           errors[0].value("type","")!="NOT_FOUND" || errors[0].at("path")!=Json::array({"user"}))
            throw std::runtime_error("无法查找共同作者");
    }
    if(user.is_null())return {{"items",Json::array()}};
    auto key=user.at("login").get<std::string>();
    if(fold(key)!=fold(login))throw std::runtime_error("返回的用户名不匹配");
    auto id=userId(user);
    if(id==accountId)return {{"items",Json::array()}};
    return {{"items",Json::array({{{"key",key},{"label",caption(user,"name")},{"userId",id}}})}};
}

Json commitReferences(const Json& response,bool users,const std::string& self) {
    if(users && response.contains("errors"))throw std::runtime_error("无法读取可提及的用户");
    const auto& rows=users?response.at("data").at("repository").at("mentionableUsers").at("nodes"):response;
    if(!rows.is_array() || rows.size()>100)throw std::runtime_error("提交候选列表无效");
    std::set<std::string> seen;
    auto items=Json::array();
    for(const auto& row:rows) {
        if(!row.is_object())continue;
        if(users) {
            auto login=row.value("login","");
            if(login.empty() || login.size()>39 || login.front()=='-' || login.back()=='-' ||
               login.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-")!=login.npos ||
               fold(login)==fold(self) || !seen.insert(fold(login)).second)continue;
            Json user={{"key",login},{"label",caption(row,"name")}};
            // Missing database IDs do not prevent @mentions, but are not
            // enough to suggest an ID-based GitHub commit address.
            if(row.contains("databaseId") && row.at("databaseId").is_number_integer()) {
                auto id=row.at("databaseId").get<int64_t>();
                if(id>0 && id<=2147483647)user["userId"]=std::to_string(id);
            }
            items.push_back(std::move(user));
        } else {
            if(!row.contains("number") || !row.at("number").is_number_integer())continue;
            auto n=row.at("number").get<int64_t>();
            auto title=caption(row,"title");
            if(n<=0 || n>2147483647 || title.empty() || !seen.insert(std::to_string(n)).second)continue;
            items.push_back({{"key",std::to_string(n)},{"label",title},
                {"pull",row.contains("pull_request") && row.at("pull_request").is_object()}});
        }
    }
    return {{"items",std::move(items)}};
}
}
