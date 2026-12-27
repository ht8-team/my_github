#include "backup.hpp"
#include <zip.h>
#include <memory>
#include <set>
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

Json readBackup(const std::string& bytes,const std::string& password) {
    const auto reject=[] {throw std::runtime_error("备份密码错误或档案无效");};
    if(bytes.empty() || bytes.size()>64*1024*1024 || password.empty() || password.find('\0')!=std::string::npos)reject();
    std::unique_ptr<zip_source_t,decltype(&zip_source_free)> src(
        zip_source_buffer_create(bytes.data(),bytes.size(),0,nullptr),zip_source_free);
    if(!src)reject();
    std::unique_ptr<zip_t,decltype(&zip_discard)> z(
        zip_open_from_source(src.get(),ZIP_RDONLY|ZIP_CHECKCONS,nullptr),zip_discard);
    if(!z)reject();
    src.release();
    zip_stat_t st;
    zip_stat_init(&st);
    if(zip_get_num_entries(z.get(),0)!=1 || zip_stat_index(z.get(),0,0,&st)!=0 ||
       !st.name || std::string(st.name)!="profiles.json" || st.encryption_method!=ZIP_EM_AES_256 ||
       !st.size || st.size>16*1024*1024)reject();
    std::unique_ptr<zip_file_t,decltype(&zip_fclose)> file(
        zip_fopen_index_encrypted(z.get(),0,0,password.c_str()),zip_fclose);
    if(!file)reject();
    Plaintext plain;
    plain.bytes.resize(static_cast<size_t>(st.size)+1);
    size_t used=0;
    while(used<plain.bytes.size()) {
        auto n=zip_fread(file.get(),plain.bytes.data()+used,plain.bytes.size()-used);
        if(n<0)reject();
        if(!n)break;
        used+=static_cast<size_t>(n);
    }
    if(zip_fclose(file.release())!=0 || used!=st.size)reject();
    plain.bytes.resize(used);
    auto envelope=Json::parse(plain.bytes,[&](int depth,Json::parse_event_t,Json&){
        if(depth>4)reject();
        return true;
    });
    if(envelope.at("format")!="MyGitHub" || envelope.at("version")!=1)reject();
    auto& list=envelope.at("profiles");
    if(!list.is_array() || list.empty() || list.size()>500)reject();
    std::set<std::string> ids;
    for(auto& p:list) {
        if(!p.is_object() || p.dump().size()>512*1024)reject();
        for(const auto& [key,value]:p.items()) {
            if(key=="port") {
                if(!value.is_number_integer() || value<0 || value>65535)reject();
            } else if(!value.is_string() || value.get_ref<const std::string&>().find('\0')!=std::string::npos)reject();
        }
        auto id=p.value("id",""),mode=p.value("mode","direct"),login=p.value("login","");
        if(!ids.insert(id).second || (mode!="direct" && mode!="http" && mode!="socks5"))reject();
        if(mode!="direct" && (p.value("port",0)==0 || p.value("host","").empty()))reject();
        const std::string allowed="abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-._";
        if(p.contains("sshRepo")) {
            auto repo=p.value("sshRepo","");
            if(id.size()!=44 || !id.starts_with("ssh-") || id.find_first_not_of("0123456789abcdef",4)!=std::string::npos ||
               p.value("sshKey","").empty() || repo.empty() || repo.size()>201 ||
               repo.find_first_not_of(allowed+"/")!=std::string::npos || p.contains("token"))reject();
            p["login"]="SSH · "+repo;
        } else if(id.empty() || id.size()>20 || id.find_first_not_of("0123456789")!=std::string::npos ||
                  login.empty() || login.size()>100 || login.find_first_not_of(allowed)!=std::string::npos ||
                  p.value("token","").empty())reject();
        // A backup must never change the OAuth app used by future sign-ins.
        p.erase("client");
    }
    return std::move(list);
}

std::vector<unsigned char> makeBackup(const Json& profiles, const std::string& password) {
    if (!profiles.is_array() || profiles.empty()) throw std::runtime_error("没有可备份的账号");
    if (password.empty() || password.find('\0')!=std::string::npos)
        throw std::runtime_error("请设置本次备份密码");
    if(profiles.size()>500)fail();
    for(const auto& p:profiles)if(p.dump().size()>512*1024)fail();
    if (!zip_encryption_method_supported(ZIP_EM_AES_256,1)) fail();
    Plaintext data;
    data.bytes = profiles.dump();
    data.bytes.insert(0,R"({"format":"MyGitHub","version":1,"profiles":)");
    data.bytes.push_back('}');
    if(data.bytes.size()>16*1024*1024)fail();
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
