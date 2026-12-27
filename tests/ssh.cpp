#include "ssh.hpp"
#include <fstream>
#include <iostream>
using namespace mygh;
std::string readFile(const char* path) {
    std::ifstream f(path);
    if (!f) throw std::runtime_error("fixture missing");
    return std::string(std::istreambuf_iterator<char>(f),{});
}
int main(int argc,char** argv) {
    if (argc!=3) return 1;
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
    std::cout<<"SSH key, certificate and profile isolation passed\n";
}
