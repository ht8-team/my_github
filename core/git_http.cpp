#include "git_http.hpp"
#include "ssh.hpp"
#include <git2/sys/transport.h>
#include <memory>
#include <stdexcept>
#include <cstring>
#ifdef _WIN32
#include <windows.h>
#include <io.h>
#include <fcntl.h>
#include <random>
#endif

namespace mygh {
namespace {
// libgit2 delivers the request in chunks, then reads the RPC response.
// Spool both on disk so a pack never needs to fit in process memory.
using File=std::unique_ptr<FILE,decltype(&fclose)>;
File spool() {
#ifdef _WIN32
    wchar_t dir[MAX_PATH+1]{};
    auto n=GetTempPathW(MAX_PATH,dir);
    if(!n || n>=MAX_PATH)throw std::runtime_error("无法访问临时目录");
    auto path=std::wstring(dir)+L"mygh-"+std::to_wstring(std::random_device{}())+L".tmp";
    auto handle=CreateFileW(path.c_str(),GENERIC_READ|GENERIC_WRITE,0,nullptr,CREATE_NEW,
        FILE_ATTRIBUTE_TEMPORARY|FILE_FLAG_DELETE_ON_CLOSE,nullptr);
    if(handle==INVALID_HANDLE_VALUE)throw std::runtime_error("无法创建 Git 临时文件");
    int fd=_open_osfhandle(reinterpret_cast<intptr_t>(handle),_O_BINARY|_O_RDWR);
    if(fd<0){CloseHandle(handle);throw std::runtime_error("无法访问 Git 临时文件");}
    auto file=_fdopen(fd,"w+b");
    if(!file)_close(fd);
#else
    auto file=std::tmpfile();
#endif
    if(!file)throw std::runtime_error("无法打开 Git 临时文件");
    return File(file,fclose);
}
struct Stream : git_smart_subtransport_stream {
    GitHttp& http;
    git_smart_service_t service;
    File request{nullptr,fclose},response{nullptr,fclose};
    curl_off_t length=0;
    Stream(git_smart_subtransport* owner,GitHttp& h,git_smart_service_t s):
        git_smart_subtransport_stream{},http(h),service(s) {
        subtransport=owner;
        free=[](git_smart_subtransport_stream* p){delete static_cast<Stream*>(p);};
        write=[](git_smart_subtransport_stream* p,const char* data,size_t n){
            auto& self=*static_cast<Stream*>(p);
            if(self.http.progress.cancel)return -1;
            try {
                if(!self.request)self.request=spool();
                if(fwrite(data,1,n,self.request.get())!=n)throw std::runtime_error("write");
                self.length+=n;
                return 0;
            } catch(...){self.http.failure="无法缓存 Git 请求，请检查磁盘空间";return -1;}
        };
        read=[](git_smart_subtransport_stream* p,char* data,size_t n,size_t* count){
            auto& self=*static_cast<Stream*>(p);
            *count=0;
            if(self.http.progress.cancel)return -1;
            try {
                if(!self.response)self.perform();
                if(self.http.failure)return -1;
                *count=fread(data,1,n,self.response.get());
                return ferror(self.response.get())?-1:0;
            } catch(...){self.http.failure="无法配置 Git 连接或临时文件，请检查代理与磁盘";return -1;}
        };
    }
    static size_t receive(char* data,size_t size,size_t count,void* payload) {
        auto& self=*static_cast<Stream*>(payload);
        auto n=fwrite(data,1,size*count,self.response.get());
        self.http.progress.bytes+=n;
        return n;
    }
    static size_t transmit(char* data,size_t size,size_t count,void* payload) {
        auto& self=*static_cast<Stream*>(payload);
        size_t n=fread(data,1,size*count,self.request.get());
        self.http.progress.bytes+=n;
        return ferror(self.request.get())?CURL_READFUNC_ABORT:n;
    }
    static int progress(void* p,curl_off_t,curl_off_t,curl_off_t,curl_off_t) {
        return static_cast<Transfer*>(p)->cancel?1:0;
    }
    void perform() {
        bool post=service==GIT_SERVICE_UPLOADPACK || service==GIT_SERVICE_RECEIVEPACK;
        std::string name=service==GIT_SERVICE_RECEIVEPACK || service==GIT_SERVICE_RECEIVEPACK_LS?
            "git-receive-pack":"git-upload-pack";
        auto target=http.url+(post?"/":"/info/refs?service=")+name;
        auto mime="application/x-"+name+(post?"-result":"-advertisement");
        std::unique_ptr<CURL,decltype(&curl_easy_cleanup)> easy(curl_easy_init(),curl_easy_cleanup);
        auto c=easy.get();
        if(!c)throw std::runtime_error("curl");
        auto set=[&](CURLoption key,auto value) {
            if(curl_easy_setopt(c,key,value)!=CURLE_OK)throw std::runtime_error("curl");
        };
        configureProxy(c,http.profile);
        set(CURLOPT_URL,target.c_str());
        set(CURLOPT_FOLLOWLOCATION,0L);
        set(CURLOPT_NETRC,long(CURL_NETRC_IGNORED));
        set(CURLOPT_SSL_VERIFYPEER,1L);set(CURLOPT_SSL_VERIFYHOST,2L);
        if(!http.caFile.empty())set(CURLOPT_CAINFO,http.caFile.c_str());
        set(CURLOPT_NOSIGNAL,1L);set(CURLOPT_CONNECTTIMEOUT,12L);
        set(CURLOPT_LOW_SPEED_LIMIT,1L);set(CURLOPT_LOW_SPEED_TIME,45L);
        set(CURLOPT_TIMEOUT,3600L);set(CURLOPT_USERAGENT,"git/MyGitHub-0.9");
        set(CURLOPT_NOPROGRESS,0L);set(CURLOPT_XFERINFOFUNCTION,&progress);
        set(CURLOPT_XFERINFODATA,&http.progress);
        auto token=http.profile.value("token","");
        if(!token.empty()) {
            set(CURLOPT_HTTPAUTH,long(CURLAUTH_BASIC));
            set(CURLOPT_USERNAME,"x-access-token");set(CURLOPT_PASSWORD,token.c_str());
        }
        std::unique_ptr<curl_slist,decltype(&curl_slist_free_all)> headers(
            curl_slist_append(nullptr,("Accept: "+mime).c_str()),curl_slist_free_all);
        if(!headers)throw std::bad_alloc();
        if(post) {
            if(!request || fflush(request.get()) || fseek(request.get(),0,SEEK_SET))throw std::runtime_error("request");
            if(!curl_slist_append(headers.get(),("Content-Type: application/x-"+name+"-request").c_str()) ||
               !curl_slist_append(headers.get(),"Expect:"))throw std::bad_alloc();
            set(CURLOPT_POST,1L);set(CURLOPT_POSTFIELDSIZE_LARGE,length);
            set(CURLOPT_READFUNCTION,&transmit);set(CURLOPT_READDATA,this);
        }
        response=spool();
        set(CURLOPT_HTTPHEADER,headers.get());
        set(CURLOPT_WRITEFUNCTION,&receive);set(CURLOPT_WRITEDATA,this);
        auto rc=curl_easy_perform(c);
        long status=0;char* type=nullptr;
        curl_easy_getinfo(c,CURLINFO_RESPONSE_CODE,&status);
        curl_easy_getinfo(c,CURLINFO_CONTENT_TYPE,&type);
        auto fail=[&](const char* issue,const char* message){http.issue=issue;http.failure=message;};
        if(rc==CURLE_PEER_FAILED_VERIFICATION)fail("tls","GitHub TLS 证书验证失败，请核对系统时间和受信任的证书");
        else if(rc==CURLE_WRITE_ERROR)fail("storage","写入 Git 临时文件失败，请检查磁盘空间");
        else if(rc!=CURLE_OK)fail("network","Git 传输失败，请检查网络和当前账号代理，再抓取确认远程状态");
        else if(status==401 || status==403 || status==404)fail("access","找不到仓库或账号权限不足，请检查令牌与组织授权");
        else if(status==429)fail("rate","GitHub 暂时限制了请求频率，请稍后再试");
        else if(status>=500 && status<600)fail("service","远程服务暂时不可用，请稍后再试");
        else if(status!=200 || !type || mime!=type)fail("origin","GitHub 响应异常或仓库已迁移，请核对 HTTPS 地址");
        else if(fflush(response.get()) || fseek(response.get(),0,SEEK_SET))fail("storage","无法读取 Git 临时文件");
    }
};
struct Tunnel : git_smart_subtransport {
    GitHttp& http;
    explicit Tunnel(GitHttp& h):git_smart_subtransport{},http(h) {
        close=[](git_smart_subtransport*){return 0;};
        free=[](git_smart_subtransport* p){delete static_cast<Tunnel*>(p);};
        action=[](git_smart_subtransport_stream** out,git_smart_subtransport* p,const char* url,git_smart_service_t service){
            auto& context=static_cast<Tunnel*>(p)->http;
            if(!url || context.url!=url){context.failure="仓库地址发生变化，请重新核对";return -1;}
            try {*out=new Stream(p,context,service);return 0;}catch(...){return -1;}
        };
    }
};
int makeTunnel(git_smart_subtransport** out,git_transport*,void* data) {
    try {*out=new Tunnel(*static_cast<GitHttp*>(data));return 0;}catch(...){return -1;}
}
}
git_remote_callbacks GitHttp::callbacks() {
    git_remote_callbacks cb=GIT_REMOTE_CALLBACKS_INIT;
    cb.payload=this;
    cb.transport=[](git_transport** out,git_remote* owner,void* data){
        git_smart_subtransport_definition def{makeTunnel,1,data};
        return git_transport_smart(out,owner,&def);
    };
    cb.transfer_progress=[](const git_indexer_progress* stats,void* data){
        auto& progress=static_cast<GitHttp*>(data)->progress;
        progress.objects=stats->total_objects;
        progress.received=stats->received_objects;
        progress.indexed=stats->indexed_objects;
        return progress.cancel?-1:0;
    };
    cb.push_negotiation=[](const git_push_update** updates,size_t count,void* data){
        auto& h=*static_cast<GitHttp*>(data);
        git_oid expected{};
        if(count!=1 || h.ref!=updates[0]->dst_refname || git_oid_fromstr(&expected,h.head.c_str()) ||
           !git_oid_equal(&expected,&updates[0]->dst)) {
            h.failure="待推送的对象或目标引用已变化，请刷新";
            return -1;
        }
        // The remote must advertise a missing target. Even an apparent
        // fast-forward of a lightweight tag must not replace a release.
        if(h.firstPush && !git_oid_is_zero(&updates[0]->src)) {
            h.failure="远程已存在同名分支，首次发布已停止";
            return -1;
        }
        if(h.ref.starts_with("refs/tags/") && !git_oid_is_zero(&updates[0]->src)) {
            h.failure="远程已有同名标签，未覆盖";
            return -1;
        }
        // Do not unwind through libgit2. Preserve the original reason so an
        // aborted upload cannot be mistaken for a failed Git ref update.
        try {if(h.beforePush)h.beforePush(updates[0]->src);}
        catch(...) {h.rejected=std::current_exception();return -1;}
        return 0;
    };
    cb.push_update_reference=[](const char* name,const char* status,void* data){
        auto& h=*static_cast<GitHttp*>(data);
        h.accepted=!status && name && h.ref==name;
        if(!h.accepted)h.failure="远程拒绝了推送，请检查保护规则和写权限";
        return 0;
    };
    return cb;
}
void GitHttp::check(int rc,const char* fallback) const {
    if(rejected)std::rethrow_exception(rejected);
    if(progress.cancel)throw std::runtime_error("传输已取消。如果正在推送，请重新抓取确认远程状态");
    if(failure)throw std::runtime_error(failure);
    if(rc==GIT_ENONFASTFORWARD && ref.starts_with("refs/tags/"))throw std::runtime_error("远程已有同名标签，未覆盖");
    if(rc==GIT_ENONFASTFORWARD)throw std::runtime_error("远程分支已更新，请先抓取并合并。本次没有强制推送");
    if(rc<0)throw std::runtime_error(fallback);
}
}
