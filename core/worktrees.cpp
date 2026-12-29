#include "worktrees.hpp"
#include <algorithm>
#include <filesystem>
#include <string_view>

namespace mygh::gitdetail {
namespace {
namespace fs=std::filesystem;
using Repository=Handle<git_repository,git_repository_free>;
struct Names {
    git_strarray values{};
    ~Names(){git_strarray_dispose(&values);}
};
std::string pathText(fs::path path) {
    path=path.lexically_normal();
    if(!path.has_filename() && path.has_relative_path())path=path.parent_path();
    auto utf=path.make_preferred().u8string();
    return {utf.begin(),utf.end()};
}
bool same(const fs::path& a,const fs::path& b) {
    std::error_code ec;
    return fs::equivalent(a,b,ec) && !ec;
}
bool localPath(const fs::path& p) {
#ifdef _WIN32
    if(p.root_name().native().size()!=2 || p.root_name().native().back()!=L':')return false;
#endif
    return p.is_absolute();
}
// Capture identity from the opened repository, including the per-worktree
// administrative directory. Two checkouts can have the same detached tip.
Json identity(git_repository* repo) {
    auto dir=git_repository_workdir(repo);
    if(!dir || git_repository_is_bare(repo))throw std::runtime_error("工作树没有可用的目录");
    Json item={{"path",pathText(fs::u8path(dir))},{"gitDir",pathText(fs::u8path(git_repository_path(repo)))},
        {"common",pathText(fs::u8path(git_repository_commondir(repo)))},{"main",!git_repository_is_worktree(repo)},
        {"branch",""},{"head",""}};
    Ref head;
    check(git_reference_lookup(head.out(),repo,"HEAD"));
    if(auto name=git_reference_symbolic_target(head)) {
        std::string_view branch(name);
        if(branch.starts_with("refs/heads/"))item["branch"]=std::string(branch.substr(11));
    }
    git_oid tip{};
    int rc=git_reference_name_to_id(&tip,repo,"HEAD");
    if(!rc)item["head"]=oid(&tip);
    else if((rc!=GIT_ENOTFOUND && rc!=GIT_EUNBORNBRANCH) || item.at("branch")=="")check(rc);
    return item;
}
}
void checkWorktree(git_repository* repo,const Json& expected) {
    if(identity(repo)!=expected)throw std::runtime_error("工作树目录、分支或提交已变化，请刷新后再切换");
}
Json worktreeList(git_repository* repo) {
    auto current=fs::u8path(git_repository_path(repo));
    auto common=fs::u8path(git_repository_commondir(repo));
    Json rows=Json::array();
    auto add=[&](git_repository* candidate,bool locked) {
        auto key=identity(candidate);
        rows.push_back({{"current",same(current,fs::u8path(git_repository_path(candidate)))},
            {"locked",locked},{"path",key.at("path")},{"main",key.at("main")},{"identity",std::move(key)}});
    };
    if(!git_repository_is_worktree(repo))add(repo,false);
    else {
        Repository mainRepo;
        if(!git_repository_open(mainRepo.out(),git_repository_commondir(repo)) &&
           !git_repository_is_bare(mainRepo) && !git_repository_is_worktree(mainRepo) &&
           same(common,fs::u8path(git_repository_path(mainRepo))))add(mainRepo,false);
    }
    Names names;
    check(git_worktree_list(&names.values,repo),"无法读取关联工作树");
    for(size_t i=0;i<names.values.count;++i) {
        auto name=names.values.strings[i];
        Handle<git_worktree,git_worktree_free> tree;
        if(git_worktree_lookup(tree.out(),repo,name)<0)continue;
        auto path=fs::u8path(git_worktree_path(tree));
        if(!localPath(path))continue;
        bool locked=git_worktree_is_locked(nullptr,tree)>0;
        Repository linked;
        // A moved checkout can leave an unrelated repository at the old
        // path. Verify both links before showing it as a switch destination.
        if(!git_worktree_validate(tree) && !git_repository_open_from_worktree(linked.out(),tree) &&
           git_repository_is_worktree(linked) && git_repository_workdir(linked) &&
           same(path,fs::u8path(git_repository_workdir(linked))) &&
           same(common,fs::u8path(git_repository_commondir(linked))) &&
           same(common/"worktrees"/fs::u8path(name),fs::u8path(git_repository_path(linked)))) {
            try {add(linked,locked);continue;} catch(const std::runtime_error&) {}
        }
        rows.push_back({{"path",pathText(path)},{"current",false},{"main",false},{"locked",locked},{"unavailable",true}});
    }
    std::sort(rows.begin(),rows.end(),[](const Json& a,const Json& b) {
        if(a.at("main")!=b.at("main"))return a.at("main").get<bool>();
        return a.at("path")<b.at("path");
    });
    return rows;
}
}
