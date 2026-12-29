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
    auto base=fs::temp_directory_path()/("mygh-module-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    struct Cleanup {
        fs::path path;
        ~Cleanup(){std::error_code ec;fs::remove_all(path,ec);}
    } cleanup{base};
    const std::string name="plugins/widget";
    auto root=base/"parent",child=root/name;
    auto call=[](const fs::path& folder,Json q,bool success=true) {
        auto r=local(folder.string(),q);
        if(r.value("ok",false)!=success)throw std::runtime_error(q.dump()+" => "+r.dump());
        return r;
    };
    auto state=[&](const fs::path& path){return call(path,{{"op","changes"}});};
    auto action=[&](const fs::path& path,const char* op,const std::string& file,bool ok=true) {
        return call(path,{{"op",op},{"version",state(path).at("version")},{"path",file},
            {"message","update"},{"author","Example"},{"email","test@example.invalid"}},ok);
    };
    auto record=[&](const fs::path& path){return action(path,"commit","").at("commit").get<std::string>();};
    auto childCommit=[&](const char* bytes) {
        std::ofstream(child/"data.txt")<<bytes;
        action(child,"stage","data.txt");
        return record(child);
    };
    auto preview=[&](Json q) {
        auto r=call(root,q);
        if(!r.contains("module") || r.contains("hunks") || r.contains("lineKeys") || r.contains("added"))
            throw std::runtime_error("expected a submodule diff: "+r.dump());
        return r.at("module");
    };
    auto history=[&](const std::string& sha,int file=0) {
        return preview({{"op","diff"},{"sha",sha},{"fileIndex",file}});
    };
    auto pointer=[&](const std::string& target) {
        Handle<git_repository,git_repository_free> repo;
        Handle<git_index,git_index_free> index;
        check(git_repository_open(repo.out(),root.string().c_str()));
        check(git_repository_index(index.out(),repo));
        git_index_entry entry{};entry.path=name.c_str();entry.mode=GIT_FILEMODE_COMMIT;
        if(target.empty())check(git_index_remove_bypath(index,name.c_str()));
        else {
            check(git_oid_fromstr(&entry.id,target.c_str()));
            check(git_index_add(index,&entry));
        }
        check(git_index_write(index));
    };
    fs::create_directories(child);
    call(child,{{"op","init"}});
    auto first=childCommit("one");
    call(root,{{"op","init"}});
    std::ofstream(root/".gitmodules")<<"[submodule \"widget-source\"]\n\tpath = plugins/widget\n\turl = https://github.com/octo-lab/widget.git\n";
    action(root,"stage",".gitmodules");
    pointer(first);
    auto initial=record(root);
    auto added=history(initial,1);
    if(added.at("before")!="" || added.at("after")!=first || added.value("repo","")!="octo-lab/widget" ||
       !added.contains("target"))throw std::runtime_error("new module: "+added.dump());
    auto oldTarget=added.at("target").at("identity");
    call(child,{{"op","changes"},{"worktreeTarget",oldTarget}});
    Json work={{"op","diff"},{"path",name}},staged=work;
    staged["staged"]=true;
    std::ofstream(child/"data.txt")<<"work";
    std::ofstream(child/"draft.txt")<<"pending";
    auto dirty=preview(work);
    auto rows=state(root).at("rows");
    if(!dirty.at("modified") || !dirty.at("untracked") || dirty.at("after")!=first ||
       rows.size()!=1 || !rows.at(0).value("moduleOnly",false))throw std::runtime_error(dirty.dump()+rows.dump());
    action(root,"stage",name,false);
    auto selected=Json::array({Json{{"path",name},{"staged",false}}});
    call(root,{{"op","commit"},{"version",state(root).at("version")},{"files",selected},{"message","no pointer"},
        {"author","Example"},{"email","test@example.invalid"}},false);
    auto second=childCommit("two");
    call(child,{{"op","changes"},{"worktreeTarget",oldTarget}},false);
    auto changed=preview(work);
    if(changed.at("before")!=first || changed.at("after")!=second || changed.at("modified") ||
       !changed.at("untracked") || state(root).at("rows").at(0).value("moduleOnly",true))return 3;
    auto current=state(root).at("version");
    call(root,{{"op","stage"},{"version",current},{"path",name},{"moduleHead",first}},false);
    if(state(root).at("version")!=current)return 10;
    action(root,"applyHunk",name,false);
    action(root,"stage",name);
    auto cached=preview(staged);
    if(cached.at("before")!=first || cached.at("after")!=second || cached.at("working") || cached.at("untracked"))return 4;
    action(root,"unstage",name);
    if(preview(work).at("after")!=second)return 5;
    auto saved=call(root,{{"op","commit"},{"version",state(root).at("version")},{"files",selected},{"message","pointer"},
        {"author","Example"},{"email","test@example.invalid"}}).at("commit").get<std::string>();
    childCommit("three");
    if(history(saved).at("after")!=second || history(initial,1).at("after")!=first)return 6;
    fs::rename(child,base/"away");
    fs::create_directories(child);
    auto absent=history(saved);
    if(absent.contains("target") || absent.at("before")!=first || absent.at("after")!=second)return 7;
    std::ofstream(root/".gitmodules")<<"[submodule \"widget-source\"]\n\tpath = plugins/widget\n\turl = https://example.invalid/widget.git\n";
    if(history(saved).contains("repo"))return 8;
    pointer("");
    auto removed=history(record(root));
    if(removed.at("before")!=second || removed.at("after")!="" || !removed.at("removed") || removed.contains("target"))return 9;
    std::cout<<"PASS submodule pointers, internal changes, stage, selection and missing checkout\n";
}
