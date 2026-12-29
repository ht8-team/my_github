#include "history.hpp"
#include <git2/message.h>
#include <string_view>
#include <map>

namespace mygh::gitdetail {
namespace {
std::string_view trim(std::string_view text) {
    auto first=text.find_first_not_of(" \t\r");
    if(first==text.npos)return {};
    return text.substr(first,text.find_last_not_of(" \t\r")-first+1);
}
bool coauthor(std::string_view key) {
    constexpr std::string_view wanted="co-authored-by";
    if(key.size()!=wanted.size())return false;
    for(size_t i=0;i<key.size();++i) {
        char c=key[i];
        if(c>='A' && c<='Z')c=char(c+'a'-'A');
        if(c!=wanted[i])return false;
    }
    return true;
}
bool clean(std::string_view field) {
    if(field.empty())return false;
    for(unsigned char c:field)if(c<32 || c==127 || c=='<' || c=='>')return false;
    return true;
}
struct Trailers {
    git_message_trailer_array values{};
    ~Trailers(){git_message_trailer_array_free(&values);}
};
}
// Local history only. Do not infer GitHub accounts or look up email addresses.
// Use the author first and fold a matching committer into the existing entry.
void readAttribution(Json& row,const git_commit* commit,bool github) {
    auto author=git_commit_author(commit),committer=git_commit_committer(commit);
    auto& people=row["people"];
    people=Json::array();
    std::map<std::pair<std::string,std::string>,size_t> identities;
    auto add=[&](std::string_view name,std::string_view email,const char* role) {
        if(name.size()>512 || email.size()>512){row["partialPeople"]=true;return;}
        auto [it,inserted]=identities.try_emplace(std::make_pair(std::string(name),std::string(email)),people.size());
        if(inserted)people.push_back({{"name",it->first.first},{"email",it->first.second}});
        people.at(it->second)[role]=true;
    };
    add(author->name,author->email,"author");
    row["authoredAt"]=author->when.time;
    auto raw=git_commit_message_raw(commit);
    if(raw && std::string_view(raw).size()<=256*1024) {
        Trailers trailers;
        if(git_message_trailers(&trailers.values,raw)<0)row["partialPeople"]=true;
        else for(size_t i=0;i<trailers.values.count;++i) {
            const auto& trailer=trailers.values.trailers[i];
            if(!trailer.key || !trailer.value || !coauthor(trailer.key))continue;
            auto identity=trim(trailer.value);
            auto left=identity.find('<');
            if(left==identity.npos || !identity.ends_with('>'))continue;
            auto name=trim(identity.substr(0,left)),email=identity.substr(left+1,identity.size()-left-2);
            auto at=email.find('@');
            if(!clean(name) || !clean(email) || at==0 || at==email.npos || at+1==email.size() ||
               email.find('@',at+1)!=email.npos || email.find(' ')!=email.npos)continue;
            if(people.size()>=65){row["partialPeople"]=true;break;}
            add(name,email,"coauthor");
        }
    } else if(raw)row["partialPeople"]=true;
    if(github && std::string_view(committer->name)=="GitHub" && std::string_view(committer->email)=="noreply@github.com")
        row["webCommitter"]=true;
    else add(committer->name,committer->email,"committer");
}
}
