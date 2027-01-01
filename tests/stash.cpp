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
    auto catalog=[&] {
        auto state=changes();
        return Json{{"op","stashCatalog"},{"version",state.at("version")},{"stashes",state.at("stashes")}};
    };
    auto select=[](Json snapshot,const char* op,size_t pos) {
        snapshot["op"]=op;snapshot["stashPosition"]=pos;
        snapshot["stash"]=snapshot.at("stashes").at(pos).at("sha");
        if(snapshot.at("op")=="dropStash")snapshot["confirmed"]=true;
        return snapshot;
    };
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
    call(catalog(),false);
    write("tracked.txt","base");write(".gitignore","ignored.txt");
    write("index-only.txt","base index");write("both.txt","base in both");
    action("stash",Json::object(),false);
    for(auto file:{"tracked.txt",".gitignore","index-only.txt","both.txt"})action("stage",{{"path",file}});
    action("commit",{{"message","base"}});
    auto empty=call(catalog());
    if(!empty.at("entries").empty() || !empty.at("next").is_null())return 16;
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
    auto mainSnapshot=catalog();
    action("checkout",{{"target","topic/one"}});
    auto topicSnapshot=catalog();
    auto list=topicSnapshot.at("stashes");
    if(list.size()!=1 || list.at(0).at("index")!=1)return 3;
    auto saved=list.at(0).at("sha");
    call(mainSnapshot,false);
    mainSnapshot["version"]=topicSnapshot.at("version");call(mainSnapshot,false);
    auto page=call(topicSnapshot);
    if(!page.at("next").is_null() || page.at("entries").size()!=1)return 17;
    const auto& record=page.at("entries").front();
    if(record.at("sha")!=saved || record.size()!=3 || record.at("files").size()!=3 ||
       record.at("files").at(0).at("group")!="已暂存" || record.at("files").at(1).at("group")!="工作区" ||
       record.at("files").at(2).at("group")!="未跟踪")return 18;
    action("renameBranch",{{"target","topic/renamed"},{"confirmed",true}},false);
    if(changes().at("version").at("branch")!="topic/one")return 14;
    action("restoreStash",{{"stash",other}},false);
    action("dropStash",{{"stash",other},{"confirmed",true}},false);
    action("dropStash",{{"stash",saved}},false);
    for(unsigned i=0;i<3;++i) {
        auto request=select(topicSnapshot,"stashPreview",0);request["fileIndex"]=i;
        auto view=call(request);
        if(view.at("files")!=record.at("files") || view.at("time")!=record.at("time") ||
           view.at("text").get<std::string>().find(i==0?"+index":i==1?"+work":"+untracked")==std::string::npos)return 4;
    }
    write("local.txt","another stash");action("restoreStash",{{"stash",saved}},false);
    auto newer=action("stash").at("stash");
    if(changes().at("stashes").size()!=2)return 5;
    call(topicSnapshot,false);
    for(auto op:{"stashPreview","restoreStash","dropStash"})call(select(topicSnapshot,op,0),false);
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
    // The saved index alone conflicts on index-only.txt, the saved worktree
    // alone on tracked.txt, and both on both.txt. Only the latter is repeated.
    write("index-only.txt","saved index");write("both.txt","saved in index");
    for(auto file:{"index-only.txt","both.txt"})action("stage",{{"path",file}});
    write("index-only.txt","current index-only");write("both.txt","saved on disk");
    auto unicode=fs::u8path("备注.mygh-draft");
    write("draft.txt","unsaved");write("a.mygh-draft","saved a");write(unicode,"saved notes");
    auto conflict=action("stash").at("stash");
    write("tracked.txt","diverged");
    auto pending=changes();
    auto occupied=action("checkout",bring,false);
    if(occupied.at("blockedFiles")!=Json::array({"tracked.txt"}) || occupied.contains("stashRetry") ||
       changes().at("version")!=pending.at("version") || changes().at("stashes")!=pending.at("stashes") ||
       read("tracked.txt")!="diverged" || fs::exists(folder/"draft.txt"))return 15;
    write("index-only.txt","current index-only");write("both.txt","committed both layers");
    write(".gitignore","ignored.txt\n*.mygh-draft");
    for(auto file:{"tracked.txt","index-only.txt","both.txt",".gitignore"})action("stage",{{"path",file}});
    action("commit",{{"message","change same line"}});
    // Ignored copies are invisible in Changes, but must still be protected.
    write("a.mygh-draft","local a");write(unicode,"local notes");
    auto blockedRestore=[&](const Json& stash,const Json& paths) {
        auto before=changes();
        auto stopped=call({{"op","restoreStash"},{"stash",stash},{"version",before.at("version")}},false);
        auto after=changes();
        return stopped.at("ok")==false && stopped.value("error","").find("未写入")!=std::string::npos &&
            stopped.at("stash")==stash && stopped.at("blockedFiles")==paths && !stopped.contains("stashRetry") &&
            before.at("rows").empty() && after.at("rows").empty() && after.at("version")==before.at("version") &&
            after.at("stashes")==before.at("stashes") && !fs::exists(folder/"draft.txt") &&
            read("tracked.txt")=="diverged" && read("index-only.txt")=="current index-only" &&
            read("both.txt")=="committed both layers" && read("a.mygh-draft")=="local a" && read(unicode)=="local notes";
    };
    if(!blockedRestore(conflict,Json::array({"a.mygh-draft","both.txt","index-only.txt","tracked.txt","备注.mygh-draft"})))return 11;
    write("tracked.txt","staged content");action("stage",{{"path","tracked.txt"}});
    write("tracked.txt","unstaged content");write("new.txt","from stash");
    auto compatible=action("stash").at("stash");
    write(".gitignore","ignored.txt\n*.mygh-draft\nnew.txt");action("stage",{{"path",".gitignore"}});
    action("commit",{{"message","ignore new file"}});
    write("new.txt","ignored copy");
    if(!blockedRestore(compatible,Json::array({"new.txt"})) || read("new.txt")!="ignored copy" ||
       changes().at("stashes").size()!=2)return 12;
    fs::remove(folder/"new.txt");
    action("restoreStash",{{"stash",compatible}});
    if(read("new.txt")!="from stash" || read("tracked.txt")!="unstaged content" ||
       changes().at("staged")!=1 || changes().at("stashes").size()!=1 ||
       changes().at("stashes").front().at("sha")!=conflict || read("a.mygh-draft")!="local a" ||
       read(unicode)!="local notes" || fs::exists(folder/"draft.txt"))return 13;
    // Build two genuine records, then repeat their reflog entries. Repeated
    // hashes must stay distinct, in order, across a page boundary.
    action("stash");
    action("createBranch",{{"target","catalog"}});
    fs::rename(folder/"both.txt",folder/"renamed.txt");
    for(auto name:{"both.txt","renamed.txt"})action("stage",{{"path",name}});
    auto renamed=action("stash").at("stash");
    write("catalog.txt","catalog draft");
    auto draft=action("stash").at("stash");
    auto repeat=[&](bool foreign) {
        Handle<git_reflog,git_reflog_free> log;
        Handle<git_signature,git_signature_free> actor;
        check(git_reflog_read(log.out(),repo,"refs/stash"));
        check(git_signature_default(actor.out(),repo));
        auto add=[&](const Json& sha,const char* message) {
            git_oid id{};
            check(git_oid_fromstr(&id,sha.get_ref<const std::string&>().c_str()));
            check(git_reflog_append(log,&id,actor,message));
        };
        if(foreign)add(draft,"On main: MyGitHub [main]");
        else for(int n=0;n<10;++n) {
            add(renamed,"On catalog: MyGitHub [catalog]");
            add(draft,"On catalog: MyGitHub [catalog]");
        }
        check(git_reflog_write(log));
    };
    repeat(false);
    auto snapshot=catalog(),first=call(snapshot);
    if(snapshot.at("stashes").size()!=22 || first.at("entries").size()!=20 || first.at("next")!=20)return 19;
    auto next=snapshot;next["offset"]=first.at("next");
    auto last=call(next);
    if(last.at("entries").size()!=2 || !last.at("next").is_null())return 20;
    for(size_t i=0;i<22;++i) {
        const auto& entry=(i<20?first:last).at("entries").at(i%20);
        if(entry.at("sha")!=(i%2?renamed:draft) || entry.at("files").size()!=1)return 21;
    }
    auto preview=call(select(snapshot,"stashPreview",21));
    if(preview.at("files")!=last.at("entries").back().at("files") ||
       preview.at("files").front().at("oldPath")!="both.txt" ||
       preview.at("files").front().at("title")!="renamed.txt")return 22;
    next["offset"]=22;
    if(!call(next).at("entries").empty())return 23;
    for(auto bad:Json::array({-1,1.5,23,"0"})){next["offset"]=bad;call(next,false);}
    auto reordered=snapshot;
    // Even the unrequested tail of a page belongs to its snapshot.
    reordered["stashes"].at(20).swap(reordered["stashes"].at(21));
    call(reordered,false);
    for(auto op:{"stashPreview","restoreStash","dropStash"}) {
        auto request=select(snapshot,op,2);
        for(auto field:{"stashPosition","stashes","version"}) {
            auto incomplete=request;incomplete.erase(field);call(incomplete,false);
        }
        auto wrong=request;wrong["stashPosition"]=1;call(wrong,false);
        wrong=request;wrong["version"]["index"]="stale";call(wrong,false);
        call(select(reordered,op,2),false);
    }
    if(catalog()!=snapshot || fs::exists(folder/"catalog.txt"))return 24;
    // Another branch moves every global index, without invalidating our
    // branch-local position. Drop the third row, not the identical first.
    repeat(true);
    if(catalog().at("stashes").front().at("index")!=1 || call(snapshot)!=first)return 25;
    call(select(snapshot,"dropStash",2));
    auto remaining=catalog();
    if(remaining.at("stashes").size()!=21 || remaining.at("stashes").front().at("sha")!=draft ||
       remaining.at("stashes").at(2).at("sha")!=renamed || remaining.at("stashes").at(3).at("sha")!=draft)return 26;
    call(select(remaining,"restoreStash",3));
    auto restored=changes();
    if(read("catalog.txt")!="catalog draft" || restored.at("stashes").size()!=20 ||
       restored.at("stashes").front().at("sha")!=draft || restored.at("stashes").at(3).at("sha")!=renamed)return 27;
    git_oid tip{};
    check(git_reference_name_to_id(&tip,repo,"HEAD"));
    check(git_repository_set_head_detached(repo,&tip));
    call(catalog(),false);
    std::cout<<"Branch stash catalog, restore, stale ID and carry passed\n";
}
