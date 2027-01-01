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
    auto folder=fs::temp_directory_path()/("mygh-merge-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directories(folder);
    struct Cleanup {
        fs::path path;
        ~Cleanup(){std::error_code ec;fs::remove_all(path,ec);}
    } cleanup{folder};
    auto path=folder.string();
    auto call=[&](Json request,bool success=true) {
        auto result=local(path,request);
        if(result.value("ok",false)!=success) {
            std::cerr<<request.dump()<<" returned "<<result.dump()<<std::endl;
            throw std::runtime_error("unexpected merge response");
        }
        return result;
    };
    auto changes=[&]{return call({{"op","changes"}});};
    auto action=[&](const char* op,Json args) {
        args["op"]=op;args["version"]=changes().at("version");return call(args);
    };
    call({{"op","init"}});
    Handle<git_repository,git_repository_free> repo;
    check(git_repository_open(repo.out(),path.c_str()));
    Handle<git_config,git_config_free> config;
    check(git_repository_config(config.out(),repo));
    check(git_config_set_bool(config,"commit.gpgsign",0));
    Json author={{"author","Fixture"},{"email","merge@example.invalid"},{"message","merge preview"}};
    auto commit=[&](std::string text) {
        std::ofstream(folder/"file.txt")<<text<<"\n";
        action("stage",{{"path","file.txt"}});
        return action("commit",author).at("commit").get<std::string>();
    };
    auto preview=[&](std::string branch,bool squash=false) {
        return action("mergePreview",{{"target",branch},{"squash",squash}});
    };
    auto merge=[&](std::string branch,const Json& plan) {
        Json q=author;
        q.update({{"op","merge"},{"target",branch},{"version",changes().at("version")},{"confirmed",true},
            {"targetHead",plan.at("targetHead")},{"squash",plan.at("mode")=="squash"}});
        return q;
    };
    auto content=[&] {
        std::ifstream input(folder/"file.txt");std::string line;std::getline(input,line);return line;
    };
    auto parents=[&]{
        auto id=changes().at("version").value("head","");
        git_oid oid{};check(git_oid_fromstr(&oid,id.c_str()));
        Commit head;check(git_commit_lookup(head.out(),repo,&oid));
        return git_commit_parentcount(head);
    };
    auto base=commit("base");
    action("createBranch",{{"target","feature"}});
    auto feature=commit("feature version");
    action("checkout",{{"target","main"}});
    {
        Ref ref;git_oid id{};check(git_oid_fromstr(&id,feature.c_str()));
        check(git_reference_create(ref.out(),repo,"refs/remotes/origin/trunk",&id,1,nullptr));
        check(git_config_set_string(config,"remote.origin.url","https://github.com/example/testing.git"));
        check(git_config_set_string(config,"remote.origin.fetch","+refs/heads/*:refs/remotes/origin/*"));
        check(git_config_set_string(config,"branch.main.remote","origin"));
        check(git_config_set_string(config,"branch.main.merge","refs/heads/trunk"));
        auto source=[&] {return call({{"op","syncStatus"}}).at("updateSource");};
        auto update=[&](const Json& from) {
            return Json{{"op","mergePreview"},{"version",changes().at("version")},{"defaultUpdate",from},
                {"target",from.at("target")},{"targetHead",from.at("tip")},{"remote",from.at("kind")=="origin"}};
        };
        check(git_config_set_string(config,"init.defaultbranch","feature"));
        if(source().at("target")!="feature" || source().at("known")!=false)return 83;
        Ref symbolic;
        check(git_reference_symbolic_create(symbolic.out(),repo,"refs/remotes/origin/HEAD","refs/remotes/origin/trunk",1,nullptr));
        auto current=source();
        if(current.at("target")!="main" || current.at("tracked")!=true)return 84;
        call(update(current),false);
        check(git_config_set_string(config,"branch.main.merge","refs/heads/other"));
        auto fallback=source();
        if(fallback.at("target")!="origin/trunk" || fallback.at("tip")!=feature)return 85;
        auto fromRemote=update(fallback);
        if(call(fromRemote).at("mode")!="fastForward")return 86;
        fromRemote["op"]="merge";fromRemote["confirmed"]=true;
        Ref same;
        check(git_reference_create(same.out(),repo,"refs/heads/trunk",&id,1,nullptr));
        call(fromRemote,false); // Same commit but different source.
        if(source().at("target")!="trunk" || source().at("tracked")!=false)return 87;
        check(git_config_set_string(config,"branch.feature.remote","origin"));
        check(git_config_set_string(config,"branch.feature.merge","refs/heads/trunk"));
        auto renamed=update(source());
        if(renamed.at("target")!="feature" || call(renamed).at("mode")!="fastForward")return 88;
        for(auto field:{"squash","remote","originBranch"}) {
            auto invalid=renamed;invalid[field]=true;call(invalid,false);
        }
        renamed["op"]="merge";renamed["confirmed"]=true;
        check(git_config_set_string(config,"branch.trunk.remote","origin"));
        check(git_config_set_string(config,"branch.trunk.merge","refs/heads/trunk"));
        if(source().at("target")!="trunk" || source().at("tracked")!=true)return 89;
        call(renamed,false);
        auto chosen=update(source());
        git_oid earlier{};check(git_oid_fromstr(&earlier,base.c_str()));
        Ref moved;
        check(git_reference_set_target(moved.out(),same,&earlier,nullptr));
        call(chosen,false);
        auto beforeRemoval=update(source());
        check(git_reference_delete(symbolic));
        call(beforeRemoval,false);
        call(chosen,false);
        check(git_reference_delete(moved));
        for(auto key:{"branch.trunk.remote","branch.trunk.merge","branch.feature.remote","branch.feature.merge","init.defaultbranch"})
            check(git_config_delete_entry(config,key));
        check(git_config_set_string(config,"branch.main.merge","refs/heads/trunk"));
        Json request={{"op","mergePreview"},{"target","origin/trunk"},{"remote",true},{"repo","example/testing"},
            {"originBranch","trunk"},{"version",changes().at("version")}};
        auto plan=call(request);
        if(plan.at("targetHead")!=feature || plan.at("mode")!="fastForward")return 81;
        check(git_config_set_string(config,"branch.main.merge","refs/heads/main"));
        call(request,false);
        request.update({{"op","merge"},{"targetHead",feature},{"confirmed",true}});
        call(request,false);
        if(content()!="base" || changes().at("version").at("head")!=base)return 82;
        check(git_config_delete_entry(config,"branch.main.remote"));
        check(git_config_delete_entry(config,"branch.main.merge"));
        check(git_config_delete_entry(config,"remote.origin.url"));
        check(git_config_delete_entry(config,"remote.origin.fetch"));
        check(git_reference_delete(ref));
    }
    auto ff=preview("feature");
    if(ff.at("mode")!="fastForward" || content()!="base" || changes().at("version").at("head").get<std::string>()!=base)return 1;
    auto stale=merge("feature",ff);stale["targetHead"]=base;
    call(stale,false);
    stale["op"]="mergePreview";call(stale,false);
    auto incoming=call({{"op","history"},{"compare","feature"},{"incoming",true},{"mergeStatus",true}});
    if(incoming.at("mergeStatus")!="fastForward" || incoming.at("ahead")!=0 || incoming.at("behind")!=1 || incoming.at("compareHead")!=feature ||
       incoming.at("rows").size()!=1 || incoming.at("rows").front().at("sha")!=feature)return 31;
    call({{"op","history"},{"compare","feature"},{"compareRemote",true}},false);
    call({{"op","history"},{"compare",std::string("feature\0suffix",14)}},false);
    auto unconfirmed=merge("feature",ff);unconfirmed["confirmed"]=false;call(unconfirmed,false);
    auto decision=merge("feature",ff);
    std::ofstream(folder/"untracked.txt")<<"keep";
    call(decision,false);fs::remove(folder/"untracked.txt");
    action("createBranch",{{"target","fast"}});
    auto advanced=call(merge("feature",ff));
    auto current=preview("feature");
    if(content()!="feature version" || current.at("mode")!="current" || current.at("source")!="feature" ||
       current.at("branch")!="fast" || current.at("head")!=feature || current.contains("commit") ||
       advanced.at("source")!="feature" || advanced.at("commit")!=feature || call(merge("feature",ff))!=current ||
       changes().at("version").at("head").get<std::string>()!=feature)return 2;
    for(bool side:{true,false}) {
        auto same=call({{"op","history"},{"compare","feature"},{"incoming",side}});
        if(same.at("ahead")!=0 || same.at("behind")!=0 || !same.at("rows").empty())return 32;
    }
    action("checkout",{{"target","main"}});
    auto currentId=commit("current version");
    {
        Json request={{"op","branchDetails"},{"branch","main"},{"head",currentId},{"compare","feature"},{"expectedCompareHead",feature}};
        auto info=call(request);
        if(info.at("sha")!=feature || info.at("title")!="merge preview" || info.at("author")!="Fixture" ||
           info.contains("email") || info.at("time")<=0 || info.at("ahead")!=1 || info.at("behind")!=1)return 110;
        for(auto op:{"branchDetails","history"}) {
            request["op"]=op;
            call(request);
            for(auto key:{"head","branch","compare","expectedCompareHead"}) {
                auto stale=request;stale[key]="wrong";call(stale,false);
            }
            auto invalid=request;invalid["compare"]=std::string("feature\0extra",13);call(invalid,false);
            invalid["compare"]="";call(invalid,false);
        }
        request["op"]="branchDetails";
        request.erase("expectedCompareHead");call(request,false);
        Ref localName,remoteName;
        git_oid a{},b{};check(git_oid_fromstr(&a,currentId.c_str()));check(git_oid_fromstr(&b,feature.c_str()));
        check(git_reference_create(localName.out(),repo,"refs/heads/origin/same",&a,0,nullptr));
        check(git_reference_create(remoteName.out(),repo,"refs/remotes/origin/same",&b,0,nullptr));
        request["compare"]="origin/same";request["expectedCompareHead"]=currentId;
        auto same=call(request);
        if(same.at("sha")!=currentId || same.at("ahead")!=0 || same.at("behind")!=0)return 111;
        request["compareRemote"]=true;call(request,false);
        request["expectedCompareHead"]=feature;
        if(call(request).at("sha")!=feature)return 112;
        check(git_reference_delete(localName));check(git_reference_delete(remoteName));
    }
    Json batch={{"op","branchCounts"},{"branch","main"},{"head",currentId},
                {"tips",Json::array({currentId,base,feature,feature,std::string(40,'a')})}};
    auto counts=call(batch).at("counts");
    if(counts.size()!=4 || counts.at(currentId)!=Json{{"ahead",0},{"behind",0}} ||
       counts.at(base)!=Json{{"ahead",1},{"behind",0}} || counts.at(feature)!=Json{{"ahead",1},{"behind",1}} ||
       !counts.at(std::string(40,'a')).is_null())return 34;
    batch["head"]=base;call(batch,false);
    batch["head"]=currentId;batch["branch"]="feature";call(batch,false);
    batch["branch"]="main";batch["tips"]=Json::array({"bad"});call(batch,false);
    batch["tips"]=Json::array();
    for(int i=0;i<17;++i)batch["tips"].push_back(base);
    call(batch,false);
    for(bool side:{true,false}) {
        auto split=call({{"op","history"},{"compare","feature"},{"incoming",side}});
        if(split.at("ahead")!=1 || split.at("behind")!=1 || split.at("incoming")!=side ||
           split.at("rows").size()!=1 || split.at("rows").front().at("sha")!=(side?feature:currentId))return 33;
    }
    auto impact=call({{"op","deleteBranchPreview"},{"version",changes().at("version")},{"target","feature"},{"targetHead",feature}});
    if(impact.at("unique")!=1 || impact.at("behind")!=1 || changes().at("branchTips").at("feature")!=feature)return 35;
    call({{"op","deleteBranch"},{"version",changes().at("version")},{"target","feature"},
        {"targetHead",feature},{"confirmed",true}},false);
    auto plan=preview("feature");
    if(plan.at("mode")!="merge" || plan.at("conflicts").size()!=1 || content()!="current version" ||
       !changes().at("rows").empty())return 3;
    auto raw=plan.at("conflicts").at(0).value("content","");
    if(raw.find("<<<<<<<")==std::string::npos || raw.find("|||||||")==std::string::npos || raw.find("base")==std::string::npos)return 4;
    auto q=merge("feature",plan);
    call(q,false);
    q["answers"]["file.txt"]={{"choice","edit"},{"content",raw}};
    call(q,false);
    if(!changes().at("rows").empty() || content()!="current version")return 5;
    q["answers"]["file.txt"]["content"]="reviewed text\n";
    check(git_config_set_bool(config,"commit.gpgsign",1));
    call(q,false);
    if(content()!="current version" || !changes().at("rows").empty())return 8;
    check(git_config_set_bool(config,"commit.gpgsign",0));
    call(q);
    if(content()!="reviewed text" || parents()!=2 || !changes().at("rows").empty())return 6;
    action("checkout",{{"target","feature"}});
    commit("third version");
    action("checkout",{{"target","main"}});
    auto squash=preview("feature",true);
    q=merge("feature",squash);
    q["answers"]["file.txt"]={{"choice","theirs"}};
    call(q);
    if(content()!="third version" || parents()!=1 || !changes().at("rows").empty())return 7;
    action("createBranch",{{"target","binary"}});
    commit(std::string("new\0data",8));
    action("checkout",{{"target","main"}});
    commit(std::string("local\0data",10));
    auto binary=preview("binary");
    if(binary.at("conflicts").size()!=1 || binary.at("conflicts")[0].contains("content"))return 9;
    q=merge("binary",binary);
    q["answers"]["file.txt"]={{"choice","edit"},{"content","text"}};
    call(q,false);
    q["answers"]["file.txt"]={{"choice","theirs"}};
    call(q);
    if(content()!=std::string("new\0data",8) || parents()!=2)return 10;
    action("createBranch",{{"target","remove-file"}});
    fs::remove(folder/"file.txt");
    action("stage",{{"path","file.txt"}});
    action("commit",author);
    action("checkout",{{"target","main"}});
    commit("restore as text");
    auto deletion=preview("remove-file");
    if(deletion.at("conflicts").size()!=1 || deletion.at("conflicts")[0].at("theirs")!=false)return 11;
    q=merge("remove-file",deletion);
    q["answers"]["file.txt"]={{"choice","theirs"}};
    call(q);
    if(fs::exists(folder/"file.txt") || parents()!=2 || !changes().at("rows").empty())return 12;
    // Compare against a non-tip change, with a same-named local branch and
    // origin tracking ref. Copy only the selected patch, never the later one.
    auto start=changes().at("version").value("head","");
    action("createBranch",{{"target","copy-source"}});
    auto selected=commit("selected");
    auto last=commit("not selected");
    action("checkout",{{"target","main"}});
    action("createBranch",{{"target","copy-other"}});
    action("checkout",{{"target","main"}});
    auto track=[&](const std::string& sha) {
        git_oid target{};check(git_oid_fromstr(&target,sha.c_str()));
        Ref ref;
        check(git_reference_create(ref.out(),repo,"refs/remotes/origin/copy-source",&target,1,nullptr));
    };
    track(last);
    Json pick=author;
    pick.update({{"op","replayPreview"},{"action","pick"},{"compare","copy-source"},
        {"compareHead",last},{"compareRemote",false},{"target","main"},{"targetHead",start},
        {"sha",selected},{"version",changes().at("version")},{"switch",false}});
    auto pickedPlan=call(pick);
    if(!pickedPlan.at("conflicts").empty() || fs::exists(folder/"file.txt"))return 35;
    for(auto invalid: {start,feature,currentId}) {
        auto bad=pick;bad["sha"]=invalid;call(bad,false);
    }
    auto bad=pick;bad["action"]="revert";call(bad,false);
    bad=pick;bad.erase("compare");call(bad,false);
    bad=pick;bad["target"]="copy-source";bad["targetHead"]=last;call(bad,false);
    bad=pick;bad["compareRemote"]=true;call(bad,false);
    bad=pick;bad["compareHead"]=selected;call(bad,false);
    bad=pick;bad["targetHead"]=base;call(bad,false);
    bad=pick;bad["mainline"]=1;call(bad,false);
    {
        auto fresh=pick;
        fresh["createBase"]="copy-other";fresh["target"]="backport/selected";
        auto plan=call(fresh);
        if(!plan.at("conflicts").empty() || changes().at("branchTips").contains("backport/selected"))return 40;
        for(auto name:{"main","copy-other","copy-source","refs/heads/new","../bad","@"}) {
            auto invalid=fresh;invalid["target"]=name;call(invalid,false);
        }
        for(auto name:{"","missing","copy-source","../invalid"}) {
            auto invalid=fresh;invalid["createBase"]=name;call(invalid,false);
        }
        fresh["op"]="replay";fresh["message"]=plan.at("message");
        call(fresh,false);
        fresh["confirmed"]=true;
        for(auto locked:{"refs/heads/copy-other","refs/heads/backport/selected","refs/heads/copy-source"}) {
            Handle<git_transaction,git_transaction_free> lock;
            check(git_transaction_new(lock.out(),repo));
            check(git_transaction_lock_ref(lock,locked));
            call(fresh,false);
        }
        git_oid id{};check(git_oid_fromstr(&id,last.c_str()));
        Ref concurrent;
        check(git_reference_create(concurrent.out(),repo,"refs/heads/backport/selected",&id,0,nullptr));
        call(fresh,false);
        if(changes().at("branchTips").at("backport/selected")!=last)return 41;
        check(git_reference_delete(concurrent));
        Ref moved;
        check(git_reference_create(moved.out(),repo,"refs/heads/copy-other",&id,1,nullptr));
        call(fresh,false);
        check(git_oid_fromstr(&id,start.c_str()));
        Ref restored;
        check(git_reference_create(restored.out(),repo,"refs/heads/copy-other",&id,1,nullptr));
        std::ofstream(folder/"untracked.txt")<<"keep";
        auto switching=fresh;switching["switch"]=true;call(switching,false);
        auto done=call(fresh);
        auto after=changes();
        if(!done.value("createdBranch",false) || after.at("version")!=pick.at("version") ||
           after.at("branchTips").at("backport/selected")!=done.at("commit") || after.at("branchTips").at("copy-other")!=start ||
           !fs::exists(folder/"untracked.txt") || fs::exists(folder/"file.txt"))return 42;
        call(fresh,false);
        fs::remove(folder/"untracked.txt");
    }
    pick["op"]="replay";pick["message"]=pickedPlan.at("message");
    call(pick,false);
    pick["confirmed"]=true;
    std::ofstream(folder/"untracked.txt")<<"keep";
    call(pick,false);
    auto other=pick;other["target"]="copy-other";
    auto copied=call(other);
    if(changes().at("branchTips").at("copy-other")!=copied.at("commit") ||
       !fs::exists(folder/"untracked.txt") || fs::exists(folder/"file.txt"))return 36;
    fs::remove(folder/"untracked.txt");
    pick["compareRemote"]=true;pick["compare"]="origin/copy-source";
    auto remotePreview=pick;remotePreview["op"]="replayPreview";
    call(remotePreview);
    track(selected);call(pick,false);
    track(last);
    {
        Handle<git_transaction,git_transaction_free> lock;
        check(git_transaction_new(lock.out(),repo));
        check(git_transaction_lock_ref(lock,"refs/remotes/origin/copy-source"));
        call(pick,false);
    }
    if(changes().at("version")!=pick.at("version") || fs::exists(folder/"file.txt"))return 37;
    auto done=call(pick);
    if(content()!="selected" || parents()!=1 || !changes().at("rows").empty() ||
       changes().at("branchTips").at("copy-source")!=last || changes().at("version").at("head")!=done.at("commit"))return 38;
    git_oid unchanged{};
    check(git_reference_name_to_id(&unchanged,repo,"refs/remotes/origin/copy-source"));
    if(oid(&unchanged)!=last)return 39;
    call(pick,false);
    std::cout<<"Preview, stale targets, fast-forward, diff3, manual conflict and squash passed\n";
}
