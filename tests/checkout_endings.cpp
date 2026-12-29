#include "checkout_endings.hpp"
#include "git_handles.hpp"
#include "local.hpp"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>

using namespace mygh;
using namespace mygh::gitdetail;
namespace fs=std::filesystem;
int main() {
    auto dir=fs::temp_directory_path()/("mygh-eol-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directories(dir);
    struct Cleanup {fs::path path;~Cleanup(){std::error_code ec;fs::remove_all(path,ec);}} cleanup{dir};
    auto require=[](bool ok,int line) {
        if(!ok)throw std::runtime_error("checkout endings check failed at "+std::to_string(line));
    };
    auto call=[&](Json request) {
        auto result=local(dir.string(),request);
        if(!result.value("ok",false))throw std::runtime_error(result.value("error","local operation failed"));
        return result;
    };
    call({{"op","init"}});
    Handle<git_repository,git_repository_free> repo;
    check(git_repository_open(repo.out(),dir.string().c_str()));
    Handle<git_config,git_config_free> config;
    check(git_repository_config(config.out(),repo));
    auto setting=[&](const char* name,const char* value){check(git_config_set_string(config,name,value));};
    setting("core.autocrlf","false");setting("core.safecrlf","warn");setting("core.eol","lf");
    setting("commit.gpgsign","false");
    auto write=[&](const char* file,const std::string& bytes){std::ofstream(dir/file,std::ios::binary)<<bytes;};
    auto diff=[&](const char* file,bool staged=false,bool filter=false) {
        return call({{"op","diff"},{"path",file},{"staged",staged},{"ignoreWhitespace",filter}});
    };
    auto forecast=[&](const char* file,int line,bool filter=false) {
        auto result=diff(file,false,filter);
        if(!result.contains("checkoutEndings"))
            throw std::runtime_error(std::string("missing checkout forecast for ")+file+" at "+std::to_string(line));
        return result.at("checkoutEndings");
    };
    auto state=[&]{return call({{"op","changes"}}).at("version");};
    auto stage=[&](const char* file){call({{"op","stage"},{"path",file},{"version",state()}});};
    write(".gitattributes","*.cmd text eol=crlf\n*.sh text eol=lf\n*.raw -text\n*.id text ident eol=crlf\n"
          "*.enc text eol=crlf working-tree-encoding=UTF-8\n*.ext text eol=crlf filter=custom\n*.plain text\n");
    write("sample.cmd","old\r\n");
    write("sample.sh","old\n");
    for(auto file:{".gitattributes","sample.cmd","sample.sh"})stage(file);
    call({{"op","commit"},{"version",state()},{"message","start"},{"author","Lin"},{"email","lin@example.invalid"}});
    write("sample.cmd","one\ntwo\r\nthree\nend");
    write("sample.sh","one\r\ntwo\nthree\r\nend");
    auto before=state();
    auto win=forecast("sample.cmd",__LINE__);
    auto unixInfo=forecast("sample.sh",__LINE__);
    require(win.at("from")=="LF" && win.at("to")=="CRLF" && win.at("count")==2 &&
        win.at("before")==Json{{"lf",2},{"crlf",1}} && win.at("normalized")==Json{{"lf",3},{"crlf",0}} &&
        win.at("after")==Json{{"lf",0},{"crlf",3}} && win.at("attributes")=="text eol=crlf",__LINE__);
    require(unixInfo.at("from")=="CRLF" && unixInfo.at("to")=="LF" && unixInfo.at("count")==2 &&
        unixInfo.at("before")==Json{{"lf",1},{"crlf",2}} && unixInfo.at("after")==unixInfo.at("normalized"),__LINE__);
    require(forecast("sample.cmd",__LINE__,true)==win && state()==before,__LINE__);
    // Preview cannot create the would-be blob, even when the index is empty.
    std::string normal="one\ntwo\nthree\nend";
    git_oid id{};
    check(git_odb_hash(&id,normal.data(),normal.size(),GIT_OBJECT_BLOB));
    Handle<git_odb,git_odb_free> db;
    check(git_repository_odb(db.out(),repo));
    require(!git_odb_exists(db,&id),__LINE__);
    stage("sample.cmd");
    require(!diff("sample.cmd",true).contains("checkoutEndings") && git_odb_exists(db,&id),__LINE__);
    write("sample.cmd","updated\r\n");
    require(!diff("sample.cmd").contains("checkoutEndings"),__LINE__);
    for(auto file:{"stable.cmd","plain.raw","test.enc","test.id","test.ext","plain.txt","test.plain"}) {
        write(file,std::string(file)=="stable.cmd"?"already\r\n":"new\n");
        require(!diff(file).contains("checkoutEndings"),__LINE__);
    }
    write("untracked.cmd","new\n");
    require(forecast("untracked.cmd",__LINE__).at("to")=="CRLF",__LINE__);
    write("untracked.cmd","no newline");
    require(!diff("untracked.cmd").contains("checkoutEndings"),__LINE__);
    write("untracked.cmd","a\rb\n");
    require(!diff("untracked.cmd").contains("checkoutEndings"),__LINE__);
    write("untracked.cmd",std::string("a\0b\n",4));
    require(!diff("untracked.cmd").contains("checkoutEndings"),__LINE__);
    setting("core.eol","crlf");
    require(forecast("test.plain",__LINE__).at("eol")=="crlf",__LINE__);
    setting("core.autocrlf","true");
    require(forecast("plain.txt",__LINE__).at("autocrlf")=="true",__LINE__);
    require(!diff("plain.raw").contains("checkoutEndings"),__LINE__);
    setting("core.autocrlf","input");
    write("plain.txt","new\r\n");
    require(forecast("plain.txt",__LINE__).at("to")=="LF",__LINE__);
    setting("core.safecrlf","true");
    require(forecast("plain.txt",__LINE__).at("safecrlf")=="true",__LINE__);
    // Same-size edits between diff creation and the disk read invalidate the prediction.
    git_diff_delta delta{};
    delta.status=GIT_DELTA_MODIFIED;delta.new_file.mode=GIT_FILEMODE_BLOB;
    delta.new_file.path="sample.sh";delta.new_file.id=id;delta.new_file.size=fs::file_size(dir/"sample.sh");
    write("sample.sh","abc\r\ntwo\nthree\r\nend");
    require(checkoutEndings(repo,&delta).is_null(),__LINE__);
    fs::remove(dir/"sample.sh");
    require(!diff("sample.sh").contains("checkoutEndings"),__LINE__);
    std::cout<<"Verified checkout forecasts, mixed input, strict settings, attributes and read-only previews\n";
}
