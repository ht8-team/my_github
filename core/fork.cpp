#include "fork.hpp"
#include "local.hpp"

namespace mygh {
namespace {
std::string lower(std::string value) {
    for(auto& c:value)if(c>='A' && c<='Z')c+='a'-'A';
    return value;
}
bool identifier(const std::string& id) {
    return !id.empty() && id.size()<=20 && id.front()!='0' && id.find_first_not_of("0123456789")==id.npos;
}
std::string qualified(std::string repo,const std::string& branch) {
    repo.at(repo.find('/'))=':';
    return repo+":"+encode(branch);
}
}

void checkParent(const std::string& origin,const Json& parent) {
    auto repo=parent.value("repo",""),branch=parent.value("branch","");
    auto id=parent.value("id",""),source=parent.value("originId","");
    if(parent.size()!=4 || githubRepository(origin)!=origin || githubRepository(repo)!=repo ||
       lower(repo)==lower(origin) || !identifier(id) || !identifier(source) || id==source ||
       branch.size()>1024 || !validBranchName(branch))
        throw std::runtime_error("上游仓库或默认分支无效，请重新检查 Fork");
}

Json forkParent(const std::string& origin,const Json& metadata) {
    auto name=metadata.value("full_name","");
    if(githubRepository(origin)!=origin || lower(origin)!=lower(name))
        throw std::runtime_error("远程仓库已变化，请先核对 origin");
    if(!metadata.at("fork").get<bool>())return nullptr;
    const auto& parent=metadata.at("parent");
    Json result={{"repo",parent.at("full_name")},{"branch",parent.at("default_branch")},
                 {"id",parent.at("id").dump()},{"originId",metadata.at("id").dump()}};
    checkParent(origin,result);
    return result;
}

std::string parentBaseRef(const std::string& origin,const Json& parent) {
    checkParent(origin,parent);
    return "refs/mygithub/parents/"+parent.value("originId","")+"-"+parent.value("id","")+
        "/heads/"+parent.value("branch","");
}

std::string parentPullUrl(const std::string& origin,const Json& parent,const std::string& branch) {
    checkParent(origin,parent);
    if(!validBranchName(branch))throw std::runtime_error("请选择有效的本地分支");
    return "https://github.com/"+origin+"/pull/new/"+qualified(parent.value("repo",""),parent.value("branch",""))+
        "..."+qualified(origin,branch);
}
}
