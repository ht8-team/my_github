#include "history.hpp"
#include "merge.hpp"
#include "local.hpp"
#include <algorithm>
#include <string_view>

namespace mygh::gitdetail {
void checkRewriteCommit(git_commit* item) {
    if(git_commit_parentcount(item)>1)throw std::runtime_error("改写范围包含合并提交，已停止操作");
    auto header=std::string_view(git_commit_raw_header(item));
    if(header.find("\ngpgsig")!=header.npos || header.find("\nmergetag ")!=header.npos ||
       git_commit_message_encoding(item) || !git_commit_message_raw(item) || !git_commit_author(item))
        throw std::runtime_error("无法无损改写包含签名、特殊编码或缺失作者的提交");
}
namespace {
using Chain=std::vector<git_oid>;
using Transaction=Handle<git_transaction,git_transaction_free>;

Chain linearRange(git_repository* repo,git_commit* tip,const std::string& oldest,const std::string& anchor={}) {
    Chain ids;
    bool found=false,anchored=anchor.empty();
    auto id=*git_commit_id(tip);
    for(;;) {
        Commit item;
        check(git_commit_lookup(item.out(),repo,&id),"历史不完整，无法改写");
        checkRewriteCommit(item);
        ids.push_back(id);
        auto key=oid(&id);
        if(key==oldest)found=true;
        if(key==anchor)anchored=true;
        if(found && anchored)break;
        auto parent=git_commit_parent_id(item,0);
        if(!parent)throw std::runtime_error("选择不在当前分支历史中");
        id=*parent;
    }
    checkRewriteRange(repo,ids);
    return ids;
}

void lockForRewrite(Transaction& tx,git_repository* repo,const std::string& ref,const Json& version,const Chain& chain) {
    check(git_transaction_new(tx.out(),repo));
    for(auto name:{"HEAD",ref.c_str(),"ORIG_HEAD"})
        check(git_transaction_lock_ref(tx,name),"其他程序正在使用分支或 ORIG_HEAD，请稍后重试");
    auto now=local(git_repository_workdir(repo),{{"op","changes"}});
    if(!now.value("ok",false) || now.at("version")!=version || !now.at("undo").is_object())
        throw std::runtime_error("分支、暂存区或仓库操作已变化，请重新预览");
    checkRewriteRange(repo,chain);
}

Json restore(git_repository* repo,git_commit* tip,const Json& version,const std::string& ref,const Json& q) {
    bool reorder=q.at("op")=="undoReorder";
    auto first=q.value("first","");
    auto chain=linearRange(repo,tip,first);
    Transaction tx;
    lockForRewrite(tx,repo,ref,version,chain);
    git_oid previous{};
    check(git_reference_name_to_id(&previous,repo,"ORIG_HEAD"),"原提交记录已不存在");
    Handle<git_reflog,git_reflog_free> log;
    check(git_reflog_read(log.out(),repo,ref.c_str()),"无法读取分支操作记录");
    auto entry=git_reflog_entry_byindex(log,0);
    auto expected=(reorder?"MyGitHub: reorder ":"MyGitHub: squash ")+first;
    if(!entry || !git_reflog_entry_message(entry) || git_reflog_entry_message(entry)!=expected ||
       !git_oid_equal(git_reflog_entry_id_new(entry),git_commit_id(tip)) ||
       !git_oid_equal(git_reflog_entry_id_old(entry),&previous) || oid(&previous)!=q.value("previous",""))
        throw std::runtime_error("分支操作记录或 ORIG_HEAD 已变化，无法撤销");
    Commit original;
    check(git_commit_lookup(original.out(),repo,&previous));
    if(!git_oid_equal(git_commit_tree_id(tip),git_commit_tree_id(original)))
        throw std::runtime_error("原提交文件与当前提交不一致");
    check(git_transaction_set_target(tx,ref.c_str(),&previous,nullptr,reorder?"MyGitHub: undo reorder":"MyGitHub: undo squash"));
    check(git_transaction_commit(tx),"无法恢复原提交");
    return {{"commit",oid(&previous)}};
}

struct Step {
    git_oid source;
    bool selected;
    size_t row;
};
struct Output {
    git_oid source,tree;
    bool combined;
};
// Build the same order as the History context menu: preserve unselected
// rows, insert the selected group at the clicked row and play oldest first.
std::vector<Step> order(const Chain& chain,const Json& selection,const std::string& onto,bool reorder) {
    std::vector<Step> plan,group;
    size_t insert=0,remaining=selection.size();
    bool found=false;
    for(size_t i=chain.size();i>0;--i) {
        const auto& id=chain[i-1];
        auto key=oid(&id);
        if(remaining && selection.at(remaining-1)==key) {
            --remaining;
            if(!reorder && key==onto){found=true;insert=plan.size();}
            group.push_back({id,true,i});
        } else {
            // "before" names the unselected commit just above the insertion
            // line in newest-first History. Empty means the new branch tip.
            if(reorder && key==onto){found=true;insert=plan.size();}
            plan.push_back({id,false,i});
        }
    }
    if(reorder && onto.empty()){found=true;insert=plan.size();}
    if(remaining || !found)throw std::runtime_error("选择顺序或目标位置无效，请重新选择");
    plan.insert(plan.begin()+insert,group.begin(),group.end());
    if(reorder && std::equal(plan.begin(),plan.end(),chain.rbegin(),
        [](const Step& a,const git_oid& b){return git_oid_equal(&a.source,&b)!=0;}))
        throw std::runtime_error("提交顺序没有变化");
    return plan;
}
}

Json rewriteHistory(git_repository* repo,git_commit* tip,const Json& version,const Json& q) {
    if(!tip || git_repository_is_shallow(repo)!=0)throw std::runtime_error("改写需要完整的本地分支历史");
    bool reorder=q.at("op")=="reorderPreview" || q.at("op")=="reorder";
    bool apply=q.at("op")!="squashPreview" && q.at("op")!="reorderPreview";
    if(apply && !q.value("confirmed",false))throw std::runtime_error("请先确认历史改写");
    auto ref="refs/heads/"+version.value("branch","");
    if(q.at("op")=="undoSquash" || q.at("op")=="undoReorder")return restore(repo,tip,version,ref,q);
    auto& selection=q.at("selection");
    if(!selection.is_array() || selection.size()<(reorder?1u:2u))throw std::runtime_error("请选择要改写的提交");
    auto onto=q.at(reorder?"before":"onto").get<std::string>();
    auto chain=linearRange(repo,tip,selection.back().get<std::string>(),reorder?onto:"");
    auto plan=order(chain,selection,onto,reorder);
    Handle<git_signature,git_signature_free> committer;
    if(apply)validateCommit(committer,repo,q,reorder);
    else if(!isolateMergeWrites(repo))throw std::runtime_error("无法在内存中预览历史改写");

    Commit oldest;
    check(git_commit_lookup(oldest.out(),repo,&chain.back()));
    auto base=git_commit_parent_id(oldest,0);
    git_oid current{};
    if(base) {
        Commit parent;
        check(git_commit_lookup(parent.out(),repo,base));
        current=*git_commit_tree_id(parent);
    } else {
        Handle<git_treebuilder,git_treebuilder_free> empty;
        check(git_treebuilder_new(empty.out(),repo,nullptr));
        check(git_treebuilder_write(&current,empty));
    }
    Json review={{"selection",selection},{"steps",Json::array()}};
    review[reorder?"before":"onto"]=onto;
    Json authors=Json::array();
    std::vector<Output> outputs;
    std::string message,otherMessages,author;
    size_t resolved=0;
    for(size_t i=0;i<plan.size();++i) {
        auto& step=plan[i];
        auto key=oid(&step.source);
        Commit source,parent;
        check(git_commit_lookup(source.out(),repo,&step.source));
        if(git_commit_parentcount(source))check(git_commit_parent(parent.out(),source,0));
        if(step.selected && !reorder) {
            auto identity=git_commit_author(source);
            authors.push_back({{"name",identity->name},{"email",identity->email}});
            std::string raw=git_commit_message_raw(source);
            while(raw.ends_with('\n') || raw.ends_with('\r'))raw.pop_back();
            if(key==onto)message=raw;
            else if(!raw.empty())otherMessages+="\n\n"+raw;
            if(author.empty())author=identity->name;
        }
        auto prior=current;
        size_t resolvedBefore=resolved;
        // Contiguous groups and unchanged suffixes only need new parents.
        if((parent.ptr && git_oid_equal(git_commit_tree_id(parent),&current)) || (!parent.ptr && i==0))
            current=*git_commit_tree_id(source);
        else {
            Tree ancestor,ours,theirs;
            if(parent.ptr)check(git_commit_tree(ancestor.out(),parent));
            check(git_tree_lookup(ours.out(),repo,&current));
            check(git_commit_tree(theirs.out(),source));
            Handle<git_index,git_index_free> merged;
            check(git_merge_trees(merged.out(),repo,ancestor,ours,theirs,nullptr),"无法重放跳选范围");
            if(git_index_has_conflicts(merged)) {
                if(!q.contains("resolutions") || !q.at("resolutions").contains(key)) {
                    if(apply)throw std::runtime_error("仍有未解决的冲突，请重新预览");
                    return {{"conflictSha",key},{"position",i+1},{"total",plan.size()},{"baseTree",oid(&current)},
                        {"conflicts",handleConflicts(repo,merged,q,false)}};
                }
                auto& answer=q.at("resolutions").at(key);
                if(answer.at("baseTree")!=oid(&current))throw std::runtime_error("冲突基准已变化，请重新预览");
                handleConflicts(repo,merged,answer,true);
                resolved+=answer.at("answers").size();
            }
            check(git_index_write_tree_to(&current,merged,repo),"无法生成重放后的文件树");
        }
        review["steps"].push_back({{"sha",key},{"tree",oid(&current)}});
        if(reorder) {
            auto title=git_commit_summary(source);
            review["steps"].back().update({{"title",title?title:""},{"author",git_commit_author(source)->name},
                {"from",step.row},{"moved",step.selected},{"empty",git_oid_equal(&prior,&current)!=0},
                {"resolved",resolved-resolvedBefore}});
            outputs.push_back({step.source,current,false});
        } else if(!step.selected || i+1==plan.size() || !plan[i+1].selected)
            outputs.push_back({step.selected?chain.back():step.source,current,step.selected});
    }
    if(!git_oid_equal(&current,git_commit_tree_id(tip)))
        throw std::runtime_error("重放会改变最终文件内容，已停止。请检查冲突选择或补齐中间提交");
    if(reorder) {
        auto& steps=review["steps"];
        std::reverse(steps.begin(),steps.end());
        if(!apply)return {{"review",std::move(review)}};
    }
    if(!apply)return {{"review",std::move(review)},{"message",message+otherMessages},{"authors",authors},
        {"originalAuthor",author},{"retained",outputs.size()-1},{"resolved",resolved}};
    if(q.at("review")!=review)throw std::runtime_error("改写计划已变化，请重新预览");
    Transaction tx;
    lockForRewrite(tx,repo,ref,version,chain);
    git_oid previous{},first{},squashed{};
    if(base)previous=*base;
    std::string edited=reorder?"":q.at("message").get<std::string>();
    for(const auto& out:outputs) {
        Commit original,parent;
        Tree tree;
        check(git_commit_lookup(original.out(),repo,&out.source));
        if(!git_oid_is_zero(&previous))check(git_commit_lookup(parent.out(),repo,&previous));
        check(git_tree_lookup(tree.out(),repo,&out.tree));
        const git_commit* ancestor=parent;
        auto text=out.combined?edited.c_str():git_commit_message_raw(original);
        check(git_commit_create(&previous,repo,nullptr,git_commit_author(original),committer,nullptr,text,
            tree,parent.ptr?1:0,parent.ptr?&ancestor:nullptr),"无法创建改写后的提交");
        if(git_oid_is_zero(&first))first=previous;
        if(out.combined)squashed=previous;
    }
    auto log=(reorder?"MyGitHub: reorder ":"MyGitHub: squash ")+oid(&first);
    // Never check out a tree or reset the index. Save recovery information
    // before moving the branch, even when the working copy is dirty.
    check(git_transaction_set_target(tx,"ORIG_HEAD",git_commit_id(tip),committer,
        reorder?"MyGitHub: before reorder":"MyGitHub: before squash"));
    check(git_transaction_set_target(tx,ref.c_str(),&previous,committer,log.c_str()));
    check(git_transaction_commit(tx),"无法更新分支，请核对 ORIG_HEAD 和当前历史");
    Json result={{"commit",oid(&previous)},{"first",oid(&first)},{"reorder",reorder},
                 {"previous",oid(git_commit_id(tip))},{"count",selection.size()}};
    if(!reorder)result["squashed"]=oid(&squashed);
    return result;
}
}
