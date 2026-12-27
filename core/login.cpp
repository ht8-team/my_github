#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#endif
#include "login.hpp"
#include <openssl/evp.h>
#include <openssl/rand.h>
#include <openssl/sha.h>
#include <algorithm>
#include <chrono>
#include <memory>
#include <mutex>
#include <stdexcept>

namespace mygh {
std::string defaultClient() { return MYGH_CLIENT_ID; }
std::string exchangeOrigin() { return MYGH_EXCHANGE_ORIGIN; }

namespace {
using Clock=std::chrono::steady_clock;
#ifdef _WIN32
using Fd=SOCKET;
constexpr Fd invalid=INVALID_SOCKET;
#else
using Fd=int;
constexpr Fd invalid=-1;
#endif
struct Socket {
    Fd fd;
    ~Socket() {
        if(fd==invalid)return;
#ifdef _WIN32
        closesocket(fd);
#else
        close(fd);
#endif
    }
};
bool readable(Fd s,int ms) {
#ifdef _WIN32
    fd_set set;
    FD_ZERO(&set); FD_SET(s,&set);
    timeval timeout{ms/1000,(ms%1000)*1000};
    return select(0,&set,nullptr,nullptr,&timeout)>0;
#else
    pollfd poller{s,POLLIN,0};
    return poll(&poller,1,ms)>0 && (poller.revents&POLLIN);
#endif
}

std::string base64url(const unsigned char* data) {
    unsigned char out[45]{};
    EVP_EncodeBlock(out,data,32);
    std::string result(reinterpret_cast<char*>(out),43);
    for(auto& c:result) if(c=='+')c='-';else if(c=='/')c='_';
    return result;
}
std::string randomId() {
    unsigned char data[32];
    if(RAND_bytes(data,sizeof data)!=1)throw std::runtime_error("无法生成登录随机数");
    return base64url(data);
}
struct Pending {
    std::string id=randomId(),state=randomId(),verifier=randomId(),authority;
    Clock::time_point expires=Clock::now()+std::chrono::minutes(10);
    Socket listener{socket(AF_INET,SOCK_STREAM,IPPROTO_TCP)};
    ~Pending() { OPENSSL_cleanse(verifier.data(),verifier.size()); }
};
std::mutex guard;
std::unique_ptr<Pending> active;

std::string request(Fd fd) {
    auto end=Clock::now()+std::chrono::seconds(1);
    std::string buffer;
    while(buffer.size()<16384 && Clock::now()<end && readable(fd,250)) {
        char chunk[1024];
        int n=recv(fd,chunk,sizeof chunk,0);
        if(n<=0) break;
        buffer.append(chunk,n);
        auto stop=buffer.find("\r\n\r\n");
        if(stop!=std::string::npos)return buffer.substr(0,stop+2);
    }
    return {};
}
void reply(Fd fd,bool valid) {
    std::string body="Invalid callback.";
    if(valid) {
        body="<meta charset=utf-8><meta name=viewport content='width=device-width,initial-scale=1'>"
             "<title>MyGitHub</title><h2>MyGitHub</h2><p>已收到 GitHub 的回复，请返回应用查看登录结果。</p>";
#ifdef __ANDROID__
        body+="<a href='team.ht8.mygithub://login/complete'>返回 MyGitHub</a>"
              "<meta http-equiv='refresh' content='0;url=team.ht8.mygithub://login/complete'>";
#endif
    }
    std::string response=std::string(valid?"HTTP/1.1 200 OK":"HTTP/1.1 400 Bad Request")+
        "\r\nContent-Type: text/html; charset=utf-8\r\nCache-Control: no-store\r\nReferrer-Policy: no-referrer"
        "\r\nContent-Security-Policy: default-src 'none'; frame-ancestors 'none'"
        "\r\nConnection: close\r\nContent-Length: "+std::to_string(body.size())+"\r\n\r\n"+body;
#ifdef _WIN32
    send(fd,response.data(),static_cast<int>(response.size()),0);
#else
    send(fd,response.data(),response.size(),MSG_NOSIGNAL);
#endif
}

// The only accepted target is the exact loopback callback for this launch.
// GitHub codes and our state are unreserved ASCII, never HTML or a return URL.
Json parse(const std::string& request,const Pending& flow) {
    const std::string prefix="GET /callback?";
    const auto end=request.find(" HTTP/1.");
    if(!request.starts_with(prefix) || end==std::string::npos || end>request.find("\r\n") ||
       request.find("\r\nHost: "+flow.authority+"\r\n")==std::string::npos) return {};
    Json fields=Json::object();
    for(size_t pos=prefix.size();pos<end;) {
        auto stop=std::min(request.find('&',pos),end);
        auto pair=request.substr(pos,stop-pos);
        auto eq=pair.find('=');
        if(eq==std::string::npos || fields.contains(pair.substr(0,eq)))return {};
        fields[pair.substr(0,eq)]=pair.substr(eq+1);
        pos=stop+1;
    }
    if(fields.value("state","")!=flow.state) return {};
    if(fields.contains("error"))return {{"denied",true}};
    auto code=fields.value("code","");
    if(code.empty() || code.size()>256 ||
       code.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_.-")!=std::string::npos)return {};
    return {{"code",code},{"code_verifier",flow.verifier},{"redirect_uri","http://"+flow.authority+"/callback"}};
}
}

Json beginBrowserLogin(bool full,bool notices) {
    if(exchangeOrigin().empty())throw std::runtime_error("此版本未配置网页登录服务，请使用设备码登录");
    checkClient(defaultClient());
    std::lock_guard lock(guard);
    if(active && Clock::now()<active->expires)throw std::runtime_error("已有登录正在进行");
    auto flow=std::make_unique<Pending>();
    auto s=flow->listener.fd;
    sockaddr_in addr{};
    addr.sin_family=AF_INET;
    addr.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
#ifdef _WIN32
    int size=sizeof addr;
    int exclusive=1;
    setsockopt(s,SOL_SOCKET,SO_EXCLUSIVEADDRUSE,reinterpret_cast<const char*>(&exclusive),sizeof exclusive);
#else
    socklen_t size=sizeof addr;
#endif
    if(s==invalid || bind(s,reinterpret_cast<sockaddr*>(&addr),sizeof addr)!=0 ||
       getsockname(s,reinterpret_cast<sockaddr*>(&addr),&size)!=0 || listen(s,4)!=0)
        throw std::runtime_error("无法打开本机回调，请使用设备码登录");
    flow->authority="127.0.0.1:"+std::to_string(ntohs(addr.sin_port));
    unsigned char digest[SHA256_DIGEST_LENGTH];
    SHA256(reinterpret_cast<const unsigned char*>(flow->verifier.data()),flow->verifier.size(),digest);
    auto url="https://github.com/login/oauth/authorize?client_id="+encode(defaultClient())+
        "&redirect_uri="+encode("http://"+flow->authority+"/callback")+
        "&scope="+encode(full?"read:user repo notifications":notices?"read:user notifications":"read:user")+
        "&prompt=select_account&state="+flow->state+"&code_challenge_method=S256&code_challenge="+base64url(digest);
    Json out={{"ok",true},{"session",flow->id},{"url",url}};
    active=std::move(flow);
    return out;
}

void cancelBrowserLogin(const std::string& session) {
    std::lock_guard lock(guard);
    if(active && active->id==session) active.reset();
}

Json readCallback(const std::string& session) {
    std::lock_guard lock(guard);
    if(!active || active->id!=session)throw std::runtime_error("登录已取消");
    if(Clock::now()>=active->expires) {
        active.reset();
        throw std::runtime_error("登录已过期，请重试");
    }
    const Json pending={{"pending",true},{"ok",true}};
    if(!readable(active->listener.fd,0))return pending;
    Socket peer{accept(active->listener.fd,nullptr,nullptr)};
    if(peer.fd==invalid)return pending;
    auto fields=parse(request(peer.fd),*active);
    reply(peer.fd,!fields.empty());
    if(fields.empty())return pending;
    active.reset();
    if(fields.contains("denied"))throw std::runtime_error("GitHub 未授权此次登录");
    return fields;
}
}
