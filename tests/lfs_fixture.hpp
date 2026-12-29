#pragma once
#include <openssl/sha.h>
#include <filesystem>
#include <fstream>
struct CacheSample {
    std::filesystem::path object;
    std::string pointer;
    CacheSample(const std::filesystem::path& root,const std::string& bytes) {
        unsigned char digest[SHA256_DIGEST_LENGTH]{};
        SHA256(reinterpret_cast<const unsigned char*>(bytes.data()),bytes.size(),digest);
        constexpr char hex[]="0123456789abcdef";
        std::string id;
        for(auto c:digest){id+=hex[c/16];id+=hex[c%16];}
        object=root/".git"/"lfs"/"objects"/id.substr(0,2)/id.substr(2,2)/id;
        std::filesystem::create_directories(object.parent_path());
        std::ofstream(object,std::ios::binary)<<bytes;
        pointer="version https://git-lfs.github.com/spec/v1\noid sha256:"+id+"\nsize "+std::to_string(bytes.size())+"\n";
    }
};
