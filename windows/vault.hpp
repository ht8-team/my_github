#pragma once
#include "github.hpp"
#include <windows.h>
#include <wincrypt.h>
#include <shlobj.h>
#include <fstream>
#include <filesystem>
#include <vector>

namespace vault {
namespace fs = std::filesystem;
using mygh::Json;
inline fs::path root() {
    PWSTR path = nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &path)))
        throw std::runtime_error("LocalAppData unavailable");
    fs::path result(path);
    CoTaskMemFree(path);
    return result / L"MyGitHub" / L"accounts";
}
inline fs::path file(const Json& p) {
    auto id = p.at("id").get<std::string>();
    bool ssh = id.size()==44 && id.starts_with("ssh-") &&
               id.find_first_not_of("0123456789abcdef",4)==std::string::npos;
    if (ssh!=p.contains("sshRepo") || id.empty() || (!ssh && id.find_first_not_of("0123456789")!=std::string::npos))
        throw std::runtime_error("Invalid account");
    return root() / (id + ".dpapi");
}
inline void save(const Json& p) {
    auto dest = file(p);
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
    if (!stream || !MoveFileExW(tmp.c_str(), dest.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        throw std::runtime_error("Write failed");
}

inline std::vector<Json> load() {
    std::vector<Json> result;
    if (!fs::exists(root())) return result;
    for (const auto& e : fs::directory_iterator(root())) {
        if (e.path().extension() != L".dpapi" || !e.is_regular_file()) continue;
        if (e.file_size()>1024*1024) throw std::runtime_error("Record too large");
        std::ifstream stream(e.path(),std::ios::binary);
        std::string bin((std::istreambuf_iterator<char>(stream)), {});
        DATA_BLOB src{static_cast<DWORD>(bin.size()), reinterpret_cast<BYTE*>(bin.data())}, out{};
        if (!CryptUnprotectData(&src, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out))
            throw std::runtime_error("DPAPI");
        Json p = Json::parse(out.pbData, out.pbData + out.cbData, nullptr, false);
        SecureZeroMemory(out.pbData, out.cbData);
        LocalFree(out.pbData);
        if (p.is_discarded() || file(p) != e.path()) throw std::runtime_error("Account record invalid");
        result.push_back(std::move(p));
    }
    return result;
}
}
