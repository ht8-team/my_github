#include "completion.hpp"
#include "commit_spelling.hpp"
#include "edit_history.hpp"
#include <iostream>
using namespace mygh;
static bool editHistory() {
    EditHistory history;
    using State=EditHistory::State;
    using Kind=EditHistory::Kind;
    State current;
    auto edit=[&](State next,Kind kind,uint64_t time) {
        history.record(current,next,kind,time);current=std::move(next);
    };
    auto step=[&](bool redo) {
        return history.move(redo,current.text,[&](const State& next){current=next;return true;});
    };
    edit({L"a",1,1},Kind::typing,100);edit({L"ab",2,2},Kind::typing,140);
    edit({L"abc",3,3},Kind::typing,1200);
    if(!step(false) || current.text!=L"ab" || !step(false) || !current.text.empty() ||
        step(false) || !step(true) || current.last!=2)return false;
    current.first=0;
    edit({L"新",1,1},Kind::single,1500);
    if(step(true) || !step(false) || current!=State{L"ab",0,2} || !step(true))return false;
    edit({L"新词",2,2},Kind::typing,1600);history.separate();
    edit({L"新词组",3,3},Kind::typing,1650);
    if(!step(false) || current.text!=L"新词")return false;
    current.text=L"another branch";
    if(step(false) || step(true) || history.can(false))return false;
    for(int i=0;i<110;++i)edit({std::to_wstring(i)},Kind::single,i);
    for(size_t i=0;i<EditHistory::limit;++i)if(!step(false))return false;
    if(step(false) || current.text!=L"9")return false;
    history.clear();
    for(int i=0;i<20;++i)edit({std::wstring(65535,wchar_t(L'a'+i))},Kind::single,i);
    int count=0;
    while(step(false))++count;
    if(count!=16 || !step(true))return false;
    return !history.move(false,current.text,[](const State&){return false;}) &&
        !history.can(true) && !history.can(false);
}
int main() {
    if(!editHistory())return 34;
    std::wstring draft=L"修复😀Mispell，word.\r\nDon't touch file.cpp fooBar UI HTTP v2026 foo_bar "
        L"@octo-lab #123 :rocket: https://example.com/?search=privacy a@b.org /path/docs "
        L"[more](hidden) `inline code` ```cpp\r\nignored\r\n``` Done";
    auto words=spelling::words(draft);
    std::vector<std::wstring> seen;
    for(auto& word:words) {
        if(!word.matches(draft) || word.start!=draft.find(word.value))return 18;
        seen.push_back(word.value);
    }
    if(seen!=std::vector<std::wstring>{L"Mispell",L"word",L"Don't",L"touch",L"more",L"Done"})return 19;
    if(spelling::Word{size_t(-1),L"word"}.matches(draft) || !spelling::suggestion(L"misspell") ||
        spelling::suggestion(L"new\r\nline") || spelling::suggestion(L"tab\tkey") ||
        spelling::suggestion(std::wstring(65,L'a')))return 20;
    std::wstring large;
    for(int i=0;i<300;++i)large+=L"word ";
    if(spelling::words(large).size()!=256 || !spelling::words(std::wstring(2000,L'a')).empty())return 21;
    spelling::Dictionary known={"don't","mygithub"};
    std::wstring custom=L"😀Mygithub don't Don't suspect mygithub";
    auto remaining=spelling::words(custom,known);
    if(remaining.size()!=1 || remaining[0].start!=custom.find(L"suspect") || !remaining[0].matches(custom) ||
       spelling::wordKey(L"DON'T")!="don't" || spelling::wordKey(L"GitHub")!="github")return 30;
    for(auto word:{L"",L"hi",L"'word",L"word'",L"app.exe",L"two words",L"公式",L"key/value",L"abc\n",L"abc123"})
        if(!spelling::wordKey(word).empty())return 31;
    if(!spelling::validKey(std::string(48,'a')) || spelling::validKey(std::string(49,'a')) ||
       spelling::validKey("Initial") || spelling::validKey(std::string("abc\0def",7)))return 32;
    auto last=spelling::words(large+L"unknown",{"word"});
    if(last.size()!=1 || last[0].start!=large.size())return 33;
    auto token=[](std::wstring_view s){return commitToken(s,s.size());};
    if(token(L"修复 #导航").query!=L"导航" || token(L"fix\n@octo-lab").trigger!=L'@' ||
       token(L"（:rocket").query!=L"rocket" || token(L"#").trigger!=L'#')return 1;
    for(auto s:{L"mail@example",L"https://github.com",L"C#",L"owner/repo#12",L"abc:42",L":rocket:",L"@foo.bar",L"##",L"@ x"})
        if(token(s).trigger)return 2;
    if(commitToken(L"fix #12",6).trigger || commitToken(L"#a",4).trigger || token(L"#"+std::wstring(65,L'a')).trigger)return 3;
    if(commitToken(L"#导航",2).trigger || token(L"#导航，").trigger ||
       commitToken(L"#导航，已修复",3).query!=L"导航")return 12;
    auto middle=commitToken(L"fix #12, now",7);
    if(middle.start!=4 || middle.end!=7 || middle.query!=L"12")return 4;
    std::vector<CommitHint> items={{L"111",L"UI"},{L"31",L"Fix"},{L"9",L"导航 1"},{L"1",L"One"}};
    if(rankCommitHints(items,L"1")!=std::vector<size_t>{3,0,1,2} ||
       rankCommitHints(items,L"导航")!=std::vector<size_t>{2} || rankCommitHints(items,L"uI")!=std::vector<size_t>{0})return 5;
    auto& emoji=commitEmoji();
    if(rankCommitHints(emoji,L"").size()!=25 || emoji.at(rankCommitHints(emoji,L"ROCKET").at(0)).label!=L"🚀")return 6;
    auto query=mentionQuery("owner/project");
    auto exact=coauthorQuery("guest-1");
    if(exact.at("variables")!=Json{{"login","guest-1"}} || exact.at("query").get<std::string>().find("guest-1")!=std::string::npos)return 22;
    for(auto bad:{"","@guest","invalid--name","a/b","a b","-login","a@b.org","用户"}) {
        try {coauthorQuery(bad);return 23;}catch(const std::runtime_error&){}
    }
    auto person=Json::parse(R"({"data":{"viewer":{"databaseId":8},"user":{"login":"Guest-1","name":null,"databaseId":42,"email":"secret"}}})");
    auto found=coauthorResult(person,"guest-1","8").at("items");
    if(found!=Json::array({{{"key","Guest-1"},{"label",""},{"userId","42"}}}))return 24;
    auto rejects=[&](const Json& response,const std::string& login,const std::string& account) {
        try {coauthorResult(response,login,account);return false;}catch(const std::exception&){return true;}
    };
    if(!rejects(person,"guest-2","8") || !rejects(person,"guest-1","9"))return 25;
    auto& target=person["data"]["user"];
    target["databaseId"]=8;
    if(!coauthorResult(person,"guest-1","8").at("items").empty())return 26;
    for(auto id:Json::array({0,-1,"42",nullptr,3.2,2147483648LL})) {
        target["databaseId"]=id;
        if(!rejects(person,"guest-1","8"))return 27;
    }
    target=nullptr;
    person["errors"]=Json::array({{{"type","NOT_FOUND"},{"path",Json::array({"user"})}}});
    if(!coauthorResult(person,"guest-1","8").at("items").empty())return 28;
    person["errors"][0]["type"]="FORBIDDEN";
    if(!rejects(person,"guest-1","8"))return 29;
    if(query.at("variables")!=Json{{"owner","owner"},{"name","project"}} || query.at("query").get<std::string>().find("owner/project")!=std::string::npos)return 7;
    auto people=Json::parse(R"({"data":{"repository":{"mentionableUsers":{"nodes":[
        null,{"login":"self"},{"login":"sam","name":"Sam\nLee","email":"hidden","databaseId":12345},{"login":"SAM"},
        {"login":"not a user"},{"login":"@other"},{"login":"lin","name":null,"databaseId":-1}]}}}})");
    auto result=commitReferences(people,true,"Self").at("items");
    if(result.size()!=2 || result[0]["label"]!="Sam Lee" || result[1]["label"]!="" || result.dump().find("hidden")!=std::string::npos)return 8;
    if(result[0].value("userId","")!="12345" || result[1].contains("userId") ||
       creditAddress({L"sam",L"Sam",false,L"12345"})!=L"12345+sam@users.noreply.github.com")return 13;
    for(auto id:{L"",L"0",L"001",L"-4",L"a",L"1@host"})
        if(!creditAddress({L"lin",L"",false,id}).empty())return 14;
    if(!creditAddress({L"sam\nLee",L"",false,L"5"}).empty())return 15;
    const CommitHint profile{L"lin-demo",L"",false,L"101"};
    for(auto email:{L"lin@example.com",L"LIN-DEMO@Users.NoReply.GitHub.Com",L"101+old-login@users.noreply.github.com",
                    L"102+sam@users.noreply.github.com.evil",L"0102+sam@users.noreply.github.com",L"sam@github.com",
                    L"102+@users.noreply.github.com",L"102+sam+extra@users.noreply.github.com",L"bad--name@users.noreply.github.com",
                    L"sam@@users.noreply.github.com",L"",L"@users.noreply.github.com"})
        if(creditConflict(profile,email)!=EmailConflict::none)return 16;
    if(creditConflict(profile,L"102+lin-demo@users.noreply.github.com")!=EmailConflict::differentId ||
       creditConflict(profile,L"102+sam@USERS.NOREPLY.GITHUB.COM")!=EmailConflict::differentId ||
       creditConflict(profile,L"sam@users.noreply.github.com")!=EmailConflict::differentLogin ||
       creditConflict({},L"102+sam@users.noreply.github.com")!=EmailConflict::none ||
       creditConflict({L"invalid login",L"",false,L"101"},L"sam@users.noreply.github.com")!=EmailConflict::none)return 17;
    people["errors"]=Json::array({{{"message","denied"}}});
    try {commitReferences(people,true,"");return 9;}catch(const std::runtime_error&){}
    auto issues=Json::parse(R"([{"number":42,"title":"one","body":"hidden"},{"number":42,"title":"duplicate"},
        {"number":-2,"title":"invalid"},{"number":4,"title":"two","pull_request":{}},{"number":0,"title":"invalid"}])");
    result=commitReferences(issues,false,"").at("items");
    if(result.size()!=2 || result[0]["key"]!="42" || result[0]["pull"]!=false || result[1]["pull"]!=true ||
       result.dump().find("hidden")!=std::string::npos)return 10;
    for(auto op:{"commitIssues","commitMentions"}) {
        if(execute(Json::object(),{{"op",op},{"repo","o/r"}}).value("ok",true) ||
           execute({{"id","1"}},{{"op",op},{"repo","o/r?draft"}}).value("ok",true))return 11;
    }
}
