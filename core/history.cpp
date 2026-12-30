#include "history.hpp"
#include "patch_text.hpp"
#include "git_handles.hpp"
#include "local.hpp"
#include <openssl/sha.h>
#include <vector>
#include <unordered_set>
#include <string_view>

namespace mygh {
// Offsets refer to the exact display string. Never turn an arbitrary URL
// from a commit message into a shell command or resolve a ref over the network.
std::vector<IssueReference> issueReferences(std::wstring_view text,const std::string& repository) {
    std::vector<IssueReference> found;
    if(patch_text::hasBidiControl(text))return found;
    auto valid=[](const std::string& repo) {
        if(repo.empty() || repo.size()>140)return false;
        try {return githubRepository(repo)==repo;}
        catch(const std::runtime_error&){return false;}
    };
    bool local=valid(repository);
    constexpr std::wstring_view slug=L"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_./";
    constexpr std::wstring_view left=L" \r\n\t([{'\"（【，。：、";
    constexpr std::wstring_view right=L" \r\n\t)]}'\".,:;!?，。：、！？；）】";
    for(size_t pos=0;found.size()<128;) {
        auto hash=text.find(L'#',pos);
        if(hash==text.npos)break;
        pos=hash+1;
        if(pos==text.size() || text[pos]<L'1' || text[pos]>L'9')continue;
        auto end=pos;
        while(end<text.size() && text[end]>=L'0' && text[end]<=L'9')++end;
        if(end-pos>20 || (end<text.size() && right.find(text[end])==right.npos))continue;
        auto start=hash;
        while(start && hash-start<140 && slug.find(text[start-1])!=slug.npos)--start;
        if(start && left.find(text[start-1])==left.npos)continue;
        std::string repo;
        if(start==hash) {
            if(!local)continue;
            repo=repository;
        } else {
            repo.assign(text.begin()+start,text.begin()+hash);
            if(!valid(repo))continue;
        }
        std::string number(text.begin()+pos,text.begin()+end);
        found.push_back({start,end,"https://github.com/"+repo+"/issues/"+number});
        pos=end;
    }
    return found;
}
std::string historyUrl(const std::string& repository,const Json& row,const std::string& gitPath) {
    if(repository.empty() || !row.value("onOrigin",false))return {};
    auto sha=row.value("sha","");
    if(sha.size()!=GIT_OID_HEXSZ || sha.find_first_not_of("0123456789abcdef")!=sha.npos)return {};
    try {
        if(githubRepository(repository)!=repository)return {};
    } catch(const std::runtime_error&) {return {};}
    auto url="https://github.com/"+repository+"/commit/"+sha;
    if(gitPath.empty())return url;
    // GitHub identifies a file diff by the exact UTF-8 Git path, with '/' separators.
    unsigned char digest[SHA256_DIGEST_LENGTH];
    if(!SHA256(reinterpret_cast<const unsigned char*>(gitPath.data()),gitPath.size(),digest))return {};
    url+="#diff-";
    constexpr char digits[]="0123456789abcdef";
    for(auto byte:digest) {
        url+=digits[byte>>4];
        url+=digits[byte&15];
    }
    return url;
}
}

namespace mygh::gitdetail {
namespace {
// Use local tracking refs only: navigating the worktree never contacts a server.
struct ProtectedRefs {
    std::vector<git_oid> remotes;
    std::unordered_set<std::string> tags;
};
ProtectedRefs protectedRefs(git_repository* repo) {
    ProtectedRefs refs;
    Handle<git_reference_iterator,git_reference_iterator_free> iter;
    check(git_reference_iterator_new(iter.out(),repo));
    while(true) {
        Ref ref;
        auto rc=git_reference_next(ref.out(),iter);
        if(rc==GIT_ITEROVER)break;
        check(rc);
        std::string_view name=git_reference_name(ref);
        if(git_reference_is_remote(ref) || name.starts_with("refs/mygithub/parents/") ||
           (name.starts_with("refs/mygithub/origins/") && name.find("/heads/")!=name.npos)) {
            if(auto target=git_reference_target(ref))refs.remotes.push_back(*target);
        } else if(git_reference_is_tag(ref)) {
            if(auto peeled=git_reference_target_peel(ref))refs.tags.insert(oid(peeled));
            else {
                Handle<git_object,git_object_free> obj;
                check(git_reference_peel(obj.out(),ref,GIT_OBJECT_ANY),"无法确认本地标签状态");
                refs.tags.insert(oid(git_object_id(obj)));
            }
        }
    }
    return refs;
}
bool protectedTip(git_repository* repo,const git_oid* id) {
    auto refs=protectedRefs(repo);
    for(const auto& target:refs.remotes)if(git_oid_equal(id,&target))return true;
    return refs.tags.contains(oid(id)) || (!refs.remotes.empty() &&
        git_graph_reachable_from_any(repo,id,refs.remotes.data(),refs.remotes.size())!=0);
}
// The difference HEAD minus target includes merged side histories. Hiding
// remote tips can only shrink it, so equal counts prove no published loss.
size_t resetRange(git_repository* repo,const git_oid* head,const git_oid* target) {
    size_t count=0,behind=0;
    check(git_graph_ahead_behind(&count,&behind,repo,head,target),"无法核对重置范围，请检查历史是否完整");
    if(!count || behind)throw std::runtime_error("请选择当前分支上更早的提交");
    auto refs=protectedRefs(repo);
    Handle<git_revwalk,git_revwalk_free> walk;
    check(git_revwalk_new(walk.out(),repo));
    check(git_revwalk_push(walk,head));
    check(git_revwalk_hide(walk,target));
    for(const auto& remote:refs.remotes)check(git_revwalk_hide(walk,&remote),"无法核对远程跟踪分支");
    size_t localCount=0;
    git_oid id{};
    for(;;) {
        auto rc=git_revwalk_next(&id,walk);
        if(rc==GIT_ITEROVER)break;
        check(rc,"无法读取完整的提交范围");
        if(refs.tags.contains(oid(&id)))throw std::runtime_error("重置范围包含已打标签的提交，无法重置");
        ++localCount;
    }
    if(localCount!=count)throw std::runtime_error("重置范围包含远程跟踪分支上的提交，无法重置");
    return count;
}
void moveBack(git_repository* repo,git_transaction* tx,const std::string& ref,git_commit* tip,
              git_commit* target,git_index* index,const Json& version,Json& result,bool reset) {
    Tree tree;
    if(target) {
        check(git_commit_tree(tree.out(),target));
        check(git_transaction_set_target(tx,ref.c_str(),git_commit_id(target),nullptr,
            reset?"MyGitHub: reset to commit":"MyGitHub: undo last commit"));
    } else check(git_transaction_remove(tx,ref.c_str()));
    Ref backup;
    check(git_reference_create(backup.out(),repo,"ORIG_HEAD",git_commit_id(tip),1,
        reset?"MyGitHub: before reset":"MyGitHub: before undo"),"无法保存原提交位置");
    check(git_transaction_commit(tx),"无法移动本地分支，请刷新后检查仓库");
    // Never check out files. An index-only blob may be absent from disk.
    if(!result.at("keptIndex").get<bool>()) {
        if(git_index_read(index,1)<0 || oid(git_index_checksum(index))!=version.value("index","") ||
           (tree.ptr?git_index_read_tree(index,tree):git_index_clear(index))<0 || git_index_write(index)<0)
            result["warning"]="分支已移动，但暂存区没有重置，请核对文件后再提交";
    }
}
}
void checkRewriteRange(git_repository* repo,const std::vector<git_oid>& newestFirst) {
    if(newestFirst.empty())throw std::runtime_error("没有可改写的提交");
    auto refs=protectedRefs(repo);
    for(auto& id:newestFirst)if(refs.tags.contains(oid(&id)))
        throw std::runtime_error("改写范围包含已打标签的提交，已停止操作");
    // The caller walked a linear parent chain. Any published member makes
    // the oldest member reachable from that same tracking ref.
    auto oldest=&newestFirst.back();
    for(auto& remote:refs.remotes)if(git_oid_equal(oldest,&remote))
        throw std::runtime_error("改写范围包含远程跟踪分支上的提交");
    if(!refs.remotes.empty() && git_graph_reachable_from_any(repo,oldest,refs.remotes.data(),refs.remotes.size())!=0)
        throw std::runtime_error("无法确认整个改写范围均未推送，请核对远程跟踪分支");
}
// Subtract the union of origin's tracking branches from the entire page.
// A partial walk must never turn an unvisited local commit into a web link.
void markOriginCommits(git_repository* repo,Json& rows) {
    if(rows.empty())return;
    Handle<git_revwalk,git_revwalk_free> walk;
    Handle<git_branch_iterator,git_branch_iterator_free> branches;
    if(git_revwalk_new(walk.out(),repo)<0 ||
       git_branch_iterator_new(branches.out(),repo,GIT_BRANCH_REMOTE)<0)return;
    std::unordered_set<std::string> pending;
    git_oid id{};
    for(const auto& row:rows) {
        const auto& sha=row.at("sha").get_ref<const std::string&>();
        if(git_oid_fromstr(&id,sha.c_str())<0 || git_revwalk_push(walk,&id)<0)return;
        pending.insert(sha);
    }
    bool tracked=false;
    for(;;) {
        Ref ref;
        git_branch_t type{};
        int rc=git_branch_next(ref.out(),&type,branches);
        if(rc==GIT_ITEROVER)break;
        if(rc<0)return;
        std::string_view name=git_reference_name(ref);
        if(!name.starts_with("refs/remotes/origin/") || name=="refs/remotes/origin/HEAD")continue;
        auto target=git_reference_target(ref);
        if(!target)continue;
        if(git_revwalk_hide(walk,target)<0)return;
        tracked=true;
    }
    if(!tracked)return;
    for(size_t count=0;!pending.empty();++count) {
        if(count==4096)return;
        auto rc=git_revwalk_next(&id,walk);
        if(rc==GIT_ITEROVER)break;
        if(rc<0)return;
        pending.erase(oid(&id));
    }
    for(auto& row:rows)row["onOrigin"]=pending.contains(row.at("sha").get_ref<const std::string&>());
}
// Resolve a page of immutable commit IDs without following HEAD or walking
// the graph again. A missing object must not silently change the range.
Json rangeCommits(git_repository* repo,const Json& ids) {
    if(!ids.is_array() || ids.empty() || ids.size()>100)throw std::runtime_error("请选择 1 至 100 个提交");
    auto result=Json::array();
    for(const auto& item:ids) {
        const auto& key=item.get_ref<const std::string&>();
        git_oid id{};
        if(key.size()!=GIT_OID_HEXSZ || git_oid_fromstrn(&id,key.data(),key.size())<0 || oid(&id)!=key)
            throw std::runtime_error("提交 ID 无效");
        Commit commit;
        check(git_commit_lookup(commit.out(),repo,&id),"找不到范围内的提交，请刷新历史记录");
        auto title=git_commit_summary(commit);
        result.push_back({{"sha",key},{"title",title?title:""},{"author",git_commit_author(commit)->name}});
    }
    return result;
}
// A history selection is in display order (newest first). Compute one
// tree-to-tree diff, including the oldest row's changes. A merge can put
// adjacent rows on different paths, so report the actual revision set too.
void historyRange(git_repository* repo,git_commit* newest,git_tree** base,const Json& q,Json& metadata) {
    const auto& range=q.at("range");
    if(!range.is_array() || range.size()<2 || range.front()!=oid(git_commit_id(newest)))
        throw std::runtime_error("请选择连续的提交记录");
    std::unordered_set<std::string> selected;
    git_oid id{};
    for(const auto& item:range) {
        const auto& key=item.get_ref<const std::string&>();
        if(key.size()!=GIT_OID_HEXSZ || git_oid_fromstrn(&id,key.data(),key.size())<0 ||
           oid(&id)!=key || !selected.insert(key).second)
            throw std::runtime_error("提交范围中有无效或重复的提交");
    }
    Commit oldest,parent;
    check(git_commit_lookup(oldest.out(),repo,&id),"找不到范围的起始提交");
    if(git_commit_parentcount(oldest)) {
        check(git_commit_parent(parent.out(),oldest,0),"找不到起始提交的第一父提交，请检查浅克隆边界");
        check(git_commit_tree(base,parent));
    }
    // Switching files reuses the selection's summary and does not walk the graph again.
    if(!q.value("includeTotals",false))return;
    Handle<git_revwalk,git_revwalk_free> walk;
    check(git_revwalk_new(walk.out(),repo));
    check(git_revwalk_push(walk,git_commit_id(newest)));
    if(parent.ptr)check(git_revwalk_hide(walk,git_commit_id(parent)));
    size_t extra=0;
    bool report=q.value("rangeMembers",false);
    auto ids=Json::array();
    for(;;) {
        int rc=git_revwalk_next(&id,walk);
        if(rc==GIT_ITEROVER)break;
        check(rc,"无法核对提交范围");
        auto key=oid(&id);
        if(!selected.erase(key)) {
            ++extra;
            if(report)ids.push_back(std::move(key));
        }
    }
    auto excluded=Json::array();
    for(const auto& item:range)
        if(selected.contains(item.get_ref<const std::string&>()))excluded.push_back(item);
    metadata["rangeInfo"]={{"base",parent.ptr?oid(git_commit_id(parent)):""},
        {"excluded",std::move(excluded)},{"extra",extra}};
    if(report)metadata["rangeInfo"]["extraIds"]=std::move(ids);
}
Json undoCandidate(git_repository* repo,git_commit* tip,git_index* index) {
    if(!tip || git_repository_head_detached(repo)!=0 || git_index_has_conflicts(index) ||
       git_repository_state(repo)!=GIT_REPOSITORY_STATE_NONE)return nullptr;
    try {
        if(protectedTip(repo,git_commit_id(tip)))return nullptr;
        auto title=git_commit_summary(tip);
        Json result={{"sha",oid(git_commit_id(tip))},{"title",title?title:""},{"time",git_commit_time(tip)},
            {"parents",git_commit_parentcount(tip)}};
        auto header=std::string_view(git_commit_raw_header(tip));
        auto message=git_commit_message_raw(tip);
        if(message && std::string_view(message).size()<=60000 &&
           header.find("\ngpgsig")==std::string_view::npos && header.find("\nmergetag ")==std::string_view::npos &&
           !git_commit_message_encoding(tip)) {
            result["message"]=message;
            result["author"]=git_commit_author(tip)->name;
        }
        return result;
    } catch(const std::runtime_error&) {return nullptr;}
}
void commitWithLock(git_oid& updated,git_repository* repo,git_commit* tip,git_tree* tree,
              git_signature* committer,const Json& version,const Json& q,const CommitSigner* signer) {
    bool amend=q.at("op")=="amend";
    if(amend && (!tip || !q.value("confirmed",false) || q.value("sha","")!=oid(git_commit_id(tip))))
        throw std::runtime_error("请重新确认要修改的最新提交");
    auto ref="refs/heads/"+version.value("branch","");
    Handle<git_transaction,git_transaction_free> tx;
    check(git_transaction_new(tx.out(),repo));
    check(git_transaction_lock_ref(tx,"HEAD"),"其他程序正在切换分支");
    check(git_transaction_lock_ref(tx,ref.c_str()),"当前分支正在被其他程序使用");
    const auto& message=q.at("message").get_ref<const std::string&>();
    if(amend && git_oid_equal(git_tree_id(tree),git_commit_tree_id(tip)) && message==git_commit_message_raw(tip))
        throw std::runtime_error("提交说明与内容均未改变");
    // Reopen the disk index independently of the in-memory selection tree.
    // Reject protected amendments before asking the vault to sign anything.
    auto now=local(git_repository_workdir(repo),{{"op","changes"}});
    if(!now.value("ok",false) || now.at("version")!=version || (amend && !now.at("undo").contains("message")) ||
       git_repository_state(repo)!=GIT_REPOSITORY_STATE_NONE)
        throw std::runtime_error("提交状态已变化或不支持改写，请刷新后重试");
    checkSigning(repo,q,signer);
    if(signer) {
        signedObject(updated,repo,tip,tree,committer,q,*signer);
        Handle<git_repository,git_repository_free> fresh;
        Handle<git_index,git_index_free> disk;
        check(git_repository_open(fresh.out(),git_repository_workdir(repo)));
        check(git_repository_index(disk.out(),fresh));
        if(oid(git_index_checksum(disk))!=version.value("index","") || git_repository_state(fresh)!=GIT_REPOSITORY_STATE_NONE)
            throw std::runtime_error("签名期间暂存区或仓库状态已改变，请刷新后重试");
        checkSigning(fresh,q,signer);
    }
    if(amend) {
        if(!signer)check(git_commit_amend(&updated,tip,nullptr,nullptr,committer,nullptr,message.c_str(),tree),"无法修改提交");
        Ref previous;
        check(git_reference_create(previous.out(),repo,"ORIG_HEAD",git_commit_id(tip),1,"MyGitHub: before amend"),
            "无法保留原提交位置");
    }
    if(!signer && !amend) {
        const git_commit* parent=tip;
        check(git_commit_create(&updated,repo,nullptr,committer,committer,nullptr,message.c_str(),
            tree,tip?1:0,tip?&parent:nullptr),"无法创建空提交");
    }
    check(git_transaction_set_target(tx,ref.c_str(),&updated,committer,
        amend?"MyGitHub: amend last commit":signer?"MyGitHub: signed commit":"MyGitHub: empty commit"));
    check(git_transaction_commit(tx),"无法更新当前分支，请刷新后检查仓库");
}
Json undoCommit(git_repository* repo,git_commit* tip,git_index* index,const Json& version,const Json& q) {
    if(!tip || !q.value("confirmed",false) || q.value("sha","")!=oid(git_commit_id(tip)))
        throw std::runtime_error("请确认要撤销的最新提交");
    auto ref="refs/heads/"+version.value("branch","");
    Handle<git_transaction,git_transaction_free> tx;
    check(git_transaction_new(tx.out(),repo));
    check(git_transaction_lock_ref(tx,"HEAD"),"其他程序正在切换分支");
    check(git_transaction_lock_ref(tx,ref.c_str()),"当前分支正在被其他程序使用");
    auto state=local(git_repository_workdir(repo),{{"op","changes"}});
    if(!state.value("ok",false) || state.at("version")!=version || !state.at("undo").is_object())
        throw std::runtime_error("提交状态已变化、存在标签或已包含在远程跟踪分支中，无法撤销");
    Commit parent;
    if(git_commit_parentcount(tip))
        check(git_commit_parent(parent.out(),tip,0),"找不到父提交，请检查浅克隆边界");
    auto title=git_commit_summary(tip),body=git_commit_body(tip);
    Json result={{"title",title?title:""},{"body",body?body:""},{"keptIndex",state.at("staged")!=0},{"previous",oid(git_commit_id(tip))}};
    moveBack(repo,tx,ref,tip,parent,index,version,result,false);
    return result;
}
Json resetCommit(git_repository* repo,git_commit* tip,git_index* index,const Json& version,const Json& q) {
    bool apply=q.at("op")=="reset";
    if(!tip || (apply && !q.value("confirmed",false)))throw std::runtime_error("请重新确认重置目标");
    auto key=q.value("sha","");
    git_oid id{};
    if(key.size()!=GIT_OID_HEXSZ || git_oid_fromstrn(&id,key.data(),key.size())<0 || oid(&id)!=key)
        throw std::runtime_error("重置目标无效");
    Commit target;
    check(git_commit_lookup(target.out(),repo,&id),"找不到目标提交");
    auto ref="refs/heads/"+version.value("branch","");
    Handle<git_transaction,git_transaction_free> tx;
    if(apply) {
        check(git_transaction_new(tx.out(),repo));
        check(git_transaction_lock_ref(tx,"HEAD"),"其他程序正在切换分支");
        check(git_transaction_lock_ref(tx,ref.c_str()),"当前分支正在被其他程序使用");
    }
    auto state=local(git_repository_workdir(repo),{{"op","changes"}});
    if(!state.value("ok",false) || state.at("version")!=version || !state.at("undo").is_object())
        throw std::runtime_error("当前提交受保护或仓库状态已变化，请刷新后重试");
    auto count=resetRange(repo,git_commit_id(tip),&id);
    bool keep=state.at("staged")!=0;
    auto title=git_commit_summary(target);
    Json result={{"version",version},{"sha",key},{"title",title?title:""},{"count",count},
        {"keptIndex",keep},{"dirty",!state.at("rows").empty()}};
    if(apply) {
        if(q.at("count")!=count || q.at("keptIndex")!=keep || q.at("dirty")!=result.at("dirty"))
            throw std::runtime_error("重置范围或工作区状态已变化，请重新确认");
        moveBack(repo,tx,ref,tip,target,index,version,result,true);
    }
    return result;
}
}
