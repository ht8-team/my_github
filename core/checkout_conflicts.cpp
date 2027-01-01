#include "checkout_conflicts.hpp"
#include "large_files.hpp"
#include "stash.hpp"
#include "worktrees.hpp"
#include <filesystem>
#ifdef _WIN32
#include "worktree_win.hpp"
#endif

namespace mygh::gitdetail {
namespace {
namespace fs=std::filesystem;
constexpr auto changed="工作区、搁置记录或目标已变化，未搁置。请重新选择分支。";

// Hash raw bytes, including untracked content. Git's index checksum alone
// cannot distinguish edits made while the confirmation window was open.
std::string worktreeId(git_repository* repo,const std::string& name,bool deleted) try {
    auto root=fs::u8path(git_repository_workdir(repo));
#ifdef _WIN32
    auto file=worktree::checkedPath(root,name);
#else
    auto file=root;
    for(const auto& part:fs::u8path(name)) {
        if(part.has_root_path() || part==".." || part==".")throw std::runtime_error(changed);
        file/=part;
        if(fs::is_symlink(fs::symlink_status(file)))throw std::runtime_error(changed);
    }
#endif
    // A staged deletion can hide an ignored replacement at the same path.
    // INCLUDE_UNTRACKED would not save that replacement.
    if(deleted) {
        if(fs::symlink_status(file).type()!=fs::file_type::not_found)
            throw std::runtime_error("删除的路径上仍有本地文件，请先移走同名文件。");
        return {};
    }
    if(!fs::is_regular_file(file))throw std::runtime_error(changed);
    auto utf=file.u8string();
    git_oid id{};
    check(git_odb_hashfile(&id,reinterpret_cast<const char*>(utf.c_str()),GIT_OBJECT_BLOB),changed);
    return oid(&id);
} catch(const fs::filesystem_error&) {
    throw std::runtime_error("无法核对本地文件，请检查路径和读取权限。");
}
}

void BlockedFiles::add(const char* path) noexcept {
    try {
        if(!path || !*path || (paths.size()>=limit && !paths.contains(path)))truncated=true;
        else paths.emplace(path);
    } catch(...) {truncated=true;}
}
void BlockedFiles::describe(Json& result) const {
    if(!paths.empty())result["blockedFiles"]=paths;
    if(truncated)result["truncated"]=true;
}

void CheckoutConflicts::observe(git_checkout_options& options) {
    options.notify_flags=GIT_CHECKOUT_NOTIFY_CONFLICT;
    options.notify_payload=&blocked;
    options.notify_cb=[](git_checkout_notify_t,const char* path,const git_diff_file*,
                         const git_diff_file*,const git_diff_file*,void* context) noexcept {
        static_cast<BlockedFiles*>(context)->add(path);
        return 0; // SAFE checkout decides whether the transition can proceed.
    };
}

Json CheckoutConflicts::snapshot(git_repository* repo,git_commit* dest,const Json& request) const {
    const auto& version=request.at("version");
    auto branch=version.value("branch","");
    if(blocked.truncated || blocked.paths.empty() || version.value("detached",false) || branch.empty() ||
       git_repository_state(repo)!=GIT_REPOSITORY_STATE_NONE)throw std::runtime_error(changed);
    if(!branchStashes(repo,branch).empty())
        throw std::runtime_error("当前分支已有搁置。请先核对已有记录或提交本地更改。");
    git_status_options options=GIT_STATUS_OPTIONS_INIT;
    options.flags=GIT_STATUS_OPT_INCLUDE_UNTRACKED|GIT_STATUS_OPT_RECURSE_UNTRACKED_DIRS;
    Handle<git_status_list,git_status_list_free> list;
    check(git_status_list_new(list.out(),repo,&options),changed);
    auto count=git_status_list_entrycount(list);
    if(!count || count>BlockedFiles::limit)throw std::runtime_error(changed);
    auto pending=blocked.paths;
    Json files=Json::array();
    for(size_t i=0;i<count;++i) {
        auto item=git_status_byindex(list,i);
        auto delta=item->index_to_workdir?item->index_to_workdir:item->head_to_index;
        if(!delta || !delta->new_file.path || gitlink(item->head_to_index) || gitlink(item->index_to_workdir) ||
           (item->status&(GIT_STATUS_CONFLICTED|GIT_STATUS_WT_UNREADABLE)))
            throw std::runtime_error("更改包含特殊路径，请先在原工作区处理。");
        std::string name=delta->new_file.path;
        if(lfsFilter(repo,name.c_str(),false))throw std::runtime_error("更改包含 Git LFS 文件，请先核对原件。");
        pending.erase(name);
        files.push_back({name,item->status,delta->new_file.mode,worktreeId(repo,name,delta->status==GIT_DELTA_DELETED)});
    }
    if(!pending.empty())throw std::runtime_error("列表包含无法搁置的路径。请先移走同名文件或检查忽略规则。");
    Ref current;
    Handle<git_index,git_index_free> index;
    check(git_repository_head(current.out(),repo),changed);
    check(git_repository_index(index.out(),repo),changed);
    check(git_index_read(index,1),changed);
    if(!git_reference_is_branch(current) || branch!=git_reference_shorthand(current) ||
       oid(git_reference_target(current))!=version.value("head","") ||
       oid(git_index_checksum(index))!=version.value("index",""))throw std::runtime_error(changed);
    Json scope=request;
    scope.erase("strategy");scope.erase("stashRetry");
    scope["destination"]=oid(git_commit_id(dest));
    scope["worktree"]=git_repository_workdir(repo);
    blocked.describe(scope);
    scope["files"]=std::move(files);
    auto bytes=scope.dump();
    git_oid id{};
    check(git_odb_hash(&id,bytes.data(),bytes.size(),GIT_OBJECT_BLOB),changed);
    return {{"review",oid(&id)},{"count",count}};
}

Json CheckoutConflicts::failure(git_repository* repo,git_commit* dest,const Json& request,int rc,bool stashed) const {
    Json result={{"error",stashed?"切换失败，更改已搁置在原分支。请核对工作区和搁置列表。":
                                  "无法完成检出，请检查工作区和文件权限。"}};
    if(rc!=GIT_ECONFLICT || blocked.paths.empty())return result;
    blocked.describe(result);
    if(stashed)return result;
    result["error"]="切换会覆盖本地文件，请先保存更改或移走同名文件。";
    if(request.at("version").value("detached",false))
        result["error"]="分离 HEAD 上的更改无法按分支搁置，请先新建分支保存。";
    else if(!blocked.truncated && request.value("strategy","")=="bring" && !request.contains("stashRetry")) {
        try {result["stashRetry"]=snapshot(repo,dest,request);}
        catch(const std::runtime_error& e){result["error"]=e.what();}
    }
    return result;
}

void CheckoutConflicts::verifyRetry(git_repository* repo,git_commit* dest,const Json& request) {
    if(!request.contains("stashRetry"))return;
    // A newly ignored collision would survive the stash. Recheck the actual
    // checkout plan as well as every path that the stash would consume.
    CheckoutConflicts review;
    git_checkout_options options=GIT_CHECKOUT_OPTIONS_INIT;
    options.checkout_strategy=GIT_CHECKOUT_SAFE|GIT_CHECKOUT_DONT_OVERWRITE_IGNORED|
        GIT_CHECKOUT_DRY_RUN|GIT_CHECKOUT_DONT_WRITE_INDEX;
    review.observe(options);
    if(request.value("strategy","")!="leave" ||
       git_checkout_tree(repo,reinterpret_cast<git_object*>(dest),&options)!=GIT_ECONFLICT ||
       review.snapshot(repo,dest,request)!=request.at("stashRetry"))
        throw std::runtime_error(changed);
}
}
