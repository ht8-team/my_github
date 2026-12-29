#include "image_diff.hpp"
#include "git_handles.hpp"
#include "large_files.hpp"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string_view>

namespace mygh::gitdetail {
namespace {
namespace fs=std::filesystem;
constexpr size_t maxBytes=16*1024*1024;
bool candidate(const char* path) {
    std::string_view name(path);
    auto dot=name.rfind('.');
    if(dot==name.npos || name.size()-dot>5)return false;
    std::string ext(name.substr(dot));
    for(auto& c:ext)if(c>='A' && c<='Z')c+=('a'-'A');
    return ext==".png" || ext==".jpg" || ext==".jpeg" || ext==".bmp" ||
           ext==".gif" || ext==".ico" || ext==".tif" || ext==".tiff" ||
           ext==".webp" || ext==".avif" || ext==".dds";
}
bool loadWorktree(std::vector<unsigned char>& bytes,git_repository* repo,const char* path,bool& oversized) {
    auto relative=fs::u8path(path);
    if(relative.empty() || relative.has_root_path())return false;
    auto file=fs::u8path(git_repository_workdir(repo));
    for(const auto& part:relative) {
        if(part==".." || part==".")return false;
        file/=part;
        if(fs::is_symlink(fs::symlink_status(file)))return false;
    }
    if(!fs::is_regular_file(file) || fs::canonical(file)!=fs::canonical(fs::u8path(git_repository_workdir(repo)))/relative)
        return false;
    auto size=fs::file_size(file);
    if(size>maxBytes){oversized=true;return false;}
    if(!size)return false;
    std::ifstream stream(file,std::ios::binary);
    bytes.resize(static_cast<size_t>(size));
    return stream.read(reinterpret_cast<char*>(bytes.data()),bytes.size()) && stream.peek()==std::char_traits<char>::eof();
}
bool load(std::vector<unsigned char>& bytes,git_repository* repo,const git_diff_file& file,bool disk,bool& oversized) {
    if(file.mode!=GIT_FILEMODE_BLOB && file.mode!=GIT_FILEMODE_BLOB_EXECUTABLE)return false;
    if(disk)return loadWorktree(bytes,repo,file.path,oversized);
    Handle<git_odb,git_odb_free> db;
    git_object_t type{};
    size_t size=0;
    if(git_repository_odb(db.out(),repo) || git_odb_read_header(&size,&type,db,&file.id) ||
       type!=GIT_OBJECT_BLOB || !size)return false;
    if(size>maxBytes){oversized=true;return false;}
    Handle<git_blob,git_blob_free> blob;
    if(git_blob_lookup(blob.out(),repo,&file.id) || git_blob_rawsize(blob)!=size)return false;
    auto start=static_cast<const unsigned char*>(git_blob_rawcontent(blob));
    bytes.assign(start,start+size);return true;
}
}
bool readImageDiff(ImageDiff* output,git_repository* repo,const git_diff_delta* delta,bool worktree) {
    if(!output || !delta || !delta->new_file.path || !candidate(delta->new_file.path))return false;
    bool added=delta->status==GIT_DELTA_ADDED || delta->status==GIT_DELTA_UNTRACKED;
    bool deleted=delta->status==GIT_DELTA_DELETED;
    if(!added && !deleted && delta->status!=GIT_DELTA_MODIFIED &&
       delta->status!=GIT_DELTA_RENAMED && delta->status!=GIT_DELTA_COPIED)return false;
    ImageDiff pair;
    try {
        if(!added && !load(pair.before,repo,delta->old_file,false,output->oversized))return output->oversized;
        if(!deleted && !load(pair.after,repo,delta->new_file,worktree,output->oversized))return output->oversized;
        for(auto bytes:{&pair.before,&pair.after}) {
            if(bytes->empty() || bytes->size()>=1024)continue;
            auto pointer=lfsPointer({reinterpret_cast<const char*>(bytes->data()),bytes->size()});
            if(!pointer)continue;
            if(!cachedLfsImage(*bytes,repo,*pointer,maxBytes)) {
                output->lfsIssue=pointer->size>maxBytes?"Git LFS 原图超过 16 MiB，已保留指针预览。":
                    "未找到校验通过的 Git LFS 本地原图，已保留指针预览。";
                return false;
            }
            if(bytes==&pair.before)pair.cachedBefore=true;
            else pair.cachedAfter=true;
        }
    } catch(const fs::filesystem_error&){return false;}
    // Keep text previews when any version is not an image.
    for(auto& bytes:{&pair.before,&pair.after}) {
        if(bytes->empty())continue;
        std::string_view data(reinterpret_cast<const char*>(bytes->data()),bytes->size());
        if(data.size()>=12 && ((data.starts_with("RIFF") && data.substr(8,4)=="WEBP") ||
           data.substr(4,8)=="ftypavif" || data.substr(4,8)=="ftypavis"))continue;
        if(data.starts_with("DDS ") && data.size()>=128 && data[4]==124)continue;
        if(data.starts_with("BM") && data.size()>=26 && data[7]==0 && data[9]==0)continue;
        if(!data.starts_with("\x89PNG\r\n\x1a\n") && !data.starts_with("\xff\xd8\xff") &&
           !data.starts_with("GIF87a") && !data.starts_with("GIF89a") &&
           !data.starts_with(std::string_view("\0\0\1\0",4)) &&
           !data.starts_with(std::string_view("II*\0",4)) && !data.starts_with(std::string_view("MM\0*",4)))
            return false;
    }
    *output=std::move(pair);
    return true;
}
}
