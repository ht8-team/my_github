#pragma once
#include "github.hpp"
namespace mygh {
std::string defaultClient();
std::string exchangeOrigin();
Json beginBrowserLogin(bool full);
Json readCallback(const std::string& session);
void cancelBrowserLogin(const std::string& session);
}
