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
    {
        const std::set<std::string> names{"build/v1.0","release/v1.0","v1.0","v1.1","预览/版本&2"};
        using Matches=std::vector<std::string>;
        if(tagSuggestions(names,"v1")!=Matches{"v1.0","v1.1","build/v1.0"} ||
           tagSuggestions(names,"v1.0")!=Matches{"v1.0","build/v1.0","release/v1.0"} ||
           tagSuggestions(names,"版本")!=Matches{"预览/版本&2"} ||
           tagSuggestions(names,"").size()!=3 || !tagSuggestions(names,"V1").empty() ||
           !tagSuggestions({},"").empty())return 91;
    }
    {
        std::wstring body=L"修复 📌 #123，另见 (team-A/demo.app#9)。\r\n#42";
        auto refs=issueReferences(body,"octo-lab/desktop");
        if(refs.size()!=3 || refs[0].url!="https://github.com/octo-lab/desktop/issues/123" ||
           refs[1].url!="https://github.com/team-A/demo.app/issues/9" ||
           body.substr(refs[1].start,refs[1].end-refs[1].start)!=L"team-A/demo.app#9" ||
           refs[2].end!=body.size())return 81;
        if(!issueReferences(L"#0 #001 ##3 https://github.com/team/repo#4 bad#5 x/y/z#6 #12abc #123456789012345678901 ../a#2 a/..#3","x/y").empty() ||
           !issueReferences(L"#42","https://github.com/user/repo").empty() ||
           !issueReferences(L"#33 \u202e","x/y").empty() ||
           issueReferences(L"#52 user/elsewhere#17","").size()!=1)return 82;
        std::wstring many;
        for(int i=0;i<300;++i)many+=L"#9 ";
        if(issueReferences(many,"x/y").size()!=128)return 83;
    }
    {
        std::wstring body=L"修复 📌 @lin-demo，参见 #128 与 (https://docs.example.org/guide_(v2)?view=all&mode=read#example)。\r\nteam-A/tools#9";
        auto refs=historyReferences(body,"octo-lab/desktop");
        if(refs.size()!=4 || refs[0].url!="https://github.com/lin-demo" || !refs[0].host.empty() ||
           refs[1].url!="https://github.com/octo-lab/desktop/issues/128" ||
           refs[2].url!="https://docs.example.org/guide_(v2)?view=all&mode=read#example" ||
           refs[2].host!="docs.example.org" || refs[3].url!="https://github.com/team-A/tools/issues/9")return 92;
        auto original=[&](size_t i){return body.substr(refs[i].start,refs[i].end-refs[i].start);};
        if(original(0)!=L"@lin-demo" || original(1)!=L"#128" || original(3)!=L"team-A/tools#9" ||
           original(2)!=L"https://docs.example.org/guide_(v2)?view=all&mode=read#example")return 93;
        auto external=historyReferences(L"@someone #1 <https://example.org/path#23> team/tools#9","");
        if(external.size()!=2 || external[0].url!="https://example.org/path#23" ||
           external[1].url!="https://github.com/team/tools/issues/9")return 94;
        if(!historyReferences(L"dev@example.org @foo.bar @team/alice @-bad @a--b @a_1 @user- @en@dev","a/b").empty() ||
           !historyReferences(L"@"+std::wstring(40,L'a'),"a/b").empty() ||
           !historyReferences(body+L"\u202e","a/b").empty())return 95;
        if(!historyReferences(L"http://example.org https://localhost https://127.0.0.1 https://name@example.org "
            L"https://example.org:8443 https://a..org https://-a.org https://example.org/a)b "
            L"https://example.org/(a https://example.org\\path https://example.org/路径","a/b").empty() ||
           !historyReferences(L"https://example.org/"+std::wstring(2048,L'x'),"a/b").empty())return 96;
        std::wstring many;
        for(int i=0;i<50;++i)many+=L"@one #2 https://example.org/ ";
        if(historyReferences(many,"a/b").size()!=128)return 97;
    }
    auto folder=fs::temp_directory_path()/("mygh-history-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directories(folder);
    struct Cleanup {
        fs::path path;
        ~Cleanup(){std::error_code ec;fs::remove_all(path,ec);}
    } cleanup{folder};
    auto call=[&](Json q,bool ok=true,const CheckoutProgress* progress=nullptr) {
        auto result=local(folder.string(),q,nullptr,nullptr,nullptr,progress);
        if(result.value("ok",false)!=ok) {
            std::cerr<<q.dump()<<" returned "<<result.dump()<<std::endl;
            throw std::runtime_error("unexpected history result");
        }
        return result;
    };
    auto status=[&]{return call({{"op","changes"}});};
    auto action=[&](const char* op,Json q) {
        q["op"]=op;q["version"]=status().at("version");return call(q);
    };
    call({{"op","init"}});
    Handle<git_repository,git_repository_free> repo;
    check(git_repository_open(repo.out(),folder.string().c_str()));
    Handle<git_config,git_config_free> config;
    check(git_repository_config(config.out(),repo));
    check(git_config_set_bool(config,"commit.gpgsign",0));
    auto write=[&](const char* name,const char* value){std::ofstream(folder/name)<<value<<"\n";};
    auto read=[&]{std::string line;std::ifstream in(folder/"file.txt");std::getline(in,line);return line;};
    auto commit=[&](const char* data) {
        write("file.txt",data);action("stage",{{"path","file.txt"}});
        auto result=action("commit",{{"message",std::string(data)+"\n\n详细说明"},{"author","Original Author"},{"email","source@example.invalid"}});
        return result.at("commit").get<std::string>();
    };
    auto undo=[&] {
        auto state=status();
        return Json{{"op","undo"},{"version",state.at("version")},{"sha",state.at("version").at("head")},{"confirmed",true}};
    };
    auto getId=[](const std::string& sha){git_oid id{};check(git_oid_fromstr(&id,sha.c_str()));return id;};
    auto amend=[&](const std::string& message) {
        auto q=undo();
        q["op"]="amend";q["message"]=message;q["files"]=Json::array();
        q["author"]="Editor";q["email"]="editor@example.invalid";
        return q;
    };
    auto first=commit("root");
    auto rootEdit=amend("首次提交");
    auto invalid=rootEdit;invalid["confirmed"]=false;call(invalid,false);
    invalid=rootEdit;invalid["sha"]="stale";call(invalid,false);
    invalid=rootEdit;invalid.erase("files");call(invalid,false);
    call(amend("root\n\n详细说明"),false);
    check(git_config_set_bool(config,"commit.gpgsign",1));
    call(rootEdit,false);
    check(git_config_set_bool(config,"commit.gpgsign",0));
    first=call(rootEdit).at("commit").get<std::string>();
    if(status().at("undo").at("parents")!=0 || read()!="root" || !status().at("rows").empty())return 14;
    call(rootEdit,false);
    auto restoreRoot=amend("root\n\n详细说明");
    first=call(restoreRoot).at("commit").get<std::string>();
    auto request=undo();request["confirmed"]=false;call(request,false);
    auto undone=call(undo());
    if(read()!="root" || status().at("version").at("head")!="" || status().at("staged")!=0 ||
       status().at("rows").size()!=1 || undone.at("body")!="详细说明" || !status().at("undo").is_null())return 1;
    git_oid saved{};
    check(git_reference_name_to_id(&saved,repo,"ORIG_HEAD"));
    if(oid(&saved)!=first)return 2;
    auto base=commit("base");
    action("createBranch",{{"target","source"}});
    auto feature=commit("topic");
    check(git_config_set_string(config,"user.name","Tag Fixture"));
    check(git_config_set_string(config,"user.email","tag@example.invalid"));
    check(git_config_set_bool(config,"tag.gpgsign",0));
    auto id=getId(feature);
    {
        auto snapshot=status().at("version");
        auto query=Json{{"op","createTag"},{"name","release/测试"},{"sha",base},{"version",snapshot},{"confirmed",true}};
        auto tags=[&]{return call({{"op","history"}}).at("tags");};
        for(auto invalid:{"","-x","foo..bar","bad name","a.lock","/x","one:two","tip@{2}"}) {
            auto bad=query;bad["name"]=invalid;call(bad,false);
        }
        auto bad=query;bad["sha"]=first;call(bad,false);
        bad=query;bad["sha"]=base.substr(0,8);call(bad,false);
        bad=query;bad["confirmed"]=false;call(bad,false);
        bad=query;bad["version"]["head"]=base;call(bad,false);
        check(git_config_set_bool(config,"tag.gpgsign",1));call(query,false);
        check(git_config_set_bool(config,"tag.gpgsign",0));
        if(!tags().empty())return 22;
        auto light=call(query).at("tag");
        call(query,false);
        if(light.at("target")!=base || light.at("annotated") || tags()!=Json::array({light}) ||
           !status().at("undo").is_object())return 23;
        query["name"]="v1.0.0";query["sha"]=feature;query["message"]="第一次发布";
        auto history=call({{"op","history"}});
        query["tagger"]={{"name",history.at("author")},{"email",history.at("email")}};
        check(git_config_set_string(config,"user.email","changed@example.invalid"));
        call(query,false);
        check(git_config_set_string(config,"user.email","tag@example.invalid"));
        auto annotated=call(query).at("tag");
        if(annotated.at("target")==feature || !annotated.at("annotated") || !status().at("undo").is_null() ||
           tags()!=Json::array({light,annotated}))return 24;
        auto details=[&](Json tag,bool ok=true){tag["op"]="tagDetails";return call(tag,ok);};
        auto info=details(annotated);
        if(info.at("author")!="Tag Fixture" || info.at("message")!="第一次发布" ||
           info.at("truncated") || details(light).contains("message"))return 27;
        call(undo(),false);call(amend("blocked"),false);
        auto remove=[&](Json tag,bool ok=true) {
            tag["op"]="deleteTag";tag["version"]=snapshot;tag["confirmed"]=true;return call(tag,ok);
        };
        auto wrong=annotated;wrong["sha"]=base;remove(wrong,false);
        wrong=annotated;wrong["target"]=feature;remove(wrong,false);
        auto unconfirmed=annotated;
        unconfirmed.update({{"op","deleteTag"},{"version",snapshot},{"confirmed",false}});
        call(unconfirmed,false);
        remove(annotated);
        query["message"]=std::string(16383,'x')+"另一条说明";
        auto replaced=call(query).at("tag");
        details(annotated,false);
        info=details(replaced);
        if(!info.at("truncated") || info.at("message")!=std::string(16383,'x'))return 28;
        remove(annotated,false);
        if(tags()!=Json::array({light,replaced}))return 25;
        remove(replaced);
        remove(light);
        remove(light,false);
        if(!tags().empty() || status().at("version")!=snapshot || read()!="topic" ||
           !status().at("undo").is_object())return 26;
    }
    {
        Commit target;
        check(git_commit_lookup(target.out(),repo,&id));
        git_oid tag{};
        check(git_tag_create(&tag,repo,"reviewed",reinterpret_cast<git_object*>(target.ptr),git_commit_author(target),"marked",0));
        if(!status().at("undo").is_null())return 3;
        call(undo(),false);call(amend("protected"),false);
        check(git_tag_delete(repo,"reviewed"));
    }
    {
        Ref remote;
        check(git_reference_create(remote.out(),repo,"refs/remotes/origin/source",&id,0,nullptr));
        if(!status().at("undo").is_null())return 4;
        call(undo(),false);call(amend("protected"),false);
        check(git_reference_delete(remote));
    }
    if(status().at("undo").at("sha")!=feature)return 5;
    auto stale=undo();
    write("file.txt","index-only");action("stage",{{"path","file.txt"}});
    write("file.txt","working");call(stale,false);
    auto priorIndex=status().at("version").at("index");
    auto result=call(undo());
    if(!result.value("keptIndex",false) || priorIndex!=status().at("version").at("index") ||
       read()!="working" || status().at("version").at("head")!=base || status().at("rows").size()!=2)return 6;
    feature=commit("topic");
    auto replay=[&](bool pick,const std::string& sha,const std::string& target) {
        auto s=status();
        return Json{{"op","replayPreview"},{"action",pick?"pick":"revert"},{"version",s.at("version")},{"sha",sha},
            {"target",target},{"targetHead",s.at("branchTips").at(target)},{"author","New Committer"},{"email","dest@example.invalid"}};
    };
    auto apply=[&](Json q,const Json& plan) {
        q["op"]="replay";q["confirmed"]=true;q["message"]=plan.at("message");return q;
    };
    auto undoPick=[&](const Json& result) {
        auto q=result.at("pickUndo");
        q.update({{"op","undoPick"},{"confirmed",true},{"version",status().at("version")}});
        return q;
    };
    auto pick=replay(true,feature,"main");
    {
        auto fresh=pick;
        fresh["target"]="topic/replayed";fresh["createBase"]="";fresh.erase("targetHead");
        auto preview=call(fresh);
        if(preview.at("targetHead")!=base || status().at("branchTips").contains("topic/replayed"))return 59;
        auto create=apply(fresh,preview);
        call(create,false); // No confirmed base.
        create["targetHead"]=feature;call(create,false);
        create["targetHead"]=base;
        auto invalid=fresh;invalid["sha"]=base;call(invalid,false);
        auto created=call(create);
        if(!created.value("createdBranch",false) || status().at("version").at("branch")!="topic/replayed" ||
           read()!="topic" || status().at("branchTips").at("source")!=feature || status().at("branchTips").at("main")!=base)return 60;
        auto receipt=undoPick(created);
        if(receipt.at("count")!=1 || receipt.at("sourceHead")!=feature || receipt.at("previous")!=base ||
           receipt.at("commit")!=created.at("commit") || !receipt.at("created").get<bool>())return 101;
        write("extra.txt","keep");call(receipt,false);
        if(!fs::exists(folder/"extra.txt") || status().at("version").at("branch")!="topic/replayed")return 102;
        fs::remove(folder/"extra.txt");
        auto back=call(receipt);
        if(back.at("deleted")!="topic/replayed" || back.at("commit")!=feature || read()!="topic" ||
           status().at("version").at("branch")!="source" || status().at("branchTips").contains("topic/replayed"))return 103;
        call(undoPick(created),false);
        pick=replay(true,feature,"main");
    }
    auto plan=call(pick);
    if(plan.at("originalAuthor")!="Original Author" || !plan.at("conflicts").empty() || status().at("version").at("branch")!="source")return 7;
    auto submit=apply(pick,plan);
    auto bad=submit;bad["confirmed"]=false;call(bad,false);
    bad=submit;bad["targetHead"]=feature;call(bad,false);
    write("extra.txt","local");call(submit,false);fs::remove(folder/"extra.txt");
    auto pickResult=call(submit);
    {
        auto receipt=undoPick(pickResult);
        auto blocked=receipt;blocked["created"]=true;call(blocked,false);
        std::ofstream(folder/".git/refs/heads/source.lock")<<"locked";call(receipt,false);
        fs::remove(folder/".git/refs/heads/source.lock");
        if(status().at("version").at("branch")!="main" || status().at("branchTips").at("main")!=pickResult.at("commit"))return 104;
        auto back=call(receipt);
        if(back.value("created",true) || back.at("source")!="source" || back.at("commit")!=feature ||
           status().at("version").at("branch")!="source" || status().at("branchTips").at("main")!=base ||
           read()!="topic" || !status().at("rows").empty())return 105;
        pick=replay(true,feature,"main");
        pickResult=call(apply(pick,call(pick)));
        receipt["version"]=status().at("version");call(receipt,false);
    }
    auto picked=pickResult.at("commit").get<std::string>();
    if(read()!="topic" || status().at("version").at("branch")!="main" ||
       status().at("branchTips").at("source")!=feature || !status().at("rows").empty())return 8;
    {
        Commit actual;
        auto commitId=getId(picked);
        check(git_commit_lookup(actual.out(),repo,&commitId));
        if(std::string(git_commit_author(actual)->name)!="Original Author" ||
           std::string(git_commit_committer(actual)->name)!="New Committer" ||
           oid(git_commit_parent_id(actual,0))!=base || std::string(git_commit_body(actual))!="详细说明")return 9;
    }
    auto revert=replay(false,picked,"main");
    auto reversed=call(apply(revert,call(revert)));
    if(read()!="base" || status().at("version").at("head")!=reversed.at("commit") || !status().at("rows").empty() ||
       reversed.contains("pickUndo"))return 10;
    call(undoPick(pickResult),false);
    call(replay(false,picked,"main"),false);
    auto later=commit("later");
    auto conflict=replay(false,picked,"main");
    auto conflictPlan=call(conflict);
    if(conflictPlan.at("conflicts").size()!=1 || read()!="later")return 11;
    auto resolution=apply(conflict,conflictPlan);
    call(resolution,false);
    resolution["answers"]["file.txt"]={{"choice","edit"},{"content","combined\n"}};
    call(resolution);
    if(read()!="combined")return 12;
    auto cross=replay(true,later,"source");cross["switch"]=false;
    write("extra.txt","keep");
    auto selected=apply(cross,call(cross));
    selected["answers"]["file.txt"]={{"choice","theirs"}};
    auto crossResult=call(selected);
    if(status().at("version").at("branch")!="main" || read()!="combined" ||
       !fs::exists(folder/"extra.txt") || status().at("branchTips").at("source")==feature)return 13;
    auto preserved=status().at("version");
    auto restored=call(undoPick(crossResult));
    if(restored.at("commit")!=preserved.at("head") || status().at("version")!=preserved ||
       status().at("branchTips").at("source")!=feature || !fs::exists(folder/"extra.txt") || read()!="combined")return 106;
    call(undoPick(crossResult),false);
    call(selected);
    // A message-only amendment keeps both the staged blob and the newer worktree copy.
    write("file.txt","staged");action("stage",{{"path","file.txt"}});
    write("file.txt","unstaged");
    auto before=status();
    auto old=getId(before.at("version").value("head",""));
    auto edited=call(amend("修订摘要\n\n多行\n说明"));
    check(git_reference_name_to_id(&saved,repo,"ORIG_HEAD"));
    auto current=getId(edited.value("commit",""));
    Commit original,changed;
    check(git_commit_lookup(original.out(),repo,&old));
    check(git_commit_lookup(changed.out(),repo,&current));
    if(!git_oid_equal(&saved,&old) || !git_oid_equal(git_commit_tree_id(original),git_commit_tree_id(changed)) ||
       !git_oid_equal(git_commit_parent_id(original,0),git_commit_parent_id(changed,0)) ||
       std::string(git_commit_author(changed)->name)!=git_commit_author(original)->name ||
       std::string(git_commit_committer(changed)->name)!="Editor" ||
       std::string(git_commit_message_raw(changed))!="修订摘要\n\n多行\n说明" ||
       before.at("version").at("index")!=status().at("version").at("index") || read()!="unstaged")return 15;
    auto selectedEdit=amend("部分文件");
    selectedEdit["files"].push_back({{"path","extra.txt"},{"staged",false}});
    call(selectedEdit);
    if(read()!="unstaged" || status().at("rows").size()!=2 || status().at("staged")!=1 ||
       status().at("rows").at(0).at("path")!="file.txt")return 16;
    auto partial=amend("部分文件");
    partial["files"].push_back({{"path","file.txt"},{"staged",true}});
    call(partial);
    if(read()!="unstaged" || status().at("staged")!=0 || status().at("rows").size()!=1)return 17;
    auto currentState=status();
    Json branch={{"op","checkout"},{"target","from-history"},{"version",currentState.at("version")},{"startPoint",base}};
    auto choose=local(folder.string(),branch);
    if(!choose.value("chooseStrategy",false) || status().at("branchTips").contains("from-history"))return 18;
    branch["strategy"]="leave";
    call(branch,false);
    branch["confirmed"]=true;
    auto unrelated=branch;unrelated["startPoint"]=first;call(unrelated,false);
    auto existing=branch;existing["target"]="source";call(existing,false);
    if(read()!="unstaged" || status().at("version")!=currentState.at("version"))return 19;
    call(branch);
    auto branched=status();
    if(branched.at("version").at("head")!=base || branched.at("version").at("branch")!="from-history" ||
       branched.at("branchTips").at("main")!=currentState.at("version").at("head") ||
       read()!="base" || !branched.at("rows").empty())return 20;
    action("checkout",{{"target","main"}});
    if(status().at("stashes").size()!=1)return 21;
    auto previewReset=[&](const std::string& sha,bool ok=true) {
        return call({{"op","resetPreview"},{"sha",sha},{"version",status().at("version")}},ok);
    };
    auto confirmReset=[&](const std::string& sha) {
        auto plan=previewReset(sha);
        plan["op"]="reset";plan["confirmed"]=true;return plan;
    };
    auto boundary=status().at("version").value("head","");
    auto boundaryId=getId(boundary);
    Ref upstream;
    check(git_reference_create(upstream.out(),repo,"refs/remotes/origin/main",&boundaryId,0,nullptr));
    auto middle=commit("intermediate"),end=commit("last change");
    previewReset(end,false);previewReset(base,false);previewReset(boundary.substr(0,8),false);
    previewReset(status().at("branchTips").value("source",""),false);
    auto reset=confirmReset(boundary);
    if(reset.at("count")!=2 || reset.at("keptIndex") || reset.at("dirty"))return 61;
    auto denied=reset;denied["confirmed"]=false;call(denied,false);
    denied=reset;denied["count"]=1;call(denied,false);
    denied=reset;denied["version"]["branch"]="source";call(denied,false);
    auto middleId=getId(middle);
    {
        Commit mid;
        check(git_commit_lookup(mid.out(),repo,&middleId));
        git_oid marked{};
        check(git_tag_create(&marked,repo,"checkpoint",reinterpret_cast<git_object*>(mid.ptr),git_commit_author(mid),"hold",0));
        call(reset,false);
        check(git_tag_delete(repo,"checkpoint"));
        Ref tracking;
        check(git_reference_create(tracking.out(),repo,"refs/remotes/other/feature",&middleId,0,nullptr));
        call(reset,false);
        check(git_reference_delete(tracking));
    }
    write(".git/refs/heads/main.lock","locked");call(reset,false);
    fs::remove(folder/".git/refs/heads/main.lock");
    write("file.txt","newer copy");call(reset,false);
    if(status().at("version")!=reset.at("version") || read()!="newer copy")return 62;
    auto moved=call(confirmReset(boundary));
    check(git_reference_name_to_id(&saved,repo,"ORIG_HEAD"));
    if(moved.contains("warning") || oid(&saved)!=end || read()!="newer copy" ||
       status().at("version").at("head")!=boundary || status().at("staged")!=0)return 63;
    // An integrated second parent may itself be protected, even when the
    // merge commit is unpublished and has exactly the first parent's tree.
    auto left=commit("first parent");
    auto leftId=getId(left),rightId=getId(end);
    Commit a,b;
    check(git_commit_lookup(a.out(),repo,&leftId));
    check(git_commit_lookup(b.out(),repo,&rightId));
    Tree tree;
    check(git_commit_tree(tree.out(),a));
    const git_commit* parents[]={a.ptr,b.ptr};
    git_oid merge{};
    check(git_commit_create(&merge,repo,"HEAD",git_commit_author(a),git_commit_committer(a),nullptr,
        "merge",tree,2,parents));
    // The endpoints define the net tree diff, not the sum of each patch.
    auto review=[&](Json commits,bool ok=true) {
        return call({{"op","diff"},{"sha",commits.at(0)},{"fileIndex",0},{"range",commits},{"includeTotals",true}},ok);
    };
    auto mergedId=oid(&merge);
    call({{"op","squashPreview"},{"version",status().at("version")},{"selection",Json::array({mergedId,left})},{"onto",left}},false);
    auto complete=review(Json::array({mergedId,left,end,middle}));
    if(complete.at("rangeInfo")!=Json{{"base",boundary},{"excluded",Json::array()},{"extra",0}} ||
       complete.at("totals")!=Json{{"added",1},{"removed",1}} ||
       complete.value("text","").find("+first parent")==std::string::npos)return 75;
    auto partialRange=review(Json::array({left,end,middle}));
    if(partialRange.at("rangeInfo").at("excluded")!=Json::array({end,middle}) ||
       partialRange.at("rangeInfo").at("extra")!=0)return 76;
    auto mergeRange=review(Json::array({mergedId,left}));
    if(mergeRange.at("rangeInfo").at("extra")!=2 || !mergeRange.at("rangeInfo").at("excluded").empty())return 77;
    Json details={{"op","diff"},{"sha",mergedId},{"range",Json::array({mergedId,left})},
        {"fileIndex",0},{"includeTotals",true},{"rangeMembers",true}};
    auto ids=call(details).at("rangeInfo").at("extraIds");
    if(ids!=Json::array({end,middle}))return 120;
    auto members=call({{"op","rangeCommits"},{"ids",ids}}).at("rows");
    if(members.size()!=2 || members.at(0).at("sha")!=end || members.at(1).at("sha")!=middle ||
       members.at(0).at("title").get<std::string>()!=git_commit_summary(b) ||
       members.at(0).at("author").get<std::string>()!=git_commit_author(b)->name)return 121;
    details["includeTotals"]=false;
    if(call(details).contains("rangeInfo"))return 122;
    call({{"op","rangeCommits"},{"ids",Json::array({"invalid"})}},false);
    call({{"op","rangeCommits"},{"ids",Json::array()}},false);
    call({{"op","rangeCommits"},{"ids",Json(101,end)}},false);
    review(Json::array({mergedId,mergedId}),false);
    review(Json::array({mergedId,"invalid"}),false);
    review(Json::array({mergedId}),false);
    // This merge has exactly its first parent's tree. Using the wrong
    // mainline would replay a change instead of preserving an empty step.
    auto picks=action("replayPreview",{{"action","pick"},{"sha",left},{"picks",Json::array({left,mergedId})},
        {"target","preview/merge"},{"createBase",""},{"switch",false}});
    const auto& steps=picks.at("review").at("steps");
    if(picks.at("targetHead")!=boundary || steps.size()!=2 || steps.front().at("empty")!=false ||
       steps.back().at("merge")!=true || steps.back().at("empty")!=true ||
       status().at("branchTips").contains("preview/merge"))return 89;
    auto full=confirmReset(boundary);
    if(full.at("count")!=4)return 64;
    Ref side;
    check(git_reference_create(side.out(),repo,"refs/remotes/other/side",&middleId,0,nullptr));
    {
        auto log=[&]{return call({{"op","history"}}).at("rows");};
        if(log().front().contains("onOrigin"))return 78;
        check(git_config_set_string(config,"remote.origin.url","https://github.com/sample/project.git"));
        auto localOnly=log();
        if(localOnly.front().at("onOrigin") || !historyUrl("sample/project",localOnly.front()).empty())return 79;
        for(auto& row:localOnly)if(row.at("sha")==middle && row.at("onOrigin"))return 80;
        Ref published;
        check(git_reference_create(published.out(),repo,"refs/remotes/origin/topic/side",&rightId,0,nullptr));
        auto mixed=log();
        size_t checked=0;
        for(auto& row:mixed) {
            auto sha=row.value("sha","");
            bool expected=sha!=mergedId && sha!=left;
            if(row.at("onOrigin")!=expected)return 81;
            if(sha==middle || sha==end || sha==boundary)++checked;
        }
        if(checked!=3)return 82;
        Ref publishedMerge;
        check(git_reference_create(publishedMerge.out(),repo,"refs/remotes/origin/merged",&merge,0,nullptr));
        auto pushed=log();
        for(auto& row:pushed)if(!row.value("onOrigin",false))return 83;
        auto url="https://github.com/sample/project/commit/"+mergedId;
        if(historyUrl("sample/project",pushed.front())!=url ||
           historyUrl("sample/project",pushed.front(),"abc")!=url+
            "#diff-ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad" ||
           !historyUrl("sample/project?bad",pushed.front()).empty())return 84;
        if(snapshotUrl("sample/project",mergedId,"docs/文 #%.md")!=
           "https://github.com/sample/project/blob/"+mergedId+"/docs/%E6%96%87%20%23%25.md")return 86;
        for(auto path:{"","/abs","a//b","a/./b","a/../b","a/","a\\b","a\nb"})
            if(!snapshotUrl("sample/project",mergedId,path).empty())return 87;
        if(!snapshotUrl("sample/project?x",mergedId,"abc").empty() ||
           !snapshotUrl("sample/project","main","abc").empty())return 88;
        auto blob="https://github.com/sample/project/blob/"+mergedId+"/docs/%E6%96%87%20%23%25.md";
        if(snapshotLines("sample/project",mergedId,"docs/文 #%.md",4,4)!=blob+"#L4" ||
           snapshotLines("sample/project",mergedId,"docs/文 #%.md",4,17)!=blob+"#L4-L17" ||
           !snapshotLines("sample/project",mergedId,"a",0,1).empty() ||
           !snapshotLines("sample/project",mergedId,"a",2,1).empty() ||
           !snapshotLines("sample/project",mergedId,"a/../b",1,1).empty() ||
           complete.contains("lineSource"))return 126;
        auto bad=pushed.front();bad["sha"]="short";
        if(!historyUrl("sample/project",bad).empty())return 85;
        check(git_reference_delete(publishedMerge));
        check(git_reference_delete(published));
        check(git_config_delete_entry(config,"remote.origin.url"));
    }
    call(full,false);
    check(git_reference_delete(side));
    write("file.txt","saved only in index");action("stage",{{"path","file.txt"}});
    write("file.txt","latest on disk");call(full,false);
    auto keep=confirmReset(boundary);
    auto kept=call(keep);
    check(git_reference_name_to_id(&saved,repo,"ORIG_HEAD"));
    if(!git_oid_equal(&saved,&merge) || !kept.value("keptIndex",false) || read()!="latest on disk" ||
       status().at("version").at("index")!=keep.at("version").at("index") ||
       status().at("version").at("head")!=boundary || status().at("staged")!=1)return 65;
    call(keep,false);
    auto one=commit("first old version");
    auto two=commit("current branch version");
    auto inspect=[&](const std::string& target) {
        return Json{{"op","checkoutCommit"},{"target",target},{"confirmed",true},{"version",status().at("version")}};
    };
    auto active=[&]{return call({{"op","changes"},{"branchActivity",true}});};
    auto visit=inspect(one);
    auto unconfirmed=visit;unconfirmed.erase("confirmed");call(unconfirmed,false);
    call(inspect(two),false);call(inspect(one.substr(0,8)),false);call(inspect(end),false);
    write(".git/HEAD.lock","locked");call(visit,false);fs::remove(folder/".git/HEAD.lock");
    if(read()!="current branch version" || status().at("version")!=visit.at("version"))return 66;
    write("file.txt","work in progress");
    if(!call(visit,false).value("chooseStrategy",false))return 67;
    visit["strategy"]="bring";call(visit,false);
    if(read()!="work in progress" || status().at("version")!=visit.at("version"))return 68;
    visit["strategy"]="leave";
    using Phase=CheckoutPhase;
    std::vector<Phase> phases;
    bool copied=false;
    CheckoutProgress watch=[&](Phase phase,size_t done,size_t total) {
        if(phases.empty() || phases.back()!=phase)phases.push_back(phase);
        if(phase==Phase::CheckingOut && done && done==total)copied=true;
    };
    if(!call(visit,true,&watch).value("stashed",false) || !copied ||
       phases!=std::vector<Phase>{Phase::Checking,Phase::Stashing,Phase::CheckingOut,Phase::UpdatingHead})return 69;
    auto oldView=active();
    if(!oldView.at("version").value("detached",false) || oldView.at("version").at("head")!=one ||
       oldView.at("branchTips").at("main")!=two || oldView.value("returnBranch","")!="main" ||
       !oldView.at("undo").is_null() || read()!="first old version")return 70;
    call(visit,false);
    call({{"op","stage"},{"path","file.txt"},{"version",oldView.at("version")}},false);
    call(inspect(boundary));
    if(active().value("returnBranch","")!="main")return 71;
    auto back=Json{{"op","checkout"},{"target","main"},{"expectedTip",one},{"version",status().at("version")}};
    call(back,false);
    back["expectedTip"]=two;
    write("portable.txt","keep local file");
    if(!call(back,false).value("chooseStrategy",false))return 72;
    back["strategy"]="leave";call(back,false);
    phases.clear();copied=false;
    back["strategy"]="bring";call(back,true,&watch);
    if(!copied || phases!=std::vector<Phase>{Phase::Checking,Phase::CheckingOut,Phase::UpdatingHead})return 107;
    if(status().at("version").at("branch")!="main" || !fs::exists(folder/"portable.txt") ||
       status().at("stashes").size()!=2 || read()!="current branch version")return 73;
    fs::remove(folder/"portable.txt");
    call(inspect(one));
    write("file.txt","edit at old revision");
    auto fork=Json{{"op","createBranch"},{"target","review/old"},{"version",status().at("version")}};
    phases.clear();
    call(fork,false);fork["confirmed"]=true;call(fork,true,&watch);
    if(phases!=std::vector<Phase>{Phase::Checking,Phase::UpdatingHead})return 108;
    auto continued=active();
    if(continued.at("version").at("branch")!="review/old" || continued.at("version").at("head")!=one ||
       continued.at("branchTips").at("main")!=two || continued.contains("returnBranch") ||
       read()!="edit at old revision" || continued.at("rows").size()!=1)return 74;
    std::cout<<"Detached checkout, branch return, reset range, merge protection, undo, amend, protected refs, draft restoration, cherry-pick, revert and historical branch passed\n";
}
