#include "ssh_signature.hpp"
#include <stdexcept>

namespace mygh::sshsig {
namespace {
void require(bool ok) {if(!ok)throw std::runtime_error("无法创建或使用 Ed25519 签名密钥");}
std::string base64(std::string_view data) {
    std::string result(4*((data.size()+2)/3)+1,'\0');
    int n=EVP_EncodeBlock(reinterpret_cast<unsigned char*>(result.data()),
        reinterpret_cast<const unsigned char*>(data.data()),int(data.size()));
    require(n>0);
    result.resize(n);
    return result;
}
std::string digest(const EVP_MD* md,std::string_view data) {
    unsigned char result[EVP_MAX_MD_SIZE];
    unsigned int n=0;
    require(EVP_Digest(data.data(),data.size(),result,&n,md,nullptr)==1);
    return {reinterpret_cast<const char*>(result),n};
}
std::string field(std::string_view data) {
    // All SSH strings here contain only fixed-size fields, never the commit itself.
    require(data.size()<256);
    std::string bytes(3,'\0');
    bytes+=char(data.size());
    bytes+=data;
    return bytes;
}
std::string blob(EVP_PKEY* key) {
    unsigned char pub[32];
    size_t n=sizeof pub;
    require(EVP_PKEY_get_raw_public_key(key,pub,&n)==1 && n==sizeof pub);
    return field("ssh-ed25519")+field({reinterpret_cast<const char*>(pub),n});
}
}
Key generate() {
    std::unique_ptr<EVP_PKEY_CTX,decltype(&EVP_PKEY_CTX_free)> ctx(
        EVP_PKEY_CTX_new_id(EVP_PKEY_ED25519,nullptr),EVP_PKEY_CTX_free);
    require(ctx && EVP_PKEY_keygen_init(ctx.get())==1);
    EVP_PKEY* key=nullptr;
    require(EVP_PKEY_keygen(ctx.get(),&key)==1);
    return Key(key,EVP_PKEY_free);
}
std::string publicKey(EVP_PKEY* key) {return "ssh-ed25519 "+base64(blob(key));}
std::string fingerprint(std::string_view text) {
    require(text.size()==80 && text.starts_with("ssh-ed25519 "));
    unsigned char bytes[51];
    require(EVP_DecodeBlock(bytes,reinterpret_cast<const unsigned char*>(text.data()+12),68)==51);
    std::string_view raw(reinterpret_cast<const char*>(bytes),51);
    require(raw.starts_with(field("ssh-ed25519")+std::string("\0\0\0\x20",4)) && base64(raw)==text.substr(12));
    auto fp=base64(digest(EVP_sha256(),raw));
    while(fp.ends_with('='))fp.pop_back();
    return "SHA256:"+fp;
}
std::string signGit(EVP_PKEY* key,std::string_view commit) {
    // OpenSSH PROTOCOL.sshsig, version 1. The signed data excludes the
    // envelope's version and public key. The namespace is always "git".
    auto meta=field("git")+field("")+field("sha512");
    auto payload="SSHSIG"+meta+field(digest(EVP_sha512(),commit));
    std::unique_ptr<EVP_MD_CTX,decltype(&EVP_MD_CTX_free)> ctx(EVP_MD_CTX_new(),EVP_MD_CTX_free);
    require(ctx && EVP_DigestSignInit(ctx.get(),nullptr,nullptr,nullptr,key)==1);
    unsigned char sig[64];
    size_t n=sizeof sig;
    require(EVP_DigestSign(ctx.get(),sig,&n,reinterpret_cast<const unsigned char*>(payload.data()),payload.size())==1 && n==sizeof sig);
    auto signature=field("ssh-ed25519")+field({reinterpret_cast<const char*>(sig),n});
    auto encoded=base64(std::string("SSHSIG\0\0\0\1",10)+field(blob(key))+meta+field(signature));
    std::string armor="-----BEGIN SSH SIGNATURE-----\n";
    for(size_t i=0;i<encoded.size();i+=76)armor+=encoded.substr(i,76)+"\n";
    return armor+"-----END SSH SIGNATURE-----";
}
}
