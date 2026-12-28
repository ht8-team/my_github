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
    auto folder=fs::temp_directory_path()/("mygh-squash-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directories(folder);
    struct Cleanup {fs::path path;~Cleanup(){std::error_code ec;fs::remove_all(path,ec);}} cleanup{folder};
    auto call=[&](Json q,bool ok=true) {
        auto r=local(folder.string(),q);
        if(r.value("ok",false)!=ok) {
            std::cerr<<q.dump()<<" returned "<<r.dump()<<std::endl;
            throw std::runtime_error("unexpected squash result");
        }
        return r;
    };
    call({{"op","init"}});
    Handle<git_repository,git_repository_free> repo;
    check(git_repository_open(repo.out(),folder.string().c_str()));
    Handle<git_config,git_config_free> config;
    check(git_repository_config(config.out(),repo));
    check(git_config_set_bool(config,"core.autocrlf",0));
    check(git_config_set_bool(config,"core.logallrefupdates",1));
    check(git_config_set_bool(config,"commit.gpgsign",0));
    auto id=[](const std::string& sha){git_oid x{};check(git_oid_fromstr(&x,sha.c_str()));return x;};
    auto state=[&]{return call({{"op","changes"}});};
    auto version=[&]{return state().at("version");};
    auto log=[&]{return call({{"op","history"}}).at("rows");};
    auto write=[&](std::string path,std::string value){std::ofstream(folder/path,std::ios::binary)<<value<<"\n";};
    auto stage=[&](std::string file){call({{"op","stage"},{"version",version()},{"path",file}});};
    auto commit=[&](std::string file,std::string value,std::string author) {
        write(file,value);stage(file);
        return call({{"op","commit"},{"version",version()},{"message",value+"\n\nnotes"},
            {"author",author},{"email",author+"@example.invalid"}}).value("commit","");
    };
    auto objects=[&] {
        std::set<std::string> keys;
        Handle<git_odb,git_odb_free> db;
        check(git_repository_odb(db.out(),repo));
        check(git_odb_foreach(db,[](const git_oid* key,void* p){
            static_cast<std::set<std::string>*>(p)->insert(oid(key));return 0;
        },&keys));
        return keys;
    };
    auto preview=[&](Json selection,std::string onto) {
        return Json{{"op","squashPreview"},{"version",version()},{"selection",selection},{"onto",onto}};
    };
    auto confirm=[](Json q,const Json& plan) {
        q.update({{"op","squash"},{"confirmed",true},{"review",plan.at("review")},
            {"message","combined\n\nexplanation"},{"author","Owner"},{"email","owner@example.invalid"}});
        return q;
    };
    auto undo=[&](Json r) {
        r.update({{"op","undoSquash"},{"version",version()},{"confirmed",true}});
        return r;
    };
    auto ref=[&](const char* name,std::string key) {
        Ref value;auto x=id(key);check(git_reference_create(value.out(),repo,name,&x,1,nullptr));
    };
    auto root=commit("file","root","Root");
    auto first=commit("first","one","Alice");
    auto middle=commit("middle","two","Bob");
    auto third=commit("third","three","Carol");
    auto last=commit("last","four","Dan");
    auto original=log();
    write("file","staged");stage("file");write("file","worktree");
    auto before=version();
    auto q=preview(Json::array({third,first}),third);
    auto saved=objects();
    auto plan=call(q);
    if(plan.at("retained")!=2 || plan.at("originalAuthor")!="Alice" || !plan.value("message","").starts_with("three") ||
       plan.at("review").at("steps").front().at("sha")!=middle || objects()!=saved || version()!=before)return 1;
    for(auto selection:{Json::array({first}),Json::array({third,third}),Json::array({third,"bad"}),Json::array({first,third})})
        call(preview(selection,third),false);
    call(preview(q.at("selection"),middle),false);
    auto apply=confirm(q,plan);
    auto bad=apply;bad["confirmed"]=false;call(bad,false);
    bad=apply;bad["message"]=" ";call(bad,false);
    bad=apply;bad["review"]["steps"][0]["tree"]=root;call(bad,false);
    bad=apply;bad["version"]["head"]=first;call(bad,false);
    check(git_config_set_bool(config,"commit.gpgsign",1));call(apply,false);
    check(git_config_set_bool(config,"commit.gpgsign",0));
    for(auto lock:{".git/refs/heads/main.lock",".git/ORIG_HEAD.lock"}) {
        write(lock,"locked");call(apply,false);fs::remove(folder/lock);
    }
    ref("refs/tags/keep",middle);call(apply,false);check(git_reference_remove(repo,"refs/tags/keep"));
    ref("refs/remotes/other/protected",third);call(apply,false);
    ref("refs/remotes/other/protected",root);
    if(version()!=before || log()!=original)return 2;
    auto result=call(apply);
    auto history=log();
    if(history.size()!=4 || history[0].at("author")!="Dan" || history[1].at("title")!="combined" ||
       history[1].at("author")!="Alice" || history[2].at("author")!="Bob" || history[3].at("sha")!=root ||
       version().at("index")!=before.at("index") || state().at("staged")!=1)return 3;
    std::string content;std::ifstream(folder/"file")>>content;if(content!="worktree")return 4;
    call(apply,false);
    auto restore=undo(result);
    bad=restore;bad["previous"]=third;call(bad,false);
    bad=restore;bad["first"]=result.at("commit");call(bad,false);
    ref("refs/tags/keep",result.value("squashed",""));call(restore,false);
    check(git_reference_remove(repo,"refs/tags/keep"));
    ref("ORIG_HEAD",first);call(restore,false);ref("ORIG_HEAD",last);
    call(restore);call(restore,false);
    if(log()!=original || version()!=before)return 5;
    check(git_reference_remove(repo,"refs/remotes/other/protected"));
    auto move=[&](Json selected,std::string anchor) {
        return Json{{"op","reorderPreview"},{"version",version()},{"selection",selected},{"before",anchor}};
    };
    auto applyMove=[&](Json request,const Json& prepared) {
        auto value=confirm(request,prepared);value.erase("message");value["op"]="reorder";return value;
    };
    auto undoMove=[&](Json r){auto value=undo(r);value["op"]="undoReorder";return value;};
    call(move(Json::array({last}),""),false);
    call(move(Json::array({last,third}),last),false);
    call(move(Json::array({first,middle}),""),false);
    call(move(Json::array({third,third}),middle),false);
    call(move(Json::array({last}),"bad"),false);
    q=move(Json::array({third,first}),"");
    saved=objects();plan=call(q);
    auto steps=plan.at("review").at("steps");
    if(steps.size()!=4 || steps[0].at("sha")!=third || steps[0].at("from")!=2 ||
       steps[1].at("sha")!=first || steps[1].at("from")!=4 || steps[2].at("sha")!=last ||
       steps[3].at("sha")!=middle || objects()!=saved || version()!=before)return 12;
    apply=applyMove(q,plan);
    bad=apply;bad["before"]=middle;call(bad,false);
    bad=apply;bad["review"]["steps"][0]["from"]=1;call(bad,false);
    bad=apply;bad["confirmed"]=false;call(bad,false);
    ref("refs/tags/keep",middle);call(apply,false);check(git_reference_remove(repo,"refs/tags/keep"));
    result=call(apply);
    history=log();
    if(history.size()!=5 || history[0].at("author")!="Carol" || history[1].at("author")!="Alice" ||
       history[2].at("author")!="Dan" || history[3].at("author")!="Bob" || history.back().at("sha")!=root ||
       version().at("index")!=before.at("index") || state().at("staged")!=1)return 13;
    call(undo(result),false);
    call(undoMove(result));
    if(log()!=original || version()!=before)return 14;
    q=move(Json::array({last}),root);
    plan=call(q);
    if(plan.at("review").at("steps").back().at("sha")!=last)return 15;
    ref("refs/remotes/other/base",root);call(applyMove(q,plan),false);
    check(git_reference_remove(repo,"refs/remotes/other/base"));
    result=call(applyMove(q,plan));
    if(log().back().at("parents")!=0 || log().back().at("author")!="Dan")return 16;
    call(undoMove(result));
    if(log()!=original || version()!=before)return 17;
    q=preview(Json::array({first,root}),root);
    result=call(confirm(q,call(q)));
    if(log().size()!=4 || log().back().at("parents")!=0 || log().back().at("author")!="Root")return 6;
    call(undo(result));
    // All three patches edit the same line. Squash the two outside patches
    // and keep the intermediate change as a separate (possibly empty) step.
    write("file","root");stage("file");
    auto a=commit("file","alpha","A"),b=commit("file","beta","B"),c=commit("file","gamma","C");
    q=preview(Json::array({c,a}),a);
    saved=objects();
    auto conflict=call(q);
    if(conflict.at("conflictSha")!=c || conflict.at("position")!=2)return 7;
    q["resolutions"][c]={{"baseTree",conflict.at("baseTree")},{"answers",{{"file",{{"choice","theirs"}}}}}};
    conflict=call(q);
    if(conflict.at("conflictSha")!=b || conflict.at("position")!=3)return 8;
    q["resolutions"][b]={{"baseTree",conflict.at("baseTree")},{"answers",{{"file",{{"choice","theirs"}}}}}};
    call(q,false);
    q["resolutions"][b]["answers"]["file"]["choice"]="ours";
    plan=call(q);
    if(plan.at("resolved")!=2 || saved!=objects())return 9;
    apply=confirm(q,plan);
    bad=apply;bad["resolutions"][c]["baseTree"]=root;call(bad,false);
    result=call(apply);
    if(log().front().at("author")!="B" || log().at(1).at("title")!="combined")return 10;
    call(undo(result));
    if(version().at("head")!=c)return 11;
    q=move(Json::array({b}),"");
    conflict=call(q);
    if(conflict.at("conflictSha")!=c || conflict.at("position")!=1)return 18;
    q["resolutions"][c]={{"baseTree",conflict.at("baseTree")},{"answers",{{"file",{{"choice","theirs"}}}}}};
    conflict=call(q);
    if(conflict.at("conflictSha")!=b || conflict.at("position")!=2)return 19;
    q["resolutions"][b]={{"baseTree",conflict.at("baseTree")},{"answers",{{"file",{{"choice","ours"}}}}}};
    plan=call(q);
    if(!plan.at("review").at("steps").front().value("empty",false))return 20;
    result=call(applyMove(q,plan));
    if(log()[0].at("title")!="beta" || log()[1].at("title")!="gamma")return 21;
    call(undoMove(result));
    if(version().at("head")!=c)return 22;
    std::cout<<"Reorder and undo: group order, empty commits, protected roots and repeated conflicts passed\n";
    std::cout<<"Squash and undo: anchors, partial staging, roots, repeated conflicts, locks and protected ranges passed\n";
}
