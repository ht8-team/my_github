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

std::string endpoint(const Json& q) {
    const auto op = q.at("op").get<std::string>();
    const int page = q.value("page", 1);
    if (page < 1 || page > 10000) throw std::runtime_error("页码无效");
    const auto pages = "per_page=30&page=" + std::to_string(page);
    if (op == "check") return "/user";
    if (op == "repos") return "/user/repos?sort=updated&" + pages;
    if (op == "stars") return "/user/starred?" + pages;
    if (op == "inbox") return "/notifications?" + pages;
    if (op == "search") return "/search/repositories?q=" + encode(q.at("query").get<std::string>()) + "&" + pages;
    if (op == "issues" || op == "pulls")
        return "/search/issues?q=involves%3A%40me+is%3Aopen+is%3A" +
            std::string(op == "pulls" ? "pr" : "issue") + "&sort=updated&" + pages;
    const auto repo = q.at("repo").get<std::string>();
    if (std::count(repo.begin(), repo.end(), '/') != 1 || repo.back() == '/')
        throw std::runtime_error("仓库名称无效");
    const auto base = "/repos" + path(repo);
    if (op == "files") return base + "/contents" + path(q.value("path", ""));
    if (op == "createIssue") return base + "/issues";
    if (op == "actions") return base + "/actions/runs?" + pages;
    if (op == "releases") return base + "/releases?" + pages;
    if (op == "commits") return base + "/commits?" + pages;
    throw std::runtime_error("未知操作");
}

Json render(const Json& q, const Json& response) {
    const auto op = q.at("op").get<std::string>();
    Json rows = Json::array();
    auto add = [&](std::string title, std::string detail, Json next = nullptr) {
        rows.push_back({{"title", title}, {"detail", detail}, {"next", next}});
    };
    if (op == "files" && response.is_object()) {
        if (field(response, "encoding") != "base64" || response.at("size").get<size_t>() > 512 * 1024)
            throw std::runtime_error("仅预览 512 KiB 以内的文本文件");
        const auto bytes = decode64(response.at("content").get<std::string>());
        if (blobId(bytes) != field(response, "sha")) throw std::runtime_error("Git 对象 ID 校验失败");
        if (bytes.find('\0') != std::string::npos) throw std::runtime_error("无法预览二进制文件");
        Json text = bytes;
        (void)text.dump();
        return {{"text", text}, {"rows", rows}, {"verified", true}};
    }
    if (op == "files" && q.value("path", "").empty()) {
        add("＋ 新建 Issue", q.at("repo"), {{"op", "compose"}, {"repo", q.at("repo")}});
        for (auto pair : {std::pair{"提交历史", "commits"}, {"Actions", "actions"}, {"发布版本", "releases"}})
            add(pair.first, q.at("repo"), {{"op", pair.second}, {"repo", q.at("repo")}});
    }
    const auto& list = op == "actions" ? response.at("workflow_runs") :
        (op == "issues" || op == "pulls" || op == "search") ? response.at("items") : response;
    if (!list.is_array()) throw std::runtime_error("列表格式无效");
    for (const auto& item : list) {
        if (op == "repos" || op == "stars" || op == "search") {
            auto name = field(item, "full_name");
            auto info = (item.value("private", false) ? "私有  ·  " : "公开  ·  ") + field(item, "language", "—") +
                "  ·  ★ " + std::to_string(item.value("stargazers_count", 0)) + "\n" + field(item, "description");
            add(name, info, {{"op", "files"}, {"repo", name}});
        } else if (op == "files") {
            bool dir = field(item, "type") == "dir";
            add(field(item, "name") + (dir ? "/" : ""), dir ? "目录" : std::to_string(item.value("size", 0LL)) + " B",
                {{"op", "files"}, {"repo", q.at("repo")}, {"path", item.at("path")}});
        } else if (op == "inbox") {
            add(field(item.at("subject"), "title"), field(item.at("repository"), "full_name") + "  ·  " + field(item, "reason"));
        } else if (op == "issues" || op == "pulls") {
            add("#" + std::to_string(item.at("number").get<int>()) + "  " + field(item, "title"),
                field(item, "html_url") + "\n\n" + field(item, "body"));
        } else if (op == "commits") {
            add(field(item, "sha").substr(0, 8) + "  " + field(item.at("commit"), "message"),
                field(item.at("commit").at("author"), "name") + "  ·  " + field(item.at("commit").at("author"), "date"));
        } else if (op == "actions") {
            add(field(item, "display_title"), field(item, "conclusion", field(item, "status")) + "  ·  " +
                field(item, "head_branch") + "\n" + field(item, "html_url"));
        } else add(field(item, "tag_name"), field(item, "published_at") + "\n\n" + field(item, "body"));
    }
    if (list.size() == 30 && op != "files") {
        auto next = q;
        next["page"] = q.value("page", 1) + 1;
        add("下一页 →", "", next);
    }
    return {{"rows", rows}};
}
} // namespace mygh
