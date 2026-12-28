#include "ignore.hpp"
#include "git_handles.hpp"
#include "worktree_win.hpp"
#include <windows.h>
#include <algorithm>
#include <filesystem>
#include <set>
#include <string_view>

namespace mygh::gitdetail {
namespace {
std::string literal(std::string_view name) {
    std::string rule;
    for(char c:name) {
        if(c=='[' || c==']' || c=='*' || c=='?' || c=='\\')rule+='\\';
        rule+=c;
    }
    return rule;
}
bool isIgnore(std::string_view name) {
    return name.size()==10 && _strnicmp(name.data(),".gitignore",10)==0;
}
struct IgnoreFile {
    HANDLE file=INVALID_HANDLE_VALUE;
    bool removeOnFailure=false;
    ~IgnoreFile() {
        if(file==INVALID_HANDLE_VALUE)return;
        if(removeOnFailure) {
            FILE_DISPOSITION_INFO remove{TRUE};
            SetFileInformationByHandle(file,FileDispositionInfo,&remove,sizeof remove);
        }
        CloseHandle(file);
    }
    size_t append(const std::filesystem::path& path,bool tracked,const std::vector<std::string>& rules) {
        // Never follow a link, truncate existing bytes or share the file with a writer.
        file=CreateFileW(path.c_str(),GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ,nullptr,
            OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
        if(file==INVALID_HANDLE_VALUE && GetLastError()==ERROR_FILE_NOT_FOUND) {
            if(tracked)throw std::runtime_error(".gitignore 已删除，请先核对工作区中的删除操作");
            file=CreateFileW(path.c_str(),GENERIC_READ|GENERIC_WRITE|DELETE,FILE_SHARE_READ,nullptr,
                CREATE_NEW,FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
            removeOnFailure=file!=INVALID_HANDLE_VALUE;
        }
        if(file==INVALID_HANDLE_VALUE)throw std::runtime_error("无法写入 .gitignore，请检查权限或文件占用");
        BY_HANDLE_FILE_INFORMATION info{};
        if(!GetFileInformationByHandle(file,&info) || info.nNumberOfLinks!=1 ||
           (info.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)) ||
           GetFileType(file)!=FILE_TYPE_DISK)
            throw std::runtime_error("仅支持直接写入普通的 .gitignore 文件");
        if(info.nFileSizeHigh || info.nFileSizeLow>8*1024*1024)
            throw std::runtime_error(".gitignore 超过 8 MiB，请在编辑器中手动添加规则");
        std::string contents(info.nFileSizeLow,'\0');
        DWORD read=0;
        if(!contents.empty() && (!ReadFile(file,contents.data(),info.nFileSizeLow,&read,nullptr) ||
           read!=info.nFileSizeLow || contents.find('\0')!=contents.npos ||
           !MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,contents.data(),int(read),nullptr,0)))
            throw std::runtime_error("无法按 UTF-8 读取 .gitignore，原文件已保留");
        std::string_view body=contents;
        if(body.starts_with("\xEF\xBB\xBF"))body.remove_prefix(3);
        auto first=body.find('\n');
        std::string_view eol=first!=body.npos && first && body[first-1]=='\r'?"\r\n":"\n";
        // Only deduplicate after the last negation. An earlier rule may have
        // been overridden by a later '!pattern' and must be appended again.
        // Bound memory by the selection, even for a long generated ignore file.
        std::set<std::string_view> wanted(rules.begin(),rules.end()),active;
        for(auto left=body;!left.empty();) {
            auto pos=left.find('\n');
            auto line=left.substr(0,pos);
            if(line.ends_with('\r'))line.remove_suffix(1);
            if(line.starts_with('!'))active.clear();
            else if(wanted.contains(line))active.insert(line);
            if(pos==left.npos)break;
            left.remove_prefix(pos+1);
        }
        std::string addition;
        size_t added=0;
        for(const auto& rule:rules)if(active.insert(rule).second) {
            if(!added && !body.empty() && !body.ends_with('\n'))addition+=eol;
            addition+=rule;addition+=eol;++added;
        }
        if(!added)return 0;
        DWORD written=0;
        if(!WriteFile(file,addition.data(),DWORD(addition.size()),&written,nullptr) ||
           written!=addition.size() || !FlushFileBuffers(file)) {
            LARGE_INTEGER original{};original.QuadPart=info.nFileSizeLow;
            if(!SetFilePointerEx(file,original,nullptr,FILE_BEGIN) || !SetEndOfFile(file))
                throw std::runtime_error("追加中断，请检查 .gitignore 末尾的规则");
            throw std::runtime_error("无法保存规则，已撤回本次追加");
        }
        removeOnFailure=false;
        return added;
    }
};
}

std::vector<IgnoreOption> ignoreOptions(const std::vector<std::string>& paths) {
    std::vector<IgnoreOption> options{{IgnoreOption::files,"",{}}};
    std::set<std::string> seen;
    std::vector<std::string> extensions;
    for(const auto& path:paths) {
        if(path.empty() || path.starts_with('/') || path.ends_with('/') || path.find_first_of("\r\n\\")!=path.npos ||
           path.find('\0')!=path.npos)return {};
        auto slash=path.rfind('/');
        auto name=path.substr(slash==path.npos?0:slash+1);
        if(isIgnore(name) || !seen.insert(path).second)continue;
        options.front().rules.push_back("/"+literal(path));
        if(paths.size()==1)while(slash!=path.npos) {
            auto parent=path.substr(0,slash);
            options.push_back({IgnoreOption::folder,"/"+parent,{"/"+literal(parent)+"/"}});
            slash=parent.rfind('/');
        }
        auto dot=name.rfind('.');
        if(dot!=name.npos && dot && dot+1<name.size() && extensions.size()<5) {
            auto ext=name.substr(dot);
            if(!isIgnore(ext) && std::find(extensions.begin(),extensions.end(),ext)==extensions.end())extensions.push_back(ext);
        }
    }
    for(const auto& ext:extensions)options.push_back({IgnoreOption::extension,ext,{"*"+literal(ext)}});
    return options;
}

namespace {
constexpr size_t editLimit=256*1024;
constexpr std::string_view bom="\xef\xbb\xbf";
void validateRules(std::string_view text) {
    worktree::require(text.size()<=editLimit,"编辑内容超过 256 KiB，请使用外部编辑器");
    worktree::require(text.empty() || (text.find('\0')==text.npos &&
        MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text.data(),int(text.size()),nullptr,0)),
        "仅支持 UTF-8 文本，原文件已保留");
}
std::string ruleLines(std::string_view input,bool crlf) {
    std::string out;
    for(size_t i=0;i<input.size();++i) {
        if(input[i]=='\r') {
            if(++i==input.size() || input[i]!='\n')throw std::runtime_error("请使用 LF 或 CRLF 换行");
        }
        if(input[i]=='\n' && crlf)out+='\r';
        out+=input[i];
    }
    return out;
}
}

// The edit control uses CRLF, while the worktree keeps its own byte format.
// An absent file and a zero-byte file have distinct review fingerprints.
Json ignoreDocument(git_repository* repo,git_index* index,git_tree* base,const std::string& folder,
                    const Json& version,const Json& q) {
    using namespace worktree;
    auto rootPath=git_repository_workdir(repo);
    require(rootPath && fs::equivalent(fs::u8path(rootPath),fs::u8path(folder)),"仓库工作目录已变化，请重新打开仓库");
    auto root=fs::u8path(rootPath);
    bool save=q.at("op")=="saveIgnore";
    IndexLock lock;
    if(save) {
        require(q.value("confirmed",false),"请先确认忽略规则");
        lock.acquire(index,version);
        verifyHead(repo,version);
    }
    auto tracked=indexed(index,".gitignore"),head=committed(base,".gitignore");
    auto path=checkedPath(root,".gitignore");
    size_t remaining=editLimit;
    auto original=disk(path,remaining);
    require(!original.is_null() || (tracked.is_null() && head.is_null()),
            ".gitignore 已删除，请先核对工作区或暂存区的删除操作");
    Json review={{"digest",digest(original)},{"root",rootPath}};
    if(save)require(review==q.at("review"),".gitignore 已被其他程序修改，请复制草稿并重新打开设置");
    std::string bytes;
    if(original.is_binary())bytes.assign(original.get_binary().begin(),original.get_binary().end());
    validateRules(bytes);
    std::string_view body=bytes;
    bool marked=body.starts_with(bom);
    if(marked)body.remove_prefix(bom.size());
    bool crlf=body.find('\r')!=body.npos;
    require(!crlf || ruleLines(body,true)==body,".gitignore 含混合换行，请使用外部编辑器");
    if(save) {
        auto& edited=q.at("text").get_ref<const std::string&>();
        require(edited.size()<=2*editLimit,"编辑内容超过 256 KiB，请使用外部编辑器");
        bytes=marked?std::string(bom):std::string{};
        bytes+=ruleLines(edited,crlf);
        validateRules(bytes);
        auto updated=Json::binary(Bytes(bytes.begin(),bytes.end()));
        require(original!=updated && (!original.is_null() || !bytes.empty()),"忽略规则没有变化");
        verifyHead(repo,version);
        replace(root,".gitignore",original,updated);
        review["digest"]=digest(updated);
        return {{"review",review},{"staged",tracked!=head}};
    }
    return {{"review",review},{"text",ruleLines(body,true)},{"version",version},
            {"exists",!original.is_null()},{"bom",marked},{"crlf",crlf},{"staged",tracked!=head},
            {"editable",!version.value("detached",false) && !git_index_has_conflicts(index) &&
                git_repository_state(repo)==GIT_REPOSITORY_STATE_NONE}};
}

Json appendIgnore(git_repository* repo,git_index* index,git_tree* base,git_status_list* list,const std::string& folder,const Json& q) {
    auto paths=q.at("paths").get<std::vector<std::string>>();
    if(paths.empty() || !q.value("confirmed",false))throw std::runtime_error("请先核对忽略规则");
    std::set<std::string> changed;
    for(size_t i=0;i<git_status_list_entrycount(list);++i) {
        auto entry=git_status_byindex(list,i);
        for(auto delta:{entry->head_to_index,entry->index_to_workdir})
            if(delta)changed.insert(delta->new_file.path);
    }
    for(const auto& path:paths)if(!changed.contains(path))
        throw std::runtime_error("选中的文件已变化，请刷新后重新选择");
    auto options=ignoreOptions(paths);
    auto choice=q.at("choice").get<size_t>();
    if(choice>=options.size() || options[choice].rules.empty() || q.at("rules")!=options[choice].rules)
        throw std::runtime_error("忽略规则已变化，请重新核对");
    auto root=git_repository_workdir(repo);
    if(!root || !std::filesystem::equivalent(std::filesystem::u8path(root),std::filesystem::u8path(folder)))
        throw std::runtime_error("仓库工作目录已变化，请重新打开仓库");
    bool tracked=git_index_get_bypath(index,".gitignore",0) || (base && git_tree_entry_byname(base,".gitignore"));
    IgnoreFile file;
    auto added=file.append(std::filesystem::u8path(root)/L".gitignore",tracked,options[choice].rules);
    return {{"added",added}};
}
}
