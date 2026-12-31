// Included in merge.cpp inside mygh::gitdetail. Bind each receipt to the
// exact worktree and ref update, even if two picks produce identical commits.
namespace {
template<size_t N> std::string pickHex(const unsigned char (&bytes)[N]) {
    constexpr char digits[]="0123456789abcdef";
    std::string text;
    for(auto b:bytes){text+=digits[b>>4];text+=digits[b&15];}
    return text;
}
std::string pickLog(git_repository* repo,const Json& q) {
    auto content=Json::array({git_repository_path(repo),q.at("nonce"),q.at("source"),q.at("sourceHead"),
        q.at("target"),q.at("previous"),q.at("commit"),q.at("created"),q.at("count")}).dump();
    unsigned char digest[SHA256_DIGEST_LENGTH];
    if(!SHA256(reinterpret_cast<const unsigned char*>(content.data()),content.size(),digest))
        throw std::runtime_error("无法核对拣选记录");
    return "MyGitHub: cherry-pick "+pickHex(digest);
}
void checkPickDeletion(git_repository* repo,const std::string& name,const Json& state) {
    if(name=="main" || name=="master" || name==state.value("defaultBranch","") || !branchStashes(repo,name).empty())
        throw std::runtime_error("不能删除默认分支或含有搁置记录的分支");
    Handle<git_config,git_config_free> config;
    Handle<git_config_iterator,git_config_iterator_free> it;
    check(git_repository_config_snapshot(config.out(),repo));
    check(git_config_iterator_new(it.out(),config));
    auto prefix="branch."+name+".";
    git_config_entry* item=nullptr;
    int rc;
    while((rc=git_config_next(&item,it))==0) {
        std::string_view key=item->name;
        if(key.starts_with(prefix) && key.rfind('.')==prefix.size()-1)
            throw std::runtime_error("新分支已有专属配置，已保留该分支");
    }
    if(rc!=GIT_ITEROVER)check(rc,"无法核对新分支配置");
}
}

Json undoPick(git_repository* repo,const Json& version,const Json& q,const CheckoutProgress* progress) {
    auto target=q.value("target",""),source=q.value("source",""),current=version.value("branch","");
    auto ref="refs/heads/"+target,from="refs/heads/"+source;
    bool created=q.at("created").get<bool>(),same=target==source;
    if(!q.value("confirmed",false) || !validBranchName(target) || !validBranchName(source) ||
       (current!=target && current!=source) || (same && (created || q.at("previous")!=q.at("sourceHead"))) ||
       !q.at("count").is_number_integer() || q.at("count")<=0 || !q.at("nonce").is_string() ||
       git_repository_is_shallow(repo)!=0)
        throw std::runtime_error("请核对拣选记录、当前分支及本地历史完整性");
    auto id=[&](const char* key) {
        auto text=q.at(key).get<std::string>();
        git_oid value{};
        if(text.size()!=GIT_OID_HEXSZ || git_oid_fromstr(&value,text.c_str())<0 || oid(&value)!=text)
            throw std::runtime_error("拣选记录中的提交 ID 无效");
        return value;
    };
    auto commit=id("commit"),previous=id("previous"),sourceHead=id("sourceHead");
    auto count=q.at("count").get<size_t>();
    auto message=pickLog(repo,q);
    Json result={{"target",target},{"source",source},{"count",count},{"created",created},
                 {"commit",oid(same?&previous:&sourceHead)}};
    // Check the branch log, not HEAD's log: the checkout after a successful
    // pick is a separate operation. The caller cannot supply its own message.
    auto verify=[&](const std::string& active) {
#ifdef _WIN32
        if(q.contains("pickCheckout") && checkoutReference(q.at("pickCheckout").value("path",""))!=q.at("pickCheckout"))
            throw std::runtime_error("拣选后的工作树已变化，请重新打开仓库");
#endif
        Ref head,branch;
        check(git_reference_lookup(head.out(),repo,"HEAD"));
        check(git_reference_lookup(branch.out(),repo,ref.c_str()),"拣选目标已不存在");
        if(!git_reference_symbolic_target(head) || git_reference_symbolic_target(head)!="refs/heads/"+active ||
           git_repository_state(repo)!=GIT_REPOSITORY_STATE_NONE || !git_reference_target(branch) ||
           !git_oid_equal(git_reference_target(branch),&commit) || (active!=target && git_branch_is_checked_out(branch)!=0))
            throw std::runtime_error("工作树或目标分支已变化，无法撤销拣选");
        checkBranchEdit(repo,target);
        if(!same) {
            Ref original;
            check(git_reference_lookup(original.out(),repo,from.c_str()),"拣选前所在分支已不存在");
            if(!git_reference_target(original) || !git_oid_equal(git_reference_target(original),&sourceHead) ||
               (active!=source && git_branch_is_checked_out(original)!=0))
                throw std::runtime_error("拣选前所在分支已变化或在其他工作树中打开");
            checkBranchEdit(repo,source);
        }
        Handle<git_reflog,git_reflog_free> log;
        if(git_reference_has_log(repo,ref.c_str())!=1 || git_reflog_read(log.out(),repo,ref.c_str())<0)
            throw std::runtime_error("缺少本次拣选的分支操作记录，无法撤销");
        auto entry=git_reflog_entry_byindex(log,0);
        if(!entry || !git_reflog_entry_message(entry) || message!=git_reflog_entry_message(entry) ||
           !git_oid_equal(git_reflog_entry_id_new(entry),&commit) ||
           (created?(git_reflog_entrycount(log)!=1 || !git_oid_is_zero(git_reflog_entry_id_old(entry))):
                    !git_oid_equal(git_reflog_entry_id_old(entry),&previous)))
            throw std::runtime_error("目标分支操作记录已变化，无法撤销拣选");
        auto next=commit;
        std::vector<git_oid> range;
        for(size_t i=0;i<count;++i) {
            Commit item;
            check(git_commit_lookup(item.out(),repo,&next),"拣选提交历史不完整");
            if(git_commit_parentcount(item)!=1)throw std::runtime_error("拣选提交历史已变化");
            range.push_back(next);
            next=*git_commit_parent_id(item,0);
        }
        Commit base;
        if(!git_oid_equal(&next,&previous) || git_commit_lookup(base.out(),repo,&previous)<0)
            throw std::runtime_error("无法核对拣选起点");
        checkRewriteRange(repo,range);
    };
    if(same) {
        installWorktree(result,repo,q,ref,&previous,"MyGitHub: undo cherry-pick",nullptr,
                        [&](git_transaction*) {verify(current);});
        return result;
    }
    if(current==target)reportCheckout(progress,CheckoutPhase::Checking);
    // A libgit2 transaction can write multiple refs in arbitrary order. Keep
    // both branch locks while switching HEAD first, so HEAD can never point
    // at a branch that has already been removed or moved to its old tip.
    using Transaction=Handle<git_transaction,git_transaction_free>;
    auto lock=[&](Transaction& tx,const char* name) {
        check(git_transaction_new(tx.out(),repo));
        check(git_transaction_lock_ref(tx,name),"分支正在被其他程序使用，请稍后重试");
    };
    Transaction headLock,sourceLock,targetLock,returnedHead;
    lock(headLock,"HEAD");
    lock(sourceLock,from.c_str());
    lock(targetLock,ref.c_str());
    auto now=local(git_repository_workdir(repo),{{"op","changes"}});
    if(!now.value("ok",false) || now.at("version")!=version || (current==target && !now.at("rows").empty()))
        throw std::runtime_error("工作区已变化，已停止撤销拣选");
    verify(current);
    if(created)checkPickDeletion(repo,target,now);
    // Keep the evidence intact until the ref deletion succeeds. libgit2 can
    // leave a reflog after transactional remove. Lock the name again before
    // cleaning it so a new branch or its log cannot be deleted by mistake.
    auto cleanCreationLog=[&] {
        Transaction cleanup;
        Ref existing;
        if(git_transaction_new(cleanup.out(),repo)<0 || git_transaction_lock_ref(cleanup,ref.c_str())<0 ||
           git_reference_lookup(existing.out(),repo,ref.c_str())!=GIT_ENOTFOUND)return false;
        if(git_reference_has_log(repo,ref.c_str())==0)return true;
        Handle<git_reflog,git_reflog_free> log;
        if(git_reflog_read(log.out(),repo,ref.c_str())<0 || git_reflog_entrycount(log)!=1)return false;
        auto entry=git_reflog_entry_byindex(log,0);
        return entry && git_reflog_entry_message(entry) && message==git_reflog_entry_message(entry) &&
            git_oid_is_zero(git_reflog_entry_id_old(entry)) && git_oid_equal(git_reflog_entry_id_new(entry),&commit) &&
            git_reflog_delete(repo,ref.c_str())==0;
    };
    auto finish=[&] {
        if(created)check(git_transaction_remove(targetLock,ref.c_str()));
        else check(git_transaction_set_target(targetLock,ref.c_str(),&previous,nullptr,"MyGitHub: undo cherry-pick"));
        check(git_transaction_commit(targetLock),"未能恢复拣选前的目标分支，请刷新并检查仓库");
        if(created) {
            result["deleted"]=target;
            if(!cleanCreationLog())result["warning"]="已撤销拣选，但未能安全清理原分支日志，请刷新核对。";
        }
    };
    if(current==target) {
        auto checkout="checkout: moving from "+target+" to "+source;
        check(git_transaction_set_symbolic_target(headLock,"HEAD",from.c_str(),nullptr,checkout.c_str()));
        Commit original;
        check(git_commit_lookup(original.out(),repo,&sourceHead));
        git_checkout_options options=GIT_CHECKOUT_OPTIONS_INIT;
        options.checkout_strategy=GIT_CHECKOUT_SAFE|GIT_CHECKOUT_DONT_OVERWRITE_IGNORED;
        LfsSwitch lfs(q,progress);
        check(lfs.checkout(repo,original,options),"本地文件阻止切回原分支，请检查工作区");
        reportCheckout(progress,CheckoutPhase::UpdatingHead);
        check(git_transaction_commit(headLock),"已检出文件，但未能切回原分支，请检查工作区和磁盘");
        try {
            lock(returnedHead,"HEAD");
            lfs.complete(repo,result);
            verify(source);
            if(created) {
                auto returned=local(git_repository_workdir(repo),{{"op","changes"}});
                if(!returned.value("ok",false))throw std::runtime_error("无法核对新分支状态");
                checkPickDeletion(repo,target,returned);
            }
            finish();
        } catch(const std::exception& e) {
            throw std::runtime_error("已切回 "+source+"，撤销未完成。"+e.what());
        }
    } else finish();
    return result;
}
