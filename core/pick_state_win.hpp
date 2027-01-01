#pragma once
#include "worktree_win.hpp"
#include "rebase_queue.hpp"
#include <array>

namespace mygh::gitdetail {
// Git owns the stopped cherry-pick. Keep its files open without write/delete
// sharing while the caller inspects or stages a single conflict resolution.
struct ExternalPick {
    Json metadata;
    std::string branchRef;
    static bool active(git_repository* repo) {
        int state=git_repository_state(repo);
        return state==GIT_REPOSITORY_STATE_CHERRYPICK || state==GIT_REPOSITORY_STATE_CHERRYPICK_SEQUENCE;
    }
    void verify(git_repository* repo,const Json& version) const {
        using namespace worktree;
        require(sequence(repo)==metadata.at("sequence").get<bool>() && !version.value("detached",false) &&
                version.at("branch")==metadata.at("branch") && version.at("head")==metadata.at("head"),
                "拣选状态已变化，请刷新后重新核对");
        verifyHead(repo,version);
        Ref branch;
        check(git_reference_lookup(branch.out(),repo,branchRef.c_str()),"拣选目标分支已不存在");
        auto id=git_reference_target(branch);
        require(id && oid(id)==version.value("head",""),"拣选目标分支已变化，请刷新");
    }
    void read(git_repository* repo,const Json& version,std::vector<RebaseInstruction>* queue=nullptr) {
        using namespace worktree;
        const bool batch=sequence(repo);
        const auto branch=version.value("branch",""),head=version.value("head","");
        branchRef="refs/heads/"+branch;
        int valid=0;
        require(!version.value("detached",false) && !head.empty() && !branch.empty() &&
                !git_reference_name_is_valid(&valid,branchRef.c_str()) && valid &&
                MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,branch.data(),int(branch.size()),nullptr,0)>0,
                "请在原工具中继续非本地分支的拣选");
        verifyHead(repo,version);
        auto dir=fs::u8path(git_repository_path(repo));
        auto readFile=[&](size_t slot,const char* name,size_t bytes) {
            auto& file=files.at(slot);
            require(file.h==INVALID_HANDLE_VALUE && file.open(checkedPath(dir,name),GENERIC_READ),
                    "拣选记录不完整，请在原工具中检查");
            auto data=file.read(bytes);
            require(!data.empty() && std::find(data.begin(),data.end(),0)==data.end(),
                    "拣选记录为空或包含无效内容");
            return data;
        };
        auto readId=[&](size_t slot,const char* name) {
            auto data=readFile(slot,name,GIT_OID_HEXSZ+2);
            std::string text(data.begin(),data.end());
            if(text.ends_with('\n'))text.pop_back();
            if(text.ends_with('\r'))text.pop_back();
            git_oid id{};
            require(text.size()==GIT_OID_HEXSZ && git_oid_fromstr(&id,text.c_str())==0 && !git_oid_is_zero(&id),
                    "拣选记录中的提交标识无效");
            return id;
        };
        auto sourceId=readId(0,"CHERRY_PICK_HEAD");
        auto source=oid(&sourceId);
        Commit commit;
        check(git_commit_lookup(commit.out(),repo,&sourceId),"找不到正在拣选的提交");
        require(source!=head && git_commit_parentcount(commit)<=1,"请在原工具中核对当前拣选步骤");
        auto message=readFile(1,"MERGE_MSG",1024*1024);
        require(std::any_of(message.begin(),message.end(),[](auto c){return c>' ';}),"拣选说明为空，请在原工具中核对");
        std::string original=head;
        std::vector<RebaseInstruction> steps;
        Bytes todo;
        if(batch) {
            auto start=readId(2,"sequencer/head"),safe=readId(3,"sequencer/abort-safety");
            original=oid(&start);
            require(oid(&safe)==head && (original==head || git_graph_descendant_of(repo,&safe,&start)==1),
                    "批量拣选的起点或当前提交已变化，请刷新后核对");
            todo=readFile(4,"sequencer/todo",1024*1024);
            // Accept literal object IDs only. Ignore subjects, and resolve the
            // current abbreviation uniquely before trusting the stopped step.
            appendRebaseSteps(steps,std::string(todo.begin(),todo.end()));
            require(!steps.empty() && std::all_of(steps.begin(),steps.end(),[](const auto& item) {
                return item.action=="pick" && !item.id.empty();
            }),"仅支持普通拣选队列，请在原工具中继续");
            auto& first=steps.front().id;
            git_oid prefix{};
            Commit current;
            require(!git_oid_fromstrn(&prefix,first.data(),first.size()) &&
                    !git_commit_lookup_prefix(current.out(),repo,&prefix,first.size()) &&
                    git_oid_equal(git_commit_id(current),&sourceId),
                    "拣选队列首项与当前提交不一致，请刷新");
            first=source;
        } else steps.push_back({"pick",source});
        std::string title;
        if(auto summary=git_commit_summary(commit)) {
            std::string_view text(summary);
            size_t end=std::min<size_t>(1024,text.size());
            while(end && end<text.size() && (static_cast<unsigned char>(text[end])&0xc0)==0x80)--end;
            if(end && MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text.data(),int(end),nullptr,0)>0) {
                title=text.substr(0,end);
                for(char& c:title)if(static_cast<unsigned char>(c)<32)c=' ';
                if(end<text.size())title+="…";
            }
        }
        metadata={{"branch",branch},{"head",head},{"source",source},{"title",title},{"sequence",batch},
                  {"original",original},{"position",1},{"total",steps.size()},
                  {"todo",fingerprint(todo)},{"message",fingerprint(message)}};
        verify(repo,version);
        if(queue)*queue=std::move(steps);
    }
private:
    std::array<worktree::File,5> files;
    static bool sequence(git_repository* repo) {
        using namespace worktree;
        require(active(repo),"外部拣选已结束或状态已变化，请刷新");
        auto dir=fs::u8path(git_repository_path(repo));
        // AUTO_MERGE is also produced by Git's ort strategy during a pick.
        for(auto name:{"MERGE_HEAD","MERGE_MODE","MERGE_AUTOSTASH","MERGE_RR","REVERT_HEAD",
                       "REBASE_HEAD","rebase-merge","rebase-apply","BISECT_LOG","SQUASH_MSG"})
            require(!fs::exists(dir/name),"拣选涉及其他 Git 操作或冲突复用，请在原工具中继续");
        return fs::exists(dir/"sequencer");
    }
};
}
