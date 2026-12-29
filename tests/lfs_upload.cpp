#include "remote.hpp"
#include "local.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
using namespace mygh;
namespace fs=std::filesystem;
int main(int argc,char** argv) {
    if(argc!=9)return 1;
    const std::string path=argv[1],mode=argv[2],scenario=argv[5],oid=argv[6],historic=argv[7];
    const bool publish=scenario=="publish" || scenario=="publish-decline",tag=scenario=="tag";
    Json profile={{"id","41"},{"login","example"},{"mode",mode},{"host","127.0.0.1"},
                  {"port",std::stoi(argv[3])},{"token","fixture-"+mode}};
    auto version=local(path,{{"op","changes"}}).at("version");
    Json q={{"op","push"},{"repo","example/testing"},{"confirmedId","41"},{"version",version}};
    if(publish)q.update(Json{{"op","publishRepository"},{"confirmed",true},{"personal",true},
                             {"ownerId","41"},{"description","LFS fixture"},{"private",true}});
    if(tag)q.update(Json{{"op","pushTag"},{"name","sample"},{"target",argv[8]},{"sha",historic},{"confirmed",true}});
    Transfer progress;
    int reviews=0;
    bool valid=true;
    if(scenario!="unattended")progress.confirmLfs=[&](const Json& plan) {
        ++reviews;
        auto& files=plan.at("files");
        valid=files.size()==1 && files[0].at("sha256")==oid && files[0].at("commit")==historic &&
              files[0].at("path")=="a.bin" && files[0].at("bytes")==plan.at("bytes") &&
              plan.at("bytes")==256*3001 && plan.at("created")==publish &&
              plan.at("ref")== (tag?"refs/tags/sample":"refs/heads/main") &&
              plan.at("tip")== (tag?Json(historic):version.at("head")) &&
              plan.dump().find("signed-fixture")==std::string::npos && !plan.contains("actions");
        if(scenario=="changed")std::ofstream(fs::path(path)/".git"/"config",std::ios::app)
            <<"\n[remote \"origin\"]\n  pushurl = https://github.com/example/other.git\n";
        if(scenario=="cancel")progress.cancel=true;
        return valid && scenario!="decline" && scenario!="publish-decline";
    };
    auto r=remote(path,profile,q,progress,argv[4]);
    bool sent=scenario=="ok" || scenario=="publish" || tag;
    bool success=sent || scenario=="exists";
    bool review=sent || scenario=="publish-decline" || scenario=="decline" || scenario=="changed" || scenario=="cancel" ||
                scenario=="corrupt" || scenario=="verify" || scenario=="redirect";
    if(!valid || (scenario=="publish-decline" && r.value("stage","")!="linked") || r.value("ok",false)!=success || reviews!=int(review) ||
       r.dump().find("signed-fixture")!=std::string::npos || r.dump().find("fixture-"+mode)!=std::string::npos ||
       progress.lfsSent.load()!=unsigned(sent) || (sent && progress.lfsBytes.load()!=256*3001)) {
        std::cerr<<"LFS push "<<mode<<" "<<scenario<<" reviews="<<reviews<<" valid="<<valid<<" sent="
                 <<progress.lfsSent.load()<<" "<<r.dump()<<std::endl;
        return 2;
    }
    return 0;
}
