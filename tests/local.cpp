#include "local.hpp"
#include <git2.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <chrono>
using namespace mygh;
namespace fs=std::filesystem;
int main() {
    auto folder=fs::temp_directory_path()/("mygh-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    const auto path=folder.string();
    git_libgit2_init();
    struct Cleanup {
        fs::path path;
        ~Cleanup(){git_libgit2_shutdown();std::error_code ec;fs::remove_all(path,ec);}
    } cleanup{folder};
    git_repository* repo=nullptr;
    fs::create_directories(folder);
    auto inspect=[](const fs::path& p){
        return local(p.string(),{{"op","inspectRepository"}}).value("kind","");
    };
    auto drop=[](const fs::path& p){return local(p.string(),{{"op","droppedFolder"}});};
    if(drop(folder).value("kind","")!="plain" || drop(folder/"absent").contains("root"))return 110;
    if(inspect(folder)!="plain" || inspect(folder/"absent")!="unavailable" ||
       inspect("relative")!="" || fs::exists(folder/".git"))return 84;
    if(git_repository_init(&repo,(folder/"bare.git").string().c_str(),1))return 85;
    git_repository_free(repo);repo=nullptr;
    if(inspect(folder/"bare.git")!="bare" || drop(folder/"bare.git").contains("root"))return 86;
    fs::remove_all(folder/"bare.git");
    if(!local(path,{{"op","changes"}}).value("missing",false) || !local(path,{{"op","init"},{"checked",true}}).at("ok") ||
       local(path,{{"op","init"}}).at("ok") || git_repository_open(&repo,path.c_str()))return 1;
    fs::create_directory(folder/"subfolder");
    auto nestedDrop=drop(folder/"subfolder");
    if(nestedDrop.value("root","")!=path || nestedDrop!=drop(folder) || nestedDrop.contains("rows") ||
       drop(folder/".git").contains("root") || drop(folder/".git"/"objects").contains("root") ||
       drop(folder/".git"/"HEAD").contains("root"))return 111;
    if(inspect(folder)!="worktree" || inspect(folder/"subfolder")!="nested" ||
       inspect(folder/".git")=="worktree" ||
       local((folder/"subfolder").string(),{{"op","init"},{"checked",true}}).at("ok") || fs::exists(folder/"subfolder"/".git"))return 87;
    fs::remove(folder/"subfolder");
    git_config* config=nullptr;
    if(git_repository_config(&config,repo) || git_config_set_string(config,"user.name","Local Fixture") ||
       git_config_set_string(config,"user.email","fixture@example.invalid") || git_config_set_bool(config,"commit.gpgsign",0))return 2;
    git_config_free(config);
    git_repository_free(repo);
    auto call=[&](Json q){
        auto r=local(path,q);
        if(!r.at("ok"))throw std::runtime_error(r.dump());
        return r;
    };
    auto changes=[&]{return call({{"op","changes"}});};
    auto write=[&](std::string op){return call({{"op",op},{"path","a[1].txt"},{"message","Initial change"},{"version",changes().at("version")}});};
    std::ofstream(folder/"a[1].txt")<<"v1\n";
    auto summary=[&]{return call({{"op","repositorySummary"}});};
    auto initial=summary();
    if(!initial.value("unborn",false) || initial.at("changed")!=1 || initial.contains("rows") ||
       initial.contains("author") || initial.contains("origin") || initial.contains("ahead") ||
       local((folder/".git").string(),{{"op","repositorySummary"}}).value("ok",false))return 100;
    auto start=changes();
    if(start.at("rows").size()!=1)return 3;
    auto account=[&]{return call({{"op","repositoryAccount"}});};
    auto unseen=account();
    if(unseen.at("version")!=start.at("version") || unseen.value("author","")!="Local Fixture" ||
       unseen.value("email","")!="fixture@example.invalid" || unseen.contains("rows") ||
       unseen.at("signingPolicy")!=start.at("signingPolicy") ||
       local((folder/".git").string(),{{"op","repositoryAccount"}}).value("ok",false))return 104;
    if(call({{"op","diff"},{"path","a[1].txt"}}).at("text").get<std::string>().find("+v1")==std::string::npos)return 4;
    write("stage");
    if(local(path,{{"op","commit"},{"message","stale"},{"version",start.at("version")}}).at("ok"))return 5;
    write("unstage");
    if(changes().at("staged")!=0)return 6;
    write("stage");
    auto first=call({{"op","commit"},{"version",changes().at("version")},{"message","Initial change"},
        {"author","Sample Author"},{"email","sample@example.invalid"}}).at("commit");
    if(call({{"op","history"}}).at("rows").at(0).at("detail").get<std::string>().find("Sample Author")!=0 ||
        changes().value("author","")!="Local Fixture")return 18;
    if(!changes().at("rows").empty())return 7;
    if(git_repository_open(&repo,path.c_str()))return 8;
    git_oid id{};
    git_commit* commit=nullptr;
    git_reference* branch=nullptr;
    if(git_oid_fromstr(&id,first.get<std::string>().c_str()) || git_commit_lookup(&commit,repo,&id) ||
        git_branch_create(&branch,repo,"topic",commit,0))return 9;
    git_reflog* reflog=nullptr;
    git_signature* actor=nullptr;
    if(git_reflog_read(&reflog,repo,"HEAD") || git_signature_default(&actor,repo))return 85;
    if(git_reflog_append(reflog,&id,actor,"checkout: moving from refs/heads/topic to main") ||
       git_reflog_write(reflog) ||
       call({{"op","changes"},{"branchActivity",true}}).at("recentBranches")!=Json::array({"topic"}))return 106;
    for(auto movement:{"checkout: moving from main to topic","checkout: moving from topic to gone",
                      "checkout: moving from gone to topic","checkout: moving from topic to main"})
        if(git_reflog_append(reflog,&id,actor,movement))return 86;
    if(git_reflog_write(reflog))return 87;
    git_reflog_free(reflog);git_signature_free(actor);
    auto activity=call({{"op","changes"},{"branchActivity",true}});
    if(activity.at("displayDefault")!="main" || activity.at("defaultBranch")!="" ||
       activity.at("recentBranches")!=Json::array({"topic"}) ||
       activity.at("tipDates").at(first.get<std::string>())!=git_commit_author(commit)->when.time ||
       changes().contains("tipDates"))return 88;
    git_reference_free(branch);git_commit_free(commit);git_repository_free(repo);
    std::ofstream(folder/"a[1].txt")<<"v2\n";
    write("stage");
    std::ofstream(folder/"a[1].txt")<<"v3\n";
    if(changes().at("rows").size()!=2)return 10;
    auto mixed=changes().at("version");
    auto review=account();
    if(review.at("version")!=mixed || review.at("branchTips").at("topic")!=first ||
       review.contains("rows") || review.contains("tipDates") || !review.at("worktrees").is_array())return 105;
    if(summary().at("changed")!=1 || summary().at("branch")!="main" || changes().at("version")!=mixed)return 101;
    if(local(path,{{"op","checkout"},{"target","topic"},{"version",changes().at("version")}}).at("ok"))return 11;
    write("unstage");
    if(changes().at("staged")!=0)return 12;
    write("stage");write("commit");
    auto log=call({{"op","history"}});
    if(log.at("rows").size()!=2 || call({{"op","diff"},{"sha",first}}).at("text").get<std::string>().find("+v1")==std::string::npos)return 13;
    auto beforeSwitch=changes().at("version");
    if(local(path,{{"op","checkout"},{"target","topic"},{"version",beforeSwitch},{"expectedTip",beforeSwitch.at("head")}}).at("ok") ||
       changes().at("version")!=beforeSwitch)return 89;
    call({{"op","checkout"},{"target","topic"},{"version",beforeSwitch},{"expectedTip",first}});
    std::string line;
    std::ifstream(folder/"a[1].txt")>>line;
    if(line!="v1" || changes().at("version").at("branch")!="topic")return 14;
    fs::remove(folder/"a[1].txt");
    write("stage");write("unstage");
    if(fs::exists(folder/"a[1].txt") || changes().at("staged")!=0)return 15;
    auto create=Json{{"op","createBranch"},{"target","feature/new"},{"version",changes().at("version")}};
    call(create);
    if(changes().at("version").at("branch")!="feature/new" || fs::exists(folder/"a[1].txt"))return 16;
    create["version"]=changes().at("version");
    if(local(path,create).at("ok"))return 17;
    auto select=[&](const char* file,bool staged) {return Json{{"path",file},{"staged",staged}};};
    auto submit=[&](Json files){
        return call({{"op","commit"},{"files",files},{"message","Subset"},{"version",changes().at("version")}});
    };
    std::ofstream(folder/"excluded.txt")<<"keep staged\n";
    call({{"op","stage"},{"path","excluded.txt"},{"version",changes().at("version")}});
    std::ofstream(folder/"chosen.txt")<<"included\n";
    auto subset=submit(Json::array({select("chosen.txt",false),select("a[1].txt",false)}));
    auto after=changes();
    if(after.at("rows").size()!=1 || after.at("staged")!=1 || after.at("rows").at(0).at("path")!="excluded.txt")return 19;
    auto diff=call({{"op","diff"},{"sha",subset.at("commit")},{"fileIndex",1}});
    if(diff.at("files").size()!=2 || diff.at("added")!=1 || diff.at("text").get<std::string>().find("included")==std::string::npos)return 20;
    if(diff.contains("totals"))return 80;
    auto totals=[&](const Json& sha,int file,bool ignore=false) {
        return call({{"op","diff"},{"sha",sha},{"fileIndex",file},{"includeTotals",true},{"ignoreWhitespace",ignore}});
    };
    auto selected=totals(subset.at("commit"),0);
    if(selected.at("added")!=0 || selected.at("removed")!=1 ||
       selected.at("totals")!=Json{{"added",1},{"removed",1}} ||
       totals(subset.at("commit"),1,true).at("totals")!=selected.at("totals") ||
       totals(first,0).at("totals")!=Json{{"added",1},{"removed",0}})return 81;
    auto comparison=call({{"op","history"},{"compare","topic"}});
    if(comparison.at("ahead")!=1 || comparison.at("behind")!=0 || comparison.at("rows").size()!=1)return 21;
    std::ofstream(folder/"excluded.txt")<<"unstaged version\n";
    auto invalid=local(path,{{"op","commit"},{"message","unsafe"},{"version",changes().at("version")},
        {"files",Json::array({select("excluded.txt",false)})}});
    if(invalid.at("ok") || changes().at("version")!=after.at("version"))return 22;
    auto partial=submit(Json::array({select("excluded.txt",true)}));
    if(changes().at("rows").size()!=1 || changes().at("staged")!=0 ||
       call({{"op","diff"},{"sha",partial.at("commit")}}).at("text").get<std::string>().find("keep staged")==std::string::npos)return 23;
    auto writeLines=[&](std::string first,std::string last) {
        std::ofstream out(folder/"blocks.txt",std::ios::binary);
        out<<first<<"\n";
        for(int i=0;i<20;++i)out<<i<<"\n";
        out<<last<<"\n";
    };
    writeLines("top","bottom");
    submit(Json::array({select("blocks.txt",false)}));
    writeLines("top changed","bottom changed");
    auto preview=[&](bool staged){return call({{"op","diff"},{"path","blocks.txt"},{"staged",staged}});};
    auto hunk=[&](int n,bool staged){
        return Json{{"op","applyHunk"},{"version",changes().at("version")},{"hunk",n},
            {"path","blocks.txt"},{"staged",staged},{"preview",preview(staged).at("text")}};
    };
    if(preview(false).value("hunks",0)!=2 || local(path,hunk(2,false)).at("ok"))return 24;
    auto stale=hunk(1,false);
    writeLines("new top","bottom changed");
    if(local(path,stale).at("ok") || changes().at("staged")!=0)return 25;
    call(hunk(1,false));
    auto cached=preview(true).at("text").get<std::string>();
    if(cached.find("+bottom changed")==std::string::npos || cached.find("+new top")!=std::string::npos ||
       preview(false).value("hunks",0)!=1)return 26;
    call(hunk(0,false));
    if(preview(true).value("hunks",0)!=2)return 27;
    call(hunk(0,true));
    if(preview(true).at("text").get<std::string>()!=cached || preview(false).at("text").get<std::string>().find("+new top")==std::string::npos)return 28;
    call(hunk(0,true));
    if(changes().at("staged")!=0 || preview(false).value("hunks",0)!=2)return 29;
    auto previous=changes();
    Json rename={{"op","renameBranch"},{"target","feature/renamed"},{"version",previous.at("version")}};
    if(local(path,rename).at("ok"))return 30;
    rename["confirmed"]=true;
    for(auto invalid:{"","HEAD","-bad","bad..name","bad name","main"}) {
        rename["target"]=invalid;
        if(local(path,rename).at("ok") || changes().at("version")!=previous.at("version"))return 31;
    }
    rename["target"]="feature/renamed";
    call(rename);
    auto renamed=changes();
    if(renamed.at("version").at("branch")!="feature/renamed" || renamed.at("branchTips").contains("feature/new") ||
       previous.at("version").at("head")!=renamed.at("version").at("head") || renamed.at("rows")!=previous.at("rows"))return 32;
    Json other={{"op","renameBranch"},{"version",renamed.at("version")},{"source","topic"},{"target","topic-copy"}};
    other["sourceHead"]=first;
    if(local(path,other).at("ok"))return 88;
    other["confirmed"]=true;other.erase("sourceHead");
    if(local(path,other).at("ok"))return 89;
    other["sourceHead"]=renamed.at("version").at("head");
    if(local(path,other).at("ok"))return 90;
    other["sourceHead"]=first;other["target"]="main";
    if(local(path,other).at("ok"))return 91;
    other["target"]="topic-copy";
    auto moved=call(other);
    if(moved.at("current")!=false || moved.at("previous")!="topic" || changes().at("branchTips").at("topic-copy")!=first ||
       changes().at("version")!=renamed.at("version") || changes().at("rows")!=previous.at("rows"))return 92;
    other["source"]="topic-copy";other["target"]="topic";call(other);
    Json remove={{"op","deleteBranch"},{"version",renamed.at("version")},{"target","topic"},{"targetHead",first}};
    auto inspectRemoval=remove;inspectRemoval["op"]="deleteBranchPreview";
    auto impact=call(inspectRemoval);
    if(impact.at("unique")!=0 || impact.at("targetHead")!=first || changes().at("branchTips")!=renamed.at("branchTips"))return 93;
    if(local(path,remove).at("ok"))return 33;
    remove["confirmed"]=true;
    remove["targetHead"]=renamed.at("version").at("head");
    if(local(path,remove).at("ok"))return 34;
    for(auto protectedName:{"main","feature/renamed"}) {
        remove["target"]=protectedName;remove["targetHead"]=renamed.at("branchTips").at(protectedName);
        if(local(path,remove).at("ok"))return 35;
    }
    remove["target"]="topic";remove["targetHead"]=first;
    call(remove);
    if(changes().at("branchTips").contains("topic") || changes().at("rows")!=previous.at("rows"))return 36;
    std::ofstream(folder/"spaces.txt",std::ios::binary)<<"one two\n";
    submit(Json::array({select("spaces.txt",false)}));
    std::ofstream(folder/"spaces.txt",std::ios::binary)<<"one    two\n";
    auto spaced=submit(Json::array({select("spaces.txt",false)}));
    auto filtered=totals(spaced.at("commit"),0,true);
    if(filtered.at("totals")!=Json{{"added",1},{"removed",1}} ||
       filtered.at("added")!=0 || filtered.at("removed")!=0)return 82;
    std::ofstream(folder/"z-large.bin",std::ios::binary)<<std::string(2*1024*1024+1,'x');
    std::ofstream(folder/"spaces.txt",std::ios::binary)<<"still readable\n";
    auto large=submit(Json::array({select("spaces.txt",false),select("z-large.bin",false)}));
    auto limited=totals(large.at("commit"),0);
    if(!limited.at("totals").is_null() || limited.at("added")!=1 ||
       limited.value("text","").find("+still readable")==std::string::npos)return 83;
    // The first empty commit must leave a staged file out of the root tree.
    auto fresh=folder/"empty-root";
    fs::create_directory(fresh);
    auto runRoot=[&](Json q){return local(fresh.string(),q);};
    if(!runRoot({{"op","init"}}).value("ok",false))return 102;
    std::ofstream(fresh/"pending.txt")<<"staged";
    auto rootState=[&]{return runRoot({{"op","changes"}});};
    if(!runRoot({{"op","stage"},{"path","pending.txt"},{"version",rootState().at("version")}}).value("ok",false))return 103;
    auto previousVersion=rootState().at("version");
    Json rootRequest={{"op","commit"},{"version",previousVersion},{"files",Json::array()},{"count",0},
        {"author","Fixture"},{"email","fixture@example.invalid"},{"message","Start here"}};
    auto rejected=[&](Json request) {
        return !runRoot(request).value("ok",false) && rootState().at("version")==previousVersion;
    };
    if(!rejected(rootRequest))return 104;
    rootRequest["emptyCommit"]=true;
    if(!rejected(rootRequest))return 105;
    rootRequest["confirmed"]=true;
    for(auto key:{"files","count"}) {
        auto invalid=rootRequest;invalid.erase(key);
        if(!rejected(invalid))return 106;
    }
    for(auto invalid: {Json{{"count",1}},Json{{"files",Json::array({select("pending.txt",true)})}},
                       Json{{"op","amend"}},Json{{"message","  "}},Json{{"author",std::string("A\0B",3)}}}) {
        auto request=rootRequest;request.update(invalid);
        if(!rejected(request))return 107;
    }
    auto created=runRoot(rootRequest);
    auto afterRoot=rootState();
    if(!created.value("emptyCommit",false) || afterRoot.at("version").at("head")!=created.at("commit") ||
       afterRoot.at("version").at("index")!=previousVersion.at("index") || afterRoot.at("staged")!=1 ||
       afterRoot.at("rows").size()!=1 || runRoot(rootRequest).value("ok",false))return 108;
    std::cout<<"Local workflow passed\n";
}
