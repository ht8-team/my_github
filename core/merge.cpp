#include "merge.hpp"
#include "git_handles.hpp"
#include "local.hpp"
#include <string_view>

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
void install(git_repository* repo,const Json& version,const std::string& ref,const git_oid* updated) {
    Handle<git_transaction,git_transaction_free> tx;
    check(git_transaction_new(tx.out(),repo));
    check(git_transaction_lock_ref(tx,"HEAD"),"无法锁定 HEAD，请稍后重试");
    check(git_transaction_lock_ref(tx,ref.c_str()),"当前分支正在被其他程序使用");
    auto now=local(git_repository_workdir(repo),{{"op","changes"}});
    if(!now.value("ok",false) || now.at("version")!=version || !now.at("rows").empty() ||
       git_repository_state(repo)!=GIT_REPOSITORY_STATE_NONE || git_repository_head_detached(repo)!=0)
        throw std::runtime_error("合并期间工作区已变化，已停止写入");
    Commit dest;
    check(git_commit_lookup(dest.out(),repo,updated));
    check(git_transaction_set_target(tx,ref.c_str(),updated,nullptr,"MyGitHub: merge branch"));
    git_checkout_options options=GIT_CHECKOUT_OPTIONS_INIT;
    options.checkout_strategy=GIT_CHECKOUT_SAFE|GIT_CHECKOUT_DONT_OVERWRITE_IGNORED;
    check(git_checkout_tree(repo,reinterpret_cast<git_object*>(dest.ptr),&options),"本地文件阻止合并，请检查工作区");
    check(git_transaction_commit(tx),"文件已经检出，但分支更新失败，请检查工作区和磁盘");
}
}
Json branchMerge(git_repository* repo,git_commit* tip,const Json& version,const Json& q) {
    bool apply=q.at("op")=="merge",squash=q.value("squash",false),remote=q.value("remote",false);
    auto name=q.at("target").get<std::string>();
    if(name.empty() || name.find('\0')!=std::string::npos || (remote && !name.starts_with("origin/")))
        throw std::runtime_error("请选择有效的合并来源");
    Ref target;
    check(git_branch_lookup(target.out(),repo,name.c_str(),remote?GIT_BRANCH_REMOTE:GIT_BRANCH_LOCAL),"合并来源不存在");
    auto src=git_reference_target(target);
    if(!src)throw std::runtime_error("无法读取合并来源");
    auto dst=git_commit_id(tip);
    if(apply && q.value("targetHead","")!=oid(src))throw std::runtime_error("来源分支已更新，请重新预览");
    if(apply && !q.value("confirmed",false))throw std::runtime_error("请确认合并目标");
    size_t ahead=0,behind=0;
    check(git_graph_ahead_behind(&ahead,&behind,repo,dst,src));
    if(!behind)return {{"mode","current"}};
    git_oid base{};
    check(git_merge_base(&base,repo,dst,src),"两个分支没有共同历史，无法合并");
    bool ff=!ahead && !squash;
    Json result={{"mode",ff?"fastForward":squash?"squash":"merge"},{"targetHead",oid(src)},{"commits",behind},
        {"conflicts",Json::array()}};
    Commit incoming;
    check(git_commit_lookup(incoming.out(),repo,src));
    Index combined;
    if(!ff) {
        git_merge_options options=GIT_MERGE_OPTIONS_INIT;
        check(git_merge_commits(combined.out(),repo,tip,incoming,&options),"无法计算合并结果");
        result["conflicts"]=handleConflicts(repo,combined,q,apply);
    }
    if(!apply)return result;
    git_oid id=*src;
    if(!ff) {
        Handle<git_config,git_config_free> config;
        check(git_repository_config_snapshot(config.out(),repo));
        int signing=0;
        if(!git_config_get_bool(&signing,config,"commit.gpgsign") && signing)
            throw std::runtime_error("仓库要求签名，请使用支持签名的工具合并");
        auto author=q.value("author",""),email=q.value("email",""),message=q.value("message","");
        if(author.find_first_not_of(" \t")==std::string::npos || email.find('@')==std::string::npos ||
           author.find_first_of("\r\n<>")!=std::string::npos || email.find_first_of(" \t\r\n<>")!=std::string::npos ||
           message.find_first_not_of(" \r\n\t")==std::string::npos)throw std::runtime_error("请填写提交说明、姓名和邮箱");
        Handle<git_signature,git_signature_free> signature;
        check(git_signature_now(signature.out(),author.c_str(),email.c_str()),"提交身份无效");
        git_oid treeId{};
        check(git_index_write_tree_to(&treeId,combined,repo),"还有未解决的冲突");
        if(squash && git_oid_equal(&treeId,git_commit_tree_id(tip)))throw std::runtime_error("压缩合并没有产生文件变化");
        Tree tree;
        check(git_tree_lookup(tree.out(),repo,&treeId));
        const git_commit* parents[]={tip,incoming};
        check(git_commit_create(&id,repo,nullptr,signature,signature,nullptr,message.c_str(),tree,squash?1:2,parents),
            "无法创建合并提交");
    }
    install(repo,version,"refs/heads/"+version.value("branch",""),&id);
    result["commit"]=oid(&id);
    return result;
}
}
