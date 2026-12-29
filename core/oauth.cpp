#include "github.hpp"
#include <string_view>
#include <stdexcept>
#include <algorithm>

namespace mygh {
static bool validClientId(const std::string& id) {
    return id.size()>=8 && id.size()<=64 && id.find_first_not_of(
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_.-") == std::string::npos;
}
void checkClient(const std::string& id) {
    if (!validClientId(id))
        throw std::runtime_error("请填写已启用 Device Flow 的 OAuth App Client ID");
}

// A third-party flow remains entirely in the system browser. Preserve opaque
// state, PKCE and callback parameters byte for byte. Never add a local token.
AuthorizationTarget authorizationTarget(const std::string& link, const std::string& login) {
    constexpr std::string_view prefix="https://github.com/login/oauth/authorize?";
    if (login.empty()) throw std::runtime_error("请先选择账号");
    if (link.empty()) return {"https://github.com/login/device",{}};
    if (!link.starts_with(prefix) || link.size()>8192 ||
        link.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789._~!$&'()*+,;=:@/?%-")!=std::string::npos)
        throw std::runtime_error("仅接受 GitHub 官方 OAuth 授权链接");
    std::string result(prefix);
    std::string client;
    for (size_t pos=prefix.size();pos<link.size();) {
        const size_t end=link.find('&',pos);
        const auto entry=link.substr(pos,end-pos);
        const auto sep=entry.find('=');
        const auto key=entry.substr(0,sep);
        if (sep==std::string::npos || key.empty() ||
            key.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")!=std::string::npos ||
            key=="client_secret" || key=="access_token" || key=="device_code" || key=="user_code")
            throw std::runtime_error("授权链接参数无效");
        if(key=="client_id") {
            if(!client.empty()) throw std::runtime_error("授权链接包含多个 Client ID");
            client=entry.substr(sep+1);
            if(!validClientId(client)) throw std::runtime_error("授权链接中的 Client ID 格式无效");
        }
        if(key!="login" && key!="prompt") result+=entry+"&";
        if(end==std::string::npos)break;
        pos=end+1;
    }
    if(client.empty()) throw std::runtime_error("授权链接缺少 Client ID");
    return {result+"prompt=select_account&login="+encode(login),client};
}

Json deviceResult(const Json& data, bool start, int interval) {
    const auto error=data.value("error","");
    if(error=="slow_down" || error=="authorization_pending") {
        if(start) throw std::runtime_error("无法发起登录");
        if(error=="slow_down") interval=std::max(interval+5,data.value("interval",0));
        return {{"pending",true},{"interval",interval}};
    }
    if(error=="access_denied") throw std::runtime_error("已拒绝授权");
    if(error=="expired_token") throw std::runtime_error("设备码已过期，请重新登录");
    if(error=="device_flow_disabled") throw std::runtime_error("应用尚未启用设备码登录，请联系应用管理员开启 Enable Device Flow，或改用 Token 登录");
    if(error=="incorrect_client_credentials") throw std::runtime_error("GitHub 未识别此应用，请核对 Client ID 或改用 Token 登录");
    if(!error.empty()) throw std::runtime_error("授权失败，请检查 Client ID 和 Device Flow 设置");
    if(start) {
        if(data.value("verification_uri","")!="https://github.com/login/device")
            throw std::runtime_error("未知的设备验证页面");
        auto code=data.at("user_code").get<std::string>();
        if(code.empty() || code.size()>20 || data.at("device_code").get<std::string>().empty())
            throw std::runtime_error("无效的设备码");
        return {{"code",code},{"device",data.at("device_code")},
                {"interval",std::clamp(data.value("interval",5),1,900)},
                {"expires",std::clamp(data.value("expires_in",900),1,900)}};
    }
    return {{"token",data.at("access_token").get<std::string>()}};
}
}
