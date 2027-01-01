#include "branch_start.hpp"
#include "new_repository.hpp"
#include "repository_identity.hpp"
#include "repository_origin.hpp"
#include "git_handles.hpp"
#include "ignore.hpp"
#include "discard.hpp"
#include "git_http.hpp"
#include "local.hpp"
#include "worktrees.hpp"
#include "lines.hpp"
#include "large_files.hpp"
#include "stash.hpp"
#include "merge.hpp"
#include "pull_preview.hpp"
#include "preview_files.hpp"
#include "history.hpp"
#include "tags.hpp"
#include "image_diff.hpp"
#include "diff_context.hpp"
#include "checkout_endings.hpp"
#include "checkout_conflicts.hpp"
#include <git2.h>
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <memory>
#include <map>
#include <set>
#include <stdexcept>
#include <string_view>

namespace mygh {
namespace {
struct Git {
    Git(){if(git_libgit2_init()<0)throw std::runtime_error("Git 初始化失败");}
    ~Git(){git_libgit2_shutdown();}
};
using namespace gitdetail;
struct Patch {
    std::string text;
    std::vector<int> keys;
    static int append(const git_diff_delta*,const git_diff_hunk*,const git_diff_line* line,void* data) {
        auto& patch=*static_cast<Patch*>(data);
        auto& s=patch.text;
        if(s.size()+line->content_len>256*1024)return -1;
        try {
            if(line->origin=='+')patch.keys.push_back(line->new_lineno);
            if(line->origin=='-')patch.keys.push_back(-line->old_lineno);
            if(line->origin=='+' || line->origin=='-' || line->origin==' ')s+=line->origin;
            s.append(line->content,line->content_len);
            return 0;
        } catch(...){return -1;}
    }
};
// Read the unfiltered changeset once per selection. A large or unavailable
// sibling blob must never prevent opening the selected file.
void commitTotals(git_repository* repo,git_tree* previous,git_tree* tree,git_diff* diff,Json& metadata) {
    metadata["totals"]=nullptr;
    Handle<git_diff,git_diff_free> original;
    if(!diff) {
        git_diff_options options=GIT_DIFF_OPTIONS_INIT;
        options.max_size=textDiffLimit;
        if(previewTreeDiff(original.out(),repo,previous,tree,options)<0)return;
        diff=original;
    }
    auto count=git_diff_num_deltas(diff);
    if(count>512)return;
    Handle<git_odb,git_odb_free> odb;
    if(git_repository_odb(odb.out(),repo)<0)return;
    size_t budget=32*1024*1024;
    for(size_t i=0;i<count;++i) {
        auto delta=git_diff_get_delta(diff,i);
        for(auto file:{&delta->old_file,&delta->new_file}) {
            if(git_oid_is_zero(&file->id))continue;
            size_t bytes=0;
            git_object_t type{};
            if(file->mode==GIT_FILEMODE_COMMIT ||
               git_odb_read_header(&bytes,&type,odb,&file->id)<0 ||
               type!=GIT_OBJECT_BLOB || bytes>textDiffLimit || bytes>budget)return;
            budget-=bytes;
        }
    }
    Handle<git_diff_stats,git_diff_stats_free> stats;
    if(git_diff_get_stats(stats.out(),diff)<0)return;
    metadata["totals"]={{"added",git_diff_stats_insertions(stats)},{"removed",git_diff_stats_deletions(stats)}};
}
void pathDiff(git_diff** diff,git_repository* repo,git_tree* base,git_index* index,
              git_diff_options options,const std::string& path,bool staged) {
    if(path.empty() || path.find('\0')!=path.npos)throw std::runtime_error("文件路径无效");
    auto file=const_cast<char*>(path.c_str());
    options.flags|=GIT_DIFF_DISABLE_PATHSPEC_MATCH | GIT_DIFF_INCLUDE_UNTRACKED |
        GIT_DIFF_RECURSE_UNTRACKED_DIRS | GIT_DIFF_SHOW_UNTRACKED_CONTENT;
    options.pathspec={&file,1};
    if(staged)check(git_diff_tree_to_index(diff,repo,base,index,&options));
    else {
        options.ignore_submodules=GIT_SUBMODULE_IGNORE_NONE;
        check(git_diff_index_to_workdir(diff,repo,index,&options));
    }
}
std::string patch(git_repository* repo,git_tree* base,git_index* index,const Json& q,Json& metadata,
                  LineEdit* edit=nullptr,bool reverse=false,ImageDiff* images=nullptr,const std::string& ancestor={},DiffContext* context=nullptr) {
    git_diff_options options=GIT_DIFF_OPTIONS_INIT;
    options.max_size=textDiffLimit;
    const bool filtered=q.value("ignoreWhitespace",false);
    if(filtered) {
        if(edit || q.value("op","")!="diff")throw std::runtime_error("请先显示空白变更，再按行或按块操作");
        options.flags|=GIT_DIFF_IGNORE_WHITESPACE;
    }
    Handle<git_diff,git_diff_free> diff;
    Tree previous,tree;
    Commit commit,parent;
    auto path=q.value("path","");
    if((edit || q.value("op","")=="applyHunk") && (q.contains("sha") || path.find('\0')!=std::string::npos))
        throw std::runtime_error("仅支持工作区或暂存区中的文件");
    if(q.contains("sha")) {
        git_oid id{};
        check(git_oid_fromstr(&id,q.at("sha").get_ref<const std::string&>().c_str()));
        check(git_commit_lookup(commit.out(),repo,&id));
        bool range=q.contains("range");
        if(range && (!ancestor.empty() || !q.contains("fileIndex") || q.value("op","")!="diff"))
            throw std::runtime_error("提交范围仅用于历史预览");
        if(q.contains("fileIndex") && ancestor.empty() && !range) {
            auto raw=git_commit_message_raw(commit);
            auto author=git_commit_author(commit);
            std::string_view message=raw?raw:"";
            constexpr size_t limit=256*1024;
            auto length=message.size();
            if(length>limit) {
                length=limit;
                while(length && (static_cast<unsigned char>(message[length])&0xc0)==0x80)--length;
            }
            metadata["message"]=std::string(message.substr(0,length));
            metadata["truncatedMessage"]=length<message.size();
            metadata["email"]=author->email;
        }
        if(!ancestor.empty()) {
            git_oid from{};
            check(git_oid_fromstr(&from,ancestor.c_str()));
            check(git_commit_lookup(parent.out(),repo,&from));
            check(git_commit_tree(previous.out(),parent));
        } else if(range) {
            historyRange(repo,commit,previous.out(),q,metadata);
        } else if(git_commit_parentcount(commit)) {
            check(git_commit_parent(parent.out(),commit,0));
            check(git_commit_tree(previous.out(),parent));
        }
        check(git_commit_tree(tree.out(),commit));
        if(q.contains("fileIndex"))check(previewTreeDiff(diff.out(),repo,previous,tree,options));
        else check(git_diff_tree_to_tree(diff.out(),repo,previous,tree,&options));
    } else {
        pathDiff(diff.out(),repo,base,index,options,path,q.value("staged",false));
    }
    Patch result;
    int rc=0;
    if(q.contains("sha") && q.contains("fileIndex")) {
        auto count=git_diff_num_deltas(diff);
        auto files=Json::array();
        for(size_t i=0;i<count;++i) {
            auto delta=git_diff_get_delta(diff,i);
            files.push_back(previewFile(delta));
        }
        metadata["files"]=std::move(files);
        if(q.value("includeTotals",false))
            commitTotals(repo,previous,tree,filtered?nullptr:diff.ptr,metadata);
        if(!count && q.contains("range"))return "选中范围没有净文件变更";
        if(!count)return ancestor.empty()?"此提交没有文件变更":"两个分支之间没有文件差异";
        auto i=q.at("fileIndex").get<size_t>();
        if(i>=count)throw std::runtime_error("文件不存在");
        auto delta=git_diff_get_delta(diff,i);
        if(gitlink(delta))return moduleText(metadata["module"]=moduleDiff(repo,delta,false));
        if(auto note=unchangedFileNote(delta);!note.empty()) {
            metadata["added"]=0;metadata["removed"]=0;
            return note;
        }
        if(readImageDiff(images,repo,delta,false))return {};
        Handle<git_patch,git_patch_free> item;
        check(git_patch_from_diff(item.out(),diff,i));
        if(!item.ptr || (git_patch_get_delta(item)->flags&GIT_DIFF_FLAG_BINARY))
            return binaryPreview(metadata["binary"],repo,delta);
        size_t added=0,removed=0;
        check(git_patch_line_stats(nullptr,&added,&removed,item));
        metadata["added"]=added;metadata["removed"]=removed;
        if(filtered && !git_patch_num_hunks(item) &&
           (delta->status==GIT_DELTA_RENAMED || delta->status==GIT_DELTA_COPIED) &&
           delta->new_file.mode==delta->old_file.mode)return "隐藏空白变更后没有可显示的差异";
        rc=git_patch_print(item,Patch::append,&result);
        // Only identify regular files in the two actual trees used by Git.
        // A worktree path or a branch name cannot identify a historical line.
        if(!rc && !q.contains("range") && git_patch_num_hunks(item)) {
            auto regular=[](const git_diff_file& file) {
                return file.mode==GIT_FILEMODE_BLOB || file.mode==GIT_FILEMODE_BLOB_EXECUTABLE;
            };
            Json source={{"tip",oid(git_commit_id(commit))},{"path",delta->new_file.path},
                         {"after",regular(delta->new_file)}};
            if(parent.ptr && regular(delta->old_file)) {
                source["base"]=oid(git_commit_id(parent));
                source["oldPath"]=delta->old_file.path;
            }
            metadata["lineSource"]=std::move(source);
        }
        if(!rc && context)readDiffContext(*context,repo,item,true);
    } else if(!q.contains("sha") && git_diff_num_deltas(diff)==1) {
        auto delta=git_diff_get_delta(diff,0);
        if(gitlink(delta)) {
            if(edit || q.value("op","")!="diff")throw std::runtime_error("子模块只能按整个提交操作");
            return moduleText(metadata["module"]=moduleDiff(repo,delta,!q.value("staged",false)));
        }
        bool managed=lfsFilter(repo,path.c_str(),q.value("staged",false));
        if(managed && (edit || q.value("op","")!="diff"))
            throw std::runtime_error("Git LFS 文件不支持按行或按块操作");
        if(readImageDiff(images,repo,delta,!q.value("staged",false)))return {};
        Handle<git_patch,git_patch_free> item;
        check(git_patch_from_diff(item.out(),diff,0));
        if(!item.ptr || (git_patch_get_delta(item)->flags&GIT_DIFF_FLAG_BINARY)) {
            if(edit || q.value("op","")!="diff")throw std::runtime_error("此文件无法按行或按块处理");
            return binaryPreview(metadata["binary"],repo,delta,!q.value("staged",false));
        }
        rc=git_patch_print(item,Patch::append,&result);
        if(!rc && !managed && !edit && q.value("op","")=="diff" && !q.value("staged",false)) {
            auto forecast=checkoutEndings(repo,git_patch_get_delta(item));
            if(!forecast.is_null())metadata["checkoutEndings"]=std::move(forecast);
        }
        if(!rc && context)readDiffContext(*context,repo,item,filtered || q.value("staged",false));
        if(!managed && !filtered && rc==0 && !result.keys.empty() && selectableLines(item,path)) {
            metadata["lineKeys"]=result.keys;
            if(git_patch_get_delta(item)->status==GIT_DELTA_MODIFIED)
                metadata["hunks"]=git_patch_num_hunks(item);
            if(edit) {
                if(result.text!=q.at("preview").get_ref<const std::string&>())
                    throw std::runtime_error("差异已变化，请刷新后重新选择行");
                *edit=selectedLines(repo,item,q.at("lines"),reverse);
                return {};
            }
        }
    } else rc=git_diff_print(diff,GIT_DIFF_FORMAT_PATCH,Patch::append,&result);
    if(edit)throw std::runtime_error("当前差异无法按行处理，请刷新后重选");
    if(q.value("op","")=="applyHunk") {
        int selected=q.at("hunk").get<int>();
        if(selected<0 || selected>=metadata.value("hunks",0) || result.text!=q.at("preview").get_ref<const std::string&>())
            throw std::runtime_error("差异已变化或无法分块，请刷新后重新选择");
        Handle<git_diff,git_diff_free> frozen;
        if(q.value("staged",false)) {
            options.flags|=GIT_DIFF_REVERSE;
            pathDiff(frozen.out(),repo,base,index,options,path,true);
        } else {
            // Freeze the validated preview so edits during application cannot change the selected hunk.
            check(git_diff_from_buffer(frozen.out(),result.text.data(),result.text.size()),"无法解析差异，请使用整文件暂存");
        }
        auto delta=git_diff_get_delta(frozen,0);
        if(git_diff_num_deltas(frozen)!=1 || !delta || delta->status!=GIT_DELTA_MODIFIED ||
           path!=delta->old_file.path || path!=delta->new_file.path)
            throw std::runtime_error("文件路径或修改类型不支持分块");
        Handle<git_patch,git_patch_free> item;
        check(git_patch_from_diff(item.out(),frozen,0));
        if(!item.ptr || git_patch_num_hunks(item)!=metadata.at("hunks").get<size_t>())
            throw std::runtime_error("差异块已改变，请刷新后重新选择");
        git_apply_options apply=GIT_APPLY_OPTIONS_INIT;
        apply.payload=&selected;
        apply.hunk_cb=[](const git_diff_hunk*,void* payload){return (*static_cast<int*>(payload))--==0?0:1;};
        check(git_apply(repo,frozen,GIT_APPLY_LOCATION_INDEX,&apply),"无法应用所选差异块，请刷新后重试");
    }
    if(rc<0) {
        if(result.text.empty())return "文件过大或无法预览";
        result.text+="\n… 差异预览已截断";
    }
    if(filtered && result.text.empty())return "隐藏空白变更后没有可显示的差异";
    return result.text.empty()?"没有可显示的差异":result.text;
}
// The checkboxes describe a prospective tree. Start at HEAD, then copy only
// selected entries. Excluded index entries and partially staged blobs survive.
bool selectionTree(git_oid& id,git_repository* repo,git_tree* base,git_index* index,const Json& files) {
    Handle<git_index,git_index_free> tree;
    check(git_index_new(tree.out()));
    if(base)check(git_index_read_tree(tree,base));
    std::map<std::string,const Json*> wanted;
    for(const auto& file:files) {
        auto path=file.at("path").get<std::string>();
        if(!wanted.emplace(path,&file).second)
            throw std::runtime_error("同一文件只能选择一个版本");
    }
    if(wanted.empty())throw std::runtime_error("请勾选要提交的文件");
    git_status_options options=GIT_STATUS_OPTIONS_INIT;
    options.flags=GIT_STATUS_OPT_INCLUDE_UNTRACKED|GIT_STATUS_OPT_RECURSE_UNTRACKED_DIRS;
    Handle<git_status_list,git_status_list_free> list;
    check(git_status_list_new(list.out(),repo,&options));
    bool update=false;
    for(size_t i=0;i<git_status_list_entrycount(list);++i) {
        auto entry=git_status_byindex(list,i);
        auto delta=entry->head_to_index?entry->head_to_index:entry->index_to_workdir;
        if(!delta)continue;
        auto found=wanted.find(delta->new_file.path);
        if(found==wanted.end())continue;
        const auto& path=found->first;
        const auto& file=*found->second;
        bool staged=file.at("staged").get<bool>();
        if(staged!=(entry->head_to_index!=nullptr))
            throw std::runtime_error("文件状态已变化，或有部分已暂存。请刷新并核对暂存版本");
        checkFileWrite(repo,delta,staged,&file);
        if(file.contains("lines")) {
            LineEdit edit;
            Json metadata=Json::object();
            patch(repo,base,index,file,metadata,&edit);
            edit.put(tree,path);
            // Committing part of a staged file leaves the original staged
            // blob in the index, including any edits absent from disk.
            if(!staged){edit.put(index,path);update=true;}
            wanted.erase(found);
            continue;
        }
        if(!staged) {
            if(file.contains("moduleHead") && (!gitlink(delta) || delta->status==GIT_DELTA_DELETED))
                throw std::runtime_error("子模块已移除或替换，请刷新后再提交");
            if(delta->status==GIT_DELTA_DELETED)check(git_index_remove_bypath(index,path.c_str()));
            else if(gitlink(delta))stageModule(repo,index,delta,file);
            else check(git_index_add_bypath(index,path.c_str()),"无法读取选中的文件");
            update=true;
        }
        if(auto item=git_index_get_bypath(index,path.c_str(),0))check(git_index_add(tree,item));
        else check(git_index_remove_bypath(tree,path.c_str()));
        wanted.erase(found);
    }
    if(!wanted.empty())throw std::runtime_error("所选变更已失效，请刷新再提交");
    check(git_index_write_tree_to(&id,tree,repo));
    return update;
}
void ensureGit(){static Git runtime;}
std::string defaultBranch(git_repository* repo) {
    Ref ref;
    int rc=git_reference_lookup(ref.out(),repo,"refs/remotes/origin/HEAD");
    if(rc==GIT_ENOTFOUND)return {};
    check(rc,"无法判断 origin 默认分支");
    auto to=git_reference_symbolic_target(ref);
    const std::string prefix="refs/remotes/origin/";
    return to && std::string_view(to).starts_with(prefix)?std::string(to+prefix.size()):"";
}
// Optional presentation data. Missing logs, deleted branches and unavailable
// commit objects must not prevent reading the worktree or switching branches.
void branchActivity(git_repository* repo,const std::set<std::string>& names,Json& result) {
    auto fallback=result.value("defaultBranch","");
    if(fallback.empty()) {
        Handle<git_config,git_config_free> config;
        const char* preferred=nullptr;
        if(!git_repository_config_snapshot(config.out(),repo) &&
           !git_config_get_string(&preferred,config,"init.defaultbranch") && preferred && names.contains(preferred))
            fallback=preferred;
    }
    if(fallback.empty())for(auto name:{"main","master"})if(names.contains(name)){fallback=name;break;}
    result["displayDefault"]=fallback;
    auto& recent=result["recentBranches"]=Json::array();
    Handle<git_reflog,git_reflog_free> log;
    if(git_reference_has_log(repo,"HEAD")==1 && git_reflog_read(log.out(),repo,"HEAD")==0) {
        std::set<std::string> seen{fallback};
        auto remember=[&](std::string_view ref) {
            if(ref.starts_with("refs/heads/"))ref.remove_prefix(11);
            std::string branch(ref);
            if(recent.size()<5 && names.contains(branch) && seen.insert(branch).second)
                recent.push_back(branch);
        };
        const auto& version=result.at("version");
        auto lookingFor=version.value("detached",false)?version.value("head",""):std::string();
        for(size_t i=0;i<std::min<size_t>(git_reflog_entrycount(log),2500) && recent.size()<5;++i) {
            auto entry=git_reflog_entry_byindex(log,i);
            auto message=git_reflog_entry_message(entry);
            if(!message)continue;
            std::string_view note=message;
            bool rename=note.starts_with("Branch: renamed ") || note.starts_with("branch: renamed ");
            if(!rename && !note.starts_with("checkout: moving from "))continue;
            auto sep=note.rfind(" to ");
            if(sep==note.npos)continue;
            // Follow only consecutive checkouts ending at this detached tip.
            // A missing reflog is fine: the normal branch picker stays available.
            constexpr std::string_view prefix="checkout: moving from ";
            if(!lookingFor.empty() && !rename && sep>prefix.size() &&
               oid(git_reflog_entry_id_new(entry))==lookingFor) {
                std::string from(note.substr(prefix.size(),sep-prefix.size()));
                if(from.starts_with("refs/heads/"))from.erase(0,11);
                if(names.contains(from)) {
                    result["returnBranch"]=from;
                    lookingFor.clear();
                } else lookingFor=from==oid(git_reflog_entry_id_old(entry))?from:std::string();
            }
            if(rename && sep>16) {
                auto old=note.substr(16,sep-16);
                if(old.starts_with("refs/heads/"))old.remove_prefix(11);
                seen.emplace(old);
            }
            remember(note.substr(sep+4));
            // A newly created or truncated HEAD log can contain only the
            // departure from a branch. The destination is always more recent.
            if(!rename && sep>prefix.size())remember(note.substr(prefix.size(),sep-prefix.size()));
        }
    }
    auto& dates=result["tipDates"]=Json::object();
    auto read=[&](const std::string& key) {
        if(dates.size()>=256 || dates.contains(key))return;
        git_oid id{};Commit commit;
        if(git_oid_fromstr(&id,key.c_str())==0 && !git_commit_lookup(commit.out(),repo,&id))
            if(auto author=git_commit_author(commit))dates[key]=author->when.time;
    };
    for(const auto& id:result.at("branchTips"))read(id.get_ref<const std::string&>());
    for(const auto& ref:result.at("remoteBranches"))read(ref.at("tip").get_ref<const std::string&>());
}
// FETCH_HEAD belongs to the checkout, including linked worktrees. Only use
// metadata for display. The file can contain private URLs from other tools.
void readFetchTime(git_repository* repo,Json& result) {
    namespace fs=std::filesystem;
    auto dir=git_repository_path(repo);
    if(!dir)return;
    auto file=fs::u8path(dir)/"FETCH_HEAD";
    std::error_code ec;
    if(!fs::is_regular_file(fs::symlink_status(file,ec)) || ec || !fs::file_size(file,ec) || ec)return;
    auto stamp=fs::last_write_time(file,ec);
    if(ec)return;
#ifdef _MSC_VER
    auto time=std::chrono::clock_cast<std::chrono::system_clock>(stamp);
#else
    auto time=std::chrono::file_clock::to_sys(stamp);
#endif
    auto seconds=std::chrono::duration_cast<std::chrono::seconds>(time.time_since_epoch()).count();
    if(seconds>0 && seconds<=32503679999LL)result["lastFetched"]=seconds;
}
void readBranches(git_repository* repo,Json& result,bool activity,bool tipsOnly=false) {
    auto branches=Json::array(),remoteBranches=Json::array(),trackingNames=Json::array(),tips=Json::object();
    std::set<std::string> localNames;
    Json trackingTips=Json::object();
    Handle<git_branch_iterator,git_branch_iterator_free> iter;
    check(git_branch_iterator_new(iter.out(),repo,GIT_BRANCH_LOCAL));
    while(true) {
        Ref item;
        git_branch_t kind;
        int rc=git_branch_next(item.out(),&kind,iter);
        if(rc==GIT_ITEROVER)break;
        check(rc);
        branches.push_back(git_reference_shorthand(item));
        if(auto id=git_reference_target(item))tips[git_reference_shorthand(item)]=oid(id);
        if(!tipsOnly)localNames.emplace(git_reference_shorthand(item));
    }
    Handle<git_branch_iterator,git_branch_iterator_free> tracking;
    check(git_branch_iterator_new(tracking.out(),repo,GIT_BRANCH_REMOTE));
    while(true) {
        Ref item;
        git_branch_t kind;
        int rc=git_branch_next(item.out(),&kind,tracking);
        if(rc==GIT_ITEROVER)break;
        check(rc);
        std::string name=git_reference_shorthand(item);
        if(!name.starts_with("origin/") || !git_reference_target(item) || name=="origin/HEAD")continue;
        if(activity)trackingTips[name]=oid(git_reference_target(item));
        if(tipsOnly)continue;
        trackingNames.push_back(name);
        name.erase(0,7);
        if(!localNames.contains(name))
            remoteBranches.push_back({{"name",name},{"tip",oid(git_reference_target(item))}});
    }
    result["branches"]=std::move(branches);
    result["branchTips"]=std::move(tips);
    if(tipsOnly) {
        result["trackingTips"]=std::move(trackingTips);
        return;
    }
    result["defaultBranch"]=defaultBranch(repo);
    result["trackingNames"]=std::move(trackingNames);
    result["remoteBranches"]=std::move(remoteBranches);
    if(activity) {
        // Derive web targets from the configured upstream, which may have
        // a different name after a local rename. Never infer it from the tip.
        Json upstreams=Json::object();
        Handle<git_config,git_config_free> config;
        if(!git_repository_config_snapshot(config.out(),repo))for(const auto& name:localNames) {
            auto key="branch."+name+".";
            const char *remote=nullptr,*merge=nullptr;
            if(git_config_get_string(&remote,config,(key+"remote").c_str()) || !remote ||
               std::string_view(remote)!="origin" || git_config_get_string(&merge,config,(key+"merge").c_str()) ||
               !merge || !std::string_view(merge).starts_with("refs/heads/"))continue;
            std::string target=merge+11;
            if(trackingTips.contains("origin/"+target) && validBranchName(target))upstreams[name]=target;
        }
        result["originBranches"]=std::move(upstreams);
        result["trackingTips"]=std::move(trackingTips);
        branchActivity(repo,localNames,result);
        readFetchTime(repo,result);
        // A stale linked checkout must never prevent inspection of this one.
        try {result["worktrees"]=worktreeList(repo);}
        catch(const std::exception&) {result["worktrees"]=Json::array();}
    }
}
// Resolve only direct refs in the snapshot. A renamed local branch can
// track origin/HEAD even when another local branch has the default name.
Json defaultUpdateSource(const Json& state) {
    auto name=state.value("displayDefault","");
    if(!validBranchName(name))return nullptr;
    const auto& local=state.at("branchTips");
    const auto& remote=state.at("trackingTips");
    auto key="origin/"+name;
    bool known=!state.value("defaultBranch","").empty();
    std::string tracking;
    if(known)for(const auto& [branch,upstream]:state.at("originBranches").items()) {
        if(upstream!=name || !local.contains(branch))continue;
        if(tracking.empty() || branch==name)tracking=branch;
    }
    bool useRemote=tracking.empty() && !local.contains(name);
    if(useRemote && (!known || !remote.contains(key)))return nullptr;
    auto target=useRemote?key:tracking.empty()?name:tracking;
    return {{"kind",useRemote?"origin":"local"},{"target",target},{"defaultBranch",name},
            {"tracked",!tracking.empty()},{"known",known},{"repo",state.at("origin").value("repo","")},
            {"tip",(useRemote?remote:local).at(target)}};
}
void readIdentity(git_repository* repo,Json& result) {
    result["signingPolicy"]=signingPolicy(repo);
    Handle<git_signature,git_signature_free> signature;
    if(git_signature_default(signature.out(),repo)==0) {
        result["author"]=signature.ptr->name;
        result["email"]=signature.ptr->email;
    }
}
// Count paths, not index/worktree rows. This projection never returns
// filenames, identities or remote URLs to the repository switcher.
Json repositorySummary(git_repository* repo,git_reference* head,const Json& version,size_t count,bool conflicts) {
    auto branch=version.value("branch","");
    auto sha=version.value("head","");
    Json result={{"branch",branch},{"changed",count},{"conflicts",conflicts}};
    if(sha.empty()){result["unborn"]=true;return result;}
    if(version.value("detached",false)){result["detached"]=true;return result;}
    Ref upstream;
    if(!git_branch_upstream(upstream.out(),head)) {
        auto target=git_reference_target(upstream);
        size_t ahead=0,behind=0;
        if(target && !git_graph_ahead_behind(&ahead,&behind,repo,git_reference_target(head),target)) {
            result["upstream"]=git_reference_shorthand(upstream);
            result["ahead"]=ahead;result["behind"]=behind;
        }
        return result;
    }
    // Never substitute origin/<local> for a configured but missing upstream.
    Handle<git_config,git_config_free> config;
    if(git_repository_config_snapshot(config.out(),repo))return result;
    const char* value=nullptr;
    for(auto key:{"remote","merge"})
        if(git_config_get_string(&value,config,("branch."+branch+"."+key).c_str())!=GIT_ENOTFOUND)return result;
    auto origin=originState(repo,branch,sha);
    if(origin.contains("ahead")) {
        result["upstream"]="origin/"+branch;result["inferred"]=true;
        result["ahead"]=origin.at("ahead");result["behind"]=origin.at("behind");
    }
    return result;
}
// Read only the repository metadata while the path field is being edited.
// A subdirectory, a bare repo or a missing linked checkout must never be
// mistaken for an empty directory that can safely be initialized.
Json inspectRepository(const std::string& folder) {
    namespace fs=std::filesystem;
    if(folder.empty() || folder.find('\0')!=folder.npos)throw std::runtime_error("请填写本地路径");
    auto path=fs::u8path(folder);
    if(!path.is_absolute())throw std::runtime_error("请填写完整的本地路径");
    if(!fs::is_directory(path))return {{"kind","unavailable"}};
    Handle<git_repository,git_repository_free> repo;
    auto rc=git_repository_open_ext(repo.out(),folder.c_str(),GIT_REPOSITORY_OPEN_NO_SEARCH,nullptr);
    if(rc==GIT_EOWNER)return {{"kind","unsafe"}};
    if(rc==GIT_ENOTFOUND) {
        if(fs::symlink_status(path/".git").type()!=fs::file_type::not_found)
            return {{"kind","invalid"}};
        git_buf root=GIT_BUF_INIT;
        auto found=git_repository_discover(&root,folder.c_str(),0,nullptr);
        git_buf_dispose(&root);
        if(found==GIT_EOWNER)return {{"kind","unsafe"}};
        if(found==0)return {{"kind","nested"}};
        check(found==GIT_ENOTFOUND?0:found,"无法检查上级仓库");
        return {{"kind","plain"}};
    }
    check(rc,"无法打开仓库，请检查目录和读取权限");
    if(git_repository_is_bare(repo))return {{"kind","bare"}};
    auto work=git_repository_workdir(repo);
    if(!work || !fs::equivalent(path,fs::u8path(work)))return {{"kind","invalid"}};
    return {{"kind","worktree"}};
}
// Only Explorer drops may walk up to a containing worktree. Keep the path
// picker and the checked init operation strict about the submitted root.
Json droppedFolder(const std::string& folder) {
    namespace fs=std::filesystem;
    auto info=inspectRepository(folder);
    auto path=fs::u8path(folder);
    bool nested=info.at("kind")=="nested";
    if(!nested && info.at("kind")!="worktree")return info;
    Handle<git_repository,git_repository_free> repo;
    auto rc=git_repository_open_ext(repo.out(),folder.c_str(),nested?0:GIT_REPOSITORY_OPEN_NO_SEARCH,nullptr);
    if(rc==GIT_EOWNER)return {{"kind","unsafe"}};
    check(rc,"无法读取工作区");
    if(git_repository_is_bare(repo))return {{"kind","bare"}};
    auto work=git_repository_workdir(repo);
    if(!work)return {{"kind","invalid"}};
    // Do not follow core.worktree into an unrelated directory or treat
    // paths inside Git's administrative directory as user working files.
    auto root=fs::u8path(work),admin=fs::u8path(git_repository_path(repo));
    while(!fs::equivalent(path,root)) {
        if(!nested || path==path.root_path() || fs::equivalent(path,admin))return {{"kind","invalid"}};
        path=path.parent_path();
    }
    auto encoded=path.u8string();
    auto target=std::string(encoded.begin(),encoded.end());
    if(nested && inspectRepository(target).at("kind")!="worktree")return {{"kind","invalid"}};
    Json result={{"kind","worktree"},{"root",target},{"origin",originState(repo,"","")}};
#ifdef _WIN32
    result["checkout"]=checkoutReference(target);
#endif
    return result;
}
// Resolve by the row's namespace. A local branch may itself be named origin/foo.
git_oid comparisonTip(git_repository* repo,const Json& q,const Json& version) {
    auto name=q.value("compare","");
    bool remote=q.value("compareRemote",false);
    if(name.empty() || name.find('\0')!=name.npos || (remote && !name.starts_with("origin/")))
        throw std::runtime_error("请选择有效的比较分支");
    Ref target;
    check(git_branch_lookup(target.out(),repo,name.c_str(),remote?GIT_BRANCH_REMOTE:GIT_BRANCH_LOCAL),"比较分支不存在，请刷新仓库");
    auto other=git_reference_target(target);
    if(!other)throw std::runtime_error("无法读取比较分支");
    if(q.at("op")=="branchDetails" || q.contains("expectedCompareHead")) {
        if(version.at("head")=="" || q.value("head","")!=version.value("head","") ||
           q.value("branch","")!=version.value("branch","") ||
           q.value("expectedCompareHead","")!=oid(other))
            throw std::runtime_error("分支已变化，请刷新仓库");
    }
    return *other;
}
std::string previewText(const char* raw) {
    std::string_view value=raw?raw:"";
    constexpr size_t limit=384;
    if(value.size()<=limit)return std::string(value);
    size_t n=limit;
    while(n && (static_cast<unsigned char>(value[n])&0xc0)==0x80)--n;
    return std::string(value.substr(0,n))+"…";
}
Json run(const std::string& folder,const Json& q,ImageDiff* images,DiffContext* context,const CommitSigner* signer,
         const CheckoutProgress* progress) {
    ensureGit();
    auto op=q.value("op","changes");
    if(q.contains("stashRetry") && ((op!="checkout" && op!="checkoutCommit") || q.value("strategy","")!="leave"))
        throw std::runtime_error("搁置确认只适用于原来的检出操作");
    if(op=="checkout" || op=="checkoutCommit" || op=="createBranch")
        reportCheckout(progress,CheckoutPhase::Checking);
    if(q.value("op","")=="inspectRepository" || q.value("op","")=="droppedFolder") {
        try {return q.at("op")=="droppedFolder"?droppedFolder(folder):inspectRepository(folder);}
        catch(const std::filesystem::filesystem_error&) {throw std::runtime_error("无法访问本地目录，请检查路径和权限");}
    }
    if(q.value("op","")=="repositoryDefaults")return repositoryDefaults();
    if(q.value("op","")=="newRepository")return newRepository(folder,q,signer);
    Handle<git_repository,git_repository_free> repo;
    if(q.value("op","")=="init") {
        if(q.value("checked",false) && inspectRepository(folder).value("kind","")!="plain")
            throw std::runtime_error("目录已变化，请重新选择普通文件夹");
        git_repository_init_options options=GIT_REPOSITORY_INIT_OPTIONS_INIT;
        options.flags=GIT_REPOSITORY_INIT_NO_REINIT;
        auto branch=initialBranch(q);
        options.initial_head=branch.c_str();
        check(git_repository_init_ext(repo.out(),folder.c_str(),&options),"无法创建仓库，请检查目录是否已初始化和写权限");
        return Json::object();
    }
    auto opened=git_repository_open_ext(repo.out(),folder.c_str(),GIT_REPOSITORY_OPEN_NO_SEARCH,nullptr);
    if(opened==GIT_ENOTFOUND && q.contains("worktreeTarget"))throw std::runtime_error("工作树已移除，请刷新列表");
    if(opened==GIT_ENOTFOUND)return {{"missing",true}};
    check(opened,"无法读取本地仓库，请检查目录和权限");
    if(git_repository_is_bare(repo))throw std::runtime_error("裸仓库没有工作区");
    if(q.value("op","")=="repositorySummary" || q.value("op","")=="worktreeSource" || q.value("op","")=="repositoryAccount" ||
       q.contains("restoreCheckout") || q.contains("settingsCheckout") || q.contains("worktreeCheckout") ||
       q.contains("branchCheckout")) {
        auto root=git_repository_workdir(repo);
        std::error_code ec;
        if(!root || !std::filesystem::equivalent(std::filesystem::u8path(folder),std::filesystem::u8path(root),ec))
            throw std::runtime_error("请检查本地仓库根目录");
    }
    if(q.contains("worktreeTarget"))checkWorktree(repo,q.at("worktreeTarget"));
    if(q.value("op","")=="rangeCommits")return {{"rows",rangeCommits(repo,q.at("ids"))}};
    if(q.value("op","")=="worktrees")return {{"worktrees",worktreeList(repo)}};
    if(q.value("op","")=="repositoryOrigin" || q.value("op","")=="saveRepositoryOrigin")
        return repositoryOrigin(repo,q);
    if(q.value("op","")=="repositoryIdentity" || q.value("op","")=="saveRepositoryIdentity")
        return repositoryIdentity(repo,q);
    Handle<git_index,git_index_free> index;
    check(git_repository_index(index.out(),repo));
    Ref head;
    Commit tip;
    Tree base;
    bool unborn=git_repository_head_unborn(repo)==1;
    bool detached=git_repository_head_detached(repo)==1;
    std::string branch,sha;
    if(!unborn) {
        check(git_repository_head(head.out(),repo));
        check(git_commit_lookup(tip.out(),repo,git_reference_target(head)));
        check(git_commit_tree(base.out(),tip));
        sha=oid(git_commit_id(tip));
        branch=detached?"HEAD · "+sha.substr(0,8):git_reference_shorthand(head);
    } else {
        check(git_reference_lookup(head.out(),repo,"HEAD"));
        branch=git_reference_symbolic_target(head);
        if(branch.starts_with("refs/heads/"))branch.erase(0,11);
    }
    auto version=Json{{"branch",branch},{"head",sha},{"index",oid(git_index_checksum(index))}};
    if(detached)version["detached"]=true;
    if(op=="worktreeSource" || op=="repositoryAccount") {
        if(unborn && op=="worktreeSource")throw std::runtime_error("请先在来源仓库完成首次提交");
        if(git_index_has_conflicts(index) || git_repository_state(repo)!=GIT_REPOSITORY_STATE_NONE)
            throw std::runtime_error("请先在来源仓库处理冲突或未完成的 Git 操作");
        Json result={{"version",version}};
        readBranches(repo,result,true,true);
        // A profile preview needs the selected checkout's Git settings and
        // branch tips, but never file contents, history or network access.
        if(op=="repositoryAccount") {
            result["origin"]=originState(repo,branch,sha);
            readIdentity(repo,result);
            try {result["worktrees"]=worktreeList(repo);}
            catch(const std::exception&) {result["worktrees"]=Json::array();}
        }
        return result;
    }
    if(op=="syncStatus") {
        Json result={{"version",version},{"origin",originState(repo,branch,sha)}};
        readBranches(repo,result,true);
        result["undo"]=git_repository_state(repo)==GIT_REPOSITORY_STATE_NONE?undoCandidate(repo,tip,index):Json(nullptr);
        return result;
    }
    if(op=="branchDetails") {
        auto other=comparisonTip(repo,q,version);
        Commit commit;
        check(git_commit_lookup(commit.out(),repo,&other),"无法读取分支提交");
        auto author=git_commit_author(commit);
        if(!author)throw std::runtime_error("无法读取提交作者");
        size_t ahead=0,behind=0;
        if(!git_oid_equal(git_commit_id(tip),&other))
            check(git_graph_ahead_behind(&ahead,&behind,repo,git_commit_id(tip),&other));
        return {{"sha",oid(&other)},{"author",previewText(author->name)},{"time",author->when.time},
                {"title",previewText(git_commit_summary(commit))},{"ahead",ahead},{"behind",behind}};
    }
    if(op=="branchCounts") {
        // One bounded batch per visible slice. Count each immutable tip only
        // once, including local and remote refs pointing at the same commit.
        const auto& targets=q.at("tips");
        if(unborn || q.at("head")!=sha || q.at("branch")!=branch)
            throw std::runtime_error("当前分支已变化，请刷新历史记录");
        if(!targets.is_array() || targets.size()>16)throw std::runtime_error("分支计数请求无效");
        Json counts=Json::object();
        for(const auto& item:targets) {
            auto key=item.get<std::string>();
            git_oid other{};
            if(key.size()!=GIT_OID_HEXSZ || git_oid_fromstrn(&other,key.data(),key.size())<0)
                throw std::runtime_error("分支提交 ID 无效");
            if(counts.contains(key))continue;
            size_t ahead=0,behind=0;
            // A pruned object should not hide valid counts for the other rows.
            if(key!=sha && git_graph_ahead_behind(&ahead,&behind,repo,git_commit_id(tip),&other)<0)counts[key]=nullptr;
            else counts[key]={{"ahead",ahead},{"behind",behind}};
        }
        return {{"counts",std::move(counts)}};
    }
    if(op=="pullPreview" || op=="syncPreview") {
        auto result=pullRange(repo,tip,version,q);
        if(q.value("verifyOnly",false))return result;
        Json view={{"op","diff"},{"sha",result.at("sha")},{"fileIndex",q.value("fileIndex",0)},
            {"includeTotals",q.value("summary",true)},{"ignoreWhitespace",q.value("ignoreWhitespace",false)}};
        result["text"]=patch(repo,base,index,view,result,nullptr,false,images,result.value("common",""),context);
        return result;
    }
    if(op=="stashCatalog" || ((op=="stashPreview" || op=="restoreStash" || op=="dropStash") &&
       (q.contains("stashes") || q.contains("stashPosition")))) {
        if(unborn || detached || branch.empty() || !git_reference_is_branch(head))
            throw std::runtime_error("请先切换到已有提交的本地分支，再查看搁置列表");
        if(!q.contains("version") || q.at("version")!=version)
            throw std::runtime_error("分支或暂存区已变化，请刷新后重新查看搁置列表");
        if(op=="stashCatalog")return stashCatalog(repo,branch,q);
    }
    if(op=="stashPreview")return stashPreview(repo,branch,q,images,context);
    if(op=="tagDetails")return tagDetails(repo,q);
#ifdef _WIN32
    if(op=="externalRebaseQueue" || op=="externalPickQueue" || op=="abortMergePreview" || op=="abortMerge" ||
       op=="mergeFilePreview" || op=="resolveMergeFile" || op=="finishMerge" ||
       (op=="diff" && q.value("conflict",false)))return continueMerge(repo,index,tip,version,q);
#endif
    if(op=="diff") {
        Json result=Json::object();
        result["text"]=patch(repo,base,index,q,result,nullptr,false,images,{},context);
        return result;
    }
    bool tag=op=="createTag" || op=="deleteTag";
    bool rewriting=op=="squashPreview" || op=="squash" || op=="undoSquash" ||
        op=="reorderPreview" || op=="reorder" || op=="undoReorder";
    bool rebasing=op=="rebaseQueue" || op=="rebasePreview" || op=="rebase" || op=="undoRebase";
    bool registration=op=="removeWorktree" || op=="restoreWorktree";
    bool checkoutObjects=op=="checkoutLfsPreview" || op=="checkoutLfs";
    bool write=checkoutObjects || op=="stageLfs" || op=="lfsPreview" || registration || op=="renameWorktree" || op=="addWorktree" || rebasing || rewriting || tag || op=="previewFiles" || op=="changeFiles" || op=="appendIgnore" || op=="saveIgnore" || op=="amend" || op=="undo" || op=="resetPreview" || op=="reset" || op=="replayPreview" || op=="replay" ||
        op=="undoPick" || op=="renameBranch" || op=="deleteBranch" || op=="deleteBranchPreview" || op=="merge" || op=="mergePreview" ||
        op=="stash" || op=="restoreStash" || op=="dropStash" || op=="applyHunk" || op=="applyLines" || op=="commit" ||
        op=="stage" || op=="unstage" || op=="checkout" || op=="checkoutCommit" || op=="createBranch";
    if(write) {
        if(q.at("version")!=version)throw std::runtime_error("当前分支或暂存区已改变，请刷新后重试");
        if(git_index_has_conflicts(index) || git_repository_state(repo)!=GIT_REPOSITORY_STATE_NONE)
            throw std::runtime_error("冲突或未完成的 Git 操作期间仅支持查看");
        if(detached && !registration && op!="renameWorktree" && op!="addWorktree" && op!="checkoutCommit" && op!="checkout" && op!="createBranch")
            throw std::runtime_error("当前正在查看历史版本，请先新建或切换到本地分支");
    }
#ifdef _WIN32
    if(checkoutObjects)return checkoutLfs(repo,index,q);
    if(op=="readIgnore" || op=="saveIgnore")return ignoreDocument(repo,index,base,folder,version,q);
#endif
    if(registration)return changeWorktreeRegistration(repo,q);
    if(op=="renameWorktree")return renameWorktree(repo,q);
    if(op=="addWorktree")return addWorktree(repo,q);
    if(tag) {
        auto result=changeTag(repo,tip,version,q);
        result["undo"]=undoCandidate(repo,tip,index);
        return result;
    }
    if(rewriting)return rewriteHistory(repo,tip,version,q);
    if(op=="resetPreview" || op=="reset")return resetCommit(repo,tip,index,version,q);
    if(op=="undo")return undoCommit(repo,tip,index,version,q);
    if(op=="applyLines") {
        LineEdit edit;
        Json metadata=Json::object();
        patch(repo,base,index,q,metadata,&edit,q.at("staged").get<bool>());
        check(git_index_read(index,1));
        if(oid(git_index_checksum(index))!=version.value("index",""))
            throw std::runtime_error("暂存区已变化，请刷新后再试");
        edit.put(index,q.at("path").get<std::string>());
        check(git_index_write(index),"无法写入暂存区");
        return Json::object();
    }
    if(op=="applyHunk") {
        Json meta=Json::object();
        patch(repo,base,index,q,meta);
        return Json::object();
    }
    if(op=="deleteBranch" || op=="deleteBranchPreview") {
        auto name=q.at("target").get<std::string>();
        bool preview=op=="deleteBranchPreview";
        if(unborn || (!preview && !q.value("confirmed",false)) || !validBranchName(name) || name==branch ||
           name=="main" || name=="master" || name==defaultBranch(repo))
            throw std::runtime_error("请确认要删除的本地分支，当前分支与默认分支受保护");
        Ref target;
        check(git_branch_lookup(target.out(),repo,name.c_str(),GIT_BRANCH_LOCAL),"本地分支已不存在");
        auto id=git_reference_target(target);
        if(!id || oid(id)!=q.value("targetHead","") || git_branch_is_checked_out(target)!=0)
            throw std::runtime_error("该分支已更新或在其他工作区打开，请刷新后再试");
        checkBranchEdit(repo,name);
        if(!branchStashes(repo,name).empty())throw std::runtime_error("请先切换到该分支处理搁置记录");
        if(preview) {
            size_t unique=0,behind=0;
            check(git_graph_ahead_behind(&unique,&behind,repo,id,git_commit_id(tip)),"无法确认合入状态，请检查提交历史");
            return {{"target",name},{"targetHead",oid(id)},{"version",version},{"unique",unique},{"behind",behind}};
        }
        if(!git_oid_equal(git_commit_id(tip),id) && git_graph_descendant_of(repo,git_commit_id(tip),id)!=1)
            throw std::runtime_error("当前分支尚未包含该分支的全部提交，已取消删除");
        check(git_branch_delete(target),"无法删除本地分支，请刷新后检查仓库");
        return {{"deleted",name}};
    }
    if(op=="renameBranch" && (unborn || q.value("firstBranch",false)))return nameFirstBranch(repo,folder,version,q);
    if(op=="createBranch" || op=="renameBranch") {
        if(unborn)throw std::runtime_error("请先完成首次提交");
        auto name=q.at("target").get<std::string>();
        if(!validBranchName(name))throw std::runtime_error("分支名称无效");
        Ref created;
        if(op=="renameBranch") {
            auto source=q.value("source",branch);
            if(!q.value("confirmed",false) || name==source || name=="@" || name.starts_with("refs/") ||
               !validBranchName(source) || (q.contains("source") && !q.contains("sourceHead")))
                throw std::runtime_error("请确认新的本地分支名称");
            if(!branchStashes(repo,source).empty() || !branchStashes(repo,name).empty())
                throw std::runtime_error("旧名称或新名称下还存在搁置记录，请先处理这些记录");
            checkBranchEdit(repo,source,name);
            Ref selected;
            check(git_branch_lookup(selected.out(),repo,source.c_str(),GIT_BRANCH_LOCAL),"选中的本地分支已不存在");
            auto id=git_reference_target(selected);
            if(!id || oid(id)!=q.value("sourceHead",sha) ||
               (source==branch?!git_oid_equal(id,git_commit_id(tip)):git_branch_is_checked_out(selected)!=0))
                throw std::runtime_error("分支已更新或在其他工作树打开，请刷新后再试");
            check(git_branch_move(created.out(),selected,name.c_str(),0),"重命名未完成，请刷新核对分支名称与上游设置");
            return {{"renamed",name},{"previous",source},{"current",source==branch}};
        }
        if(detached && !q.value("confirmed",false))throw std::runtime_error("请确认从当前提交新建分支");
        check(git_branch_create(created.out(),repo,name.c_str(),tip,0),"请检查分支名是否有效或已存在");
        reportCheckout(progress,CheckoutPhase::UpdatingHead);
        check(git_repository_set_head(repo,git_reference_name(created)),"已创建分支，但切换失败，请刷新");
        return Json::object();
    }
    if(op=="commit" || op=="amend") {
        bool amend=op=="amend";
        bool empty=q.value("emptyCommit",false);
        if(empty && (amend || !q.value("confirmed",false) || !q.contains("count") || q.at("count")!=0 ||
                     !q.contains("files") || !q.at("files").is_array() || !q.at("files").empty()))
            throw std::runtime_error("请单独确认空提交，不要选择任何文件");
        if(amend && (unborn || !q.contains("files") || !q.at("files").is_array()))
            throw std::runtime_error("请确认要修改的提交和文件范围");
        auto message=q.at("message").get<std::string>();
        if(message.find('\0')!=std::string::npos || message.find_first_not_of(" \t\r\n")==std::string::npos)
            throw std::runtime_error("请填写有效提交摘要");
        Handle<git_signature,git_signature_free> author;
        if(q.contains("author")) {
            auto name=q.at("author").get<std::string>(),email=q.at("email").get<std::string>();
            if(name.find('\0')!=name.npos || email.find('\0')!=email.npos ||
                name.find_first_not_of(" \t")==std::string::npos || email.find('@')==std::string::npos ||
                email.find_first_of(" \t\r\n<>")!=std::string::npos || name.find_first_of("\r\n<>")!=std::string::npos)
                throw std::runtime_error("请填写有效的提交姓名和邮箱");
            check(git_signature_now(author.out(),name.c_str(),email.c_str()),"提交身份无效");
        } else check(git_signature_default(author.out(),repo),"请填写 Git 提交身份");
        checkSigning(repo,q,signer);
        git_oid id{},newId{};
        bool update=false;
        // An explicit empty commit never consumes the index, even before the first commit.
        if(empty && unborn) {
            Handle<git_treebuilder,git_treebuilder_free> builder;
            check(git_treebuilder_new(builder.out(),repo,nullptr));
            check(git_treebuilder_write(&id,builder));
        } else if(empty || (amend && q.at("files").empty()))id=*git_tree_id(base);
        else if(q.contains("files"))update=selectionTree(id,repo,base,index,q.at("files"));
        else check(git_index_write_tree(&id,index));
        Tree next;
        check(git_tree_lookup(next.out(),repo,&id));
        if(!empty && !amend && (unborn?git_tree_entrycount(next)==0:git_oid_equal(&id,git_tree_id(base))))
            throw std::runtime_error("暂存区没有变更");
        const git_commit* parent=tip;
        auto ref="refs/heads/"+branch;
        if(empty || amend || signer)commitWithLock(newId,repo,tip,next,author,version,q,signer);
        else check(git_commit_create(&newId,repo,ref.c_str(),author,author,nullptr,message.c_str(),next,
            unborn?0:1,unborn?nullptr:&parent),"提交失败，请核对分支和写权限");
        Json result={{"commit",oid(&newId)}};
        if(empty)result["emptyCommit"]=true;
        if(signer)result["signed"]=true;
        if(update && git_index_write(index)<0)
            result["warning"]="提交已创建，但索引写入失败，请检查工作区后再继续";
        return result;
    }
    if(op=="history") {
        auto rows=Json::array();
        size_t ahead=0,behind=0;
        Json next=nullptr;
        const auto compare=q.value("compare","");
        const bool incoming=q.value("incoming",false),remote=q.value("compareRemote",false);
        if(((incoming || remote || q.contains("expectedCompareHead")) && compare.empty()) || (unborn && !compare.empty()))
            throw std::runtime_error("请选择有效的比较分支");
        std::string compareHead,mergeStatus;
        const auto page=q.value("page",Json::object());
        const bool append=q.contains("page");
        auto origin=originState(repo,branch,append?"":sha);
        auto repository=origin.value("repo","");
        if(append && (unborn || page.at("head")!=sha || page.at("branch")!=branch || page.at("compare")!=compare ||
                      page.at("incoming")!=incoming || page.at("compareRemote")!=remote || page.value("repo","")!=repository))
            throw std::runtime_error("历史记录已变化，请按 F5 刷新");
        if(!unborn) {
            Handle<git_revwalk,git_revwalk_free> walk;
            check(git_revwalk_new(walk.out(),repo));
            auto current=git_commit_id(tip);
            if(!compare.empty()) {
                auto comparison=comparisonTip(repo,q,version);
                auto other=&comparison;
                compareHead=oid(other);
                if(!append)check(git_graph_ahead_behind(&ahead,&behind,repo,git_commit_id(tip),other));
                if(incoming && behind && q.value("mergeStatus",false)) {
                    Commit source;
                    git_oid common{};
                    if(!ahead)mergeStatus="fastForward";
                    else if(git_merge_base(&common,repo,current,other)<0 || git_commit_lookup(source.out(),repo,other)<0)
                        mergeStatus="unknown";
                    else mergeStatus=mergeability(repo,tip,source);
                }
                // Counts always describe HEAD, even when the list starts at the other tip.
                check(git_revwalk_push(walk,incoming?other:current));
                check(git_revwalk_hide(walk,incoming?current:other));
            } else check(git_revwalk_push(walk,current));
            git_oid id{};
            // A merge can leave several walk frontiers. Rebuild the same walk
            // and verify its boundary instead of following only the last parent.
            const size_t offset=append?page.at("offset").get<size_t>():0;
            if(append) {
                if(!offset || offset%historyPageSize || page.at("compareHead")!=compareHead)
                    throw std::runtime_error("比较分支或分页位置已变化，请按 F5 刷新");
                for(size_t i=0;i<offset;++i)
                    check(git_revwalk_next(&id,walk),"无法继续加载历史记录，请刷新");
                if(page.at("after")!=oid(&id))throw std::runtime_error("提交顺序已变化，请按 F5 刷新");
            }
            size_t limit=historyPageSize;
            auto anchor=q.value("restoreCommit","");
            if(!append && !anchor.empty()) {
                auto depth=std::clamp(q.value("restoreRows",historyPageSize),historyPageSize,historyRestoreLimit);
                limit=((depth+historyPageSize-1)/historyPageSize)*historyPageSize;
            } else anchor.clear();
            while(rows.size()<limit) {
                auto rc=git_revwalk_next(&id,walk);
                if(rc==GIT_ITEROVER)break;
                check(rc);
                Commit commit;
                check(git_commit_lookup(commit.out(),repo,&id));
                auto summary=git_commit_summary(commit);
                rows.push_back({{"title",summary?summary:""},{"detail",std::string(git_commit_author(commit)->name)+"   ·   "+oid(&id).substr(0,8)},
                    {"sha",oid(&id)},{"author",git_commit_author(commit)->name},{"parents",git_commit_parentcount(commit)},
                    {"time",git_commit_time(commit)},{"next",nullptr}});
                if(q.value("attribution",false))readAttribution(rows.back(),commit,!repository.empty());
                if(!anchor.empty() && rows.back().at("sha")==anchor)anchor.clear();
                // A new tip can push the selected commit across a page boundary.
                // Probe at most one more batch, without restarting the walk.
                if(rows.size()==limit && !anchor.empty() && limit<historyRestoreLimit) {
                    limit+=historyPageSize;
                    anchor.clear();
                }
            }
            if(rows.size()==limit) {
                auto rc=git_revwalk_next(&id,walk);
                if(rc!=GIT_ITEROVER) {
                    check(rc);
                    next={{"head",sha},{"branch",branch},{"repo",repository},{"compare",compare},{"compareHead",compareHead},
                          {"incoming",incoming},{"compareRemote",remote},{"offset",offset+rows.size()},{"after",rows.back().at("sha")}};
                }
            }
        }
        if(!repository.empty())markOriginCommits(repo,rows);
        if(append)return {{"rows",std::move(rows)},{"page",std::move(next)}};
        Json result={{"version",version},{"rows",std::move(rows)},{"page",std::move(next)},{"tags",localTags(repo)},
            {"compare",compare},{"compareHead",compareHead},{"incoming",incoming},{"compareRemote",remote},{"ahead",ahead},{"behind",behind},{"undo",undoCandidate(repo,tip,index)},
            {"origin",std::move(origin)}};
        if(q.value("branchActivity",false))readBranches(repo,result,true);
        if(!mergeStatus.empty())result["mergeStatus"]=mergeStatus;
        readIdentity(repo,result);
        return result;
    }
    git_status_options opts=GIT_STATUS_OPTIONS_INIT;
    opts.flags=GIT_STATUS_OPT_INCLUDE_UNTRACKED|GIT_STATUS_OPT_RECURSE_UNTRACKED_DIRS;
    Handle<git_status_list,git_status_list_free> list;
    check(git_status_list_new(list.out(),repo,&opts));
    auto rawCount=git_status_list_entrycount(list);
    size_t count=rawCount;
    // Keep a staged pointer change, but suppress its worktree twin only
    // when the entire checked-out file matches the index pointer.
    std::set<size_t> hydrated;
    bool lfsRequest=op=="lfsPreview" || op=="stageLfs";
    if(!lfsRequest && op!="stage" && op!="unstage" && op!="appendIgnore" && op!="previewFiles" && op!="changeFiles") {
        for(size_t i=0;i<rawCount;++i) {
            auto entry=git_status_byindex(list,i);
            if(!(entry->status&GIT_STATUS_CONFLICTED) && hydratedMatch(repo,entry->index_to_workdir)) {
                hydrated.insert(i);
                if(!entry->head_to_index)--count;
            }
        }
    }
    if(op=="repositorySummary") {
        auto summary=repositorySummary(repo,head,version,count,git_index_has_conflicts(index)!=0);
        // A long status scan can overlap a branch change in another client.
        if(q.contains("worktreeTarget"))checkWorktree(repo,q.at("worktreeTarget"));
        return summary;
    }
#ifdef _WIN32
    if(op=="previewFiles" || op=="changeFiles")return changeFiles(repo,index,base,list,folder,q);
    if(op=="appendIgnore")return appendIgnore(repo,index,base,list,folder,q);
#endif
    if(op=="undoPick") {
        if(unborn || (count && q.value("target","")==branch))
            throw std::runtime_error("撤销拣选前请先提交或搁置工作区更改");
        return undoPick(repo,version,q,progress);
    }
    if(op=="replayPreview" || op=="replay") {
        bool touchesWorktree=q.value("action","")!="pick" || q.value("target","")==branch || q.value("switch",true);
        if(unborn || (count && touchesWorktree))
            throw std::runtime_error("请先完成首次提交，并在更新工作区前提交或搁置当前更改");
        return replayCommit(repo,tip,version,q,progress);
    }
    if(rebasing) {
        if(count || unborn)throw std::runtime_error("变基需要干净的工作区，请先提交或搁置所有更改");
        return branchRebase(repo,tip,version,q);
    }
    if(op=="mergePreview" || op=="merge") {
        if(count || unborn)throw std::runtime_error("请先完成首次提交，并提交或搁置本地更改后再合并");
        return branchMerge(repo,tip,version,q);
    }
    if(op=="restoreStash" || op=="dropStash") {
        if(op=="restoreStash" && (count || unborn))throw std::runtime_error("请先提交或搁置当前变更，再恢复搁置记录");
        return consumeStash(repo,branch,q,op=="restoreStash");
    }
    if(op=="stash") {
        if(unborn || !count)throw std::runtime_error("首次提交后，有本地变更时才能搁置");
        return {{"stash",stashAll(repo,branch)}};
    }
    if(q.contains("stashRetry") && !count)throw std::runtime_error("本地更改已变化，请重新选择目标");
    if(q.contains("branchBase") && (op=="checkout" || op=="checkoutCommit"))
        return branchFromBase(repo,folder,tip,version,q,count,progress);
    if(op=="checkout" || op=="checkoutCommit") {
        bool historical=op=="checkoutCommit";
        if(unborn)throw std::runtime_error("首次提交后才能切换分支");
        if(detached && (q.contains("pullTip") || q.contains("startPoint")))
            throw std::runtime_error("请先切换到本地分支");
        if(detached && q.value("strategy","")=="leave")
            throw std::runtime_error("历史版本没有所属分支，请先新建分支保存更改");
        if(historical && (!q.value("confirmed",false) || q.contains("startPoint") ||
           q.contains("remoteTip") || q.contains("pullTip")))
            throw std::runtime_error("请确认要检出的历史提交");
        // A switch to an existing checkout must never move or stash edits
        // from the source. Resolve again after any modal confirmation.
        if(!historical && q.value("followWorktree",false) && !q.contains("pullTip") &&
           !q.contains("remoteTip") && !q.contains("startPoint")) {
            auto row=branchWorktree(repo,q.value("target",""),q.value("expectedTip",""));
            if(!row.is_null() && q.contains("stashRetry"))throw std::runtime_error("目标分支已在其他工作树打开，未搁置更改");
            if(!row.is_null())return {{"branchWorktree",std::move(row)}};
        }
        auto strategy=q.value("strategy","");
        if(count && strategy!="leave" && strategy!="bring")
            return {{"chooseStrategy",true},{"count",count},{"target",q.at("target")}};
        auto name=q.at("target").get<std::string>();
        Ref target,source;
        Commit dest;
        bool track=q.contains("remoteTip"),fromCommit=q.contains("startPoint");
        bool review=q.contains("pullTip");
        bool reuse=review && q.value("reuseBranch",false);
        bool creating=track || fromCommit || (review && !reuse);
        if(historical) {
            git_oid id{};
            if(name.size()!=GIT_OID_HEXSZ || git_oid_fromstrn(&id,name.data(),name.size())<0 ||
               oid(&id)!=name || name==sha || git_graph_descendant_of(repo,git_commit_id(tip),&id)!=1)
                throw std::runtime_error("请选择当前历史中更早的提交，请勿使用缩写 ID");
            check(git_commit_lookup(dest.out(),repo,&id),"找不到所选提交");
        } else if(review) {
            auto cache=pullCacheRef(q);
            if(track || fromCommit || !q.value("confirmed",false) || !validBranchName(name) ||
               originState(repo,branch,sha).value("repo","")!=q.value("repo","") || q.value("repo","").empty())
                throw std::runtime_error("请重新核对 PR 仓库与本地分支");
            check(git_reference_lookup(source.out(),repo,cache.c_str()),"请重新抓取拉取请求");
            auto id=git_reference_target(source);
            if(!id || oid(id)!=q.value("pullTip",""))throw std::runtime_error("本地 PR 引用已变化，请重新抓取");
            check(git_commit_lookup(dest.out(),repo,id));
            if(reuse) {
                check(git_branch_lookup(target.out(),repo,name.c_str(),GIT_BRANCH_LOCAL),"本地分支已移除，请刷新");
                auto current=git_reference_target(target);
                if(!current || !git_oid_equal(current,id) || git_branch_is_checked_out(target)!=0)
                    throw std::runtime_error("本地分支已变化或正在使用，请刷新后再试");
            }
        } else if(fromCommit) {
            if(track || !q.value("confirmed",false) || !validBranchName(name))
                throw std::runtime_error("请确认分支名和起始提交");
            auto start=q.at("startPoint").get<std::string>();
            git_oid id{};
            if(start.size()!=GIT_OID_HEXSZ || git_oid_fromstr(&id,start.c_str())<0 ||
               (!git_oid_equal(&id,git_commit_id(tip)) && git_graph_descendant_of(repo,git_commit_id(tip),&id)!=1))
                throw std::runtime_error("起始提交不在当前分支历史中，请刷新后重试");
            check(git_commit_lookup(dest.out(),repo,&id),"找不到起始提交");
        } else if(track) {
            if(name.empty() || name.front()=='-' || name=="HEAD" || name.find('\0')!=std::string::npos)
                throw std::runtime_error("远程分支名无效");
            auto remoteName="origin/"+name;
            check(git_branch_lookup(source.out(),repo,remoteName.c_str(),GIT_BRANCH_REMOTE),"远程分支已移除，请重新抓取");
            auto tipId=git_reference_target(source);
            if(!tipId || q.at("remoteTip").get<std::string>()!=oid(tipId))throw std::runtime_error("远程跟踪分支已变化，请刷新");
            check(git_commit_lookup(dest.out(),repo,tipId));
        } else {
            check(git_branch_lookup(target.out(),repo,name.c_str(),GIT_BRANCH_LOCAL),"本地分支不存在");
            if(q.contains("expectedTip") && q.value("expectedTip","")!=oid(git_reference_target(target)))
                throw std::runtime_error("目标分支已更新，请刷新后再试");
            check(git_commit_lookup(dest.out(),repo,git_reference_target(target)));
            if(git_branch_is_checked_out(target)!=0)throw std::runtime_error("该分支已在工作区打开");
        }
        // Pin both sides of a confirmed retry before stashing. The same
        // transaction protects a detached checkout and the return to a branch.
        Handle<git_transaction,git_transaction_free> tx;
        if(historical || (!creating && (detached || q.contains("stashRetry")))) {
            check(git_transaction_new(tx.out(),repo));
            check(git_transaction_lock_ref(tx,"HEAD"),"其他程序正在切换分支，请刷新后再试");
            if(!detached)check(git_transaction_lock_ref(tx,git_reference_name(head)),"当前分支正在使用");
            if(!historical) {
                check(git_transaction_lock_ref(tx,git_reference_name(target)),"目标分支正在使用");
                git_oid now{};
                check(git_reference_name_to_id(&now,repo,git_reference_name(target)));
                if(!git_oid_equal(&now,git_commit_id(dest)) || git_branch_is_checked_out(target)!=0)
                    throw std::runtime_error("目标分支已更新或被其他工作区占用，请刷新");
            }
        }
        CheckoutConflicts::verifyRetry(repo,dest,q);
        if(creating) {
            check(git_branch_create(target.out(),repo,name.c_str(),dest,0),review?
                "本地已有同名分支或名称无效，未覆盖":track?"无法创建同名本地分支，请刷新":"无法创建本地分支，请检查名称是否已使用");
            if(track && git_branch_set_upstream(target,("origin/"+name).c_str())<0) {
                git_branch_delete(target);
                throw std::runtime_error("无法设置 origin 上游，请核对远程配置");
            }
        }
        if(count && strategy=="leave") {
            try {
                reportCheckout(progress,CheckoutPhase::Stashing);
                stashAll(repo,branch);
                Handle<git_status_list,git_status_list_free> remaining;
                check(git_status_list_new(remaining.out(),repo,&opts));
                if(git_status_list_entrycount(remaining))
                    throw std::runtime_error("搁置后仍有变更，已停止切换。请检查工作区与搁置列表");
            } catch(...) {
                if(creating)git_branch_delete(target);
                throw;
            }
        }
        if(tx.ptr) {
            auto current=local(folder,{{"op","changes"}});
            if(!current.value("ok",false) || current.at("version").at("head")!=sha ||
               current.at("version").at("branch")!=branch || (count && strategy=="leave"?
               !current.at("rows").empty():current.at("version")!=version) ||
               git_repository_state(repo)!=GIT_REPOSITORY_STATE_NONE)
                throw std::runtime_error("仓库状态已变化，请重新核对工作区与搁置记录");
            auto message="checkout: moving from "+(detached?sha:branch)+" to "+name;
            if(historical)check(git_transaction_set_target(tx,"HEAD",git_commit_id(dest),nullptr,message.c_str()));
            else check(git_transaction_set_symbolic_target(tx,"HEAD",git_reference_name(target),nullptr,message.c_str()));
        }
        git_checkout_options options=GIT_CHECKOUT_OPTIONS_INIT;
        options.checkout_strategy=GIT_CHECKOUT_SAFE|GIT_CHECKOUT_DONT_OVERWRITE_IGNORED;
        LfsSwitch lfs(q,progress);
        CheckoutConflicts conflicts;
        conflicts.observe(options);
        int rc;
        try {
            rc=lfs.checkout(repo,dest,options);
        } catch(...) {
            if(creating)git_branch_delete(target);
            throw;
        }
        if(rc<0) {
            if(creating)check(git_branch_delete(target),"检出失败，未能移除新建的分支，请刷新核对");
            return conflicts.failure(repo,dest,q,rc,count && strategy=="leave");
        }
        reportCheckout(progress,CheckoutPhase::UpdatingHead);
        if((tx.ptr?git_transaction_commit(tx):git_repository_set_head(repo,git_reference_name(target)))<0) {
            if(lfs.restore(repo,tip,git_reference_name(head),dest,options)<0)
                throw std::runtime_error("更新 HEAD 和恢复文件均未完成，请核对工作区及暂存区");
            if(creating)throw std::runtime_error("已创建分支，切换 HEAD 失败，已恢复检出的文件。请刷新核对分支和搁置记录");
            throw std::runtime_error("无法切换 HEAD，请检查工作区");
        }
        Json result=Json::object();
        if(historical)result={{"checkedOut",name},{"stashed",bool(count && strategy=="leave")}};
        lfs.complete(repo,result);
        return result;
    }
    if(count>10000)throw std::runtime_error("变更超过一万项，请检查 .gitignore");
    Json rows=Json::array();
    Json active;
#ifdef _WIN32
    if(!write)active=pendingMerge(repo,index,version,rows);
#endif
    // File timestamps are only a repaint hint. Never make them part of
    // Git status rows, which must compare equal after a faithful restore.
    Json stamps=q.value("fileTimes",false)?Json::object():Json(nullptr);
    int staged=0;
    for(size_t n=0;n<rawCount;++n) {
        auto entry=git_status_byindex(list,n);
        if(active.is_object() && (entry->status&GIT_STATUS_CONFLICTED))continue;
        for(bool cached:{true,false}) {
            if(!cached && hydrated.contains(n))continue;
            auto delta=cached?entry->head_to_index:entry->index_to_workdir;
            if(!delta)continue;
            std::string path=delta->new_file.path;
#ifdef _WIN32
            if(lfsRequest && !cached && q.at("path")==path)return stageLfs(repo,index,delta,q);
#endif
            if((op=="stage" || op=="unstage") && cached==(op=="unstage") && q.at("path")==path) {
                if(!cached && q.contains("moduleHead") && (!gitlink(delta) || delta->status==GIT_DELTA_DELETED))
                    throw std::runtime_error("子模块已移除或替换，请刷新后再暂存");
                if(!cached && delta->status!=GIT_DELTA_DELETED) {
                    if(gitlink(delta))stageModule(repo,index,delta,q);
                    else {
                        checkFileWrite(repo,delta,false,nullptr);
                        check(git_index_add_bypath(index,path.c_str()),"无法暂存该文件");
                    }
                } else if(cached && !unborn && delta->status!=GIT_DELTA_ADDED) {
                    Handle<git_tree_entry,git_tree_entry_free> original;
                    check(git_tree_entry_bypath(original.out(),base,path.c_str()));
                    git_index_entry item{};
                    item.path=path.c_str();
                    item.mode=git_tree_entry_filemode(original);
                    item.id=*git_tree_entry_id(original);
                    check(git_index_add(index,&item));
                } else check(git_index_remove_bypath(index,path.c_str()));
                check(git_index_write(index),"无法写入暂存区");
                return Json::object();
            }
            if(write)continue;
            auto kind=changeKind(delta->status);
            if(cached)++staged;
            rows.push_back({{"title",path},{"path",path},{"staged",cached},{"kind",kind},
                {"partial",bool(entry->head_to_index && entry->index_to_workdir && !hydrated.contains(n))},{"next",nullptr},
                {"detail",std::string(cached?"已暂存":"未暂存")+"   ·   "+kind}});
            if(!gitlink(delta)) {
                try {inspectSize(rows.back(),repo,delta,cached,stamps.is_object()?&stamps:nullptr);}
                catch(const std::runtime_error&) {rows.back()["sizeUnknown"]=true;}
            } else {
                auto& row=rows.back();
                row["gitlink"]=true;
                if(!cached && delta->status!=GIT_DELTA_DELETED) {
                    auto info=moduleDiff(repo,delta,true);
                    row["moduleHead"]=info.at("after");
                    row["moduleOnly"]=info.at("after")=="" || info.at("before")==info.at("after");
                }
            }
        }
    }
    if(write)throw std::runtime_error("文件状态已改变，请刷新");
    Json result={{"version",version},{"rows",rows},{"staged",staged}};
    if(stamps.is_object())result["fileTimes"]=std::move(stamps);
    if(active.is_object()) {
        result["mergeState"]=std::move(active);
        result["undo"]=nullptr;
    } else result["undo"]=undoCandidate(repo,tip,index);
    result["stashes"]=branchStashes(repo,branch);
    readBranches(repo,result,q.value("branchActivity",false));
    result["origin"]=originState(repo,branch,sha);
    readIdentity(repo,result);
    return result;
}
}
#ifdef _WIN32
gitdetail::WorktreeEdit gitdetail::reviewLines(git_repository* repo,git_index* index,const std::string& path,const Json& q) {
    git_diff_options options=GIT_DIFF_OPTIONS_INIT;
    options.max_size=2*1024*1024;
    Handle<git_diff,git_diff_free> diff;
    if(lfsFilter(repo,path.c_str(),false))throw std::runtime_error("Git LFS 文件不支持按行丢弃");
    pathDiff(diff.out(),repo,nullptr,index,options,path,false);
    Handle<git_patch,git_patch_free> item;
    Patch rendered;
    if(git_diff_num_deltas(diff)!=1 || git_patch_from_diff(item.out(),diff,0)<0 || !item.ptr ||
       !selectableLines(item,path) || git_patch_print(item,Patch::append,&rendered)!=0 ||
       rendered.keys.empty() || rendered.text!=q.at("preview").get_ref<const std::string&>())
        throw std::runtime_error("工作区差异已变化，请刷新后重新选择要丢弃的行");
    auto& keys=q.at("lines");
    auto status=git_patch_get_delta(item)->status;
    bool added=status==GIT_DELTA_UNTRACKED || status==GIT_DELTA_ADDED;
    return {selectedLineBytes(repo,item,rendered.keys,false),selectedLineBytes(repo,item,keys,true),
        added && keys.size()==rendered.keys.size(),status==GIT_DELTA_DELETED};
}
#endif
bool validTagName(const std::string& name) {
    ensureGit();
    int valid=0;
    if(name.empty() || name.front()=='-' || name.find('\0')!=std::string::npos)return false;
    return git_reference_name_is_valid(&valid,("refs/tags/"+name).c_str())==0 && valid;
}
bool validBranchName(const std::string& name) {
    ensureGit();
    int valid=0;
    return !name.empty() && name.front()!='-' && name!="HEAD" && name.find('\0')==std::string::npos &&
        git_branch_name_is_valid(&valid,name.c_str())==0 && valid;
}
Json local(const std::string& folder,const Json& request,ImageDiff* images,DiffContext* context,const CommitSigner* signer,
           const CheckoutProgress* progress) {
    if(context)context->clear();
    if(images)*images={};
    try {
#ifdef _WIN32
        if(request.value("op","")=="registrationCandidate") {
            // Only accept the exact fixed-disk checkout recorded in the
            // source library. Never promote a missing path to a parent.
            auto identity=gitdetail::checkoutReference(folder);
            if(!identity.is_object())throw std::runtime_error("无法核对本机工作区");
            ensureGit();
            auto info=droppedFolder(folder);
            if(info.value("root","")!=folder || info.at("checkout")!=identity)
                throw std::runtime_error("本机工作区已变化");
            return {{"ok",true},{"checkout",identity},{"repo",info.at("origin").value("repo","")}};
        }
        if(request.value("op","")=="repositorySettingsTarget") {
            auto target=gitdetail::checkoutReference(folder);
            if(!target.is_object())throw std::runtime_error("无法核对本机工作树，请先打开目标仓库");
            auto active=request.value("activePath","");
            bool shared=false;
            if(!active.empty()) {
                auto current=gitdetail::checkoutReference(active);
                if(!current.is_object() || current.at("directory")==target.at("directory"))
                    throw std::runtime_error("无法区分两个工作区，请先打开目标仓库");
                shared=current.value("common",current.at("admin"))==target.value("common",target.at("admin"));
            }
            return {{"ok",true},{"checkoutReference",target},{"sharedConfig",shared}};
        }
        if(request.contains("settingsCheckout") && (!request.at("settingsCheckout").is_object() ||
           gitdetail::checkoutReference(folder)!=request.at("settingsCheckout")))
            throw std::runtime_error("工作树已变化，请重新打开仓库设置");
        if(request.contains("worktreeCheckout") && (request.value("op","")!="addWorktree" ||
           !request.at("worktreeCheckout").is_object() || gitdetail::checkoutReference(folder)!=request.at("worktreeCheckout")))
            throw std::runtime_error("来源目录已变化，请重新选择仓库");
        if(request.contains("commitCheckout") && (request.value("op","")!="commit" ||
           !request.at("commitCheckout").is_object() || gitdetail::checkoutReference(folder)!=request.at("commitCheckout")))
            throw std::runtime_error("提交前工作树已变化，请重新打开仓库");
        if(request.contains("pickCheckout") && (request.value("op","")!="undoPick" ||
           !request.at("pickCheckout").is_object() || gitdetail::checkoutReference(folder)!=request.at("pickCheckout")))
            throw std::runtime_error("拣选后的工作树已变化，请重新打开仓库");
        if(request.contains("branchCheckout") && (!request.at("branchCheckout").is_object() ||
           gitdetail::checkoutReference(folder)!=request.at("branchCheckout")))
            throw std::runtime_error("分支操作对应的工作树已变化，请重新打开仓库");
        bool restoring=request.contains("restoreCheckout");
        bool opening=request.value("rememberCheckout",false) || restoring;
        Json checkout=opening?gitdetail::checkoutReference(folder):Json(nullptr);
        if(restoring && ((request.value("op","")!="changes" && request.value("op","")!="history" && request.value("op","")!="syncStatus") ||
                         !checkout.is_object() || checkout!=request.at("restoreCheckout")))
            throw std::runtime_error("上次打开的工作区已变化");
#endif
        auto result=run(folder,request,images,context,signer,progress);
#ifdef _WIN32
        if(opening && checkout.is_object() && checkout==gitdetail::checkoutReference(folder))result["checkoutReference"]=std::move(checkout);
        else if(restoring)throw std::runtime_error("工作区在读取期间已变化");
#endif
        if(result.contains("displayDefault"))result["updateSource"]=defaultUpdateSource(result);
        result["ok"]=!result.contains("error") && !result.value("missing",false) && !result.value("chooseStrategy",false);
        if(result.value("missing",false))result["error"]="请选择包含 .git 的仓库根目录";
        return result;
    } catch(const std::exception& e) {
        if(images)*images={};
        if(context)context->clear();
        return {{"ok",false},{"error",e.what()}};
    }
}
}
