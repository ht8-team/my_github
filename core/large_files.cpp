#include "large_files.hpp"
#include <openssl/sha.h>
#include <array>
#include <charconv>
#include <filesystem>
#include <fstream>
#ifdef _WIN32
#include <windows.h>
#endif

namespace mygh::gitdetail {
namespace fs=std::filesystem;
namespace {
constexpr uint64_t warningBytes=50ull*1024*1024,limitBytes=100ull*1024*1024;
bool ordinary(const fs::path& path,bool folder) {
#ifdef _WIN32
    auto attributes=GetFileAttributesW(path.c_str());
    if(attributes==INVALID_FILE_ATTRIBUTES || (attributes&FILE_ATTRIBUTE_REPARSE_POINT))return false;
#endif
    auto type=fs::symlink_status(path);
    return folder?fs::is_directory(type):fs::is_regular_file(type);
}
std::string digest(const std::vector<unsigned char>& bytes) {
    unsigned char hash[SHA256_DIGEST_LENGTH]{};
    if(!SHA256(bytes.data(),bytes.size(),hash))return {};
    std::string hex;
    for(auto b:hash) {
        constexpr char digits[]="0123456789abcdef";
        hex+=digits[b>>4];hex+=digits[b&15];
    }
    return hex;
}
bool validOid(std::string_view id) {
    return id.size()==64 && id.find_first_not_of("0123456789abcdef")==id.npos;
}
bool readPointer(git_repository* repo,const git_diff_file& file,bool staged,uint64_t size) {
    if(!size)return true; // Git LFS leaves empty files unchanged.
    if(size>=1024)return false;
    if(staged) {
        Handle<git_blob,git_blob_free> blob;
        check(git_blob_lookup(blob.out(),repo,&file.id),"无法核对暂存的 LFS 文件");
        return git_blob_rawsize(blob)==size &&
            lfsPointer({static_cast<const char*>(git_blob_rawcontent(blob)),size_t(size)}).has_value();
    }
    auto path=fs::u8path(git_repository_workdir(repo));
    auto relative=fs::u8path(file.path);
    if(relative.has_root_path() || relative.empty())return false;
    const auto target=path/relative;
    for(const auto& part:relative) {
        if(part==".." || part==".")return false;
        path/=part;
        if(!ordinary(path,path!=target))return false;
    }
    std::ifstream input(path,std::ios::binary);
    std::string text(size_t(size),'\0');
    return input.read(text.data(),std::streamsize(size)) && input.peek()==EOF && lfsPointer(text).has_value();
}
}
std::optional<LfsPointer> lfsPointer(std::string_view text) {
    constexpr std::string_view prefix="version https://git-lfs.github.com/spec/v1\noid sha256:";
    if(text.size()>=1024 || !text.starts_with(prefix) || !text.ends_with('\n'))return {};
    text.remove_prefix(prefix.size());
    auto id=text.substr(0,64);
    if(!validOid(id))return {};
    text.remove_prefix(64);
    if(!text.starts_with("\nsize "))return {};
    text.remove_prefix(6);
    if(text.size()<2 || (text.front()=='0' && text.size()>2))return {};
    text.remove_suffix(1);
    uint64_t size{};
    auto end=text.data()+text.size();
    auto parsed=std::from_chars(text.data(),end,size);
    if(parsed.ec!=std::errc{} || parsed.ptr!=end)return {};
    return LfsPointer{std::string(id),size};
}
bool cachedLfsImage(std::vector<unsigned char>& bytes,git_repository* repo,const LfsPointer& p,size_t limit) {
    if(!p.size || p.size>limit || !validOid(p.oid))return false;
    // The only lookup is under this common Git directory. Never follow
    // storage overrides or remote URLs embedded in repository configuration.
    auto path=fs::u8path(git_repository_commondir(repo));
    for(auto& part:std::array<std::string,4>{"lfs","objects",p.oid.substr(0,2),p.oid.substr(2,2)}) {
        path/=part;
        if(!ordinary(path,true))return false;
    }
    path/=p.oid;
    if(!ordinary(path,false) || fs::file_size(path)!=p.size)return false;
    std::ifstream input(path,std::ios::binary);
    std::vector<unsigned char> content(size_t(p.size));
    if(!input.read(reinterpret_cast<char*>(content.data()),std::streamsize(p.size)) ||
       input.peek()!=EOF || digest(content)!=p.oid)return false;
    bytes.swap(content);
    return true;
}
bool lfsFilter(git_repository* repo,const char* path,bool staged) {
    const char* filter=nullptr;
    check(git_attr_get(&filter,repo,staged?GIT_ATTR_CHECK_INDEX_ONLY:GIT_ATTR_CHECK_FILE_THEN_INDEX,
                       path,"filter"),"无法读取 Git 文件属性，请核对 .gitattributes");
    return GIT_ATTR_HAS_VALUE(filter) && std::string_view(filter)=="lfs";
}
void inspectSize(Json& row,git_repository* repo,const git_diff_delta* delta,bool staged) {
    const auto& file=delta->new_file;
    if(delta->status==GIT_DELTA_DELETED ||
       (file.mode!=GIT_FILEMODE_BLOB && file.mode!=GIT_FILEMODE_BLOB_EXECUTABLE))return;
    uint64_t size{};
    if(staged) {
        // Staged blobs can differ completely from what is on disk. Stat
        // fields in an index entry may also be zero for a partial commit.
        Handle<git_odb,git_odb_free> db;
        size_t bytes=0;
        git_object_t kind{};
        check(git_repository_odb(db.out(),repo));
        check(git_odb_read_header(&bytes,&kind,db,&file.id),"无法读取暂存文件大小");
        if(kind!=GIT_OBJECT_BLOB)return;
        size=bytes;
    } else {
        auto path=fs::u8path(git_repository_workdir(repo))/fs::u8path(file.path);
#ifdef _WIN32
        // Query both values in one operation. A second save can change a
        // displayed patch without changing the path, Git status or byte count.
        WIN32_FILE_ATTRIBUTE_DATA data{};
        if(GetFileAttributesExW(path.c_str(),GetFileExInfoStandard,&data) &&
           !(data.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))) {
            size=(uint64_t(data.nFileSizeHigh)<<32)|data.nFileSizeLow;
            if(row.contains("path")) {
                row["worktreeBytes"]=size;
                row["worktreeTime"]=(uint64_t(data.ftLastWriteTime.dwHighDateTime)<<32)|data.ftLastWriteTime.dwLowDateTime;
            }
        } else
#endif
        size=fs::file_size(path);
    }
    if(lfsFilter(repo,file.path,staged)) {
        row["lfs"]=true;
        row["lfsRaw"]=!readPointer(repo,file,staged,size);
    }
    if(size>warningBytes) {
        row["largeBytes"]=size;
        row["overLimit"]=size>limitBytes;
    }
}
void checkFileWrite(git_repository* repo,const git_diff_delta* delta,bool staged,const Json* selection) {
    Json info=Json::object();
    inspectSize(info,repo,delta,staged);
    if(info.value("lfsRaw",false))
        throw std::runtime_error("此文件由 Git LFS 管理，请先用 Git LFS 暂存原件，再刷新并提交指针");
    if(selection && info.value("largeBytes",0ULL)!=selection->value("reviewBytes",0ULL))
        throw std::runtime_error("所选大文件或大小已变化，请刷新并重新确认");
}
}
