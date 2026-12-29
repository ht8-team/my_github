#pragma once
#include <git2.h>
#include <filesystem>
#include <fstream>
#include <vector>
#ifdef _WIN32
#include <windows.h>
#endif

namespace mygh::gitdetail {
// Only for the selected worktree delta. Reject aliases and oversized files
// before allocating the preview and require the read to match the stat size.
inline bool readPreviewBytes(std::vector<unsigned char>& bytes,git_repository* repo,const char* path,size_t maxBytes,bool& oversized) {
    namespace fs=std::filesystem;
    if(!path || !git_repository_workdir(repo))return false;
    auto relative=fs::u8path(path);
    if(relative.empty() || relative.has_root_path())return false;
    auto file=fs::u8path(git_repository_workdir(repo));
    for(const auto& part:relative) {
        if(part==".." || part==".")return false;
        file/=part;
#ifdef _WIN32
        auto attributes=GetFileAttributesW(file.c_str());
        if(attributes==INVALID_FILE_ATTRIBUTES || (attributes&FILE_ATTRIBUTE_REPARSE_POINT))return false;
#endif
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
}
