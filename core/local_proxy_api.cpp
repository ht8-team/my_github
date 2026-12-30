#include "proxy_pool.hpp"
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#endif
#include <curl/curl.h>
#include <algorithm>
#include <map>
#include <memory>
#include <stdexcept>

namespace mygh {
void initializeNetwork();
namespace pool {
namespace {
size_t receive(char* data,size_t size,size_t count,void* context) noexcept {
    auto& body=*static_cast<std::string*>(context);
    if(!size || count>(4*1024*1024-body.size())/size)return 0;
    try {body.append(data,size*count);return size*count;}catch(...){return 0;}
}
const Json& items(const Json& data) {
    auto list=data.find("items"),count=data.find("count");
    if(list==data.end() || !list->is_array() || count==data.end() ||
       !count->is_number_integer() || *count!=list->size())
        throw std::runtime_error("本地代理 API 返回的列表格式不正确");
    return *list;
}
Json read(int port,const char* path) {
    std::unique_ptr<CURL,decltype(&curl_easy_cleanup)> easy(curl_easy_init(),curl_easy_cleanup);
    auto option=[&](CURLoption key,auto value) {
        if(!easy || curl_easy_setopt(easy.get(),key,value)!=CURLE_OK)
            throw std::runtime_error("无法配置本机只读连接");
    };
    auto url="http://127.0.0.1:"+std::to_string(port)+path;
    std::string body;
    option(CURLOPT_URL,url.c_str());
    option(CURLOPT_PROXY,"");
    option(CURLOPT_FOLLOWLOCATION,0L);
    option(CURLOPT_NOSIGNAL,1L);
    option(CURLOPT_CONNECTTIMEOUT_MS,1200L);
    option(CURLOPT_TIMEOUT_MS,3500L);
    option(CURLOPT_WRITEFUNCTION,receive);
    option(CURLOPT_WRITEDATA,&body);
    if(curl_easy_perform(easy.get())!=CURLE_OK)
        throw std::runtime_error("无法读取本机代理列表，请启用本地只读 API 并核对端口");
    long status=0;
    curl_easy_getinfo(easy.get(),CURLINFO_RESPONSE_CODE,&status);
    if(status!=200)throw std::runtime_error("本地代理 API 未返回成功状态，请检查服务版本和端口");
    auto data=Json::parse(body,[](int depth,Json::parse_event_t,Json&){
        if(depth>12)throw std::runtime_error("本地代理 API 响应层级过多");
        return true;
    },false);
    items(data);
    return data;
}
std::string field(const Json& row,const char* name) {
    auto it=row.find(name);
    return it!=row.end() && it->is_string()?it->get<std::string>():"";
}
std::string node(const Json& row) {
    auto id=field(row,"indexId");
    if(auto it=row.find("indexId");it!=row.end() && it->is_number_integer())id=it->dump();
    if(id.size()>256 || id.find_first_of("\r\n\0",0,3)!=id.npos)return {};
    return id;
}
int portNumber(const Json& row,const char* name) {
    auto n=row.find(name);
    if(n==row.end() || !n->is_number_integer() || *n<1 || *n>65535)return 0;
    return n->get<int>();
}
std::string address(const Json& row,bool v6) {
    auto ip=field(row,v6?"publicIPv6":"publicIPv4");
    if(ip.empty() || ip.size()>=INET6_ADDRSTRLEN || ip.find('\0')!=ip.npos)return {};
    unsigned char raw[16]{};
    int family=v6?AF_INET6:AF_INET;
    if(inet_pton(family,ip.c_str(),raw)!=1 || std::all_of(raw,raw+(v6?16:4),[](auto b){return !b;}))return {};
    char normalized[INET6_ADDRSTRLEN]{};
    return inet_ntop(family,raw,normalized,sizeof normalized)?normalized:"";
}
bool offered(const Json& row,const std::string& mode,int port) {
    auto it=row.find(mode);
    if(it==row.end())return false;
    if(it->is_boolean())return it->get<bool>();
    if(!it->is_string())return false;
    auto value=it->get<std::string>();
    if(value.size()>128)return false;
    auto start=value.find_first_not_of(" \t");
    if(start==value.npos)return false;
    value=value.substr(start,value.find_last_not_of(" \t")-start+1);
    std::transform(value.begin(),value.end(),value.begin(),[](unsigned char c){return char(c>='A' && c<='Z'?c+32:c);});
    if(value.ends_with('/'))value.pop_back();
    // A URL is only an advertisement. Never pass it to curl or persist
    // any URL received from an unauthenticated local service.
    for(auto host:{"127.0.0.1","localhost","0.0.0.0"}) {
        auto local=std::string(host)+":"+std::to_string(port);
        if(value==local || value==mode+"://"+local || (mode=="socks5" && value=="socks5h://"+local))return true;
    }
    return false;
}
bool active(const Json& row) {
    auto it=row.find("listening");
    return it!=row.end() && *it==true;
}
} // namespace

Pool decode(const Json& available,const Json& listeners,int apiPort) {
    std::map<std::string,const Json*> byNode;
    if(!listeners.is_null())for(auto& row:items(listeners)) {
        auto id=node(row);
        if(!id.empty())byNode[id]=&row;
    }
    Pool entries;
    for(auto& row:items(available)) {
        if(!active(row) || field(row,"source")!="multiPort")continue;
        auto id=node(row);
        if(id.empty())continue;
        auto& detail=byNode.contains(id)?*byNode.at(id):row;
        int port=portNumber(detail,"listenerPort");
        if(!port && !detail.contains("listenerPort"))port=portNumber(row,"port");
        if(!port || port==apiPort || !active(detail))continue;
        if((row.contains("port") && portNumber(row,"port")!=port) ||
           (row.contains("listenerPort") && portNumber(row,"listenerPort")!=port))continue;
        auto v4=address(detail,false),v6=address(detail,true);
        if(row.contains("http") || row.contains("socks5")) {
            for(auto mode:{"http","socks5"})
                if(offered(row,mode,port))entries.push_back({id,mode,port,v4,v6});
            continue;
        }
        if(!byNode.contains(id))continue;
        auto mode=field(row,"protocol");
        if(mode.empty())mode=field(row,"scheme");
        if(mode.empty())mode=field(row,"type");
        std::transform(mode.begin(),mode.end(),mode.begin(),[](unsigned char c){return char(c>='A' && c<='Z'?c+32:c);});
        if(mode!="http" && mode!="socks5")continue;
        entries.push_back({id,mode,port,v4,v6});
    }
    return entries;
}
Pool discover(int apiPort) {
    if(apiPort<1 || apiPort>65535)throw std::runtime_error("本地只读 API 端口应为 1–65535");
    initializeNetwork();
    auto available=read(apiPort,"/api/proxies/available");
    // Current versions include protocol URLs, listener ports and exit
    // addresses in one snapshot. Split records need the second list.
    bool advertised=false;
    Json listeners=nullptr;
    for(auto& row:items(available)) {
        if(!active(row) || field(row,"source")!="multiPort")continue;
        advertised=true;
        if(!row.contains("http") && !row.contains("socks5")) {
            listeners=read(apiPort,"/api/listeners");
            break;
        }
    }
    auto pool=decode(available,listeners,apiPort);
    if(advertised && pool.empty())
        throw std::runtime_error("已发现独立监听，但无法核对本机 HTTP 或 SOCKS5 地址。请检查协议、监听端口和节点映射。");
    return pool;
}
}
}
