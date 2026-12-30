#include "proxy_pool.hpp"
#include <algorithm>
#include <map>
#include <tuple>

namespace mygh::pool {
Binding binding(const Json& p) {
    auto mode=p.value("mode","direct"),host=p.value("host","");
    if((mode!="http" && mode!="socks5") ||
       (host!="127.0.0.1" && host!="localhost" && host!="[::1]"))return {};
    auto id=p.find("listenerId");
    bool automatic=id!=p.end() && id->is_string() && p.value("user","").empty() &&
        p.value("password","").empty() && host=="127.0.0.1";
    return {automatic?id->get<std::string>():"",mode,p.value("port",0)};
}
Json route(const Endpoint& endpoint) {
    return {{"mode",endpoint.mode},{"host","127.0.0.1"},{"port",endpoint.port},
            {"user",""},{"password",""},{"listenerId",endpoint.id}};
}
Pool allocate(const Pool& pool,const std::vector<Binding>& targets,std::set<int> used,bool unique) {
    if(pool.empty() || targets.empty())return {};
    // An independent mixed listener may advertise both protocols. It still
    // represents a single port. Prefer HTTP for new assignments.
    std::map<int,const Endpoint*> ports,socks;
    std::map<std::string,std::vector<const Endpoint*>> nodes;
    for(auto& e:pool) {
        if(!ports.contains(e.port) || e.mode=="http")ports[e.port]=&e;
        if(e.mode=="socks5")socks[e.port]=&e;
        if(!e.id.empty())nodes[e.id].push_back(&e);
    }
    std::set<std::string> exits;
    auto mark=[&](const Endpoint& e) {
        if(!e.ipv4.empty())exits.insert(e.ipv4);
        if(!e.ipv6.empty())exits.insert(e.ipv6);
    };
    for(auto port:used)if(ports.contains(port))mark(*ports.at(port));
    Pool result(targets.size());
    // Reserve surviving node identities before filling holes. Port order
    // and the order of the subscription response are not identity.
    for(size_t i=0;i<targets.size();++i) {
        auto& t=targets[i];
        if(t.id.empty() || !nodes.contains(t.id))continue;
        auto rank=[&](const Endpoint* e) {
            return std::tuple{e->port!=t.port,e->mode!=t.mode,e->port,e->mode};
        };
        auto& choices=nodes.at(t.id);
        auto& e=**std::min_element(choices.begin(),choices.end(),[&](auto a,auto b){return rank(a)<rank(b);});
        result[i]=e;mark(e);used.insert(e.port);
    }
    std::vector<const Endpoint*> order,other,occupied;
    for(auto [port,e]:ports) {
        if(used.contains(port)){occupied.push_back(e);continue;}
        // Unknown exits are eligible but cannot establish diversity.
        if(unique && ((e->ipv4.empty() && e->ipv6.empty()) ||
           exits.contains(e->ipv4) || exits.contains(e->ipv6)))other.push_back(e);
        else {order.push_back(e);mark(*e);}
    }
    order.insert(order.end(),other.begin(),other.end());
    order.insert(order.end(),occupied.begin(),occupied.end());
    size_t next=0;
    for(size_t i=0;i<result.size();++i)if(!result[i].port) {
        auto chosen=order[next++%order.size()];
        if(targets[i].mode=="socks5" && socks.contains(chosen->port))chosen=socks.at(chosen->port);
        result[i]=*chosen;
    }
    return result;
}
}
