#include "new_repository.hpp"
#include "local.hpp"
#include "git_handles.hpp"
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <random>
#ifdef _WIN32
#include <windows.h>
#elif defined(__linux__)
#include <fcntl.h>
#include <linux/fs.h>
#include <sys/syscall.h>
#include <unistd.h>
#endif

namespace mygh::gitdetail {
// Windows interprets reserved device names even with a file extension.
bool validWindowsName(const std::string& name,bool folder) {
    if(name.empty() || (folder && name.front()==' ') || name.back()==' ' || name.back()=='.' ||
       name.find_first_of("<>:\"/\\|?*")!=name.npos ||
       std::any_of(name.begin(),name.end(),[](unsigned char c){return c<32;}))return false;
    auto upper=name;
    for(auto& ch:upper)if(ch>='a' && ch<='z')ch-='a'-'A';
    if(upper==".GIT")return false;
    auto stem=upper.substr(0,upper.find('.'));
    while(!stem.empty() && stem.back()==' ')stem.pop_back();
    if(stem=="AUX" || stem=="CON" || stem=="PRN" || stem=="NUL" || stem=="CONIN$" || stem=="CONOUT$")return false;
    if(stem.starts_with("COM") || stem.starts_with("LPT")) {
        auto n=stem.substr(3);
        if((n.size()==1 && n[0]>='0' && n[0]<='9') || n=="¹" || n=="²" || n=="³")return false;
    }
    return true;
}
namespace {
namespace fs=std::filesystem;
std::string utf8(const fs::path& path) {
    auto s=path.u8string();return {s.begin(),s.end()};
}
std::string ignoreText(std::string_view preset) {
    if(preset=="C++")return "build/\ncmake-build-*/\nCMakeFiles/\nCMakeCache.txt\n*.o\n*.obj\n*.exe\n*.pdb\n";
    if(preset=="Visual Studio")return ".vs/\n[Bb]in/\n[Oo]bj/\n[Dd]ebug/\n[Rr]elease/\n*.user\n*.suo\n*.pdb\n";
    if(preset=="Android")return ".gradle/\nbuild/\nlocal.properties\n.cxx/\n*.apk\n*.aab\n*.jks\n*.keystore\n";
    if(preset=="Java")return "*.class\n*.log\ntarget/\nbuild/\n.gradle/\n";
    if(preset=="Node")return "node_modules/\ndist/\ncoverage/\n*.log\n.env\n.env.local\n";
    if(preset=="Python")return "__pycache__/\n*.py[cod]\n.venv/\n.pytest_cache/\n*.egg-info/\ndist/\n.env\n";
    if(preset=="Rust")return "/target/\n**/*.rs.bk\n";
    throw std::runtime_error("请选择可用的忽略规则");
}
std::string licenseText(std::string_view license,const std::string& holder) {
    using namespace std::chrono;
    auto year=int(year_month_day(floor<days>(system_clock::now())).year());
    auto owner="Copyright (c) "+std::to_string(year)+" "+holder+"\n\n";
    if(license=="ISC")return "ISC License\n\n"+owner+R"(Permission to use, copy, modify, and/or distribute this software for any
purpose with or without fee is hereby granted, provided that the above
copyright notice and this permission notice appear in all copies.

THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES
WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF
MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR
ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN
ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF
OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.
)";
    if(license!="MIT")throw std::runtime_error("请选择可用的许可证");
    return "MIT License\n\n"+owner+R"(Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
)";
}
// Build under a fresh sibling, close Git handles, then install without replacing
// even an empty directory that appeared while the dialog was open.
struct StagingFolder {
    fs::path path;
    explicit StagingFolder(const fs::path& parent) {
        std::random_device rng;
        path=parent/(".mygithub-new-"+std::to_string(rng())+"-"+std::to_string(rng()));
        if(!fs::create_directory(path))throw std::runtime_error("无法新建临时目录");
    }
    ~StagingFolder(){if(!path.empty()){std::error_code ec;fs::remove_all(path,ec);}}
    void finish(const fs::path& dest) {
        if(!moveDirectoryExclusive(path,dest))throw std::runtime_error("无法放置仓库，请检查目标是否已存在或被占用");
        path.clear();
    }
};
void populate(const fs::path& path,const Json& q,const std::string& description,
              const std::vector<std::pair<std::string,std::string>>& files,const CommitSigner* signer) {
    Handle<git_repository,git_repository_free> repo;
    git_repository_init_options options=GIT_REPOSITORY_INIT_OPTIONS_INIT;
    options.flags=GIT_REPOSITORY_INIT_NO_REINIT;
    auto branch=initialBranch(q);
    options.initial_head=branch.c_str();
    if(!description.empty())options.description=description.c_str();
    check(git_repository_init_ext(repo.out(),utf8(path).c_str(),&options),"无法初始化本地仓库");
    bool commit=q.value("commit",false);
    Handle<git_index,git_index_free> index;
    if(commit)check(git_repository_index(index.out(),repo));
    for(auto& [file,body]:files) {
        std::ofstream out(path/file,std::ios::binary);
        out<<body;out.close();
        if(!out)throw std::runtime_error("无法写入仓库模板，请检查可用空间");
        if(commit)check(git_index_add_bypath(index,file.c_str()),"无法暂存初始文件");
    }
    if(!commit)return;
    checkSigning(repo,q,signer);
    Handle<git_signature,git_signature_free> identity;
    check(git_signature_now(identity.out(),q.at("author").get_ref<const std::string&>().c_str(),
                            q.at("email").get_ref<const std::string&>().c_str()),"请核对提交身份");
    git_oid treeId{},commitId{};
    check(git_index_write_tree(&treeId,index));check(git_index_write(index));
    Tree tree;check(git_tree_lookup(tree.out(),repo,&treeId));
    if(!signer) {
        check(git_commit_create(&commitId,repo,"HEAD",identity,identity,nullptr,"Initial commit",tree,0,nullptr),
              "首次提交失败，请核对姓名和邮箱");
        return;
    }
    signedObject(commitId,repo,nullptr,tree,identity,{{"op","newRepository"},{"message","Initial commit"}},*signer);
    Handle<git_repository,git_repository_free> fresh;
    check(git_repository_open(fresh.out(),utf8(path).c_str()));
    checkSigning(fresh,q,signer);
    auto ref="refs/heads/"+branch;
    Ref head;
    check(git_reference_lookup(head.out(),fresh,"HEAD"));
    auto target=git_reference_symbolic_target(head);
    if(!target || ref!=target || git_repository_head_unborn(fresh)!=1)
        throw std::runtime_error("签名期间初始分支已改变，请重试");
    Ref created;
    check(git_reference_create(created.out(),fresh,ref.c_str(),&commitId,0,"commit (initial): Initial commit"),
          "无法保存签名提交，请重试");
}
}
std::string initialBranch(const Json& request) {
    auto name=request.value("initialBranch","main");
    // libgit2 treats a fully qualified initial_head as an arbitrary ref.
    // Always create a short branch name under refs/heads.
    if(name=="@" || name.starts_with("refs/") || !validBranchName(name))
        throw std::runtime_error("请填写有效的初始分支短名称，例如 main 或 team/develop");
    return name;
}
Json repositoryDefaults() {
    Json result=Json::object();
    Handle<git_config,git_config_free> global,config;
    if(!git_config_open_default(global.out()) && !git_config_snapshot(config.out(),global)) {
        for(auto key:{"user.name","user.email"}) {
            git_buf buf=GIT_BUF_INIT;
            if(!git_config_get_string_buf(&buf,config,key) && buf.ptr)result[key]=buf.ptr;
            git_buf_dispose(&buf);
        }
    }
    auto policy=initialSigningPolicy(config);
    result["signing"]=policy.value("required",false);
    result["signingPolicy"]=std::move(policy);
    return result;
}
bool moveDirectoryExclusive(const fs::path& path,const fs::path& dest) {
#ifdef _WIN32
    return MoveFileW(path.c_str(),dest.c_str())!=FALSE;
#elif defined(__linux__)
    return syscall(SYS_renameat2,AT_FDCWD,path.c_str(),AT_FDCWD,dest.c_str(),RENAME_NOREPLACE)==0;
#elif defined(__APPLE__)
    return renamex_np(path.c_str(),dest.c_str(),RENAME_EXCL)==0;
#else
    return false;
#endif
}
static void validateDestination(const fs::path& dest) {
    auto name=utf8(dest.filename());
    if(!validWindowsName(name,true))throw std::runtime_error("请填写有效的文件夹名称，不能包含路径、保留名称或末尾的点和空格");
    auto root=dest.parent_path();
    if(!root.is_absolute() || !fs::is_directory(root))throw std::runtime_error("请填写已存在的父目录绝对路径");
    for(auto& part:fs::canonical(root)) {
        auto component=utf8(part);
        for(char& c:component)if(c>='A' && c<='Z')c+='a'-'A';
        if(component==".git")throw std::runtime_error("请选择 Git 元数据目录之外的位置");
    }
}
// A suggestion is advisory. Never create or reserve a directory during preview.
Json previewRepositoryTarget(const fs::path& dest) {
    validateDestination(dest);
    if(fs::symlink_status(dest).type()==fs::file_type::not_found)return {{"path",utf8(dest)}};
    Json conflict={{"error","目标已存在，请更换名称或使用「打开本地仓库」"}};
    for(int i=2;i<=100;++i) {
        auto candidate=dest;
        candidate+="-"+std::to_string(i);
        std::error_code ec;
        auto status=fs::symlink_status(candidate,ec);
        if(status.type()==fs::file_type::not_found) {
            conflict["alternative"]=utf8(candidate);
            break;
        }
        if(ec)break;
    }
    return conflict;
}
void checkRepositoryTarget(const fs::path& dest) {
    validateDestination(dest);
    if(fs::symlink_status(dest).type()!=fs::file_type::not_found)
        throw std::runtime_error("目标已存在，请更换名称或使用「打开本地仓库」");
}
// The producer must release its handles before returning. Both clone and
// create publish a complete working tree or leave the destination untouched.
void installRepository(const fs::path& dest,const std::function<void(const std::string&)>& producer) {
    checkRepositoryTarget(dest);
    StagingFolder folder(dest.parent_path());
    producer(utf8(folder.path));
    folder.finish(dest);
}
Json newRepository(const std::string& parent,const Json& q,const CommitSigner* signer) try {
    auto branch=initialBranch(q);
    auto name=q.value("name",""),description=q.value("description","");
    if(parent.find('\0')!=parent.npos || parent.empty())throw std::runtime_error("请选择本地父目录");
    if(!validWindowsName(name,true))throw std::runtime_error("请填写有效的文件夹名称，不能包含路径、保留名称或末尾的点和空格");
    auto dest=fs::u8path(parent)/fs::u8path(name);
    if(!q.value("confirmed",false)) {
        auto preview=previewRepositoryTarget(dest);
        if(preview.contains("error"))return preview;
    }
    if(description.find_first_of("\r\n")!=description.npos || description.find('\0')!=description.npos)
        throw std::runtime_error("请使用单行描述");
    bool commit=q.value("commit",false);
    auto author=q.value("author",""),email=q.value("email",""),license=q.value("license","");
    if((commit || !license.empty()) && (author.find_first_not_of(" \t")==author.npos ||
       author.find_first_of("\r\n<>")!=author.npos || author.find('\0')!=author.npos))
        throw std::runtime_error("请填写提交者或版权所有者姓名");
    if(commit && (email.find('@')==email.npos || email.front()=='@' || email.back()=='@' ||
       email.find_first_of(" \t\r\n<>")!=email.npos || email.find('\0')!=email.npos))
        throw std::runtime_error("请填写有效的提交邮箱");
    std::vector<std::pair<std::string,std::string>> files{{".gitattributes","* text=auto\n"}};
    if(q.value("readme",false))files.emplace_back("README.md","# "+name+"\n"+(description.empty()?"":"\n"+description+"\n"));
    auto ignore=q.value("ignore","");
    if(!ignore.empty())files.emplace_back(".gitignore",ignoreText(ignore));
    if(!license.empty())files.emplace_back("LICENSE",licenseText(license,author));
    git_buf location=GIT_BUF_INIT;
    bool nested=git_repository_discover(&location,parent.c_str(),0,nullptr)==0;
    git_buf_dispose(&location);
    Json result={{"branch",branch},{"path",utf8(dest)},{"count",files.size()},{"nested",nested}};
    if(q.value("confirmed",false)) {
        if(!commit && (signer || q.contains("signingKey")))throw std::runtime_error("未选择首次提交，无法签名");
        installRepository(dest,[&](const std::string& temp){populate(fs::u8path(temp),q,description,files,signer);});
        result["signed"]=signer!=nullptr;
    }
    return result;
} catch(const fs::filesystem_error&) {
    throw std::runtime_error("无法访问目录，请检查路径和写入权限");
}
}
