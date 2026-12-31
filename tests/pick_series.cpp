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
    auto folder=fs::temp_directory_path()/("mygh-series-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directories(folder);
    struct Cleanup {
        fs::path path;
        ~Cleanup(){std::error_code ec;fs::remove_all(path,ec);}
    } cleanup{folder};
    auto call=[&](Json q,bool ok=true) {
        auto result=local(folder.string(),q);
        if(result.value("ok",false)!=ok) {
            std::cerr<<q.dump()<<" returned "<<result.dump()<<std::endl;
            throw std::runtime_error("unexpected cherry-pick result");
        }
        return result;
    };
    auto status=[&]{return call({{"op","changes"}});};
    auto undo=[&](const Json& result) {
        auto q=result.at("pickUndo");
        q.update({{"op","undoPick"},{"version",status().at("version")},{"confirmed",true}});
        return q;
    };
    auto action=[&](const char* op,Json q) {
        q["op"]=op;q["version"]=status().at("version");return call(q);
    };
    call({{"op","init"}});
    Handle<git_repository,git_repository_free> repo;
    check(git_repository_open(repo.out(),folder.string().c_str()));
    Handle<git_config,git_config_free> config;
    check(git_repository_config(config.out(),repo));
    check(git_config_set_bool(config,"commit.gpgsign",0));
    check(git_config_set_bool(config,"core.autocrlf",0));
    auto commit=[&](const char* file,std::string value,const char* author) {
        std::ofstream(folder/file,std::ios::binary)<<value<<"\n";
        action("stage",{{"path",file}});
        return action("commit",{{"message",value+"\n\ndetails"},{"author",author},{"email","author@example.invalid"}}).value("commit","");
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
    auto base=commit("file","base","Base");
    action("createBranch",{{"target","source"}});
    auto one=commit("file","first","Alice");
    auto skip=commit("skipped","omit","Skipped");
    auto two=commit("file","second","Bob");
    auto version=status().at("version");
    Json q={{"op","replayPreview"},{"action","pick"},{"sha",one},{"picks",Json::array({one,two})},
            {"target","release"},{"createBase",""},{"switch",false},{"version",version},
            {"author","Reviewer"},{"email","review@example.invalid"}};
    auto confirm=[](Json q,const Json& preview) {
        q["op"]="replay";q["confirmed"]=true;q["review"]=preview.at("review");
        q["targetHead"]=preview.at("targetHead");return q;
    };
    auto before=objects();
    auto clean=call(q);
    const auto& steps=clean.at("review").at("steps");
    if(steps.size()!=2 || steps.front().at("author")!="Alice" || steps.back().at("author")!="Bob" ||
       steps.back().at("empty")!=false || clean.at("targetHead")!=base || objects()!=before ||
       status().at("branchTips").contains("release"))return 1;
    for(auto ids:{Json::array({one,one}),Json::array({one}),Json::array({one,"bad"}),
                  Json::array({two,one}),Json::array({one,base})}) {
        auto bad=q;bad["picks"]=ids;bad["sha"]=ids.front();call(bad,false);
    }
    auto apply=confirm(q,clean);
    auto bad=apply;bad["confirmed"]=false;call(bad,false);
    bad=apply;bad.erase("review");call(bad,false);
    bad=apply;bad["review"]["steps"][1]["tree"]=base;call(bad,false);
    bad=apply;bad["target"]="renamed";call(bad,false);
    bad=apply;bad["targetHead"]=two;call(bad,false);
    check(git_config_set_bool(config,"commit.gpgsign",1));call(apply,false);
    check(git_config_set_bool(config,"commit.gpgsign",0));
    if(status().at("branchTips").contains("renamed") || status().at("branchTips").contains("release"))return 2;
    std::ofstream(folder/"work")<<"untracked";
    auto result=call(apply);
    if(!result.value("createdBranch",false) || result.at("picked")!=2 || status().at("version")!=version ||
       !fs::exists(folder/"work") || !fs::exists(folder/"skipped"))return 3;
    call(apply,false);
    auto receipt=undo(result);
    if(receipt.at("target")!="release" || receipt.at("source")!="source" || receipt.at("sourceHead")!=two ||
       receipt.at("previous")!=base || receipt.at("count")!=2 || receipt.at("created")!=true)return 10;
    bad=receipt;bad["confirmed"]=false;call(bad,false);
    bad=receipt;bad["version"]["head"]=base;call(bad,false);
    bad=receipt;bad["previous"]=skip;call(bad,false);
    bad=receipt;bad["nonce"]="copied";call(bad,false);
    bad=receipt;bad["count"]=1;call(bad,false);
    bad=receipt;bad["created"]=false;call(bad,false);
    bad=receipt;bad["sourceHead"]=skip;call(bad,false);
    bad=receipt;bad["target"]="main";call(bad,false);
#ifdef _WIN32
    bad=receipt;bad["pickCheckout"]=Json::object();call(bad,false);
    receipt["pickCheckout"]=call({{"op","changes"},{"rememberCheckout",true}}).at("checkoutReference");
#endif
    std::ofstream(folder/".git/refs/heads/release.lock")<<"locked";call(receipt,false);
    fs::remove(folder/".git/refs/heads/release.lock");
    check(git_config_set_string(config,"branch.release.description","keep me"));call(receipt,false);
    check(git_config_delete_entry(config,"branch.release.description"));
    {
        Cleanup linked{folder.string()+"-linked"};
        Ref branch;
        check(git_branch_lookup(branch.out(),repo,"release",GIT_BRANCH_LOCAL));
        git_worktree_add_options options=GIT_WORKTREE_ADD_OPTIONS_INIT;
        options.ref=branch;
        Handle<git_worktree,git_worktree_free> tree;
        check(git_worktree_add(tree.out(),repo,"held",linked.path.string().c_str(),&options));
        call(receipt,false);
        if(!fs::exists(linked.path/"file") || status().at("branchTips").at("release")!=result.at("commit"))return 11;
        git_worktree_prune_options cleanupOptions=GIT_WORKTREE_PRUNE_OPTIONS_INIT;
        cleanupOptions.flags=GIT_WORKTREE_PRUNE_VALID|GIT_WORKTREE_PRUNE_WORKING_TREE;
        check(git_worktree_prune(tree,&cleanupOptions));
    }
    auto removed=call(receipt);
    if(removed.at("deleted")!="release" || removed.at("commit")!=two || status().at("version")!=version ||
       status().at("branchTips").contains("release") || !fs::exists(folder/"work"))return 12;
    call(receipt,false);
    fs::remove(folder/"work");
    {
        auto switching=q;switching["switch"]=true;
        auto switched=call(confirm(switching,call(switching)));
        if(status().at("version").at("branch")!="release" || fs::exists(folder/"skipped"))return 17;
        auto back=call(undo(switched));
        if(back.at("commit")!=two || status().at("version").at("branch")!="source" ||
           !fs::exists(folder/"skipped") || !status().at("rows").empty() || status().at("branchTips").contains("release"))return 18;
        receipt["version"]=status().at("version");
    }
    // Recreate the same name at exactly the old oid, outside the application.
    // A stale receipt cannot remove this new branch, even if it has no log.
    {
        git_oid tip{};
        check(git_oid_fromstr(&tip,result.value("commit","").c_str()));
        Ref recreated;
        check(git_reference_create(recreated.out(),repo,"refs/heads/release",&tip,0,"independent creation"));
        call(receipt,false);
        check(git_reflog_delete(repo,"refs/heads/release"));
        call(receipt,false);
        if(status().at("branchTips").at("release")!=result.at("commit"))return 13;
    }
    action("checkout",{{"target","release"}});
    auto history=call({{"op","history"}}).at("rows");
    if(history.size()!=3 || history.front().at("author")!="Bob" || history.at(1).at("author")!="Alice" ||
       history.back().at("sha")!=base || fs::exists(folder/"skipped"))return 4;
    action("checkout",{{"target","main"}});
    auto ours=commit("file","local","Current");
    version=status().at("version");
    q.erase("createBase");
    q.update({{"version",version},{"target","main"},{"targetHead",ours},{"compare","source"},{"compareHead",two}});
    before=objects();
    auto first=call(q);
    if(first.at("conflictSha")!=one || first.at("position")!=1 || first.at("conflicts").size()!=1)return 5;
    q["resolutions"][one]={{"baseTree",first.at("baseTree")},{"answers",{{"file",{{"choice","ours"}}}}}};
    auto next=call(q);
    if(next.at("conflictSha")!=two || next.at("position")!=2 || next.at("conflicts").front().at("path")!="file")return 6;
    q["resolutions"][two]={{"baseTree",next.at("baseTree")},{"answers",{{"file",{{"choice","edit"},{"content","combined\n"}}}}}};
    auto resolved=call(q);
    if(objects()!=before || status().at("version")!=version || !status().at("rows").empty() ||
       resolved.at("review").at("steps").front().at("empty")!=true)return 7;
    apply=confirm(q,resolved);
    bad=apply;bad["resolutions"][two]["baseTree"]=base;call(bad,false);
    bad=apply;bad["resolutions"].erase(two);call(bad,false);
    bad=apply;bad["compareHead"]=skip;call(bad,false);
    bad=apply;bad["resolutions"][two]["answers"]["file"]["content"]="changed\n";call(bad,false);
    std::ofstream(folder/".git/refs/heads/source.lock")<<"locked";call(apply,false);
    fs::remove(folder/".git/refs/heads/source.lock");
    std::ofstream(folder/"work")<<"keep";call(apply,false);fs::remove(folder/"work");
    if(status().at("version")!=version || !status().at("rows").empty())return 8;
    auto updated=call(apply);
    std::string value;std::ifstream(folder/"file")>>value;
    history=call({{"op","history"}}).at("rows");
    if(value!="combined" || fs::exists(folder/"skipped") || history.size()!=4 ||
       history.front().at("sha")!=updated.at("commit") || history.at(2).at("sha")!=ours ||
       status().at("branchTips").at("source")!=two || !status().at("rows").empty())return 9;
    auto rollback=undo(updated);
    if(rollback.at("source")!="main" || rollback.at("sourceHead")!=ours || rollback.at("previous")!=ours ||
       rollback.at("count")!=2 || rollback.at("created")!=false)return 14;
    std::ofstream(folder/"file")<<"local edits\n";call(rollback,false);
    std::getline(std::ifstream(folder/"file"),value);
    if(value!="local edits" || status().at("version").at("head")!=updated.at("commit"))return 15;
    std::ofstream(folder/"file",std::ios::binary)<<"combined\n";
    {
        git_oid earlier{};
        check(git_oid_fromstr(&earlier,history.at(1).value("sha","").c_str()));
        Ref tag,remote;
        check(git_reference_create(tag.out(),repo,"refs/tags/protected",&earlier,0,nullptr));
        call(rollback,false);check(git_reference_delete(tag));
        check(git_reference_create(remote.out(),repo,"refs/remotes/origin/shared",&earlier,0,nullptr));
        call(rollback,false);check(git_reference_delete(remote));
    }
    auto reverted=call(rollback);
    std::ifstream(folder/"file")>>value;
    if(reverted.at("commit")!=ours || reverted.at("count")!=2 || status().at("version").at("head")!=ours ||
       value!="local" || !status().at("rows").empty() || status().at("branchTips").at("source")!=two)return 16;
    call(undo(updated),false);
    std::cout<<"Ordered picks, skipped rows, conflicts, undo receipts, worktrees, ref protection and stale previews passed\n";
}
