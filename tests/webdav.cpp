#include "webdav.hpp"
#include "backup.hpp"
#include <fstream>
#include <iostream>
#include <stdexcept>

using mygh::Json;
int main(int argc,char** argv) {
    if(argc!=4)return 2;
    const std::string root=argv[1],ca=argv[2],password="fixture-zip-only";
    auto sync=[&](std::string url,Json profiles,std::string pw) {
        return mygh::syncProfiles({{"url",url},{"user","alice"},{"password","dav-only"}},pw,profiles,ca);
    };
    auto check=[](bool condition){if(!condition)throw std::runtime_error("unexpected WebDAV result");};
    auto reject=[&](std::string url,Json profiles,std::string pw,std::string expected) {
        try {sync(url,profiles,pw);}
        catch(const std::runtime_error& e) {
            if(std::string(e.what()).find(expected)!=std::string::npos)return;
            throw;
        }
        throw std::runtime_error("unexpected success");
    };
    auto first=Json::array({{{"id","1"},{"login","first"},{"token","mock-token-A"},{"mode","socks5"},
        {"host","localhost"},{"port",1080},{"password","mock-route-secret"}}});
    auto second=Json::array({{{"id","2"},{"login","second"},{"token","mock-token-B"}}});
    auto url=root+"/vault.zip";
    reject("http://localhost/a.zip",nullptr,password,"HTTPS");
    reject("https://alice@localhost/a.zip",nullptr,password,"地址");
    reject(url,nullptr,"dav-only","密码");
    reject(root+"/redirect.zip",nullptr,password,"302");
    reject(url,nullptr,password,"找不到");
    check(sync(url,first,password).at("count")==1);
    check(sync(url,nullptr,password)==first);
    reject(url,second,"wrong","密码");
    reject(root+"/conflict.zip",second,password,"变化");
    reject(root+"/missing-etag.zip",second,password,"ETag");
    check(sync(root+"/weak.zip",nullptr,password)==first);
    reject(root+"/weak.zip",second,password,"ETag");
    check(sync(url,second,password).at("count")==2);
    first[0]["note"]="更新";
    check(sync(url,first,password).at("count")==2);
    auto all=sync(url,nullptr,password);
    check(all.size()==2 && all[0]==first[0] && all[1]==second[0]);
    auto bytes=mygh::makeBackup(all,password);
    std::ofstream out(argv[3],std::ios::binary);
    out.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());
    check(out.good());
}
