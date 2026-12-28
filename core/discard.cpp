#include "discard.hpp"
#include "git_handles.hpp"
#include <windows.h>
#include <wincrypt.h>
#include <algorithm>
#include <filesystem>
#include <set>
#include <vector>

namespace mygh::gitdetail {
namespace {
namespace fs=std::filesystem;
using Bytes=std::vector<unsigned char>;
using Index=Handle<git_index,git_index_free>;
constexpr size_t limit=64*1024*1024;
void require(bool ok,const char* message) {
    if(!ok)throw std::runtime_error(message);
}
struct File {
    HANDLE h=INVALID_HANDLE_VALUE;
    File()=default;
    File(const File&)=delete;
    ~File(){if(h!=INVALID_HANDLE_VALUE)CloseHandle(h);}
    bool open(const fs::path& path,DWORD access,DWORD create=OPEN_EXISTING) {
        h=CreateFileW(path.c_str(),access,FILE_SHARE_READ,nullptr,create,FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
        if(h==INVALID_HANDLE_VALUE) {
            auto error=GetLastError();
            if(create==OPEN_EXISTING && (error==ERROR_FILE_NOT_FOUND || error==ERROR_PATH_NOT_FOUND))return false;
            throw std::runtime_error("文件无法访问或正被其他程序使用，已停止操作");
        }
        BY_HANDLE_FILE_INFORMATION info{};
        require(GetFileInformationByHandle(h,&info) && GetFileType(h)==FILE_TYPE_DISK && info.nNumberOfLinks==1 &&
            !(info.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY)),
            "仅支持普通文件，不处理目录、链接或重解析点");
        return true;
    }
    Bytes read(size_t remaining) {
        LARGE_INTEGER n{};
        require(GetFileSizeEx(h,&n) && n.QuadPart>=0 && static_cast<size_t>(n.QuadPart)<=remaining,
            "恢复数据过大，请分批选择文件");
        Bytes data(size_t(n.QuadPart));
        DWORD done{};
        require(data.empty() || (ReadFile(h,data.data(),DWORD(data.size()),&done,nullptr) && done==data.size()),
            "无法读取完整文件");
        return data;
    }
    void write(const Bytes& data) {
        DWORD done{};
        require(SetFilePointerEx(h,{},nullptr,FILE_BEGIN) &&
            (data.empty() || (WriteFile(h,data.data(),DWORD(data.size()),&done,nullptr) && done==data.size())) &&
            SetEndOfFile(h) && FlushFileBuffers(h),"文件写入失败，请检查磁盘空间");
    }
};
std::string utf(const fs::path& path) {
    auto u=path.u8string();return {u.begin(),u.end()};
}
fs::path checkedPath(const fs::path& root,const std::string& path,bool create=false) {
    auto relative=fs::u8path(path);
    require(!path.empty() && !relative.has_root_path() && path.find_first_of("\\:<>\"|?*")==path.npos &&
        path.find('\0')==path.npos && path.find("//")==path.npos,"文件路径无效");
    auto result=root;
    for(auto it=relative.begin();it!=relative.end();++it) {
        auto name=it->native();
        require(!name.empty() && name.back()!=L'.' && name.back()!=L' ' && _wcsicmp(name.c_str(),L".git") &&
            std::none_of(name.begin(),name.end(),[](wchar_t c){return c<32;}),"不支持该 Windows 文件名");
        result/=*it;
        auto attrs=GetFileAttributesW(result.c_str());
        if(attrs==INVALID_FILE_ATTRIBUTES) {
            auto error=GetLastError();
            require(error==ERROR_FILE_NOT_FOUND || error==ERROR_PATH_NOT_FOUND,"无法检查目标路径");
            if(create && std::next(it)!=relative.end())
                require(CreateDirectoryW(result.c_str(),nullptr)!=FALSE,"无法创建文件的上级目录");
        } else {
            require(!(attrs&FILE_ATTRIBUTE_REPARSE_POINT) &&
                bool(attrs&FILE_ATTRIBUTE_DIRECTORY)==(std::next(it)!=relative.end()),"不处理链接、子模块或文件与目录的替换");
        }
    }
    return result;
}
std::string fingerprint(const Bytes& data) {
    git_oid id{};
    check(git_odb_hash(&id,data.empty()?nullptr:data.data(),data.size(),GIT_OBJECT_BLOB));
    return oid(&id);
}
std::string digest(const Json& data) {
    return data.is_null()?"":fingerprint(data.get_binary());
}
Json disk(const fs::path& path,size_t& remaining) {
    File f;
    if(!f.open(path,GENERIC_READ))return nullptr;
    auto data=f.read(remaining);remaining-=data.size();
    return Json::binary(std::move(data));
}
Json entry(const git_oid* id,unsigned mode) {
    require(mode==GIT_FILEMODE_BLOB || mode==GIT_FILEMODE_BLOB_EXECUTABLE,"不处理子模块、链接或特殊 Git 条目");
    return {{"id",oid(id)},{"mode",mode}};
}
Json indexed(git_index* index,const std::string& name) {
    auto e=git_index_get_bypath(index,name.c_str(),0);
    if(!e)return nullptr;
    require(name==e->path && !(e->flags_extended&GIT_INDEX_ENTRY_EXTENDED_FLAGS) && !(e->flags&GIT_INDEX_ENTRY_VALID),
        "无法安全还原此暂存条目，请检查路径大小写、稀疏检出或索引标记");
    return entry(&e->id,e->mode);
}
Json committed(git_tree* base,const std::string& path) {
    if(!base)return nullptr;
    Handle<git_tree_entry,git_tree_entry_free> old;
    int rc=git_tree_entry_bypath(old.out(),base,path.c_str());
    if(rc==GIT_ENOTFOUND)return nullptr;
    check(rc);
    return entry(git_tree_entry_id(old),git_tree_entry_filemode(old));
}
Json contents(git_repository* repo,const Json& item,const char* checkout,size_t& remaining) {
    if(item.is_null())return nullptr;
    git_oid id{};
    check(git_oid_fromstr(&id,item.at("id").get_ref<const std::string&>().c_str()));
    Handle<git_blob,git_blob_free> blob;
    check(git_blob_lookup(blob.out(),repo,&id),"找不到文件对应的 Git 对象");
    auto size=git_blob_rawsize(blob);
    require(size<=remaining,"所选内容超过 64 MiB，请分批操作");
    struct Buffer {git_buf data=GIT_BUF_INIT;~Buffer(){git_buf_dispose(&data);}} buf;
    auto data=static_cast<const unsigned char*>(git_blob_rawcontent(blob));
    if(checkout) {
        git_blob_filter_options opts=GIT_BLOB_FILTER_OPTIONS_INIT;
        check(git_blob_filter(&buf.data,blob,checkout,&opts),"无法应用 Git 检出规则");
        data=reinterpret_cast<const unsigned char*>(buf.data.ptr);size=buf.data.size;
    }
    require(size<=remaining,"所选内容超过 64 MiB，请分批操作");
    remaining-=size;
    return Json::binary(size?Bytes(data,data+size):Bytes{});
}

// The saved payload contains the unfiltered worktree bytes and any staged
// blob that is not already protected by HEAD. Nothing is added to Git refs.
struct Protected {
    DATA_BLOB output{};
    ~Protected(){if(output.pbData){SecureZeroMemory(output.pbData,output.cbData);LocalFree(output.pbData);}}
    Bytes convert(Bytes& bytes,bool save) {
        DATA_BLOB input{DWORD(bytes.size()),bytes.data()};
        auto ok=save?CryptProtectData(&input,L"MyGitHub discard",nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&output):
            CryptUnprotectData(&input,nullptr,nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&output);
        require(ok!=FALSE,"无法使用当前 Windows 用户保护或读取恢复记录");
        return {output.pbData,output.pbData+output.cbData};
    }
};
fs::path latest(const fs::path& dir) {
    fs::path newest;
    if(fs::exists(dir))for(auto& f:fs::directory_iterator(dir))
        if(f.path().extension()==L".dpapi" && f.path()>newest)newest=f.path();
    require(!newest.empty(),"此账号在当前仓库、分支和提交上没有可恢复的记录");
    return newest;
}
Json load(const fs::path& path) {
    File f;require(f.open(path,GENERIC_READ),"恢复记录已移除");
    auto encrypted=f.read(limit+16*1024*1024);
    auto plain=Protected{}.convert(encrypted,false);
    return Json::from_cbor(plain);
}
fs::path save(const fs::path& dir,Bytes& payload) {
    auto encrypted=Protected{}.convert(payload,true);
    fs::create_directories(dir);
    FILETIME stamp{};GetSystemTimeAsFileTime(&stamp);
    auto path=dir/(std::to_wstring((uint64_t(stamp.dwHighDateTime)<<32)|stamp.dwLowDateTime)+L".dpapi");
    auto temp=path;temp+=L".tmp";
    {
        File f;f.open(temp,GENERIC_WRITE,CREATE_NEW);
        f.write(encrypted);
    }
    require(MoveFileExW(temp.c_str(),path.c_str(),MOVEFILE_WRITE_THROUGH)!=FALSE,"无法保存恢复记录，未丢弃文件");
    require(Json::to_cbor(load(path))==payload,"无法核对恢复记录，未丢弃文件");
    return path;
}

// Stage index edits on Git's conventional index.lock. The published index stays
// unchanged until every selected worktree file has been updated successfully.
struct IndexLock {
    fs::path dest,temp;
    bool owns=false,dirty=false;
    Index copy;
    ~IndexLock(){if(owns)DeleteFileW(temp.c_str());}
    void acquire(git_index* index,const Json& version) {
        require(git_index_path(index)!=nullptr,"找不到仓库索引");
        dest=fs::u8path(git_index_path(index));temp=dest;temp+=L".lock";
        if(fs::exists(dest)) {
            require(CopyFileW(dest.c_str(),temp.c_str(),TRUE)!=FALSE,"暂存区正被使用，请稍后重试");
            owns=true;
            check(git_index_open(copy.out(),utf(temp).c_str()),"无法检查暂存区");
            require(oid(git_index_checksum(copy))==version.value("index",""),"暂存区已变化，请刷新");
        } else {
            File empty;empty.open(temp,GENERIC_WRITE,CREATE_NEW);owns=true;
            require(!fs::exists(dest) && git_index_entrycount(index)==0 && git_oid_is_zero(git_index_checksum(index)),
                "暂存区已变化，请刷新");
        }
    }
    void set(git_repository* repo,const std::string& path,const Json& target,const Json& blob) {
        require(copy.ptr!=nullptr,"找不到待更新的暂存区");
        if(target.is_null())check(git_index_remove_bypath(copy,path.c_str()));
        else {
            git_index_entry e{};e.path=path.c_str();e.mode=target.at("mode").get<unsigned>();
            if(blob.is_binary()) {
                auto& bytes=blob.get_binary();
                check(git_blob_create_from_buffer(&e.id,repo,bytes.data(),bytes.size()));
                require(oid(&e.id)==target.value("id",""),"恢复的暂存内容与记录不符");
            } else check(git_oid_fromstr(&e.id,target.at("id").get_ref<const std::string&>().c_str()));
            check(git_index_add(copy,&e),"无法还原暂存内容");
        }
        dirty=true;
    }
    void publish() {
        if(!dirty)return;
        require(MoveFileExW(temp.c_str(),dest.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=FALSE,
                "无法更新索引，已停止操作");
        owns=false;
    }
    void prepare(git_index* original,const Json& files,bool restore) {
        if(!dirty)return;
        std::set<std::string> selected;
        size_t wanted=0;
        for(auto& item:files) {
            auto name=item.value("path","");
            selected.insert(name);
            auto& target=item.at(restore?"index":"cleanIndex");
            require(indexed(copy,name)==target,"选中文件之间存在索引路径冲突");
            if(!target.is_null())++wanted;
        }
        // Inserting a file at a directory path can evict other index entries.
        // Check every unselected entry before publishing the alternate index.
        for(size_t i=0;i<git_index_entrycount(original);++i) {
            auto old=git_index_get_byindex(original,i);
            if(selected.contains(old->path))continue;
            auto entry=git_index_get_bypath(copy,old->path,0);
            require(entry && entry->mode==old->mode && git_oid_equal(&entry->id,&old->id),
                "该操作会影响其他文件的暂存内容，已停止");
            ++wanted;
        }
        require(wanted==git_index_entrycount(copy),"暂存区路径发生冲突，已停止");
        check(git_index_write(copy),"无法准备暂存区更改");
    }
};

void replace(const fs::path& root,const std::string& name,const Json& expected,const Json& target) {
    if(expected==target)return;
    auto path=checkedPath(root,name,!target.is_null());
    File f;
    if(expected.is_null())f.open(path,GENERIC_WRITE|DELETE,CREATE_NEW);
    else {
        require(f.open(path,GENERIC_READ|(target.is_null()?DELETE:GENERIC_WRITE)) &&
                f.read(limit)==expected.get_binary(),"文件在操作期间发生变化，未覆盖新内容");
    }
    FILE_DISPOSITION_INFO remove{TRUE};
    if(target.is_null()) {
        require(SetFileInformationByHandle(f.h,FileDispositionInfo,&remove,sizeof remove)!=FALSE,
            "无法移除文件，请关闭使用该文件的程序");
        return;
    }
    try {f.write(target.get_binary());}
    catch(...) {
        if(expected.is_null())SetFileInformationByHandle(f.h,FileDispositionInfo,&remove,sizeof remove);
        else f.write(expected.get_binary());
        throw;
    }
}
void verifyHead(git_repository* repo,const Json& version) {
    Ref head;
    check(git_reference_lookup(head.out(),repo,"HEAD"));
    auto ref=git_reference_symbolic_target(head);
    require(ref && "refs/heads/"+version.value("branch","")==ref,"当前分支已变化");
    git_oid id{};
    int rc=git_reference_name_to_id(&id,repo,ref);
    require((rc==GIT_ENOTFOUND && version.at("head")=="") || (!rc && oid(&id)==version.value("head","")),
        "当前提交已变化");
}
}

Json changeFiles(git_repository* repo,git_index* index,git_tree* base,git_status_list* list,
                 const std::string& folder,const Json& q) {
    bool restore=q.value("restore",false),apply=q.at("op")=="changeFiles";
    auto version=q.at("version");
    auto root=fs::u8path(git_repository_workdir(repo));
    require(fs::equivalent(root,fs::u8path(folder)),"请打开工作区根目录");
    auto scope=Json{{"repo",utf(fs::canonical(fs::u8path(git_repository_path(repo))))},{"work",utf(fs::canonical(root))},
        {"owner",q.at("owner")},{"head",version.at("head")},{"branch",version.at("branch")}};
    auto dir=fs::u8path(q.at("recovery").get<std::string>())/blobId(scope.dump());
    require(dir.is_absolute(),"无法定位本机恢复目录");
    Handle<git_transaction,git_transaction_free> tx;
    IndexLock lock;
    if(apply) {
        require(q.value("confirmed",false),"请先核对选中的文件");
        check(git_transaction_new(tx.out(),repo));
        check(git_transaction_lock_ref(tx,"HEAD"),"其他程序正在切换分支");
        auto ref="refs/heads/"+version.value("branch","");
        check(git_transaction_lock_ref(tx,ref.c_str()),"其他程序正在修改当前分支");
        verifyHead(repo,version);
        lock.acquire(index,version);
    }
    fs::path record;
    Json snapshot={{"scope",scope},{"files",Json::array()}};
    auto paths=Json::array(),summary=Json::array();
    size_t remaining=limit,checkoutBudget=limit;
    std::vector<Json> clean;
    if(restore) {
        record=latest(dir);snapshot=load(record);
        require(snapshot.at("scope")==scope,"恢复记录不属于当前账号或工作区");
        for(const auto& item:snapshot.at("files")) {
            auto name=item.value("path","");
            auto work=disk(checkedPath(root,name),checkoutBudget);
            // After an interrupted batch some paths may already match their
            // original version. They need no write, but must not block others.
            auto staged=indexed(index,name);
            require((digest(work)==item.value("cleanWork","") || work==item.at("work")) &&
                (staged==item.at("cleanIndex") || staged==item.at("index")),
                "同名文件或暂存内容已有新变更，请先保留这些变更再恢复");
            clean.push_back(std::move(work));
        }
    } else {
        std::set<std::string> candidates,seen;
        for(size_t i=0;i<git_status_list_entrycount(list);++i) {
            auto item=git_status_byindex(list,i);
            for(auto delta:{item->head_to_index,item->index_to_workdir})if(delta)candidates.insert(delta->new_file.path);
        }
        for(const auto& path:q.at("paths")) {
            auto name=path.get<std::string>();
            require(candidates.contains(name) && seen.insert(name).second,"文件列表已变化，请重新选择");
            auto work=disk(checkedPath(root,name),remaining);
            auto stage=indexed(index,name),head=committed(base,name);
            auto stagedBytes=stage==head?Json(nullptr):contents(repo,stage,nullptr,remaining);
            auto replacement=contents(repo,head,name.c_str(),checkoutBudget);
            require(stage!=head || work!=replacement,"文件已还原或仅有属性变更，请刷新后重试");
            snapshot.at("files").push_back({{"path",name},{"work",std::move(work)},{"index",stage},
                {"stagedBytes",std::move(stagedBytes)},{"cleanWork",digest(replacement)},{"cleanIndex",head}});
            clean.push_back(std::move(replacement));
        }
        if(q.value("all",false))require(seen==candidates,"工作区的文件列表已变化，请刷新后重试");
    }
    auto& files=snapshot.at("files");
    require(!files.empty(),"没有选中可操作的文件");
    for(const auto& item:files) {
        auto name=item.value("path","");
        paths.push_back(name);
        bool staged=item.at("index")!=item.at("cleanIndex");
        const auto& baseline=clean.at(summary.size());
        const auto& work=item.at("work");
        auto action=baseline==work?"保留":(restore?work:baseline).is_null()?"移除":
            (restore?baseline:work).is_null()?"重建":"还原";
        summary.push_back({{"path",name},{"action",action},{"staged",staged}});
        if(apply && staged && (!restore || indexed(index,name)!=item.at("index")))
            lock.set(repo,name,item.at(restore?"index":"cleanIndex"),restore?item.at("stagedBytes"):Json(nullptr));
    }
    auto encoded=Json::to_cbor(snapshot);
    auto token=fingerprint(encoded);
    if(!apply)return {{"files",summary},{"review",token}};
    require(q.value("review","")==token,"文件在确认期间发生变化，请刷新后重新核对");
    lock.prepare(index,files,restore);
    if(!restore)record=save(dir,encoded);
    size_t done=0;
    auto change=[&](size_t i,bool reverse) {
        auto& item=files.at(i);
        const auto& work=item.at("work");
        replace(root,item.value("path",""),reverse?clean[i]:work,reverse?work:clean[i]);
    };
    try {
        for(;done<files.size();++done)change(done,restore);
        lock.publish();
    } catch(...) {
        bool failed=false;
        // A failed write can also fail while undoing its own partial output.
        // Never retire the verified backup unless all original bytes are back.
        if(done<files.size())try {
            auto& current=files.at(done);
            size_t budget=limit;
            failed=disk(checkedPath(root,current.value("path","")),budget)!=(restore?clean[done]:current.at("work"));
        } catch(...){failed=true;}
        while(done)try {change(--done,!restore);}catch(...){failed=true;}
        if(failed)throw std::runtime_error("部分文件无法回滚，已保留恢复记录，请检查工作区");
        if(!restore)DeleteFileW(record.c_str());
        throw;
    }
    Json result={{"paths",paths},{"restore",restore}};
    if(lock.dirty)result["index"]=oid(git_index_checksum(lock.copy));
    if(restore && !DeleteFileW(record.c_str()))result["warning"]="文件已恢复，无法移除本机记录";
    return result;
}
}
