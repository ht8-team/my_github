#include "tags.hpp"
#include "local.hpp"
#include "git_handles.hpp"
#include <algorithm>
#include <string_view>

namespace mygh {
// Search the cached local names only. Prefix matches come first and keep
// their Git spelling. Infix matches let a version find e.g. release/v2.1.
std::vector<std::string> tagSuggestions(const std::set<std::string>& names,const std::string& query) {
    std::vector<std::string> matches;
    constexpr size_t limit=3;
    for(auto it=names.lower_bound(query);it!=names.end() && it->starts_with(query) && matches.size()<limit;++it)
        matches.push_back(*it);
    if(matches.size()<limit && !query.empty()) {
        for(const auto& name:names) {
            if(!name.starts_with(query) && name.find(query)!=name.npos)matches.push_back(name);
            if(matches.size()==limit)break;
        }
    }
    return matches;
}
}

namespace mygh::gitdetail {
namespace {
std::string tagRef(const Json& q) {
    const auto& name=q.at("name").get_ref<const std::string&>();
    if(!validTagName(name))throw std::runtime_error("标签名称无效，请核对名称后重试");
    return "refs/tags/"+name;
}
// Keep the direct tag object and the final commit distinct. Replacing an
// annotation with another one on the same commit must invalidate a dialog.
Json describe(git_reference* ref) {
    const auto* id=git_reference_target(ref);
    if(!id)return nullptr;
    Handle<git_object,git_object_free> commit;
    if(git_reference_peel(commit.out(),ref,GIT_OBJECT_COMMIT)<0)return nullptr;
    const auto* sha=git_object_id(commit);
    constexpr std::string_view prefix="refs/tags/";
    return {{"name",git_reference_name(ref)+prefix.size()},{"target",oid(id)},{"sha",oid(sha)},
            {"annotated",!git_oid_equal(id,sha)}};
}
}
Json localTags(git_repository* repo) {
    Json tags=Json::array();
    Handle<git_reference_iterator,git_reference_iterator_free> iter;
    check(git_reference_iterator_new(iter.out(),repo));
    while(true) {
        Ref ref;
        int rc=git_reference_next(ref.out(),iter);
        if(rc==GIT_ITEROVER)break;
        check(rc);
        if(!git_reference_is_tag(ref))continue;
        auto tag=describe(ref);
        if(tag.is_object())tags.push_back(std::move(tag));
    }
    std::sort(tags.begin(),tags.end(),[](const Json& a,const Json& b){return a.at("name")<b.at("name");});
    return tags;
}
void verifyTag(git_repository* repo,const Json& q) {
    Ref ref;
    check(git_reference_lookup(ref.out(),repo,tagRef(q).c_str()),"本地标签不存在，请刷新");
    auto actual=describe(ref);
    if(!actual.is_object() || actual.at("target")!=q.at("target") || actual.at("sha")!=q.at("sha"))
        throw std::runtime_error("标签对象或指向的提交已变化，请刷新并重新确认");
}
Json tagDetails(git_repository* repo,const Json& q) {
    verifyTag(repo,q);
    // Resolve the verified immutable object, not a potentially replaced ref.
    if(q.at("target")==q.at("sha"))return Json::object();
    git_oid id{};
    check(git_oid_fromstr(&id,q.at("target").get_ref<const std::string&>().c_str()));
    Handle<git_tag,git_tag_free> tag;
    check(git_tag_lookup(tag.out(),repo,&id),"无法读取标签对象，请刷新");
    auto raw=git_tag_message(tag);
    std::string_view body=raw?raw:"";
    auto end=std::min<size_t>(16*1024,body.size());
    while(end && end<body.size() && (static_cast<unsigned char>(body[end])&0xc0)==0x80)--end;
    Json detail={{"message",std::string(body.substr(0,end))},{"truncated",end<body.size()}};
    if(auto author=git_tag_tagger(tag)) {
        detail["author"]=author->name;
        detail["email"]=author->email;
    }
    return detail;
}
Json changeTag(git_repository* repo,git_commit* tip,const Json& version,const Json& q) {
    if(!tip || !q.value("confirmed",false))throw std::runtime_error("请确认所选提交和标签名称");
    auto name=q.at("name").get<std::string>();
    auto ref=tagRef(q);
    auto sha=q.at("sha").get<std::string>();
    git_oid id{};
    if(sha.size()!=GIT_OID_HEXSZ || git_oid_fromstr(&id,sha.c_str()) || oid(&id)!=sha)
        throw std::runtime_error("提交 ID 无效");
    auto branch="refs/heads/"+version.value("branch","");
    Handle<git_transaction,git_transaction_free> tx;
    check(git_transaction_new(tx.out(),repo));
    check(git_transaction_lock_ref(tx,"HEAD"),"其他程序正在切换分支");
    check(git_transaction_lock_ref(tx,branch.c_str()),"当前分支正被使用");
    Ref head;
    check(git_repository_head(head.out(),repo));
    auto current=git_reference_target(head);
    if(!current || branch!=git_reference_name(head) || !git_oid_equal(current,git_commit_id(tip)) ||
       (!git_oid_equal(&id,current) && git_graph_descendant_of(repo,current,&id)!=1))
        throw std::runtime_error("提交已不在当前分支历史中，请刷新");
    if(q.at("op")=="deleteTag") {
        check(git_transaction_lock_ref(tx,ref.c_str()),"无法锁定标签，请刷新后重试");
        verifyTag(repo,q);
        check(git_transaction_remove(tx,ref.c_str()),"无法删除本地标签");
        check(git_transaction_commit(tx),"删除失败，请刷新检查标签");
        return {{"deleted",name},{"sha",sha},{"target",q.at("target")}};
    }
    Commit target;
    check(git_commit_lookup(target.out(),repo,&id));
    Handle<git_config,git_config_free> config;
    check(git_repository_config_snapshot(config.out(),repo));
    int sign=0;
    auto rc=git_config_get_bool(&sign,config,"tag.gpgsign");
    if(rc!=GIT_ENOTFOUND && (rc!=0 || sign))
        throw std::runtime_error("请检查标签签名配置，要求签名时请使用支持签名的 Git 工具");
    auto message=q.value("message","");
    if(message.find('\0')!=std::string::npos ||
       (!message.empty() && message.find_first_not_of(" \r\n\t")==std::string::npos))
        throw std::runtime_error("请填写标签说明或清空以创建轻量标签");
    // Both libgit2 calls use force=0. A concurrent creator always wins.
    auto object=reinterpret_cast<git_object*>(target.ptr);
    git_oid created{};
    if(message.empty())rc=git_tag_create_lightweight(&created,repo,name.c_str(),object,0);
    else {
        Handle<git_signature,git_signature_free> author;
        check(git_signature_default(author.out(),repo),"附注标签需要本地 Git 姓名和邮箱，请先配置或清空说明");
        if(q.contains("tagger") && (q.at("tagger").at("name")!=author.ptr->name ||
           q.at("tagger").at("email")!=author.ptr->email))
            throw std::runtime_error("本地 Git 身份已变化，请按 F5 刷新后重新核对");
        rc=git_tag_create(&created,repo,name.c_str(),object,author,message.c_str(),0);
    }
    check(rc,rc==GIT_EEXISTS?"已有同名标签，未覆盖":"无法创建标签，请检查名称、权限和已有引用");
    return {{"tag",{{"name",name},{"sha",sha},{"target",oid(&created)},{"annotated",!message.empty()}}}};
}
}
