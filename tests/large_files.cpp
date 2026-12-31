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
    auto call=[&](Json request,bool ok=true,ImageDiff* images=nullptr,const CheckoutProgress* progress=nullptr) {
        auto r=local(folder.string(),request,images,nullptr,nullptr,progress);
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
    write(a);
    if(!state().at("rows").empty())throw std::runtime_error("hydrated file was reported as changed: "+state().dump());
    if(call({{"op","repositorySummary"}}).at("changed")!=0)return 61;
    auto edited=a;edited.back()='!';
    write(edited);
    if(call({{"op","repositorySummary"}}).at("changed")!=1)return 62;
    if(!state().at("rows").at(0).value("lfsRaw",false))return 13;
    action("stash","",false);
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
#ifdef _WIN32
    // Exercise explicit clean without a preexisting LFS object. Force
    // several read chunks and compare the full cache against disk bytes.
    auto content=std::string(835613,'Q');
    content[123]='\0';
    write(content);
    auto preview=[&]{return action("lfsPreview","sample.png");};
    auto start=preview();
    if(start.value("cached",true))return 14;
    auto hash=start.at("plan").value("sha256","");
    auto cache=folder/".git"/"lfs"/"objects"/hash.substr(0,2)/hash.substr(2,2)/hash;
    auto request=Json{{"op","stageLfs"},{"path","sample.png"},{"plan",start.at("plan")},
                      {"version",state().at("version")}};
    call(request,false);
    request["confirmed"]=true;
    auto changed=content;changed.back()='Z';write(changed);
    call(request,false);
    if(fs::exists(cache) || state().at("version")!=request.at("version"))return 15;
    write(content);
    fs::create_directories(cache.parent_path());
    std::ofstream(cache,std::ios::binary)<<changed;
    call(request,false);
    auto contents=[](const fs::path& path) {
        std::ifstream input(path,std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(input),std::istreambuf_iterator<char>());
    };
    if(contents(cache)!=changed || state().at("version")!=request.at("version"))return 16;
    fs::remove(cache);
    std::ofstream(folder/"other.txt")<<"keep";
    action("stage","other.txt");
    call(request,false);
    if(fs::exists(cache))return 17;
    request["version"]=state().at("version");
    auto result=call(request);
    if(result.at("reused") || contents(cache)!=content || contents(folder/"sample.png")!=content)return 18;
    auto staged=state();
    if(staged.at("staged")!=2 || staged.at("rows").size()!=2 || staged.at("rows").at(1).value("partial",true))
        throw std::runtime_error("unexpected stage state: "+staged.dump());
    action("unstage","sample.png");
    auto again=preview();
    if(!again.value("cached",false))return 19;
    request["version"]=state().at("version");
    if(!call(request).at("reused"))return 20;
    selected("sample.png",true,0,true);
    auto remaining=state().at("rows");
    if(remaining.size()!=1 || remaining.at(0).at("path")!="other.txt" || !remaining.at(0).at("staged"))return 21;
    auto scan=[&]{return action("checkoutLfsPreview","");};
    if(!scan().at("files").empty() || scan().at("skipped")!=1)return 22;
    CacheSample saved(folder,content);
    write(saved.pointer);
    auto plan=scan();
    if(plan.at("files").size()!=1 || plan.at("files").at(0).at("absent") || plan.at("unavailable")!=0)return 23;
    auto restore=Json{{"op","checkoutLfs"},{"files",plan.at("files")},{"version",state().at("version")}};
    call(restore,false);
    restore["confirmed"]=true;
    auto duplicate=restore;
    duplicate["files"].push_back(restore.at("files").at(0));
    call(duplicate,false);
    auto stale=restore;stale["version"]["index"]="stale";
    call(stale,false);
    if(contents(folder/"sample.png")!=saved.pointer)return 24;
    auto rejected=[&]{
        auto r=call(restore);
        if(r.at("restored")!=0 || r.at("failures").size()!=1)throw std::runtime_error("unsafe checkout: "+r.dump());
    };
    write(changed);rejected();
    if(contents(folder/"sample.png")!=changed || !scan().at("files").empty())return 25;
    write(saved.pointer);
    fs::create_hard_link(folder/"sample.png",folder/"alias");
    rejected();
    if(scan().at("unavailable")!=1 || contents(folder/"alias")!=saved.pointer)return 26;
    fs::remove(folder/"alias");
    std::ofstream(cache,std::ios::binary)<<changed;
    rejected();
    if(contents(folder/"sample.png")!=saved.pointer || contents(cache)!=changed)return 27;
    fs::remove(cache);
    if(scan().at("unavailable")!=1)return 28;
    rejected();
    std::ofstream(cache,std::ios::binary)<<content;
    auto checked=call(restore);
    if(checked.at("restored")!=1 || contents(folder/"sample.png")!=content ||
       state().at("version")!=restore.at("version") || state().at("rows")!=remaining)
        throw std::runtime_error("LFS checkout: "+checked.dump()+" "+state().dump());
    fs::remove(folder/"sample.png");
    rejected();
    restore["files"]=scan().at("files");
    if(!restore.at("files").at(0).at("absent"))return 29;
    write("edited after preview");rejected();
    if(contents(folder/"sample.png")!="edited after preview")return 30;
    fs::remove(folder/"sample.png");
    if(call(restore).at("restored")!=1 || contents(folder/"sample.png")!=content || contents(cache)!=content)return 31;
    for(const auto& f:fs::directory_iterator(folder))if(f.path().filename().string().starts_with(".mygh-lfs-"))return 32;
    action("commit","");
    auto original=state().at("version");
    auto baseBranch=original.value("branch","");
    call({{"op","createBranch"},{"target","design"},{"version",original}});
    CacheSample design(folder,changed);
    write(design.pointer);
    action("stage","sample.png");action("commit","");
    auto designTip=state().at("version").at("head");
    auto move=[&](const std::string& name,bool automatic=true,bool ok=true){
        bool head=false,lfs=false,invalid=false;
        CheckoutProgress report=[&](CheckoutPhase phase,size_t done,size_t total) {
            if(phase==CheckoutPhase::UpdatingHead)head=true;
            if(phase==CheckoutPhase::Lfs) {
                if(lfs || !head || done || total)invalid=true;
                lfs=true;
            }
        };
        auto result=call({{"op","checkout"},{"target",name},{"strategy","bring"},{"autoLfs",automatic},
                          {"version",state().at("version")}},ok,nullptr,&report);
        if(invalid || (lfs && (!ok || !automatic || result.contains("lfsSkipped"))) || (!lfs && result.contains("lfsRestored")))
            throw std::runtime_error("unexpected LFS progress: "+result.dump());
        return result;
    };
    auto expectOriginal=[&](const Json& r,const std::string& originalBytes,int line) {
        if(r.value("lfsIncomplete",false) || r.value("lfsRestored",0)!=1 || contents(folder/"sample.png")!=originalBytes ||
           !state().at("rows").empty())
            throw std::runtime_error("LFS switch failed at "+std::to_string(line)+" "+r.dump()+" "+state().dump());
    };
    expectOriginal(move(baseBranch),content,__LINE__);
    // A blocked transition leaves the actual original on disk and the index
    // pointing at its committed pointer. Never fall back to force checkout.
    auto keep=state().at("version");
    auto editedAgain=content;editedAgain.front()='X';
    write(editedAgain);
    move("design",true,false);
    if(contents(folder/"sample.png")!=editedAgain || state().at("version")!=keep)return 33;
    fs::remove(folder/"sample.png");move("design",true,false);
    if(fs::exists(folder/"sample.png") || state().at("version")!=keep)return 34;
    write(content);
    std::ofstream(cache,std::ios::binary)<<editedAgain;
    move("design",true,false);
    if(contents(folder/"sample.png")!=content || contents(cache)!=editedAgain)return 35;
    fs::remove(cache);
    expectOriginal(move("design"),changed,__LINE__);
    if(contents(cache)!=content)return 36;
    auto disabled=move(baseBranch,false);
    if(disabled.value("lfsSkipped",0)!=1 || contents(folder/"sample.png")!=saved.pointer)return 37;
    std::ofstream(design.object,std::ios::binary)<<editedAgain;
    auto damaged=move("design");
    if(damaged.value("lfsPending",0)!=1 || contents(folder/"sample.png")!=design.pointer ||
       contents(design.object)!=editedAgain || !state().at("rows").empty())return 38;
    std::ofstream(design.object,std::ios::binary)<<changed;
    std::ofstream(folder/".lfsconfig")<<"[lfs]\n    fetchexclude = *.png\n";
    if(move(baseBranch).value("lfsSkipped",0)!=1 || contents(folder/"sample.png")!=saved.pointer)return 39;
    fs::remove(folder/".lfsconfig");
    expectOriginal(move("design"),changed,__LINE__);
    auto detached=call({{"op","checkoutCommit"},{"version",state().at("version")},{"confirmed",true},
                        {"target",original.at("head")}});
    expectOriginal(detached,content,__LINE__);
    expectOriginal(move("design"),changed,__LINE__);
    expectOriginal(move(baseBranch),content,__LINE__);
    auto merged=call({{"op","merge"},{"version",state().at("version")},{"target","design"},
                      {"targetHead",designTip},{"confirmed",true}});
    expectOriginal(merged,changed,__LINE__);
    if(merged.at("mode")!="fastForward" || state().at("version").at("head")!=designTip)return 40;
    auto linked=folder;linked+="-linked";
    Cleanup linkedCleanup{linked};
    Json tree={{"op","addWorktree"},{"version",state().at("version")},{"parent",linked.parent_path().string()},
               {"name",linked.filename().string()},{"mode","new"},{"target","linked"},{"expectedTip",designTip}};
    tree["plan"]=call(tree).at("plan");tree["confirmed"]=true;
    auto created=call(tree);
    if(created.value("lfsIncomplete",false) || created.value("lfsRestored",0)!=1 || contents(linked/"sample.png")!=changed ||
       contents(folder/"sample.png")!=changed)throw std::runtime_error("LFS worktree: "+created.dump());
    std::cout<<"PASS LFS round trip, edit and deletion protection, cache repair, skip settings, detached HEAD, fast-forward and worktree"<<std::endl;
    std::cout<<"PASS Git LFS checkout, changed files, hard links, damaged caches, deleted files and index isolation"<<std::endl;
    std::cout<<"PASS explicit LFS stage, stale preview, cache integrity, reuse and index isolation"<<std::endl;
#endif
    std::cout<<"PASS size boundaries, staged blob, selection, LFS pointers and verified cache"<<std::endl;
}
