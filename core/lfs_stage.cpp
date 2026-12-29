#include "large_files.hpp"
#include <openssl/evp.h>
#include <filesystem>
#include <fstream>
#include <memory>
#ifdef _WIN32
#include "worktree_win.hpp"
#include "git_http.hpp"
#include "ssh.hpp"
#include <map>
#endif

namespace mygh::gitdetail {
namespace {
namespace fs=std::filesystem;
struct Content {
    std::string hash;
    uint64_t size=0;
    std::string pointer() const {
        return "version https://git-lfs.github.com/spec/v1\noid sha256:"+hash+"\nsize "+std::to_string(size)+"\n";
    }
};
// Hash a stable source in bounded chunks. Reuse the same stream for the
// original, a proposed cache object and validation of an existing object.
template<class Read,class Write>
Content streamBytes(Read read,Write write) {
    std::unique_ptr<EVP_MD_CTX,decltype(&EVP_MD_CTX_free)> ctx(EVP_MD_CTX_new(),EVP_MD_CTX_free);
    if(!ctx || EVP_DigestInit_ex(ctx.get(),EVP_sha256(),nullptr)!=1)
        throw std::runtime_error("无法初始化 Git LFS 校验");
    Content result;
    std::vector<unsigned char> buffer(256*1024);
    while(auto n=read(buffer.data(),buffer.size())) {
        if(EVP_DigestUpdate(ctx.get(),buffer.data(),n)!=1)throw std::runtime_error("无法校验 Git LFS 内容");
        write(buffer.data(),n);
        result.size+=n;
    }
    unsigned char bytes[EVP_MAX_MD_SIZE]{};
    unsigned length=0;
    if(EVP_DigestFinal_ex(ctx.get(),bytes,&length)!=1 || length!=32)
        throw std::runtime_error("Git LFS 校验失败");
    for(unsigned i=0;i<length;++i) {
        constexpr char digits[]="0123456789abcdef";
        result.hash+=digits[bytes[i]>>4];result.hash+=digits[bytes[i]&15];
    }
    return result;
}
#ifdef _WIN32
using worktree::require;
using worktree::File;
Content readFile(File& source,File* sink=nullptr,const std::atomic_bool* cancel=nullptr) {
    require(SetFilePointerEx(source.h,{},nullptr,FILE_BEGIN)!=FALSE,"无法定位 Git LFS 文件");
    return streamBytes([&](unsigned char* bytes,size_t size) {
        require(!cancel || !*cancel,"已取消 LFS 校验，未推送 Git 引用");
        DWORD count=0;
        require(ReadFile(source.h,bytes,DWORD(size),&count,nullptr)!=FALSE,"无法读取 Git LFS 文件");
        return count;
    },[&](const unsigned char* bytes,size_t size) {
        if(!sink)return;
        DWORD count=0;
        require(WriteFile(sink->h,bytes,DWORD(size),&count,nullptr) && count==size,"无法保存 Git LFS 对象，请检查磁盘空间");
    });
}
#endif
std::optional<LfsPointer> indexPointer(git_repository* repo,const git_oid& oid) {
    Handle<git_odb,git_odb_free> odb;
    size_t size=0;
    git_object_t kind{};
    if(git_repository_odb(odb.out(),repo) ||
       git_odb_read_header(&size,&kind,odb,&oid) || kind!=GIT_OBJECT_BLOB || !size || size>=1024)return {};
    Handle<git_blob,git_blob_free> blob;
    if(git_blob_lookup(blob.out(),repo,&oid) || git_blob_rawsize(blob)!=size)return {};
    return lfsPointer({static_cast<const char*>(git_blob_rawcontent(blob)),size});
}
}
bool hydratedMatch(git_repository* repo,const git_diff_delta* delta) {
    if(!delta || delta->status!=GIT_DELTA_MODIFIED || delta->old_file.mode!=delta->new_file.mode ||
       (delta->new_file.mode!=GIT_FILEMODE_BLOB && delta->new_file.mode!=GIT_FILEMODE_BLOB_EXECUTABLE) ||
       !delta->old_file.path || !delta->new_file.path || std::string_view(delta->old_file.path)!=delta->new_file.path)return false;
    try {
        auto name=delta->new_file.path;
        if(!lfsFilter(repo,name,false))return false;
        auto expected=indexPointer(repo,delta->old_file.id);
        if(!expected)return false;
        auto root=fs::u8path(git_repository_workdir(repo));
#ifdef _WIN32
        File source;
        if(!source.open(worktree::checkedPath(root,name),GENERIC_READ))return false;
        LARGE_INTEGER length{};
        if(!GetFileSizeEx(source.h,&length) || uint64_t(length.QuadPart)!=expected->size)return false;
        auto actual=readFile(source);
#else
        auto relative=fs::u8path(name);
        if(relative.has_root_path())return false;
        for(auto& part:relative) {
            if(part=="." || part=="..")return false;
            root/=part;
            if(fs::is_symlink(fs::symlink_status(root)))return false;
        }
        if(!fs::is_regular_file(root) || fs::file_size(root)!=expected->size)return false;
        auto stamp=fs::last_write_time(root);
        std::ifstream input(root,std::ios::binary);
        auto actual=streamBytes([&](unsigned char* bytes,size_t size) {
            input.read(reinterpret_cast<char*>(bytes),std::streamsize(size));
            if(input.bad() || (!input && !input.eof()))throw std::runtime_error("无法读取文件");
            return size_t(input.gcount());
        },[](const unsigned char*,size_t){});
        if(stamp!=fs::last_write_time(root))return false;
#endif
        return actual.size==expected->size && actual.hash==expected->oid;
    } catch(const std::runtime_error&) {return false;}
}

#ifdef _WIN32
namespace {
struct TemporaryObject {
    fs::path path;
    bool owns=false;
    ~TemporaryObject(){if(owns)DeleteFileW(path.c_str());}
};
void defaultStorage(git_repository* repo) {
    Handle<git_config,git_config_free> config;
    check(git_repository_config_snapshot(config.out(),repo));
    const char* value=nullptr;
    require(git_config_get_string(&value,config,"lfs.storage")==GIT_ENOTFOUND,
        "此仓库使用自定义 LFS 存储，请使用已配置的 Git LFS 工具");
}
fs::path objectPath(git_repository* repo,const std::string& hash,bool create) {
    auto root=fs::u8path(git_repository_commondir(repo));
    if(!root.has_filename())root=root.parent_path();
    auto attrs=GetFileAttributesW(root.c_str());
    require(attrs!=INVALID_FILE_ATTRIBUTES && !(attrs&FILE_ATTRIBUTE_REPARSE_POINT),"无法核对 Git 公共目录");
    return worktree::checkedPath(root,"lfs/objects/"+hash.substr(0,2)+"/"+hash.substr(2,2)+"/"+hash,create);
}
bool verifyObject(File& object,const fs::path& path,const Content& expected) {
    if(!object.open(path,GENERIC_READ))return false;
    LARGE_INTEGER size{};
    require(GetFileSizeEx(object.h,&size) && uint64_t(size.QuadPart)==expected.size &&
            readFile(object).hash==expected.hash,"本机同名 LFS 对象校验失败，未覆盖该对象");
    return true;
}
void storeObject(File& source,File& object,const fs::path& path,const Content& expected) {
    TemporaryObject temp{path};
    temp.path+=L".tmp-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetCurrentThreadId());
    {
        File output;
        output.open(temp.path,GENERIC_WRITE,CREATE_NEW);temp.owns=true;
        auto copied=readFile(source,&output);
        require(copied.hash==expected.hash && copied.size==expected.size && FlushFileBuffers(output.h),
                "Git LFS 对象写入未完成，请刷新后重试");
    }
    if(MoveFileExW(temp.path.c_str(),path.c_str(),MOVEFILE_WRITE_THROUGH))temp.owns=false;
    // A second client may have published the same object. Never replace it.
    require(verifyObject(object,path,expected),"无法保存 Git LFS 对象，请检查磁盘空间和权限");
}
}
Json stageLfs(git_repository* repo,git_index* index,const git_diff_delta* delta,const Json& request) {
    const bool apply=request.at("op")=="stageLfs";
    const std::string path=delta->new_file.path;
    require(!apply || request.value("confirmed",false),"请先确认要暂存的 LFS 对象");
    require((delta->status==GIT_DELTA_MODIFIED || delta->status==GIT_DELTA_UNTRACKED || delta->status==GIT_DELTA_ADDED) &&
            (delta->new_file.mode==GIT_FILEMODE_BLOB || delta->new_file.mode==GIT_FILEMODE_BLOB_EXECUTABLE) &&
            lfsFilter(repo,path.c_str(),false),"文件类型或 LFS 属性已变化，请刷新");
    require(lfsFilter(repo,path.c_str(),true),"请先暂存包含匹配 LFS 规则的 .gitattributes 文件");
    defaultStorage(repo);
    auto previous=worktree::indexed(index,path);
    auto mode=previous.is_null()?unsigned(delta->new_file.mode):previous.at("mode").get<unsigned>();
    File source;
    require(source.open(worktree::checkedPath(fs::u8path(git_repository_workdir(repo)),path),GENERIC_READ),
            "找不到要暂存的 LFS 原件");
    LARGE_INTEGER length{};
    require(GetFileSizeEx(source.h,&length) && length.QuadPart>0,"空文件请使用普通暂存");
    if(length.QuadPart<1024) {
        auto bytes=source.read(1024);
        std::string_view text(reinterpret_cast<const char*>(bytes.data()),bytes.size());
        require(!text.starts_with("version https://git-lfs.github.com/") && !text.starts_with("version https://hawser.github.com/"),
                "文件看起来是 LFS 指针，请先核对格式，避免重复转换");
    }
    auto data=readFile(source);
    require(data.size==uint64_t(length.QuadPart),"原件大小已变化，请刷新");
    Json plan={{"path",path},{"sha256",data.hash},{"bytes",data.size},{"mode",mode},{"previous",previous}};
    if(apply)require(request.at("plan")==plan,"原件或暂存版本已变化，请重新核对 SHA-256");
    auto target=objectPath(repo,data.hash,apply);
    File object;
    bool cached=verifyObject(object,target,data);
    if(!apply)return {{"plan",plan},{"cached",cached}};
    if(!cached)storeObject(source,object,target,data);
    auto pointer=data.pointer();
    git_oid id{};
    check(git_blob_create_from_buffer(&id,repo,pointer.data(),pointer.size()),"无法创建 Git LFS 指针");
    auto value=worktree::entry(&id,mode);
    require(previous!=value,"索引已指向相同内容，请刷新");
    // Hold the worktree and cache file open through atomic index publication.
    // No unselected staged content can be lost if another client changed it.
    const auto& version=request.at("version");
    Handle<git_transaction,git_transaction_free> refs;
    check(git_transaction_new(refs.out(),repo));
    check(git_transaction_lock_ref(refs,"HEAD"),"当前分支正在切换，请刷新");
    auto branch="refs/heads/"+version.value("branch","");
    check(git_transaction_lock_ref(refs,branch.c_str()),"当前分支正在更新，请刷新");
    worktree::verifyHead(repo,version);
    worktree::IndexLock lock;
    lock.acquire(index,version);
    lock.set(repo,path,value,nullptr);
    lock.prepare(index,Json::array({Json{{"path",path},{"cleanIndex",value}}}),false);
    lock.publish();
    return {{"path",path},{"sha256",data.hash},{"bytes",data.size},{"reused",cached}};
}

#include "lfs_checkout.inc"
#include "lfs_switch.inc"
#include "lfs_download.inc"
#include "lfs_upload.inc"
#endif
}
