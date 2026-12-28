#include "local.hpp"
#include "git_handles.hpp"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>

using namespace mygh;
using namespace mygh::gitdetail;
namespace fs=std::filesystem;

int main() {
    auto folder=fs::temp_directory_path()/("mygh-rebase-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directories(folder);
    struct Cleanup {
        fs::path path;
        ~Cleanup(){std::error_code ec;fs::remove_all(path,ec);}
    } cleanup{folder};
    auto call=[&](Json q,bool ok=true) {
        auto result=local(folder.string(),q);
        if(result.value("ok",false)!=ok) {
            std::cerr<<q.dump()<<" returned "<<result.dump()<<std::endl;
            throw std::runtime_error("unexpected rebase result");
        }
        return result;
    };
    auto status=[&]{return call({{"op","changes"}});};
    auto version=[&]{return status().at("version");};
    auto action=[&](const char* op,Json q) {
        q["op"]=op;q["version"]=version();return call(q);
    };
    call({{"op","init"}});
    Handle<git_repository,git_repository_free> repo;
    check(git_repository_open(repo.out(),folder.string().c_str()));
    Handle<git_config,git_config_free> config;
    check(git_repository_config(config.out(),repo));
    check(git_config_set_bool(config,"core.logallrefupdates",1));
    check(git_config_set_bool(config,"commit.gpgsign",0));
    check(git_config_set_bool(config,"core.autocrlf",0));
    auto commit=[&](const char* file,std::string value,const char* author) {
        std::ofstream(folder/file,std::ios::binary)<<value<<"\n";
        action("stage",{{"path",file}});
        return action("commit",{{"message",value+"\n\nnotes"},{"author",author},{"email","a@example.invalid"}}).value("commit","");
    };
    auto ref=[&](const char* name,const std::string& sha) {
        git_oid id{};check(git_oid_fromstr(&id,sha.c_str()));
        Ref r;check(git_reference_create(r.out(),repo,name,&id,1,nullptr));
    };
    auto objects=[&] {
        std::set<std::string> keys;
        Handle<git_odb,git_odb_free> db;
        check(git_repository_odb(db.out(),repo));
        check(git_odb_foreach(db,[](const git_oid* id,void* data) {
            static_cast<std::set<std::string>*>(data)->insert(oid(id));return 0;
        },&keys));
        return keys;
    };
    auto preview=[&](const char* name,bool remote=false) {
        return Json{{"op","rebasePreview"},{"version",version()},{"target",name},{"remote",remote}};
    };
    auto confirm=[](Json q,const Json& plan) {
        q.update({{"op","rebase"},{"confirmed",true},{"targetHead",plan.at("targetHead")},{"review",plan.at("review")},
            {"author","Reviewer"},{"email","review@example.invalid"}});
        return q;
    };
    auto undo=[&](Json result) {
        result.update({{"op","undoRebase"},{"version",version()},{"confirmed",true}});
        return result;
    };
    auto base=commit("shared","root","Base");
    action("createBranch",{{"target","upstream"}});
    auto extra=commit("new","upstream","Chris");
    auto onto=commit("shared","other","Chris");
    ref("refs/remotes/origin/main",onto);
    action("checkout",{{"target","main"}});
    auto ff=preview("origin/main",true);
    auto plan=call(ff);
    if(plan.at("mode")!="fastForward" || plan.at("commits")!=2)return 1;
    auto advance=confirm(ff,plan),bad=advance;
    bad["review"]["targetHead"]=base;call(bad,false);
    auto advanced=call(advance);
    if(version().at("head")!=onto || !fs::exists(folder/"new") || !status().at("rows").empty())return 2;
    if(call(preview("upstream")).at("mode")!="current")return 3;
    call(undo(advanced));
    if(version().at("head")!=base || fs::exists(folder/"new"))return 4;
    auto one=commit("shared","first","Alice");
    auto two=commit("shared","second","Bob");
    auto original=version(),q=preview("origin/main",true);
    call(preview("main"),false);call(preview("origin/HEAD",true),false);
    auto before=objects();
    auto first=call(q);
    if(first.at("conflictSha")!=one || first.at("total")!=2 || first.at("position")!=1)return 5;
    q["targetHead"]=onto;
    q["resolutions"][one]={{"baseTree",first.at("baseTree")},{"answers",{{"shared",{{"choice","ours"}}}}}};
    auto next=call(q);
    if(next.at("position")!=2 || next.at("conflictSha")!=two)return 6;
    q["resolutions"][two]={{"baseTree",next.at("baseTree")},{"answers",{{"shared",{{"choice","edit"},{"content","both\n"}}}}}};
    auto ready=call(q);
    if(objects()!=before || version()!=original || fs::exists(folder/"new") ||
       ready.at("review").at("steps").front().at("empty")!=true)return 7;
    auto apply=confirm(q,ready);
    bad=apply;bad.erase("confirmed");call(bad,false);
    bad=apply;bad["review"]["steps"][0]["sha"]=two;call(bad,false);
    bad=apply;bad["resolutions"][two]["baseTree"]=base;call(bad,false);
    bad=apply;bad["resolutions"][two]["answers"]["shared"]["content"]="different";call(bad,false);
    bad=apply;bad["version"]["head"]=base;call(bad,false);
    bad=apply;bad["remote"]=false;bad["target"]="upstream";call(bad,false);
    ref("refs/remotes/origin/main",extra);call(apply,false);ref("refs/remotes/origin/main",onto);
    ref("refs/tags/published",one);call(apply,false);check(git_reference_remove(repo,"refs/tags/published"));
    ref("refs/remotes/origin/old",one);call(q,false);check(git_reference_remove(repo,"refs/remotes/origin/old"));
    check(git_config_set_bool(config,"commit.gpgsign",1));call(apply,false);
    check(git_config_set_bool(config,"commit.gpgsign",0));
    for(auto path:{"untracked",".git/ORIG_HEAD.lock",".git/refs/remotes/origin/main.lock",".git/refs/heads/main.lock"}) {
        std::ofstream(folder/path)<<"reserved";call(apply,false);fs::remove(folder/path);
    }
    if(version()!=original || !status().at("rows").empty() || fs::exists(folder/"new"))return 8;
    auto receipt=call(apply);
    auto history=call({{"op","history"}}).at("rows");
    if(history.size()!=5 || history.at(0).at("author")!="Bob" || history.at(1).at("author")!="Alice" ||
       history.at(2).at("sha")!=onto || !fs::exists(folder/"new") || !status().at("rows").empty() ||
       status().at("branchTips").at("upstream")!=onto || receipt.at("previous")!=two)return 9;
    std::string line;std::ifstream(folder/"shared")>>line;
    if(line!="both")return 10;
    auto restore=undo(receipt);
    bad=restore;bad["base"]=base;call(bad,false);
    bad=restore;bad["previous"]=one;call(bad,false);
    ref("ORIG_HEAD",one);call(restore,false);ref("ORIG_HEAD",two);
    ref("refs/tags/new-tip",receipt.value("commit",""));call(restore,false);
    check(git_reference_remove(repo,"refs/tags/new-tip"));
    std::ofstream(folder/"untracked")<<"keep";call(restore,false);fs::remove(folder/"untracked");
    call(restore);
    call(restore,false);
    std::ifstream(folder/"shared")>>line;
    if(version().at("head")!=two || line!="second" || fs::exists(folder/"new") || !status().at("rows").empty())return 11;
    // A clean, single-commit rebase also needs a review, without a picker selection.
    check(git_reference_remove(repo,"refs/remotes/origin/main"));
    ref("refs/heads/simple",extra);
    action("checkout",{{"target","simple"}});
    auto simple=preview("main");
    auto single=call(simple);
    if(single.at("commits")!=1 || single.at("review").at("steps").front().at("sha")!=extra)return 12;
    auto result=call(confirm(simple,single));
    if(version().at("branch")!="simple" || !fs::exists(folder/"new") || !status().at("rows").empty())return 13;
    call(undo(result));
    return version().at("head")==extra?0:14;
}
