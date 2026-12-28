#include "local.hpp"
#include "backup.hpp"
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
  check | repos | stars | issues | pulls | inbox
                      验证账号或查看仓库、收藏、议题、拉取请求、未读通知
  --vault 文件        指定加密 ZIP，默认为 ~/.config/mygithub/profiles.zip
  --account ID        按 ID 使用档案，多账号时必须指定，probe 使用其代理
  --version, --verison, -V   输出版本
  -h, --help          显示帮助
  -d, -debug, --debug, -v    诊断日志，默认关闭
  -color              终端彩色日志，默认关闭，遵守 NO_COLOR
示例
  mygithub status
  mygithub -d -color --vault ./profiles.zip --account 123 repos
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

int run(int argc,char** argv) {
    std::vector<std::string> args;
    std::string path,id;
    for(int i=1;i<argc;++i) {
        std::string a=argv[i];
        if(a=="--version" || a=="--verison" || a=="-V"){std::cout<<"MyGitHub " MYGH_VERSION "\n";return 0;}
        if(a=="-h" || a=="--help"){help();return 0;}
        if(a=="-d" || a=="-debug" || a=="--debug" || a=="-v")debug=true;
        else if(a=="-color")color=isatty(STDERR_FILENO) && !std::getenv("NO_COLOR");
        else if((a=="--vault" || a=="--account") && i+1<argc) {
            auto& value=a=="--vault"?path:id;
            if(!value.empty() || !*argv[i+1])throw std::runtime_error("参数为空或重复");
            value=argv[++i];
        } else if(a.starts_with("-"))throw std::runtime_error("无效选项，请查看 -h");
        else args.push_back(a);
    }
    if(args.empty()){help();return 0;}
    const auto& cmd=args.front();
    const bool local=cmd=="status" || cmd=="history";
    if(args.size()>(local?2u:1u))throw std::runtime_error("参数过多，请查看 -h");
    logLine("INFO","开始处理请求");
    Json result;
    if(local) {
        if(!id.empty() || !path.empty())throw std::runtime_error("本地命令不使用账号");
        if(debug)logLine("DEBUG","通过 libgit2 读取本地仓库");
        auto folder=std::filesystem::canonical(args.size()==2?args[1]:".");
        result=mygh::local(folder.string(),{{"op",cmd=="status"?"changes":"history"}});
    } else {
        if(cmd!="accounts" && cmd!="probe" && cmd!="check" && cmd!="repos" && cmd!="stars" &&
            cmd!="issues" && cmd!="pulls" && cmd!="inbox")throw std::runtime_error("未知命令，请查看 -h");
        Json profile=Json::object();
        if(cmd!="probe" || !id.empty() || !path.empty()) {
            if(path.empty()) {
                auto home=std::getenv("HOME");
                if(!home || !*home)throw std::runtime_error("请指定 --vault");
                path=std::string(home)+"/.config/mygithub/profiles.zip";
            }
            if(debug)logLine("DEBUG","正在解锁加密 ZIP");
            auto bytes=readFile(path);
            auto profiles=mygh::readBackup(bytes,prompt("备份密码"));
            if(cmd=="accounts") {
                Json items=Json::array();
                for(auto& p:profiles)items.push_back({{"id",p.at("id")},{"login",p.at("login")},{"mode",p.value("mode","direct")}});
                std::cout<<items.dump(2)<<'\n';return 0;
            }
            for(auto& p:profiles)if(id==p.at("id") || (id.empty() && profiles.size()==1))profile=p;
            if(profile.empty())throw std::runtime_error("请使用 --account 指定有效的档案 ID");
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
