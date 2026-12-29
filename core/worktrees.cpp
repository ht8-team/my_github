#include "worktrees.hpp"
#include "local.hpp"
#include "git_http.hpp"
#include "new_repository.hpp"
#include <fstream>
#include <cwchar>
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
namespace {
// Git can leave an administrative HEAD behind when a drive is offline.
// A missing checkout still reserves its branch and directory.
void checkReservations(git_repository* repo,const fs::path& common,const fs::path& dest,const std::string& branch) {
    Names names;
    check(git_worktree_list(&names.values,repo),"无法核对关联工作树");
    auto ref="refs/heads/"+branch;
    for(size_t i=0;i<names.values.count;++i) {
        auto name=names.values.strings[i];
        Handle<git_worktree,git_worktree_free> tree;
        check(git_worktree_lookup(tree.out(),repo,name),"无法核对工作树，请先检查 Git 工作树列表");
        auto other=fs::u8path(git_worktree_path(tree));
        bool reserved=pathText(other)==pathText(dest);
#ifdef _WIN32
        // The destination does not exist yet. Compare the existing parents
        // by file identity to account for short paths and directory junctions.
        if(!reserved && localPath(other) && !_wcsicmp(other.filename().c_str(),dest.filename().c_str()))
            reserved=same(other.parent_path(),dest.parent_path());
#endif
        if(reserved)
            throw std::runtime_error("目录仍关联其他工作树，请选择新目录");
        std::ifstream input(common/"worktrees"/fs::u8path(name)/"HEAD",std::ios::binary);
        char line[4096]{};
        if(!input.getline(line,sizeof line))throw std::runtime_error("无法核对关联工作树的 HEAD");
        std::string_view head(line);
        if(head.ends_with('\r'))head.remove_suffix(1);
        if(head.starts_with("ref:")) {
            head.remove_prefix(4);
            while(!head.empty() && (head.front()==' ' || head.front()=='\t'))head.remove_prefix(1);
            if(head==ref)throw std::runtime_error("此分支已在其他工作树中检出，请选择其他分支");
        }
    }
}
}
Json addWorktree(git_repository* repo,const Json& q) {
    auto source=identity(repo);
    auto parent=q.value("parent",""),name=q.value("name",""),target=q.value("target","");
    if(source.at("head")=="")throw std::runtime_error("请先完成首次提交");
    if(parent.find_first_of("\r\n\0",0,3)!=parent.npos || !localPath(fs::u8path(parent)))
        throw std::runtime_error("请选择已存在的本地父目录");
    if(name.empty() || name.find_first_of("/\\:")!=name.npos || name.find('\0')!=name.npos)
        throw std::runtime_error("工作树名称只能包含一个文件夹名");
    std::error_code ec;
    auto root=fs::canonical(fs::u8path(parent),ec);
    if(ec || !fs::is_directory(root,ec))throw std::runtime_error("请选择已存在的本地父目录");
    auto dest=root/fs::u8path(name);
    if(!localPath(dest))throw std::runtime_error("请选择本地目录");
    checkRepositoryTarget(dest);
    auto common=fs::u8path(git_repository_commondir(repo));
    for(auto p=root;!p.empty();p=p.parent_path()) {
        if(same(p,common))throw std::runtime_error("工作树不能放在 Git 管理目录中");
        if(p==p.root_path())break;
    }
    if(!validBranchName(target) || target=="@" || target.starts_with("refs/"))
        throw std::runtime_error("请填写有效的本地分支名");
    if(source.at("branch")==target)throw std::runtime_error("此分支已在当前工作树中检出");
    checkReservations(repo,common,dest,target);
    auto mode=q.value("mode","");
    auto remoteName="origin/"+target;
    Ref local,remote;
    int rc=git_branch_lookup(local.out(),repo,target.c_str(),GIT_BRANCH_LOCAL);
    std::string tip=source.value("head","");
    bool review=mode=="pull";
    bool reuse=mode=="local" || (review && rc==0);
    if(review!=q.contains("pullBase"))throw std::runtime_error("请重新选择拉取请求");
    if(reuse) {
        check(rc,"本地分支已变化，请刷新");
        if(git_branch_is_checked_out(local)!=0)throw std::runtime_error("所选分支已在其他工作树中检出");
        auto id=git_reference_target(local);
        if(!id)throw std::runtime_error("请使用直接指向提交的本地分支");
        tip=oid(id);
    } else {
        if(rc!=GIT_ENOTFOUND)throw std::runtime_error("同名本地分支已存在或无法核对，请刷新");
        if(mode=="origin") {
            check(git_branch_lookup(remote.out(),repo,remoteName.c_str(),GIT_BRANCH_REMOTE),"未找到远程跟踪分支，请先抓取 origin");
            auto id=git_reference_target(remote);
            if(!id)throw std::runtime_error("请选择指向提交的远程跟踪分支");
            tip=oid(id);
        } else if(mode!="new" && !review)throw std::runtime_error("请选择分支来源");
    }
    // PRs are resolved by the reviewed base repository and number. A branch
    // of the same name on origin or in a fork is not a checkout source.
    Handle<git_transaction,git_transaction_free> cacheLock;
    if(review) {
        const auto& pr=q.at("pullBase");
        auto origin=pr.value("repo","");
        if(origin.empty() || originState(repo,source.value("branch",""),"").value("repo","")!=origin)
            throw std::runtime_error("origin 已改变，请重新选择拉取请求");
        auto cache=pullCacheRef(pr);
        if(q.value("confirmed",false)) {
            check(git_transaction_new(cacheLock.out(),repo));
            check(git_transaction_lock_ref(cacheLock,cache.c_str()),"PR 正在更新，请刷新后重试");
        }
        Ref cached;
        check(git_reference_lookup(cached.out(),repo,cache.c_str()),"请重新抓取拉取请求");
        auto id=git_reference_target(cached);
        if(!id || oid(id)!=pr.value("sha",""))throw std::runtime_error("PR 缓存已变化，请重新抓取");
        if(reuse && tip!=oid(id))throw std::runtime_error("同名本地分支指向其他提交，请换一个名称");
        tip=oid(id);
    }
    if(q.value("expectedTip","")!=tip)throw std::runtime_error("起点提交已变化，请刷新分支列表");
    git_oid id{};
    check(git_oid_fromstr(&id,tip.c_str()));
    Commit commit;
    check(git_commit_lookup(commit.out(),repo,&id),"无法读取所选分支的提交");
    auto admin=name;
    for(int suffix=1;fs::symlink_status(common/"worktrees"/fs::u8path(admin)).type()!=fs::file_type::not_found;++suffix) {
        if(suffix>10000)throw std::runtime_error("工作树名称已被占用");
        admin=name+"-"+std::to_string(suffix);
    }
    auto path=pathText(dest);
    Json plan={{"source",source},{"path",path},{"admin",admin},{"branch",target},{"mode",mode},{"tip",tip}};
    if(review){plan["pullBase"]=q.at("pullBase");plan["reuse"]=reuse;}
    if(!q.value("confirmed",false))return {{"plan",plan}};
    if(!q.contains("plan") || q.at("plan")!=plan)throw std::runtime_error("工作树或起点已变化，请重新预览");
    if(!reuse)
        check(git_branch_create(local.out(),repo,target.c_str(),commit,0),"无法新建本地分支，请检查名称冲突和写入权限");
    // Prevent a concurrent ref update while libgit2 materializes the files.
    // Never delete a partially created directory or a ref another tool may use.
    Handle<git_transaction,git_transaction_free> lock;
    check(git_transaction_new(lock.out(),repo));
    check(git_transaction_lock_ref(lock,git_reference_name(local)),"分支正在使用，请刷新并核对本地分支");
    git_oid locked{};
    if(git_reference_name_to_id(&locked,repo,git_reference_name(local))<0 || !git_oid_equal(&locked,&id))
        throw std::runtime_error("所选分支已变化，请刷新后重试");
    git_worktree_add_options options=GIT_WORKTREE_ADD_OPTIONS_INIT;
    options.ref=local;
    options.checkout_options.checkout_strategy=GIT_CHECKOUT_SAFE|GIT_CHECKOUT_DONT_OVERWRITE_IGNORED;
    Handle<git_worktree,git_worktree_free> tree;
    check(git_worktree_add(tree.out(),repo,admin.c_str(),path.c_str(),&options),
          "未能完成检出，请核对已保留的目录、分支和工作树记录");
    Repository linked;
    check(git_repository_open_from_worktree(linked.out(),tree),"工作树已创建，但无法重新打开，请刷新");
    auto key=identity(linked);
    if(key.at("branch")!=target || key.at("head")!=tip || !same(dest,fs::u8path(git_repository_workdir(linked))) ||
       !same(common,fs::u8path(git_repository_commondir(linked))) ||
       !same(common/"worktrees"/fs::u8path(admin),fs::u8path(git_repository_path(linked))))
        throw std::runtime_error("工作树已创建，但目录或分支已变化，请刷新后再切换");
    Json result={{"path",key.at("path")},{"identity",key}};
    if(mode=="origin" && git_branch_set_upstream(local,remoteName.c_str())<0)
        result["warning"]="已创建工作树，未能设置上游，请核对 origin";
    return result;
}
}
