#include "webdav.hpp"
#include "backup.hpp"
#include <curl/curl.h>
#include <memory>
#include <set>
#include <stdexcept>
#include <string_view>

namespace mygh {
void initializeNetwork();
namespace {
struct Response {
    std::string body,etag;
    long status=0;
    bool sawTag=false;
};
size_t receive(char* data,size_t size,size_t count,void* context) noexcept {
    auto& body=static_cast<Response*>(context)->body;
    size_t n=size*count;
    if(n>64*1024*1024-body.size())return 0;
    try {body.append(data,n);return n;}catch(...){return 0;}
}
size_t header(char* data,size_t size,size_t count,void* context) noexcept {
    std::string_view line(data,size*count);
    auto& response=*static_cast<Response*>(context);
    auto& etag=response.etag;
    if(line.starts_with("HTTP/")){etag.clear();response.sawTag=false;}
    if(line.size()>5 && curl_strnequal(data,"ETag:",5)) {
        line.remove_prefix(5);
        while(!line.empty() && (line.front()==' ' || line.front()=='\t'))line.remove_prefix(1);
        while(!line.empty() && std::string_view(" \r\n\t").find(line.back())!=line.npos)line.remove_suffix(1);
        // Only a single, strong, printable entity tag may enter If-Match.
        bool duplicate=response.sawTag;
        response.sawTag=true;
        etag.clear();
        if(duplicate || line.size()<2 || line.size()>512 || line.front()!='"' || line.back()!='"')return size*count;
        for(unsigned char c:line.substr(1,line.size()-2))if(c<33 || c>126 || c=='"')return size*count;
        try {etag.assign(line);}catch(...){return 0;}
    }
    return size*count;
}
void validate(const std::string& url,const std::string& user,const std::string& secret) {
    auto invalid=[](const std::string& s){return s.find_first_of("\r\n\0",0,3)!=s.npos;};
    if(!url.starts_with("https://") || !url.ends_with(".zip") || url.size()>4096 ||
       url.find_first_of("?#\\ ")!=url.npos || url.find('/',8)==url.npos || invalid(url))
        throw std::runtime_error("请填写 HTTPS 文件地址，以 .zip 结尾，不含查询参数");
    std::unique_ptr<CURLU,decltype(&curl_url_cleanup)> parsed(curl_url(),curl_url_cleanup);
    if(!parsed || curl_url_set(parsed.get(),CURLUPART_URL,url.c_str(),CURLU_DISALLOW_USER)!=CURLUE_OK)
        throw std::runtime_error("WebDAV 地址无效，请单独填写用户名");
    if(user.empty() || user.find(':')!=user.npos || invalid(user) || secret.empty() || invalid(secret))
        throw std::runtime_error("请填写 WebDAV 用户名与应用密码");
}
Response transfer(const Json& server,const std::string& caFile,
                  const std::vector<unsigned char>* zip=nullptr,const std::string& etag={}) {
    const auto url=server.value("url",""),user=server.value("user",""),secret=server.value("password","");
    validate(url,user,secret);
    std::unique_ptr<CURL,decltype(&curl_easy_cleanup)> c(curl_easy_init(),curl_easy_cleanup);
    if(!c)throw std::runtime_error("无法初始化 WebDAV");
    auto set=[&](CURLoption key,auto value) {
        if(curl_easy_setopt(c.get(),key,value)!=CURLE_OK)throw std::runtime_error("WebDAV 设置失败");
    };
    Response r;
    set(CURLOPT_URL,url.c_str());
    set(CURLOPT_FOLLOWLOCATION,0L);
    set(CURLOPT_PROXY,"");
    set(CURLOPT_HTTPAUTH,static_cast<long>(CURLAUTH_BASIC));
    set(CURLOPT_USERNAME,user.c_str());
    set(CURLOPT_PASSWORD,secret.c_str());
    set(CURLOPT_SSL_VERIFYPEER,1L);
    set(CURLOPT_SSL_VERIFYHOST,2L);
    set(CURLOPT_NOSIGNAL,1L);
    set(CURLOPT_CONNECTTIMEOUT,10L);
    set(CURLOPT_TIMEOUT,90L);
    if(!caFile.empty())set(CURLOPT_CAINFO,caFile.c_str());
    set(CURLOPT_WRITEFUNCTION,&receive);
    set(CURLOPT_WRITEDATA,&r);
    set(CURLOPT_HEADERFUNCTION,&header);
    set(CURLOPT_HEADERDATA,&r);
    std::unique_ptr<curl_slist,decltype(&curl_slist_free_all)> headers(nullptr,curl_slist_free_all);
    if(zip) {
        auto guard=etag.empty()?"If-None-Match: *":"If-Match: "+etag;
        headers.reset(curl_slist_append(nullptr,guard.c_str()));
        if(!headers || !curl_slist_append(headers.get(),"Content-Type: application/zip") ||
           !curl_slist_append(headers.get(),"Expect:"))throw std::bad_alloc();
        set(CURLOPT_HTTPHEADER,headers.get());
        set(CURLOPT_CUSTOMREQUEST,"PUT");
        set(CURLOPT_POSTFIELDSIZE_LARGE,static_cast<curl_off_t>(zip->size()));
        set(CURLOPT_POSTFIELDS,reinterpret_cast<const char*>(zip->data()));
    }
    auto rc=curl_easy_perform(c.get());
    if(rc==CURLE_PEER_FAILED_VERIFICATION)throw std::runtime_error("WebDAV 证书验证失败");
    if(rc!=CURLE_OK)throw std::runtime_error("WebDAV 传输失败，请检查网络、文件大小和 ETag");
    curl_easy_getinfo(c.get(),CURLINFO_RESPONSE_CODE,&r.status);
    if(r.status==412)throw std::runtime_error("远端版本已变化，请先下载核对");
    if(r.status==401 || r.status==403)throw std::runtime_error("WebDAV 认证失败或权限不足");
    if(zip ? (r.status!=200 && r.status!=201 && r.status!=204) : (r.status!=200 && r.status!=404))
        throw std::runtime_error("WebDAV HTTP "+std::to_string(r.status));
    return r;
}
}

Json syncProfiles(const Json& server,const std::string& password,const Json& profiles,const std::string& caFile) {
    if(password.empty() || password.find('\0')!=password.npos)throw std::runtime_error("请填写备份密码");
    if(password==server.value("password",""))throw std::runtime_error("请使用与 WebDAV 应用密码不同的备份密码");
    initializeNetwork();
    auto current=transfer(server,caFile);
    Json remote=Json::array();
    if(current.status==200) {
        try {remote=readBackup(current.body,password);}
        catch(...) {throw std::runtime_error("备份密码错误或远端档案无效");}
    }
    if(profiles.is_null()) {
        if(current.status==404)throw std::runtime_error("找不到远端备份，请核对文件地址");
        return remote;
    }
    if(!profiles.is_array() || profiles.empty())throw std::runtime_error("没有可上传的档案");
    if(current.status==200 && current.etag.empty())throw std::runtime_error("服务器未提供强 ETag，请换用新文件名");
    auto merged=profiles;
    std::set<std::string> ids;
    for(auto& p:profiles)ids.insert(p.at("id").get<std::string>());
    for(auto& p:remote)if(!ids.contains(p.at("id").get<std::string>()))merged.push_back(p);
    auto bytes=makeBackup(merged,password);
    // Never replace a readable archive with one rejected by our own importer.
    readBackup(std::string(bytes.begin(),bytes.end()),password);
    transfer(server,caFile,&bytes,current.status==200?current.etag:"");
    return {{"count",merged.size()}};
}
}
