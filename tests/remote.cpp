#include "remote.hpp"
#include "git_handles.hpp"
#include "local.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
using namespace mygh;
namespace fs=std::filesystem;
int main(int argc,char** argv) {
    if(githubRepository("https://github.com/octo/example.git")!="octo/example")return 1;
    for(auto bad:{"https://github.com.evil.test/x/y","http://github.com/a/b","https://user@github.com/a/b",
        "git@github.com:a/b","a/..","a/b?token=foo","a/b/c","a/b#frag","a/b\\c","a/.","../repo"}) {
        try {githubRepository(bad);return 2;}catch(const std::runtime_error&){}
    }
    Transfer cancel;cancel.cancel=true;
    if(remote("unused",{},{{"op","clone"},{"repo","octo/example"}},cancel).value("ok",true))return 3;
    if(argc==1)return 0;
    if(argc!=5)return 4;
    auto profile=[&](int i) {
        return Json{{"mode",i==1?"http":"socks5"},{"host","127.0.0.1"},{"port",std::stoi(argv[i])},
            {"id",std::to_string(i)},{"token","test"+std::to_string(i)}};
    };
    std::string a=std::string(argv[4])+"/alice",b=std::string(argv[4])+"/bob";
    auto status=[](const std::string& path){return local(path,{{"op","changes"}});};
    auto run=[&](const std::string& path,std::string op,bool ok=true,Json extra=Json::object()) {
        auto p=profile(path==a?1:2);
        Json q={{"op",op},{"repo","example/testing"},{"confirmedId",p.at("id")}};
        if(op!="clone")q["version"]=status(path).at("version");
        q.update(extra);
        Transfer progress;
        auto r=remote(path,p,q,progress,argv[3]);
        if(ok && op=="fetch") {
            progress.stopFetch();
            if(progress.fetchPhase!=Transfer::FetchPhase::Updating || progress.cancel)
                throw std::runtime_error("fetch cancellation accepted after ref update");
        }
        if(ok && op=="clone" && (!progress.objects || progress.received.load()!=progress.objects.load() ||
            !progress.files || progress.checkedOut.load()!=progress.files.load()))
            throw std::runtime_error("missing clone progress counters");
        if(r.value("ok",false)!=ok || (ok && !progress.bytes)) {
            std::cerr<<path<<" "<<op<<" "<<r.dump()<<std::endl;
            throw std::runtime_error("unexpected transport result");
        }
        return r;
    };
    auto commit=[&](const std::string& path,std::string content) {
        std::ofstream(fs::path(path)/"test.txt")<<content<<"\n";
        auto result=local(path,{{"op","commit"},{"message",content},{"version",status(path).at("version")},
            {"author","Fixture"},{"email","fixture@example.invalid"},{"files",Json::array({{{"path","test.txt"},{"staged",false}}})}});
        if(!result.value("ok",false))throw std::runtime_error(result.dump());
    };
    for(auto folder:{"pushonly","ssh-origin"}) {
        auto path=std::string(argv[4])+"/"+folder;
        if(status(path).at("origin").value("canPublish",false))return 27;
    }
    for(int i:{1,2}) {
        auto p=profile(i);
        auto login="user"+std::to_string(i);
        p["login"]=login;
        auto directory=execute(p,{{"op","cloneRepositories"},{"page",2}},argv[3]);
        if(!directory.value("ok",false) || directory.at("repositories").size()!=1 ||
           directory.at("repositories").at(0).at("repo")!=login+"/private-demo" ||
           directory.at("repositories").at(0).at("fork")!=(i==2))return 34;
        auto owners=execute(p,{{"op","publishOwners"}},argv[3]);
        if(!owners.at("ok") || owners.at("orgs").size()!=1 || owners.at("orgs").at(0).at("id")!=std::to_string(80+i))return 28;
        auto path=std::string(argv[4])+"/publish"+std::to_string(i);
        if(!status(path).at("origin").value("canPublish",false))return 29;
        std::ofstream(path+"/notes.txt")<<"not committed";
        Json query={{"op","publishRepository"},{"repo",i==1?"user1/demo":"org2/demo"},{"description","Publish fixture"},
            {"confirmed",true},{"confirmedId",p.at("id")},{"private",i==1},{"personal",i==1},{"ownerId",i==1?"1":"82"}};
        auto publish=[&](const std::string& folder,Json extra,const std::string& expected) {
            auto q=query;q["version"]=status(folder).at("version");q.update(extra);
            Transfer progress;
            auto r=remote(folder,p,q,progress,argv[3]);
            if(q.at("repo")=="user1/limited" && r.value("error","").find("仓库读写")==std::string::npos)
                throw std::runtime_error("missing OAuth permission guidance");
            if(r.value("ok",false)!=(expected=="ok") || r.value("stage","ok")!=expected || r.contains("warning")) {
                std::cerr<<q<<" -> "<<r<<std::endl;
                throw std::runtime_error("unexpected publication stage");
            }
        };
        publish(path,{{"confirmed",false}},"");
        publish(path,{{"confirmedId","different"}},"");
        publish(path,{{"version",Json::object()}},"");
        if(i==2)publish(path,{{"ownerId","777"}},"");
        if(i==1) {
            auto race=std::string(argv[4])+"/race";
            publish(race,{{"repo","user1/race"}},"created");
            if(status(race).at("origin").value("repo","")!="example/intervening")return 33;
            publish(path,{{"repo","other/demo"}},"");
            publish(path,{{"ownerId","2"}},"");
            for(auto folder:{"pushonly","ssh-origin"})publish(std::string(argv[4])+"/"+folder,Json::object(),"");
            for(auto name:{"wrong","taken","changed","limited"}) {
                publish(path,{{"repo","user1/"+std::string(name)}},"creating");
                if(!status(path).at("origin").value("canPublish",false))return 30;
            }
            for(auto name:{"denied","existing"}) {
                auto partial=std::string(argv[4])+"/"+name;
                commit(partial,"new commit");
                publish(partial,{{"repo","user1/"+std::string(name)}},"linked");
                if(status(partial).at("origin").value("repo","")!="user1/"+std::string(name))return 31;
            }
        }
        publish(path,Json::object(),"ok");
        if(status(path).at("origin").value("ahead",-1)!=0)return 32;
        publish(path,Json::object(),"");
    }
    auto linked=std::string(argv[4])+"/linked";
    if(!fs::create_directory(linked) || !local(linked,{{"op","init"}}).at("ok"))return 41;
    auto review=local(linked,{{"op","repositoryOrigin"}}).at("review");
    if(!local(linked,{{"op","saveRepositoryOrigin"},{"review",review},{"url","example/testing"},{"confirmed",true}}).at("ok"))return 42;
    std::ofstream(std::string(argv[4])+"/switch-origin")<<"switch";
    auto switched=run(linked,"fetch",false);
    if(switched.value("fetchIssue","")!="configuration" || switched.value("error","").find("origin")==std::string::npos ||
       fs::exists(fs::path(linked)/".git"/"FETCH_HEAD") || !status(linked).at("trackingNames").empty())return 96;
    review=local(linked,{{"op","repositoryOrigin"}}).at("review");
    if(!local(linked,{{"op","saveRepositoryOrigin"},{"review",review},{"url","example/testing"},{"confirmed",true}}).at("ok"))return 97;
    run(linked,"fetch");
    auto fetched=local(linked,{{"op","changes"},{"branchActivity",true}});
    if(fetched.value("lastFetched",0LL)<=0 || !fs::file_size(fs::path(linked)/".git"/"FETCH_HEAD"))return 95;
    auto sync=local(linked,{{"op","syncStatus"}});
    for(auto field:{"trackingNames","trackingTips","origin","version","lastFetched","undo"})
        if(sync.at(field)!=fetched.at(field))return 98;
    if(status(linked).at("trackingNames")!=Json::array({"origin/main"}))return 43;
    run(a,"clone");run(b,"clone");run(a,"clone",false);
    if(run(a,"fetch",false,{{"repo","other/project"}}).value("fetchIssue","")!="configuration")return 99;
    for(const auto& path:{a,b}) {
        auto prior=status(path).at("version");
        for(int code:{401,403,404,429,503,302}) {
            std::ofstream(std::string(argv[4])+"/fetch-error")<<code;
            auto error=run(path,"fetch",false);
            auto issue=code==302?"origin":code==503?"service":code==429?"rate":"access";
            if(error.value("fetchIssue","")!=issue || error.dump().find("private-fixture-body")!=std::string::npos ||
                error.dump().find("127.0.0.1")!=std::string::npos || error.dump().find(path==a?"test1":"test2")!=std::string::npos)
                throw std::runtime_error("unexpected fetch error category or sensitive diagnostic");
        }
        if(status(path).at("version")!=prior)return 100;
    }
    run(a,"push",false,{{"confirmedId","2"}});
    for(const auto& path:{a,b}) {
        auto p=profile(path==a?1:2);
        p["login"]="user"+p.value("id","");
        auto issues=execute(p,{{"op","commitIssues"},{"repo","studio/parent"},{"query","private-draft"}},argv[3]);
        auto names=execute(p,{{"op","commitMentions"},{"repo","studio/parent"},{"query","private-draft"}},argv[3]);
        if(!issues.value("ok",false) || issues.at("items").at(0).at("key")!=p.at("id") ||
           !issues.at("items").at(1).at("pull").get<bool>() || issues.dump().find("not a suggestion")!=std::string::npos)return 52;
        if(!names.value("ok",false) || names.at("items").size()!=1 ||
            names.at("items").at(0).value("key","")!="member-"+p.value("id","") ||
            names.at("items").at(0).value("userId","")!=(path==a?"101":"102"))return 53;
        auto guest=execute(p,{{"op","commitCoauthor"},{"username","guest"},{"repo","studio/parent"},{"query","private-draft"}},argv[3]);
        if(!guest.value("ok",false) || guest.at("items").size()!=1 ||
            guest.at("items").at(0).value("userId","")!=(path==a?"201":"202"))return 54;
        auto listing=execute(p,{{"op","reviewPulls"},{"repo","example/testing"}},argv[3]);
        if(!listing.value("ok",false) || listing.at("more") || listing.at("pulls").size()!=1)return 16;
        auto pr=listing.at("pulls").at(0);
        if(pr.at("number")!="42" || pr.at("author")!="@fork-owner" || pr.at("head")!="fork-owner:change" ||
           !pr.at("draft") || pr.at("body")!="" || pr.at("date")!="2026-12-28")return 17;
        auto old=status(path).at("version");
        Json review={{"number","42"},{"sha",pr.at("sha")},{"confirmed",true}};
        for(auto key:{"number","sha","confirmed","confirmedId"}) {
            auto stale=review;
            if(std::string(key)=="number")stale[key]="42/other";
            else if(std::string(key)=="sha")stale[key]=old.at("head");
            else if(std::string(key)=="confirmed")stale[key]=false;
            else stale[key]="other";
            run(path,"fetchPull",false,stale);
        }
        for(auto number:{"43","44","45"}) {
            auto stale=review;stale["number"]=number;run(path,"fetchPull",false,stale);
        }
        run(path,"fetchPull",true,review);
        if(status(path).at("version")!=old || status(path).at("branchTips").contains("pr-42"))return 18;
        auto parent=execute(p,{{"op","forkInfo"},{"repo","example/testing"}},argv[3]).at("parent");
        auto other=execute(p,{{"op","reviewPulls"},{"repo",parent.at("repo")}},argv[3]).at("pulls").at(0);
        if(other.at("number")!="42" || other.at("sha")==pr.at("sha"))return 44;
        Json scope={{"op","reviewPulls"},{"repo",parent.at("repo")},{"headRepo","example/testing"},{"headRef","topic/nav&#"},{"page",2}};
        auto scoped=execute(p,scope,argv[3]);
        if(!scoped.value("ok",false) || scoped.at("pulls").size()!=1 || scoped.at("pulls")[0].at("number")!="63" ||
           scoped.at("pulls")[0].at("headRepo")!="Example/Testing" || scoped.at("pulls")[0].at("headRef")!="topic/nav&#")return 56;
        for(auto key:{"headRepo","headRef"}) {
            auto incomplete=scope;incomplete.erase(key);
            if(execute(p,incomplete,argv[3]).value("ok",false))return 57;
        }
        auto upstream=review;upstream["parent"]=parent;upstream["sha"]=other.at("sha");
        for(auto key:{"id","originId","branch","repo"}) {
            auto stale=upstream;stale["parent"][key]=std::string(key)=="repo"?"other/repo":"333";
            run(path,"fetchPull",false,stale);
            run(path,"fetchParentBase",false,{{"parent",stale.at("parent")},{"confirmed",true}});
        }
        run(path,"fetchParentBase",false,{{"confirmed",true}});
        run(path,"fetchParentBase",false,{{"parent",parent},{"confirmedId","other"},{"confirmed",true}});
        auto base=run(path,"fetchParentBase",true,{{"parent",parent},{"confirmed",true}});
        if(base.at("sha")!=pr.at("sha") || status(path).at("version")!=old ||
           status(path).at("origin").value("ahead",-1)!=0)return 48;
        auto qualified=parent.value("repo","")+":"+parent.value("branch","");
        Json parentSource={{"kind","parent"},{"target",qualified},{"tip",base.at("sha")},{"parent",parent},{"repo","example/testing"}};
        Json update={{"op","mergePreview"},{"version",old},{"defaultUpdate",parentSource},{"target",qualified},{"targetHead",base.at("sha")}};
        auto parentPlan=local(path,update);
        if(!parentPlan.value("ok",false) || parentPlan.at("targetHead")!=base.at("sha") || status(path).at("version")!=old)return 101;
        for(auto key:{"id","originId","branch","repo"}) {
            auto invalid=update;invalid["defaultUpdate"]["parent"][key]=std::string(key)=="repo"?"other/project":"444";
            if(local(path,invalid).value("ok",false))return 102;
        }
        Json start={{"kind","parent"},{"name","main"},{"tip",base.at("sha")},{"parent",parent},{"repo","example/testing"}};
        Json make={{"op","checkout"},{"target","from-parent"},{"version",old},{"confirmed",true},{"branchBase",start}};
        for(auto key:{"repo","name","tip"}) {
            auto stale=make;stale["branchBase"][key]="other";
            if(local(path,stale).value("ok",false))return 49;
        }
        if(!local(path,make).value("ok",false) || status(path).at("version").at("head")!=base.at("sha") ||
           !status(path).at("undo").is_null())return 50;
        if(!local(path,{{"op","checkout"},{"version",status(path).at("version")},{"target","main"},
            {"expectedTip",old.at("head")}}).value("ok",false))return 51;
        old=status(path).at("version");
        run(path,"push",false,{{"parent",parent}});
        run(path,"fetchPull",true,upstream);
        Json parentBranch={{"op","checkout"},{"number","42"},{"pullTip",other.at("sha")},{"confirmed",true},
            {"target","upstream-pr-42"},{"repo","example/testing"},{"version",status(path).at("version")}};
        if(local(path,parentBranch).value("ok",false))return 45;
        parentBranch["parent"]=parent;
        if(!local(path,parentBranch).value("ok",false) || status(path).at("version").at("head")!=other.at("sha"))return 46;
        if(!local(path,{{"op","checkout"},{"version",status(path).at("version")},{"target","main"},
            {"expectedTip",old.at("head")}}).value("ok",false))return 47;
        old=status(path).at("version");
        Json open={{"op","checkout"},{"number","42"},{"pullTip",pr.at("sha")},{"confirmed",true},
            {"target","pr-42"},{"repo","example/testing"},{"version",old}};
        for(auto key:{"number","pullTip","repo","target","confirmed"}) {
            auto stale=open;stale[key]="bad";
            if(std::string(key)=="target")stale[key]="main";
            if(std::string(key)=="confirmed")stale[key]=false;
            if(local(path,stale).value("ok",false) || status(path).at("version")!=old)return 19;
        }
        std::ofstream(path+"/notes.txt")<<"local notes";
        if(!local(path,open).value("chooseStrategy",false) || status(path).at("branchTips").contains("pr-42"))return 20;
        open["strategy"]="bring";
        auto checked=local(path,open);
        if(!checked.value("ok",false) || status(path).at("version").at("head")!=pr.at("sha") ||
           !fs::exists(path+"/notes.txt"))return 21;
        fs::remove(path+"/notes.txt");
        if(!local(path,{{"op","checkout"},{"version",status(path).at("version")},{"target","main"},
            {"expectedTip",old.at("head")}}).value("ok",false) || status(path).at("version").at("head")!=old.at("head"))return 22;
        open["version"]=status(path).at("version");
        if(local(path,open).value("ok",false))return 23;
        open["reuseBranch"]=true;
        for(auto key:{"repo","number","target"}) {
            auto stale=open;stale[key]=std::string(key)=="target"?"main":std::string(key)=="repo"?"other/project":"41";
            if(local(path,stale).value("ok",false) || status(path).at("version")!=open.at("version"))return 24;
        }
        if(!local(path,open).value("ok",false) || status(path).at("version").at("head")!=pr.at("sha"))return 25;
        if(!local(path,{{"op","checkout"},{"version",status(path).at("version")},{"target","main"},
            {"expectedTip",old.at("head")}}).value("ok",false))return 26;
        // Each account fetched both PRs over its own proxy. They have the same
        // number, but distinct repository identities and cache references.
        auto main=status(path).at("version");
        if(!local(path,{{"op","createBranch"},{"target","pick-source"},{"version",main}}).at("ok"))return 54;
        std::ofstream(path+"/extra.txt")<<"extra\n";
        auto extra=local(path,{{"op","commit"},{"version",status(path).at("version")},{"message","Add extra"},
            {"author","Alice"},{"email","alice@example.invalid"},{"files",Json::array({{{"path","extra.txt"},{"staged",false}}})}});
        if(!extra.at("ok"))return 55;
        auto source=status(path).at("version");
        for(bool fromParent:{false,true}) {
            auto name=fromParent?"parent-picked":"origin-picked";
            auto sha=(fromParent?other:pr).at("sha");
            Json binding={{"number","42"},{"sha",sha},{"repo","example/testing"}};
            if(fromParent)binding["parent"]=parent;
            Json pick={{"op","replayPreview"},{"action","pick"},{"version",source},{"sha",extra.at("commit")},
                {"target",name},{"targetHead",sha},{"createBase",""},{"pullBase",binding},{"switch",false},
                {"author","Reviewer"},{"email","review@example.invalid"}};
            auto preview=local(path,pick);
            if(!preview.at("ok") || preview.at("targetHead")!=sha || status(path).at("branchTips").contains(name))return 56;
            pick.update({{"op","replay"},{"message",preview.at("message")},{"confirmed",true}});
            for(auto key:{"number","repo","sha","parent","base","target","tip","current"}) {
                auto stale=pick;std::string field=key;
                if(field=="parent") {
                    if(fromParent)stale["pullBase"].erase("parent");
                    else stale["pullBase"]["parent"]=parent;
                } else if(field=="base")stale["createBase"]="main";
                else if(field=="target"){stale.erase("createBase");stale["target"]="main";}
                else if(field=="tip")stale["targetHead"]=main.at("head");
                else if(field=="current")stale["target"]="pick-source";
                else stale["pullBase"][field]=field=="number"?"41":field=="repo"?"another/project":"changed";
                if(local(path,stale).value("ok",false))return 57;
            }
            // Both accounts have a #42 in the fork and its parent. The same
            // transport cache must resolve to two different checkout tips.
            auto directory=fs::path(path).filename().string()+(fromParent?"-parent-42":"-origin-42");
            std::string branch=fromParent?"tree-upstream-42":"from-parent";
            Json tree={{"op","addWorktree"},{"mode","pull"},{"version",source},{"target",branch},
                {"parent",argv[4]},{"name",directory},{"pullBase",binding},{"expectedTip",sha}};
            auto planned=local(path,tree);
            if(!planned.at("ok") || planned.at("plan").at("tip")!=sha ||
               planned.at("plan").at("reuse")==fromParent)return 61;
            tree["plan"]=planned.at("plan");tree["confirmed"]=true;
            auto dest=fs::path(argv[4])/directory;
            for(std::string field:{"number","repo","sha","parent","mode","plan","differentBranch","tip","absent"}) {
                auto stale=tree;
                if(field=="parent") {
                    if(fromParent)stale["pullBase"].erase("parent");
                    else stale["pullBase"]["parent"]=parent;
                } else if(field=="mode")stale["mode"]="new";
                else if(field=="absent")stale.erase("pullBase");
                else if(field=="plan")stale["plan"]["pullBase"]["number"]="43";
                else if(field=="differentBranch")stale["target"]="main";
                else if(field=="tip")stale["expectedTip"]=main.at("head");
                else stale["pullBase"][field]=field=="number"?"41":field=="repo"?"another/project":"changed";
                if(local(path,stale).value("ok",false) || fs::exists(dest))return 62;
            }
            auto lock=fs::path(path)/".git/refs/mygithub/pulls"/(fromParent?"parents/101-202/42.lock":"42.lock");
            std::ofstream(lock)<<"locked";
            if(!fs::exists(lock) || local(path,pick).value("ok",false) || status(path).at("branchTips").contains(name))return 58;
            if(local(path,tree).value("ok",false) || fs::exists(dest) ||
               (fromParent && status(path).at("branchTips").contains(branch)))return 63;
            fs::remove(lock);
            auto added=local(path,tree);
            if(!added.at("ok") || status(dest.string()).at("version").at("head")!=sha ||
               status(dest.string()).at("version").at("branch")!=branch || status(path).at("version")!=source ||
               local(path,tree).at("ok"))return 64;
            if(!local(path,pick).at("ok") || local(path,pick).at("ok") || status(path).at("version")!=source)return 59;
        }
        if(!local(path,{{"op","checkout"},{"version",source},{"target","main"},{"expectedTip",main.at("head")}}).at("ok"))return 60;
    }
    auto original=status(a).at("version");
    commit(a,"first");run(a,"push",false,{{"version",original}});
    if(status(a).at("origin").value("ahead",0)!=1)return 5;
    auto firstHead=status(a).at("version").at("head").get<std::string>();
    auto setTracking=[&](const std::string& sha) {
        using namespace mygh::gitdetail;
        Handle<git_repository,git_repository_free> repo;
        check(git_repository_open(repo.out(),a.c_str()));
        Ref tip;git_oid id{};check(git_oid_fromstr(&id,sha.c_str()));
        check(git_reference_create(tip.out(),repo,"refs/remotes/origin/main",&id,1,nullptr));
    };
    auto changed=run(a,"push",false,{{"reviewedTip",firstHead}});
    if(changed.value("error","").find("跟踪分支在预览后")==std::string::npos)return 95;
    setTracking(firstHead);
    changed=run(a,"push",false,{{"reviewedTip",firstHead}});
    if(changed.value("error","").find("远程提交在预览后")==std::string::npos)return 96;
    setTracking(original.at("head").get<std::string>());
    auto existing=run(a,"push",false,{{"createOnly",true}});
    if(existing.value("error","").find("远程分支信息已变化")==std::string::npos)return 101;
    {
        using namespace mygh::gitdetail;
        Handle<git_repository,git_repository_free> repo;
        check(git_repository_open(repo.out(),a.c_str()));
        check(git_reference_remove(repo,"refs/remotes/origin/main"));
        auto advertised=run(a,"push",false,{{"createOnly",true}});
        if(advertised.value("error","").find("同名分支")==std::string::npos)return 102;
        setTracking(original.at("head").get<std::string>());
    }
    run(a,"push",true,{{"reviewedTip",original.at("head")}});
    if(status(a).at("origin").value("ahead",-1)!=0)return 6;
    auto beforePull=status(b).at("version");
    changed=run(b,"pull",false,{{"reviewedTip",original.at("head")}});
    if(changed.value("error","").find("远程提交在预览后")==std::string::npos ||
       status(b).at("version")!=beforePull || status(b).at("origin").value("behind",0)!=1 ||
       !status(b).at("rows").empty())return 97;
    std::cout<<"PASS reviewed sync: stale local and advertised tips blocked before push or fast-forward"<<std::endl;
    std::ofstream(fs::path(a)/".git"/"config",std::ios::app)
        <<"\n[user]\n\tname = Fixture\n\temail = fixture@example.invalid\n[tag]\n\tgpgSign = false\n";
    auto tag=[&](const std::string& path,const std::string& name,const std::string& message="") {
        auto version=status(path).at("version");
        auto r=local(path,{{"op","createTag"},{"name",name},{"message",message},{"sha",version.at("head")},{"version",version},{"confirmed",true}});
        if(!r.value("ok",false))throw std::runtime_error(r.dump());
        auto request=r.at("tag");request["confirmed"]=true;return request;
    };
    auto release=tag(a,"release/v1","First stable release");
    auto stale=release;stale["target"]=original.at("head");run(a,"pushTag",false,stale);
    stale=release;stale["confirmed"]=false;run(a,"pushTag",false,stale);
    stale=release;stale["confirmedId"]="2";run(a,"pushTag",false,stale);
    run(a,"pushTag",true,release);
    auto previous=tag(b,"old-tip");
    run(b,"pushTag",true,previous);
    run(a,"pushTag",false,tag(a,"old-tip"));
    run(b,"pushTag",false,tag(b,"release/v1"));
    run(a,"pushTag",false,tag(a,"protected"));
    Json pending={{"old-tip",previous.at("target")},{"release/v1",release.at("target")},
                  {"missing",release.at("target")},{"release/v1^{}",release.at("sha")}};
    auto observed=run(b,"fetch",true,{{"pendingTags",pending}});
    if(observed.at("confirmedTags")!=Json{{"old-tip",previous.at("target")},{"release/v1",release.at("target")}})return 110;
    // The peeled commit is the same, but its attached annotation is not.
    auto different=run(b,"fetch",true,{{"pendingTags",{{"release/v1",release.at("sha")}}}});
    if(different.contains("confirmedTags"))return 111;
    std::cout<<"PASS pending tags: exact direct objects only, no missing or peeled references"<<std::endl;
    if(status(b).at("origin").value("behind",0)!=1)return 7;
    std::ofstream(b+"/local.txt")<<"keep";
    run(b,"pull",false);fs::remove(b+"/local.txt");
    run(b,"pull",true,{{"reviewedTip",firstHead}});
    if(status(a).at("version").at("head")!=status(b).at("version").at("head") ||
       !status(b).at("rows").empty())return 8;
    commit(a,"second");commit(b,"diverged");run(a,"push");
    auto saved=status(b).at("version").at("head");
    run(b,"push",false);run(b,"pull",false);
    if(status(b).at("version").at("head")!=saved || !status(b).at("rows").empty())return 9;
    if(!local(a,{{"op","createBranch"},{"version",status(a).at("version")},{"target","feature/topic"}}).at("ok"))return 10;
    run(a,"push",true,{{"createOnly",true}});
    std::cout<<"PASS commit push: create-only branch and remote name collision protection"<<std::endl;
    if(status(a).at("origin").value("ahead",-1)!=0)return 11;
    run(b,"fetch");
    auto state=status(b);
    if(state.at("remoteBranches").size()!=1 || state.at("remoteBranches").at(0).at("name")!="feature/topic")return 12;
    Json checkout={{"op","checkout"},{"target","feature/topic"},{"version",state.at("version")},{"remoteTip","obsolete"}};
    if(local(b,checkout).at("ok"))return 13;
    checkout["remoteTip"]=state.at("remoteBranches").at(0).at("tip");
    if(!local(b,checkout).at("ok") || status(b).at("version").at("branch")!="feature/topic" ||
       !status(b).at("remoteBranches").empty() || !status(b).at("rows").empty())return 14;
    if(!local(b,{{"op","createBranch"},{"version",status(b).at("version")},{"target","protected"}}).at("ok"))return 15;
    run(b,"push",false);
    // Both checkouts retain a local feature/topic. Neither pull may move it.
    auto track=[&](const std::string& path,const std::string& name,const char* target) {
        using namespace mygh::gitdetail;
        Handle<git_repository,git_repository_free> repo;
        check(git_repository_open(repo.out(),path.c_str()));
        Handle<git_config,git_config_free> config;
        check(git_repository_config(config.out(),repo));
        auto prefix="branch."+name+".";
        check(git_config_set_string(config,(prefix+"remote").c_str(),"origin"));
        check(git_config_set_string(config,(prefix+"merge").c_str(),target));
    };
    for(auto& path:{a,b}) {
        std::string name=path==a?"work/alice":"work/bob";
        if(!local(path,{{"op","createBranch"},{"version",status(path).at("version")},{"target",name}}).at("ok"))return 90;
        track(path,name,"refs/heads/feature/topic");
    }
    Json destination={{"originBranch","feature/topic"}};
    for(auto& sender:{a,b}) {
        auto& receiver=sender==a?b:a;
        commit(sender,sender==a?"from alice":"from bob");
        auto from=status(sender).at("origin");
        if(from.value("branch","")!="feature/topic" || from.value("ahead",0)!=1)return 91;
        run(sender,"push",false);
        run(sender,"push",false,{{"originBranch","main"}});
        auto reviewed=destination;
        reviewed["reviewedTip"]=status(receiver).at("version").at("head");
        run(sender,"push",true,reviewed);
        if(status(sender).at("origin").value("ahead",-1)!=0)return 92;
        run(receiver,"fetch");
        if(status(receiver).at("origin").value("behind",0)!=1)return 93;
        run(receiver,"pull",false);
        reviewed["reviewedTip"]=status(sender).at("version").at("head");
        run(receiver,"pull",true,reviewed);
        if(status(sender).at("version").at("head")!=status(receiver).at("version").at("head") ||
           !status(receiver).at("rows").empty())return 94;
    }
    track(a,"work/alice","refs/heads/missing");
    run(a,"push",false,destination);
    run(a,"push",false,{{"originBranch","missing"}});
    run(a,"pull",false,{{"originBranch","missing"}});
    track(a,"work/alice","refs/heads/feature/topic");
    std::cout<<"PASS tracked branch push and fast-forward over HTTP and SOCKS5"<<std::endl;
    return 0;
}
