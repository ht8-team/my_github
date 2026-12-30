#pragma once
#include "github.hpp"
#include <set>
#include <vector>

namespace mygh::pool {
inline constexpr int defaultApiPort=61234;
struct Endpoint {
    std::string id,mode;
    int port=0;
    std::string ipv4,ipv6;
    bool operator==(const Endpoint&) const=default;
};
using Pool=std::vector<Endpoint>;
// Transport and provider-specific decoding are separate from allocation.
// Only the transport needs to know the read-only control port.
Pool decode(const Json& available,const Json& listeners,int apiPort=defaultApiPort);
Pool discover(int apiPort=defaultApiPort);
struct Binding {
    std::string id,mode;
    int port=0;
};
Binding binding(const Json& profile);
Json route(const Endpoint& endpoint);
// One result per target, in input order, or none if the pool is empty.
// A blank binding requests a fresh assignment.
Pool allocate(const Pool& pool,const std::vector<Binding>& targets,std::set<int> used={},bool unique=true);
}
