#pragma once
#include "worktree_win.hpp"
#include "rebase_queue.hpp"
#include <array>
#include <charconv>

namespace mygh::gitdetail {
// Git owns this sequencer. Pin the identity of the stopped pick while staging
// a single file. Never update HEAD, interpret the remaining todo as commands,
// or remove any sequencer files.
struct ExternalRebase {
    std::array<worktree::File,9> files;
    Json metadata;
    std::string branchRef;
    static bool active(git_repository* repo) {
        int state=git_repository_state(repo);
        return state==GIT_REPOSITORY_STATE_REBASE || state==GIT_REPOSITORY_STATE_REBASE_MERGE ||
               state==GIT_REPOSITORY_STATE_REBASE_INTERACTIVE;
    }
    static int number(const std::string& value) {
        int result=0;
        auto end=value.data()+value.size();
        auto parsed=std::from_chars(value.data(),end,result);
        worktree::require(parsed.ec==std::errc{} && parsed.ptr==end && result>0,"变基进度无效，请在原工具中检查");
        return result;
    }
    static void checkOperation(git_repository* repo) {
        using namespace worktree;
        auto dir=fs::u8path(git_repository_path(repo));
        require(active(repo) && !fs::exists(dir/"rebase-apply"),"请在原工具中继续补丁模式变基");
        for(auto file:{"MERGE_HEAD","MERGE_AUTOSTASH","MERGE_RR","CHERRY_PICK_HEAD","REVERT_HEAD",
                       "BISECT_LOG","sequencer","rebase-merge/autostash","rebase-merge/amend"})
            require(!fs::exists(dir/file),"变基包含其他操作、自动搁置或冲突复用，请在原工具中继续");
    }
    void verify(git_repository* repo,const Json& version) const {
        using namespace worktree;
        checkOperation(repo);
        Ref head,branch;
        check(git_reference_lookup(head.out(),repo,"HEAD"),"无法读取变基工作区 HEAD");
        check(git_reference_lookup(branch.out(),repo,branchRef.c_str()),"原变基分支已不存在");
        auto tip=git_reference_target(head),original=git_reference_target(branch);
        require(tip && original && oid(tip)==version.value("head","") && oid(original)==metadata.value("original",""),
                "变基工作区或原分支已变化，请刷新");
    }
    void read(git_repository* repo,const Json& version,std::vector<RebaseInstruction>* queue=nullptr) {
        using namespace worktree;
        checkOperation(repo);
        require(version.value("detached",false),"无法确认变基工作区，请在原工具中核对");
        auto dir=fs::u8path(git_repository_path(repo));
        size_t used=0;
        auto readFile=[&](const char* path,size_t limitBytes=4096) {
            auto& f=files.at(used++);
            require(f.open(checkedPath(dir,path),GENERIC_READ),"变基未停在可处理的提交上，请在原工具中检查");
            auto bytes=f.read(limitBytes);
            std::string text(bytes.begin(),bytes.end());
            if(text.ends_with('\n'))text.pop_back();
            if(text.ends_with('\r'))text.pop_back();
            require(!text.empty() && text.find('\0')==text.npos,"变基记录不完整");
            return text;
        };
        branchRef=readFile("rebase-merge/head-name");
        int valid=0;
        require(branchRef.starts_with("refs/heads/") && !git_reference_name_is_valid(&valid,branchRef.c_str()) && valid &&
            MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,branchRef.data(),int(branchRef.size()),nullptr,0)>0,
            "请在原工具中继续非本地分支变基");
        auto original=readFile("rebase-merge/orig-head"),onto=readFile("rebase-merge/onto");
        auto source=readFile("REBASE_HEAD");
        require(source==readFile("rebase-merge/stopped-sha"),"正在重放的提交已变化，请刷新");
        int position=number(readFile("rebase-merge/msgnum")),total=number(readFile("rebase-merge/end"));
        require(position<=total,"变基步骤与总数不匹配");
        auto done=readFile("rebase-merge/done",1024*1024);
        auto line=done.substr(done.find_last_of('\n')+1);
        auto space=line.find(' ');
        require(space!=line.npos && (line.substr(0,space)=="pick" || line.substr(0,space)=="p"),
                "仅支持解决普通 pick 步骤的冲突，请在原工具中继续");
        auto token=line.substr(space+1);
        token=token.substr(0,token.find_first_of(" \t"));
        require(token.size()>=4 && source.starts_with(token),"变基队列与当前提交不一致");
        std::string title;
        for(auto& sha:{original,onto,source}) {
            git_oid id{};
            require(sha.size()==GIT_OID_HEXSZ && git_oid_fromstr(&id,sha.c_str())==0,"变基提交标识无效");
            Commit commit;
            check(git_commit_lookup(commit.out(),repo,&id),"找不到变基所需的提交");
            if(sha==source) {
                auto summary=git_commit_summary(commit);
                if(summary && MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,summary,-1,nullptr,0))
                    title=summary;
            }
        }
        auto& todo=files.at(used++);
        require(todo.open(checkedPath(dir,"rebase-merge/git-rebase-todo"),GENERIC_READ),"找不到剩余变基队列");
        auto pending=todo.read(1024*1024);
        if(queue) {
            Handle<git_config,git_config_free> config;
            check(git_repository_config_snapshot(config.out(),repo));
            const char* comment=nullptr;
            if(git_config_get_string(&comment,config,"core.commentstring") &&
               git_config_get_string(&comment,config,"core.commentchar"))comment="#";
            if(!comment || !*comment || std::string_view(comment)=="auto")comment="#";
            appendRebaseSteps(*queue,done,comment);
            require(queue->size()==size_t(position),"已处理步骤与变基进度不匹配，请在原工具中核对");
            appendRebaseSteps(*queue,std::string(pending.begin(),pending.end()),comment);
            require(queue->size()==size_t(total),"变基队列长度已变化，请刷新后核对");
        }
        metadata={{"todo",fingerprint(pending)},{"branch",branchRef.substr(11)},{"original",original},{"onto",onto},{"source",source},
                  {"position",position},{"total",total},{"title",title},
                  {"done",fingerprint(Bytes(done.begin(),done.end()))}};
        verify(repo,version);
    }
};
}
