#include "backup.hpp"
#include <zip.h>
#include <memory>
#include <stdexcept>

namespace mygh {
namespace {
struct Plaintext {
    std::string bytes;
    ~Plaintext() {
        volatile char* p=bytes.data();
        for (size_t i=0;i<bytes.size();++i) p[i]=0;
    }
};
[[noreturn]] void fail() { throw std::runtime_error("无法创建加密 ZIP"); }
}

std::vector<unsigned char> makeBackup(const Json& profiles, const std::string& password) {
    if (!profiles.is_array() || profiles.empty()) throw std::runtime_error("没有可备份的账号");
    if (password.empty() || password.find('\0')!=std::string::npos)
        throw std::runtime_error("请设置本次备份密码");
    if (!zip_encryption_method_supported(ZIP_EM_AES_256,1)) fail();
    Plaintext data;
    data.bytes = profiles.dump();
    data.bytes.insert(0,R"({"format":"MyGitHub","version":1,"profiles":)");
    data.bytes.push_back('}');
    using Source = std::unique_ptr<zip_source_t,decltype(&zip_source_free)>;
    using Archive = std::unique_ptr<zip_t,decltype(&zip_discard)>;
    Source buffer(zip_source_buffer_create(nullptr,0,0,nullptr),zip_source_free);
    if (!buffer) fail();
    Archive archive(zip_open_from_source(buffer.get(),ZIP_CREATE | ZIP_TRUNCATE,nullptr),zip_discard);
    if (!archive) fail();
    zip_source_keep(buffer.get());
    Source content(zip_source_buffer(archive.get(),data.bytes.data(),data.bytes.size(),0),zip_source_free);
    if (!content) fail();
    const auto file=zip_file_add(archive.get(),"profiles.json",content.get(),ZIP_FL_ENC_UTF_8);
    if (file<0) fail();
    content.release();
    if (zip_file_set_encryption(archive.get(),file,ZIP_EM_AES_256,password.c_str())!=0) fail();
    if (zip_close(archive.get())!=0) fail();
    archive.release();
    zip_stat_t st;
    zip_stat_init(&st);
    if (zip_source_stat(buffer.get(),&st)<0 || !(st.valid&ZIP_STAT_SIZE) ||
        !st.size || st.size>64*1024*1024) fail();
    std::vector<unsigned char> result(static_cast<size_t>(st.size));
    if (zip_source_open(buffer.get())<0) fail();
    auto count=zip_source_read(buffer.get(),result.data(),result.size());
    if (zip_source_close(buffer.get())<0 || count!=static_cast<zip_int64_t>(st.size)) fail();
    return result;
}
}
