#include "github.hpp"
#include <algorithm>
#include <stdexcept>

namespace mygh {
namespace {
std::string field(const Json& item, const char* key, const std::string& fallback = "") {
    auto value = item.find(key);
    return value != item.end() && value->is_string() ? value->get<std::string>() : fallback;
}
std::string segment(const std::string& s) {
    if (s.empty() || s == "." || s == "..") throw std::runtime_error("路径无效");
    return encode(s);
}
std::string path(const std::string& input) {
    std::string result;
    for (size_t i = 0; i < input.size();) {
        const auto end = input.find('/', i);
        result += "/" + segment(input.substr(i, end - i));
        if (end == std::string::npos) break;
        i = end + 1;
    }
    return result;
}
std::string decode64(const std::string& src) {
    const std::string abc = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string dst;
    unsigned bits = 0, n = 0;
    for (char c : src) {
        if (c == '=') break;
        if (c == '\r' || c == '\n') continue;
        auto index = abc.find(c);
        if (index == std::string::npos) throw std::runtime_error("文件内容编码无效");
        bits = (bits << 6) | static_cast<unsigned>(index);
        n += 6;
        if (n >= 8) { n -= 8; dst += static_cast<char>(bits >> n); }
    }
    return dst;
}
} // namespace

std::string encode(const std::string& input) {
    const char hex[] = "0123456789ABCDEF";
    std::string output;
    for (unsigned char c : input) {
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
            (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~') output += c;
        else { output += '%'; output += hex[c >> 4]; output += hex[c & 15]; }
    }
    return output;
}

namespace {
std::string number(const Json& q) {
    std::string id=field(q,"number");
    if(id.empty() || id.size()>20 || id.front()=='0' || id.find_first_not_of("0123456789")!=std::string::npos)
        throw std::runtime_error("编号无效");
    return id;
}
std::string repoPath(const std::string& repo) {
    if(std::count(repo.begin(),repo.end(),'/')!=1 || repo.back()=='/' ||
       repo.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.-/")!=std::string::npos)
        throw std::runtime_error("仓库名称无效");
    return "/repos"+path(repo);
}
std::string author(const Json& obj) {
    return "@"+field(obj.value("user",Json{}),"login","ghost");
}
std::string names(const Json& item,const char* key,const char* attr) {
    std::string out;
    if(item.contains(key)) for(const auto& obj:item.at(key)) {
        if(!out.empty())out+="、";
        out+=field(obj,attr);
    }
    return out.empty()?"无":out;
}
}
WriteRequest mutation(const Json& q) {
    auto action=field(q,"action");
    if(action=="star" || action=="unstar" || action=="watch" || action=="unwatch" || action=="fork") {
        auto repo=field(q,"repo");
        auto base=repoPath(repo);
        if(action=="star" || action=="unstar")return {action=="star"?"PUT":"DELETE","/user/starred"+path(repo),nullptr};
        if(action=="watch")return {"PUT",base+"/subscription",{{"subscribed",true},{"ignored",false}}};
        if(action=="unwatch")return {"DELETE",base+"/subscription",nullptr};
        return {"POST",base+"/forks",Json::object()};
    }
    auto id=number(q);
    if(action=="read")return {"PATCH","/notifications/threads/"+id,nullptr};
    auto base=repoPath(field(q,"repo"));
    auto issue=base+"/issues/"+id, pull=base+"/pulls/"+id, run=base+"/actions/runs/"+id;
    auto body=field(q,"body");
    if(body.size()>64000)throw std::runtime_error("内容过长");
    if(action=="close" || action=="reopen")
        return {"PATCH",issue,{{"state",action=="close"?"closed":"open"}}};
    if(action=="cancel" || action=="rerun")return {"POST",run+"/"+action,nullptr};
    if(action=="approve" || action=="changes" || action=="merge") {
        auto sha=field(q,"sha");
        if(sha.size()!=40 || sha.find_first_not_of("0123456789abcdef")!=std::string::npos)
            throw std::runtime_error("请刷新 PR 并重新核对提交");
        if(action=="merge")return {"PUT",pull+"/merge",{{"sha",sha}}};
        if(action=="changes" && body.find_first_not_of(" \n\r\t")==std::string::npos)
            throw std::runtime_error("请填写修改意见");
        return {"POST",pull+"/reviews",{{"commit_id",sha},{"event",action=="approve"?"APPROVE":"REQUEST_CHANGES"},{"body",body}}};
    }
    if(body.find_first_not_of(" \r\n\t")==std::string::npos)throw std::runtime_error("请输入内容");
    if(action=="reply")return {"POST",issue+"/comments",{{"body",body}}};
    if(action=="label" || action=="assign") {
        const std::string key=action=="assign"?"assignees":"labels";
        return {"POST",issue+"/"+key,{{key,Json::array({body})}}};
    }
    throw std::runtime_error("未知写入操作");
}

std::string endpoint(const Json& q) {
    const auto op = q.at("op").get<std::string>();
    const int page = q.value("page", 1);
    if (page < 1 || page > 10000) throw std::runtime_error("页码无效");
    const auto pages = "per_page=30&page=" + std::to_string(page);
    if (op == "check") return "/user";
    if (op == "repos") return "/user/repos?sort=updated&" + pages;
    if (op == "stars") return "/user/starred?" + pages;
    if (op == "inbox") return std::string("/notifications?")+(q.value("all",false)?"all=true&":"")+pages;
    if (op == "search") return "/search/repositories?q=" + encode(q.at("query").get<std::string>()) + "&" + pages;
    const auto repo=field(q,"repo");
    const auto base=q.contains("repo")?repoPath(repo):std::string{};
    if (op == "issues" || op == "pulls") {
        const auto filter=(repo.empty()?std::string("involves:@me"):"repo:"+repo)+
            (q.value("closed",false)?" is:closed":" is:open")+(op=="pulls"?" is:pr":" is:issue");
        return "/search/issues?q="+encode(filter)+"&sort=updated&"+pages;
    }
    if(base.empty()) throw std::runtime_error("请选择仓库");
    auto ref=encode(field(q,"ref"));
    if(op=="repo")return base;
    if(op=="starState")return "/user/starred"+path(repo);
    if(op=="watchState")return base+"/subscription";
    if(op=="release")return base+"/releases/"+number(q);
    if(op=="asset")return base+"/releases/assets/"+number(q);
    if(op=="branches")return base+"/branches?"+pages;
    if(op=="readme" || op=="files")return base+(op=="readme"?"/readme":"/contents"+path(field(q,"path")))+
        (ref.empty()?"":"?ref="+ref);
    if (op == "createIssue") return base + "/issues";
    if (op == "actions") {
        auto sha=field(q,"sha");
        return base+"/actions/runs?"+(sha.empty()?"":"head_sha="+encode(sha)+"&")+pages;
    }
    if (op=="run")return base+"/actions/runs/"+number(q);
    if (op == "releases") return base + "/releases?" + pages;
    if (op == "commits") return base + "/commits?" + (ref.empty()?"":"sha="+ref+"&") + pages;
    if(op=="issue")return base+"/issues/"+number(q);
    if(op=="pull")return base+"/pulls/"+number(q);
    if(op=="comments")return base+"/issues/"+number(q)+"/comments?"+pages;
    if(op=="diff" || op=="reviews")return base+"/pulls/"+number(q)+(op=="diff"?"/files?":"/reviews?")+pages;
    if(op=="jobs")return base+"/actions/runs/"+number(q)+"/jobs?"+pages;
    if(op=="log")return base+"/actions/jobs/"+number(q)+"/logs";
    throw std::runtime_error("未知操作");
}

Json render(const Json& q, const Json& response) {
    const auto op = q.at("op").get<std::string>();
    Json rows = Json::array();
    auto add = [&](std::string title, std::string detail, Json next = nullptr) {
        rows.push_back({{"title", title}, {"detail", detail}, {"next", next}});
    };
    if ((op == "files" || op=="readme") && response.is_object()) {
        if (field(response, "encoding") != "base64" || response.at("size").get<size_t>() > 512 * 1024)
            throw std::runtime_error("仅预览 512 KiB 以内的文本文件");
        const auto bytes = decode64(response.at("content").get<std::string>());
        if (blobId(bytes) != field(response, "sha")) throw std::runtime_error("Git 对象 ID 校验失败");
        if (bytes.find('\0') != std::string::npos) throw std::runtime_error("无法预览二进制文件");
        Json text = bytes;
        (void)text.dump();
        Json result={{"text",text},{"rows",rows},{"verified",true}};
        auto file=field(q,"path");
        if(op=="readme" || file.ends_with(".md") || file.ends_with(".MD") || file.ends_with(".markdown"))
            result["runs"]=markdown(bytes);
        return result;
    }
    auto repo=field(q,"repo"), id=field(q,"number"), ref=field(q,"ref");
    auto link=[&](std::string op)->Json {
        Json next={{"op",op},{"repo",repo}};
        if(!id.empty()) next["number"]=id;
        return next;
    };
    auto action=[&](std::string code,std::string title,std::string prompt="",std::string sha="") {
        auto next=link("mutate");
        next.update({{"action",code},{"label",title},{"input",prompt},{"sha",sha}});
        auto target=id.empty()?repo:repo+" #"+id;
        if(op=="jobs")target+=" · "+field(q,"branch")+" · "+field(q,"head").substr(0,10);
        if(code=="read") {
            next["number"]=q.at("thread");
            target=repo+" · 通知 "+field(q,"thread");
        }
        if(!sha.empty())target+=" · "+sha.substr(0,10);
        next["target"]=target;
        add(title,target,next);
    };
    if(q.contains("thread")) action("read","标为已读");
    if(op=="repoTools") {
        if(response.contains("starred")) {
            bool star=response.at("starred").get<bool>();
            action(star?"unstar":"star",star?"取消加星":"加星 · Star");
        } else add("无法查询 Star 状态","请检查令牌的 Stars 权限");
        if(response.contains("watching")) {
            bool watch=response.at("watching").get<bool>();
            action(watch?"unwatch":"watch",watch?"取消订阅":"订阅全部活动 · Watch");
        } else add("无法查询订阅状态","请检查令牌的 Watching 权限");
        action("fork","Fork 到我的个人账号");
        return {{"rows",rows}};
    }
    if(op=="release") {
        add(field(response,"tag_name"),field(response,"published_at")+"\n\n"+field(response,"body"));
        for(const auto& asset:response.at("assets")) {
            if(field(asset,"state")!="uploaded")continue;
            auto size=asset.at("size").get<uint64_t>();
            auto digest=field(asset,"digest");
            add(field(asset,"name"),std::to_string(size)+" B · "+(digest.empty()?"仅校验大小":"含文件摘要"),
                {{"op","asset"},{"repo",repo},{"number",std::to_string(asset.at("id").get<uint64_t>())},
                 {"size",size},{"name",asset.at("name")},{"digest",digest}});
        }
        if(rows.size()==1)add("此版本没有上传附件","");
        return {{"rows",rows}};
    }
    if(op=="repo") {
        if(ref.empty())ref=field(response,"default_branch");
        add(repo,field(response,"description")+"\n★ "+std::to_string(response.value("stargazers_count",0))+
            "   ·   Fork "+std::to_string(response.value("forks_count",0))+"   ·   "+field(response,"language","—"));
        add("切换分支",ref,link("branches"));
        for(auto [label,kind]:{std::pair{"README","readme"},{"浏览文件","files"},{"提交历史","commits"}}) {
            auto next=link(kind); next["ref"]=ref;
            add(label,ref,next);
        }
        for(auto [label,kind]:{std::pair{"Issues","issues"},{"Pull requests","pulls"},{"＋ 新建 Issue","compose"},
                              {"Actions","actions"},{"发布版本","releases"}})add(label,repo,link(kind));
        add("Star、Watch 和 Fork",repo,link("repoTools"));
        add(q.value("pinned",false)?"取消本机置顶":"置顶到首页",repo,link("pin"));
        return {{"rows",rows},{"ref",ref},{"preview",{{"op","readme"},{"repo",repo},{"ref",ref}}}};
    }
    if(op=="issue" || op=="pull") {
        const bool open=field(response,"state")=="open";
        const bool merged=response.value("merged",false);
        add("#"+id+"  "+field(response,"title"),(merged?"已合并":open?std::string("进行中"):"已关闭")+" · "+
            author(response)+"\n"+field(response,"body","暂无描述"));
        add("标签 · "+names(response,"labels","name"),"负责人 · "+names(response,"assignees","login"));
        add("讨论 · "+std::to_string(response.value("comments",0)),"查看回复",link("comments"));
        action("reply","发表评论","评论内容");
        if(op=="pull") {
            auto sha=field(response.at("head"),"sha");
            auto diff=link("diff");
            diff["sha"]=sha;
            auto reviewed=field(q,"viewedHead");
            bool current=!sha.empty() && reviewed==sha;
            if(open && !reviewed.empty() && !current)
                add("PR 已更新，请重新查看变更",reviewed.substr(0,10)+" → "+sha.substr(0,10),diff);
            add("变更文件 · "+std::to_string(response.value("changed_files",0)),
                field(response.at("head"),"ref")+" → "+field(response.at("base"),"ref")+" · "+sha.substr(0,10),diff);
            add("审查记录",repo,link("reviews"));
            if(!sha.empty())add("检查与工作流","当前提交 · "+sha.substr(0,10),{{"op","actions"},{"repo",repo},{"sha",sha}});
            if(open && !merged && !current && reviewed.empty())
                add("查看变更后可审查或合并","打开当前提交的文件差异，再返回此页",diff);
            if(open && !merged && current) {
                action("approve","批准 PR","审查意见（可选）",sha);
                action("changes","请求修改","修改意见",sha);
                if(!response.value("draft",false))action("merge","合并 PR","",sha);
            }
        }
        action("label","添加标签","单个标签名");
        action("assign","添加负责人","GitHub 用户名，不含 @");
        if(!merged)action(open?"close":"reopen",open?"关闭":"重新打开");
        return {{"rows",rows}};
    }
    if(op=="comments")action("reply","发表评论","评论内容");
    if(op=="issues" || op=="pulls" || op=="inbox") {
        auto key=op=="inbox"?"all":"closed";
        auto next=q; next.erase("page");
        for(auto prop:{"scroll","cursor","first"})next.erase(prop);
        next[key]=!q.value(key,false);
        add(op=="inbox"?(q.value(key,false)?"全部通知":"未读通知"):(q.value(key,false)?"已关闭":"进行中"),
            op=="inbox"?"切换未读 / 全部":"切换进行中 / 已关闭",next);
        if(op=="issues" && !repo.empty())add("＋ 新建 Issue",repo,link("compose"));
    }
    if(op=="jobs") {
        add("运行 #"+id,field(q,"branch")+" · "+field(q,"head").substr(0,10)+" · "+field(q,"status"));
        if(field(q,"status")=="completed")action("rerun","重新运行工作流");
        else action("cancel","取消运行");
    }
    const auto& list = op=="jobs"?response.at("jobs"):op == "actions" ? response.at("workflow_runs") :
        (op == "issues" || op == "pulls" || op == "search") ? response.at("items") : response;
    if (!list.is_array()) throw std::runtime_error("列表格式无效");
    for (const auto& item : list) {
        if (op == "repos" || op == "stars" || op == "search") {
            auto name = field(item, "full_name");
            auto info = (item.value("private", false) ? "私有  ·  " : "公开  ·  ") + field(item, "language", "—") +
                "  ·  ★ " + std::to_string(item.value("stargazers_count", 0)) + "\n" + field(item, "description");
            add(name, info, {{"op", "repo"}, {"repo", name}});
        } else if (op == "files") {
            bool dir = field(item, "type") == "dir";
            add(field(item, "name") + (dir ? "/" : ""), dir ? "目录" : std::to_string(item.value("size", 0LL)) + " B",
                {{"op", "files"}, {"repo", repo}, {"ref",ref},{"path", item.at("path")}});
        } else if(op=="branches") {
            add(field(item,"name"),field(item.at("commit"),"sha").substr(0,10),{{"op","repo"},{"repo",repo},{"ref",item.at("name")}});
        } else if (op == "inbox") {
            const auto& subject=item.at("subject");
            auto name=field(item.at("repository"),"full_name");
            auto url=field(subject,"url"), prefix="https://api.github.com/repos/"+name+"/";
            Json next={{"op","repo"},{"repo",name}};
            for(auto kind:{"issues","pulls"}) {
                auto start=prefix+kind+"/";
                if(!url.starts_with(start)) continue;
                auto num=url.substr(start.size());
                if(!num.empty() && num.find_first_not_of("0123456789")==std::string::npos) {
                    next["op"]=std::string(kind)=="issues"?"issue":"pull";
                    next["number"]=num;
                }
            }
            if(item.value("unread",true))next["thread"]=item.at("id");
            add(field(subject,"title"),name+"  ·  "+field(item,"reason"),next);
        } else if (op == "issues" || op == "pulls") {
            auto url=field(item,"repository_url");
            const std::string prefix="https://api.github.com/repos/";
            auto name=repo.empty() && url.starts_with(prefix)?url.substr(prefix.size()):repo;
            auto num=std::to_string(item.at("number").get<uint64_t>());
            add("#"+num+"  "+field(item,"title"),name+" · "+author(item),
                {{"op",op=="issues"?"issue":"pull"},{"repo",name},{"number",num}});
        } else if(op=="comments" || op=="reviews") {
            add(author(item)+"  "+field(item,"state")+"  "+field(item,"created_at",field(item,"submitted_at")),field(item,"body"));
        } else if(op=="diff") {
            add(field(item,"filename")+"  +"+std::to_string(item.value("additions",0))+"  −"+std::to_string(item.value("deletions",0)),
                field(item,"patch","GitHub 未提供此文件的文本差异"));
        } else if (op == "commits") {
            add(field(item, "sha").substr(0, 8) + "  " + field(item.at("commit"), "message"),
                field(item.at("commit").at("author"), "name") + "  ·  " + field(item.at("commit").at("author"), "date"));
        } else if (op == "actions") {
            add(field(item,"display_title"),field(item,"conclusion",field(item,"status"))+" · "+field(item,"head_branch")+" · "+field(item,"head_sha").substr(0,10),
                {{"op","jobs"},{"repo",repo},{"number",std::to_string(item.at("id").get<uint64_t>())},{"status",field(item,"status")}});
        } else if(op=="jobs") {
            auto name=field(item,"name"), status=field(item,"conclusion",field(item,"status"));
            std::string steps;
            if(item.contains("steps")) for(const auto& step:item.at("steps"))
                steps+="\n"+field(step,"conclusion",field(step,"status"))+" · "+field(step,"name");
            add(name+" · "+status,steps.empty()?"等待步骤":steps.substr(1));
            if(field(item,"status")=="completed")add("查看日志",name,{{"op","log"},{"repo",repo},{"number",std::to_string(item.at("id").get<uint64_t>())}});
        } else if(op=="releases") {
            add(field(item,"tag_name"),field(item,"published_at")+" · "+std::to_string(item.at("assets").size())+" 个附件",
                {{"op","release"},{"repo",repo},{"number",std::to_string(item.at("id").get<uint64_t>())}});
        }
    }
    if(list.empty() && !rows.empty())add("暂无内容","可以稍后刷新");
    if (list.size() == 30 && op != "files") {
        auto next = q;
        for(auto prop:{"scroll","cursor","first"})next.erase(prop);
        next["page"] = q.value("page", 1) + 1;
        add("下一页 →", "", next);
    }
    return {{"rows", rows}};
}
} // namespace mygh
