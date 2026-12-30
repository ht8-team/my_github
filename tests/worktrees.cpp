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
    const auto root=fs::temp_directory_path()/("mygh-trees-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    auto main=root/"main",linked=root/"second checkout",moved=root/"moved";
    fs::create_directories(main);
    struct Cleanup {
        fs::path dir;
        ~Cleanup(){std::error_code ec;fs::remove_all(dir,ec);}
    } cleanup{root};
    auto call=[](const fs::path& path,Json q) {
        auto r=local(path.string(),q);
        if(!r.value("ok",false))throw std::runtime_error(r.dump());
        return r;
    };
    auto list=[&](const fs::path& path){return call(path,{{"op","worktrees"}}).at("worktrees");};
    call(main,{{"op","init"}});
    if(list(main).size()!=1)return 1;
    std::ofstream(main/"layout.txt")<<"original\n";
    auto change=[&](const fs::path& path,const char* op) {
        auto version=call(path,{{"op","changes"}}).at("version");
        return call(path,{{"op",op},{"version",version},{"path","layout.txt"},{"message","Layout"},
                          {"author","Alice"},{"email","alice@example.invalid"}});
    };
    change(main,"stage");change(main,"commit");
    {
        Handle<git_repository,git_repository_free> repo;
        check(git_repository_open(repo.out(),main.string().c_str()));
        Handle<git_worktree,git_worktree_free> tree;
        check(git_worktree_add(tree.out(),repo,"topic",linked.string().c_str(),nullptr));
        check(git_worktree_lock(tree,"held for review"));
    }
    auto trees=list(main);
    auto fail=[&](int line) {
        std::cerr<<"Worktree check failed at "<<line<<" "<<trees.dump()<<std::endl;return 2;
    };
    if(trees.size()!=2 || !trees[0].value("main",false) || !trees[0].value("current",false) ||
       !trees[1].value("locked",false) || trees[1].at("identity").at("branch")!="topic" ||
       trees[1].at("identity").at("head")!=trees[0].at("identity").at("head"))return fail(__LINE__);
    auto back=list(linked);
    if(back.size()!=2 || back[0].at("identity")!=trees[0].at("identity") || !back[1].at("current").get<bool>()) {
        std::cerr<<back.dump()<<std::endl;return fail(__LINE__);
    }
    auto query=Json{{"op","changes"},{"worktreeTarget",trees[1].at("identity")},{"branchActivity",true}};
    std::ofstream(main/"layout.txt")<<"original plus draft\n";
    std::ofstream(linked/"layout.txt")<<"second version\n";
    change(linked,"stage");
    if(call(linked,query).at("staged")!=1 || local(main.string(),query).at("ok") ||
       call(main,{{"op","changes"}}).at("staged")!=0)return fail(__LINE__);
    Json inspect={{"op","repositorySummary"},{"worktreeTarget",trees[1].at("identity")}};
    auto linkedSummary=call(linked,inspect);
    if(linkedSummary.at("changed")!=1 || linkedSummary.at("branch")!="topic" ||
       linkedSummary.contains("rows") || local(main.string(),inspect).at("ok"))return fail(__LINE__);
    change(linked,"commit");
    if(local(linked.string(),query).at("ok") || local(linked.string(),inspect).at("ok"))return fail(__LINE__);
    auto version=call(main,{{"op","changes"}}).at("version");
    auto head=version.value("head","");
    Json create={{"op","addWorktree"},{"version",version},{"parent",root.string()},{"name","review copy"},
                 {"mode","new"},{"target","feature/review"},{"expectedTip",head}};
    auto reject=[&](Json q) {return !local(main.string(),q).value("ok",false);};
    for(auto invalid:{"../other",".git","main","NUL","dir/name","folder."}) {
        auto q=create;q["name"]=invalid;
        if(!reject(q))return fail(__LINE__);
    }
    auto separate=create;separate["separate"]=true;
    for(const auto& parent:{main,linked}) {
        auto nested=separate;nested["parent"]=parent.string();
        if(!reject(nested) || fs::exists(parent/"review copy"))return fail(__LINE__);
    }
    separate["plan"]=call(main,separate).at("plan");
    separate["confirmed"]=true;separate.erase("separate");
    if(!reject(separate))return fail(__LINE__);
    auto occupied=create;occupied["mode"]="local";occupied["target"]="topic";
    occupied["expectedTip"]=list(main)[1].at("identity").at("head");
    if(!reject(occupied))return fail(__LINE__);
    // Route before asking to stash changes, even when both directories have edits.
    Json follow={{"op","checkout"},{"version",version},{"target","topic"},{"expectedTip",occupied.at("expectedTip")},
                 {"followWorktree",true}};
    auto other=call(main,follow).at("branchWorktree");
    if(!other.value("locked",false) || other.at("identity")!=list(linked)[1].at("identity"))return fail(__LINE__);
    auto outdated=follow;outdated["expectedTip"]=head;
    if(!reject(outdated))return fail(__LINE__);
    auto reverse=follow;reverse["version"]=call(linked,{{"op","changes"}}).at("version");
    reverse["target"]=version.at("branch");reverse["expectedTip"]=head;
    if(!call(linked,reverse).at("branchWorktree").value("main",false))return fail(__LINE__);
    auto untouched=call(main,{{"op","changes"}});
    if(untouched.at("rows").size()!=1 || untouched.at("version")!=version || !untouched.at("stashes").empty())
        return fail(__LINE__);
    auto plan=call(main,create).at("plan");
    auto checkout=root/"review copy";
    if(fs::exists(checkout) || call(main,{{"op","changes"}}).at("branchTips").contains("feature/review"))return fail(__LINE__);
    create["confirmed"]=true;
    if(!reject(create))return fail(__LINE__);
    create["plan"]=plan;
    auto stale=create;stale["plan"]["tip"]="stale";
    if(!reject(stale) || fs::exists(checkout))return fail(__LINE__);
    fs::create_directory(checkout);
    if(!reject(create) || !fs::is_empty(checkout))return fail(__LINE__);
    fs::remove(checkout);
    auto added=call(main,create);
    if(added.at("identity").at("branch")!="feature/review" || !fs::equivalent(checkout,fs::u8path(added.value("path",""))) ||
       !call(checkout,{{"op","changes"},{"worktreeTarget",added.at("identity")}}).at("rows").empty() ||
       call(main,{{"op","changes"}}).at("version")!=version || !reject(create))return fail(__LINE__);
    {
        Handle<git_repository,git_repository_free> repo;
        check(git_repository_open(repo.out(),main.string().c_str()));
        git_oid base{};
        check(git_oid_fromstr(&base,head.c_str()));
        Ref spare,tracking;
        check(git_reference_create(spare.out(),repo,"refs/heads/spare",&base,0,"spare"));
        Handle<git_remote,git_remote_free> origin;
        check(git_remote_create(origin.out(),repo,"origin","https://github.com/example/worktree-fixture.git"));
        check(git_reference_create(tracking.out(),repo,"refs/remotes/origin/review",&base,0,"remote tracking"));
    }
    for(std::string mode:{"local","origin"}) {
        std::string branch=mode=="local"?"spare":"review";
        auto q=create;q.erase("confirmed");q.erase("plan");
        q["target"]=branch;q["name"]=mode;q["mode"]=mode;
        q["plan"]=call(main,q).at("plan");q["confirmed"]=true;
        auto next=call(main,q);
        if(next.at("identity").at("branch")!=branch || next.at("identity").at("head")!=head ||
           next.contains("warning") || !fs::is_regular_file(root/mode/"layout.txt"))return fail(__LINE__);
    }
    {
        Handle<git_repository,git_repository_free> repo;
        check(git_repository_open(repo.out(),main.string().c_str()));
        Ref tracking,upstream;
        check(git_branch_lookup(tracking.out(),repo,"review",GIT_BRANCH_LOCAL));
        check(git_branch_upstream(upstream.out(),tracking));
        if(std::string(git_reference_name(upstream))!="refs/remotes/origin/review")return fail(__LINE__);
        auto summary=[&]{return call(root/"origin",{{"op","repositorySummary"}});};
        auto state=summary();
        if(state.at("upstream")!="origin/review" || state.at("changed")!=0 || state.at("ahead")!=0 ||
           state.at("behind")!=0 || state.contains("inferred"))return fail(__LINE__);
        check(git_branch_set_upstream(tracking,nullptr));
        if(!summary().value("inferred",false))return fail(__LINE__);
        Handle<git_config,git_config_free> config;
        check(git_repository_config(config.out(),repo));
        check(git_config_set_string(config,"branch.review.remote","origin"));
        check(git_config_set_string(config,"branch.review.merge","refs/heads/gone"));
        if(summary().contains("upstream"))return fail(__LINE__);
        check(git_branch_set_upstream(tracking,"origin/review"));
    }
    Json rename={{"op","renameWorktree"},{"version",version},{"tree",added.at("identity")},{"name","renamed copy"}};
    auto blocked=rename;
    for(auto& row:list(main)) {
        if(!row.value("main",false) && !row.value("locked",false))continue;
        blocked["tree"]=row.at("identity");
        if(!reject(blocked))return fail(__LINE__);
    }
    for(auto invalid:{"..","../escape","drive:name","NUL","main","review copy",".git"}) {
        blocked=rename;blocked["name"]=invalid;
        if(!reject(blocked))return fail(__LINE__);
    }
    auto admin=fs::u8path(added.at("identity").value("gitDir",""));
    {
        auto record=admin/"FETCH_HEAD";
        auto activity=[&](const fs::path& path,const char* op) {
            return call(path,{{"op",op},{"branchActivity",true}});
        };
        {std::ofstream empty(record);}
        if(activity(checkout,"changes").contains("lastFetched"))return fail(__LINE__);
        std::ofstream(record)<<head<<"\t\tprivate-fetch-fixture\n";
        auto state=activity(checkout,"changes");
        auto stamp=state.value("lastFetched",0LL);
        if(stamp<=0 || state.dump().find("private-fetch-fixture")!=std::string::npos ||
           activity(main,"changes").contains("lastFetched") || activity(checkout,"history").value("lastFetched",0LL)!=stamp ||
           call(checkout,{{"op","changes"}}).contains("lastFetched"))return fail(__LINE__);
        fs::remove(record);
        fs::create_directory(record);
        if(activity(checkout,"history").contains("lastFetched"))return fail(__LINE__);
        fs::remove(record);
    }
    auto destination=root/"renamed copy";
    auto confirm=[&] {
        rename.erase("confirmed");rename.erase("plan");
        rename["plan"]=call(main,rename).at("plan");rename["confirmed"]=true;
    };
    confirm();
    if(!fs::is_directory(checkout) || fs::exists(destination))return fail(__LINE__);
    for(auto marker:{"index.lock","gitdir.lock","locked","MERGE_HEAD"}) {
        std::ofstream(admin/marker)<<head<<"\n";
        if(!reject(rename) || !fs::exists(admin/marker) || !fs::exists(checkout) || fs::exists(destination))return fail(__LINE__);
        fs::remove(admin/marker);
    }
    fs::create_directory(destination);
    if(!reject(rename) || !fs::is_empty(destination))return fail(__LINE__);
    fs::remove(destination);
    // Simulate a different checkout at the same path with identical Git links.
    fs::rename(checkout,root/"held");
    fs::create_directory(checkout);
    fs::copy_file(root/"held"/".git",checkout/".git");
    if(!reject(rename) || !fs::exists(checkout/".git") || fs::exists(destination))return fail(__LINE__);
    fs::remove(checkout/".git");fs::remove(checkout);
    fs::rename(root/"held",checkout);
    std::ofstream(checkout/"layout.txt")<<"staged\n";change(checkout,"stage");
    if(!reject(rename))return fail(__LINE__);
    confirm();
    std::ofstream(checkout/"layout.txt")<<"unstaged\n";
    std::ofstream(checkout/"draft.txt")<<"untracked\n";
    auto movedTree=call(main,rename);
    if(!fs::equivalent(destination,fs::u8path(movedTree.value("path",""))) ||
       movedTree.at("identity").at("gitDir")!=added.at("identity").at("gitDir") ||
       fs::exists(checkout) || fs::exists(admin/"gitdir.lock") || fs::exists(admin/"index.lock") ||
       !reject(rename))return fail(__LINE__);
    auto status=call(destination,{{"op","changes"},{"worktreeTarget",movedTree.at("identity")}});
    // A partially staged file contributes two rows to the core API. The
    // Windows list combines them, while the untracked draft has its own row.
    int stagedRows=0,unstagedRows=0,draftRows=0;
    for(const auto& item:status.at("rows")) {
        if(item.at("path")=="layout.txt" && item.at("partial")==true) {
            if(item.at("staged")==true)++stagedRows;else ++unstagedRows;
        }
        if(item.at("path")=="draft.txt" && item.at("staged")==false)++draftRows;
    }
    if(status.at("staged")!=1 || status.at("rows").size()!=3 || stagedRows!=1 || unstagedRows!=1 || draftRows!=1 ||
       status.at("version").at("branch")!="feature/review")return fail(__LINE__);
    for(auto file:{"layout.txt","draft.txt"}) {
        std::ifstream input(destination/file);
        std::string body;
        if(!std::getline(input,body) || body!=(std::string(file)=="layout.txt"?"unstaged":"untracked"))return fail(__LINE__);
    }
    auto again=Json{{"op","renameWorktree"},{"tree",movedTree.at("identity")},{"version",status.at("version")},{"name","review copy"}};
    again["plan"]=call(destination,again).at("plan");again["confirmed"]=true;
    auto restored=call(destination,again);
    if(restored.at("identity")!=added.at("identity") || fs::exists(destination) ||
       call(checkout,{{"op","changes"}}).at("version")!=status.at("version"))return fail(__LINE__);
    // Exercise removal with real index, untracked and ignored contents.
    auto removal=Json{{"op","removeWorktree"},{"version",version},{"tree",restored.at("identity")}};
    for(const auto& row:list(main))if(row.value("main",false) || row.value("locked",false)) {
        auto bad=removal;bad["tree"]=row.at("identity");
        if(!reject(bad))return fail(__LINE__);
    }
    auto previewRemoval=[&] {
        removal.erase("confirmed");removal.erase("plan");
        removal["plan"]=call(main,removal).at("plan");removal["confirmed"]=true;
    };
    previewRemoval();
    if(!reject(removal) || !fs::exists(checkout) || fs::exists(main/".git"/"mygithub-removed"))return fail(__LINE__);
    removal["includeChanges"]=true;
    std::ofstream(checkout/".gitignore")<<"cache.bin\n";std::ofstream(checkout/"cache.bin")<<"ignored";
    if(!reject(removal) || !fs::exists(checkout/"draft.txt"))return fail(__LINE__);
    previewRemoval();
    auto details=removal.at("plan").at("receipt").at("details");
    if(details.at("tracked")!=1 || details.at("untracked")!=2 || details.at("ignored")!=1)return fail(__LINE__);
    for(auto lock:{"locked","index.lock","HEAD.lock","gitdir.lock","MERGE_HEAD"}) {
        std::ofstream(admin/lock)<<head<<"\n";
        if(!reject(removal) || !fs::exists(checkout) || !fs::exists(admin/lock))return fail(__LINE__);
        fs::remove(admin/lock);
    }
    auto removed=call(main,removal);
    auto slot=fs::u8path(removed.value("archive",""));
    if(fs::exists(checkout) || fs::exists(admin) || !fs::exists(slot/"registration"/"index") ||
       !fs::exists(slot/"files"/"draft.txt") || !fs::exists(slot/"files"/"cache.bin") ||
       !fs::exists(slot/"gitlink") || fs::exists(slot/"files"/".git") || !reject(removal) ||
       list(main).size()!=4 || call(main,{{"op","changes"}}).at("version")!=version)return fail(__LINE__);
    auto recover=Json{{"op","restoreWorktree"},{"version",version},{"receipt",removed.at("receipt")}};
    recover["plan"]=call(main,recover).at("plan");recover["confirmed"]=true;
    fs::create_directory(checkout);std::ofstream(checkout/"other")<<"occupied";
    if(!reject(recover) || !fs::exists(checkout/"other") || !fs::exists(slot/"files"))return fail(__LINE__);
    fs::remove(checkout/"other");fs::remove(checkout);
    {
        Handle<git_repository,git_repository_free> repo;
        check(git_repository_open(repo.out(),main.string().c_str()));
        auto moveTip=[&](const std::string& sha) {
            git_oid next{};Ref reference;
            check(git_oid_fromstr(&next,sha.c_str()));
            check(git_reference_create(reference.out(),repo,"refs/heads/feature/review",&next,1,"fixture: move archived branch"));
        };
        auto changed=call(linked,{{"op","changes"}}).at("version").value("head","");
        if(changed==head)return fail(__LINE__);
        moveTip(changed);
        if(!reject(recover) || fs::exists(checkout) || !fs::exists(slot/"files"/"draft.txt"))return fail(__LINE__);
        moveTip(head);
    }
    auto commonRecord=slot/"registration"/"commondir";
    fs::rename(commonRecord,slot/"saved-common");
    std::ofstream(commonRecord)<<main.string()<<"\n";
    if(!reject(recover) || fs::exists(checkout))return fail(__LINE__);
    fs::remove(commonRecord);fs::rename(slot/"saved-common",commonRecord);
    auto altered=recover;altered["receipt"]["id"]="../other";
    if(!reject(altered))return fail(__LINE__);
    fs::create_directory(admin);
    if(!reject(recover) || !fs::is_empty(admin))return fail(__LINE__);
    fs::remove(admin);
    std::ofstream(slot/"registration"/"locked")<<"busy";
    if(!reject(recover))return fail(__LINE__);
    fs::remove(slot/"registration"/"locked");
    call(main,recover);
    if(!reject(recover) || list(main).size()!=5 || fs::exists(slot) || !fs::exists(checkout/"cache.bin") ||
       call(checkout,{{"op","changes"},{"worktreeTarget",restored.at("identity")}}).at("version")!=status.at("version"))
        return fail(__LINE__);
    // Confirm an offline checkout has not returned before moving its registration.
    fs::rename(checkout,root/"elsewhere");
    Json offline;
    for(const auto& row:list(main))if(row.contains("missingTree"))offline=row.at("missingTree");
    if(!offline.is_object())return fail(__LINE__);
    auto missingBranch=follow;missingBranch["target"]="feature/review";missingBranch["expectedTip"]=head;
    auto missingRow=call(main,missingBranch).at("branchWorktree");
    if(missingRow.at("missingTree")!=offline || missingRow.at("reservedBranch")!="feature/review")return fail(__LINE__);
    if(!reject({{"op","renameBranch"},{"source","feature/review"},{"sourceHead",head},{"target","offline"},
                {"version",version},{"confirmed",true}}))return fail(__LINE__);
    for(auto op:{"deleteBranchPreview","deleteBranch"})
        if(!reject({{"op",op},{"target","feature/review"},{"targetHead",head},{"version",version},{"confirmed",true}}))
            return fail(__LINE__);
    fs::create_directory(checkout);std::ofstream(checkout/"replacement")<<"keep";
    if(!reject(missingBranch) || !fs::exists(checkout/"replacement"))return fail(__LINE__);
    fs::remove(checkout/"replacement");fs::remove(checkout);
    removal["tree"]=offline;removal["checkoutBranch"]="feature/review";removal["checkoutTip"]=head;
    previewRemoval();
    auto different=removal;different["checkoutBranch"]="spare";
    if(!reject(different) || !fs::exists(admin))return fail(__LINE__);
    different=removal;different["checkoutTip"]=occupied.at("expectedTip");
    if(!reject(different) || !fs::exists(admin))return fail(__LINE__);
    fs::rename(root/"elsewhere",checkout);
    if(!reject(removal) || !fs::exists(checkout/"draft.txt") ||
       call(main,missingBranch).at("branchWorktree").at("identity")!=restored.at("identity"))return fail(__LINE__);
    fs::rename(checkout,root/"elsewhere");
    previewRemoval();auto pruned=call(main,removal);
    if(fs::exists(admin) || !fs::exists(root/"elsewhere"/"layout.txt") || list(main).size()!=4)return fail(__LINE__);
    auto freeBranch=local(main.string(),missingBranch);
    if(!freeBranch.value("chooseStrategy",false) || freeBranch.contains("branchWorktree"))return fail(__LINE__);
    auto undoMissing=Json{{"op","restoreWorktree"},{"version",version},{"receipt",pruned.at("receipt")}};
    undoMissing["plan"]=call(main,undoMissing).at("plan");undoMissing["confirmed"]=true;
    call(main,undoMissing);
    if(fs::exists(checkout) || !fs::exists(admin) || list(main).size()!=5)return fail(__LINE__);
    fs::rename(root/"elsewhere",checkout);
    if(call(checkout,{{"op","changes"}}).at("version")!=status.at("version"))return fail(__LINE__);
    // The temp directory can use an 8.3 alias on Windows. Compare the
    // registered path to its pre-move value even after the folder is gone.
    auto registered=query.at("worktreeTarget").at("path");
    if(!fs::equivalent(fs::u8path(registered.get<std::string>()),linked))return fail(__LINE__);
    fs::rename(linked,moved);
    trees=list(main);
    auto unavailable=[&] {
        for(auto& row:trees)if(row.at("path")==registered)
            return row.value("unavailable",false) && !row.contains("identity");
        return false;
    };
    if(trees.size()!=5 || !unavailable() || !reject(follow))return fail(__LINE__);
    if(!reject(occupied))return fail(__LINE__);
    auto reserved=create;reserved.erase("plan");reserved.erase("confirmed");
    reserved["name"]="second checkout";reserved["target"]="new-review";
    if(!reject(reserved))return fail(__LINE__);
#ifdef _WIN32
    reserved["name"]="SECOND CHECKOUT";
    if(!reject(reserved))return fail(__LINE__);
#endif
    if(local(linked.string(),query).at("ok"))return fail(__LINE__);
    fs::create_directories(linked);
    call(linked,{{"op","init"}});
    trees=list(main);
    if(!unavailable() || local(linked.string(),query).at("ok"))return fail(__LINE__);
    return 0;
}
