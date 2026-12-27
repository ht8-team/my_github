#pragma once
#include "github.hpp"
namespace mygh {
std::string defaultClient();
std::string exchangeOrigin();
Json beginBrowserLogin(bool full,bool notices);
Json readCallback(const std::string& session);
void cancelBrowserLogin(const std::string& session);
}
