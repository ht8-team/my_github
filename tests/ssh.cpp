#include "ssh.hpp"
#include <fstream>
#include <iostream>
using namespace mygh;
namespace mygh { Json readPinnedBranches(const Json&,const std::string&); }
std::string readFile(const char* path) {
    std::ifstream f(path);
    if (!f) throw std::runtime_error("fixture missing");
    return std::string(std::istreambuf_iterator<char>(f),{});
}
int main(int argc,char** argv) {
    if (argc!=6) return 1;
    Json p={{"sshKey",readFile(argv[1])},{"sshPass","fixture-only"},{"sshRepo","example/repo"}};
    auto id=sshProfileId(p);
    if (!id.starts_with("ssh-")) return 2;
    p["sshCert"]=readFile(argv[2]);
    if (sshProfileId(p)!=id) return 3;
    for(auto bad: {Json{{"sshRepo","bad/name'"}},Json{{"sshPass","wrong"}},
                   Json{{"sshCert","not a certificate"}},Json{{"id","321"}}}) {
        auto data=p;
        data.update(bad);
        try { sshProfileId(data); return 4; } catch (const std::runtime_error&) {}
    }
    if (execute(p,{{"op","inbox"}}).value("ok",true)) return 5;
    p.update(Json{{"host","127.0.0.1"},{"mode","http"},{"port",std::stoi(argv[3])}});
    auto rejected=execute(p,{{"op","check"}});
    if (rejected.value("error","").find("指纹")==std::string::npos) {
        std::cerr<<rejected.value("error","unexpected host acceptance")<<'\n'; return 6;
    }
    for (int i=0;i<2;++i) {
        if (i==1) {
            p["mode"]="socks5"; p["port"]=std::stoi(argv[4]); p.erase("sshCert");
        }
        auto result=readPinnedBranches(p,argv[5]);
        const auto& rows=result.at("rows");
        if(rows.size()!=2 || rows[0]["title"]!="main" || rows[1]["title"]!="dev" ||
           rows[1]["detail"]!=std::string(40,'b')) return 7;
    }
    std::cout<<"SSH key, certificate and profile isolation passed\n";
}
