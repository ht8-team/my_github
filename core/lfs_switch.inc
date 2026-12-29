// The normal checkout compares disk bytes with the Git blob. A hydrated LFS
// file has deliberately different bytes. Adapt only the comparison baseline
// for paths actually changing between commits. Never publish this index.
namespace {
bool ordinaryMode(unsigned mode) {
    return mode==GIT_FILEMODE_BLOB || mode==GIT_FILEMODE_BLOB_EXECUTABLE;
}
bool autoRestoreAllowed(git_repository* repo) {
    wchar_t skip[16]{};
    auto n=GetEnvironmentVariableW(L"GIT_LFS_SKIP_SMUDGE",skip,16);
    if(n && (n>=16 || (wcscmp(skip,L"0") && _wcsicmp(skip,L"false") &&
        _wcsicmp(skip,L"off") && _wcsicmp(skip,L"no"))))return false;
    // Avoid guessing at the semantics of path lists, custom object stores,
    // or a separate tracked LFS configuration. Manual checkout remains explicit.
    auto configPath=fs::u8path(git_repository_workdir(repo))/L".lfsconfig";
    if(GetFileAttributesW(configPath.c_str())!=INVALID_FILE_ATTRIBUTES || GetLastError()!=ERROR_FILE_NOT_FOUND)return false;
    Handle<git_config,git_config_free> config;
    check(git_repository_config_snapshot(config.out(),repo));
    const char* value=nullptr;
    for(auto key:{"lfs.storage","lfs.fetchinclude","lfs.fetchexclude"})
        if(git_config_get_string(&value,config,key)!=GIT_ENOTFOUND)return false;
    for(auto key:{"filter.lfs.smudge","filter.lfs.process"}) {
        int rc=git_config_get_string(&value,config,key);
        if(rc==GIT_ENOTFOUND)continue;
        if(rc || !value || std::string_view(value).find("--skip")!=std::string_view::npos)return false;
    }
    return true;
}
void outgoingFile(git_repository* repo,git_index* index,git_tree* before,const git_diff_delta& delta,
                  worktree::Index& comparison) {
    const auto& prior=delta.old_file;
    if(!ordinaryMode(prior.mode) || !lfsFilter(repo,prior.path,true))return;
    auto pointer=indexPointer(repo,prior.id);
    if(!pointer || !pointer->size)return;
    const std::string name=prior.path;
    auto staged=worktree::indexed(index,name);
    require(staged==worktree::entry(&prior.id,prior.mode) && lfsFilter(repo,prior.path,false),
            "目标会更改已暂存的 LFS 文件或属性，请先提交或取消暂存");
    Content expected{pointer->oid,pointer->size};
    auto path=worktree::checkedPath(fs::u8path(git_repository_workdir(repo)),name);
    File disk;
    require(disk.open(path,GENERIC_READ),"工作区有已删除的 LFS 文件，请先确认删除或恢复原件");
    if(samePointer(disk,expected))return;
    LARGE_INTEGER length{};
    require(GetFileSizeEx(disk.h,&length) && uint64_t(length.QuadPart)==expected.size &&
            readFile(disk).hash==expected.hash,"LFS 原件已修改，请先暂存并提交，原件保持不变");
    // A missing cache may mean this is the last local copy. Preserve it
    // before allowing a checkout to remove or replace the verified original.
    defaultStorage(repo);
    auto object=objectPath(repo,expected.hash,true);
    File cache;
    if(!verifyObject(cache,object,expected))storeObject(disk,cache,object,expected);
    unsigned status=0;
    check(git_status_file(&status,repo,prior.path),"无法核对 LFS 文件状态");
    if(!(status&GIT_STATUS_WT_MODIFIED))return;
    if(!comparison.ptr) {
        check(git_index_new(comparison.out()));
        check(git_index_set_caps(comparison,git_index_caps(index)));
        check(git_index_read_tree(comparison,before),"无法建立 LFS 检出基准");
    }
    git_index_entry entry{};
    entry.path=prior.path;entry.mode=prior.mode;
    check(git_odb_hashfile(&entry.id,worktree::utf(path).c_str(),GIT_OBJECT_BLOB),"无法核对原件的 Git 内容");
    require(!git_oid_equal(&entry.id,&delta.new_file.id),"目标把原件改为普通 Git 文件，请先用 Git LFS 工具完成切换");
    check(git_index_add(comparison,&entry),"无法核对 LFS 检出基准");
}
}

int LfsSwitch::checkout(git_repository* repo,git_commit* dest,git_checkout_options options) {
    target=*git_commit_id(dest);
    Commit head;
    git_oid current{};
    check(git_reference_name_to_id(&current,repo,"HEAD"));
    check(git_commit_lookup(head.out(),repo,&current));
    Tree before,after;
    check(git_commit_tree(before.out(),head));
    check(git_commit_tree(after.out(),dest));
    Handle<git_diff,git_diff_free> diff;
    git_diff_options opts=GIT_DIFF_OPTIONS_INIT;
    opts.flags=GIT_DIFF_SKIP_BINARY_CHECK|GIT_DIFF_INCLUDE_TYPECHANGE;
    check(git_diff_tree_to_tree(diff.out(),repo,before,after,&opts),"无法核对检出变更");
    worktree::Index index,comparison;
    check(git_repository_index(index.out(),repo));
    for(size_t i=0;i<git_diff_num_deltas(diff);++i) {
        auto delta=git_diff_get_delta(diff,i);
        outgoingFile(repo,index,before,*delta,comparison);
        if(ordinaryMode(delta->new_file.mode))updates.emplace_back(delta->new_file.path,delta->new_file.id);
    }
    if(comparison.ptr)options.baseline_index=comparison;
    return git_checkout_tree(repo,reinterpret_cast<git_object*>(dest),&options);
}

// Only run after the requested HEAD transition succeeds. If materialization
// fails, report it separately: retrying an already completed merge is unsafe.
void LfsSwitch::complete(git_repository* repo,Json& result,bool newTree) {
    if(!newTree && updates.empty())return;
    size_t restored=0,pending=0;
    try {
        worktree::Index index;
        check(git_repository_index(index.out(),repo));
        check(git_index_read(index,1));
        check(git_attr_cache_flush(repo));
        if(newTree) {
            for(size_t i=0;i<git_index_entrycount(index);++i) {
                auto e=git_index_get_byindex(index,i);
                if(ordinaryMode(e->mode))updates.emplace_back(e->path,e->id);
            }
        }
        Json files=Json::array();
        for(const auto& [name,id]:updates) {
            if(!lfsFilter(repo,name.c_str(),true))continue;
            auto pointer=indexPointer(repo,id);
            if(!pointer || !pointer->size)continue;
            auto entry=git_index_get_bypath(index,name.c_str(),0);
            if(!entry || name!=entry->path || !git_oid_equal(&entry->id,&id)) {++pending;continue;}
            files.push_back({{"path",name},{"sha256",pointer->oid},{"bytes",pointer->size},{"absent",false},{"issue",""}});
        }
        if(files.empty() && !pending)return;
        if(!automatic || !autoRestoreAllowed(repo)) {
            result["lfsSkipped"]=files.size()+pending;
            return;
        }
        worktree::IndexLock lock;
        lock.acquire(index,Json{{"index",oid(git_index_checksum(index))}});
        git_oid now{};
        require(git_reference_name_to_id(&now,repo,"HEAD")==0 && git_oid_equal(&now,&target) &&
                !git_index_has_conflicts(index) && git_repository_state(repo)==GIT_REPOSITORY_STATE_NONE,
                "检出后仓库已变化");
        Json refreshed=Json::array();
        for(const auto& file:files) {
            try {restoreObject(repo,index,file);}
            catch(const std::exception&){++pending;continue;}
            ++restored;
            // Checkout cached the size and timestamps of the pointer. Invalidate
            // only that stat record so Git can compare the restored file through
            // its clean filter. Keep the pointer ID and mode in the real index.
            auto name=file.at("path").get<std::string>();
            auto entry=worktree::indexed(index,name);
            lock.set(repo,name,entry,nullptr);
            refreshed.push_back({{"path",name},{"cleanIndex",entry}});
        }
        lock.prepare(index,refreshed,false);
        lock.publish();
    } catch(const std::exception&) {result["lfsIncomplete"]=true;}
    if(restored)result["lfsRestored"]=restored;
    if(pending)result["lfsPending"]=pending;
}
