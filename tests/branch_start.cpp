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
    auto line=[&](const char* name="file"){std::string value;std::ifstream in(dir/name);std::getline(in,value);return value;};
    using Phase=mygh::CheckoutPhase;
    struct Step {Phase phase;size_t done,total;};
    std::vector<Step> steps;
    bool blockHead=false,throwObserver=false;
    mygh::CheckoutProgress progress=[&](Phase phase,size_t done,size_t total) {
        steps.push_back({phase,done,total});
        if(blockHead && phase==Phase::UpdatingHead)write(".git/HEAD.lock","busy");
        if(throwObserver)throw 1; // Includes callbacks from inside libgit2.
    };
    auto watched=[&](Json q,bool ok=true) {
        if(!q.contains("version"))q["version"]=state().at("version");
        steps.clear();
        auto result=mygh::local(path,q,nullptr,nullptr,nullptr,&progress);
        if(result.value("ok",false)!=ok)throw std::runtime_error(q.dump()+" -> "+result.dump());
        return result;
    };
    auto phases=[&](std::vector<Phase> expected) {
        std::vector<Phase> actual;
        size_t last=0,known=0;
        for(auto [phase,done,total]:steps) {
            if(actual.empty() || actual.back()!=phase) {actual.push_back(phase);last=known=0;}
            if(phase!=Phase::CheckingOut && phase!=Phase::Restoring && (done || total))return false;
            if(done>total || done<last || (known && known!=total))return false;
            last=done;known=total;
        }
        return actual==expected;
    };
    auto advanced=[&](Phase phase) {
        bool started=false,partial=false,finished=false;
        for(auto step:steps)if(step.phase==phase && step.total>1) {
            started|=step.done==0;
            partial|=step.done>0 && step.done<step.total;
            finished|=step.done==step.total;
        }
        return started && partial && finished;
    };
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
    watched(create);
    if(!phases({Phase::Checking,Phase::UpdatingHead}))return 11;
    if(state().at("version").at("index")!=staged || state().at("version").at("branch")!="topic/one")return 3;
    commit();
    auto topic=state().at("version").at("head");
    if(original==topic || line()!="two")return 4;
    create["target"]="feature/next";
    for(auto name:{"topic","topic/one","topic/one/nested","@","refs/heads/bad","stable","HEAD","bad..name"}) {
        auto bad=create;bad["target"]=name;action(bad,false);
    }
    auto stale=create;stale["branchBase"]["tip"]=topic;watched(stale,false);
    if(!phases({Phase::Checking}))return 12;
    stale=create;stale["confirmed"]=false;action(stale,false);
    stale=create;stale["branchBase"]["name"]="missing";action(stale,false);
    for(auto key:{"pullTip","remoteTip","startPoint","expectedTip"}) {
        auto bad=create;bad[key]=original;action(bad,false);
    }
    write(".git/refs/heads/stable.lock","busy");action(create,false);fs::remove(dir/".git/refs/heads/stable.lock");
    write("file","keep");
    if(!watched(create,false).value("chooseStrategy",false) || !phases({Phase::Checking}))return 5;
    auto edited=state();
    auto unchanged=[&](const char* content){
        auto current=state();
        return current.at("version")==edited.at("version") && current.at("branchTips")==edited.at("branchTips") &&
               current.at("stashes")==edited.at("stashes") && line()==content;
    };
    create["strategy"]="bring";
    auto blocked=watched(create,false);
    if(blocked.value("error","").empty() || blocked.at("blockedFiles")!=Json::array({"file"}) ||
       !blocked.at("stashRetry").is_object() || !unchanged("keep") ||
       !phases({Phase::Checking,Phase::CheckingOut}))return 6;
    auto retry=create;
    retry["version"]=edited.at("version");retry["strategy"]="leave";retry["stashRetry"]=blocked.at("stashRetry");
    stale=retry;stale["version"]["index"]="stale";call(stale,false);
    if(!unchanged("keep"))return 20;
    stale=retry;stale["target"]="feature/other";call(stale,false);
    if(!unchanged("keep"))return 21;
    // The same number of bytes can change on disk without changing HEAD or the index.
    write("file","edit");call(retry,false);
    if(!unchanged("edit"))return 22;
    write("file","keep");
    retry["stashRetry"]=watched(create,false).at("stashRetry");
    auto switched=watched(retry);
    if(!phases({Phase::Checking,Phase::Stashing,Phase::CheckingOut,Phase::UpdatingHead}))return 13;
    if(!switched.value("stashed",false) || line()!="one" || state().at("version").at("branch")!="feature/next" ||
       state().at("version").at("head")!=original || !state().at("rows").empty())return 7;
    watched({{"op","checkout"},{"target","topic/one"}});
    if(!phases({Phase::Checking,Phase::CheckingOut,Phase::UpdatingHead}))return 14;
    auto saved=state().at("stashes");
    if(saved.size()!=1 || line()!="two" ||
       action({{"op","stashPreview"},{"stash",saved.front().at("sha")}}).value("text","").find("+keep")==std::string::npos)return 8;
    write(".git/refs/remotes/origin/main",original.get<std::string>());
    Json remote={{"kind","origin"},{"name","main"},{"repo",""},{"tip",original}};
    create["target"]="from-origin";create["branchBase"]=remote;create["strategy"]="bring";
    stale=create;stale["branchBase"]["repo"]="other/repo";action(stale,false);
    write("notes","local");watched(create);
    if(!phases({Phase::Checking,Phase::CheckingOut,Phase::UpdatingHead}))return 15;
    if(line()!="one" || !fs::exists(dir/"notes") || state().at("version").at("branch")!="from-origin" ||
       state().at("branchTips").at("topic/one")!=topic || state().at("trackingTips").at("origin/main")!=original)return 9;
    action({{"op","renameBranch"},{"source","topic/one"},{"sourceHead",topic},{"target","stash-moved"},{"confirmed",true}},false);
    action({{"op","deleteBranchPreview"},{"target","topic/one"},{"targetHead",topic}},false);
    create["target"]="from-symbolic";create["branchBase"]["name"]="alias";
    write(".git/refs/remotes/origin/alias","ref: refs/remotes/origin/main");action(create,false);
    if(fs::exists(dir/".git/HEAD.lock") || state().at("branchTips").contains("from-symbolic"))return 10;
    // More than one file ensures a real intermediate libgit2 callback.
    for(auto name:{"a.txt","b.txt","c.txt","d.txt","docs/local notes.txt"}) {
        write(name,name);
        action({{"op","stage"},{"path",name}});
    }
    commit();
    auto source=state().at("version");
    Json switchBack={{"op","checkout"},{"target","stable"},{"strategy","bring"}};
    blockHead=true;
    watched(switchBack,false);
    blockHead=false;
    fs::remove(dir/".git/HEAD.lock");
    if(!phases({Phase::Checking,Phase::CheckingOut,Phase::UpdatingHead,Phase::Restoring}) ||
       !advanced(Phase::CheckingOut) || !advanced(Phase::Restoring) || state().at("version").at("head")!=source.at("head") ||
       state().at("version").at("branch")!="from-origin" || state().at("rows").size()!=1 ||
       !fs::exists(dir/"notes") || !fs::exists(dir/"d.txt"))return 16;
    // The new ref has already been published. Roll back files only.
    blockHead=true;
    auto failed=watched({{"op","checkout"},{"target","preserved"},{"startPoint",original},
                         {"strategy","bring"},{"confirmed",true}},false);
    blockHead=false;
    fs::remove(dir/".git/HEAD.lock");
    if(failed.value("error","").find("已创建分支")==std::string::npos || !advanced(Phase::Restoring) ||
       state().at("branchTips").at("preserved")!=original || state().at("version").at("branch")!="from-origin" ||
       !fs::exists(dir/"a.txt") || !fs::exists(dir/"notes") || state().at("rows").size()!=1)return 19;
    throwObserver=true;
    watched(switchBack);
    throwObserver=false;
    if(!phases({Phase::Checking,Phase::CheckingOut,Phase::UpdatingHead}) || !advanced(Phase::CheckingOut) ||
       state().at("version").at("branch")!="stable" || fs::exists(dir/"d.txt") || !fs::exists(dir/"notes"))return 17;
    auto count=steps.size();
    action({{"op","checkout"},{"target","from-origin"},{"strategy","bring"}});
    if(steps.size()!=count || !fs::exists(dir/"a.txt"))return 18;

    // A historical checkout may stash on its source branch. A return from
    // detached HEAD has no branch to associate with a new stash.
    write("docs/local notes.txt","pending edit");
    Json visit={{"op","checkoutCommit"},{"target",original},{"confirmed",true},{"strategy","bring"},
                {"version",state().at("version")}};
    auto report=call(visit,false);
    if(report.at("blockedFiles")!=Json::array({"docs/local notes.txt"}) || report.at("stashRetry").at("count")!=2 ||
       line("docs/local notes.txt")!="pending edit" || line("notes")!="local")return 23;
    visit["strategy"]="leave";visit["stashRetry"]=report.at("stashRetry");
    // The unrelated untracked file is absent from the conflict list but
    // would be saved by stashAll, so an edit must invalidate the review.
    write("notes","draft");call(visit,false);
    if(!state().at("stashes").empty() || line("notes")!="draft" ||
       line("docs/local notes.txt")!="pending edit" || state().at("version")!=visit.at("version"))return 27;
    write("notes","local");
    if(!call(visit).value("stashed",false) || !state().at("version").value("detached",false) ||
       fs::exists(dir/"docs/local notes.txt") || fs::exists(dir/"notes"))return 24;
    write("a.txt","local copy");
    Json back={{"op","checkout"},{"target","from-origin"},{"strategy","bring"}};
    auto detached=action(back,false);
    if(detached.at("blockedFiles")!=Json::array({"a.txt"}) || detached.contains("stashRetry") ||
       !state().at("version").value("detached",false) || line("a.txt")!="local copy")return 25;

    // Stashing the unrelated draft would leave the ignored blocker on disk.
    action({{"op","createBranch"},{"target","review/ignored"},{"confirmed",true}});
    write(".git/info/exclude","a.txt");write("draft.txt","keep");
    auto ignored=action(back,false);
    if(ignored.at("blockedFiles")!=Json::array({"a.txt"}) || ignored.contains("stashRetry") ||
       !state().at("stashes").empty() || state().at("version").at("branch")!="review/ignored" ||
       line("a.txt")!="local copy" || line("draft.txt")!="keep")return 26;
}
