#include "merge.hpp"
#include "large_files.hpp"
#include "history.hpp"
#include "git_http.hpp"
#include "git_handles.hpp"
#include "local.hpp"
#include "fork.hpp"
#include "stash.hpp"
#include "worktrees.hpp"
#include <git2/sys/mempack.h>
#include <git2/sys/odb_backend.h>
#include <openssl/rand.h>
#include <openssl/sha.h>

#include <string_view>
#include <unordered_set>

namespace mygh::gitdetail {
namespace {
using Index=Handle<git_index,git_index_free>;
struct Conflict {
    const git_index_entry *base,*ours,*theirs;
    std::string path;
    bool editable(git_repository* repo,size_t& budget) const {
        size_t size=0;
        for(auto entry:{base,ours,theirs}) {
            if(!entry)continue;
            if(entry->mode!=GIT_FILEMODE_BLOB && entry->mode!=GIT_FILEMODE_BLOB_EXECUTABLE)return false;
            Handle<git_blob,git_blob_free> blob;
            check(git_blob_lookup(blob.out(),repo,&entry->id));
            if(git_blob_rawsize(blob)>256*1024 || git_blob_is_binary(blob))return false;
            size+=size_t(git_blob_rawsize(blob));
        }
        if(size>budget)return false;
        budget-=size;
        return true;
    }
    Json describe(git_repository* repo,size_t& budget) const {
        Json info={{"path",path},{"ours",ours!=nullptr},{"theirs",theirs!=nullptr}};
        if(!ours || !theirs || !editable(repo,budget))return info;
        git_merge_file_options opts=GIT_MERGE_FILE_OPTIONS_INIT;
        opts.ancestor_label="BASE";opts.our_label="CURRENT";opts.their_label="INCOMING";
        opts.flags=GIT_MERGE_FILE_STYLE_DIFF3;
        git_merge_file_result merged{};
        if(git_merge_file_from_index(&merged,repo,base,ours,theirs,&opts)<0)return info;
        std::string content=merged.ptr?std::string(merged.ptr,merged.len):"";
        git_merge_file_result_free(&merged);
        if(content.size()>512*1024 || content.find('\0')!=std::string::npos)return info;
        try {
            auto valid=Json(content).dump();
            info["content"]=std::move(content);
        } catch(const Json::exception&) {} // Keep byte-exact side selection for non-UTF-8 files.
        return info;
    }
    void resolve(git_repository* repo,git_index* index,const Json& answer,size_t& budget) const {
        auto choice=answer.value("choice","");
        if(choice!="ours" && choice!="theirs" && choice!="edit")throw std::runtime_error("请逐项解决所有冲突");
        auto source=choice=="theirs"?theirs:ours;
        git_index_entry entry{};
        if(source) {
            entry.mode=source->mode;entry.id=source->id;entry.path=path.c_str();
        }
        if(choice=="edit") {
            auto text=answer.at("content").get<std::string>();
            if(!ours || !theirs || !editable(repo,budget) || text.size()>1024*1024 || text.find('\0')!=std::string::npos)
                throw std::runtime_error("此文件不支持文本编辑，请选择一个完整版本");
            for(auto marker:{"<<<<<<<","|||||||","=======",">>>>>>>"})
                if(text.starts_with(marker) || text.find(std::string("\n")+marker)!=std::string::npos)
                    throw std::runtime_error("合并结果仍包含冲突标记，请处理后再试");
            check(git_blob_create_from_buffer(&entry.id,repo,text.data(),text.size()),"无法保存合并后的文本");
        }
        bool keep=source!=nullptr;
        check(git_index_conflict_remove(index,path.c_str()));
        if(keep)check(git_index_add(index,&entry),"无法更新临时合并索引");
    }
};
} // namespace
Json handleConflicts(git_repository* repo,git_index* index,const Json& q,bool apply) {
    Json files=Json::array();
    std::vector<std::string> paths;
    {
        Handle<git_index_conflict_iterator,git_index_conflict_iterator_free> iter;
        check(git_index_conflict_iterator_new(iter.out(),index));
        while(true) {
            const git_index_entry *a=nullptr,*b=nullptr,*c=nullptr;
            int rc=git_index_conflict_next(&a,&b,&c,iter);
            if(rc==GIT_ITEROVER)break;
            check(rc);
            std::string path=(b?b:c?c:a)->path;
            for(auto f:{a,b,c})if(f && (path!=f->path || f->mode==GIT_FILEMODE_COMMIT))
                throw std::runtime_error("请使用其他 Git 工具处理跨路径重命名或子模块冲突");
            paths.push_back(path);
        }
    }
    size_t budget=4*1024*1024;
    for(auto& path:paths) {
        Conflict item{nullptr,nullptr,nullptr,path};
        check(git_index_conflict_get(&item.base,&item.ours,&item.theirs,index,path.c_str()));
        if(!apply)files.push_back(item.describe(repo,budget));
        else {
            if(!q.contains("answers") || !q.at("answers").contains(path))throw std::runtime_error("请逐项解决所有冲突");
            item.resolve(repo,index,q.at("answers").at(path),budget);
        }
    }
    return files;
}
void validateCommit(Handle<git_signature,git_signature_free>& signature,git_repository* repo,const Json& q,
                    bool preserveMessages) {
    Handle<git_config,git_config_free> config;
    check(git_repository_config_snapshot(config.out(),repo));
    int signing=0;
    if(!git_config_get_bool(&signing,config,"commit.gpgsign") && signing)
        throw std::runtime_error("仓库要求签名，请使用支持签名的工具提交");
    auto author=q.value("author",""),email=q.value("email",""),message=q.value("message","");
    if(message.find('\0')!=std::string::npos || author.find('\0')!=std::string::npos || email.find('\0')!=std::string::npos ||
       author.find_first_not_of(" \t")==std::string::npos || email.find('@')==std::string::npos ||
       author.find_first_of("\r\n<>")!=std::string::npos || email.find_first_of(" \t\r\n<>")!=std::string::npos ||
       (!preserveMessages && message.find_first_not_of(" \r\n\t")==std::string::npos))throw std::runtime_error("请填写提交说明、姓名和邮箱");
    check(git_signature_now(signature.out(),author.c_str(),email.c_str()),"提交身份无效");
}
// Keep a comparison source fixed until its changes have been installed. The
// reference itself is never updated, even when it is an origin tracking ref.
namespace {
void lockSource(git_repository* repo,git_transaction* tx,git_reference* source) {
    if(!source)return;
    auto name=git_reference_name(source);
    check(git_transaction_lock_ref(tx,name),"来源分支正在被其他程序使用");
    Ref latest;
    if(git_reference_lookup(latest.out(),repo,name)<0 || !git_reference_target(latest) ||
       !git_oid_equal(git_reference_target(latest),git_reference_target(source)))
        throw std::runtime_error("来源分支已变化，请重新比较");
}
// Re-evaluate the default at preview, apply, and under the source lock.
void checkDefaultUpdate(const Json& state,const Json& q) {
    const auto& source=q.at("defaultUpdate");
    auto kind=source.value("kind","");
    if(q.contains("originBranch") || q.value("squash",false) || state.at("version")!=q.at("version") ||
       q.at("target")!=source.at("target") || q.at("targetHead")!=source.at("tip") ||
       (kind=="origin")!=q.value("remote",false) || state.at("origin").value("repo","")!=source.at("repo").get_ref<const std::string&>())
        throw std::runtime_error("默认分支更新信息已变化，请刷新后重试");
    if(kind=="parent") {
        const auto& parent=source.at("parent");
        checkParent(source.value("repo",""),parent);
        if(source.at("target")!=parent.value("repo","")+":"+parent.value("branch",""))
            throw std::runtime_error("请重新核对上游默认分支");
    } else if(state.at("updateSource")!=source ||
              (kind=="local" && source.at("target")==state.at("version").at("branch")))
        throw std::runtime_error("默认分支或跟踪关系已变化，请刷新后重新预览");
}
void checkMergeOrigin(const Json& origin,const Json& request) {
    if(!request.contains("originBranch"))return;
    auto branch=origin.value("branch",request.at("version").value("branch",""));
    if(!request.value("remote",false) || origin.value("syncBlocked",false) ||
       !origin.contains("repo") || origin.at("repo")!=request.at("repo") ||
       request.at("originBranch")!=branch || request.at("target")!="origin/"+branch)
        throw std::runtime_error("跟踪分支已变化，请刷新后重新预览合并");
}
}
void installWorktree(Json& result,git_repository* repo,const Json& request,const std::string& ref,const git_oid* updated,
             const char* log,git_reference* source,const std::function<void(git_transaction*)>& prepare) {
    const auto& version=request.at("version");
    Handle<git_transaction,git_transaction_free> tx;
    check(git_transaction_new(tx.out(),repo));
    check(git_transaction_lock_ref(tx,"HEAD"),"无法锁定 HEAD，请稍后重试");
    check(git_transaction_lock_ref(tx,ref.c_str()),"当前分支正在被其他程序使用");
    lockSource(repo,tx,source);
    auto now=local(git_repository_workdir(repo),{{"op","changes"},{"branchActivity",request.contains("defaultUpdate")}});
    if(!now.value("ok",false) || now.at("version")!=version || !now.at("rows").empty() ||
       git_repository_state(repo)!=GIT_REPOSITORY_STATE_NONE || git_repository_head_detached(repo)!=0)
        throw std::runtime_error("工作区已变化，已停止写入");
    if(request.contains("defaultUpdate"))checkDefaultUpdate(now,request);
    if(request.contains("originBranch"))checkMergeOrigin(now.at("origin"),request);
    if(prepare)prepare(tx);
    Commit dest;
    check(git_commit_lookup(dest.out(),repo,updated));
    check(git_transaction_set_target(tx,ref.c_str(),updated,nullptr,log));
    git_checkout_options options=GIT_CHECKOUT_OPTIONS_INIT;
    options.checkout_strategy=GIT_CHECKOUT_SAFE|GIT_CHECKOUT_DONT_OVERWRITE_IGNORED;
    LfsSwitch lfs(request);
    check(lfs.checkout(repo,dest,options),"本地文件阻止检出，请检查工作区");
    check(git_transaction_commit(tx),"文件已经检出，但分支更新失败，请检查工作区和磁盘");
    lfs.complete(repo,result);
}
bool isolateMergeWrites(git_repository* repo) {
    // Even a dry-run merge can synthesize blobs. Only this request owns the
    // repository handle. Discard all temporary objects with its memory backend.
    Handle<git_odb,git_odb_free> odb;
    git_odb_backend* memory=nullptr;
    if(git_repository_odb(odb.out(),repo)<0 || git_mempack_new(&memory)<0)return false;
    if(git_odb_add_backend(odb,memory,999)<0){memory->free(memory);return false;}
    return true;
}
std::string mergeability(git_repository* repo,git_commit* base,git_commit* head) {
    if(!isolateMergeWrites(repo))return "unknown";
    Handle<git_index,git_index_free> result;
    git_merge_options options=GIT_MERGE_OPTIONS_INIT;
    options.flags|=GIT_MERGE_FAIL_ON_CONFLICT;
    int rc=git_merge_commits(result.out(),repo,base,head,&options);
    if(rc==GIT_EMERGECONFLICT)return "conflict";
    if(rc<0)return "unknown";
    return git_index_has_conflicts(result)?"conflict":"clean";
}
Json branchMerge(git_repository* repo,git_commit* tip,const Json& version,const Json& q) {
    bool apply=q.at("op")=="merge",squash=q.value("squash",false),remote=q.value("remote",false);
    auto name=q.at("target").get<std::string>();
    if(name.empty() || name.find('\0')!=std::string::npos || (remote && !name.starts_with("origin/")))
        throw std::runtime_error("请选择有效的合并来源");
    if(q.contains("originBranch"))checkMergeOrigin(originState(repo,version.value("branch",""),version.value("head","")),q);
    Ref target;
    if(q.contains("defaultUpdate")) {
        auto state=local(git_repository_workdir(repo),{{"op","syncStatus"}});
        if(!state.value("ok",false))throw std::runtime_error("无法核对默认分支，请刷新仓库");
        checkDefaultUpdate(state,q);
        const auto& source=q.at("defaultUpdate");
        auto ref=source.at("kind")=="parent"?parentBaseRef(source.value("repo",""),source.at("parent")):
            (remote?"refs/remotes/":"refs/heads/")+name;
        check(git_reference_lookup(target.out(),repo,ref.c_str()),"默认分支来源已移除，请刷新仓库");
    } else check(git_branch_lookup(target.out(),repo,name.c_str(),remote?GIT_BRANCH_REMOTE:GIT_BRANCH_LOCAL),"合并来源不存在");
    auto src=git_reference_target(target);
    if(!src)throw std::runtime_error("无法读取合并来源");
    auto dst=git_commit_id(tip);
    if((apply || q.contains("targetHead")) && q.value("targetHead","")!=oid(src))throw std::runtime_error("来源分支已更新，请重新预览");
    if(apply && !q.value("confirmed",false))throw std::runtime_error("请确认合并目标");
    size_t ahead=0,behind=0;
    check(git_graph_ahead_behind(&ahead,&behind,repo,dst,src));
    if(!behind)return {{"mode","current"},{"source",name},{"head",oid(dst)},{"branch",version.at("branch")}};
    git_oid base{};
    check(git_merge_base(&base,repo,dst,src),"两个分支没有共同历史，无法合并");
    bool ff=!ahead && !squash;
    Json result={{"mode",ff?"fastForward":squash?"squash":"merge"},{"targetHead",oid(src)},{"commits",behind},
        {"conflicts",Json::array()}};
    Commit incoming;
    check(git_commit_lookup(incoming.out(),repo,src));
    Index combined;
    if(!ff) {
        if(!apply && !isolateMergeWrites(repo))throw std::runtime_error("无法在内存中预览合并");
        git_merge_options options=GIT_MERGE_OPTIONS_INIT;
        check(git_merge_commits(combined.out(),repo,tip,incoming,&options),"无法计算合并结果");
        result["conflicts"]=handleConflicts(repo,combined,q,apply);
    }
    if(!apply)return result;
    git_oid id=*src;
    if(!ff) {
        Handle<git_signature,git_signature_free> signature;
        validateCommit(signature,repo,q);
        auto message=q.at("message").get<std::string>();
        git_oid treeId{};
        check(git_index_write_tree_to(&treeId,combined,repo),"还有未解决的冲突");
        if(squash && git_oid_equal(&treeId,git_commit_tree_id(tip)))throw std::runtime_error("压缩合并没有产生文件变化");
        Tree tree;
        check(git_tree_lookup(tree.out(),repo,&treeId));
        const git_commit* parents[]={tip,incoming};
        check(git_commit_create(&id,repo,nullptr,signature,signature,nullptr,message.c_str(),tree,squash?1:2,parents),
            "无法创建合并提交");
    }
    installWorktree(result,repo,q,"refs/heads/"+version.value("branch",""),&id,"MyGitHub: merge branch",target);
    result["commit"]=oid(&id);
    result["source"]=name;
    if(q.contains("defaultUpdate"))result["updatedFrom"]=name;
    return result;
}
namespace {
Json replaySingle(git_repository* repo,const Json& q,git_commit* source,const git_oid* before,
                  unsigned mainline,git_oid& created) {
    const bool apply=q.at("op")=="replay",pick=q.at("action")=="pick";
    auto sha=q.value("sha",""),name=pick?q.value("target",""):q.at("version").value("branch","");
    Commit destination;
    check(git_commit_lookup(destination.out(),repo,before));
    Index combined;
    git_merge_options options=GIT_MERGE_OPTIONS_INIT;
    if(pick)check(git_cherrypick_commit(combined.out(),repo,source,destination,mainline,&options),"无法计算重放结果");
    else check(git_revert_commit(combined.out(),repo,source,destination,mainline,&options),"无法计算还原结果");
    auto conflicts=handleConflicts(repo,combined,q,apply);
    auto original=git_commit_message(source);
    auto title=git_commit_summary(source);
    auto originalAuthor=git_commit_author(source);
    if(!apply) {
        if(!git_index_has_conflicts(combined)) {
            Tree base;
            check(git_commit_tree(base.out(),destination));
            Handle<git_diff,git_diff_free> diff;
            check(git_diff_tree_to_index(diff.out(),repo,base,combined,nullptr));
            if(!git_diff_num_deltas(diff))throw std::runtime_error("操作不会产生文件变化，已跳过空提交");
        }
        std::string message=pick?(original?original:""):std::string("Revert \"")+(title?title:"")+"\"\n\nThis reverts commit "+sha+".";
        return {{"target",name},{"targetHead",oid(before)},{"conflicts",std::move(conflicts)},{"message",message},
            {"originalAuthor",originalAuthor->name},{"originalEmail",originalAuthor->email}};
    }
    Handle<git_signature,git_signature_free> signature;
    validateCommit(signature,repo,q);
    git_oid treeId{};
    check(git_index_write_tree_to(&treeId,combined,repo),"请先解决全部冲突");
    if(git_oid_equal(&treeId,git_commit_tree_id(destination)))throw std::runtime_error("操作未产生变化，已跳过空提交");
    Tree tree;
    check(git_tree_lookup(tree.out(),repo,&treeId));
    const git_commit* parent=destination;
    const git_signature* author=pick?originalAuthor:signature.ptr;
    auto message=q.at("message").get<std::string>();
    check(git_commit_create(&created,repo,nullptr,author,signature,nullptr,message.c_str(),tree,1,&parent),"无法创建提交");
    return nullptr;
}

// Match a subsequence of History in a single walk. Holes in a Ctrl selection
// must not pull intervening commits into the operation.
void verifyPicks(git_repository* repo,git_commit* tip,git_reference* comparison,const Json& q) {
    const auto& picks=q.at("picks");
    if(!picks.is_array() || picks.size()<2 || picks.front()!=q.at("sha") || q.at("action")!="pick")
        throw std::runtime_error("请选择至少两个提交进行拣选");
    std::unordered_set<std::string> seen;
    for(const auto& item:picks) {
        const auto& key=item.get_ref<const std::string&>();
        if(key.size()!=GIT_OID_HEXSZ || key.find_first_not_of("0123456789abcdef")!=key.npos ||
           !seen.insert(key).second)throw std::runtime_error("拣选列表中存在无效或重复的提交");
    }
    Handle<git_revwalk,git_revwalk_free> walk;
    check(git_revwalk_new(walk.out(),repo));
    check(git_revwalk_push(walk,comparison?git_reference_target(comparison):git_commit_id(tip)));
    if(comparison)check(git_revwalk_hide(walk,git_commit_id(tip)));
    size_t remaining=picks.size();
    while(remaining) {
        git_oid id{};
        if(git_revwalk_next(&id,walk)!=0)throw std::runtime_error("所选提交不在来源历史中，请刷新后重新选择");
        auto key=oid(&id);
        if(!seen.contains(key))continue;
        if(picks.at(--remaining)!=key)throw std::runtime_error("提交顺序已变化，请重新选择");
    }
}

}
// Build commits without updating a ref. A preview uses a private mempack and
// may stop for input. Bind each answer to the source AND the preceding tree,
// so independent conflicts in the same path cannot share a resolution.
Json replaySeries(git_repository* repo,const Json& q,const git_oid* before,git_oid& created) {
    const auto& picks=q.at("picks");
    bool apply=q.at("op")=="replay" || q.at("op")=="rebase";
    Handle<git_signature,git_signature_free> committer;
    Json review={{"target",q.at("target")},{"targetHead",oid(before)},{"switch",q.value("switch",true)},
                 {"steps",Json::array()}};
    if(q.contains("createBase"))review["createBase"]=q.at("createBase");
    if(q.contains("pullBase"))review["pullBase"]=q.at("pullBase");
    if(q.at("op")=="rebase" || q.at("op")=="rebasePreview") {
        review["remote"]=q.value("remote",false);
        review["version"]=q.at("version");
        review["action"]="rebase";
    }
    if(apply) {
        if(!q.contains("review") || q.at("review").at("steps").size()!=picks.size())
            throw std::runtime_error("请先预览完整的提交列表");
        validateCommit(committer,repo,q,true);
    }
    git_oid previous=*before;
    for(const auto& item:picks) {
        const auto& key=item.get_ref<const std::string&>();
        git_oid id{},treeId{};
        check(git_oid_fromstr(&id,key.c_str()));
        Commit source,parent;
        check(git_commit_lookup(source.out(),repo,&id),"找不到待重放的提交");
        check(git_commit_lookup(parent.out(),repo,&previous),"无法读取上一步重放结果");
        bool merge=git_commit_parentcount(source)>1;
        Index combined;
        git_merge_options options=GIT_MERGE_OPTIONS_INIT;
        check(git_cherrypick_commit(combined.out(),repo,source,parent,merge?1:0,&options),"无法计算重放结果");
        size_t resolved=0;
        if(git_index_has_conflicts(combined)) {
            auto base=oid(git_commit_tree_id(parent));
            if(!q.contains("resolutions") || !q.at("resolutions").contains(key)) {
                if(apply)throw std::runtime_error("仍有未解决的冲突，请重新预览");
                return {{"targetHead",oid(before)},{"conflictSha",key},{"baseTree",base},
                        {"position",review.at("steps").size()+1},{"conflicts",handleConflicts(repo,combined,q,false)}};
            }
            const auto& response=q.at("resolutions").at(key);
            if(response.at("baseTree")!=base)throw std::runtime_error("冲突的基准已变，请重新预览");
            handleConflicts(repo,combined,response,true);
            resolved=response.at("answers").size();
        }
        check(git_index_write_tree_to(&treeId,combined,repo),"无法生成重放结果，请检查冲突");
        auto author=git_commit_author(source);
        auto summary=git_commit_summary(source);
        auto message=git_commit_message_raw(source);
        if(!author || !message)throw std::runtime_error("无法读取原提交的作者或说明");
        review["steps"].push_back({{"sha",key},{"title",summary?summary:""},{"author",author->name},
            {"tree",oid(&treeId)},{"empty",git_oid_equal(&treeId,git_commit_tree_id(parent))!=0},
            {"merge",merge},{"resolved",resolved}});
        if(apply && review.at("steps").back()!=q.at("review").at("steps").at(review.at("steps").size()-1))
            throw std::runtime_error("重放结果与预览不一致，已停止更新分支");
        Tree tree;
        check(git_tree_lookup(tree.out(),repo,&treeId));
        const git_commit* ancestor=parent;
        check(git_commit_create(&previous,repo,nullptr,author,apply?committer.ptr:author,
            git_commit_message_encoding(source),message,tree,1,&ancestor),"无法保存重放的提交");
    }
    if(!apply)return {{"targetHead",oid(before)},{"review",std::move(review)}};
    if(q.at("review")!=review)throw std::runtime_error("目标或起点已变化，请重新预览");
    created=previous;
    return nullptr;
}
#include "pick_undo.inc"

Json replayCommit(git_repository* repo,git_commit* tip,const Json& version,const Json& q,const CheckoutProgress* progress) {
    const bool apply=q.at("op")=="replay",pick=q.at("action")=="pick";
    if(!pick && q.at("action")!="revert")throw std::runtime_error("未知的提交操作");
    if(apply && !q.value("confirmed",false))throw std::runtime_error("请先确认操作");
    const auto sha=q.value("sha",""),current=version.value("branch","");
    auto name=pick?q.value("target",""):current;
    bool comparing=q.contains("compare");
    const bool creating=q.contains("createBase");
    if(creating && (!pick || name==current || name.starts_with("refs/") || name=="@"))
        throw std::runtime_error("请使用新的本地分支名称");
    if(pick && ((!comparing && name==current) || !validBranchName(name)))throw std::runtime_error("请选择有效的本地目标分支");
    git_oid id{};
    if(sha.size()!=GIT_OID_HEXSZ || git_oid_fromstr(&id,sha.c_str())<0)
        throw std::runtime_error("请选择有效的提交");
    auto contains=[&](const git_oid* head) {
        if(git_oid_equal(head,&id))return true;
        int rc=git_graph_descendant_of(repo,head,&id);
        check(rc,"无法核对提交历史，请刷新后重试");
        return rc==1;
    };
    Ref comparison;
    if(comparing) {
        auto branch=q.value("compare","");
        bool remote=q.value("compareRemote",false);
        if(!pick || !validBranchName(branch) || (remote?(!branch.starts_with("origin/") || branch=="origin/HEAD"):
           (branch==current || branch==name)))throw std::runtime_error("请选择有效的比较来源");
        auto ref=(remote?"refs/remotes/":"refs/heads/")+branch;
        check(git_reference_lookup(comparison.out(),repo,ref.c_str()),"比较分支不存在，请重新选择");
        auto head=git_reference_target(comparison);
        if(!head || q.value("compareHead","")!=oid(head))throw std::runtime_error("来源分支已更新，请重新比较");
        if(!contains(head) || contains(git_commit_id(tip)))
            throw std::runtime_error("该提交不在比较分支的独有历史中，请重新选择");
    } else if(!contains(git_commit_id(tip)))
        throw std::runtime_error("提交不在当前分支的历史中，请重新选择");
    const bool series=q.contains("picks");
    if(series)verifyPicks(repo,tip,comparison,q);
    Commit source;
    check(git_commit_lookup(source.out(),repo,&id));
    auto parents=git_commit_parentcount(source);
    auto mainline=series?(parents>1?1u:0u):q.value("mainline",0u);
    if(parents>1?(mainline==0 || mainline>parents):mainline!=0)
        throw std::runtime_error("请选择有效的合并主线父提交");
    // A new branch has no target ref until confirmation. Resolve the selected
    // base, never an arbitrary commit supplied by the caller.
    auto baseName=creating?q.at("createBase").get<std::string>():name;
    Ref target;
    if(creating) {
        Ref existing;
        if(git_reference_lookup(existing.out(),repo,("refs/heads/"+name).c_str())!=GIT_ENOTFOUND)
            throw std::runtime_error("新分支名称已被占用或无法读取，请换一个名称");
    }
    // The PR cache is a read-only starting point. A local destination must
    // either be absent or still point at the exact fetched revision.
    Ref pull;
    if(q.contains("pullBase")) {
        const auto& pr=q.at("pullBase");
        auto origin=pr.value("repo","");
        if(!pick || name==current || (creating && !baseName.empty()) || origin.empty() ||
           originState(repo,current,"").value("repo","")!=origin)
            throw std::runtime_error("请重新核对 PR 仓库和目标分支");
        auto cache=pullCacheRef(pr);
        check(git_reference_lookup(pull.out(),repo,cache.c_str()),"请重新抓取拉取请求");
        auto cached=git_reference_target(pull);
        if(!cached || oid(cached)!=pr.value("sha","") || oid(cached)!=q.value("targetHead","") ||
           git_oid_equal(cached,git_commit_id(tip)))
            throw std::runtime_error("PR 已变化或与当前分支相同，请重新选择");
    }
    const git_oid* before=nullptr;
    if(creating && pull)before=git_reference_target(pull);
    else if(creating && baseName.empty()) {
        if(comparing || !parents)throw std::runtime_error("请选择有效的新分支起点");
        before=git_commit_parent_id(source,parents>1?mainline-1:0);
    } else {
        if(creating && (!validBranchName(baseName) || baseName==name))
            throw std::runtime_error("新分支起点无效");
        check(git_branch_lookup(target.out(),repo,baseName.c_str(),GIT_BRANCH_LOCAL),"目标或起点分支不存在");
        before=git_reference_target(target);
    }
    if(!before || ((apply || !baseName.empty() || q.contains("targetHead")) && q.value("targetHead","")!=oid(before)))
        throw std::runtime_error("目标或起点分支已改变，请重新选择");
    if(!creating && name!=current && git_branch_is_checked_out(target)!=0)throw std::runtime_error("目标分支已在其他工作区打开");
    // Series review explicitly identifies empty steps. The first selected
    // commit alone cannot tell us whether the whole series is redundant.
    if(!series && (creating || (comparing && name!=current)) && contains(before))
        throw std::runtime_error("目标分支已包含该提交");
    if(!apply && !isolateMergeWrites(repo))throw std::runtime_error("无法在内存中预览提交");
    git_oid created{};
    auto preview=series?replaySeries(repo,q,before,created):replaySingle(repo,q,source,before,mainline,created);
    if(!apply)return preview;
    auto ref="refs/heads/"+name;
    Json result={{"commit",oid(&created)},{"target",name},{"action",pick?"pick":"revert"}};
    if(series)result["picked"]=q.at("picks").size();
    std::string message="MyGitHub: revert commit";
    if(pick) {
        unsigned char nonce[16];
        if(RAND_bytes(nonce,sizeof nonce)!=1)throw std::runtime_error("无法生成本次拣选的唯一标识");
        result["pickUndo"]={{"target",name},{"commit",oid(&created)},{"previous",oid(before)},
            {"source",current},{"sourceHead",oid(git_commit_id(tip))},{"count",series?q.at("picks").size():1},
            {"created",creating},{"nonce",pickHex(nonce)}};
        message=pickLog(repo,result.at("pickUndo"));
    }
    if(name==current) {
        installWorktree(result,repo,q,ref,&created,message.c_str(),comparison);
        return result;
    }
    // Update just the chosen branch. Checkout happens separately so a blocked
    // switch cannot discard a successful cherry-pick or touch the source ref.
    {
        Handle<git_transaction,git_transaction_free> tx;
        check(git_transaction_new(tx.out(),repo));
        for(const auto& locked:{std::string("HEAD"),"refs/heads/"+current})
            check(git_transaction_lock_ref(tx,locked.c_str()),"分支正在被其他程序使用");
        if(!baseName.empty() && baseName!=current)lockSource(repo,tx,target);
        lockSource(repo,tx,comparison);
        lockSource(repo,tx,pull);
        auto now=local(git_repository_workdir(repo),{{"op","changes"}});
        if(!now.value("ok",false) || now.at("version")!=version ||
           (pull && now.at("origin").value("repo","")!=q.at("pullBase").value("repo","")) ||
           (!baseName.empty() && now.at("branchTips").value(baseName,"")!=oid(before)) ||
           (!creating && git_branch_is_checked_out(target)!=0) || git_repository_state(repo)!=GIT_REPOSITORY_STATE_NONE)
            throw std::runtime_error("分支或工作区状态已变化，已停止拣选");
        checkBranchEdit(repo,name);
        if(creating) {
            // Match an absent ref again under its lock and put the receipt
            // on the creation entry itself. Never append it after creation.
            git_oid absent{};
            Ref branch;
            check(git_reference_create_matching(branch.out(),repo,ref.c_str(),&created,0,&absent,message.c_str()),
                  "无法新建目标分支，请检查名称是否已占用");
            result["createdBranch"]=true;
        } else {
            check(git_transaction_set_target(tx,ref.c_str(),&created,nullptr,message.c_str()));
            check(git_transaction_commit(tx),"无法更新目标分支");
        }
    }
    if(q.value("switch",true)) {
        auto switched=local(git_repository_workdir(repo),{{"op","checkout"},{"version",version},
            {"target",name},{"expectedTip",oid(&created)},{"autoLfs",q.value("autoLfs",true)}},nullptr,nullptr,nullptr,progress);
        for(auto key:{"lfsRestored","lfsPending","lfsSkipped","lfsIncomplete"})
            if(switched.contains(key))result[key]=switched.at(key);
        if(!switched.value("ok",false))result["warning"]="拣选已提交到 "+name+"，但切换失败，请检查工作区。无需重复拣选";
    }
    return result;
}
}
