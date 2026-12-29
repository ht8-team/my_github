#include "checkout_endings.hpp"
#include "git_handles.hpp"
#include "preview_bytes.hpp"
#include <git2/sys/filter.h>
#include <string_view>

namespace mygh::gitdetail {
namespace {
struct Buffer {
    git_buf data=GIT_BUF_INIT;
    ~Buffer(){git_buf_dispose(&data);}
    std::string_view view() const {return {data.ptr?data.ptr:"",data.size};}
};
struct Counts {
    int lf=0,crlf=0;
    Json json() const {return {{"lf",lf},{"crlf",crlf}};}
};
// Compare all three buffers in lockstep. Even a single non-EOL edit or an
// unmatched carriage return means we cannot describe this as an EOL change.
bool consume(std::string_view& bytes,Counts& count) {
    if(bytes.starts_with("\r\n")){++count.crlf;bytes.remove_prefix(2);return true;}
    if(bytes.starts_with('\n')){++count.lf;bytes.remove_prefix(1);return true;}
    return false;
}
bool compare(std::string_view disk,std::string_view clean,std::string_view work,Counts& a,Counts& b,Counts& c) {
    while(!disk.empty()) {
        if(consume(disk,a)) {
            if(!consume(clean,b) || !consume(work,c))return false;
        } else {
            if(disk.front()=='\r' || clean.empty() || work.empty() ||
               disk.front()!=clean.front() || disk.front()!=work.front())return false;
            disk.remove_prefix(1);clean.remove_prefix(1);work.remove_prefix(1);
        }
    }
    return clean.empty() && work.empty();
}
std::string configValue(git_config* config,const char* key) {
    const char* value=nullptr;
    if(git_config_get_string(&value,config,key)<0)return {};
    if(!value)return "true";
    std::string s(value);
    for(char& c:s)if(c>='A' && c<='Z')c+=32;
    if(s=="warn" || s=="input" || s=="lf" || s=="crlf" || s=="native")return s;
    int flag=0;
    if(!git_config_parse_bool(&flag,value))return flag?"true":"false";
    return {};
}
std::string attribute(const char* name,const char* value) {
    if(GIT_ATTR_IS_UNSPECIFIED(value))return {};
    if(GIT_ATTR_IS_TRUE(value))return name;
    if(GIT_ATTR_IS_FALSE(value))return std::string("-")+name;
    std::string_view s(value);
    if(s=="lf" || s=="crlf" || s=="auto" || s=="input")return std::string(name)+"="+value;
    return {};
}
Json predict(git_repository* repo,const git_diff_file& file) {
    using Filters=Handle<git_filter_list,git_filter_list_free>;
    Filters clean,checkout;
    // Match git_diff's read-only cleaning even in a safecrlf=true repo.
    // No filter flags are changed on an actual index write or checkout.
    auto load=[&](Filters& filters,git_filter_mode_t mode,unsigned int flags) {
        return !git_filter_list_load(filters.out(),repo,nullptr,file.path,mode,flags) &&
            filters.ptr && git_filter_list_length(filters)==1 && git_filter_list_contains(filters,GIT_FILTER_CRLF);
    };
    if(!load(clean,GIT_FILTER_TO_ODB,GIT_FILTER_ALLOW_UNSAFE) ||
       !load(checkout,GIT_FILTER_TO_WORKTREE,GIT_FILTER_DEFAULT))return nullptr;

    const char* names[]={"text","eol","crlf","filter","working-tree-encoding","ident"};
    const char* values[6]{};
    if(git_attr_get_many(values,repo,GIT_ATTR_CHECK_FILE_THEN_INDEX,file.path,6,names)<0)return nullptr;
    for(int i=3;i<6;++i)
        if(!GIT_ATTR_IS_UNSPECIFIED(values[i]) && !GIT_ATTR_IS_FALSE(values[i]))return nullptr;
    std::string rules;
    for(int i=0;i<3;++i) {
        auto item=attribute(names[i],values[i]);
        if(item.empty())continue;
        if(!rules.empty())rules+=" ";
        rules+=item;
    }

    std::vector<unsigned char> raw;
    bool oversized=false;
    if(!readPreviewBytes(raw,repo,file.path,2*1024*1024,oversized) || raw.size()!=file.size)return nullptr;
    std::string_view disk(reinterpret_cast<const char*>(raw.data()),raw.size());
    if(disk.find('\0')!=disk.npos || git_blob_data_is_binary(disk.data(),disk.size()))return nullptr;
    Buffer staged,restored;
    if(git_filter_list_apply_to_buffer(&staged.data,clean,disk.data(),disk.size())<0)return nullptr;
    auto normalized=staged.view();
    // A second disk read must still describe the exact delta being displayed.
    git_oid id{};
    if(git_odb_hash(&id,normalized.data(),normalized.size(),GIT_OBJECT_BLOB)<0 ||
       !git_oid_equal(&id,&file.id))return nullptr;
    if(git_filter_list_apply_to_buffer(&restored.data,checkout,normalized.data(),normalized.size())<0 ||
       restored.view()==disk)return nullptr;
    Counts before,index,after;
    if(!compare(disk,normalized,restored.view(),before,index,after) || before.crlf==after.crlf)return nullptr;
    bool toCRLF=after.crlf>before.crlf;
    if(toCRLF?after.lf:after.crlf)return nullptr;
    Handle<git_config,git_config_free> config;
    if(git_repository_config_snapshot(config.out(),repo)<0)return nullptr;
    return {{"path",file.path},{"before",before.json()},{"normalized",index.json()},{"after",after.json()},
        {"from",toCRLF?"LF":"CRLF"},{"to",toCRLF?"CRLF":"LF"},{"count",toCRLF?before.lf:before.crlf},
        {"attributes",rules},{"autocrlf",configValue(config,"core.autocrlf")},
        {"eol",configValue(config,"core.eol")},{"safecrlf",configValue(config,"core.safecrlf")}};
}
}
Json checkoutEndings(git_repository* repo,const git_diff_delta* delta) {
    if(!delta || (delta->flags&GIT_DIFF_FLAG_BINARY) ||
       (delta->status!=GIT_DELTA_MODIFIED && delta->status!=GIT_DELTA_UNTRACKED && delta->status!=GIT_DELTA_ADDED))
        return nullptr;
    auto& file=delta->new_file;
    if(!file.path || !file.size || file.size>2*1024*1024 || git_oid_is_zero(&file.id) ||
       (file.mode!=GIT_FILEMODE_BLOB && file.mode!=GIT_FILEMODE_BLOB_EXECUTABLE))return nullptr;
    try {return predict(repo,file);}
    catch(const std::filesystem::filesystem_error&){return nullptr;}
}
}
