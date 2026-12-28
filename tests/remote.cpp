#include "remote.hpp"
#include "local.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
using namespace mygh;
namespace fs=std::filesystem;
int main(int argc,char** argv) {
    if(githubRepository("https://github.com/octo/example.git")!="octo/example")return 1;
    for(auto bad:{"https://github.com.evil.test/x/y","http://github.com/a/b","https://user@github.com/a/b",
        "git@github.com:a/b","a/..","a/b?token=foo","a/b/c","a/b#frag","a/b\\c","a/.","../repo"}) {
        try {githubRepository(bad);return 2;}catch(const std::runtime_error&){}
    }
    Transfer cancel;cancel.cancel=true;
    if(remote("unused",{},{{"op","clone"},{"repo","octo/example"}},cancel).value("ok",true))return 3;
    if(argc==1)return 0;
    if(argc!=5)return 4;
    auto profile=[&](int i) {
        return Json{{"mode",i==1?"http":"socks5"},{"host","127.0.0.1"},{"port",std::stoi(argv[i])},
            {"id",std::to_string(i)},{"token","test"+std::to_string(i)}};
    };
    std::string a=std::string(argv[4])+"/alice",b=std::string(argv[4])+"/bob";
    auto status=[](const std::string& path){return local(path,{{"op","changes"}});};
    auto run=[&](const std::string& path,std::string op,bool ok=true,Json extra=Json::object()) {
        auto p=profile(path==a?1:2);
        Json q={{"op",op},{"repo","example/testing"},{"confirmedId",p.at("id")}};
        if(op!="clone")q["version"]=status(path).at("version");
        q.update(extra);
        Transfer progress;
        auto r=remote(path,p,q,progress,argv[3]);
        if(r.value("ok",false)!=ok || (ok && !progress.bytes)) {
            std::cerr<<path<<" "<<op<<" "<<r.dump()<<std::endl;
            throw std::runtime_error("unexpected transport result");
        }
    };
    auto commit=[&](const std::string& path,std::string content) {
        std::ofstream(fs::path(path)/"test.txt")<<content<<"\n";
        auto result=local(path,{{"op","commit"},{"message",content},{"version",status(path).at("version")},
            {"author","Fixture"},{"email","fixture@example.invalid"},{"files",Json::array({{{"path","test.txt"},{"staged",false}}})}});
        if(!result.value("ok",false))throw std::runtime_error(result.dump());
    };
    run(a,"clone");run(b,"clone");run(a,"clone",false);
    run(a,"fetch",false,{{"repo","other/project"}});
    run(a,"push",false,{{"confirmedId","2"}});
    auto original=status(a).at("version");
    commit(a,"first");run(a,"push",false,{{"version",original}});
    if(status(a).at("origin").value("ahead",0)!=1)return 5;
    run(a,"push");
    if(status(a).at("origin").value("ahead",-1)!=0)return 6;
    std::ofstream(fs::path(a)/".git"/"config",std::ios::app)
        <<"\n[user]\n\tname = Fixture\n\temail = fixture@example.invalid\n[tag]\n\tgpgSign = false\n";
    auto tag=[&](const std::string& path,const std::string& name,const std::string& message="") {
        auto version=status(path).at("version");
        auto r=local(path,{{"op","createTag"},{"name",name},{"message",message},{"sha",version.at("head")},{"version",version},{"confirmed",true}});
        if(!r.value("ok",false))throw std::runtime_error(r.dump());
        auto request=r.at("tag");request["confirmed"]=true;return request;
    };
    auto release=tag(a,"release/v1","First stable release");
    auto stale=release;stale["target"]=original.at("head");run(a,"pushTag",false,stale);
    stale=release;stale["confirmed"]=false;run(a,"pushTag",false,stale);
    stale=release;stale["confirmedId"]="2";run(a,"pushTag",false,stale);
    run(a,"pushTag",true,release);
    auto previous=tag(b,"old-tip");
    run(b,"pushTag",true,previous);
    run(a,"pushTag",false,tag(a,"old-tip"));
    run(b,"pushTag",false,tag(b,"release/v1"));
    run(a,"pushTag",false,tag(a,"protected"));
    run(b,"fetch");
    if(status(b).at("origin").value("behind",0)!=1)return 7;
    std::ofstream(b+"/local.txt")<<"keep";
    run(b,"pull",false);fs::remove(b+"/local.txt");
    run(b,"pull");
    if(status(a).at("version").at("head")!=status(b).at("version").at("head") ||
       !status(b).at("rows").empty())return 8;
    commit(a,"second");commit(b,"diverged");run(a,"push");
    auto saved=status(b).at("version").at("head");
    run(b,"push",false);run(b,"pull",false);
    if(status(b).at("version").at("head")!=saved || !status(b).at("rows").empty())return 9;
    if(!local(a,{{"op","createBranch"},{"version",status(a).at("version")},{"target","feature/topic"}}).at("ok"))return 10;
    run(a,"push");
    if(status(a).at("origin").value("ahead",-1)!=0)return 11;
    run(b,"fetch");
    auto state=status(b);
    if(state.at("remoteBranches").size()!=1 || state.at("remoteBranches").at(0).at("name")!="feature/topic")return 12;
    Json checkout={{"op","checkout"},{"target","feature/topic"},{"version",state.at("version")},{"remoteTip","obsolete"}};
    if(local(b,checkout).at("ok"))return 13;
    checkout["remoteTip"]=state.at("remoteBranches").at(0).at("tip");
    if(!local(b,checkout).at("ok") || status(b).at("version").at("branch")!="feature/topic" ||
       !status(b).at("remoteBranches").empty() || !status(b).at("rows").empty())return 14;
    if(!local(b,{{"op","createBranch"},{"version",status(b).at("version")},{"target","protected"}}).at("ok"))return 15;
    run(b,"push",false);
    return 0;
}
