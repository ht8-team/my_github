#include "ssh.hpp"
#include <libssh/libssh.h>
#include <algorithm>
#include <charconv>
#include <chrono>
#include <memory>
#include <sstream>
#include <stdexcept>

namespace mygh {
namespace {
using Key = std::unique_ptr<ssh_key_struct,decltype(&ssh_key_free)>;
using Clock = std::chrono::steady_clock;
void require(bool ok,const char* error) {
    if (!ok) throw std::runtime_error(error);
}
std::string fingerprint(ssh_key key) {
    unsigned char* digest=nullptr;
    size_t len=0;
    require(ssh_get_publickey_hash(key,SSH_PUBLICKEY_HASH_SHA256,&digest,&len)==SSH_OK,
            "无法读取 SSH 公钥指纹");
    std::unique_ptr<char,decltype(&ssh_string_free_char)> value(
        ssh_get_fingerprint_hash(SSH_PUBLICKEY_HASH_SHA256,digest,len),ssh_string_free_char);
    ssh_clean_pubkey_hash(&digest);
    require(value!=nullptr,"无法计算 SSH 公钥指纹");
    return value.get();
}

struct Library {
    Library() { require(ssh_init()==SSH_OK,"无法初始化 SSH"); }
    ~Library() { ssh_finalize(); }
};

struct Identity {
    Key key{nullptr,ssh_key_free};
    std::string repo,id;
    explicit Identity(const Json& p):repo(p.value("sshRepo","")) {
        static Library library;
        const auto slash=repo.find('/');
        require(slash>0 && slash<=100 && repo.size()<=201 && slash+1<repo.size() &&
                repo.find('/',slash+1)==std::string::npos &&
                repo.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-._/")==std::string::npos &&
                repo.find("..")==std::string::npos && !repo.starts_with(".") && !repo.starts_with("-") &&
                repo.substr(slash+1)!=".","请填写 GitHub 仓库 owner/repo");
        auto field=[&](const char* name)->const std::string& {
            static const std::string empty;
            return p.contains(name)?p.at(name).get_ref<const std::string&>():empty;
        };
        const auto& secret=field("sshKey");
        const auto& pass=field("sshPass");
        const auto& cert=field("sshCert");
        for (const auto* s:{&secret,&pass,&cert})
            require(s->size()<=65536 && s->find('\0')==std::string::npos,"SSH 文件无效或超过 64 KiB");
        ssh_key raw=nullptr;
        require(ssh_pki_import_privkey_base64(secret.c_str(),pass.c_str(),nullptr,nullptr,&raw)==SSH_OK,
                "无法解锁 SSH 私钥，请检查文件和口令");
        key.reset(raw);
        id="ssh-"+blobId(repo+"\n"+fingerprint(key.get()));
        require(p.value("id","").empty() || p.at("id")==id,"更换密钥或仓库请新建 SSH 档案");
        if (cert.empty()) return;
        std::string type,encoded;
        std::istringstream line(cert);
        line>>type>>encoded;
        raw=nullptr;
        require(type.ends_with("-cert-v01@openssh.com") && !encoded.empty() &&
                ssh_pki_import_cert_base64(encoded.c_str(),ssh_key_type_from_name(type.c_str()),&raw)==SSH_OK,
                "请使用 OpenSSH 用户证书（*-cert.pub）");
        Key certificate(raw,ssh_key_free);
        require(ssh_pki_copy_cert_to_privkey(certificate.get(),key.get())==SSH_OK,"SSH 证书与私钥不匹配");
    }
};

struct Session {
    ssh_session s=ssh_new();
    ~Session(){ if (s) { ssh_disconnect(s); ssh_free(s); } }
    void connect(curl_socket_t socket,const std::string& expected) {
        const bool config=false;
        const long timeout=12;
        const unsigned int port=443;
        require(s && socket!=CURL_SOCKET_BAD && socket<=65535 &&
                ssh_options_set(s,SSH_OPTIONS_PROCESS_CONFIG,&config)==SSH_OK &&
                ssh_options_set(s,SSH_OPTIONS_HOST,"ssh.github.com")==SSH_OK &&
                ssh_options_set(s,SSH_OPTIONS_PORT,&port)==SSH_OK &&
                ssh_options_set(s,SSH_OPTIONS_USER,"git")==SSH_OK &&
                ssh_options_set(s,SSH_OPTIONS_HOSTKEYS,"ssh-ed25519")==SSH_OK &&
                ssh_options_set(s,SSH_OPTIONS_TIMEOUT,&timeout)==SSH_OK &&
                ssh_options_set(s,SSH_OPTIONS_FD,&socket)==SSH_OK,"无法配置 SSH");
        require(ssh_connect(s)==SSH_OK,"GitHub SSH 握手失败");
        ssh_key raw=nullptr;
        require(ssh_get_server_publickey(s,&raw)==SSH_OK,"未收到主机公钥");
        Key host(raw,ssh_key_free);
        require(fingerprint(host.get())==expected,
                "GitHub SSH 主机指纹不符，已停止连接");
    }
};

// Read only the initial Git protocol v0 advertisement, without requesting objects.
Json refs(ssh_channel ch) {
    auto deadline=Clock::now()+std::chrono::seconds(20);
    auto read=[&](size_t n) {
        std::string data(n,'\0');
        size_t pos=0;
        while (pos<n) {
            auto left=std::chrono::duration_cast<std::chrono::milliseconds>(deadline-Clock::now()).count();
            require(left>0,"读取 Git 分支超时");
            int got=ssh_channel_read_timeout(ch,data.data()+pos,static_cast<uint32_t>(n-pos),0,static_cast<int>(left));
            require(got>0,"无法读取仓库，请检查名称、授权和代理");
            pos+=got;
        }
        return data;
    };
    Json rows=Json::array();
    size_t bytes=0;
    while (true) {
        auto header=read(4);
        unsigned n=0;
        auto parsed=std::from_chars(header.data(),header.data()+4,n,16);
        require(parsed.ec==std::errc() && parsed.ptr==header.data()+4,"Git 响应格式错误");
        if (!n) break;
        bytes+=n;
        require(n>=4 && bytes<=8*1024*1024 && rows.size()<20000,"Git 引用列表过大或无效");
        auto line=read(n-4);
        if (line.starts_with("ERR ")) throw std::runtime_error("GitHub 拒绝访问仓库");
        if (line.size()<=52 || line.compare(40,12," refs/heads/")!=0) continue;
        auto name=line.substr(52);
        name.resize(std::min(name.size(),name.find_first_of("\n\0",0,2)));
        rows.push_back({{"title",name},{"detail",line.substr(0,40)},{"next",nullptr}});
    }
    ssh_channel_write(ch,"0000",4);
    return rows;
}
}

std::string sshProfileId(const Json& profile) { return Identity(profile).id; }

// The native test fixture provides its own ephemeral host key. No JSON field
// or platform setting can override GitHub's key in the application.
Json readPinnedBranches(const Json& p,const std::string& expected) {
    auto start=Clock::now();
    Identity identity(p);
    std::unique_ptr<CURL,decltype(&curl_easy_cleanup)> tunnel(curl_easy_init(),curl_easy_cleanup);
    auto c=tunnel.get();
    // CONNECT_ONLY uses curl's proxy handshake, then libssh exclusively owns the protocol.
    require(c && curl_easy_setopt(c,CURLOPT_URL,"http://ssh.github.com:443/")==CURLE_OK &&
            curl_easy_setopt(c,CURLOPT_CONNECT_ONLY,1L)==CURLE_OK &&
            curl_easy_setopt(c,CURLOPT_HTTPPROXYTUNNEL,1L)==CURLE_OK &&
            curl_easy_setopt(c,CURLOPT_NOSIGNAL,1L)==CURLE_OK &&
            curl_easy_setopt(c,CURLOPT_TIMEOUT,15L)==CURLE_OK,"无法配置 SSH 隧道");
    configureProxy(c,p);
    curl_socket_t fd=CURL_SOCKET_BAD;
    require(curl_easy_perform(c)==CURLE_OK && curl_easy_getinfo(c,CURLINFO_ACTIVESOCKET,&fd)==CURLE_OK,
            "无法连接 ssh.github.com:443，请检查代理");
    Session session;
    session.connect(fd,expected);
    require(ssh_userauth_publickey(session.s,nullptr,identity.key.get())==SSH_AUTH_SUCCESS,
            "GitHub 未接受此 SSH 身份，请检查密钥或证书有效期");
    std::unique_ptr<ssh_channel_struct,decltype(&ssh_channel_free)> channel(ssh_channel_new(session.s),ssh_channel_free);
    auto cmd="git-upload-pack '"+identity.repo+".git'";
    require(channel && ssh_channel_open_session(channel.get())==SSH_OK &&
            ssh_channel_request_exec(channel.get(),cmd.c_str())==SSH_OK,"无法打开 Git 仓库");
    auto rows=refs(channel.get());
    auto ms=std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now()-start).count();
    return {{"ok",true},{"login","SSH · "+identity.repo},{"id",identity.id},{"ms",ms},{"rows",std::move(rows)}};
}
Json sshBranches(const Json& p) {
    return readPinnedBranches(p,"SHA256:+DiY3wvvV6TuJJhbpZisF/zLDA0zPMSvHdkr4UvCOqU");
}
}
