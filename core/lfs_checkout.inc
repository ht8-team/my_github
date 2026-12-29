// Included by lfs_stage.cpp to share the pointer parser, disk checks and
// streaming hash implementation. No filters, hooks or network are invoked.
namespace {
bool samePointer(File& file,const Content& expected) {
    auto text=expected.pointer();
    LARGE_INTEGER size{};
    require(GetFileSizeEx(file.h,&size)!=FALSE,"无法核对工作区指针大小");
    if(uint64_t(size.QuadPart)!=text.size())return false;
    auto bytes=file.read(1024);
    return std::string_view(reinterpret_cast<const char*>(bytes.data()),bytes.size())==text;
}

bool standardLfsOrigin(git_repository* repo,git_index* index) {
    auto configPath=fs::u8path(git_repository_workdir(repo))/L".lfsconfig";
    if(git_index_get_bypath(index,".lfsconfig",0) ||
       GetFileAttributesW(configPath.c_str())!=INVALID_FILE_ATTRIBUTES || GetLastError()!=ERROR_FILE_NOT_FOUND)return false;
    Handle<git_config,git_config_free> config;
    check(git_repository_config_snapshot(config.out(),repo));
    const char* value=nullptr;
    for(auto key:{"lfs.url","remote.origin.lfsurl","lfs.remote","remote.lfsdefault","lfs.storage"})
        if(git_config_get_string(&value,config,key)!=GIT_ENOTFOUND)return false;
    return true;
}
Json checkoutCandidates(git_repository* repo,git_index* index) {
    Json files=Json::array();
    size_t skipped=0,unavailable=0;
    bool standard=standardLfsOrigin(repo,index);
    auto root=fs::u8path(git_repository_workdir(repo));
    for(size_t i=0;i<git_index_entrycount(index);++i) {
        auto e=git_index_get_byindex(index,i);
        if((e->mode!=GIT_FILEMODE_BLOB && e->mode!=GIT_FILEMODE_BLOB_EXECUTABLE) ||
           !lfsFilter(repo,e->path,true))continue;
        auto pointer=indexPointer(repo,e->id);
        if(!pointer || !pointer->size)continue;
        std::string name=e->path;
        Content expected{pointer->oid,pointer->size};
        Json row={{"path",name},{"bytes",expected.size},{"sha256",expected.hash},{"absent",false},{"issue",""}};
        try {
            worktree::indexed(index,name);
            require(lfsFilter(repo,name.c_str(),false),"工作区 LFS 属性已变化");
            File disk;
            bool exists=disk.open(worktree::checkedPath(root,name),GENERIC_READ);
            if(exists && !samePointer(disk,expected)){++skipped;continue;}
            row["absent"]=!exists;
            File cache;
            if(!cache.open(objectPath(repo,expected.hash,false),GENERIC_READ)) {
                if(standard && expected.size<=5ULL*1024*1024*1024)row["download"]=true;
                throw std::runtime_error(standard?"本机没有缓存":"请使用仓库配置的 LFS 工具");
            }
            LARGE_INTEGER size{};
            require(GetFileSizeEx(cache.h,&size) && uint64_t(size.QuadPart)==expected.size,"缓存大小不符");
        } catch(const std::runtime_error& error) {
            row["issue"]=error.what();++unavailable;
        }
        files.push_back(std::move(row));
    }
    return {{"files",std::move(files)},{"skipped",skipped},{"unavailable",unavailable}};
}

// Keep the checked pointer locked until the replacement has a name. Neither
// rename can replace a file created by another process, including on rollback.
struct FileNameChange {
    std::vector<unsigned char> data;
    explicit FileNameChange(const fs::path& target) {
        auto full=fs::absolute(target).native();
        auto bytes=full.size()*sizeof(wchar_t);
        data.resize(sizeof(FILE_RENAME_INFO)+bytes);
        auto name=reinterpret_cast<FILE_RENAME_INFO*>(data.data());
        name->ReplaceIfExists=FALSE;
        name->FileNameLength=DWORD(bytes);
        std::copy(full.begin(),full.end(),name->FileName);
    }
    bool apply(File& file) {
        return SetFileInformationByHandle(file.h,FileRenameInfo,
            data.data(),DWORD(data.size()))!=FALSE;
    }
};
struct PendingFile {
    File file;
    bool discard=false;
    ~PendingFile(){
        if(discard) {
            FILE_DISPOSITION_INFO remove{TRUE};
            SetFileInformationByHandle(file.h,FileDispositionInfo,&remove,sizeof remove);
        }
    }
};
void restoreObject(git_repository* repo,git_index* index,const Json& item) {
    auto name=item.at("path").get<std::string>();
    auto old=git_index_get_bypath(index,name.c_str(),0);
    require(old && name==old->path && !worktree::indexed(index,name).is_null() &&
            lfsFilter(repo,name.c_str(),true) && lfsFilter(repo,name.c_str(),false),
            "文件或 LFS 属性已变化");
    auto pointer=indexPointer(repo,old->id);
    require(pointer && pointer->size && item.at("sha256")==pointer->oid && item.at("bytes")==pointer->size &&
            item.at("issue")=="" && item.at("absent").is_boolean(),"索引中的 LFS 指针已变化");
    Content expected{pointer->oid,pointer->size};
    File cache;
    require(cache.open(objectPath(repo,expected.hash,false),GENERIC_READ),"本机缓存已移除");
    LARGE_INTEGER size{};
    require(GetFileSizeEx(cache.h,&size) && uint64_t(size.QuadPart)==expected.size,"缓存大小不符");
    auto root=fs::u8path(git_repository_workdir(repo));
    auto dest=worktree::checkedPath(root,name,item.at("absent").get<bool>());
    PendingFile previous;
    bool exists=previous.file.open(dest,GENERIC_READ|DELETE);
    require(exists!=item.at("absent").get<bool>() && (!exists || samePointer(previous.file,expected)),
            "工作区文件已变化，已保留当前内容");
    auto stem=L".mygh-lfs-"+std::to_wstring(GetCurrentProcessId())+L"-"+
        std::to_wstring(GetCurrentThreadId())+L"-"+std::to_wstring(GetTickCount64());
    auto temp=dest.parent_path()/(stem+L".tmp");
    auto backup=dest.parent_path()/(stem+L".ptr");
    PendingFile output;
    output.file.open(temp,GENERIC_WRITE|DELETE,CREATE_NEW);
    output.discard=true;
    auto actual=readFile(cache,&output.file);
    require(actual.size==expected.size && actual.hash==expected.hash,"缓存 SHA-256 不符，未替换工作区文件");
    require(FlushFileBuffers(output.file.h)!=FALSE,"无法写入原件，请检查磁盘空间");
    worktree::checkedPath(root,name);
    FileNameChange save(backup),publish(dest);
    if(exists)require(save.apply(previous.file),"无法保留原指针，请关闭占用文件的程序");
    if(!publish.apply(output.file)) {
        if(exists && !publish.apply(previous.file))
            throw std::runtime_error("目标路径已变化，原指针保留在 "+worktree::utf(backup));
        throw std::runtime_error("无法检出原件，未覆盖其他文件");
    }
    output.discard=false;
    previous.discard=exists;
}
// Clearing pointer stat data keeps Git's clean filter from treating the
// restored bytes as a local edit. Never stage the original as a Git blob.
void invalidatePointerStat(git_repository* repo,git_index* index,worktree::IndexLock& lock,
                           Json& refreshed,const Json& file) {
    auto name=file.at("path").get<std::string>();
    auto old=git_index_get_bypath(index,name.c_str(),0);
    if(old && !old->file_size && !old->mtime.seconds && !old->mtime.nanoseconds)return;
    auto entry=worktree::indexed(index,name);
    require(!entry.is_null(),"暂存区指针已变化");
    lock.set(repo,name,entry,nullptr);
    refreshed.push_back({{"path",name},{"cleanIndex",entry}});
}
}
Json checkoutLfs(git_repository* repo,git_index* index,const Json& request) {
    defaultStorage(repo);
    if(request.at("op")=="checkoutLfsPreview")return checkoutCandidates(repo,index);
    require(request.value("confirmed",false),"请先核对需要检出的 LFS 文件");
    const auto& files=request.at("files");
    require(files.is_array() && !files.empty() && files.size()<=git_index_entrycount(index),"请选择要检出的文件");
    std::set<std::string> names;
    for(const auto& item:files)
        require(names.insert(item.at("path").get<std::string>()).second,"不能重复选择同一路径");
    const auto& version=request.at("version");
    Handle<git_transaction,git_transaction_free> refs;
    check(git_transaction_new(refs.out(),repo));
    check(git_transaction_lock_ref(refs,"HEAD"),"当前分支正在切换，请刷新");
    auto branch="refs/heads/"+version.value("branch","");
    check(git_transaction_lock_ref(refs,branch.c_str()),"当前分支正在更新，请刷新");
    worktree::verifyHead(repo,version);
    worktree::IndexLock lock;
    lock.acquire(index,version);
    size_t done=0;
    Json failures=Json::array(),refreshed=Json::array();
    for(const auto& item:files) {
        try {restoreObject(repo,index,item);++done;}
        catch(const std::runtime_error& e) {
            failures.push_back({{"path",item.at("path")},{"issue",e.what()}});
            continue;
        }
        invalidatePointerStat(repo,index,lock,refreshed,item);
    }
    lock.prepare(index,refreshed,false);
    lock.publish();
    return {{"restored",done},{"failures",std::move(failures)}};
}
