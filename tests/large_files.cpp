#include "large_files.hpp"
#include "local.hpp"
#include "lfs_fixture.hpp"
#include <chrono>
#include <iostream>
using namespace mygh;
using namespace mygh::gitdetail;
namespace fs=std::filesystem;
int main() {
    auto folder=fs::temp_directory_path()/("mygh-files-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directories(folder);
    struct Cleanup {fs::path dir;~Cleanup(){std::error_code ec;fs::remove_all(dir,ec);}} cleanup{folder};
    auto call=[&](Json request,bool ok=true,ImageDiff* images=nullptr) {
        auto r=local(folder.string(),request,images);
        if(r.value("ok",false)!=ok)throw std::runtime_error(request.dump()+" => "+r.dump());
        return r;
    };
    auto state=[&]{return call({{"op","changes"}});};
    auto action=[&](const char* op,const char* path,bool ok=true) {
        return call({{"op",op},{"path",path},{"version",state().at("version")},{"message","snapshot"},
            {"author","Example"},{"email","example@example.invalid"}},ok);
    };
    auto selected=[&](const char* path,bool staged,uint64_t bytes,bool ok) {
        auto item=Json{{"path",path},{"staged",staged}};
        if(bytes)item["reviewBytes"]=bytes;
        return call({{"op","commit"},{"version",state().at("version")},{"files",Json::array({item})},
            {"message","reviewed"},{"author","Example"},{"email","example@example.invalid"}},ok);
    };
    call({{"op","init"}});
    std::ofstream(folder/".gitattributes",std::ios::binary)<<"*.png filter=lfs -text\n";
    action("stage",".gitattributes");action("commit","");
    auto large=folder/"large.dat";
    std::ofstream(large,std::ios::binary)<<"1";
    constexpr uint64_t mib=1024*1024;
    auto resize=[&](uint64_t n){
        fs::resize_file(large,n);
        return state().at("rows").at(0);
    };
    if(resize(50*mib).contains("largeBytes") || resize(50*mib+1).at("overLimit") ||
       resize(100*mib).at("overLimit") || !resize(100*mib+1).at("overLimit"))return 1;
    auto prior=state().at("version");
    selected("large.dat",false,0,false);
    selected("large.dat",false,100*mib,false);
    if(state().at("version")!=prior)return 2;
    resize(51*mib);
    action("stage","large.dat");
    fs::resize_file(large,1);
    auto versions=state().at("rows");
    if(versions.size()!=2 || versions.at(0).at("largeBytes")!=51*mib || versions.at(1).contains("largeBytes"))return 3;
    selected("large.dat",true,0,false);
    selected("large.dat",true,51*mib,true);
    fs::remove(large);
    action("stage","large.dat");action("commit","");
    std::string a("\x89PNG\r\n\x1a\n",8);a+="first";
    auto b=a+"new";
    CacheSample first(folder,a),second(folder,b);
    auto parsed=lfsPointer(first.pointer);
    if(!parsed || parsed->size!=a.size() || lfsPointer(first.pointer+"\n") ||
       lfsPointer(first.pointer.substr(0,first.pointer.size()-1)) ||
       lfsPointer(first.pointer.substr(0,first.pointer.find("size "))+"size 18446744073709551616\n") ||
       lfsPointer(first.pointer.substr(0,first.pointer.find("size "))+"size 01\n"))return 4;
    auto bad=first.pointer;bad.replace(bad.find("sha256:")+7,3,"../");
    if(lfsPointer(bad))return 5;
    auto write=[&](const std::string& content) {std::ofstream(folder/"sample.png",std::ios::binary)<<content;};
    write("not a pointer\n");
    if(!state().at("rows").at(0).value("lfsRaw",false))return 6;
    action("stage","sample.png",false);
    selected("sample.png",false,0,false);
    auto plain=call({{"op","diff"},{"path","sample.png"}});
    if(plain.contains("lineKeys") || plain.contains("hunks"))return 7;
    write(first.pointer);
    action("stage","sample.png");
    auto tip=action("commit","").at("commit");
    write(second.pointer);
    ImageDiff images;
    Json work={{"op","diff"},{"path","sample.png"}};
    auto match=[](const auto& bytes,const auto& expected){return std::string(bytes.begin(),bytes.end())==expected;};
    call(work,true,&images);
    if(!images.cachedBefore || !images.cachedAfter || !match(images.before,a) || !match(images.after,b))return 8;
    std::ofstream(second.object,std::ios::binary)<<std::string(b.size(),'x');
    auto fallback=call(work,true,&images);
    if(images.lfsIssue.empty() || !images.after.empty() || fallback.value("text","").find("sha256:")==std::string::npos)return 9;
    fs::remove(second.object);
    call(work,true,&images);
    if(images.lfsIssue.empty() || !images.before.empty())return 10;
#ifndef _WIN32
    std::ofstream(folder/"outside",std::ios::binary)<<b;
    fs::create_symlink(folder/"outside",second.object);
    call(work,true,&images);
    if(images.lfsIssue.empty() || images.cachedAfter)return 11;
#endif
    call({{"op","diff"},{"sha",tip},{"fileIndex",0}},true,&images);
    if(!images.cachedAfter || images.cachedBefore || !match(images.after,a))return 12;
    std::cout<<"PASS size boundaries, staged blob, selection, LFS pointers and verified cache"<<std::endl;
}
