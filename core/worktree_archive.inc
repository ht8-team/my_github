// Included by worktrees.cpp so the same Git identity and directory checks
// apply to creation, renaming, removal and recovery.
namespace {
bool absentTreePath(const fs::path& p) {
    return fs::symlink_status(p).type()==fs::file_type::not_found;
}
std::string archiveHead(const fs::path& admin) {
    auto file=admin/"HEAD";
    if(!fs::is_regular_file(fs::symlink_status(file)) || fs::file_size(file)>4096)
        throw std::runtime_error("无法核对工作树的 HEAD");
    std::ifstream input(file,std::ios::binary);
    std::string ref;
    if(!std::getline(input,ref) || input.peek()!=EOF || ref.find('\0')!=ref.npos)
        throw std::runtime_error("工作树的 HEAD 无效");
    if(ref.ends_with('\r'))ref.pop_back();
    if(ref.starts_with("ref: refs/heads/") && validBranchName(ref.substr(16)))return ref;
    if(ref.size()==GIT_OID_HEXSZ && ref.find_first_not_of("0123456789abcdef")==ref.npos)return ref;
    throw std::runtime_error("只支持本地分支或分离 HEAD");
}
Json archiveState(git_repository* repo,const fs::path& admin,const fs::path& path,bool restoring) {
    for(auto name:{"locked","MERGE_HEAD","CHERRY_PICK_HEAD","REVERT_HEAD","rebase-merge","rebase-apply",
                   "sequencer","BISECT_LOG","modules"})
        if(!absentTreePath(admin/name))throw std::runtime_error("工作树已锁定、含子模块或有未完成的 Git 操作");
    // Resolve the archived commondir from its original registration location.
    // Git uses ../.. and libgit2 may write the absolute common directory.
    auto common=fs::u8path(git_repository_commondir(repo));
    auto file=admin/"commondir";
    if(!fs::is_regular_file(fs::symlink_status(file)) || fs::file_size(file)>32768)
        throw std::runtime_error("工作树的公共目录记录无效");
    std::ifstream stream(file,std::ios::binary);
    std::string link;
    if(!std::getline(stream,link) || stream.peek()!=EOF || link.find('\0')!=link.npos)
        throw std::runtime_error("无法核对工作树的公共目录");
    if(link.ends_with('\r'))link.pop_back();
    auto pointer=fs::u8path(link);
    if(pointer!=fs::path("../..") && (!localPath(pointer) || !same(pointer,common)))
        throw std::runtime_error("工作树已指向其他仓库");
    auto head=archiveHead(admin);
    auto branch=head.starts_with("ref: ")?head.substr(16):std::string{};
    git_oid tip{};
    if(!branch.empty()) {
        check(git_reference_name_to_id(&tip,repo,head.substr(5).c_str()),"找不到原本地分支");
        if(restoring) {
            Ref ref;
            check(git_branch_lookup(ref.out(),repo,branch.c_str(),GIT_BRANCH_LOCAL));
            if(git_branch_is_checked_out(ref)!=0)throw std::runtime_error("原分支已在其他工作树打开");
        }
    } else check(git_oid_fromstr(&tip,head.c_str()));
    Commit commit;
    check(git_commit_lookup(commit.out(),repo,&tip),"原提交已不可用");
    auto backlink=readTreeLink(admin/"gitdir","");
    if(pathText(fs::u8path(backlink))!=pathText(path/".git"))
        throw std::runtime_error("工作树的反向路径已变化");
    auto indexFile=admin/"index";
    if(!fs::is_regular_file(fs::symlink_status(indexFile)))throw std::runtime_error("无法核对工作树索引");
    Handle<git_index,git_index_free> index;
    check(git_index_open(index.out(),pathText(indexFile).c_str()),"无法读取工作树索引");
    if(git_index_has_conflicts(index))throw std::runtime_error("请先解决此工作树的冲突");
    Handle<git_odb,git_odb_free> odb;
    if(restoring)check(git_repository_odb(odb.out(),repo));
    for(size_t i=0;i<git_index_entrycount(index);++i) {
        auto item=git_index_get_byindex(index,i);
        if(item->mode==GIT_FILEMODE_COMMIT)throw std::runtime_error("暂不支持移除含子模块的工作树");
        if(restoring && !git_odb_exists(odb,&item->id))throw std::runtime_error("工作树索引中的 Git 对象已不可用，请保留恢复目录");
    }
    return {{"head",oid(&tip)},{"branch",branch},{"commondir",link},{"backlink",backlink},{"index",oid(git_index_checksum(index))},
            {"adminId",directoryId(admin)}};
}
Json checkoutSummary(const Json& key,const fs::path& path,const fs::path& admin) {
    auto marker=readTreeLink(path/".git","gitdir: ");
    if(!same(fs::u8path(marker),admin))throw std::runtime_error("目录不再指向原工作树");
    Repository target;
    check(git_repository_open_ext(target.out(),pathText(path).c_str(),GIT_REPOSITORY_OPEN_NO_SEARCH,nullptr));
    checkWorktree(target,key);
    if(git_repository_state(target)!=GIT_REPOSITORY_STATE_NONE)throw std::runtime_error("请先完成此工作树的 Git 操作");
    git_status_options options=GIT_STATUS_OPTIONS_INIT;
    options.flags=GIT_STATUS_OPT_INCLUDE_UNTRACKED|GIT_STATUS_OPT_INCLUDE_IGNORED;
    Handle<git_status_list,git_status_list_free> status;
    check(git_status_list_new(status.out(),target,&options),"无法检查未提交的内容");
    size_t tracked=0,untracked=0,ignored=0;
    for(size_t i=0;i<git_status_list_entrycount(status);++i) {
        auto flags=git_status_byindex(status,i)->status;
        if(flags&GIT_STATUS_IGNORED)++ignored;
        else if(flags&GIT_STATUS_WT_NEW)++untracked;
        else ++tracked;
    }
    return {{"directory",directoryId(path)},{"marker",marker},{"tracked",tracked},{"untracked",untracked},
            {"ignored",ignored},{"dirty",bool(tracked || untracked || ignored)}};
}
struct ArchiveMove {
    fs::path from,to;
};
// No recursive cleanup, including on failure. Never replace a path which
// appeared during recovery. On failure undo only moves that actually succeeded.
void performMoves(const std::vector<ArchiveMove>& moves) {
    size_t done=0;
    for(const auto& entry:moves) {
        if(!moveDirectoryExclusive(entry.from,entry.to)) {
            while(done) {
                const auto& prev=moves[--done];
                if(!moveDirectoryExclusive(prev.to,prev.from))
                    throw std::runtime_error("无法回退，请保留原路径和 mygithub-removed 中的内容，手动核对 Git 记录");
            }
            throw std::runtime_error("移动失败，请检查路径占用、写入权限和目录所在磁盘");
        }
        ++done;
    }
}
}
Json changeWorktreeRegistration(git_repository* repo,const Json& q) {
    bool restore=q.at("op")=="restoreWorktree",write=q.value("confirmed",false);
    const auto& key=restore?q.at("receipt").at("tree"):q.at("tree");
    auto missing=key.value("missingOnly",false);
    auto common=fs::u8path(pathText(fs::u8path(git_repository_commondir(repo))));
    auto path=fs::u8path(key.value("path","")),admin=fs::u8path(key.value("gitDir",""));
    if(key.value("common","")!=pathText(common) || !localPath(path) || !path.has_filename() ||
       admin.parent_path()!=common/"worktrees" || !admin.has_filename() || admin.filename()==".." || admin.filename()=="." ||
       pathText(admin)!=key.value("gitDir","") || pathText(path)!=key.value("path","") || inside(path,common) || inside(common,path))
        throw std::runtime_error("工作树位置或所属仓库已变化");
    directoryId(common/"worktrees");
    auto root=common/"mygithub-removed";
    if(!absentTreePath(root))directoryId(root);
    std::string id;
    if(restore)id=q.at("receipt").value("id","");
    else if(write)id=q.at("plan").at("receipt").value("id","");
    else {std::random_device rng;id=std::to_string(rng())+"-"+std::to_string(rng());}
    if(id.empty() || id.size()>32 || id.find_first_not_of("0123456789-")!=id.npos)
        throw std::runtime_error("恢复记录无效");
    auto slot=root/id,files=slot/"files",record=slot/"registration",marker=slot/"gitlink";
    auto origin=restore?record:admin;
    auto inspect=[&] {
        Json plan={{"source",identity(repo)},{"restore",restore}};
        Json receipt={{"tree",key},{"id",id},{"commonId",directoryId(common)},{"parentId",directoryId(path.parent_path())}};
        auto rows=worktreeList(repo);
        if(restore) {
            directoryId(slot);
            if(!absentTreePath(admin) || !absentTreePath(path))throw std::runtime_error("原目录或 Git 记录已被占用，不会覆盖");
            receipt["state"]=archiveState(repo,record,path,true);
            checkReservations(repo,common,path,receipt.at("state").value("branch",""));
            if(!missing) {
                auto details=q.at("receipt").at("details");
                if(details.at("directory")!=directoryId(files) || !absentTreePath(files/".git") ||
                   details.value("marker","")!=readTreeLink(marker,"gitdir: "))
                    throw std::runtime_error("恢复目录或 Git 链接已变化");
                receipt["details"]=std::move(details);
            }
            if(receipt!=q.at("receipt"))throw std::runtime_error("分支、索引或原目录已变化，请核对本地恢复目录");
        } else {
            auto found=std::find_if(rows.begin(),rows.end(),[&](const Json& row){
                auto field=missing?"missingTree":"identity";
                return row.contains(field) && row.at(field)==key;
            });
            if(found==rows.end() || found->at("main")==true || found->at("locked")==true)
                throw std::runtime_error("工作树已变化或被锁定，请刷新列表");
            if(found->at("current")==true) {
                if(rows.empty() || rows.front().at("main")!=true || !rows.front().contains("identity"))
                    throw std::runtime_error("找不到可以切回的主工作树");
                plan["fallback"]=rows.front();
            }
            if(!absentTreePath(slot))throw std::runtime_error("恢复目录已存在，请重试");
            for(const auto& other:rows)if(other!=*found && inside(fs::u8path(other.value("path","")),path))
                throw std::runtime_error("目录下还有其他工作树");
            receipt["state"]=archiveState(repo,admin,path,false);
            if(missing) {
                if(q.contains("checkoutBranch") && (receipt.at("state").at("branch")!=q.at("checkoutBranch") ||
                   receipt.at("state").at("head")!=q.at("checkoutTip")))
                    throw std::runtime_error("分支或提交已变化，未移除登记记录，请重新选择分支");
                if(!absentTreePath(path))throw std::runtime_error("目录已重新出现，请刷新");
            } else receipt["details"]=checkoutSummary(key,path,admin);
        }
        plan["receipt"]=std::move(receipt);
        return plan;
    };
    auto plan=inspect();
    if(!write)return {{"plan",plan}};
    if(!q.contains("plan") || q.at("plan")!=plan)throw std::runtime_error("工作树状态已变化，请重新预览");
    if(!restore && !missing && plan.at("receipt").at("details").at("dirty")==true && !q.value("includeChanges",false))
        throw std::runtime_error("请明确确认保留并移走未提交的内容");
    TreeLock indexLock(origin/"index.lock"),headLock(origin/"HEAD.lock"),linkLock(origin/"gitdir.lock");
    if(inspect()!=plan)throw std::runtime_error("工作树状态已变化，请刷新");
    std::vector<ArchiveMove> moves;
    if(!restore) {
        if(absentTreePath(root))fs::create_directory(root);
        directoryId(root);
        if(!fs::create_directory(slot))throw std::runtime_error("无法新建恢复目录");
        if(!missing){moves.push_back({path,files});moves.push_back({files/".git",marker});}
        moves.push_back({admin,record});
    } else {
        if(!missing){moves.push_back({marker,files/".git"});moves.push_back({files,path});}
        moves.push_back({record,admin});
    }
    auto relocated=restore?admin:record;
    auto indexDest=relocated/"index.lock",headDest=relocated/"HEAD.lock",linkDest=relocated/"gitdir.lock";
    try {performMoves(moves);}
    catch(...) {
        if(!restore){std::error_code ec;fs::remove(slot,ec);}
        throw;
    }
    indexLock.file.swap(indexDest);headLock.file.swap(headDest);linkLock.file.swap(linkDest);
    if(restore){std::error_code ec;fs::remove(slot,ec);}
    return {{"receipt",plan.at("receipt")},{"archive",pathText(slot)}};
}
