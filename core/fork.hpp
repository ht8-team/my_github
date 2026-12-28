#pragma once
#include "github.hpp"

namespace mygh {
// null denotes the checkout's own origin. Only a direct parent returned by
// GitHub can become the alternate contribution target.
Json forkParent(const std::string& origin,const Json& metadata);
void checkParent(const std::string& origin,const Json& parent);
std::string parentBaseRef(const std::string& origin,const Json& parent);
std::string parentPullUrl(const std::string& origin,const Json& parent,const std::string& branch);
}
