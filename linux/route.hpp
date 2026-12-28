#pragma once
#include "github.hpp"
#include <charconv>
#include <stdexcept>

// Only handle CLI syntax here. The shared core validates the host and
// configures authenticated HTTP or remote-DNS SOCKS5 before any connection.
inline mygh::Json parseRoute(const std::string& proxy) {
    if(proxy.empty())return {{"mode","direct"}};
    auto split=proxy.find("://"),end=proxy.rfind(':');
    auto mode=proxy.substr(0,split);
    if((mode!="http" && mode!="socks5") || split==proxy.npos || end<=split+3 ||
       proxy.find_first_of("@?#\\ \r\n\t")!=proxy.npos || proxy.find('/',split+3)!=proxy.npos)
        throw std::runtime_error("请使用 http://主机:端口 或 socks5://主机:端口，凭据请单独输入");
    int port=0;
    auto limit=proxy.data()+proxy.size();
    auto parsed=std::from_chars(proxy.data()+end+1,limit,port);
    if(parsed.ec!=std::errc{} || parsed.ptr!=limit || port<1 || port>65535)
        throw std::runtime_error("代理端口无效");
    return {{"mode",mode},{"host",proxy.substr(split+3,end-split-3)},{"port",port}};
}
