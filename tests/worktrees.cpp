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
    change(linked,"commit");
    if(local(linked.string(),query).at("ok"))return fail(__LINE__);
    fs::rename(linked,moved);
    trees=list(main);
    if(trees.size()!=2 || !trees[1].value("unavailable",false) || trees[1].contains("identity") ||
       local(linked.string(),query).at("ok"))return fail(__LINE__);
    fs::create_directories(linked);
    call(linked,{{"op","init"}});
    if(!list(main)[1].value("unavailable",false) || local(linked.string(),query).at("ok"))return fail(__LINE__);
    return 0;
}
