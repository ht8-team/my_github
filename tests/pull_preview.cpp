#include "git_handles.hpp"
#include "local.hpp"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
using namespace mygh;
using namespace mygh::gitdetail;
namespace fs=std::filesystem;
int main() {
    auto folder=fs::temp_directory_path()/("mygh-pull-preview-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    struct Cleanup {
        fs::path path;
        ~Cleanup(){std::error_code ec;fs::remove_all(path,ec);}
    } cleanup{folder};
    auto path=folder.string();
    auto call=[&](Json q,bool success=true){
        auto result=local(path,q);
        if(result.value("ok",false)!=success)throw std::runtime_error(q.dump()+" => "+result.dump());
        return result;
    };
    fs::create_directories(folder);
    call({{"op","init"}});
    Handle<git_repository,git_repository_free> repo;
    check(git_repository_open(repo.out(),path.c_str()));
    Handle<git_config,git_config_free> config;
    check(git_repository_config(config.out(),repo));
    check(git_config_set_string(config,"remote.origin.url","https://github.com/example/test.git"));
    check(git_config_set_bool(config,"commit.gpgsign",0));
    auto version=[&]{return call({{"op","changes"}}).at("version");};
    auto branch=[&](const char* name,bool create) {
        call({{"op",create?"createBranch":"checkout"},{"version",version()},{"target",name}});
    };
    auto commit=[&](std::string file,std::string text) {
        std::ofstream(folder/file,std::ios::binary)<<text;
        call({{"op","stage"},{"version",version()},{"path",file}});
        return call({{"op","commit"},{"version",version()},{"message","test"},{"author","Example"},
            {"email","user@example.invalid"}}).at("commit").get<std::string>();
    };
    auto ref=[&](const char* name,const std::string& tip){
        Ref item;git_oid id{};check(git_oid_fromstr(&id,tip.c_str()));
        check(git_reference_create(item.out(),repo,name,&id,1,nullptr));
    };
    auto first=commit("note.txt","one\ntwo\nthree\nfour\nfive\n");
    branch("topic/ui",true);
    commit("extra.txt","extra\n");
    auto head=commit("note.txt","change\ntwo\nthree\nfour\nfive\n");
    branch("main",false);
    auto main=commit("note.txt","one\ntwo\nthree\nfour\nend\n");
    auto target=commit("only-base.txt","base only\n");
    ref("refs/remotes/origin/release/next",target);
    auto conflict=commit("note.txt","overlap\ntwo\nthree\nfour\nend\n");
    ref("refs/remotes/origin/conflict",conflict);
    ref("refs/remotes/origin/same",head);
    branch("topic/ui",false);
    std::ofstream(folder/"extra.txt")<<"not committed";
    call({{"op","stage"},{"version",version()},{"path","extra.txt"}});
    std::ofstream(folder/"note.txt")<<"dirty";
    auto before=version();
    Json q={{"op","pullPreview"},{"repo","example/test"},{"base","release/next"},{"version",before}};
    auto objects=[&]{
        size_t n=0;
        for(const auto& item:fs::recursive_directory_iterator(folder/".git"/"objects"))if(item.is_regular_file())++n;
        return n;
    };
    auto count=objects();
    auto compare=call({{"op","history"},{"compare","origin/release/next"},{"compareRemote",true},
        {"incoming",true},{"mergeStatus",true},{"branchActivity",true}});
    if(compare.value("mergeStatus","")!="clean" || compare.at("trackingNames").size()!=3 ||
       compare.at("compareHead")!=target || objects()!=count || before!=version())return 21;
    auto view=call(q);
    if(view.at("merge")!="clean" || view.at("commits")!=2 || view.at("behind")!=2 || view.at("synced") ||
       view.at("files").size()!=2 || view.at("files")[0].at("title")!="extra.txt" ||
       view.at("totals")!=Json{{"added",2},{"removed",1}} || view.value("common","")!=first ||
       view.value("text","").find("+extra")==std::string::npos || objects()!=count)return 1;
    auto next=q;next.update({{"baseTip",target},{"summary",false},{"fileIndex",1},{"ignoreWhitespace",true}});
    auto file=call(next);auto patch=file.value("text","");
    DiffContext context;
    if(local(path,next,nullptr,&context)!=file || context.size()!=1 || context[0].beforeHunk!=1 ||
       context[0].oldStart!=5 || context[0].newStart!=5 || context[0].lines!=std::vector<std::string>{"five"} ||
       objects()!=count || version()!=before)return 22;
    if(patch.find("+change")==patch.npos || patch.find("-one")==patch.npos || patch.find("dirty")!=patch.npos ||
       patch.find("-end")!=patch.npos || file.contains("totals") || file.contains("merge"))return 2;
    auto verify=next;verify["verifyOnly"]=true;call(verify,false);
    ref("refs/remotes/origin/topic/ui",head);
    if(call(verify).value("url","")!="https://github.com/example/test/compare/release%2Fnext...topic%2Fui?expand=1")return 3;
    check(git_config_set_string(config,"remote.origin.fetch","+refs/heads/*:refs/remotes/origin/*"));
    check(git_config_set_string(config,"branch.topic/ui.remote","origin"));
    check(git_config_set_string(config,"branch.topic/ui.merge","refs/heads/release/next"));
    Json sync={{"op","syncPreview"},{"repo","example/test"},{"originBranch","release/next"},
               {"version",before},{"incoming",true}};
    auto incoming=call(sync);
    if(incoming.at("merge")!="diverged" || incoming.at("ahead")!=2 || incoming.at("behind")!=2 ||
       incoming.at("common")!=first || incoming.at("sha")!=target || incoming.at("baseTip")!=target ||
       incoming.at("files").size()!=2 || incoming.at("files")[1].at("title")!="only-base.txt" ||
       incoming.value("text","").find("+end")==std::string::npos ||
       incoming.value("text","").find("dirty")!=std::string::npos)return 25;
    auto selection=sync;selection.update({{"summary",false},{"fileIndex",1}});
    call(selection,false);selection["baseTip"]=target;
    auto other=call(selection);
    if(other.contains("merge") || other.contains("totals") ||
       other.value("text","").find("+base only")==std::string::npos)return 26;
    sync.update({{"baseTip",target},{"incoming",false}});
    auto outgoing=call(sync);
    if(outgoing.at("sha")!=head || outgoing.at("files")!=view.at("files") ||
       outgoing.at("text")!=view.at("text") || outgoing.at("totals")!=view.at("totals") ||
       version()!=before || objects()!=count)return 27;
    auto invalidSync=sync;invalidSync["incoming"]="yes";call(invalidSync,false);
    invalidSync=sync;invalidSync["verifyOnly"]=true;call(invalidSync,false);
    ref("refs/remotes/origin/release/next",main);call(selection,false);call(sync,false);
    ref("refs/remotes/origin/release/next",target);
    check(git_config_set_string(config,"branch.topic/ui.merge","refs/heads/same"));
    call(sync,false);sync.erase("baseTip");sync["originBranch"]="same";
    if(call(sync).at("merge")!="empty" || !call(sync).at("files").empty())return 28;
    std::cout<<"PASS sync preview: both committed trees, pinned selections and read-only diverged worktree\n";
    call(verify,false);
    auto tracked=verify;tracked["originBranch"]="same";
    if(call(tracked).value("url","")!="https://github.com/example/test/compare/release%2Fnext...same?expand=1")return 23;
    auto self=q;self["base"]="same";self["originBranch"]="same";call(self,false);
    check(git_config_set_string(config,"branch.topic/ui.remote","other"));
    call(tracked,false);call(verify,false);
    if(!call({{"op","changes"}}).at("origin").value("syncBlocked",false))return 24;
    check(git_config_set_string(config,"branch.topic/ui.remote","origin"));
    check(git_config_set_string(config,"remote.origin.fetch","+refs/heads/*:refs/remotes/other/*"));
    call(tracked,false);
    check(git_config_set_string(config,"remote.origin.fetch","+refs/heads/*:refs/remotes/origin/*"));
    check(git_config_delete_entry(config,"branch.topic/ui.merge"));
    call(verify,false);
    check(git_config_delete_entry(config,"branch.topic/ui.remote"));
    ref("refs/remotes/origin/release/next",main);call(next,false);call(verify,false);
    q["base"]="conflict";
    if(call(q).at("merge")!="conflict")return 4;
    q["base"]="same";
    if(call(q).at("merge")!="empty" || !call(q).at("files").empty())return 5;
    for(auto invalid:{"topic/ui","HEAD","missing","../main",""}){q["base"]=invalid;call(q,false);}
    q["base"]="conflict";q["repo"]="example/other";call(q,false);
    q["repo"]="example/test";q["version"]["head"]=first;call(q,false);
    if(version()!=before || call({{"op","changes"}}).at("rows").size()!=2 || objects()!=count)return 6;
    std::cout<<"Three-dot PR comparison, memory-only merges, branch validation and dirty files passed\n";
}
