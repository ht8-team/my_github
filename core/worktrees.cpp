#include "worktrees.hpp"
#include "large_files.hpp"
#include "local.hpp"
#include "git_http.hpp"
#include "new_repository.hpp"
#include <fstream>
#include <cstdio>
#include <random>
#ifdef _WIN32
#include <windows.h>
#else
#include <sys/stat.h>
#endif
#include <cwchar>
#include <algorithm>
#include <filesystem>
#include <string_view>

namespace mygh::gitdetail {
namespace {
namespace fs=std::filesystem;
using Repository=Handle<git_repository,git_repository_free>;
std::string archiveHead(const fs::path& admin);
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
static Json readWorktrees(git_repository* repo,bool checkingBranch) {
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
        if(git_worktree_lookup(tree.out(),repo,name)<0) {
            if(checkingBranch)throw std::runtime_error("无法核对工作树登记，请刷新后再试");
            continue;
        }
        auto path=fs::u8path(git_worktree_path(tree));
        if(!localPath(path) && !checkingBranch)continue;
        bool locked=git_worktree_is_locked(nullptr,tree)>0;
        Repository linked;
        // A moved checkout can leave an unrelated repository at the old
        // path. Verify both links before showing it as a switch destination.
        if(localPath(path) && !git_worktree_validate(tree) && !git_repository_open_from_worktree(linked.out(),tree) &&
           git_repository_is_worktree(linked) && git_repository_workdir(linked) &&
           same(path,fs::u8path(git_repository_workdir(linked))) &&
           same(common,fs::u8path(git_repository_commondir(linked))) &&
           same(common/"worktrees"/fs::u8path(name),fs::u8path(git_repository_path(linked)))) {
            try {add(linked,locked);continue;} catch(const std::runtime_error&) {}
        }
        path=fs::u8path(pathText(path));
        Json unavailable={{"path",pathText(path)},{"current",false},{"main",false},{"locked",locked},{"unavailable",true}};
        // An offline checkout still reserves its symbolic HEAD. Never read
        // the replacement directory's HEAD to infer the original branch.
        try {
            auto ref=archiveHead(common/"worktrees"/fs::u8path(name));
            if(ref.starts_with("ref: "))unavailable["reservedBranch"]=ref.substr(16);
        } catch(const std::exception&) {
            if(checkingBranch)throw std::runtime_error("无法核对工作树分支，请先检查 Git 工作树记录");
        }
        // Only a known missing leaf on an accessible volume may be unregistered.
        // A broken link or an unrelated replacement directory must stay untouched.
        std::error_code ec;
        if(localPath(path) && fs::symlink_status(path,ec).type()==fs::file_type::not_found &&
           fs::is_directory(path.parent_path(),ec) && !ec)
            unavailable["missingTree"]={{"path",pathText(path)},{"common",pathText(common)},
                {"gitDir",pathText(common/"worktrees"/fs::u8path(name))},{"missingOnly",true}};
        rows.push_back(std::move(unavailable));
    }
    std::sort(rows.begin(),rows.end(),[](const Json& a,const Json& b) {
        if(a.at("main")!=b.at("main"))return a.at("main").get<bool>();
        return a.at("path")<b.at("path");
    });
    return rows;
}
Json worktreeList(git_repository* repo) {return readWorktrees(repo,false);}
void checkBranchEdit(git_repository* repo,const std::string& source,const std::string& destination) {
    // A missing worktree can reserve an existing or unborn local branch.
    // libgit2's checked-out predicate alone does not cover those registrations.
    for(const auto& row:readWorktrees(repo,true)) {
        auto name=row.contains("identity")?row.at("identity").value("branch",""):row.value("reservedBranch","");
        if(name.empty())continue;
        auto matches=[&](const std::string& branch) {
#ifdef _WIN32
            return CompareStringOrdinal(fs::u8path(name).c_str(),-1,fs::u8path(branch).c_str(),-1,TRUE)==CSTR_EQUAL;
#else
            return branch==name;
#endif
        };
        if((!row.value("current",false) && matches(source)) || (!destination.empty() && matches(destination)))
            throw std::runtime_error("分支名已由其他工作树使用，请先核对工作树列表");
    }
}
Json branchWorktree(git_repository* repo,const std::string& name,const std::string& expectedTip) {
    if(!validBranchName(name))throw std::runtime_error("请选择有效的本地分支");
    Json selected=nullptr;
    for(const auto& row:readWorktrees(repo,true)) {
        auto branch=row.contains("identity")?row.at("identity").value("branch",""):row.value("reservedBranch","");
        if(branch!=name)continue;
        if(row.value("current",false) || !selected.is_null())
            throw std::runtime_error("分支已在当前或多个工作树中打开，请核对工作树列表");
        if(row.contains("identity")) {
            if(row.at("identity").value("head","")!=expectedTip)
                throw std::runtime_error("工作树分支已更新，请刷新后再试");
        } else if(!row.contains("missingTree") || row.value("locked",true))
            throw std::runtime_error("分支所在的工作树不可用或已锁定，请先检查目录与登记记录");
        selected=row;
    }
    Ref target;
    check(git_branch_lookup(target.out(),repo,name.c_str(),GIT_BRANCH_LOCAL),"本地分支不存在");
    auto tip=git_reference_target(target);
    if(!tip || oid(tip)!=expectedTip)throw std::runtime_error("目标分支已更新，请刷新后再试");
    if(selected.is_null() && git_branch_is_checked_out(target)!=0)
        throw std::runtime_error("无法确定分支所在的工作树，请核对工作树列表");
    return selected;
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
        if(branch.empty())continue;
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
// Only move the registered directory itself, never a junction or a symlink.
// Capture its filesystem identity as well as the branch and Git links.
Json directoryId(const fs::path& dir) {
#ifdef _WIN32
    auto handle=CreateFileW(dir.c_str(),FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
        nullptr,OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    if(handle!=INVALID_HANDLE_VALUE) {
        BY_HANDLE_FILE_INFORMATION info{};
        auto ok=GetFileInformationByHandle(handle,&info);
        CloseHandle(handle);
        if(ok && (info.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY) && !(info.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT))
            return Json::array({info.dwVolumeSerialNumber,info.nFileIndexHigh,info.nFileIndexLow});
    }
#else
    struct stat info{};
    if(!lstat(dir.c_str(),&info) && S_ISDIR(info.st_mode))return Json::array({info.st_dev,info.st_ino});
#endif
    throw std::runtime_error("工作树或管理目录不可用，不能操作链接目录");
}
std::string readTreeLink(const fs::path& file,const std::string& prefix) {
    if(!fs::is_regular_file(fs::symlink_status(file)) || fs::hard_link_count(file)!=1 || fs::file_size(file)>32768)
        throw std::runtime_error("无法核对工作树的 Git 路径记录");
    std::ifstream stream(file,std::ios::binary);
    std::string line;
    if(!std::getline(stream,line) || stream.peek()!=EOF || !line.starts_with(prefix))
        throw std::runtime_error("工作树的 Git 路径记录无效");
    if(line.ends_with('\r'))line.pop_back();
    line.erase(0,prefix.size());
    if(line.find_first_of("\r\n\0",0,3)!=line.npos || !localPath(fs::u8path(line)))
        throw std::runtime_error("仅支持使用本地绝对路径的工作树记录");
    return line;
}
bool inside(fs::path path,const fs::path& root) {
    for(;!path.empty();path=path.parent_path()) {
        if(same(path,root))return true;
        if(path==path.root_path())break;
    }
    return false;
}
struct TreeLock {
    fs::path file;
    explicit TreeLock(const fs::path& name,const std::string& data={}):file(name) {
        bool ok=false;
#ifdef _WIN32
        auto h=CreateFileW(file.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(h==INVALID_HANDLE_VALUE)throw std::runtime_error("工作树正在使用或不可写，请稍后重试");
        DWORD n=0;
        ok=data.empty() || (WriteFile(h,data.data(),DWORD(data.size()),&n,nullptr) && n==data.size() && FlushFileBuffers(h));
        CloseHandle(h);
#else
        auto f=std::fopen(file.c_str(),"wbx");
        if(!f)throw std::runtime_error("工作树正在使用或不可写，请稍后重试");
        ok=std::fwrite(data.data(),1,data.size(),f)==data.size();
        if(std::fclose(f))ok=false;
#endif
        if(!ok){clear();throw std::runtime_error("无法准备工作树的路径记录");}
    }
    TreeLock(const TreeLock&)=delete;
    void clear() {
        if(!file.empty()){std::error_code ec;fs::remove(file,ec);file.clear();}
    }
    ~TreeLock(){clear();}
};
}
#ifdef _WIN32
// A restart may cross commits or branch changes. Bind it to the checkout
// and Git directories, never to a branch name or a path alone.
Json checkoutReference(const std::string& folder) {
    try {
        auto fixed=[](const fs::path& path) {
            if(!localPath(path) || path.native().find(L':',2)!=std::wstring::npos ||
               path.native().find(L'\0')!=std::wstring::npos || GetDriveTypeW(path.root_path().c_str())!=DRIVE_FIXED)return false;
            auto current=path.root_path();
            for(const auto& part:path.relative_path()) {
                if(part==L"." || part==L"..")return false;
                current/=part;
                auto flags=GetFileAttributesW(current.c_str());
                if(flags==INVALID_FILE_ATTRIBUTES || (flags&FILE_ATTRIBUTE_REPARSE_POINT))return false;
            }
            return true;
        };
        auto root=fs::u8path(folder),admin=root/".git";
        if(!fixed(admin))return nullptr;
        Json result={{"path",folder},{"directory",directoryId(root)}};
        if(!fs::is_directory(admin)) {
            admin=fs::u8path(readTreeLink(admin,"gitdir: "));
            if(!fixed(admin) || admin.parent_path().filename()!=L"worktrees")return nullptr;
            auto common=admin.parent_path().parent_path();
            if(!fixed(admin/"commondir") || !fixed(admin/"gitdir") ||
               pathText(fs::u8path(readTreeLink(admin/"gitdir","")))!=pathText(root/".git"))return nullptr;
            std::ifstream input(admin/"commondir",std::ios::binary);
            std::string value;
            if(fs::file_size(admin/"commondir")>16 || !std::getline(input,value) || input.peek()!=EOF)return nullptr;
            if(value.ends_with('\r'))value.pop_back();
            if(value!="../.." && value!="..\\..")return nullptr;
            result["common"]=directoryId(common);
        } else if(fs::symlink_status(admin/"commondir").type()!=fs::file_type::not_found)return nullptr;
        result["admin"]=directoryId(admin);
        return result;
    } catch(const std::exception&) {return nullptr;}
}
#endif
Json renameWorktree(git_repository* repo,const Json& q) {
    const auto& key=q.at("tree");
    auto name=q.value("name","");
    if(name.empty() || name.find_first_of("/\\:\0",0,4)!=name.npos)
        throw std::runtime_error("请输入单个文件夹名");
    auto rows=worktreeList(repo);
    auto found=std::find_if(rows.begin(),rows.end(),[&](const Json& row){
        return row.contains("identity") && row.at("identity")==key;
    });
    if(found==rows.end() || found->at("main")==true || found->at("locked")==true)
        throw std::runtime_error("工作树已变化、已锁定或为主工作树，请刷新列表");
    auto path=fs::u8path(key.value("path","")),admin=fs::u8path(key.value("gitDir",""));
    auto common=fs::u8path(git_repository_commondir(repo)),dest=path.parent_path()/fs::u8path(name);
    checkRepositoryTarget(dest);
    if(!localPath(path) || !same(admin.parent_path(),common/"worktrees") ||
       inside(common,path) || inside(path,common) || pathText(dest).find_first_of("\r\n")!=std::string::npos)
        throw std::runtime_error("工作树位置不支持重命名");
    for(const auto& other:rows) {
        if(other==*found)continue;
        auto dir=fs::u8path(other.value("path",""));
        if(inside(dir,path))throw std::runtime_error("此目录中还有其他工作树，请先移出");
    }
    checkReservations(repo,common,dest,"");
    auto gitdir=admin/"gitdir";
    auto inspect=[&] {
        auto marker=readTreeLink(path/".git","gitdir: ");
        auto backlink=readTreeLink(gitdir,"");
        if(!same(fs::u8path(marker),admin) || !same(fs::u8path(backlink),path/".git") ||
           fs::symlink_status(admin/"locked").type()!=fs::file_type::not_found)
            throw std::runtime_error("工作树已锁定或路径记录不匹配");
        Repository candidate;
        check(git_repository_open_ext(candidate.out(),pathText(path).c_str(),GIT_REPOSITORY_OPEN_NO_SEARCH,nullptr));
        checkWorktree(candidate,key);
        Handle<git_index,git_index_free> index;
        check(git_repository_index(index.out(),candidate));
        if(git_index_has_conflicts(index) || git_repository_state(candidate)!=GIT_REPOSITORY_STATE_NONE)
            throw std::runtime_error("请先完成此工作树中的 Git 操作");
        if(fs::exists(admin/"modules"))throw std::runtime_error("包含子模块的工作树暂不支持改名");
        for(size_t i=0;i<git_index_entrycount(index);++i)
            if(git_index_get_byindex(index,i)->mode==GIT_FILEMODE_COMMIT)
                throw std::runtime_error("包含子模块的工作树暂不支持改名");
        return Json{{"tree",key},{"path",pathText(dest)},{"source",identity(repo)},{"directory",directoryId(path)},
                    {"admin",directoryId(admin)},{"marker",marker},{"backlink",backlink},{"index",oid(git_index_checksum(index))}};
    };
    auto plan=inspect();
    if(!q.value("confirmed",false))return {{"plan",plan}};
    if(!q.contains("plan") || q.at("plan")!=plan)throw std::runtime_error("工作树或目标已变化，请重新预览");
    // Preserve the original .git file and the administrative directory name.
    // Publish only the reverse link after the exclusive directory move.
    auto next=(dest/".git").generic_u8string();
    TreeLock lock(admin/"index.lock");
    TreeLock update(admin/"gitdir.lock",std::string(next.begin(),next.end())+"\n");
    if(inspect()!=plan)throw std::runtime_error("工作树在确认后已变化，请重新预览");
    if(!moveDirectoryExclusive(path,dest))throw std::runtime_error("目录被占用或目标已存在，请关闭占用目录的程序后重试");
    std::error_code ec;
    fs::rename(update.file,gitdir,ec);
    if(ec) {
        if(!moveDirectoryExclusive(dest,path))
            throw std::runtime_error("目录已移动，路径记录更新和回退失败，请保留两个目录并用 git worktree repair 修复");
        throw std::runtime_error("无法更新路径记录，已恢复原目录");
    }
    update.file.clear();
    auto renamed=key;renamed["path"]=pathText(dest);
    return {{"identity",renamed},{"path",pathText(dest)}};
}
#include "worktree_archive.inc"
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
    // A nested checkout would appear as untracked content in another
    // profile's working directory. Recheck the canonical parent on confirm.
    if(q.value("separate",false)) {
        auto workspace=q.value("protectWorkspace","");
        if(!workspace.empty()) {
            auto active=fs::canonical(fs::u8path(workspace),ec);
            if(ec || inside(root,active))throw std::runtime_error("请选择当前工作区之外的目录");
        }
        for(const auto& row:readWorktrees(repo,true))
            if(inside(root,fs::u8path(row.value("path",""))))
                throw std::runtime_error("请把新目录放在现有工作树之外，例如与原目录同级");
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
    if(q.value("separate",false))plan["separate"]=true;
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
#ifdef _WIN32
    LfsSwitch lfs(q);
    lfs.target=id;
    lfs.complete(linked,result,true);
#endif
    if(mode=="origin" && git_branch_set_upstream(local,remoteName.c_str())<0)
        result["warning"]="已创建工作树，未能设置上游，请核对 origin";
    return result;
}
}

namespace mygh::gitdetail {
namespace {
// A module name is not necessarily the checkout path. Validate both before
// following a gitfile into the superproject's administrative directory.
fs::path moduleDirectory(fs::path root,const std::string& path) {
    if(!localPath(root) || path.empty() || path.find_first_of("\\:")!=path.npos ||
       fs::u8path(path).has_root_path())throw std::runtime_error("子模块路径无效");
    for(auto& part:fs::u8path(path)) {
        auto name=pathText(part);
        if(name.empty() || name.ends_with('.') || name.ends_with(' ') ||
           (name.size()==4 && name[0]=='.' && (name[1]=='g'||name[1]=='G') &&
            (name[2]=='i'||name[2]=='I') && (name[3]=='t'||name[3]=='T')))
            throw std::runtime_error("子模块目录不可用");
        root/=part;
        directoryId(root);
    }
    return root;
}
using Submodule=Handle<git_submodule,git_submodule_free>;
bool configuredModule(Submodule& result,git_repository* repo,const std::string& path) {
    auto matches=[&](git_submodule* item) {
        unsigned where=0;
        return git_submodule_path(item) && path==git_submodule_path(item) && git_submodule_name(item) &&
            !git_submodule_location(&where,item) && (where&GIT_SUBMODULE_STATUS_IN_CONFIG);
    };
    Submodule direct;
    if(!git_submodule_lookup(direct.out(),repo,path.c_str()) && matches(direct)) {
        std::swap(result.ptr,direct.ptr);
        return true;
    }
    // A path lookup can return a gitlink from HEAD without its differently
    // named .gitmodules entry. Resolve that registration by exact path.
    struct Search {const std::string& path;Submodule& result;} search{path,result};
    auto find=[](git_submodule* sm,const char*,void* opaque) {
        auto& query=*static_cast<Search*>(opaque);
        if(query.result.ptr || !git_submodule_path(sm) || query.path!=git_submodule_path(sm))return 0;
        return git_submodule_dup(query.result.out(),sm);
    };
    return !git_submodule_foreach(repo,find,&search) && result.ptr && matches(result);
}
bool moduleIdentity(git_repository* parent,git_submodule* sm,Json& out) {
    auto root=moduleDirectory(fs::u8path(git_repository_workdir(parent)),git_submodule_path(sm));
    auto admin=root/".git";
    if(fs::is_regular_file(fs::symlink_status(admin))) {
        if(fs::file_size(admin)>32768)return false;
        std::ifstream stream(admin,std::ios::binary);
        std::string line;
        if(!std::getline(stream,line) || stream.peek()!=EOF || !line.starts_with("gitdir: "))return false;
        if(line.ends_with('\r'))line.pop_back();
        if(line.find_first_of("\r\n\0",0,3)!=line.npos)return false;
        auto expected=moduleDirectory(fs::u8path(git_repository_commondir(parent)),
                                      "modules/"+std::string(git_submodule_name(sm)));
        auto actual=(root/fs::u8path(line.substr(8))).lexically_normal();
        if(!localPath(actual) || !same(actual,expected))return false;
        admin=expected;
    } else directoryId(admin);
    Repository child;
    if(git_repository_open_ext(child.out(),pathText(root).c_str(),GIT_REPOSITORY_OPEN_NO_SEARCH,nullptr)<0 ||
       !git_repository_workdir(child) || !same(root,fs::u8path(git_repository_workdir(child))) ||
       !same(admin,fs::u8path(git_repository_path(child))) ||
       !same(admin,fs::u8path(git_repository_commondir(child))))return false;
    auto key=identity(child);
    if(key.at("head")=="")return false;
    out["target"]={{"path",key.at("path")},{"identity",key}};
    return true;
}
}
Json moduleDiff(git_repository* repo,const git_diff_delta* d,bool working) {
    auto sha=[](const git_diff_file& side) {
        return side.mode==GIT_FILEMODE_COMMIT && !git_oid_is_zero(&side.id)?oid(&side.id):std::string();
    };
    std::string path=d->new_file.path;
    bool removed=d->status==GIT_DELTA_DELETED || d->new_file.mode!=GIT_FILEMODE_COMMIT;
    Json data={{"path",path},{"before",sha(d->old_file)},{"after",removed?"":sha(d->new_file)},
               {"working",working},{"removed",removed},{"modified",false},{"untracked",false}};
    if(removed || !git_repository_workdir(repo))return data;
    // Historical and staged SHAs always come from the two trees/index.
    // Only a live working-copy comparison may substitute the checkout HEAD.
    if(working)data["after"]="";
    try {
        Submodule sm;
        if(!configuredModule(sm,repo,path))return data;
        if(auto url=git_submodule_url(sm);url && std::string_view(url).starts_with("https://github.com/")) {
            try {data["repo"]=githubRepository(url);}catch(const std::runtime_error&) {}
        }
        if(!moduleIdentity(repo,sm,data) || !working)return data;
        data["after"]=data.at("target").at("identity").at("head");
        unsigned flags=0;
        if(!git_submodule_status(&flags,repo,git_submodule_name(sm),GIT_SUBMODULE_IGNORE_NONE)) {
            data["modified"]=bool(flags&(GIT_SUBMODULE_STATUS_WD_INDEX_MODIFIED|GIT_SUBMODULE_STATUS_WD_WD_MODIFIED));
            data["untracked"]=bool(flags&GIT_SUBMODULE_STATUS_WD_UNTRACKED);
        } else data["unknown"]=true;
    } catch(const std::runtime_error&) {
        // A missing/uninitialized checkout must not hide historical pointers.
    }
    return data;
}
std::string moduleText(const Json& m) {
    auto from=m.value("before",""),to=m.value("after","");
    auto text="子模块  "+m.value("path","")+"\n原提交  "+(from.empty()?"无":from)+
        "\n新提交  "+(m.value("removed",false)?"已移除":to.empty()?"无法读取":to);
    if(m.value("modified",false))text+="\n子仓库内有未提交的修改";
    if(m.value("untracked",false))text+="\n子仓库内有未跟踪的文件";
    return text;
}
void stageModule(git_repository* repo,git_index* index,const git_diff_delta* d,const Json& selection) {
    auto m=moduleDiff(repo,d,true);
    auto head=m.value("after","");
    if(selection.contains("moduleHead") && selection.value("moduleHead","")!=head)
        throw std::runtime_error("子模块提交已变化，请刷新并核对提交号");
    if(head.empty() || head==m.value("before",""))
        throw std::runtime_error("子模块没有可暂存的新提交，请先在子仓库内提交更改");
    git_index_entry entry{};
    entry.mode=GIT_FILEMODE_COMMIT;
    entry.path=d->new_file.path;
    check(git_oid_fromstr(&entry.id,head.c_str()));
    check(git_index_add(index,&entry),"无法暂存子模块提交");
}
}
