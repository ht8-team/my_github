#include "local.hpp"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
namespace fs=std::filesystem;
using mygh::Json;
int main() {
    auto dir=fs::temp_directory_path()/("mygh-base-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    if(!fs::create_directory(dir))return 1;
    struct Cleanup {fs::path folder;~Cleanup(){std::error_code ec;fs::remove_all(folder,ec);}} cleanup{dir};
    auto utf=dir.u8string();
    std::string path(utf.begin(),utf.end());
    auto call=[&](Json q,bool ok=true) {
        auto r=mygh::local(path,q);
        if(r.value("ok",false)!=ok) {
            std::cerr<<q.dump()<<" -> "<<r.dump()<<std::endl;
            throw std::runtime_error("unexpected branch result");
        }
        return r;
    };
    auto state=[&]{return call({{"op","changes"},{"branchActivity",true}});};
    auto action=[&](Json q,bool ok=true){q["version"]=state().at("version");return call(q,ok);};
    auto write=[&](std::string file,std::string text){
        fs::create_directories((dir/file).parent_path());std::ofstream(dir/file,std::ios::binary)<<text<<"\n";
    };
    auto line=[&]{std::string value;std::ifstream in(dir/"file");std::getline(in,value);return value;};
    call({{"op","init"}});
    write("file","one");action({{"op","stage"},{"path","file"}});write("file","two");
    auto before=state();
    Json rename={{"op","renameBranch"},{"target","stable"},{"firstBranch",true}};
    action(rename,false);rename["confirmed"]=true;
    write(".git/HEAD.lock","busy");action(rename,false);fs::remove(dir/".git/HEAD.lock");
    action(rename);
    if(state().at("version").at("branch")!="stable" || !state().at("branches").empty() ||
       state().at("version").at("index")!=before.at("version").at("index") || line()!="two")return 2;
    auto commit=[&]{
        action({{"op","commit"},{"author","Fixture"},{"email","test@example.invalid"},{"message","commit"}});
    };
    commit();
    auto original=state().at("version").at("head");
    action({{"op","stage"},{"path","file"}});
    Json local={{"kind","local"},{"name","stable"},{"tip",original}};
    Json create={{"op","checkout"},{"branchBase",local},{"target","topic/one"},{"confirmed",true}};
    auto staged=state().at("version").at("index");
    action(create);
    if(state().at("version").at("index")!=staged || state().at("version").at("branch")!="topic/one")return 3;
    commit();
    auto topic=state().at("version").at("head");
    if(original==topic || line()!="two")return 4;
    create["target"]="feature/next";
    for(auto name:{"topic","topic/one","topic/one/nested","@","refs/heads/bad","stable","HEAD","bad..name"}) {
        auto bad=create;bad["target"]=name;action(bad,false);
    }
    auto stale=create;stale["branchBase"]["tip"]=topic;action(stale,false);
    stale=create;stale["confirmed"]=false;action(stale,false);
    stale=create;stale["branchBase"]["name"]="missing";action(stale,false);
    for(auto key:{"pullTip","remoteTip","startPoint","expectedTip"}) {
        auto bad=create;bad[key]=original;action(bad,false);
    }
    write(".git/refs/heads/stable.lock","busy");action(create,false);fs::remove(dir/".git/refs/heads/stable.lock");
    write("file","keep");
    if(!action(create,false).value("chooseStrategy",false))return 5;
    create["strategy"]="bring";action(create,false);
    if(line()!="keep" || state().at("branchTips").contains("feature/next"))return 6;
    create["strategy"]="leave";action(create);
    if(line()!="one" || state().at("version").at("head")!=original || !state().at("rows").empty())return 7;
    action({{"op","checkout"},{"target","topic/one"}});
    if(state().at("stashes").size()!=1 || line()!="two")return 8;
    write(".git/refs/remotes/origin/main",original.get<std::string>());
    Json remote={{"kind","origin"},{"name","main"},{"repo",""},{"tip",original}};
    create["target"]="from-origin";create["branchBase"]=remote;create["strategy"]="bring";
    stale=create;stale["branchBase"]["repo"]="other/repo";action(stale,false);
    write("notes","local");action(create);
    if(line()!="one" || !fs::exists(dir/"notes") || state().at("version").at("branch")!="from-origin" ||
       state().at("branchTips").at("topic/one")!=topic || state().at("trackingTips").at("origin/main")!=original)return 9;
    action({{"op","renameBranch"},{"source","topic/one"},{"sourceHead",topic},{"target","stash-moved"},{"confirmed",true}},false);
    action({{"op","deleteBranchPreview"},{"target","topic/one"},{"targetHead",topic}},false);
    create["target"]="from-symbolic";create["branchBase"]["name"]="alias";
    write(".git/refs/remotes/origin/alias","ref: refs/remotes/origin/main");action(create,false);
    if(fs::exists(dir/".git/HEAD.lock") || state().at("branchTips").contains("from-symbolic"))return 10;
}
