#include "remote.hpp"
#include "local.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <thread>
#include <chrono>
using namespace mygh;
namespace fs=std::filesystem;
int main(int argc,char** argv) {
    if(argc!=6)return 1;
    const std::string path=argv[1],mode=argv[2],scenario=argv[5];
    Json profile={{"id",mode},{"mode",mode},{"host","127.0.0.1"},{"port",std::stoi(argv[3])},{"token","fixture-"+mode}};
    auto version=local(path,{{"op","changes"}}).at("version");
    auto scan=[&]{return local(path,{{"op","checkoutLfsPreview"},{"version",version}}).at("files");};
    auto files=scan();
    if(files.size()!=2 || !files[0].value("download",false) || !files[1].value("download",false))return 2;
    Json request={{"op","fetchLfs"},{"repo","example/testing"},{"confirmedId",mode},{"confirmed",true},
                  {"files",files},{"version",version}};
    auto reject=[&](Json q) {
        Transfer progress;
        auto r=remote(path,profile,q,progress,argv[4]);
        if(r.value("ok",true) || progress.objects)throw std::runtime_error("invalid request reached transfer");
    };
    auto q=request;q["confirmed"]=false;reject(q);
    q=request;q["confirmedId"]="another";reject(q);
    q=request;q["repo"]="example/other";reject(q);
    q=request;q["version"]["index"]="changed";reject(q);
    q=request;q["files"][0]["bytes"]=1;reject(q);
    q=request;q["files"][0]["sha256"]=std::string(64,'0');reject(q);
    q=request;q["files"][1]=files[0];reject(q);
    auto config=fs::path(path)/".lfsconfig";
    std::ofstream(config)<<"[lfs]\n url = https://example.invalid\n";
    reject(request);
    fs::remove(config);
    Transfer progress;
    std::jthread cancel;
    if(scenario=="cancel")cancel=std::jthread([&](std::stop_token stop){
        while(!stop.stop_requested() && !progress.bytes)std::this_thread::sleep_for(std::chrono::milliseconds(5));
        if(!stop.stop_requested())progress.cancel=true;
    });
    auto result=remote(path,profile,request,progress,argv[4]);
    if(cancel.joinable()){cancel.request_stop();cancel.join();}
    if(result.dump().find("signed-fixture")!=std::string::npos || result.dump().find("fixture-"+mode)!=std::string::npos)return 3;
    if(scenario!="ok") {
        if(result.value("ok",true) || progress.received || scan()!=files || (scenario=="cancel" && !progress.cancel)) {
            std::cerr<<scenario<<" "<<result<<std::endl;return 4;
        }
        return 0;
    }
    if(!result.value("ok",false) || result.value("downloaded",0)!=1 || progress.objects!=1 ||
       progress.received!=1 || progress.bytes.load()!=files[0].at("bytes").get<uint64_t>()) {
        std::cerr<<result<<std::endl;return 5;
    }
    auto ready=scan();
    if(ready.size()!=2 || ready[0].at("issue")!="" || ready[1].at("issue")!="")return 6;
    auto first=fs::path(path)/"a.bin";
    std::ofstream(first,std::ios::binary)<<"new edit";
    auto restore=[&](Json selection){
        return local(path,{{"op","checkoutLfs"},{"files",selection},{"confirmed",true},{"version",version}});
    };
    auto protectedEdit=restore(Json::array({ready[0]}));
    if(protectedEdit.at("restored")!=0 || fs::file_size(first)!=8)return 7;
    fs::copy_file(fs::path(path)/"b.bin",first,fs::copy_options::overwrite_existing);
    auto restored=restore(ready);
    if(restored.at("restored")!=2 || !restored.at("failures").empty())return 8;
    return 0;
}
