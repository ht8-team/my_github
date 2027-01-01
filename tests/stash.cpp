#include "local.hpp"
#include "git_handles.hpp"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
using namespace mygh;
using namespace mygh::gitdetail;
namespace fs=std::filesystem;
int main() {
    auto folder=fs::temp_directory_path()/("mygh-stash-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directories(folder);
    struct Cleanup {
        fs::path path;
        ~Cleanup(){std::error_code ec;fs::remove_all(path,ec);}
    } cleanup{folder};
    const auto path=folder.string();
    auto call=[&](Json request,bool success=true){
        auto result=local(path,request);
        if(result.value("ok",false)!=success) {
            std::cerr<<"request "<<request.dump()<<" returned "<<result.dump()<<std::endl;
            throw std::runtime_error("unexpected result");
        }
        return result;
    };
    auto changes=[&]{return call({{"op","changes"}});};
    auto action=[&](std::string op,Json extra=Json::object(),bool success=true){
        extra["op"]=op;extra["version"]=changes().at("version");return call(extra,success);
    };
    auto write=[&](auto name,auto data){std::ofstream(folder/name)<<data<<"\n";};
    auto read=[&](auto name){
        std::string line;std::ifstream in(folder/name);std::getline(in,line);return line;
    };
    call({{"op","init"}});
    Handle<git_repository,git_repository_free> repo;
    check(git_repository_open(repo.out(),path.c_str()));
    Handle<git_config,git_config_free> config;
    check(git_repository_config(config.out(),repo));
    check(git_config_set_string(config,"user.name","Stash Fixture"));
    check(git_config_set_string(config,"user.email","stash@example.invalid"));
    check(git_config_set_bool(config,"commit.gpgsign",0));
    write("tracked.txt","base");write(".gitignore","ignored.txt");
    action("stash",Json::object(),false);
    for(auto file:{"tracked.txt",".gitignore"})action("stage",{{"path",file}});
    action("commit",{{"message","base"}});
    action("createBranch",{{"target","topic/one"}});
    write("ignored.txt","local");write("tracked.txt","index");action("stage",{{"path","tracked.txt"}});
    write("tracked.txt","work");write("note.txt","untracked");
    auto decision=action("checkout",{{"target","main"}},false);
    if(!decision.value("chooseStrategy",false) || read("tracked.txt")!="work")return 1;
    action("checkout",{{"target","main"},{"strategy","leave"}});
    if(read("ignored.txt")!="local" || read("tracked.txt")!="base" || fs::exists(folder/"note.txt") ||
       !changes().at("stashes").empty() || !changes().at("rows").empty())return 2;
    write("other.txt","another branch");
    auto other=action("stash").at("stash");
    action("checkout",{{"target","topic/one"}});
    auto list=changes().at("stashes");
    if(list.size()!=1 || list.at(0).at("index")!=1)return 3;
    auto saved=list.at(0).at("sha");
    action("renameBranch",{{"target","topic/renamed"},{"confirmed",true}},false);
    if(changes().at("version").at("branch")!="topic/one")return 14;
    action("restoreStash",{{"stash",other}},false);
    action("dropStash",{{"stash",other},{"confirmed",true}},false);
    action("dropStash",{{"stash",saved}},false);
    for(unsigned i=0;i<3;++i) {
        auto view=action("stashPreview",{{"stash",saved},{"fileIndex",i}});
        if(view.at("files").size()!=3 ||
           view.at("text").get<std::string>().find(i==0?"+index":i==1?"+work":"+untracked")==std::string::npos)return 4;
    }
    write("local.txt","another stash");action("restoreStash",{{"stash",saved}},false);
    auto newer=action("stash").at("stash");
    if(changes().at("stashes").size()!=2)return 5;
    action("dropStash",{{"stash",newer},{"confirmed",true}});
    action("restoreStash",{{"stash",saved}});
    if(!changes().at("stashes").empty() || read("tracked.txt")!="work" || read("note.txt")!="untracked" ||
       changes().at("staged")!=1 || read("ignored.txt")!="local")return 6;
    auto patch=call({{"op","diff"},{"path","tracked.txt"},{"staged",true}});
    if(patch.value("text","").find("+index")==std::string::npos)return 7;
    action("checkout",{{"target","main"},{"strategy","bring"}});
    if(changes().at("version").at("branch")!="main" || changes().at("staged")!=1 ||
       read("tracked.txt")!="work" || read("note.txt")!="untracked")return 8;
    action("dropStash",{{"stash",other},{"confirmed",true}});
    if(!changes().at("stashes").empty())return 9;
    action("dropStash",{{"stash",other},{"confirmed",true}},false);
    action("stash");
    write("tracked.txt","main commit");action("stage",{{"path","tracked.txt"}});
    action("commit",{{"message","main changes"}});
    action("checkout",{{"target","topic/one"}});
    write("tracked.txt","keep this");
    // A stash on the destination must not hide the retry on the source.
    Json bring={{"target","main"},{"strategy","bring"}};
    auto blocked=action("checkout",bring,false);
    if(blocked.value("error","").empty() || blocked.at("blockedFiles")!=Json::array({"tracked.txt"}) ||
       !blocked.at("stashRetry").is_object() || !changes().at("stashes").empty() ||
       read("tracked.txt")!="keep this" || changes().at("version").at("branch")!="topic/one")return 10;
    write("draft.txt","unsaved");
    auto conflict=action("stash").at("stash");
    write("tracked.txt","diverged");
    auto pending=changes();
    auto occupied=action("checkout",bring,false);
    if(occupied.at("blockedFiles")!=Json::array({"tracked.txt"}) || occupied.contains("stashRetry") ||
       changes().at("version")!=pending.at("version") || changes().at("stashes")!=pending.at("stashes") ||
       read("tracked.txt")!="diverged" || fs::exists(folder/"draft.txt"))return 15;
    action("stage",{{"path","tracked.txt"}});
    action("commit",{{"message","change same line"}});
    auto before=changes();
    auto stopped=action("restoreStash",{{"stash",conflict}},false);
    if(stopped.value("error","").find("未写入")==std::string::npos || changes().at("version")!=before.at("version") ||
       !changes().at("rows").empty() || fs::exists(folder/"draft.txt") || read("tracked.txt")!="diverged" ||
       changes().at("stashes")!=before.at("stashes"))return 11;
    write("tracked.txt","staged content");action("stage",{{"path","tracked.txt"}});
    write("tracked.txt","unstaged content");write("new.txt","from stash");
    auto compatible=action("stash").at("stash");
    write(".gitignore","ignored.txt\nnew.txt");action("stage",{{"path",".gitignore"}});
    action("commit",{{"message","ignore new file"}});
    write("new.txt","ignored copy");
    action("restoreStash",{{"stash",compatible}},false);
    if(read("new.txt")!="ignored copy" || read("tracked.txt")!="diverged" || changes().at("stashes").size()!=2)return 12;
    fs::remove(folder/"new.txt");
    action("restoreStash",{{"stash",compatible}});
    if(read("new.txt")!="from stash" || read("tracked.txt")!="unstaged content" ||
       changes().at("staged")!=1 || changes().at("stashes").size()!=1)return 13;
    std::cout<<"Branch stash, restore, stale ID and carry passed\n";
}
