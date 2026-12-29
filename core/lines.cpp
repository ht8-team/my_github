#include "lines.hpp"
#include "git_handles.hpp"
#include <limits>
#include <set>
#include <string_view>
#include <vector>
#include <algorithm>

namespace mygh::gitdetail {
void LineEdit::put(git_index* index,const std::string& path) const {
    if(!mode) {
        check(git_index_remove_bypath(index,path.c_str()),"无法从索引移除文件");
        return;
    }
    // Never copy stat data from disk. A partial blob differs from the worktree.
    git_index_entry entry{};
    entry.path=path.c_str();entry.mode=mode;entry.id=id;
    check(git_index_add(index,&entry),"无法更新所选行");
}

bool selectableLines(git_patch* patch,const std::string& path) {
    auto delta=git_patch_get_delta(patch);
    if(!delta || !git_patch_num_hunks(patch) || (delta->flags&GIT_DIFF_FLAG_BINARY) ||
       path!=delta->old_file.path || path!=delta->new_file.path)return false;
    auto regular=[](uint32_t mode){return mode==GIT_FILEMODE_BLOB || mode==GIT_FILEMODE_BLOB_EXECUTABLE;};
    switch(delta->status) {
        case GIT_DELTA_DELETED:return regular(delta->old_file.mode);
        case GIT_DELTA_ADDED:case GIT_DELTA_UNTRACKED:return regular(delta->new_file.mode);
        case GIT_DELTA_MODIFIED:return regular(delta->old_file.mode) && delta->old_file.mode==delta->new_file.mode;
        default:return false;
    }
}

std::string selectedLineBytes(git_repository* repo,git_patch* patch,const Json& keys,bool reverse) {
    if(!keys.is_array() || keys.empty())throw std::runtime_error("请选择要处理的变更行");
    std::set<int> wanted;
    for(const auto& key:keys) {
        if(!key.is_number_integer() || key==0 || key>std::numeric_limits<int>::max() ||
           key<std::numeric_limits<int>::min() || !wanted.insert(key.get<int>()).second)
            throw std::runtime_error("行号无效或重复，请重新选择");
    }
    const auto& delta=*git_patch_get_delta(patch);
    bool added=delta.status==GIT_DELTA_ADDED || delta.status==GIT_DELTA_UNTRACKED;
    Handle<git_blob,git_blob_free> blob;
    std::string_view original;
    if(!added) {
        check(git_blob_lookup(blob.out(),repo,&delta.old_file.id),"找不到原始版本，请刷新差异");
        if(auto length=git_blob_rawsize(blob))
            original={static_cast<const char*>(git_blob_rawcontent(blob)),size_t(length)};
    }
    std::string out;
    auto append=[&](std::string_view bytes) {
        if(bytes.empty())return;
        if(!out.empty() && out.back()!='\n')
            throw std::runtime_error("所选行会连接到没有换行符的末行，请同时选择对应的增删行");
        out+=bytes;
    };
    // Unified diffs put all removals before all additions. Pair the two
    // groups by position so changing just the first line in a replacement
    // does not move the subsequent retained lines above it.
    std::vector<std::string_view> before,after;
    auto flush=[&] {
        for(size_t i=0;i<std::max(before.size(),after.size());++i) {
            if(i<before.size())append(before[i]);
            if(i<after.size())append(after[i]);
        }
        before.clear();after.clear();
    };
    int sourceLine=1;
    // Keys refer to the displayed forward patch. To unstage, rebuild HEAD
    // with the complement, never a reversed diff with a different alignment.
    for(size_t h=0;h<git_patch_num_hunks(patch);++h) {
        const git_diff_hunk* hunk=nullptr;
        size_t count=0;
        check(git_patch_get_hunk(&hunk,&count,patch,h));
        int first=hunk->old_start+(hunk->old_lines?0:1);
        if(first<sourceLine)throw std::runtime_error("差异块位置无效");
        auto remaining=original;
        while(sourceLine<first) {
            auto next=remaining.find('\n');
            if(next==std::string_view::npos)throw std::runtime_error("原始文件行号已变化");
            remaining.remove_prefix(next+1);
            ++sourceLine;
        }
        append(original.substr(0,original.size()-remaining.size()));
        original=remaining;
        for(size_t i=0;i<count;++i) {
            const git_diff_line* line=nullptr;
            check(git_patch_get_line_in_hunk(&line,patch,h,i));
            const char kind=line->origin;
            if(kind!=' ' && kind!='+' && kind!='-')continue; // EOF annotations contain no file bytes.
            std::string_view bytes(line->content,line->content_len);
            if(kind!='+') {
                if(sourceLine!=line->old_lineno || !original.starts_with(bytes))
                    throw std::runtime_error("原始文件与差异不匹配，请刷新");
                original.remove_prefix(bytes.size());++sourceLine;
            }
            if(kind==' ') {flush();append(bytes);continue;}
            int key=kind=='+'?line->new_lineno:-line->old_lineno;
            bool include=(wanted.erase(key)!=0)!=reverse;
            auto& group=kind=='+'?after:before;
            group.push_back(include==(kind=='+')?bytes:std::string_view{});
        }
        flush();
    }
    if(!wanted.empty())throw std::runtime_error("选中了没有变更的行，请刷新并重选");
    append(original);
    return out;
}
LineEdit selectedLines(git_repository* repo,git_patch* patch,const Json& keys,bool reverse) {
    auto out=selectedLineBytes(repo,patch,keys,reverse);
    const auto& delta=*git_patch_get_delta(patch);
    bool added=delta.status==GIT_DELTA_ADDED || delta.status==GIT_DELTA_UNTRACKED;
    size_t insertions=0,deletions=0;
    check(git_patch_line_stats(nullptr,&insertions,&deletions,patch));
    auto changes=insertions+deletions;
    LineEdit result;
    if(keys.size()==changes && ((reverse && added) || (!reverse && delta.status==GIT_DELTA_DELETED)))
        return result;
    result.mode=added?delta.new_file.mode:delta.old_file.mode;
    check(git_blob_create_from_buffer(&result.id,repo,out.data(),out.size()),"无法保存所选内容");
    return result;
}
}
