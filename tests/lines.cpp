#include "local.hpp"
#include "git_handles.hpp"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>

using namespace mygh;
using namespace mygh::gitdetail;
namespace fs=std::filesystem;
int main() {
    const auto dir=fs::temp_directory_path()/("mygh-lines-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directories(dir);
    struct Cleanup {fs::path p;~Cleanup(){std::error_code ec;fs::remove_all(p,ec);}} cleanup{dir};
    auto fail=[](int step) {
        std::cerr<<"Line selection check "<<step<<" failed"<<std::endl;return step;
    };
    auto call=[&](const Json& q,bool ok=true) {
        auto result=local(dir.string(),q);
        if(result.value("ok",false)!=ok) {
            std::cerr<<q.value("op","")<<" unexpected result: "<<result.dump().substr(0,300)<<std::endl;
            throw std::runtime_error("unexpected local result");
        }
        return result;
    };
    call({{"op","init"}});
    Handle<git_repository,git_repository_free> repo;
    check(git_repository_open(repo.out(),dir.string().c_str()));
    Handle<git_config,git_config_free> config;
    check(git_repository_config(config.out(),repo));
    check(git_config_set_bool(config,"core.autocrlf",0));
    check(git_config_set_bool(config,"commit.gpgsign",0));
    const std::string file="sample [test].txt";
    auto write=[&](const std::string& contents){std::ofstream(dir/file,std::ios::binary)<<contents;};
    auto read=[&] {
        std::ifstream in(dir/file,std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(in),{});
    };
    auto status=[&]{return call({{"op","changes"}});};
    auto current=[&]{return status().at("version");};
    auto diff=[&](bool staged){return call({{"op","diff"},{"path",file},{"staged",staged}});};
    auto lines=[&](bool staged,Json keys) {
        return Json{{"op","applyLines"},{"path",file},{"version",current()},{"staged",staged},
                    {"lines",keys},{"preview",diff(staged).at("text")}};
    };
    auto commit=[&](const Json& item,bool ok=true) {
        return call({{"op","commit"},{"message","部分提交"},{"author","Lin Chen"},{"email","local@example.invalid"},
                     {"version",current()},{"files",Json::array({item})}},ok);
    };
    auto contents=[&](bool staged) {
        Handle<git_blob,git_blob_free> blob;
        if(staged) {
            Handle<git_index,git_index_free> index;
            check(git_repository_index(index.out(),repo));
            check(git_index_read(index,1));
            auto entry=git_index_get_bypath(index,file.c_str(),0);
            if(!entry)throw std::runtime_error("no staged entry");
            check(git_blob_lookup(blob.out(),repo,&entry->id));
        } else {
            Handle<git_object,git_object_free> obj;
            check(git_revparse_single(obj.out(),repo,("HEAD:"+file).c_str()));
            check(git_blob_lookup(blob.out(),repo,git_object_id(obj)));
        }
        return std::string(static_cast<const char*>(git_blob_rawcontent(blob)),git_blob_rawsize(blob));
    };
    auto whole=[&](bool staged){return Json{{"path",file},{"staged",staged}};};
    const std::string raw="开头\r\nsecond\r\nthird\r\nend";
    write(raw);
    auto initial=diff(false);
    if(initial.value("lineKeys",Json::array())!=Json::array({1,2,3,4})) {
        std::cerr<<initial.dump()<<std::endl;return fail(1);
    }
    call(lines(false,{1,3,4}));
    if(contents(true)!="开头\r\nthird\r\nend" || read()!=raw)return fail(2);
    call(lines(true,{2}));
    if(contents(true)!="开头\r\nend" || read()!=raw)return fail(3);
    call(lines(true,{1,2}));
    if(status().at("staged")!=0 || read()!=raw)return fail(4);
    commit(lines(false,{1,3,4}));
    if(contents(false)!="开头\r\nthird\r\nend" || contents(true)!=contents(false) || read()!=raw)return fail(5);
    commit(whole(false));
    std::string changed="开头\r\nSECOND\r\nTHIRD\r\nend";
    write(changed);
    auto version=current();
    for(const Json& invalid:{Json::array(),Json::array({2,2}),Json::array({-1}),Json::array({0}),
             Json::array({-5,2}),Json::array({1.5}),Json::array({"2"})})
        call(lines(false,invalid),false);
    if(version!=current() || read()!=changed)return fail(6);
    auto stale=lines(false,{-2,2});
    write("different\n");
    call(stale,false);commit(stale,false);
    if(contents(true)!=raw || contents(false)!=raw || read()!="different\n")return fail(7);
    write(changed);
    call(lines(false,{-2,2}));
    std::string one="开头\r\nSECOND\r\nthird\r\nend";
    if(contents(true)!=one || read()!=changed)return fail(8);
    call(stale,false);
    call(lines(false,{-3,3}));
    if(contents(true)!=changed)return fail(9);
    call(lines(true,{-2,2}));
    if(contents(true)!="开头\r\nsecond\r\nTHIRD\r\nend" || read()!=changed)return fail(10);
    call(lines(false,{-2,2}));
    write("independent working copy\n");
    commit(lines(true,{-2,2}));
    if(contents(false)!=one || contents(true)!=changed || read()!="independent working copy\n")return fail(11);
    write(changed);
    commit(whole(true));
    write("开头\r\nSECOND\r\nTHIRD\r\n末行");
    call(lines(false,{4}),false);
    call(lines(false,{-4,4}));
    if(contents(true)!=read())return fail(12);
    call(lines(true,{-4,4}));
    if(contents(true)!=changed)return fail(13);
    fs::remove(dir/file);
    call(lines(false,{-1,-3}));
    if(contents(true)!="SECOND\r\nend" || fs::exists(dir/file))return fail(14);
    call(lines(true,{-1,-3}));
    if(contents(true)!=changed)return fail(15);
    call(lines(false,{-1,-2,-3,-4}));
    if(status().at("staged")!=1 || fs::exists(dir/file))return fail(16);
    call(lines(true,{-1,-2,-3,-4}));
    if(contents(true)!=changed || fs::exists(dir/file))return fail(17);
    std::string middle;
    for(int i=0;i<30;++i)middle+=std::to_string(i)+"\n";
    write("start\n"+middle+"finish\n");commit(whole(false));
    write("A\nB\n"+middle+"C\nD\n");
    if(diff(false).value("hunks",0)!=2)return fail(18);
    DiffContext context;
    auto withContext=[&](const Json& request) {
        auto plain=call(request);
        auto result=local(dir.string(),request,nullptr,&context);
        if(plain!=result)throw std::runtime_error("context changed the Git response");
        return result;
    };
    auto inspect=[&](bool staged){return withContext({{"op","diff"},{"path",file},{"staged",staged}});};
    inspect(false);
    if(context.size()!=1 || context[0].beforeHunk!=1 || context[0].oldStart!=5 || context[0].newStart!=6 ||
       context[0].lines.size()!=24 || context[0].lines.front()!="3" || context[0].lines.back()!="26" || context[0].missingFinalLF)return fail(30);
    call(lines(false,{-1,2,-32,33}));
    if(contents(true)!="B\n"+middle+"C\n" || read()!="A\nB\n"+middle+"C\nD\n")return fail(19);
    call(lines(true,{-1,1,-32,32}));
    if(contents(true)!=contents(false))return fail(20);
    write(std::string("bin\0ary",7));
    if(inspect(false).contains("lineKeys") || !context.empty())return fail(21);
    call(lines(false,{1}),false);
    write(std::string(280000,'x')+"\n");
    if(inspect(false).contains("lineKeys") || !context.empty())return fail(22);
    call(lines(false,{1}),false);
    if(contents(true)!=contents(false))return fail(23);
    write("  start\n"+middle+"finish\n");
    auto filtered=[&](bool staged){
        return call({{"op","diff"},{"path",file},{"staged",staged},{"ignoreWhitespace",true}});
    };
    if(filtered(false).at("text").get<std::string>().find("@@")!=std::string::npos ||
       !diff(false).contains("lineKeys"))return fail(24);
    write("  start\n"+middle+"new ending\n");
    auto visible=filtered(false);
    auto rendered=visible.at("text").get<std::string>();
    if(visible.contains("lineKeys") || visible.contains("hunks") ||
       rendered.find("+new ending")==std::string::npos || rendered.find("+  start")!=std::string::npos)return fail(25);
    auto blocked=lines(false,{-32,32});
    blocked["ignoreWhitespace"]=true;
    call(blocked,false);commit(blocked,false);
    blocked["op"]="applyHunk";blocked["hunk"]=0;call(blocked,false);
    if(contents(true)!=contents(false))return fail(26);
    call({{"op","stage"},{"path",file},{"version",current()}});
    if(filtered(true).at("text")!=rendered || contents(true)!=read())return fail(27);
    inspect(true);
    if(context.size()!=1 || context[0].lines.front()!="3")return fail(31);
    commit(whole(true));
    withContext({{"op","diff"},{"sha",current().at("head")},{"fileIndex",0},{"ignoreWhitespace",true}});
    if(context.size()!=1 || context[0].beforeHunk!=0 || context[0].lines.front()!="  start")return fail(32);
    auto history=call({{"op","diff"},{"sha",current().at("head")},{"fileIndex",0},{"ignoreWhitespace",true}});
    if(history.at("added")!=1 || history.at("removed")!=1 || history.at("text")!=rendered)return fail(28);
    write("start\n"+middle+"new ending\n");
    auto stash=call({{"op","stash"},{"version",current()}}).at("stash");
    auto saved=call({{"op","stashPreview"},{"stash",stash},{"fileIndex",0},{"ignoreWhitespace",true}});
    if(saved.at("files").size()!=1 || saved.at("text").get<std::string>().find("@@")!=std::string::npos)return fail(29);
    withContext({{"op","stashPreview"},{"stash",stash},{"fileIndex",0}});
    if(context.size()!=1 || context[0].beforeHunk!=1 || context[0].lines.back()!="new ending" || context[0].missingFinalLF)return fail(33);
    std::string body="标题\t1\r\n\r\n";
    for(int i=0;i<48;++i)body+="entry "+std::to_string(i)+"\r\n";
    body+="last without newline";
    write(body);commit(whole(false));
    body.replace(body.find("entry 25"),8,"new here");
    write(body);inspect(false);
    if(context.size()!=2 || context[0].lines.at(0)!="标题\t1" || !context[0].lines.at(1).empty() ||
       context[1].lines.back()!="last without newline" || context[1].oldStart!=32 || context[0].missingFinalLF || !context[1].missingFinalLF)return fail(34);
    auto large=std::string(12500,'\n');
    write("start\n"+large+"last\n");commit(whole(false));
    write("first\n"+large+"last\n");
    if(inspect(false).value("hunks",0)!=1 || !context.empty())return fail(35);
    std::cout<<"Partial commits and line staging verified for added, modified, deleted, CRLF and multi-hunk files\n";
}
