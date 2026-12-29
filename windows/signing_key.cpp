#include "ssh_signature.hpp"
#include "signing_key.hpp"
#include <windows.h>
#include <wincrypt.h>
#include <stdexcept>
#include <vector>

namespace signing {
namespace {
struct Blob : DATA_BLOB {
    Blob():DATA_BLOB{}{}
    Blob(const Blob&)=delete;
    ~Blob(){if(pbData){SecureZeroMemory(pbData,cbData);LocalFree(pbData);}}
};
DATA_BLOB bytes(std::string& text) {
    return {DWORD(text.size()),reinterpret_cast<BYTE*>(text.data())};
}
std::string domain(const std::string& owner) {
    if(owner.empty())throw std::runtime_error("请选择提交档案");
    return "MyGitHub/commit-signing/v1/"+owner;
}
void require(bool ok) {if(!ok)throw std::runtime_error("此档案的签名密钥不可用，请检查本机 Windows 用户和档案");}
}
Key create(const std::string& owner) {
    auto scope=domain(owner);
    auto entropy=bytes(scope);
    auto key=mygh::sshsig::generate();
    struct Seed {BYTE data[32];~Seed(){SecureZeroMemory(data,sizeof data);}} seed{};
    size_t n=sizeof seed.data;
    require(EVP_PKEY_get_raw_private_key(key.get(),seed.data,&n)==1 && n==sizeof seed.data);
    DATA_BLOB raw{DWORD(n),seed.data};
    Blob sealed;
    require(CryptProtectData(&raw,L"MyGitHub SSH signing",&entropy,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&sealed));
    DWORD size=0;
    constexpr auto flags=CRYPT_STRING_BASE64|CRYPT_STRING_NOCRLF;
    require(CryptBinaryToStringA(sealed.pbData,sealed.cbData,flags,nullptr,&size) && size>1);
    std::string encoded(size,'\0');
    require(CryptBinaryToStringA(sealed.pbData,sealed.cbData,flags,encoded.data(),&size));
    encoded.resize(size);
    return {mygh::sshsig::publicKey(key.get()),std::move(encoded)};
}
mygh::CommitSigner bindKey(const std::string& owner,const Key& key) {
    return {key.publicKey,[owner,key](std::string_view content) {
        auto scope=domain(owner);
        auto entropy=bytes(scope);
        require(!key.sealed.empty() && key.sealed.size()<=8192);
        std::vector<BYTE> decoded(key.sealed.size());
        DATA_BLOB sealed{DWORD(decoded.size()),decoded.data()};
        require(CryptStringToBinaryA(key.sealed.data(),DWORD(key.sealed.size()),CRYPT_STRING_BASE64,
            sealed.pbData,&sealed.cbData,nullptr,nullptr));
        Blob seed;
        require(CryptUnprotectData(&sealed,nullptr,&entropy,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&seed) && seed.cbData==32);
        mygh::sshsig::Key privateKey(EVP_PKEY_new_raw_private_key(EVP_PKEY_ED25519,nullptr,seed.pbData,seed.cbData),EVP_PKEY_free);
        require(privateKey && mygh::sshsig::publicKey(privateKey.get())==key.publicKey);
        return mygh::sshsig::signGit(privateKey.get(),content);
    }};
}
}
