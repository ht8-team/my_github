#include "stash.hpp"
#include "checkout_conflicts.hpp"
#include "preview_files.hpp"
#include "large_files.hpp"
#include "worktrees.hpp"
#include "git_handles.hpp"
#include "image_diff.hpp"
#include "diff_context.hpp"
#include <algorithm>

namespace mygh::gitdetail {
namespace {
constexpr auto stashRef="refs/stash";
std::string marker(const std::string& branch) {return "MyGitHub ["+branch+"]";}
using Reflog=Handle<git_reflog,git_reflog_free>;
struct Entries {
    std::string message;
    Json rows=Json::array();
    static int visit(size_t n,const char* message,const git_oid* id,void* data) {
        auto& list=*static_cast<Entries*>(data);
        try {
            if(message && list.message==message)list.rows.push_back({{"index",n},{"sha",oid(id)}});
            return 0;
        } catch(...){return -1;}
    }
};
constexpr auto staleList="该分支的搁置记录已变化，请刷新后再试";
// reflog positions are shared across branches. Compare only this branch's
// ordered IDs, then use the current global positions for all Git operations.
Json checkedStashes(git_repository* repo,const std::string& branch,const Json& q) {
    if(!q.contains("stashes") || !q.at("stashes").is_array())throw std::runtime_error(staleList);
    const auto& expected=q.at("stashes");
    auto current=branchStashes(repo,branch);
    if(current.size()!=expected.size())throw std::runtime_error(staleList);
    for(size_t i=0;i<current.size();++i) {
        const auto& row=expected.at(i);
        if(!row.contains("sha") || row.at("sha")!=current.at(i).at("sha"))throw std::runtime_error(staleList);
    }
    return current;
}
size_t stashPosition(const Json& value,size_t limit) {
    if(!value.is_number_integer() || value.get<uint64_t>()>=limit)
        throw std::runtime_error("搁置位置无效，请刷新后重试");
    return value.get<size_t>();
}
Json selected(git_repository* repo,const std::string& branch,const Json& q) {
    if(q.contains("stashes") || q.contains("stashPosition")) {
        auto entries=checkedStashes(repo,branch,q);
        if(!q.contains("stashPosition") || !q.contains("stash"))throw std::runtime_error(staleList);
        const auto& row=entries.at(stashPosition(q.at("stashPosition"),entries.size()));
        if(row.at("sha")!=q.at("stash"))throw std::runtime_error(staleList);
        return row;
    }
    auto entries=branchStashes(repo,branch);
    for(const auto& entry:entries)if(entry.at("sha")==q.at("stash"))return entry;
    throw std::runtime_error(staleList);
}
void parentTree(Tree& tree,git_commit* stash,unsigned n) {
    Commit parent;
    check(git_commit_parent(parent.out(),stash,n),"搁置记录缺少对应的版本");
    check(git_commit_tree(tree.out(),parent));
}
// libgit2 may check out untracked files and a conflicted index before
// stash_apply returns. Check both saved layers against the clean HEAD first.
Json checkRestore(git_repository* repo,const std::string& sha,const Json& version) {
    BlockedFiles blocked;
    bool conflicts=false,occupied=false;
    git_oid id{};
    check(git_oid_fromstr(&id,sha.c_str()));
    Commit saved,head;
    check(git_commit_lookup(saved.out(),repo,&id));
    Ref ref;
    check(git_repository_head(ref.out(),repo));
    if(version.at("branch")!=git_reference_shorthand(ref) || version.at("head")!=oid(git_reference_target(ref)))
        throw std::runtime_error("当前分支已变化，请刷新后再试");
    check(git_commit_lookup(head.out(),repo,git_reference_target(ref)));
    Tree base,current,staged,work;
    check(git_commit_tree(current.out(),head));
    parentTree(base,saved,0);
    if(!git_oid_equal(git_tree_id(base),git_tree_id(current))) {
        parentTree(staged,saved,1);
        check(git_commit_tree(work.out(),saved));
        for(auto layer:{staged.ptr,work.ptr}) {
            Handle<git_index,git_index_free> preview;
            check(git_merge_trees(preview.out(),repo,base,current,layer,nullptr),"无法预检搁置记录");
            if(!git_index_has_conflicts(preview))continue;
            conflicts=true;
            // Each conflicted stage carries a path. Keep all sides of a
            // rename, but list a file only once across the two saved layers.
            for(size_t i=0;i<git_index_entrycount(preview);++i) {
                auto entry=git_index_get_byindex(preview,i);
                if(!entry)throw std::runtime_error("无法核对搁置冲突，未写入文件。");
                if(git_index_entry_stage(entry))blocked.add(entry->path);
            }
        }
    }
    if(git_commit_parentcount(saved)>2) {
        Tree extra;
        parentTree(extra,saved,2);
        Handle<git_diff,git_diff_free> files;
        check(git_diff_tree_to_tree(files.out(),repo,nullptr,extra,nullptr));
        for(size_t i=0;i<git_diff_num_deltas(files);++i) {
            auto path=git_diff_get_delta(files,i)->new_file.path;
            unsigned status=0;
            int rc=git_status_file(&status,repo,path);
            if(rc==GIT_ENOTFOUND)continue;
            if(rc!=GIT_EAMBIGUOUS)check(rc,"无法核对同名文件，未写入文件。已保留搁置记录。");
            occupied=true;
            blocked.add(path);
        }
    }
    if(!conflicts && !occupied)return nullptr;
    auto reason=conflicts?(occupied?"当前提交与搁置内容冲突，另有同名文件。":"当前提交与搁置内容冲突，请先核对差异。"):
        "本地已有同名文件，请先移走或重命名。";
    Json result={{"stash",sha},{"error",std::string(reason)+"未写入工作区，已保留搁置记录。"}};
    blocked.describe(result);
    return result;
}
void removeEntry(git_transaction* tx,git_repository* repo,size_t pos,const std::string& expected) {
    // The reference stays locked from the ID check through application and removal.
    Reflog log;
    check(git_reflog_read(log.out(),repo,stashRef));
    auto count=git_reflog_entrycount(log);
    if(pos>=count || oid(git_reflog_entry_id_new(git_reflog_entry_byindex(log,pos)))!=expected)
        throw std::runtime_error("搁置记录已变化");
    check(git_reflog_drop(log,pos,1));
    check(git_transaction_set_reflog(tx,stashRef,log));
    if(count==1)check(git_transaction_remove(tx,stashRef));
    else if(!pos) {
        const auto* top=git_reflog_entry_byindex(log,0);
        check(git_transaction_set_target(tx,stashRef,git_reflog_entry_id_new(top),nullptr,nullptr));
    }
    check(git_transaction_commit(tx),"无法更新搁置列表，请检查仓库权限");
}
}
Json branchStashes(git_repository* repo,const std::string& branch) {
    Entries list{"On "+branch+": "+marker(branch)};
    check(git_stash_foreach(repo,Entries::visit,&list),"无法读取搁置记录");
    return std::move(list.rows);
}
std::string stashAll(git_repository* repo,const std::string& branch) {
    // libgit2 stash has no LFS clean filter. It would otherwise store the
    // full original as a Git blob even for an unchanged hydrated file.
    git_status_options opts=GIT_STATUS_OPTIONS_INIT;
    opts.flags=GIT_STATUS_OPT_INCLUDE_UNTRACKED|GIT_STATUS_OPT_RECURSE_UNTRACKED_DIRS;
    Handle<git_status_list,git_status_list_free> status;
    check(git_status_list_new(status.out(),repo,&opts));
    for(size_t i=0;i<git_status_list_entrycount(status);++i) {
        auto delta=git_status_byindex(status,i)->index_to_workdir;
        if(!delta || !lfsFilter(repo,delta->new_file.path,false))continue;
        Json info=Json::object();
        inspectSize(info,repo,delta,false);
        if(info.value("lfsRaw",false))throw std::runtime_error("工作区有 Git LFS 原件，请使用支持 Git LFS 的工具搁置");
    }
    Handle<git_signature,git_signature_free> signature;
    if(git_signature_default(signature.out(),repo)<0)
        check(git_signature_now(signature.out(),"MyGitHub","local@mygithub.invalid"));
    git_oid id{};
    check(git_stash_save(&id,repo,signature,marker(branch).c_str(),GIT_STASH_INCLUDE_UNTRACKED),
        "无法搁置，可能没有可保存的变更。请检查工作区和搁置列表");
    return oid(&id);
}
namespace {
// Catalog rows and the file picker must share the exact same three diffs,
// including rename detection. Only a preview request renders a selected file.
Json stashRecord(git_repository* repo,const Json& entry,const Json* preview=nullptr,
                 ImageDiff* images=nullptr,DiffContext* context=nullptr) {
    git_oid id{};
    check(git_oid_fromstr(&id,entry.at("sha").get_ref<const std::string&>().c_str()));
    Commit saved;
    check(git_commit_lookup(saved.out(),repo,&id));
    Tree base,staged,work,extra;
    parentTree(base,saved,0);parentTree(staged,saved,1);
    check(git_commit_tree(work.out(),saved));
    if(git_commit_parentcount(saved)>2)parentTree(extra,saved,2);
    Json files=Json::array();
    std::string text;
    Json module,binary;
    auto selectedFile=preview?preview->value("fileIndex",0u):0u;
    bool ignoreWhitespace=preview && preview->value("ignoreWhitespace",false);
    auto append=[&](git_tree* from,git_tree* to,const char* group) {
        Handle<git_diff,git_diff_free> diff;
        git_diff_options opts=GIT_DIFF_OPTIONS_INIT;
        opts.max_size=textDiffLimit;
        if(ignoreWhitespace)opts.flags|=GIT_DIFF_IGNORE_WHITESPACE;
        check(previewTreeDiff(diff.out(),repo,from,to,opts));
        auto count=git_diff_num_deltas(diff);
        if(!preview && count>10000-files.size())
            throw std::runtime_error("单条搁置记录超过一万项文件变更，请在搁置预览中单独查看");
        for(size_t i=0;i<count;++i) {
            auto d=git_diff_get_delta(diff,i);
            files.push_back(previewFile(d));
            files.back()["group"]=group;
            if(!preview || files.size()-1!=selectedFile)continue;
            text=unchangedFileNote(d);
            if(gitlink(d))text=moduleText(module=moduleDiff(repo,d,false));
            else if(text.empty() && !readImageDiff(images,repo,d,false)) {
                Handle<git_patch,git_patch_free> patch;
                check(git_patch_from_diff(patch.out(),diff,i));
                if(!patch.ptr || (git_patch_get_delta(patch)->flags&GIT_DIFF_FLAG_BINARY))
                    text=binaryPreview(binary,repo,d);
                else if(ignoreWhitespace && !git_patch_num_hunks(patch) &&
                        (d->status==GIT_DELTA_RENAMED || d->status==GIT_DELTA_COPIED) &&
                        d->new_file.mode==d->old_file.mode)text="隐藏空白变更后没有可显示的差异";
                else if(git_patch_size(patch,1,1,1)>256*1024)text="差异超过 256 KiB，已跳过预览";
                else {
                    git_buf buf=GIT_BUF_INIT;
                    auto rc=git_patch_to_buf(&buf,patch);
                    if(!rc && buf.ptr)text.assign(buf.ptr,buf.size);
                    git_buf_dispose(&buf);check(rc);
                    if(context)readDiffContext(*context,repo,patch,true);
                }
            }
        }
    };
    append(base,staged,"已暂存");append(staged,work,"工作区");
    if(extra.ptr)append(nullptr,extra,"未跟踪");
    if(!preview)return {{"sha",entry.at("sha")},{"time",git_commit_time(saved)},{"files",std::move(files)}};
    if(selectedFile>=files.size())throw std::runtime_error("该搁置记录没有可显示的文件");
    if(text.empty() && ignoreWhitespace && (!images || (images->before.empty() && images->after.empty())))
        text="隐藏空白变更后没有可显示的差异";
    Json result={{"files",std::move(files)},{"text",std::move(text)},{"time",git_commit_time(saved)}};
    if(binary.is_object())result["binary"]=std::move(binary);
    if(module.is_object())result["module"]=std::move(module);
    return result;
}
}
Json stashCatalog(git_repository* repo,const std::string& branch,const Json& q) {
    auto current=checkedStashes(repo,branch,q);
    size_t offset=q.contains("offset")?stashPosition(q.at("offset"),current.size()+1):0;
    Json entries=Json::array();
    while(offset<current.size() && entries.size()<20)
        entries.push_back(stashRecord(repo,current.at(offset++)));
    return {{"entries",std::move(entries)},{"next",offset<current.size()?Json(offset):Json(nullptr)}};
}
Json stashPreview(git_repository* repo,const std::string& branch,const Json& q,ImageDiff* images,DiffContext* context) {
    auto result=stashRecord(repo,selected(repo,branch,q),&q,images,context);
    if(q.contains("stashPosition")) {
        result["stashPosition"]=q.at("stashPosition");
        result["fileIndex"]=q.value("fileIndex",0u);
    }
    return result;
}
Json consumeStash(git_repository* repo,const std::string& branch,const Json& q,bool restore) {
    Handle<git_transaction,git_transaction_free> tx;
    check(git_transaction_new(tx.out(),repo));
    check(git_transaction_lock_ref(tx,stashRef),"其他 Git 程序正在修改搁置列表");
    auto entry=selected(repo,branch,q);
    auto pos=entry.at("index").get<size_t>();
    if(restore) {
        check(git_transaction_lock_ref(tx,"HEAD"),"无法锁定 HEAD，请稍后重试");
        auto ref="refs/heads/"+branch;
        check(git_transaction_lock_ref(tx,ref.c_str()),"当前分支正在被其他程序使用");
        auto stopped=checkRestore(repo,entry.at("sha").get_ref<const std::string&>(),q.at("version"));
        if(!stopped.is_null())return stopped;
        git_stash_apply_options opts=GIT_STASH_APPLY_OPTIONS_INIT;
        opts.flags=GIT_STASH_APPLY_REINSTATE_INDEX;
        opts.checkout_options.checkout_strategy=GIT_CHECKOUT_SAFE|GIT_CHECKOUT_DONT_OVERWRITE_IGNORED;
        check(git_stash_apply(repo,pos,&opts),"恢复遇到冲突或写入失败，搁置记录已保留，请检查工作区");
        Handle<git_index,git_index_free> index;
        check(git_repository_index(index.out(),repo));
        check(git_index_read(index,1));
        if(git_index_has_conflicts(index))throw std::runtime_error("恢复产生冲突，搁置记录已保留，请检查工作区");
    } else if(!q.value("confirmed",false))throw std::runtime_error("请先确认丢弃所选搁置记录");
    try {removeEntry(tx,repo,pos,entry.at("sha").get<std::string>());}
    catch(const std::runtime_error&) {
        if(restore)return {{"warning","文件已恢复，但搁置列表未能更新。请刷新核对，勿重复恢复"}};
        throw;
    }
    return Json::object();
}
}
