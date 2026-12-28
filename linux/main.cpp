#include "local.hpp"
#include "backup.hpp"
#include "backup_key.hpp"
#include "webdav.hpp"
#include "route.hpp"
#include <fcntl.h>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <termios.h>
#include <unistd.h>

using mygh::Json;
namespace {
bool debug=false,color=false;
void logLine(const char* level,std::string message) {
    for(auto& c:message)if(static_cast<unsigned char>(c)<32)c=' ';
    auto now=std::time(nullptr);
    std::cerr<<std::put_time(std::localtime(&now),"%Y-%m-%d %H:%M:%S ")
             <<(color?"\033[36m":"")<<'['<<level<<"] "<<message<<(color?"\033[0m":"")<<'\n';
}

void help() {
    std::cout<<"MyGitHub " MYGH_VERSION R"(
用法  mygithub [选项] 命令 [参数]
  status [目录]       显示 Git 分支和变更，默认当前目录
  history [目录]      显示最近 100 条提交，默认当前目录
  probe               测试 GitHub API，默认直连
  accounts            列出档案 ID、账号和代理类型
  login               隐藏输入 PAT，验证后创建新档案
  forget-password     清除当前 Linux 登录会话中记住的备份密码
  --new-password      login、import、export 时为新文件设置不同的密码
  import 文件          读取加密 ZIP，保存为新的 --vault
  export 文件          导出到新 ZIP，可指定 --account 仅导出一个账号
  dav-push URL 用户    上传合并到 HTTPS .zip 文件，同 ID 以本机为准
  dav-pull URL 用户    下载并解密核对，保存为新档案，不覆盖已有文件
  check | repos | stars | issues | pulls | inbox
                      验证账号或查看仓库、收藏、议题、拉取请求、未读通知
  --proxy 地址         login 或匿名 probe 使用 http://主机:端口 或 socks5://主机:端口
  --proxy-user 用户    可选，另行隐藏输入代理密码
  --base 文件          login 时读入原档案，增加一个账号并另存为新 --vault
  --vault 文件        指定加密 ZIP，默认为 ~/.config/mygithub/profiles.zip
  --account ID        按 ID 使用档案，多账号时必须指定，probe 使用其代理
  --version, --verison, -V   输出版本
  -h, --help          显示帮助
  -d, -debug, --debug, -v    诊断日志，默认关闭
  -color              终端彩色日志，默认关闭，遵守 NO_COLOR
示例
  mygithub status
  mygithub --proxy socks5://localhost:1080 probe
  mygithub --vault ./new.zip dav-pull https://dav.example.org/team.zip alice
  mygithub -d -color --vault ./profiles.zip --account 123 repos
交互终端默认复用会话密钥环中的备份密码，失败时提示重输。管道按原顺序逐行输入，不使用密钥环。
  mygithub --new-password --vault ./old.zip export ./new.zip
  mygithub forget-password
密码从终端隐藏输入，管道按行读取。标准输出为 JSON，日志写入标准错误。
)";
}

std::string prompt(const char* label) {
    termios original{};
    bool tty=isatty(STDIN_FILENO);
    if(tty) {
        if(tcgetattr(STDIN_FILENO,&original))throw std::runtime_error("无法读取终端设置");
        auto hidden=original;
        hidden.c_lflag &= ~ECHO;
        if(tcsetattr(STDIN_FILENO,TCSAFLUSH,&hidden))throw std::runtime_error("无法隐藏密码");
        std::cerr<<label<<" ";
    }
    std::string s;
    bool success=bool(std::getline(std::cin,s));
    if(tty) {
        tcsetattr(STDIN_FILENO,TCSANOW,&original);
        std::cerr<<'\n';
    }
    if(!success || s.empty())throw std::runtime_error("缺少密码");
    return s;
}
std::string readFile(const std::string& path) {
    std::ifstream input(path,std::ios::binary|std::ios::ate);
    auto n=static_cast<std::streamoff>(input.tellg());
    if(n<=0 || n>64*1024*1024)throw std::runtime_error("无法打开档案或文件超过 64 MiB");
    std::string bytes(size_t(n),'\0');
    if(!input.seekg(0).read(bytes.data(),n))throw std::runtime_error("无法读取档案");
    return bytes;
}

void saveNew(const std::string& path,const Json& items,const std::string& password) {
    auto zip=mygh::makeBackup(items,password);
    auto parent=std::filesystem::path(path).parent_path();
    if(!parent.empty())std::filesystem::create_directories(parent);
    int fd=open(path.c_str(),O_CREAT|O_WRONLY|O_EXCL|O_CLOEXEC,0600);
    if(fd<0)throw std::runtime_error("无法创建新档案，请检查权限并使用未占用的路径");
    size_t pos=0;
    while(pos<zip.size()) {
        auto n=write(fd,zip.data()+pos,zip.size()-pos);
        if(n<=0)break;
        pos+=size_t(n);
    }
    bool ok=pos==zip.size() && fsync(fd)==0;
    if(close(fd)!=0 || !ok) {
        unlink(path.c_str());
        throw std::runtime_error("备份写入失败");
    }
}
void rememberPassword(const std::string& pw) {
    if(!backupkey::remember(pw))logLine("WARN","系统会话密钥环不可用，本次密码未保存");
}
std::string outputPassword(const std::string& existing,bool change) {
    if(isatty(STDIN_FILENO) && !change) {
        auto saved=existing.empty()?backupkey::read():existing;
        if(!saved.empty())return saved;
    }
    auto pw=prompt("新备份密码");
    if(!isatty(STDIN_FILENO) && pw!=prompt("再次输入"))throw std::runtime_error("两次密码不一致");
    return pw;
}
Json unlockArchive(const std::string& bytes,std::string& pw) {
    pw=backupkey::read();
    if(!pw.empty()) {
        try {return mygh::readBackup(bytes,pw);}
        catch(const std::exception&) {logLine("WARN","已记住的密码不匹配或档案无效，请重新输入");}
    }
    pw=prompt("备份密码");
    return mygh::readBackup(bytes,pw);
}
void selectProfile(Json& profiles,const std::string& id) {
    if(id.empty())return;
    for(auto& p:profiles)if(p.value("id","")==id) {
        auto selected=Json::array({p});
        profiles=std::move(selected);
        return;
    }
    throw std::runtime_error("档案 ID 不存在");
}
int run(int argc,char** argv) {
    std::vector<std::string> args;
    std::string path,id,proxy,proxyUser,base;
    bool change=false;
    for(int i=1;i<argc;++i) {
        std::string a=argv[i];
        if(a=="--version" || a=="--verison" || a=="-V"){std::cout<<"MyGitHub " MYGH_VERSION "\n";return 0;}
        if(a=="-h" || a=="--help"){help();return 0;}
        if(a=="-d" || a=="-debug" || a=="--debug" || a=="-v")debug=true;
        else if(a=="--new-password")change=true;
        else if(a=="-color")color=isatty(STDERR_FILENO) && !std::getenv("NO_COLOR");
        else if((a=="--vault" || a=="--account" || a=="--proxy" || a=="--proxy-user" || a=="--base") && i+1<argc) {
            auto& value=a=="--vault"?path:a=="--account"?id:a=="--proxy"?proxy:a=="--base"?base:proxyUser;
            if(!value.empty() || !*argv[i+1])throw std::runtime_error("参数为空或重复");
            value=argv[++i];
        } else if(a.starts_with("-"))throw std::runtime_error("无效选项，请查看 -h");
        else args.push_back(a);
    }
    if(args.empty()){help();return 0;}
    const auto& cmd=args.front();
    const bool local=cmd=="status" || cmd=="history";
    bool dav=cmd=="dav-push" || cmd=="dav-pull";
    bool copy=cmd=="import" || cmd=="export";
    if(local?args.size()>2:args.size()!=(dav?3u:copy?2u:1u))throw std::runtime_error("参数数量错误，请查看 -h");
    if(change && !copy && cmd!="login")throw std::runtime_error("--new-password 只用于创建新档案");
    if(cmd=="forget-password") {
        if(!id.empty() || !base.empty() || !proxy.empty() || !proxyUser.empty() || !path.empty())
            throw std::runtime_error("清除本机备份密码不使用档案参数");
        if(!backupkey::forget())throw std::runtime_error("无法清除会话密钥环的备份密码");
        std::cout<<Json{{"ok",true}}.dump()<<'\n';return 0;
    }
    if(!id.empty() && (dav || cmd=="login" || cmd=="import" || cmd=="accounts"))
        throw std::runtime_error("该命令不支持 --account");
    if(!base.empty() && cmd!="login")throw std::runtime_error("--base 只用于新增登录账号");
    if(!proxyUser.empty() && proxy.empty())throw std::runtime_error("--proxy-user 需要 --proxy");
    if(!proxy.empty() && cmd!="login" && !(cmd=="probe" && id.empty() && path.empty()))
        throw std::runtime_error("不能覆盖已有账号的代理");
    logLine("INFO","开始处理请求");
    Json result;
    if(local) {
        if(!id.empty() || !path.empty())throw std::runtime_error("本地命令不使用账号");
        if(debug)logLine("DEBUG","通过 libgit2 读取本地仓库");
        auto folder=std::filesystem::canonical(args.size()==2?args[1]:".");
        result=mygh::local(folder.string(),{{"op",cmd=="status"?"changes":"history"}});
    } else {
        if(!copy && !dav && cmd!="login" && cmd!="accounts" && cmd!="probe" && cmd!="check" && cmd!="repos" && cmd!="stars" &&
            cmd!="issues" && cmd!="pulls" && cmd!="inbox")throw std::runtime_error("未知命令，请查看 -h");
        auto profile=parseRoute(proxy);
        if(!proxyUser.empty()) {
            profile["user"]=proxyUser;
            profile["password"]=prompt("代理密码");
        }
        if(cmd!="probe" || !id.empty() || !path.empty()) {
            if(path.empty()) {
                auto home=std::getenv("HOME");
                if(!home || !*home)throw std::runtime_error("请指定 --vault");
                path=std::string(home)+"/.config/mygithub/profiles.zip";
            }
            if(cmd=="login") {
                auto existing=Json::array();
                std::string previous;
                if(!base.empty())existing=unlockArchive(readFile(base),previous);
                auto p=profile;
                p["token"]=prompt("GitHub PAT");
                auto who=mygh::execute(p,{{"op","check"}});
                if(!who.value("ok",false))throw std::runtime_error(who.value("error","验证失败"));
                p["id"]=who.at("id");p["login"]=who.at("login");
                for(const auto& old:existing)if(old.at("id")==p.at("id"))
                    throw std::runtime_error("该账号已存在，请单独创建档案");
                existing.push_back(p);
                auto password=outputPassword(previous,change);
                saveNew(path,existing,password);rememberPassword(password);
                std::cout<<who.dump()<<'\n';return 0;
            }
            Json profiles=nullptr;
            std::string password;
            if(cmd!="dav-pull") {
                if(debug)logLine("DEBUG","正在解锁加密 ZIP");
                auto bytes=readFile(cmd=="import"?args[1]:path);
                profiles=unlockArchive(bytes,password);
                if(!copy && !dav)rememberPassword(password);
                selectProfile(profiles,id);
            }
            if(dav) {
                if(debug)logLine("DEBUG","通过 HTTPS 直连 WebDAV");
                if(password.empty())password=backupkey::read();
                bool reused=cmd=="dav-pull" && !password.empty();
                if(password.empty())password=prompt("备份密码");
                Json server={{"url",args[1]},{"user",args[2]},{"password",prompt("WebDAV 应用密码")}};
                Json response;
                try {response=mygh::syncProfiles(server,password,profiles);}
                catch(const std::runtime_error& ex) {
                    if(!reused || std::string_view(ex.what()).find("备份密码")==std::string_view::npos)throw;
                    password=prompt("备份密码不匹配，请重新输入");
                    response=mygh::syncProfiles(server,password,profiles);
                }
                if(cmd=="dav-push"){rememberPassword(password);std::cout<<response.dump()<<'\n';return 0;}
                profiles=std::move(response);
                saveNew(path,profiles,password);rememberPassword(password);
            } else if(copy) {
                auto updated=outputPassword(password,change);
                saveNew(cmd=="export"?args[1]:path,profiles,updated);
                rememberPassword(updated);
            }
            if(cmd=="accounts" || copy || dav) {
                Json items=Json::array();
                for(auto& p:profiles)items.push_back({{"id",p.at("id")},{"login",p.at("login")},{"mode",p.value("mode","direct")}});
                std::cout<<items.dump(2)<<'\n';return 0;
            }
            if(profiles.size()!=1)throw std::runtime_error("请使用 --account 指定有效的档案 ID");
            profile=profiles.front();
        }
        if(debug)logLine("DEBUG","连接方式 "+profile.value("mode","direct"));
        result=mygh::execute(profile,{{"op",cmd=="probe"?"routeCheck":cmd}});
    }
    if(!result.value("ok",false))throw std::runtime_error(result.value("error","请求失败"));
    std::cout<<result.dump(2)<<'\n';
    return 0;
}
}
int main(int argc,char** argv) {
    try {return run(argc,argv);}
    catch(const Json::exception&){logLine("ERROR","无效的档案或响应");}
    catch(const std::filesystem::filesystem_error&){logLine("ERROR","无法读取目录");}
    catch(const std::runtime_error& e){logLine("ERROR",e.what());}
    catch(...){logLine("ERROR","处理失败");}
    return 1;
}
