#pragma once
#include "github.hpp"
#include <windows.h>
#include <wincrypt.h>
#include <shlobj.h>
#include <algorithm>
#include <fstream>
#include <filesystem>
#include <vector>

namespace vault {
namespace fs = std::filesystem;
using mygh::Json;
inline fs::path legacyBase() {
    PWSTR path = nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &path)))
        throw std::runtime_error("LocalAppData unavailable");
    fs::path result(path);
    CoTaskMemFree(path);
    return result / L"MyGitHub";
}
inline fs::path portableBase() {
    std::wstring path(32768,L'\0');
    auto size=GetModuleFileNameW(nullptr,path.data(),DWORD(path.size()));
    if(!size || size>=path.size())throw std::runtime_error("Program directory unavailable");
    path.resize(size);
    return fs::path(path).parent_path()/L"MyGitHub.data";
}
// Resolve once per process. Never change stores midway through a save, and
// never hide a populated legacy store by creating a blank portable one.
inline fs::path chooseBase(const fs::path& portable,const fs::path& legacy) {
    if(fs::is_directory(portable))return portable;
    if(fs::exists(legacy))return legacy;
    std::error_code ec;
    if(fs::create_directory(portable,ec) || fs::is_directory(portable,ec))return portable;
    return legacy;
}
inline fs::path root() {
    static const auto path=chooseBase(portableBase(),legacyBase())/L"accounts";
    return path;
}
inline std::vector<fs::path> unavailable;
inline fs::path file(const Json& p,const fs::path& dir=root()) {
    auto id = p.at("id").get<std::string>();
    bool ssh = id.size()==44 && id.starts_with("ssh-") &&
               id.find_first_not_of("0123456789abcdef",4)==std::string::npos;
    if (ssh!=p.contains("sshRepo") || id.empty() || (!ssh && id.find_first_not_of("0123456789")!=std::string::npos))
        throw std::runtime_error("Invalid account");
    return dir / (id + ".dpapi");
}
inline void save(const Json& p,const fs::path& dir=root()) {
    auto dest = file(p,dir);
    fs::create_directories(dest.parent_path());
    auto tmp = dest;
    tmp += L".tmp";
    auto text = p.dump();
    DATA_BLOB src{static_cast<DWORD>(text.size()), reinterpret_cast<BYTE*>(text.data())}, out{};
    BOOL success = CryptProtectData(&src, L"MyGitHub", nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out);
    SecureZeroMemory(text.data(), text.size());
    if (!success) throw std::runtime_error("DPAPI");
    if (out.cbData>1024*1024) { LocalFree(out.pbData); throw std::runtime_error("Record too large"); }
    std::ofstream stream(tmp, std::ios::binary | std::ios::trunc);
    stream.write(reinterpret_cast<char*>(out.pbData), out.cbData);
    LocalFree(out.pbData);
    stream.close();
    if(stream && std::find(unavailable.begin(),unavailable.end(),dest)!=unavailable.end()) {
        auto preserved=dest;
        preserved+=L".unreadable."+std::to_wstring(GetTickCount64());
        fs::copy_file(dest,preserved);
    }
    if (!stream || !MoveFileExW(tmp.c_str(), dest.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        throw std::runtime_error("Write failed");
    std::erase(unavailable,dest);
}

inline std::vector<Json> load(const fs::path& dir=root(),std::vector<fs::path>& failed=unavailable,const fs::path& only={}) {
    std::vector<Json> result;
    failed.clear();
    if (!fs::exists(dir)) return result;
    for (const auto& e : fs::directory_iterator(dir)) {
        if (!only.empty() && e.path()!=only) continue;
        if (e.path().extension() != L".dpapi") continue;
        try {
        if(!e.is_regular_file())continue;
        if (e.file_size()>1024*1024) throw std::runtime_error("Record too large");
        std::ifstream stream(e.path(),std::ios::binary);
        std::string bin((std::istreambuf_iterator<char>(stream)), {});
        DATA_BLOB src{static_cast<DWORD>(bin.size()), reinterpret_cast<BYTE*>(bin.data())}, out{};
        if (!CryptUnprotectData(&src, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out))
            throw std::runtime_error("DPAPI");
        Json p = Json::parse(out.pbData, out.pbData + out.cbData, nullptr, false);
        SecureZeroMemory(out.pbData, out.cbData);
        LocalFree(out.pbData);
        if (p.is_discarded() || file(p,dir) != e.path()) throw std::runtime_error("Account record invalid");
        for(auto key:{"name","login","mode","host","token","group","note","user","password","sshRepo","sshPass","sshCert","sshKey","client"})
            if(p.contains(key) && !p.at(key).is_string())throw std::runtime_error("Invalid profile field");
        if(p.contains("port") && !p.at("port").is_number_integer())throw std::runtime_error("Invalid port");
        result.push_back(std::move(p));
        } catch(const std::exception&) {
            failed.push_back(e.path());
        }
    }
    return result;
}

// The selection is a reference. Never duplicate account or proxy credentials.
inline void rememberSelection(const std::string& id,const fs::path& dir,const Json& checkout=nullptr) {
    fs::create_directories(dir);
    auto lock=CreateFileW((dir/L"session.lock").c_str(),GENERIC_WRITE,0,nullptr,OPEN_ALWAYS,
        FILE_ATTRIBUTE_TEMPORARY|FILE_FLAG_DELETE_ON_CLOSE,nullptr);
    if(lock==INVALID_HANDLE_VALUE)throw std::runtime_error("账号选择正被其他窗口使用");
    struct Close {HANDLE handle;~Close(){CloseHandle(handle);}} close{lock};
    Json record={{"id","0"},{"active",id}};
    if(checkout.is_object())record["checkout"]=checkout;
    save(record,dir);
}
struct Session {
    int account=-1;
    Json checkout=nullptr;
    bool operator==(const Session&) const=default;
};
inline Session initialSession(const std::vector<Json>& profiles,const fs::path& dir) {
    std::vector<fs::path> failed;
    auto saved=load(dir,failed);
    if(!failed.empty())return {};
    if(saved.empty())return {profiles.size()==1?0:-1};
    const auto& record=saved.front();
    if(saved.size()!=1 || record.at("id")!="0" || !record.contains("active") || !record.at("active").is_string())return {};
    Session result;
    // An explicitly selected offline profile is distinct from an unavailable account.
    if(record.at("active")!="") {
        for(size_t i=0;i<profiles.size();++i)
            if(profiles[i].at("id")==record.at("active"))result.account=static_cast<int>(i);
        if(result.account<0)return {};
    }
    if(auto it=record.find("checkout");it!=record.end() && it->is_object() &&
       it->contains("path") && it->at("path").is_string() && it->contains("directory") && it->contains("admin"))
        result.checkout=*it;
    return result;
}
inline int initialAccount(const std::vector<Json>& profiles,const fs::path& dir) {
    return initialSession(profiles,dir).account;
}
}
