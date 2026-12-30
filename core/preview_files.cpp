#include "preview_files.hpp"
#include "git_handles.hpp"

namespace mygh::gitdetail {
const char* changeKind(git_delta_t status) {
    switch(status) {
        case GIT_DELTA_ADDED:case GIT_DELTA_UNTRACKED:return "新增";
        case GIT_DELTA_DELETED:return "删除";
        case GIT_DELTA_CONFLICTED:return "冲突";
        case GIT_DELTA_RENAMED:return "重命名";
        case GIT_DELTA_COPIED:return "复制";
        default:return "修改";
    }
}
namespace {
// Bound both the number of possible pairs and the bytes used to calculate
// signatures. The exact pass only needs object IDs from the two trees.
bool withinBudget(git_repository* repo,git_diff* diff,size_t count) {
    Handle<git_odb,git_odb_free> db;
    if(git_repository_odb(db.out(),repo)<0)return false;
    size_t remaining=32*1024*1024;
    for(size_t i=0;i<count;++i) {
        auto delta=git_diff_get_delta(diff,i);
        const auto& file=delta->status==GIT_DELTA_ADDED?delta->new_file:delta->old_file;
        if(file.mode!=GIT_FILEMODE_BLOB && file.mode!=GIT_FILEMODE_BLOB_EXECUTABLE)continue;
        git_object_t type{};
        size_t size=0;
        if(git_odb_read_header(&size,&type,db,&file.id)<0 || type!=GIT_OBJECT_BLOB ||
           size>textDiffLimit || size>remaining)return false;
        remaining-=size;
    }
    return true;
}
bool moved(const git_diff_delta* delta) {
    return delta->status==GIT_DELTA_RENAMED || delta->status==GIT_DELTA_COPIED;
}
}
int previewTreeDiff(git_diff** out,git_repository* repo,git_tree* before,git_tree* after,const git_diff_options& options) {
    auto rc=git_diff_tree_to_tree(out,repo,before,after,&options);
    if(rc<0 || !before || !after)return rc;
    size_t count=git_diff_num_deltas(*out);
    if(count<2 || count>1024)return 0;
    auto targets=git_diff_num_deltas_of_type(*out,GIT_DELTA_ADDED);
    if(!targets || targets==count)return 0;
    git_diff_find_options find=GIT_DIFF_FIND_OPTIONS_INIT;
    find.flags=GIT_DIFF_FIND_RENAMES|GIT_DIFF_FIND_COPIES|GIT_DIFF_FIND_DONT_IGNORE_WHITESPACE;
    find.rename_threshold=50;find.copy_threshold=50;find.rename_limit=1024;
    if(targets*(count-targets)>16384 || !withinBudget(repo,*out,count))
        find.flags|=GIT_DIFF_FIND_EXACT_MATCH_ONLY;
    if(git_diff_find_similar(*out,&find)==0)return 0;
    // A failed in-place transformation must never leave half-paired paths.
    git_diff_free(*out);*out=nullptr;
    return git_diff_tree_to_tree(out,repo,before,after,&options);
}
std::string binaryPreview(Json& out,git_repository* repo,const git_diff_delta* delta,bool worktree) {
    // A skipped delta can also yield a null patch without a binary flag.
    if(!(delta->flags&GIT_DIFF_FLAG_BINARY))return "没有可显示的差异";
    out={{"path",delta->new_file.path},{"kind",changeKind(delta->status)},{"large",false}};
    // Missing side, unreadable size and a zero-length blob are distinct.
    // An index stat can describe the on-disk file before Git filters ran.
    Handle<git_odb,git_odb_free> db;
    auto side=[&](const char* name,const git_diff_file& file,bool disk) {
        out[name]=nullptr;
        size_t bytes=0;
        if(disk) {
            if(!(file.flags&GIT_DIFF_FLAG_VALID_SIZE))return;
            bytes=file.size;
        } else {
            git_object_t type{};
            if((!db.ptr && git_repository_odb(db.out(),repo)<0) || git_oid_is_zero(&file.id) ||
               git_odb_read_header(&bytes,&type,db,&file.id)<0 || type!=GIT_OBJECT_BLOB)return;
        }
        out[name]=bytes;
        if(bytes>textDiffLimit)out["large"]=true;
    };
    if(delta->status!=GIT_DELTA_ADDED && delta->status!=GIT_DELTA_UNTRACKED)side("before",delta->old_file,false);
    if(delta->status!=GIT_DELTA_DELETED)side("after",delta->new_file,worktree);
    return out.at("large")==true?"文件超过 2 MiB，已跳过文字差异":"Git 将此文件视为二进制文件，无法显示文字差异";
}
Json previewFile(const git_diff_delta* delta) {
    Json row={{"title",delta->new_file.path},{"kind",changeKind(delta->status)}};
    if(moved(delta)) {
        row["oldPath"]=delta->old_file.path;
        row["similarity"]=delta->similarity;
        row["contentChanged"]=!git_oid_equal(&delta->old_file.id,&delta->new_file.id);
        row["modeChanged"]=delta->new_file.mode!=delta->old_file.mode;
    }
    return row;
}
std::string unchangedFileNote(const git_diff_delta* delta) {
    if(!moved(delta) || !git_oid_equal(&delta->old_file.id,&delta->new_file.id))return {};
    std::string note=delta->status==GIT_DELTA_RENAMED?"文件已重命名，内容未变":"文件已复制，内容未变";
    if(delta->new_file.mode!=delta->old_file.mode)note+="，文件模式已更改";
    return note;
}
}
