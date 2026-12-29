#include "diff_context.hpp"
#include "git_handles.hpp"
#include <string_view>
#include <span>

namespace mygh::gitdetail {
// Use only the immutable blob named by this delta. In an unfiltered working
// copy diff the omitted lines are identical to the index. Never reopen a path
// or write a worktree blob just to display surrounding lines.
void readDiffContext(DiffContext& output,git_repository* repo,git_patch* patch,bool useNew) {
    const auto* delta=git_patch_get_delta(patch);
    auto count=git_patch_num_hunks(patch);
    if(!count || !delta || (delta->flags&GIT_DIFF_FLAG_BINARY))return;
    if(delta->status!=GIT_DELTA_MODIFIED && delta->status!=GIT_DELTA_RENAMED && delta->status!=GIT_DELTA_COPIED)return;
    auto regular=[](auto mode){return mode==GIT_FILEMODE_BLOB || mode==GIT_FILEMODE_BLOB_EXECUTABLE;};
    if(!regular(delta->old_file.mode) || !regular(delta->new_file.mode))return;
    const auto& id=useNew?delta->new_file.id:delta->old_file.id;
    Handle<git_odb,git_odb_free> odb;
    size_t bytes=0;
    git_object_t type{};
    if(git_oid_is_zero(&id) || git_repository_odb(odb.out(),repo)<0 ||
       git_odb_read_header(&bytes,&type,odb,&id)<0 || type!=GIT_OBJECT_BLOB || !bytes || bytes>2*1024*1024)return;
    Handle<git_blob,git_blob_free> blob;
    if(git_blob_lookup(blob.out(),repo,&id)<0 || git_blob_is_binary(blob) || git_blob_rawsize(blob)!=bytes)return;
    std::string_view source(static_cast<const char*>(git_blob_rawcontent(blob)),bytes);
    if(source.find('\0')!=source.npos)return;
    bool missingFinalLF=!source.ends_with('\n');
    std::vector<std::string_view> rows;
    while(!source.empty()) {
        if(rows.size()>=32768)return;
        auto end=source.find('\n');
        auto line=source.substr(0,end);
        if(end!=source.npos && line.ends_with('\r'))line.remove_suffix(1);
        if(line.find('\r')!=line.npos)return;
        rows.push_back(line);
        if(end==source.npos)break;
        source.remove_prefix(end+1);
    }
    int oldLine=1,newLine=1;
    size_t budget=512*1024,available=12000;
    DiffContext gaps;
    for(size_t i=0;i<=count;++i) {
        int start=useNew?newLine:oldLine;
        int length=int(rows.size())+1-start;
        const git_diff_hunk* hunk=nullptr;
        if(i<count) {
            size_t n=0;
            if(git_patch_get_hunk(&hunk,&n,patch,i)<0 || !hunk)return;
            // A zero-length side starts immediately after the indicated line.
            int before=hunk->old_start+(hunk->old_lines==0);
            int after=hunk->new_start+(hunk->new_lines==0);
            length=before-oldLine;
            if(length!=after-newLine)return;
        }
        if(length<0 || size_t(length)>available || start<1 || start-1+length>int(rows.size()))return;
        if(length) {
            DiffGap gap{i,oldLine,newLine,{}};
            gap.missingFinalLF=i==count && missingFinalLF;
            gap.lines.reserve(length);
            for(auto line:std::span(rows).subspan(start-1,length)) {
                if(line.size()>budget || line.size()>16384)return;
                budget-=line.size();
                gap.lines.emplace_back(line);
            }
            available-=length;
            gaps.push_back(std::move(gap));
        }
        if(hunk) {
            oldLine+=length+hunk->old_lines;
            newLine+=length+hunk->new_lines;
        }
    }
    output=std::move(gaps);
}
}
