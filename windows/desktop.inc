int popup(HWND h,int id,HMENU menu);
std::string pullCompareUrl();
bool hasCurrentPull();
#include "stash.inc"
#include "rebase_draft.inc"
#include "rebase_queue.inc"
#include "checkout_conflicts.inc"
#include "merge.inc"
#include "history.inc"
#include "tags.inc"
#include "repository_locations.inc"
#include "clone.inc"
#include "add_local.inc"
#include "external_tools.inc"
#include "commit_message.inc"
#include "pick_series.inc"
#include "squash.inc"
#include "large_files.inc"
#include "repository_account.inc"
void refreshDiffHeader(HWND h) {
    if(!localMode || localView.readingCommit() || (localLog && !localView.commits.contiguous()))return;
    if(localLog || localView.stash) {
        auto i=size_t(send(h,LOG_FILES,LB_GETCURSEL));
        auto row=i<localView.files.size()?&localView.files.at(i):nullptr;
        diffHeader.update(h,row,false,localView.stash && row?wide(row->value("group","")):L"",
            localLog?localView.summary.file:Json(nullptr));
        return;
    }
    int source=changeList.source(int(send(h,ITEMS,LB_GETCURSEL)));
    if(changeList.multiple() || size_t(source)>=rows.size()) {
        diffHeader.update(h,nullptr,true);return;
    }
    const auto& row=rows.at(source);
    std::wstring suffix;
    if(localView.merging())suffix=row.value("conflict",false)?L"冲突":row.value("staged",false)?L"已暂存":L"未暂存";
    else if(row.value("lfsRaw",false))suffix=row.value("staged",false)?L"请先取消暂存原件":L"Git LFS 原件";
    else if(row.value("lfs",false))suffix=L"Git LFS";
    else if(row.contains("largeBytes"))suffix=LargeReview::sizeText(row);
    else if(patchView.lineDrag.active())
        suffix=L"预览 "+displayCount(patchView.previewCount())+L"/"+displayCount(patchView.total)+L" 行    Esc 取消";
    else if(patchView.total)
        suffix=displayCount(patchView.checked)+L"/"+displayCount(patchView.total)+
            (localView.selectable(row)?L" 行将提交":L" 行待暂存");
    diffHeader.update(h,&row,true,std::move(suffix));
}
std::string signingIssue(const Json& policy,const prefs::GitSettings& profile) {
    if(policy.contains("error"))return policy.value("error","");
    if(!policy.value("required",false))return {};
    if(profile.key.empty())return "Git 要求 SSH 签名，请先在「选项 → Git」创建密钥。";
    if(policy.value("expected",profile.key.publicKey)!=profile.key.publicKey)
        return "Git 指定了不同的签名密钥，请核对档案和配置。";
    return {};
}
#include "commit_push.inc"
CoAuthor confirmedIdentity(HWND h) {
    return {trimCommitField(text(h,AUTHOR_NAME)),trimCommitField(text(h,AUTHOR_EMAIL))};
}
std::string confirmedMessage(HWND h,const Json& q) {
    auto primary=confirmedIdentity(h);
    auto message=q.value("message","");
    if(IsDlgButtonChecked(h,COMMIT_SIGN_OFF)!=BST_CHECKED || !primary.valid())return message;
    return appendCredits(std::move(message),{},&primary);
}
void previewCommit(HWND h,const Json& q) {
    auto note=commitText(confirmedMessage(h,q))+L"\r\n\r\n";
    if(q.value("op","")=="amend") {
        note+=L"原作者    "+wide(q.value("originalAuthor",""))+L"\r\n";
        note+=q.value("count",0)?L"加入以下更改\r\n":L"只修改提交说明，文件内容不变。\r\n";
    }
    if(q.value("emptyCommit",false))note+=L"不包含文件更改。保留暂存区和工作区的全部内容。";
    if(localView.ignoreWhitespace() && q.value("count",0))
        note+=L"当前预览隐藏了空白变更。整文件提交包含空白，部分提交沿用原先选中的行。\r\n\r\n";
    if(changeList.hidden) {
        note=L"本次提交包含 "+displayCount(changeList.hidden)+L" 项筛选外的文件，已在下方标明。\r\n\r\n"+note;
    }
    for(size_t i=0;i<rows.size();++i) {
        const auto& row=rows.at(i);
        if(!localView.chosen(row))continue;
        if(changeList.hidden && !changeList.visible(i))note+=L"[筛选外]  ";
        note+=wide(row.value("path",""))+(row.value("staged",false)?L"  ·  暂存版本":L"  ·  工作区版本");
        if(row.contains("largeBytes"))note+=L"  ·  "+LargeReview::sizeText(row);
        if(row.value("lfs",false))note+=L"  ·  Git LFS";
        if(row.contains("pickedLines"))note+=L"  ·  仅选 "+displayCount(row.value("pickedLines",0))+
            L" / "+displayCount(row.value("lineTotal",0))+L" 行";
        note+=L"\r\n";
    }
    if(note.ends_with(L"\r\n"))note.resize(note.size()-2);
    if(text(h,BODY_INPUT)!=note) {
        set(h,BODY_INPUT,note);
        updateBodyScroll(h,BODY_INPUT);
        send(h,BODY_INPUT,EM_SETSEL,0,0);
        send(h,BODY_INPUT,EM_SCROLLCARET);
    }
    if(text(h,BODY_INPUT)!=note) {
        set(h,INFO,L"提交内容无法完整显示，请取消并检查说明与所选文件。");
        enabled(h,IDOK,false);
    }
}

INT_PTR CALLBACK confirmCommit(HWND h,UINT msg,WPARAM w,LPARAM l) {
    if(msg==WM_INITDIALOG) {
        styleDialog(h);
        const auto& q=*reinterpret_cast<Json*>(l);
        set(h,HEADING,wide(q.at("version").value("branch",""))+L"    ·    "+displayCount(q.value("count",0))+L" 项待提交");
        send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
        send(h,INFO,WM_SETFONT,(WPARAM)smallFont,TRUE);
        send(h,BODY_INPUT,WM_SETFONT,(WPARAM)bodyFont,TRUE);
        if(q.value("op","")=="amend") {
            SetWindowTextW(h,L"确认修改最近提交");set(h,IDOK,L"确认修改");
            set(h,HEADING,L"修改 "+wide(q.value("sha","").substr(0,8))+L"    ·    "+wide(q.at("version").value("branch","")));
            set(h,INFO,L"这会替换最近一次本地提交并生成新 ID。保留原作者，下面填写本次提交者。不会推送。");
        } else if(q.value("emptyCommit",false)) {
            SetWindowTextW(h,L"确认空提交");
            set(h,HEADING,L"空提交    ·    "+wide(q.at("version").value("branch","")));
            set(h,IDOK,L"创建空提交");
        }
        if(changeList.hidden)ShowWindow(GetDlgItem(h,CF_REVIEW),SW_SHOWNA);
        layoutCommitReview(h,!mygh::creditAddress(currentCommitUser()).empty(),q.contains("pushPlan"));
        if(q.contains("pushPlan"))showCommitPush(h,q);
        else if(q.contains("pushSkipped"))set(h,INFO,wide(q.value("pushSkipped",""))+L"。本次仅提交到本地，稍后可手动推送。");
        auto policy=q.value("signingPolicy",Json::object());
        auto profile=gitSettings();
        bool required=policy.value("required",false);
        bool ready=!profile.key.empty();
        auto error=signingIssue(policy,profile);
        send(h,SIGN_STATUS,WM_SETFONT,(WPARAM)smallFont,TRUE);
        set(h,SIGN_STATUS,ready?wide(mygh::sshsig::fingerprint(profile.key.publicKey)):L"可在「选项 → Git」中创建专用密钥");
        enabled(h,SIGN_ENABLED,ready && !required);
        CheckDlgButton(h,SIGN_ENABLED,ready && (required || profile.sign)?BST_CHECKED:BST_UNCHECKED);
        if(!error.empty()){set(h,INFO,wide(error));enabled(h,IDOK,false);}
        set(h,AUTHOR_NAME,wide(q.value("author","")));
        set(h,AUTHOR_EMAIL,wide(q.value("email","")));
        for(int id:{COMMIT_EMAIL_WARNING,COMMIT_EMAIL_HINT})send(h,id,WM_SETFONT,(WPARAM)smallFont,TRUE);
        showCommitAddress(h);
        CheckDlgButton(h,COMMIT_SIGN_OFF,q.value("signOff",false)?BST_CHECKED:BST_UNCHECKED);
        SetWindowLongPtrW(h,DWLP_USER,l);
        previewCommit(h,q);
        if(changeList.hidden)SetFocus(GetDlgItem(h,CF_REVIEW));
        else {SetFocus(GetDlgItem(h,AUTHOR_NAME));send(h,AUTHOR_NAME,EM_SETSEL,-1,0);}
        return FALSE;
    }
    if(msg==WM_DRAWITEM)return repositoryDivider(w,l);
    if(msg==WM_COMMAND && LOWORD(w)==COMMIT_NOREPLY && HIWORD(w)==BN_CLICKED) {
        fillCommitAddress(h,false);return TRUE;
    }
    if(msg==WM_COMMAND && LOWORD(w)==AUTHOR_EMAIL && HIWORD(w)==EN_CHANGE && GetWindowLongPtrW(h,DWLP_USER))
        showCommitAddress(h);
    if(msg==WM_COMMAND && LOWORD(w)==COMMIT_PUSH && HIWORD(w)==BN_CLICKED) {
        auto q=reinterpret_cast<Json*>(GetWindowLongPtrW(h,DWLP_USER));
        if(q && q->contains("pushPlan"))commitPushCaption(h,*q);
        return TRUE;
    }
    if(msg==WM_COMMAND && ((LOWORD(w)==COMMIT_SIGN_OFF && HIWORD(w)==BN_CLICKED) ||
       ((LOWORD(w)==AUTHOR_NAME || LOWORD(w)==AUTHOR_EMAIL) && HIWORD(w)==EN_CHANGE &&
        IsDlgButtonChecked(h,COMMIT_SIGN_OFF)==BST_CHECKED))) {
        auto q=reinterpret_cast<Json*>(GetWindowLongPtrW(h,DWLP_USER));
        if(q)previewCommit(h,*q);
        return TRUE;
    }
    if(msg==WM_COMMAND && LOWORD(w)==CF_REVIEW){EndDialog(h,CF_REVIEW);return TRUE;}
    if(msg==WM_COMMAND && LOWORD(w)==IDOK) {
        if(!IsWindowEnabled(GetDlgItem(h,IDOK)))return TRUE;
        auto& q=*reinterpret_cast<Json*>(GetWindowLongPtrW(h,DWLP_USER));
        auto primary=confirmedIdentity(h);
        if(!primary.valid()) {set(h,INFO,L"请核对提交姓名和邮箱。");return TRUE;}
        if(q.contains("creditEmails"))for(auto& email:q.at("creditEmails"))if(primary.sameEmail(wide(email.get<std::string>()))) {
            set(h,INFO,L"提交邮箱与共同作者重复，请核对署名。");return TRUE;
        }
        if(IsDlgButtonChecked(h,SIGN_ENABLED)==BST_CHECKED)q["signingKey"]=gitSettings().key.publicKey;
        if(IsDlgButtonChecked(h,COMMIT_PUSH)!=BST_CHECKED)q.erase("pushPlan");
        q["message"]=confirmedMessage(h,q);
        q["author"]=toUtf8(primary.name);q["email"]=toUtf8(primary.email);
        EndDialog(h,IDOK);return TRUE;
    }
    if(msg==WM_COMMAND && LOWORD(w)==IDCANCEL){EndDialog(h,IDCANCEL);return TRUE;}
    return FALSE;
}
// A discarded preview releases its pixels with the corresponding Git result.
struct LocalResult {
    Json data;
    Pictures pictures;
    mygh::DiffContext context;
};
std::future<LocalResult> readLocalAsync(const std::string& folder,Json request,
                                        std::optional<mygh::CommitSigner> signer=std::nullopt,
                                        mygh::CheckoutProgress progress={}) {
    if(!preferences.autoLfs)request["autoLfs"]=false;
    if(!signer && request.contains("signingKey") && request.value("op","")!="newRepository")
        signer=signing::bindKey(settingsOwner(),gitSettings().key);
    return std::async(std::launch::async,[folder,q=std::move(request),signer=std::move(signer),progress=std::move(progress)]{
        mygh::ImageDiff raw;
        LocalResult result;
        result.data=mygh::local(folder,q,&raw,&result.context,signer?&*signer:nullptr,progress?&progress:nullptr);
        if(!raw.lfsIssue.empty() && !result.data.contains("lineKeys"))
            result.data["text"]=raw.lfsIssue+"\n\n"+result.data.value("text","");
        if(raw.oversized)result.data["text"]="图片文件超过 16 MiB，已跳过预览。";
        if(!raw.before.empty() || !raw.after.empty()) {
            try {
                if(result.pictures.decode(raw))return result;
            } catch(const std::bad_alloc&) {}
            result.pictures={};
            result.data["text"]="无法解码图片。请检查系统解码器和文件内容。\n单边最多 8192 像素，整张图片最多 1200 万像素。";
        }
        return result;
    });
}
void archiveTree(HWND h,Json row,Json checkout=nullptr);
bool reviewBranchDelete(HWND h,const Json& plan);
void chooseStash(HWND h);
bool confirmStashDrop(HWND h);
// Serialize worktree operations and coalesce file selections during previews.
// Read-only history prefetch runs separately and never receives an account.
struct Desktop {
    std::string path,pendingPath,relocating,operation,author,email,gitAuthor,gitEmail;
    Json signingPolicy=Json::object();
    bool openingCreatedRepository=false;
    struct TreeOpen {
        std::string owner,source,target;
        bool showList;
    };
    std::optional<TreeOpen> treeOpen;
    struct ConflictPreview {
        std::string owner,root;
        Json checkout,merge,request;
    };
    std::optional<ConflictPreview> pendingConflict;
    // Only used to avoid repainting an unchanged snapshot. Repository and
    // operation identity checks are independent of this rendering shortcut.
    size_t viewKey=0;
    Json fileTimes=Json::object();
    unsigned revision=0;
    static size_t snapshotKey(const Json& data) {
        size_t key=0;
        for(const auto& [name,value]:data.items()) {
            if(name=="checkoutReference")continue;
            // Compare the live, possibly appended history separately.
            if(data.contains("page") && (name=="rows" || name=="page"))continue;
            key=key*31+std::hash<std::string>{}(name);
            key=key*31+std::hash<Json>{}(value);
        }
        return key;
    }
    Json checkout=nullptr;
    struct Restore {unsigned version; vault::Session session;};
    std::optional<Restore> restoring;
    void resumeSession(HWND h,const vault::Session& session) {
        if(!session.checkout.is_object() || session.account!=selected || task.valid())return;
        auto target=session.checkout.value("path","");
        if(!repoLibrary.lastOpened(target))return;
        restoring=Restore{generation,session};
        pendingPath=target;
        start(h,{{"op","changes"},{"restoreCheckout",session.checkout}});
        set(h,STATUS,L"正在重新打开 "+repositoryTitle(target)+L"…");
    }
    bool stillSelected(const Restore& saved) const {
        try {
            if(vault::initialSession(accounts,sessionFolder())!=saved.session)return false;
            auto list=repositories::Library::read(recentFolder(),recentOwner());
            return list.lastOpened(pendingPath) && list==repoLibrary;
        } catch(...) {return false;}
    }
    std::optional<RepositoryAccountChange> accountChange;
    std::optional<CloneRecovery> recloned;
    void applyIdentity(HWND h) {
        auto profile=gitSettings();
        author=profile.custom()?profile.name:gitAuthor;
        email=profile.custom()?profile.email:gitEmail;
        localView.author=wide(author);
        auto warning=emailWarningText(currentCommitUser(),wide(email));
        localView.emailWarning=!warning.empty();
        set(h,COMMIT_IDENTITY,warning.empty()?L"查看提交身份":L"查看提交身份，"+warning);
        InvalidateRect(GetDlgItem(h,COMMIT_IDENTITY),nullptr,FALSE);
    }

    std::map<std::pair<std::string,std::string>,CommitDraft> messages;
    std::pair<std::string,std::string> draftKey;
    CommitDraft beforeAmend,originalAmend;
    std::string emptyCommitHead;
    CoAuthors people;
    std::wstring suggestion;
    static constexpr auto duplicateNotice=L"说明中已包含同一共同作者，请移除重复署名。";
    void clearCreditNotice(HWND h) {
        if(text(h,STATUS)==duplicateNotice)set(h,STATUS,L"请在确认窗口核对提交身份和共同作者。");
    }
    CommitDraft draft(HWND h) const {return {text(h,LOCAL_SUMMARY),text(h,LOCAL_BODY),people};}
    void showCredits(HWND h) const {
        std::wstring caption=people.empty()?L"添加共同作者":people.front().name;
        if(people.size()>1)caption+=L"  +"+displayCount(people.size()-1);
        set(h,CREDIT_EDIT,caption);
    }
    void restoreDraft(HWND h,const CommitDraft& value) {
        people=value.people;
        showCredits(h);
        set(h,LOCAL_SUMMARY,value.title);set(h,LOCAL_BODY,value.body);
    }
    bool messageChanged(HWND h) const {
        return draft(h)!=originalAmend;
    }
    bool canLeaveAmend(HWND h) const {
        if(localView.amendSha.empty() || !messageChanged(h))return true;
        set(h,STATUS,L"最近提交的说明已更改，请先完成或取消修改。");
        return false;
    }
    void stopAmend(HWND h) {
        if(localView.amendSha.empty())return;
        localView.amendSha.clear();
        restoreDraft(h,beforeAmend);
        beforeAmend={};originalAmend={};
    }
    std::wstring summary(HWND h) const {
        auto typed=text(h,LOCAL_SUMMARY);
        if(typed.empty() && localView.amendSha.empty() && localView.selection==1)return suggestion;
        return typed;
    }
    bool emptyCommit() const {
        return !localView.selection && localView.allowEmpty && localView.amendSha.empty();
    }
    #include "commit_push_action.inc"
    void commitLabels(HWND h) {
        localView.pushAfterCommit=pushEnabled();
        std::wstring options=L"提交选项";
        if(localView.pushAfterCommit)options+=L"，提交后推送";
        if(localView.signOff)options+=L"，追加 Signed-off-by";
        if(localView.allowEmpty)options+=L"，允许空提交";
        set(h,COMMIT_OPTIONS,options);
        InvalidateRect(GetDlgItem(h,COMMIT_OPTIONS),nullptr,FALSE);
        if(localView.merging()) {
            auto n=localView.remaining();
            set(h,MERGE_OVERVIEW,localView.overviewTitle());
            commitButton.title(h,!localView.canContinue()?L"请在原工具中继续":
                n?L"解决冲突（"+displayCount(n)+L"）…":
                localView.externalPick()?L"核对拣选步骤…":localView.externalRebase()?L"核对变基步骤…":L"继续合并…");
            return;
        }
        bool amend=!localView.amendSha.empty();
        set(h,LOG_AMEND,amend?L"取消修改":L"修改");
        auto count=localView.selection?L" "+displayCount(localView.selection)+L" 个文件":L"";
        auto branch=wide(version.value("branch",""));
        commitButton.title(h,localView.detached?L"从此提交新建分支…":amend?L"修改提交 "+wide(localView.amendSha.substr(0,8)):
            localView.pushAfterCommit?(emptyCommit()?L"空提交并推送…":L"提交"+count+L"并推送…"):
            emptyCommit()?L"创建空提交…":L"提交"+count+(branch.empty()?L"":L"到 "+branch),
            localView.detached || amend || localView.pushAfterCommit || emptyCommit()?L"":branch);
        auto cue=localView.detached?L"新建分支后可提交":!amend && !suggestion.empty()?suggestion:L"提交摘要（必填）";
        send(h,LOCAL_SUMMARY,EM_SETCUEBANNER,TRUE,(LPARAM)cue.c_str());
        InvalidateRect(GetDlgItem(h,LOCAL_SUMMARY),nullptr,TRUE);
    }
    void changeDraft(HWND h,const Json& next) {
        auto key=std::make_pair(recentOwner()+"|"+path,next.value("branch",""));
        if(key==draftKey)return;
        localView.signOff=false;
        localView.allowEmpty=false;
        stopAmend(h);
        if(!draftKey.first.empty())messages[draftKey]=draft(h);
        draftKey=std::move(key);
        restoreDraft(h,messages[draftKey]);
    }
    Json origin=Json::object();
    Json forkParent() const {return repoLibrary.parent(path,origin.value("repo",""));}
    std::string contributionRepo() const {return repoLibrary.target(path,origin.value("repo",""));}
    std::wstring notice;
    std::string syncBranch() const {
        if(!version.is_object() || origin.value("syncBlocked",false))return {};
        return origin.value("branch",version.value("branch",""));
    }
    int syncAction() const {
        if(localView.merging())return RELOAD;
        if(origin.value("canPublish",false))return PUBLISH_REPO;
        if(!origin.contains("repo"))return RELOAD;
        if(origin.value("syncBlocked",false))return GIT_FETCH;
        if(origin.value("behind",0) && origin.value("ahead",0))return MERGE_ORIGIN;
        if(origin.value("behind",0))return GIT_PULL;
        if(origin.value("ahead",0) || origin.value("publish",false))return GIT_PUSH;
        return GIT_FETCH;
    }
    void suggest(HWND h) {
        auto& list=localView.suggestions;
        list.clear();
        auto branch=version.value("branch","");
        bool github=origin.contains("repo"),onBranch=branchTips.contains(branch);
        auto suggest=[&](int command,int icon,const std::wstring& title,const std::wstring& note,const std::wstring& button){
            list.push_back({EMPTY_ACTION,command,icon,title,note,button});
        };
        if(localView.detached) {
            if(!returnBranch.empty())
                suggest(RETURN_BRANCH,BRANCH_PICK,L"返回 "+wide(returnBranch),L"也可选择其他分支    Ctrl+B",L"返回原分支");
            else suggest(BRANCH_PICK,BRANCH_PICK,L"切换到本地分支",L"分支  ›  切换分支    Ctrl+B",L"选择分支…");
        } else if(hasPausedRebase() && localView.amendSha.empty()) {
            suggest(REBASE_RESUME,BRANCH_PICK,L"继续变基到 "+wide(pausedRebase.value("target","")),
                L"上次暂停于第 "+displayCount(pausedRebase.value("position",0))+L" 个提交，共 "+
                displayCount(pausedRebase.value("total",0))+L" 个",L"继续变基…");
        } else if(localView.stashes.size()>1)
            suggest(STASH_CHOOSE,REPOSITORY,L"此分支有 "+displayCount(localView.stashes.size())+L" 条搁置记录",
                L"按文件名或搁置 ID 查找    Ctrl+Alt+H",L"选择搁置记录");
        else if(!localView.stashes.empty())
            suggest(STASH_VIEW,REPOSITORY,L"查看此分支上搁置的更改",L"视图  ›  查看已搁置的更改    Ctrl+H",L"查看搁置");
        else if(onBranch && origin.value("syncBlocked",false))
            suggest(GIT_FETCH,RELOAD,L"请检查跟踪分支设置",L"仅支持标准 origin 映射。仍可抓取远程提交。",L"抓取 origin");
        else if(onBranch && syncAction()==MERGE_ORIGIN)
            suggest(MERGE_ORIGIN,BRANCH_PICK,L"本地和远程分支各有新提交",L"先预览差异和冲突，再决定是否合并。",L"预览合并");
        else if(onBranch && syncAction()==PUBLISH_REPO)
            suggest(PUBLISH_REPO,PUBLISH_REPO,L"将仓库发布到 GitHub",L"仓库  ›  发布仓库    Ctrl+P",L"发布仓库…");
        else if(onBranch && syncAction()==GIT_PUSH)
            suggest(GIT_PUSH,GIT_PUSH,origin.value("publish",false)?L"将当前分支发布到 GitHub":
                L"推送 "+displayCount(origin.value("ahead",0))+L" 个本地提交",L"仓库  ›  推送当前分支    Ctrl+P",L"推送到 origin…");
        else if(onBranch && syncAction()==GIT_PULL)
            suggest(GIT_PULL,GIT_PULL,L"从 origin 拉取 "+displayCount(origin.value("behind",0))+L" 个新提交",
                L"仓库  ›  快进拉取    Ctrl+Shift+P",L"拉取 origin");
        else if(github && onBranch && !hasCurrentPull() && forkParent().is_object() && origin.value("ahead",-1)==0 && origin.value("behind",-1)==0)
            suggest(PULL_COMPARE,PICKER_PULLS,L"向上游发起拉取请求",wide(contributionRepo())+L"    ·    Ctrl+R",L"在 GitHub 比较");
        else if(github && onBranch && !hasCurrentPull() && syncBranch()!=defaultBranch &&
                (trackingNames.size()>1 || (trackingNames.size()==1 && trackingNames.front()!="origin/"+syncBranch()))) {
            auto url=pullCompareUrl();
            if(preferences.webPullSuggestion && !url.empty())
                suggest(PULL_COMPARE,PICKER_PULLS,L"在 GitHub 上创建拉取请求",L"在浏览器中核对并提交",L"创建拉取请求");
            else suggest(PR_PREVIEW,PICKER_PULLS,L"预览当前分支的拉取请求",L"分支  ›  预览拉取请求    Ctrl+Alt+P",L"预览拉取请求");
            list.back().compareUrl=std::move(url);
        }
        else if(github && onBranch && trackingNames.empty())
            suggest(GIT_FETCH,RELOAD,L"获取 origin 的分支和提交",L"仓库  ›  抓取 origin    Ctrl+Shift+T",L"抓取 origin");
        list.push_back({TOOL_EDITOR,TOOL_EDITOR,TOOL_EDITOR,L"在编辑器中打开仓库",
            L"仓库  ›  在编辑器中打开    Ctrl+Shift+A",externalTools.editorCaption()});
        list.push_back({LOCAL_INFO,LOCAL_INFO,LOCAL_OPEN,L"在资源管理器中查看仓库文件",
            L"仓库  ›  在资源管理器中显示    Ctrl+Shift+F",L"在资源管理器中显示"});
        if(github)list.push_back({EMPTY_WEB,EMPTY_WEB,EMPTY_WEB,L"在浏览器中查看 GitHub 仓库",
            L"仓库  ›  在 GitHub 上查看    Ctrl+Shift+G",L"在 GitHub 上查看"});
        for(auto& row:list)set(h,row.button,row.caption);
    }
    void syncLabel(HWND h) {
        suggest(h);
        if(fetching.visible()){fetching.update(h);return;}
        auto action=syncAction();
        auto ahead=origin.value("ahead",0),behind=origin.value("behind",0);
        localView.syncMenu=action!=RELOAD && origin.contains("repo");
        localView.syncTitle=localView.syncMenu?localView.fetchLabel():L"本地 Git    ·    F5";
        if(action!=RELOAD && origin.contains("branch"))localView.syncTitle=L"origin/"+wide(syncBranch());
        if(action==GIT_FETCH && origin.value("syncBlocked",false))localView.syncTitle=L"请检查跟踪分支设置";
        auto value=action==GIT_FETCH?std::wstring(L"抓取 origin"):action==GIT_PUSH?L"推送 origin":action==GIT_PULL?L"拉取 origin":L"刷新工作区";
        localView.syncIcon=action==PUBLISH_REPO || action==GIT_PUSH || action==GIT_PULL?action:RELOAD;
        if(action==PUBLISH_REPO){localView.syncTitle=L"GitHub.com";value=L"发布仓库";}
        if(action==MERGE_ORIGIN){value=L"预览合并 origin";localView.syncIcon=BRANCH_MERGE;}
        if(action==GIT_PUSH && origin.value("publish",false))value=L"发布分支";
        if(localView.merging())ahead=behind=0;
        if(behind)value+=L"  ↓ "+displayCount(behind);
        if(ahead)value+=L"  ↑ "+displayCount(ahead);
        set(h,RELOAD,value);
        InvalidateRect(GetDlgItem(h,RELOAD),nullptr,FALSE);
    }
    void sync(HWND h,int id,const std::string& reviewedTip={}) {
        if(task.valid() || fetching.job)return;
        GitJob job;
        if(selected>=0)job.account=accounts.at(selected);
        if(id!=GIT_CLONE && job.account.contains("sshRepo")){
            MessageBoxW(h,L"SSH 档案仅用于读取分支。请先切换到 OAuth 或 Token 账号。",L"GitHub HTTPS",MB_ICONINFORMATION);return;
        }
        if(id==GIT_CLONE) {
            job.title=L"克隆";job.query["op"]="clone";
            if(!localMode && selected>=0 && overviewIndex()>=0)job.query["repo"]=history.at(overviewIndex()).at("repo");
            CloneForm form{job};
            if(DialogBoxParamW(app,MAKEINTRESOURCEW(CLONE_DIALOG),h,cloneProc,(LPARAM)&form)!=IDOK)return;
            cloning.begin(h,job,form.profile);return;
        } else {
            if(!localMode || !origin.contains("repo")){set(h,STATUS,L"请配置 GitHub HTTPS 类型的 origin");return;}
            job.path=path;
            job.title=id==GIT_PUSH?L"推送":id==GIT_PULL?L"快进拉取":L"抓取";
            job.query={{"op",id==GIT_PUSH?"push":id==GIT_PULL?"pull":"fetch"},{"repo",origin.at("repo")},{"version",version}};
            if(id==GIT_PULL)job.query["autoLfs"]=preferences.autoLfs;
            if(id==GIT_PULL || id==GIT_PUSH) {
                if(syncBranch().empty()){set(h,STATUS,L"请检查当前分支与 origin 的跟踪设置，仅支持标准映射");return;}
                if(id==GIT_PUSH && selected<0){MessageBoxW(h,L"请先登录有仓库写权限的 GitHub 账号。",L"推送",MB_ICONINFORMATION);return;}
                job.query["originBranch"]=syncBranch();
                if(!reviewedTip.empty())job.query["reviewedTip"]=reviewedTip;
                if((id==GIT_PUSH || origin.contains("branch") || !reviewedTip.empty()) &&
                   DialogBoxParamW(app,MAKEINTRESOURCEW(SYNC_TARGET_DIALOG),h,syncTargetProc,(LPARAM)&job)!=IDOK)return;
                if(id==GIT_PUSH)job.query["confirmedId"]=job.account.value("id","");
            }
        }
        if(id==GIT_FETCH){fetching.begin(h,job);return;}
        fetchNotice.dismiss(h);
        auto rc=DialogBoxParamW(app,MAKEINTRESOURCEW(SYNC_DIALOG),h,syncProc,(LPARAM)&job);
        if(rc!=IDOK){set(h,STATUS,L"无法打开同步窗口");return;}
        if(!job.result.value("ok",false)) {
            auto error=wide(job.result.value("error","传输失败"));
            MessageBoxW(h,error.c_str(),job.title.c_str(),MB_ICONWARNING);
            notice=error;
        } else if(job.result.contains("warning"))notice=wide(job.result.value("warning",""));
        else notice=job.title+L"完成    ·    "+wide(job.query.value("repo",""));
        appendLfsStatus(notice,job.result);
        start(h,localLog?localView.historyRequest():Json{{"op","changes"}},localLog);
    }
    Json version,branches=Json::array(),remoteBranches=Json::array();
    Json branchTips=Json::object(),trackingTips=Json::object(),originBranches=Json::object();
    bool searchAfterHistory=false;
    Json queuedComparison;
    Json tipDates=Json::object(),recentBranches=Json::array();
    std::string displayDefault,returnBranch;
    void returnToBranch(HWND h) {
        if(!localView.detached || returnBranch.empty() || !branchTips.contains(returnBranch))return;
        if(task.valid()) {
            if(operation=="diff")deferred=RETURN_BRANCH;
            return;
        }
        start(h,{{"op","checkout"},{"version",version},{"target",returnBranch},
            {"expectedTip",branchTips.at(returnBranch)},{"followWorktree",true}});
    }
    std::string defaultBranch;
    int staged=0,cursor=0,deferred=0,fileIndex=0;
    #include "history_position.inc"
    #include "section_navigation.inc"
    Json pendingCheckout,pendingMerge,updateSource,trackingNames=Json::array();
    std::string switchOwner,switchPath;
    struct SwitchChoice {
        std::string owner,path;
        prefs::SwitchPolicy policy;
    };
    std::optional<SwitchChoice> pickerSwitch;
    void switchFromPicker(HWND h,Json request) {
        if(!canLeaveAmend(h))return;
        start(h,std::move(request));
        if(!localView.detached && !version.value("head","").empty() &&
           branchTips.contains(version.value("branch","")) && !localView.merging() && localView.amendSha.empty())
            pickerSwitch=SwitchChoice{settingsOwner(),path,gitSettings().switchPolicy};
    }
    INT_PTR chooseSwitch(HWND h) const {
        // Only the original branch-list action can use a saved choice. A
        // resumed checkout after a worktree repair needs a fresh decision.
        if(pickerSwitch) {
            const auto& choice=*pickerSwitch;
            if(!localMode || !pendingPath.empty() || choice.path!=path || choice.owner!=settingsOwner() ||
               version!=pendingCheckout.at("version") || localView.detached || localView.merging() ||
               !localView.amendSha.empty())return IDCANCEL;
            if(choice.policy==gitSettings().switchPolicy) {
                if(choice.policy==prefs::SwitchPolicy::bring)return SWITCH_BRING;
                if(choice.policy==prefs::SwitchPolicy::leave)return SWITCH_LEAVE;
            }
        }
        return DialogBoxParamW(app,MAKEINTRESOURCEW(SWITCH_DIALOG),h,switchProc,(LPARAM)&pendingCheckout);
    }
    void reviewBlockedCheckout(HWND h,const Json& result) {
        auto request=pendingCheckout;
        const auto owner=switchOwner,root=switchPath;
        auto current=[&] {
            return localMode && !task.valid() && pendingPath.empty() && owner==recentOwner() && root==path &&
                request==pendingCheckout && version==request.at("version") &&
                request.value("branchCheckout",Json(nullptr))==checkout;
        };
        if(!current()){controls(h);set(h,STATUS,L"工作区已变化，请重新选择分支");return;}
        bool retry=result.contains("stashRetry") && checkout.is_object() && !localView.merging() &&
            !localView.detached && localView.amendSha.empty() && !fetching.job;
        BlockedFilesDialog form{result,&request,retry};
        set(h,STATUS,L"检出已停止，请核对可能被覆盖的文件");
        auto answer=DialogBoxParamW(app,MAKEINTRESOURCEW(SWITCH_BLOCKED_DIALOG),h,BlockedFilesDialog::proc,(LPARAM)&form);
        if(!current()){controls(h);set(h,STATUS,L"账号或工作区已变化，请重新选择分支");return;}
        if(answer==IDOK && retry && !fetching.job && !localView.merging() && localView.amendSha.empty()) {
            request["strategy"]="leave";
            request["stashRetry"]=result.at("stashRetry");
            start(h,std::move(request));
            return;
        }
        notice=retry?L"已取消切换，本地更改未搁置":wide(result.value("error","切换已停止"));
        if(request.value("removedRegistration",false))notice+=L"    ·    缺失记录可从「仓库」菜单恢复";
        start(h,{{"op","changes"}});
    }
    bool sameUpdateContext() const {
        if(!pendingMerge.contains("defaultUpdate"))return true;
        const auto& source=pendingMerge.at("defaultUpdate");
        return localMode && !task.valid() && pendingPath.empty() && pendingMerge.at("updatePath")==path &&
            pendingMerge.at("updateOwner")==recentOwner() && pendingMerge.at("version")==version &&
            source.at("repo")==origin.value("repo","") && source.value("parent",Json(nullptr))==forkParent() &&
            !localView.merging() && localView.amendSha.empty() && !fetching.job;
    }
    Json pendingReplay,rewriteReceipt,queuedDrop;
    unsigned dropGeneration=0;
    std::string squashAnchor;
    #include "history_range.inc"
    void updateTagTitle(HWND h) {
        auto title=localLog && !localView.commits.multiple() && size_t(cursor)<rows.size()?localView.tagLabel(rows.at(cursor)):std::wstring();
        if(title==localView.tagTitle)return;
        localView.tagTitle=title;
        set(h,LOG_TAGS,title);arrange(h);
    }
    #include "pending_tags.inc"
    std::optional<TagChoice> queuedTag;
    void chooseTag(HWND h,const TagChoice& choice) {
        if(!localMode || !localLog || localView.commits.multiple() || size_t(cursor)>=rows.size() ||
           choice.accountGeneration!=generation || choice.viewRevision!=revision || busy() ||
           rows.at(cursor).at("sha")!=choice.tag.at("sha"))return;
        auto group=localView.byCommit.find(choice.tag.value("sha",""));
        if(group==localView.byCommit.end() || std::find(group->second.begin(),group->second.end(),choice.tag)==group->second.end()) {
            set(h,STATUS,L"标签已变化，请刷新后重新选择");return;
        }
        if(localView.detached && (choice.action==TAG_DELETE || choice.action==TAG_PUSH))return;
        if(choice.action==TAG_DELETE && localView.comparing() && localView.incoming)return;
        if(task.valid() && choice.action!=LOG_COPY_TAGS) {
            queuedTag=choice;deferred=0;return;
        }
        tagAction(h,choice.action,rows.at(cursor),&choice.tag);
    }
    void tagAction(HWND h,int id,const Json& row,const Json* chosen=nullptr) {
        auto sha=row.value("sha","");
        auto group=localView.byCommit.find(sha);
        bool pending=id==TAG_PENDING;
        if(!pending && id!=TAG_CREATE && group==localView.byCommit.end())return;
        if(id==LOG_COPY_TAGS) {
            Reader copy;copy.original=chosen?chosen->value("name",""):joinedTags(group->second);copy.copy(h,L"已复制标签名");return;
        }
        bool publish=id==TAG_PUSH || pending;
        auto opened=generation,view=revision;
        auto reference=checkout;
        GitJob job;
        if(publish) {
            if(!origin.contains("repo") || selected<0 || accounts.at(selected).contains("sshRepo")) {
                set(h,STATUS,L"发布标签需要 GitHub HTTPS 类型的 origin 和已登录的 OAuth 或 Token 账号");return;
            }
            job.account=accounts.at(selected);job.title=L"发布标签";job.path=path;
        }
        TagDialog form{pending?TAG_PUSH:id};
        form.path=path;
        form.request={{"version",version},{"title",pending?"待发布的本地标签":row.value("title","")},{"sha",sha}};
        if(id==TAG_CREATE && !gitAuthor.empty() && !gitEmail.empty())
            form.request["tagger"]={{"name",gitAuthor},{"email",gitEmail}};
        form.route=wide(version.value("branch",""))+L"    ·    "+wide(sha.substr(0,12));
        if(pending) {
            form.tags=Json::array();
            for(const auto& tag:localView.pendingTags)form.tags.push_back(tag);
            if(form.tags.empty())return;
        } else if(chosen)form.tags=Json::array({*chosen});
        else if(id!=TAG_CREATE)form.tags=group->second;
        if(publish) {
            form.route=job.route();
            form.request["repo"]=origin.at("repo");
            form.request["confirmedId"]=job.account.at("id");
        }
        if(DialogBoxParamW(app,MAKEINTRESOURCEW(id==TAG_CREATE?CREATE_TAG_DIALOG:CHOOSE_TAG_DIALOG),
           h,tagProc,(LPARAM)&form)!=IDOK)return;
        if(id==LOG_TAGS) {
            Reader copy;copy.original=form.request.value("name","");copy.copy(h,L"已复制标签名");return;
        }
        if(publish) {
            if(opened!=generation || view!=revision || !localMode || !localLog || job.path!=path ||
               reference!=checkout || form.request.at("version")!=version ||
               form.request.at("repo")!=origin.value("repo","") || form.request.at("confirmedId")!=recentOwner() ||
               (pending && (!canPublishPending() || !localView.pendingTag(form.request)))) {
                set(h,STATUS,L"标签或仓库已变化，请刷新后重新选择");return;
            }
            job.query=std::move(form.request);job.query["op"]="pushTag";
            if(reference.is_object())job.query["tagCheckout"]=reference;
            if(DialogBoxParamW(app,MAKEINTRESOURCEW(SYNC_DIALOG),h,syncProc,(LPARAM)&job)!=IDOK) {
                set(h,STATUS,L"无法打开同步窗口");return;
            }
            if(job.result.value("ok",false)) {
                auto label=job.query.value("name","");
                bool recorded=true;
                if(opened==generation && path==job.path && reference==checkout && job.query.at("repo")==origin.value("repo","") &&
                   localView.pendingTag(job.query))recorded=forgetTagTargets(h,{{label,job.query.at("target")}});
                set(h,STATUS,L"已发布标签  "+wide(label)+L"    ·    "+wide(job.query.value("repo",""))+
                    (recorded?L"":L"    ·    无法清除本地提醒"));
            } else MessageBoxW(h,wide(job.result.value("error","未确认标签发布，请核对远程")).c_str(),L"发布标签",MB_ICONWARNING);
            return;
        }
        form.request["op"]=id==TAG_CREATE?"createTag":"deleteTag";
        start(h,std::move(form.request));
    }
    void compareHistory(HWND h,const std::string& target,bool incoming,bool remote,const std::string& expectedTip={}) {
        if(busy() || !localMode)return;
        Json q={{"op","history"},{"compare",target},{"incoming",incoming},{"compareRemote",remote}};
        if(!expectedTip.empty()) {
            q["expectedCompareHead"]=expectedTip;
            q["head"]=version.at("head");q["branch"]=version.at("branch");
        }
        if(task.valid()){queuedComparison=std::move(q);deferred=COMPARE_ACCEPT;return;}
        start(h,std::move(q));
    }
    #include "rebase.inc"
    void compareAction(HWND h,int id) {
        if(!localView.comparing())return;
        if(task.valid()) {
            if(operation=="diff")deferred=id;
            return;
        }
        if(id==COMPARE_END){compareHistory(h,"",false,false);return;}
        if(id==COMPARE_BEHIND || id==COMPARE_AHEAD) {
            if(localView.incoming!=(id==COMPARE_BEHIND))
                compareHistory(h,localView.compare,id==COMPARE_BEHIND,localView.compareRemote);
            return;
        }
        if(!localView.mergeOffer())return;
        if(id==COMPARE_OPTIONS) {
            auto menu=CreatePopupMenu();
            AppendMenuW(menu,MF_STRING,COMPARE_MERGE,L"预览合并…");
            AppendMenuW(menu,MF_STRING,COMPARE_SQUASH,L"预览压缩合并…");
            AppendMenuW(menu,MF_STRING,COMPARE_REBASE,L"将当前分支变基到此分支…");
            id=popup(h,id,menu);
        }
        if(id==COMPARE_REBASE) {
            if(!localView.amendSha.empty()){set(h,STATUS,L"请先结束修改提交");return;}
            start(h,{{"op","rebasePreview"},{"action","rebase"},{"target",localView.compare},
                {"targetHead",localView.compareHead},{"remote",localView.compareRemote},{"version",version},
                {"author",author},{"email",email}});return;
        }
        if(id!=COMPARE_MERGE && id!=COMPARE_SQUASH)return;
        start(h,{{"op","mergePreview"},{"target",localView.compare},{"targetHead",localView.compareHead},
            {"remote",localView.compareRemote},{"squash",id==COMPARE_SQUASH},
            {"version",version},{"author",author},{"email",email}});
    }
    Json pickTargets() const {
        Json targets=Json::array();
        auto branch=version.value("branch","");
        if(localView.incoming && localView.comparing() && branchTips.contains(branch))
            targets.push_back({{"name",branch},{"tip",version.at("head")}});
        for(const auto& name:branches) {
            auto& label=name.get_ref<const std::string&>();
            if(localView.incoming && !localView.compareRemote && label==localView.compare)continue;
            if(label!=branch && branchTips.contains(label))
                targets.push_back({{"name",label},{"tip",branchTips.at(label)}});
        }
        return targets;
    }
    Json replayRequest(bool pick,const std::set<int>& indices) const {
        if(indices.empty() || *indices.begin()<0 || size_t(*indices.rbegin())>=rows.size())return nullptr;
        auto branch=version.value("branch","");
        const auto& row=rows.at(*indices.rbegin());
        Json q={{"op","replayPreview"},{"action",pick?"pick":"revert"},{"version",version},
            {"title",row.at("title")},{"sha",row.at("sha")},{"parents",row.at("parents")},
            {"author",author},{"email",email}};
        if(indices.size()>1) {
            q["picks"]=Json::array();
            for(auto it=indices.rbegin();it!=indices.rend();++it)q["picks"].push_back(rows.at(*it).at("sha"));
            q["parents"]=row.value("parents",0)>0?1:0; // Batch merges always use the first parent.
            q["title"]="拣选 "+std::to_string(indices.size())+" 个提交";
        }
        if(!pick) {
            q["target"]=branch;q["targetHead"]=version.at("head");
        } else if(localView.incoming) {
            if(!localView.comparing() || !branchTips.contains(branch))return nullptr;
            q["compare"]=localView.compare;q["compareRemote"]=localView.compareRemote;
            q["compareHead"]=localView.compareHead;
        }
        return q;
    }
    void historyAction(HWND h,int id) {
        if(id==LOG_UNDO && fetching.visible()) {
            set(h,STATUS,L"抓取期间无法撤销最近提交，请在抓取完成后核对。");return;
        }
        bool series=localLog && localView.commits.multiple();
        if(series && ((id!=LOG_PICK && id!=LOG_SQUASH && id!=LOG_REORDER) || !localView.amendSha.empty()))return;
        if(id==LOG_REORDER) {
            if(historyDrag.allowed() && !busy() && size_t(cursor)<rows.size())
                historyDrag.begin(h,cursor,true);
            return;
        }
        if(id==LOG_WEB || id==LOG_COPY_WEB) {
            if(localLog && !busy() && size_t(cursor)<rows.size())
                useHistoryLink(h,id,mygh::historyUrl(origin.value("repo",""),rows.at(cursor)));
            return;
        }
        if(localView.detached && (id==LOG_REVERT || id==LOG_PICK || id==LOG_BRANCH || id==TAG_CREATE ||
           id==TAG_DELETE || id==TAG_PUSH))return;
        if(localView.comparing() && localView.incoming &&
           (id==LOG_REVERT || id==LOG_BRANCH || id==TAG_CREATE || id==TAG_DELETE))return;
        if(task.valid()) {
            if(operation=="diff")deferred=id;
            return;
        }
        if(id==LOG_SQUASH || id==LOG_UNDO_REWRITE) {
            if(!localLog || localView.detached || localView.comparing() || !localView.amendSha.empty() ||
               !localView.undo.is_object() || size_t(cursor)>=rows.size())return;
            if(id==LOG_UNDO_REWRITE) {
                if(series || !rewriteReceipt.is_object() || rewriteReceipt.value("rebase",false) || rows.at(cursor).at("sha")!=version.at("head"))return;
                auto q=rewriteReceipt;
                q["version"]=version;q["op"]=q.value("reorder",false)?"undoReorder":"undoSquash";
                if(DialogBoxParamW(app,MAKEINTRESOURCEW(RESET_DIALOG),h,historyMoveProc,(LPARAM)&q)==IDOK) {
                    q["confirmed"]=true;start(h,std::move(q));
                }
                return;
            }
            if(!series)return;
            auto onto=std::exchange(squashAnchor,{});
            if(onto.empty())onto=rows.at(cursor).value("sha","");
            Json selection=Json::array();
            for(int i:localView.commits.rows)selection.push_back(rows.at(i).at("sha"));
            pendingReplay={{"op","squashPreview"},{"version",version},{"action","squash"},{"onto",onto},
                {"selection",std::move(selection)},{"author",author},{"email",email}};
            start(h,pendingReplay);return;
        }
        if(id==LOG_AMEND) {
            if(!localView.amendSha.empty())stopAmend(h);
            else {
                if(!localView.undo.contains("message") || (localLog && (size_t(cursor)>=rows.size() ||
                   rows.at(cursor).at("sha")!=localView.undo.at("sha"))))return;
                localView.allowEmpty=false;
                beforeAmend=draft(h);
                localView.amendSha=localView.undo.value("sha","");
                auto message=localView.undo.value("message","");
                message.erase(std::remove(message.begin(),message.end(),'\r'),message.end());
                auto first=message.find('\n');
                auto body=first==std::string::npos?std::string():message.substr(first+1);
                if(body.starts_with("\n"))body.erase(0,1);
                if(body.ends_with("\n"))body.pop_back();
                originalAmend={wide(message.substr(0,first)),commitText(body),{}};
                restoreDraft(h,originalAmend);
                if(messageChanged(h)) {
                    stopAmend(h);
                    set(h,STATUS,L"无法完整读取提交说明，已保留原草稿");return;
                }
            }
            if(localLog || localView.stash){start(h,{{"op","changes"}});return;}
            commitLabels(h);controls(h);arrange(h);
            SetFocus(GetDlgItem(h,LOCAL_SUMMARY));return;
        }
        if(id==LOG_UNDO) {
            if(!localView.amendSha.empty())return;
            if(!localView.undo.is_object() || (localLog && (size_t(cursor)>=rows.size() ||
               rows.at(cursor).at("sha")!=localView.undo.at("sha"))))return;
            auto q=localView.undo;
            q["op"]="undo";q["version"]=version;
            q["hasDraft"]=!draft(h).empty();
            if(DialogBoxParamW(app,MAKEINTRESOURCEW(UNDO_DIALOG),h,undoProc,(LPARAM)&q)==IDOK)start(h,std::move(q));
            return;
        }
        if(!localLog || size_t(cursor)>=rows.size())return;
        const auto& row=rows.at(series?*localView.commits.rows.rbegin():cursor);
        if((id>=LOG_TAGS && id<=TAG_PUSH) || id==LOG_COPY_TAGS){tagAction(h,id,row);return;}
        if(id==LOG_CHECKOUT) {
            if(localView.comparing() || !localView.amendSha.empty() || row.at("sha")==version.at("head"))return;
            Json q={{"op","checkoutCommit"},{"version",version},{"target",row.at("sha")},{"title",row.at("title")}};
            if(DialogBoxParamW(app,MAKEINTRESOURCEW(RESET_DIALOG),h,historyMoveProc,(LPARAM)&q)==IDOK) {
                q["confirmed"]=true;
                start(h,std::move(q));
            }
            return;
        }
        if(id==LOG_RESET) {
            if(localView.comparing() || !localView.amendSha.empty() || !localView.undo.is_object() ||
               row.at("sha")==version.at("head"))return;
            start(h,{{"op","resetPreview"},{"version",version},{"sha",row.at("sha")}});
            return;
        }
        if(id==LOG_BRANCH){branchFromHistory(h,row);return;}
        bool pick=id==LOG_PICK;
        auto q=replayRequest(pick,series?localView.commits.rows:std::set<int>{cursor});
        if(!q.is_object())return;
        if(pick) {
            q["targets"]=pickTargets();
            if(q.at("targets").empty() && !row.value("parents",0)){set(h,STATUS,L"首次提交没有父提交，请先创建另一个本地分支");return;}
            if(!pickDestination(h,q))return;
        } else if(row.value("parents",0)>1 &&
           DialogBoxParamW(app,MAKEINTRESOURCEW(REVERT_PARENT_DIALOG),h,revertParentProc,(LPARAM)&q)!=IDOK)return;
        q.erase("targets");pendingReplay=q;start(h,std::move(q));
    }
    size_t stashPosition=0;
    Json stashRequest(const char* op,size_t pos) const {
        return {{"op",op},{"version",version},{"stashes",localView.stashes},
                {"stashPosition",pos},{"stash",localView.stashes.at(pos).at("sha")}};
    }
    void showStash(HWND h,size_t pos,int file=0) {
        if(task.valid() || pos>=localView.stashes.size())return;
        bool same=localView.stash && stashPosition==pos;
        auto q=stashRequest("stashPreview",pos);
        q["ignoreWhitespace"]=localView.filters[prefs::stashDiff];q["fileIndex"]=file;
        start(h,std::move(q));
        if(localView.stash) {
            imageReview.replace(h);
            patchView.switchFile(h,same);
            if(!same)send(h,LOG_FILES,LB_SETCURSEL,-1);
            arrange(h);
        }
    }
    long long stashTime=-1;
    void stashLabels(HWND h) const {
        if(stashPosition>=localView.stashes.size())return;
        auto& entry=localView.stashes.at(stashPosition);
        auto count=displayCount(localView.stashes.size());
        set(h,HEADING,L"已搁置的更改");
        set(h,STASH_CHOOSE,L"搁置记录    "+displayCount(stashPosition+1)+L" / "+count);
        set(h,STASH_HINT,!checkout.is_object()?L"无法核对工作树身份，已停用丢弃。":
            rows.empty()?L"恢复后，文件会回到变更列表。":L"请先提交或搁置当前更改，再恢复。");
        set(h,STATUS,wide(version.value("branch",""))+L"    ·    "+relativeTime(Json{{"time",stashTime}})+L"    ·    "+
            wide(entry.value("sha","").substr(0,8))+L"    ·    Ctrl+H 返回变更");
    }
    void displayStash(HWND h,const Json& result,const mygh::DiffContext& context) {
        // A failed preview must never direct a restore or drop at a different
        // record from the files that remain on screen.
        stashPosition=result.at("stashPosition").get<size_t>();
        fileIndex=result.at("fileIndex").get<int>();
        localView.files=result.at("files");
        localView.stash=true;
        changeList.resetMarks();
        send(h,ITEMS,LB_SETCURSEL,-1);
        stashTime=result.value("time",-1LL);
        stashLabels(h);
        send(h,LOG_FILES,LB_RESETCONTENT);
        for(auto& file:localView.files)send(h,LOG_FILES,LB_ADDSTRING,0,(LPARAM)previewName(file).c_str());
        send(h,LOG_FILES,LB_SETCURSEL,fileIndex);
        auto& file=localView.files.at(fileIndex);
        patchView.load(h,result.value("text",""),0,Json::array(),file.value("title",""),false,context);
        controls(h);arrange(h);
        RedrawWindow(h,nullptr,nullptr,RDW_ALLCHILDREN|RDW_INVALIDATE);
    }
    void stashCommand(HWND h,int id) {
        if(localView.merging()){set(h,STATUS,L"请先完成当前 Git 操作");return;}
        if(task.valid()) {
            if(operation=="diff" && (id==STASH_VIEW || id==STASH_SAVE || id==STASH_CHOOSE))deferred=id;
            return;
        }
        if(id==STASH_CHOOSE){chooseStash(h);return;}
        if(id==STASH_SAVE) {
            if(version.value("head","").empty()){set(h,STATUS,L"首次提交后才能搁置更改");return;}
            if(!localLog && rows.empty()){set(h,STATUS,L"没有可搁置的更改");return;}
            auto message=L"将全部更改留在 "+wide(version.value("branch",""))+
                L"？\n\n包括已暂存、未暂存和未跟踪的文件，不包含被忽略的文件。已有搁置记录会保留。";
            if(MessageBoxW(h,message.c_str(),L"搁置全部更改",MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)==IDYES)
                start(h,{{"op","stash"},{"version",version}});
            return;
        }
        if(id==STASH_VIEW) {
            if(localView.stash){start(h,{{"op","changes"}});return;}
            if(localLog){revealStash=true;start(h,{{"op","changes"}});return;}
            if(localView.stashes.empty()){set(h,STATUS,L"当前分支没有 MyGitHub 搁置记录");return;}
            showStash(h,0);return;
        }
        if(!localView.stash || stashPosition>=localView.stashes.size())return;
        if(id==STASH_PREV || id==STASH_NEXT) {
            if(id==STASH_NEXT || stashPosition)showStash(h,id==STASH_NEXT?stashPosition+1:stashPosition-1);
            return;
        }
        bool drop=id==STASH_DROP;
        if(!drop && id!=STASH_RESTORE)return;
        auto request=stashRequest(drop?"dropStash":"restoreStash",stashPosition);
        if(drop && !confirmStashDrop(h))return;
        request["confirmed"]=drop;
        start(h,std::move(request));
    }
    bool revealStash=false;
    static constexpr auto markedHint=L"只有勾选的内容会提交。右键批量勾选或复制路径，按 Esc 返回单文件差异。";
    void updateMarkedHint(HWND h) const {
        if(changeList.multiple())set(h,STATUS,markedHint);
        else if(text(h,STATUS)==markedHint)
            set(h,STATUS,L"已暂存 "+displayCount(staged)+L" 项    ·    "+wide(path));
    }
    void filterChanges(HWND h,bool initial=false) {
        auto& list=changeList;
        int prior=initial?cursor:list.source(int(send(h,ITEMS,LB_GETCURSEL)));
        int top=int(send(h,ITEMS,LB_GETTOPINDEX));
        int oldHidden=list.hidden,oldRelax=list.relaxId,oldCount=list.relaxCount;
        bool wasMultiple=list.multiple();
        if(list.rebuild(h,initial)) {
            auto found=std::find(list.indices.begin(),list.indices.end(),prior);
            if(found==list.indices.end() && !list.indices.empty()) {
                found=list.indices.begin();
                if(initial && list.query.empty() && prior>list.indices.back())found=std::prev(list.indices.end());
            }
            if(found==list.indices.end()) {
                cursor=-1;
                if(!initial) {
                    previewQueued=task.valid();
                    imageReview.replace(h);patchView.load(h,"");
                    set(h,HEADING,L"");
                }
            } else {
                auto position=int(found-list.indices.begin());
                if(!initial && top>0 && prior==*found)send(h,ITEMS,LB_SETTOPINDEX,std::min(position,top));
                send(h,ITEMS,LB_SETCURSEL,position);
                if(!initial && (*found!=prior || wasMultiple))preview(h);
            }
            if(!initial)arrange(h);
        } else if(oldHidden!=list.hidden || oldRelax!=list.relaxId || oldCount!=list.relaxCount)arrange(h);
        else if(list.emptyResult())InvalidateRect(h,nullptr,TRUE);
        if(wasMultiple)updateMarkedHint(h);
        controls(h);
    }
    void filterCommand(HWND h,int id,int notification=0) {
        auto& list=changeList;
        if(!localMode || localLog || localView.stash || busy() || list.settingText)return;
        if(id==CF_QUERY) {
            if(notification!=EN_CHANGE || !list.open)return;
            list.query=ChangeList::fold(text(h,CF_QUERY));
        } else {
            if(id==CF_OPTIONS) {
                if(filterPanel.toggle(h))return;
                id=popup(h,id,list.menu());
                if(!id || !localMode || localLog || busy() || localView.stash)return;
            }
            if(id==CF_RELAX) {
                if(!list.open || !list.emptyResult() || !list.relaxId || !IsWindowVisible(GetDlgItem(h,id)))return;
                id=list.relaxId;
            }
            if(id==CF_PATH_CLEAR) {
                if(!list.open || list.query.empty())return;
                list.clearPath(h);
            } else if(id==CF_TOGGLE_BAR) {
                list.open=!list.open;
                if(!list.open)list.clear(h);
            } else if(id==CF_CLEAR || id==CF_RESET || id==CF_REVIEW) {
                list.clear(h);list.open=true;
                if(id==CF_REVIEW)list.inclusion=CF_INCLUDED;
            } else if(id>=CF_INCLUDED && id<=CF_WORKTREE) {
                list.open=true;list.choose(id);
            } else return;
        }
        filterChanges(h);
        if(id!=CF_QUERY) {
            arrange(h);
            SetFocus(GetDlgItem(h,list.open && id!=CF_REVIEW?CF_QUERY:ITEMS));
        }
    }
    void markFiles(HWND h,int focus,std::set<int> positions,int anchor) {
        auto& list=changeList;
        if(busy() || localLog || localView.stash || list.source(focus)<0)return;
        if(positions.size()<2)positions.clear();
        list.marked=std::move(positions);list.anchor=anchor;
        send(h,ITEMS,LB_SETCURSEL,focus);
        if(list.multiple()) {
            cursor=list.source(focus);
            previewQueued=false;
            imageReview.replace(h);patchView.load(h,"");
            set(h,HEADING,L"");
        } else preview(h);
        updateMarkedHint(h);controls(h);arrange(h);
        InvalidateRect(GetDlgItem(h,ITEMS),nullptr,FALSE);
        InvalidateRect(h,nullptr,TRUE);
    }
    void chooseMarked(HWND h,int action) {
        if(!localMode || localLog || localView.stash || busy() || !changeList.multiple())return;
        for(int position:changeList.marked) {
            auto& row=rows.at(changeList.source(position));
            if(!localView.selectable(row))continue;
            auto path=row.value("path","");
            localView.choices[path]=action==LOCAL_TOGGLE?!localView.chosen(row):action==FILE_INCLUDE;
            localView.parts.erase(path);
        }
        updateSelection(h);
    }
    void ignoreEdited(bool stagedIgnore) {
        // Keep a staged selection, but don't expand a draft to include new rules.
        if(!stagedIgnore) {
            localView.choices[".gitignore"]=false;
            localView.parts.erase(".gitignore");
        }
        localView.toStage.erase(".gitignore");
    }
    void updateSelection(HWND h,int toggle=-1,bool initial=false) {
        auto& view=localView;
        bool all=!changeList.all();
        view.selection=0;view.mixed=false;
        size_t single=rows.size();
        for(size_t i=0;i<rows.size();++i) {
            auto& row=rows.at(i);
            if(!view.selectable(row))continue;
            auto name=row.value("path","");
            auto [item,inserted]=view.choices.try_emplace(name,staged==0 || row.value("staged",false));
            auto part=view.parts.find(name);
            if((toggle==-2 && changeList.visible(i)) || toggle==int(i)) {
                // Space on a mixed checkbox clears the selected lines. It
                // must never silently expand a partial commit to a full one.
                item->second=toggle==-2?all:!item->second;
                if(part!=view.parts.end()){view.parts.erase(part);part=view.parts.end();}
            }
            row.erase("pickedLines");row.erase("lineTotal");
            if(part!=view.parts.end()) {
                if(part->second.staged!=row.value("staged",false)) {
                    item->second=false;view.parts.erase(part);
                } else {
                    item->second=true;view.mixed=true;
                    row["pickedLines"]=part->second.keys.size();row["lineTotal"]=part->second.total;
                }
            }
            row["included"]=item->second;
            if(item->second){++view.selection;single=i;}
        }
        if(toggle!=-1 && !task.valid() && !view.stash && size_t(cursor)<rows.size() &&
           (toggle==-2 || toggle==cursor) && view.selectable(rows.at(cursor))) {
            patchView.restore(view.chosen(rows.at(cursor)));
            showLineCount(h);
        }
        suggestion=view.selection==1?fileSummary(rows.at(single)):L"";
        commitLabels(h);
        filterChanges(h,initial);
    }
    void showLineCount(HWND h) {
        if(localLog || localView.stash || size_t(cursor)>=rows.size() || !patchView.total)return;
        refreshDiffHeader(h);
        InvalidateRect(GetDlgItem(h,PATCH_VIEW),nullptr,FALSE);
    }
    bool canPickLines() const {
        return localMode && !localLog && !localView.stash && !localView.merging() && !task.valid() && patchView.total && size_t(cursor)<rows.size();
    }
    bool stagePickedLines() const {
        return canPickLines() && (patchView.partial() ||
            (patchView.checked && !localView.selectable(rows.at(cursor))));
    }
    void linesChanged(HWND h) {
        if(!canPickLines())return;
        const auto& row=rows.at(cursor);
        if(localView.selectable(row)) {
            auto path=row.value("path","");
            localView.choices[path]=patchView.checked!=0;
            if(patchView.partial())localView.parts[path]={patchView.preview,patchView.picked(),patchView.total,row.value("staged",false)};
            else localView.parts.erase(path);
            updateSelection(h);
            set(h,STATUS,L"蓝色行号将纳入提交    ·    拖动选择多行，空格切换当前行");
        } else {
            auto path=row.value("path","");
            if(patchView.checked)localView.toStage[path]={patchView.preview,patchView.picked(),patchView.total,false};
            else localView.toStage.erase(path);
            controls(h);
            set(h,STATUS,L"此文件已有暂存内容，请先暂存选中的工作区行，再核对暂存版本");
        }
        showLineCount(h);
    }
    // Prefetch independently of file previews. A navigation invalidates the
    // result even when two repositories happen to have identical branch tips.
    Json nextPage;
    bool historyPageFailed=false;
    unsigned pageGeneration=0;
    std::future<Json> older;
    void loadOlder(HWND h,bool manual) {
        if(!localMode || !localLog || busy() || older.valid() || !nextPage.is_object())return;
        if(!manual) {
            RECT client{};GetClientRect(GetDlgItem(h,ITEMS),&client);
            auto first=send(h,ITEMS,LB_GETTOPINDEX),height=send(h,ITEMS,LB_GETITEMHEIGHT);
            if(first<0 || height<=0 || size_t(first+client.bottom/height+6)<rows.size())return;
        }
        auto q=localView.historyRequest();q["page"]=nextPage;
        pageGeneration=generation;
        older=std::async(std::launch::async,[folder=path,request=std::move(q)]{
            return mygh::local(folder,request);
        });
        set(h,LOG_MORE,L"正在加载…");enabled(h,LOG_MORE,false);
    }
    void comparisonLabels(HWND h) const {
        set(h,COMPARE_BEHIND,L"落后 ("+displayCount(localView.behind)+L")");
        set(h,COMPARE_AHEAD,L"领先 ("+displayCount(localView.ahead)+L")");
    }
    void compareStatus(HWND h) const {
        auto total=localView.incoming?localView.behind:localView.ahead;
        auto count=localView.more?displayCount(rows.size())+L" / "+displayCount(total):displayCount(total);
        set(h,STATUS,wide(localView.incoming?localView.compare:version.value("branch",""))+L" 独有的提交    ·    "+count);
    }
    void pollOlder(HWND h) {
        if(!older.valid() || older.wait_for(0s)!=std::future_status::ready)return;
        auto result=older.get();
        set(h,LOG_MORE,L"加载更早的提交");enabled(h,LOG_MORE,true);
        if(!localMode || !localLog || generation!=pageGeneration || busy())return;
        if(!result.value("ok",false)) {
            set(h,STATUS,wide(result.value("error","无法加载更早的提交")));
            historyPageFailed=true;nextPage=nullptr;localView.more=false;arrange(h);return;
        }
        // WM_SETREDRAW(TRUE) also makes a hidden list visible, including
        // when a page arrives behind the inline comparison search.
        bool redraw=!localView.choosing;
        if(redraw)send(h,ITEMS,WM_SETREDRAW,FALSE);
        for(auto& item:result.at("rows")) {
            rows.push_back(std::move(item));
            send(h,ITEMS,LB_ADDSTRING,0,(LPARAM)historySubject(rows.back()).c_str());
        }
        if(redraw)send(h,ITEMS,WM_SETREDRAW,TRUE);
        InvalidateRect(GetDlgItem(h,ITEMS),nullptr,TRUE);
        nextPage=std::move(result.at("page"));
        localView.more=nextPage.is_object();
        if(localView.compare.empty())set(h,STATUS,L"已加载 "+displayCount(rows.size())+L" 次提交    ·    "+wide(path));
        else compareStatus(h);
        if(!localView.more)arrange(h);
    }
    bool previewQueued=false;
    std::future<LocalResult> task;
    bool busy() const {return task.valid() && operation!="diff";}
    CommitButton::State commitState(HWND h) const {
        using State=CommitButton::State;
        if(!localMode || localLog || localView.stash)return State::Inactive;
        if(task.valid()) {
            if(operation=="commit")return State::Writing;
            if(operation=="amend")return State::Amending;
            if(operation=="finishMerge")return State::Merging;
            return operation=="diff"?State::Reading:State::Working;
        }
        if(localView.merging())return localView.canContinue()?State::Ready:State::External;
        if(localView.detached)return State::Ready;
        if(trimCommitField(summary(h)).empty())return State::Summary;
        if(localView.selection || emptyCommit())return State::Ready;
        if(!localView.amendSha.empty())return messageChanged(h) || localView.signOff?State::Ready:State::Unchanged;
        if(rows.empty())return State::Empty;
        if(changeList.eligible)return State::Files;
        return changeList.active()?State::Filtered:State::Unselectable;
    }
    void stageControls(HWND h) {
        if(patchView.lineDrag.active()) {
            enabled(h,LOCAL_HUNK,false);
            enabled(h,LOCAL_STAGE,false);
            set(h,LOCAL_HUNK,L"松开确认选择");
            return;
        }
        bool ready=!busy();
        bool canApply=!localLog && !localView.stash && !changeList.multiple() && !task.valid() && !patchView.headers.empty() && patchView.selected(h)>=0;
        bool some=stagePickedLines();
        enabled(h,LOCAL_HUNK,!localView.merging() && !localView.detached && !localView.ignoreWhitespace() && (canApply || some));
        if(!localLog && size_t(cursor)<rows.size()) {
            auto action=rows.at(cursor).value("staged",false)?L"取消暂存块":L"暂存此块";
            if(some)set(h,LOCAL_HUNK,(rows.at(cursor).value("staged",false)?L"取消暂存 ":L"暂存 ")+
                displayCount(patchView.checked)+L" 行");
            else set(h,LOCAL_HUNK,canApply?std::wstring(action)+L"  "+displayCount(patchView.selected(h)+1)+L"/"+
                displayCount(patchView.headers.size()):action);
        }
        enabled(h,LOCAL_STAGE,(localView.merging()?(localView.canContinue() && size_t(cursor)<rows.size() &&
            rows.at(cursor).value("conflict",false)):!localView.detached) && ready && !localView.stash && !changeList.multiple() && size_t(cursor)<rows.size() && !rows.at(cursor).value("moduleOnly",false) && !localLog && !task.valid());
    }
    void controls(HWND h) {
        bool ready=!busy();
        for(int id:{LOCAL_CHANGES,LOCAL_HISTORY,LOCAL_SUMMARY,LOCAL_BODY,REPOSITORY,ACCOUNTS,RELOAD,SYNC_MORE,LOCAL_OPEN,CREATE_REPO})
            enabled(h,id,ready);
        if(fetching.visible())fetching.controls(h);
        if(fetchNotice.visible())for(int id:{FETCH_ACTION,FETCH_HELP})enabled(h,id,!task.valid());
        if(historyNotice.visible())enabled(h,HISTORY_UNDO,!task.valid() && historyNotice.canUndo(historyNotice.action));
        enabled(h,BRANCH_PICK,ready);enabled(h,BRANCH_BADGE,ready);enabled(h,WORKTREE_PICK,ready);
        branchProgress.focus(h);
        if(localView.detached)for(int id:{LOCAL_SUMMARY,LOCAL_BODY})enabled(h,id,false);
        for(int id:{EMPTY_ACTION,EMPTY_PR_MORE,TOOL_EDITOR,TOOL_SETTINGS,LOCAL_INFO,EMPTY_WEB})enabled(h,id,ready);
        enabled(h,ITEMS,ready);
        for(int id:{LOG_INCLUDED,LOG_EXCLUDED})enabled(h,id,!task.valid());
        enabled(h,LOG_FILES,ready);enabled(h,LOG_FILL,ready);enabled(h,DIFF_COPY,ready);
        enabled(h,LOG_JUMP,ready && localLog && !rows.empty());
        enabled(h,FILE_JUMP,ready && !localView.files.empty());
        enabled(h,MERGE_OVERVIEW,ready && localView.canContinue());
        enabled(h,CONFLICT_REVIEW,ready && conflictNotice.active());
        enabled(h,STASH_VIEW,ready && !localView.merging());
        enabled(h,STASH_CHOOSE,ready && !localView.merging() && !localLog && !localView.stashes.empty());
        enabled(h,STASH_RESTORE,ready && rows.empty());
        enabled(h,STASH_DROP,ready && checkout.is_object());
        enabled(h,STASH_PREV,ready && stashPosition>0);
        enabled(h,STASH_NEXT,ready && stashPosition+1<localView.stashes.size());
        enabled(h,DIFF_OPTIONS,!task.valid());enabled(h,DIFF_REVEAL,!task.valid());
        stageControls(h);
        enabled(h,PICK_ALL,ready && !localLog && !localView.stash && changeList.eligible);
        for(int id:{CF_QUERY,CF_OPTIONS,CF_TOGGLE_BAR,CF_REVIEW,CF_RESET})enabled(h,id,ready);
        enabled(h,CF_PATH_CLEAR,ready && !changeList.query.empty());
        enabled(h,CF_RELAX,ready && changeList.emptyResult() && changeList.relaxId);
        enabled(h,LOG_COPY,ready && localLog && !rows.empty());
        enabled(h,LOG_ACTIONS,ready && localLog && !rows.empty());
        enabled(h,LOG_PEOPLE,ready && localLog && !rows.empty());
        enabled(h,LOG_TAGS,ready && localLog && !localView.tagTitle.empty());
        enabled(h,LOG_RECENT,ready && localView.undo.is_object());
        enabled(h,LOG_UNDO,ready && !fetching.visible() && localView.undo.is_object() && localView.amendSha.empty());
        enabled(h,LOG_AMEND,ready && localView.undo.contains("message"));
        enabled(h,COMPARE_QUERY,ready && localView.canCompare);
        enabled(h,PICKER_LIST,ready);
        for(int id:{COMPARE_END,COMPARE_BEHIND,COMPARE_AHEAD,COMPARE_MERGE,COMPARE_OPTIONS})enabled(h,id,ready);
        enabled(h,COMMIT_IDENTITY,ready && !localLog);
        for(int id:{CREDIT_EDIT,COMMIT_OPTIONS})
            enabled(h,id,!localView.detached && ready && !localLog && !localView.stash && !localView.merging());
        commitButton.update(h,commitState(h));
    }
    std::string recentTarget;
    void start(HWND h,Json request,bool resumeHistory=false) {
        recentTarget.clear();
        pendingHistory.reset();
        if(resumeHistory) {
            pendingHistory=localLog?historyPosition(h):savedHistory;
            if(pendingHistory && pendingHistory->matches(path,version,request))pendingHistory->extend(request);
            else pendingHistory.reset();
        }
        if(!pendingPath.empty() && (pendingPath!=path || accountChange)) {
            retireFetch(h);
            forgetHistory(h);
        }
        operation=request.at("op").get<std::string>();
        bool conflict=operation=="mergeFilePreview" || operation=="resolveMergeFile" ||
                      (operation=="diff" && request.value("conflict",false));
        if(conflict && localView.externalSequence() && localView.canContinue() &&
           !request.contains("rebaseState") && !request.contains("pickState"))
            request[localView.stepKey()]=localView.externalStep();
        if(operation!="diff"){patchView.transition.finish(h);++revision;historyDrag.cancel(h);queuedDrop=nullptr;queuedTag.reset();}
        if(operation!="diff")dismissCompareSearch(h);
        if(operation=="history" || operation=="changes")request["branchActivity"]=true;
        if(checkout.is_object() && pendingPath.empty()) {
            if(historyNotice.pending && (operation=="history" || operation=="changes"))request["restoreCheckout"]=checkout;
            if(((conflict || operation=="checkout" || operation=="checkoutCommit" || operation=="stashPreview" || operation=="restoreStash" ||
                 operation=="dropStash") && !request.contains("branchCheckout")) ||
               operation=="mergePreview" || operation=="merge" || operation=="finishMerge" ||
               operation=="rebasePreview" || operation=="rebase" || operation=="undoRebase")
                request["branchCheckout"]=checkout;
        }
        if(operation=="mergeFilePreview")pendingConflict=ConflictPreview{recentOwner(),path,checkout,localView.mergeState,request};
        else pendingConflict.reset();
        if(operation=="changes")request["fileTimes"]=true;
        if(operation=="history") {
            request["attribution"]=true;
            if(checkout.is_object() && repoLibrary.pendingTagRecords.contains(path))request["rememberCheckout"]=true;
        }
        if(operation=="history" && request.value("incoming",false))request["mergeStatus"]=true;
        if(operation=="rebase")finishingRebase=request.contains("draftRevision")?
            Json{{"revision",request.at("draftRevision")},{"scope",request.at("draftScope")}}:Json(nullptr);
        pickerSwitch.reset();
        if(operation=="checkout" || operation=="checkoutCommit") {
            pendingCheckout=request;switchOwner=recentOwner();switchPath=path;
        }
        if(operation=="mergePreview")pendingMerge=request;
        if(request.contains("defaultUpdate"))set(h,STATUS,operation=="mergePreview"?
            L"正在核对默认分支与合并结果…":L"正在更新当前本地分支…");
        else if(operation=="lfsPreview")set(h,STATUS,L"正在核对 LFS 原件和本地缓存…");
        else if(operation=="checkoutLfsPreview")set(h,STATUS,L"正在查找工作区指针和本机 LFS 缓存…");
        else if(operation=="checkoutLfs")set(h,STATUS,L"正在校验并检出 LFS 原件…");
        else if(operation=="stageLfs")set(h,STATUS,L"正在校验原件并暂存 LFS 指针…");
        else if(operation=="deleteBranchPreview")set(h,STATUS,L"正在核对工作树与未合入的提交…");
        else if(operation=="abortMerge")set(h,STATUS,L"正在备份文件并中止合并…");
        else if(operation=="resolveMergeFile")set(h,STATUS,L"正在核对工作区并暂存解决结果…");
        else if(operation=="commit")set(h,STATUS,L"正在创建本地提交…");
        else if(operation=="amend")set(h,STATUS,L"正在修改最近提交…");
        else if(operation=="finishMerge")set(h,STATUS,L"正在创建合并提交…");
        else if(operation=="rebasePreview") {
            pendingReplay=request;set(h,STATUS,L"正在检查变基范围并预览重放结果…");
        } else if(operation=="rebase" || operation=="undoRebase")set(h,STATUS,L"正在更新当前分支和工作区…");
        else if(operation=="undoPick")set(h,STATUS,L"正在核对拣选记录并撤销…");
        else if(request.contains("picks"))set(h,STATUS,(operation=="replay"?L"正在拣选 ":L"正在预览 ")+
            displayCount(request.at("picks").size())+L" 个提交…");
        else if(operation=="squashPreview")set(h,STATUS,L"正在核对提交范围并预览压缩…");
        else if(operation=="reorderPreview")set(h,STATUS,L"正在核对提交并预览新顺序…");
        else if(operation=="squash" || operation=="undoSquash" || operation=="reorder" || operation=="undoReorder")
            set(h,STATUS,L"正在更新本地提交历史…");
        else if(operation=="resetPreview")set(h,STATUS,L"正在核对重置范围、标签和远程跟踪分支…");
        else if(operation=="changeFiles")set(h,STATUS,request.value("restore",false)?L"正在恢复文件和暂存内容…":L"正在保存恢复记录并丢弃变更…");
        else if(operation!="diff")set(h,STATUS,operation=="stash"?L"正在搁置全部更改…":operation=="restoreStash"?
            L"正在恢复搁置记录…":L"正在读取本地仓库…");
        if(!pendingPath.empty() && !restoring && (operation=="changes" || operation=="history"))
            request["rememberCheckout"]=true;
        auto progress=branchProgress.begin(h,request);
        task=readLocalAsync(pendingPath.empty()?path:pendingPath,std::move(request),std::nullopt,std::move(progress));
        controls(h);
    }
    void preview(HWND h) {
        if(busy()){previewQueued=true;return;}
        int i=changeList.source(int(send(h,ITEMS,LB_GETCURSEL)));
        if(i<0 || size_t(i)>=rows.size()){controls(h);return;}
        cursor=i;
        auto q=rows.at(i);
        if(imageReview.ready()){imageReview.replace(h);arrange(h);}
        if(localLog && !localView.commits.contiguous())patchView.load(h,"");
        else patchView.switchFile(h,!localLog || !localView.files.empty());
        if(IsWindowVisible(GetDlgItem(h,DIFF_NOTICE)) || IsWindowVisible(GetDlgItem(h,DIFF_CHECKOUT)))arrange(h);
        if(localLog) {
            if(localView.commits.multiple()) {
                q=rows.at(*localView.commits.rows.begin());
                q["rangeMembers"]=true;
                q["range"]=Json::array();
                for(int index:localView.commits.rows)q["range"].push_back(rows.at(index).at("sha"));
            } else set(h,HEADING,historySubject(q));
        } else refreshDiffHeader(h);
        set(h,LOCAL_STAGE,localView.merging()?L"解决冲突…":q.value("staged",false)?L"取消暂存":q.value("lfsRaw",false)?L"暂存 LFS…":q.value("gitlink",false)?L"暂存引用":L"暂存文件");
        if(localView.merging()) {
            if(q.value("conflict",false)) {
                q["version"]=version;q["mergeHead"]=localView.mergeState.value("head","");
            }
            arrange(h);
        }
        if(localLog) {
            auto& summary=localView.summary;
            bool changed=summary.sha!=q.at("sha").get_ref<const std::string&>();
            if(changed) {
                summary={};
                summary.sha=q.at("sha").get<std::string>();
                summary.people=q.value("people",Json::array());
                summary.author=creditCaption(q);
                summary.title=historySubject(q);
                set(h,LOG_PEOPLE,L"查看提交署名    "+summary.author);
                InvalidateRect(GetDlgItem(h,LOG_PEOPLE),nullptr,FALSE);
                commitLinks.display(h,L"");
                set(h,LOG_COPY,L"复制提交 ID "+wide(summary.sha.substr(0,8)));
            }
            if(localView.commits.multiple()) {
                if(!summary.calculated)rangeSummary(h);
            } else summary.when=historyTime(q);
            summary.file=nullptr;
            updateTagTitle(h);
            if(changed)arrange(h);
            else refreshDiffHeader(h);
            InvalidateRect(h,nullptr,FALSE);
            q["includeTotals"]=!summary.calculated;
            q["fileIndex"]=fileIndex;
        }
        // Keep the title and copy target on the latest selection while a worker finishes.
        if(task.valid()){previewQueued=true;controls(h);return;}
        if(localLog && !localView.commits.contiguous()){controls(h);return;}
        q["op"]="diff";q["ignoreWhitespace"]=localView.ignoreWhitespace();
        start(h,std::move(q));
    }
    void updateSyncStatus(HWND h,const Json& result) {
        if(result.contains("branches")) {
            localView.worktrees=result.value("worktrees",Json::array());
            trackingNames=result.at("trackingNames");
            trackingTips=result.value("trackingTips",Json::object());
            originBranches=result.value("originBranches",Json::object());
            remoteBranches=result.at("remoteBranches");
            branches=result.at("branches");
            branchTips=result.at("branchTips");defaultBranch=result.value("defaultBranch","");
            tipDates=result.value("tipDates",Json::object());recentBranches=result.value("recentBranches",Json::array());
            displayDefault=result.value("displayDefault","");
            updateSource=result.value("updateSource",Json(nullptr));
        }
        origin=result.value("origin",Json::object());
        if(fetching.visible() && !fetching.current())retireFetch(h);
        if(fetchNotice.visible() && !fetchNotice.current())fetchNotice.clear(h);
        localView.lastFetched=result.value("lastFetched",0LL);
        localView.undo=result.at("undo");
        historyNotice.sync(h);
        if(!localView.undo.contains("message") || localView.undo.value("sha","")!=localView.amendSha)stopAmend(h);
        localView.canCompare=!version.value("head","").empty() && (!trackingNames.empty() ||
            branches.size()>(branchTips.contains(version.value("branch",""))?1u:0u));
        send(h,COMPARE_QUERY,EM_SETCUEBANNER,TRUE,(LPARAM)(localView.canCompare?L"选择要比较的分支…":L"没有可比较的分支"));
    }
    void render(HWND h,const Json& result,bool log,const std::optional<HistoryPosition>& position={},bool preserveChoices=false) {
        viewKey=snapshotKey(result);
        fileTimes=result.value("fileTimes",Json::object());
        bool retainedCommit=false;
        int top=0;
        if(!localMode)remember(h);
        if(!log && version.is_object() && version.value("branch","")!=result.at("version").value("branch",""))
            changeList.clear(h);
        imageReview.replace(h);
        patchView.load(h,"");
        filterPanel.close(false);diffPanel.close(false);
        localMode=true;localLog=log;localView.stash=false;localView.commits={};
        auto pending=result.value("mergeState",Json(nullptr));
        if(localView.mergeState!=pending) {
            changeList.clear(h);changeList.open=false;localView.clearChoices();cursor=0;
        }
        localView.mergeState=std::move(pending);
        changeList.resetMarks();
        historyPageFailed=false;
        nextPage=result.value("page",Json(nullptr));
        localView.more=nextPage.is_object();
        localView.expanded=false;
        localView.tagTitle.clear();localView.byCommit.clear();localView.tagNames.clear();localView.pendingTags=Json::object();
        if(log) {
            // Only change the selected direction after the worker returned its matching rows.
            if(localView.compare!=result.value("compare","") ||
               localView.incoming!=result.value("incoming",false) || localView.compareRemote!=result.value("compareRemote",false))cursor=0;
            localView.compare=result.value("compare","");
            localView.compareHead=result.value("compareHead","");
            localView.mergeStatus=result.value("mergeStatus","");
            localView.incoming=result.value("incoming",false);
            localView.compareRemote=result.value("compareRemote",false);
            localView.ahead=result.value("ahead",size_t{});
            localView.behind=result.value("behind",size_t{});
            for(const auto& tag:result.at("tags"))localView.addTag(tag);
            displayedHistory=localView.historyRequest();
            savedHistory.reset();
            if(position) {
                cursor=0;
                if(position->matches(path,result.at("version"),displayedHistory))
                    retainedCommit=position->restore(result.at("rows"),cursor,top);
                if(retainedCommit) {
                    localView.expanded=position->expanded;
                    fileIndex=position->file;
                    localView.commits.anchor=cursor;
                }
            }
        } else if(savedHistory && !savedHistory->matches(path,result.at("version"),localView.historyRequest())) {
            savedHistory.reset();
        }
        commitLinks.display(h,L"");
        reset(h);
        if(!retainedCommit)fileIndex=0;
        localView.files=Json::array();localView.summary={};
        send(h,LOG_FILES,LB_RESETCONTENT);
        auto expectedEmpty=std::exchange(emptyCommitHead,{});
        if(version!=result.at("version")) {
            localView.toStage.clear();
            if(version.is_object() && version.at("head")==result.at("version").at("head") &&
               version.at("branch")==result.at("version").at("branch")) {
                if(!preserveChoices)localView.choices.clear();
            } else if(expectedEmpty.empty() || result.at("version").at("head")!=expectedEmpty ||
                      version.at("branch")!=result.at("version").at("branch") ||
                      version.at("index")!=result.at("version").at("index")) {
                localView.clearChoices();
                localView.allowEmpty=false;
            }
        }
        version=result.at("version");
        conflictNotice.sync(h,version);
        if(rewriteReceipt.is_object() && (rewriteReceipt.at("path")!=path || rewriteReceipt.at("branch")!=version.at("branch") ||
           rewriteReceipt.at("commit")!=version.at("head")))rewriteReceipt=nullptr;
        localView.detached=version.value("detached",false);
        checkPausedRebase();
        returnBranch=result.value("returnBranch","");
        updateSyncStatus(h,result);
        if(log && checkout.is_object() && result.value("checkoutReference",Json(nullptr))==checkout)
            restorePendingTags(h,result.at("tags"));
        changeDraft(h,version);
        send(h,HEADING,WM_SETFONT,(WPARAM)uiFonts(h).compactBold,TRUE);
        if(!log) {
            localView.stashes=localView.merging()?Json::array():result.at("stashes");
            set(h,STASH_VIEW,L"已搁置的更改    "+displayCount(localView.stashes.size()));
            staged=result.value("staged",0);
        }
        gitAuthor=result.value("author","");gitEmail=result.value("email","");
        signingPolicy=result.value("signingPolicy",Json::object());
        rows=result.at("rows");
        applyIdentity(h);
        if(!log)updateSelection(h,-1,true);
        auto folder=wide(path);
        auto title=repositoryTitle(path);
        if(localView.worktrees.size()>1 && localView.worktrees.front().value("main",false) && !repoLibrary.aliases.contains(path))
            title=repositoryTitle(localView.worktrees.front().value("path",""));
        set(h,REPOSITORY,title);
        set(h,WORKTREE_PICK,folderName(path));
        set(h,BRANCH_PICK,wide(localView.externalSequence() && localView.canContinue()?
            localView.externalStep().value("branch",""):
            localView.detached?version.value("head","").substr(0,8):version.value("branch","")));
        syncLabel(h);
        set(h,ACCOUNTS,selected<0?L"登录与设置":wide(display(accounts.at(selected))));
        set(h,LOCAL_CHANGES,L"变更  "+displayCount(log?changeCount:rows.size()));
        if(!log)changeCount=rows.size();
        commitLabels(h);
        set(h,COMPARE_QUERY,log?wide(localView.compare):L"");
        if(localView.comparing()) {
            comparisonLabels(h);
            set(h,COMPARE_MERGE,L"合并到 "+wide(version.value("branch",""))+L"…");
        }
        set(h,STATUS,(log?L"最近 "+displayCount(rows.size())+L" 次提交":L"已暂存 "+displayCount(staged)+L" 项")+L"    ·    "+folder);
        if(localView.merging())set(h,STATUS,wide(localView.mergeState.value("blocked",
            "合并到 "+version.value("branch","")+"    ·    已暂存 "+std::to_string(staged)+" 项    ·    未暂存的修改将保留")));
        if(localView.externalSequence() && localView.canContinue()) {
            const auto& step=localView.externalStep();
            set(h,STATUS,localView.operationProgress()+L"    ·    "+wide(step.value("source","").substr(0,8))+
                L"    "+wide(step.value("title","")));
        }
        if(localView.comparing())compareStatus(h);
        if(log)for(const auto& row:rows)send(h,ITEMS,LB_ADDSTRING,0,(LPARAM)historySubject(row).c_str());
        if(!log && revealStash && !localView.stashes.empty()) {
            revealStash=false;showStash(h,0);
        } else if(!rows.empty() && (log || !changeList.emptyResult())) {
            if(log)send(h,ITEMS,LB_SETCURSEL,std::clamp(cursor,0,int(rows.size()-1)));
            preview(h);
        } else {
            set(h,HEADING,log?L"暂无提交":changeList.emptyResult()?L"没有匹配的文件":localView.externalPick()?L"拣选进行中":localView.externalRebase()?L"变基进行中":localView.merging()?L"合并进行中":L"工作区干净");
            if(log)detail(h,localView.compare.empty()?"首次提交后，历史记录会显示在这里。":"");
        }
        if(revealStash){revealStash=false;set(h,STATUS,L"当前分支没有搁置记录");}
        controls(h);arrange(h);
        if(retainedCommit)send(h,ITEMS,LB_SETTOPINDEX,top);
        RedrawWindow(h,nullptr,nullptr,RDW_ALLCHILDREN|RDW_INVALIDATE);
    }
    size_t changeCount=0;
    void poll(HWND h) {
        pollOlder(h);
        if(!task.valid())return;
        if(task.wait_for(0s)!=std::future_status::ready){branchProgress.tick(h);return;}
        auto [result,pictures,context]=task.get();
        branchProgress.complete(h,result,notice);
        auto jump=std::exchange(sectionJump,std::nullopt);
        if(jump && !jump->current(h,*this))jump.reset();
        const bool newRepository=std::exchange(openingCreatedRepository,false);
        auto recovered=std::exchange(recloned,std::nullopt);
        if(recovered && (!recovered->matches(repoLibrary,pendingPath) || !result.value("ok",false) ||
           result.value("origin",Json::object()).value("repo","")!=recovered->repo)) {
            auto folder=std::exchange(pendingPath,{});
            notice.clear();controls(h);if(!localMode)syncToolbar(h);
            set(h,STATUS,L"已克隆到 "+wide(folder)+L"，无法核对账号或来源，原仓库记录已保留。");return;
        }
        auto opening=std::exchange(treeOpen,std::nullopt);
        if(opening && (opening->owner!=recentOwner() || opening->target!=pendingPath ||
                       (opening->source!=path && !repoLibrary.contains(opening->source)))) {
            pendingPath.clear();notice.clear();controls(h);
            if(!localMode)syncToolbar(h);
            set(h,STATUS,L"档案或仓库列表已变化，请重新选择工作树");return;
        }
        auto push=std::move(pendingCommitPush);
        auto resumed=std::exchange(restoring,std::nullopt);
        if(resumed) {
            bool current=resumed->version==generation && resumed->session.account==selected && !localMode;
            if(!current || !result.value("ok",false) || !result.contains("version") || !stillSelected(*resumed)) {
                pendingPath.clear();controls(h);
                if(!localMode)syncToolbar(h);
                if(current)set(h,STATUS,L"无法恢复上次的仓库。按 Ctrl+T 重新选择。");
                return;
            }
        }
        auto switching=std::exchange(accountChange,std::nullopt);
        if(switching) {
            if(!switching->apply(h,pendingPath,result,notice)) {
                pendingPath.clear();notice.clear();controls(h);
                if(!localMode)syncToolbar(h);
                return;
            }
            rewriteReceipt=nullptr;revealStash=false;searchAfterHistory=false;
        }
        if(operation=="discardPreview"){controls(h);return;}
        if(operation=="diff") {
            if(!localMode){patchView.transition.finish(h);previewQueued=false;queuedTag.reset();deferred=0;queuedComparison=nullptr;queuedDrop=nullptr;return;}
            if(deferred==afterDiffNavigation) {
                deferred=0;
                if(jump) {
                    previewQueued=false;
                    navigateSection(h,jump->target);
                    if(task.valid())return;
                }
            }
            if(deferred==COMPARE_ACCEPT) {
                deferred=0;previewQueued=false;
                start(h,std::exchange(queuedComparison,Json(nullptr)));return;
            }
            queuedComparison=nullptr;
            if(deferred==LOCAL_HISTORY || deferred==LOCAL_CHANGES || deferred==RELOAD || deferred==LOG_RECENT) {
                previewQueued=false;
                command(h,std::exchange(deferred,0),0);
                return;
            }
            // A menu opened while the selection was changing must see the
            // final preview. An empty filter has no next worker to wait for.
            if(std::exchange(previewQueued,false) && (localLog || !changeList.emptyResult())) {
                preview(h);
                if(task.valid())return;
            }
            if(queuedDrop.is_object()) {
                auto request=std::exchange(queuedDrop,Json(nullptr));
                if(!deferred && dropGeneration==generation && request.at("version")==version &&
                   (request.at("op")=="replayPreview"?historyDrag.canPick():historyDrag.allowed())) {
                    pendingReplay=request;start(h,std::move(request));return;
                }
            }
            auto tagChoice=std::exchange(queuedTag,std::nullopt);
            if(deferred) {
                tagChoice.reset();
                PostMessageW(h,WM_COMMAND,std::exchange(deferred,0),0);
            }
            if(localLog && !localView.commits.contiguous()){controls(h);return;}
            if(!localLog && (changeList.emptyResult() || changeList.multiple())){controls(h);return;}
            if(pictures.ready())imageReview.replace(h,std::move(pictures));
            imageReview.metadata(result);
            if(localLog) {
                auto& summary=localView.summary;
                if(result.contains("totals")) {
                    summary.totals=result.at("totals");
                    summary.calculated=true;
                }
                if(localView.commits.multiple()) {
                    if(result.contains("rangeInfo")) {
                        localView.summary.rangeInfo=std::move(result.at("rangeInfo"));
                        rangeSummary(h);arrange(h);
                        InvalidateRect(GetDlgItem(h,ITEMS),nullptr,FALSE);
                    }
                } else if(size_t(cursor)<rows.size()) {
                    auto message=normalize(result.value("message",""));
                    if(result.value("truncatedMessage",false))message+=L"\r… 提交说明已截断";
                    commitLinks.load(h,rows.at(cursor),std::move(message),result.value("email",""),origin.value("repo",""));
                }
                auto files=result.value("files",Json::array());
                if(files!=localView.files) {
                    send(h,LOG_FILES,LB_RESETCONTENT);localView.files=std::move(files);
                    for(auto& file:localView.files)send(h,LOG_FILES,LB_ADDSTRING,0,(LPARAM)previewName(file).c_str());
                }
                send(h,LOG_FILES,LB_SETCURSEL,fileIndex);
                if(!localView.commits.multiple())arrange(h);
                if(result.contains("added") && result.contains("removed"))
                    summary.file={{"added",result.at("added")},{"removed",result.at("removed")}};
                refreshDiffHeader(h);
                InvalidateRect(h,nullptr,TRUE);
            }
            std::string sourcePath;
            if(localLog && size_t(fileIndex)<localView.files.size())sourcePath=localView.files.at(fileIndex).value("title","");
            if(!localLog && size_t(cursor)<rows.size())sourcePath=rows.at(cursor).value("path","");
            patchView.load(h,result.value("text",result.value("error","")),result.value("hunks",0),localView.merging()?Json::array():result.value("lineKeys",Json::array()),sourcePath,
                localView.merging() && size_t(cursor)<rows.size() && rows.at(cursor).value("conflict",false),context,result.value("checkoutEndings",Json(nullptr)));
            if(localLog && !localView.commits.multiple() && size_t(cursor)<rows.size() && rows.at(cursor).value("onOrigin",false))
                patchView.bindLines(result,origin.value("repo",""),rows.at(cursor).value("sha",""));
            if(!localView.ignoreWhitespace() && !localLog && size_t(cursor)<rows.size()) {
                const auto& row=rows.at(cursor);
                bool forCommit=localView.selectable(row);
                auto name=row.value("path","");
                auto& saved=forCommit?localView.parts:localView.toStage;
                auto part=saved.find(name);
                if(part!=saved.end() && (part->second.preview!=patchView.preview || part->second.total!=patchView.total)) {
                    saved.erase(part);part=saved.end();
                    if(forCommit){localView.choices[name]=false;updateSelection(h);}
                    set(h,STATUS,L"差异已变化，已取消该文件的行选择。请重新核对。");
                    if(task.valid() || cursor<0)return;
                }
                patchView.restore(forCommit && localView.chosen(row),part==saved.end()?nullptr:&part->second);
            }
            whitespaceHint.restore(h);
            if(diffPanel.open())diffPanel.sync(localView.splitDiff,localView.ignoreWhitespace(),patchView.highlightCode);
            showLineCount(h);
            if(IsWindowVisible(GetDlgItem(h,REVIEW_INFO)) || localView.findDiff || patchView.warningHeight(h) || IsWindowVisible(GetDlgItem(h,DIFF_NOTICE)) ||
               hasCheckoutNotice() || IsWindowVisible(GetDlgItem(h,DIFF_CHECKOUT)) ||
               imageReview.ready() || IsWindowVisible(GetDlgItem(h,MOVE_VIEW)) ||
               (localLog && unchangedMove(h,localView.files)))arrange(h);
            controls(h);
            if(tagChoice)chooseTag(h,*tagChoice);
            return;
        }
        if(operation=="checkout" && result.contains("branchWorktree")) {
            set(h,STATUS,L"目标分支已在其他工作树中登记");
            auto& tree=result.at("branchWorktree");
            controls(h);
            if(!localView.amendSha.empty() || localView.merging()) {
                set(h,STATUS,L"请先结束修改提交或合并，再切换工作树");return;
            }
            if(tree.contains("missingTree"))archiveTree(h,tree,pendingCheckout);
            else {
                notice=L"已切换到工作树  "+folderName(tree.value("path",""))+L"    ·    "+wide(pendingCheckout.value("target",""));
                switchTree(h,tree);
            }
            return;
        }
        if((operation=="checkout" || operation=="checkoutCommit") && result.contains("blockedFiles")) {
            reviewBlockedCheckout(h,result);return;
        }
        // Only the preflight can return paths. No apply has started, so the
        // selected stash, file and diff can stay exactly where the user left them.
        if(operation=="restoreStash" && result.contains("blockedFiles") && localMode && localView.stash &&
           stashPosition<localView.stashes.size() && localView.stashes.at(stashPosition).at("sha")==result.at("stash")) {
            BlockedFilesDialog form{result};
            DialogBoxParamW(app,MAKEINTRESOURCEW(SWITCH_BLOCKED_DIALOG),h,BlockedFilesDialog::proc,(LPARAM)&form);
            controls(h);
            set(h,STATUS,wide(result.at("error").get<std::string>()));
            return;
        }
        if((operation=="checkout" || operation=="checkoutCommit") && result.value("chooseStrategy",false)) {
            set(h,STATUS,L"请选择如何处理当前工作区的更改");
            auto answer=chooseSwitch(h);
            if(answer==SWITCH_LEAVE || answer==SWITCH_BRING) {
                auto request=pendingCheckout;request["strategy"]=answer==SWITCH_LEAVE?"leave":"bring";
                start(h,std::move(request));
            } else if(pendingCheckout.value("removedRegistration",false)) {
                notice=L"已取消切换，缺失记录已移除，可从「仓库」菜单恢复";
                start(h,{{"op","changes"}});
            } else {set(h,STATUS,L"已取消切换，工作区保持不变");controls(h);}
            return;
        }
        if(!result.value("ok",false)) {
            // Never surface a deferred success on an unrelated later F5.
            if(operation=="stashPreview" && localView.stash)send(h,LOG_FILES,LB_SETCURSEL,fileIndex);
            pendingConflict.reset();
            if(historyNotice.pending && (operation=="changes" || operation=="history"))historyNotice={};
            if(operation=="rebase")finishingRebase=nullptr;
            if(operation=="rebasePreview" || operation=="replayPreview" || operation=="squashPreview" || operation=="reorderPreview")pendingReplay=nullptr;
            searchAfterHistory=false;
            revealStash=false;
            if(operation=="checkoutLfs" || operation=="checkoutLfsPreview" || operation=="stageLfs" || operation=="lfsPreview" || operation=="abortMerge" || operation=="mergeFilePreview" || operation=="resolveMergeFile" || operation=="finishMerge" ||
               operation=="changeFiles" || operation=="appendIgnore" || operation=="stash" || operation=="restoreStash" || operation=="dropStash" ||
               operation=="stashPreview" || operation=="checkout" || operation=="checkoutCommit" || operation=="createBranch" || operation=="merge" || operation=="rebase" || operation=="undoRebase" ||
               operation=="renameBranch" || operation=="deleteBranch" || operation=="deleteBranchPreview" || operation=="reset" || operation=="undo" || operation=="replay" || operation=="undoPick" ||
               operation=="squash" || operation=="undoSquash" || operation=="reorder" || operation=="undoReorder") {
                notice=wide(result.value("error","操作失败"));
                if(operation=="checkout" && pendingCheckout.value("removedRegistration",false))
                    notice+=L"    ·    缺失记录已移除，可从「仓库」菜单恢复";
                start(h,{{"op","changes"}});return;
            }
            auto attempted=std::exchange(pendingPath,{});
            auto old=std::exchange(relocating,{});
            notice.clear();
            if(operation=="changes" && result.value("missing",false)) {
                if(attempted.empty() && localMode)attempted=path;
                if(!attempted.empty()) {
                    if(old.empty() && repoLibrary.contains(attempted))old=attempted;
                    controls(h);if(!localMode)syncToolbar(h);
                    set(h,STATUS,L"找不到仓库，请核对本地路径");
                    promptFolder(h,attempted,old);
                    return;
                }
            }
            set(h,STATUS,wide(result.value("error","操作失败")));
            controls(h);if(!localMode)syncToolbar(h);
            return;
        }
        if(operation=="checkoutLfsPreview") {
            auto& files=result.at("files");
            auto skipped=result.value("skipped",size_t{});
            if(files.empty()) {
                set(h,STATUS,skipped?L"没有待检出指针    ·    已跳过 "+displayCount(skipped)+L" 个原件或修改":
                    L"当前暂存区没有需要检出的 Git LFS 指针");
                controls(h);return;
            }
            GitJob job;
            if(selected>=0)job.account=accounts.at(selected);
            job.path=path;
            auto repo=job.account.contains("sshRepo")?std::string():origin.value("repo","");
            LfsCheckout review{files,skipped,repo,job.route()};
            if(DialogBoxParamW(app,MAKEINTRESOURCEW(LFS_CHECKOUT_DIALOG),h,LfsCheckout::window,(LPARAM)&review)!=IDOK) {
                controls(h);set(h,STATUS,L"已取消检出，工作区保持不变");return;
            }
            if(!review.downloads.empty()) {
                job.title=L"下载 Git LFS 原件";
                job.query={{"op","fetchLfs"},{"repo",repo},{"version",version},{"confirmed",true},
                           {"confirmedId",job.account.value("id","")},{"files",std::move(review.downloads)}};
                auto rc=DialogBoxParamW(app,MAKEINTRESOURCEW(SYNC_DIALOG),h,syncProc,(LPARAM)&job);
                if(rc!=IDOK || !job.result.value("ok",false) || job.progress.cancel) {
                    notice=job.progress.cancel?L"已取消 LFS 下载":wide(job.result.value("error","无法下载 LFS 原件"));
                    notice+=L"    ·    未检出，已完成的缓存会保留";
                    start(h,{{"op","changes"}});return;
                }
            }
            start(h,{{"op","checkoutLfs"},{"files",std::move(review.selected)},{"version",version},{"confirmed",true}});
            return;
        }
        if(operation=="checkoutLfs") {
            notice=L"已检出 "+displayCount(result.value("restored",0))+L" 个 LFS 原件    ·    暂存区保持不变";
            auto& failed=result.at("failures");
            if(!failed.empty()) {
                notice+=L"    ·    "+displayCount(failed.size())+L" 项未检出";
                auto message=notice;
                for(size_t i=0;i<std::min<size_t>(failed.size(),6);++i)
                    message+=L"\n\n"+wide(failed.at(i).value("path",""))+L"\n"+wide(failed.at(i).value("issue",""));
                if(failed.size()>6)message+=L"\n\n其余未检出项请重新扫描。";
                MessageBoxW(h,message.c_str(),L"Git LFS",MB_ICONWARNING);
            }
            start(h,{{"op","changes"}});return;
        }
        if(operation=="lfsPreview") {
            if(DialogBoxParamW(app,MAKEINTRESOURCEW(LFS_DIALOG),h,lfsConfirm,(LPARAM)&result)==IDOK) {
                start(h,{{"op","stageLfs"},{"path",result.at("plan").at("path")},{"plan",result.at("plan")},
                         {"confirmed",true},{"version",version}});
            } else {set(h,STATUS,L"已取消，原件和暂存区保持不变");controls(h);}
            return;
        }
        if(operation=="deleteBranchPreview") {
            if(reviewBranchDelete(h,result)) {
                start(h,{{"op","deleteBranch"},{"target",result.at("target")},{"targetHead",result.at("targetHead")},
                    {"version",result.at("version")},{"confirmed",true}});
            } else {controls(h);set(h,STATUS,L"未删除分支，工作区保持不变");}
            return;
        }
        if(operation=="worktrees") {
            localView.worktrees=std::move(result.at("worktrees"));
            controls(h);arrange(h);set(h,STATUS,L"已刷新工作树列表");
            PostMessageW(h,WM_COMMAND,WORKTREE_PICK,0);return;
        }
        if(operation=="createTag" || operation=="deleteTag") {
            if(operation=="createTag") {
                const auto& tag=result.at("tag");
                auto name=tag.value("name","");
                localView.addTag(tag);
                std::wstring state=L"本次未推送";
                if(origin.contains("repo") && checkout.is_object()) {
                    if(editLibrary(h,[&](auto& list){list.rememberTag(path,origin.value("repo",""),checkout,tag);})) {
                        localView.pendingTags[name]=tag;state=L"待发布，可在「仓库」菜单中查看";
                    } else state=L"未推送，无法保存待发布提醒";
                }
                set(h,STATUS,L"已创建本地标签  "+wide(name)+L"    ·    "+state);
            } else {
                auto name=result.value("deleted","");
                localView.removeTag(result.value("sha",""),name);
                bool saved=!localView.pendingTags.contains(name) || forgetTagTargets(h,{{name,result.at("target")}});
                localView.pendingTags.erase(name);
                set(h,STATUS,L"已删除本地标签  "+wide(name)+L"    ·    远程保持不变"+(saved?L"":L"    ·    无法清除本地提醒"));
            }
            localView.undo=result.at("undo");
            if(!localView.undo.contains("message"))stopAmend(h);
            if(localLog && !localView.commits.multiple() && size_t(cursor)<rows.size())
                commitLinks.refreshCredits(h,rows.at(cursor));
            updateTagTitle(h);controls(h);
            InvalidateRect(GetDlgItem(h,ITEMS),nullptr,FALSE);return;
        }
        if(operation=="abortMerge") {
            notice=wide(result.value("warning",result.value("count",0)?
                "合并已中止    ·    可在「仓库 → 恢复上次丢弃」找回文件":"合并已中止，文件保持不变"));
            localView.clearCompare();cursor=0;start(h,{{"op","changes"}});return;
        }
        if(operation=="mergeFilePreview") {
            auto original=std::exchange(pendingConflict,std::nullopt);
            auto current=[&] {
                return original && original->owner==recentOwner() && original->root==path && original->checkout==checkout &&
                    original->request.at("version")==version && original->merge==localView.mergeState &&
                    localView.canContinue() && !task.valid() && pendingPath.empty();
            };
            if(!current()){controls(h);set(h,STATUS,L"工作区已变化，请重新打开冲突文件");return;}
            auto item=result.at("item");
            auto source=localView.mergeState.value("head","");
            item["caption"]="工作区    ·    当前 "+version.value("branch","")+"    ·    来源 "+source.substr(0,8);
            ConflictContext context{item};
            if(localView.externalSequence()) {
                const auto& step=localView.externalStep();
                if(localView.externalPick())
                    item["caption"]="拣选 "+source.substr(0,8)+"  →  "+version.value("branch","")+"    ·    "+step.value("title","");
                else item["caption"]=toUtf8(localView.operationProgress())+"    ·    新基底 "+version.value("head","").substr(0,8)+
                    "    ·    重放 "+source.substr(0,8)+"  "+step.value("title","");
                if(!localView.externalPick() || step.value("sequence",false))
                    context.queue.emplace(RebaseQueue::external(path,version,step,checkout));
            }
            if(DialogBoxParamW(app,MAKEINTRESOURCEW(CONFLICT_DIALOG),h,conflictProc,(LPARAM)&context)!=IDOK) {
                controls(h);set(h,STATUS,L"已取消编辑，工作区和暂存区保持不变");return;
            }
            if(!current()){controls(h);set(h,STATUS,L"工作区已变化，未保存编辑结果");return;}
            auto request=std::move(original->request);
            request["op"]="resolveMergeFile";request["digest"]=item.at("digest");
            request["answer"]=std::move(item.at("answer"));request["confirmed"]=true;
            start(h,std::move(request));
            return;
        }
        if(operation=="resolveMergeFile" || operation=="finishMerge") {
            if(operation=="finishMerge")historyNotice.stage(h,operation,result);
            notice=operation=="finishMerge"?wide(result.value("warning","已完成合并    ·    "+result.value("commit","").substr(0,8))):
                L"已解决并暂存    ·    "+wide(result.value("path",""));
            cursor=0;start(h,{{"op","changes"}});return;
        }
        if(operation=="rebasePreview"){reviewRebase(h,std::move(pendingReplay),result);return;}
        if((operation=="merge" || operation=="rebase") && result.value("mode","")=="current") {
            // No commit was written. Keep any existing undo record, comparison
            // and paused work instead of treating this as a completed rewrite.
            if(operation=="rebase")finishingRebase=nullptr;
            historyNotice.upToDate(h,result);controls(h);return;
        }
        if(operation=="rebase" || operation=="undoRebase") {
            localView.clearCompare();cursor=0;
            if(operation=="undoRebase") {
                rewriteReceipt=nullptr;notice=L"已撤销变基并恢复原工作区";
            } else {
                rewriteReceipt=result;rewriteReceipt["path"]=path;rewriteReceipt["branch"]=version.at("branch");
                int count=result.value("count",0);
                notice=count?L"已变基并重放 "+displayCount(count)+L" 个提交":L"已快进到 "+wide(result.value("base","").substr(0,8));
                notice+=L"    ·    可在「分支」菜单中撤销";
                if(finishingRebase.is_object()) {
                    try {rebaseDraft::update(finishingRebase.at("scope"),finishingRebase.value("revision",""),nullptr);}
                    catch(...) {result["warning"]="未清除已变化或被占用的草稿";}
                    finishingRebase=nullptr;
                }
            }
            if(result.contains("warning"))notice+=L"    ·    "+wide(result.value("warning",""));
            historyNotice.stage(h,operation,result);
            appendLfsStatus(notice,result);
            start(h,{{"op","history"}});return;
        }
        if(operation=="mergePreview") {
            if(!sameUpdateContext())set(h,STATUS,L"仓库、账号或上游已变化，请重新预览");
            else if(result.value("mode","")=="current")historyNotice.upToDate(h,result);
            else if(confirmMerge(h,pendingMerge,result)) {
                if(sameUpdateContext()){start(h,std::move(pendingMerge));return;}
                set(h,STATUS,L"仓库、账号或上游已变化，请重新预览");
            } else set(h,STATUS,L"已取消合并，工作区没有改动");
            pendingMerge=nullptr;controls(h);return;
        }
        if(operation=="resetPreview") {
            if(DialogBoxParamW(app,MAKEINTRESOURCEW(RESET_DIALOG),h,historyMoveProc,(LPARAM)&result)==IDOK) {
                result["op"]="reset";result["confirmed"]=true;
                start(h,std::move(result));return;
            }
            set(h,STATUS,L"已取消重置，分支和文件保持不变");controls(h);return;
        }
        if(operation=="reorderPreview") {
            auto q=std::move(pendingReplay);
            if(reviewSeries(h,q,result)) {
                if(q.at("op")=="reorderPreview")pendingReplay=q;
                start(h,std::move(q));return;
            }
            set(h,STATUS,L"已取消重排，原有提交保持不变");controls(h);return;
        }
        if(operation=="squashPreview") {
            auto q=std::move(pendingReplay);
            if(result.contains("conflictSha")) {
                if(reviewSeries(h,q,result)){pendingReplay=q;start(h,std::move(q));return;}
            } else {
                q["message"]=squashDraft(result);
                for(auto key:{"review","originalAuthor","retained","resolved"})q[key]=std::move(result.at(key));
                if(DialogBoxParamW(app,MAKEINTRESOURCEW(SQUASH_DIALOG),h,squashProc,(LPARAM)&q)==IDOK) {
                    start(h,std::move(q));return;
                }
            }
            set(h,STATUS,L"已取消压缩，原有提交保持不变");controls(h);return;
        }
        if(operation=="squash" || operation=="undoSquash" || operation=="reorder" || operation=="undoReorder") {
            historyNotice.stage(h,operation,result);
            localView.clearCompare();cursor=0;
            if(operation=="squash" || operation=="reorder") {
                rewriteReceipt=result;rewriteReceipt["path"]=path;rewriteReceipt["branch"]=version.at("branch");
                notice=operation=="reorder"?L"已重排 "+displayCount(result.value("count",0))+L" 个提交    ·    右击最新提交可撤销重排":
                    L"已压缩为 "+wide(result.value("squashed","").substr(0,8))+L"    ·    右击最新提交可撤销压缩";
            } else {
                rewriteReceipt=nullptr;notice=L"已恢复原有提交    ·    文件和暂存区保持不变";
            }
            start(h,{{"op","history"}});return;
        }
        if(operation=="replayPreview") {
            auto q=std::move(pendingReplay);
            q["targetHead"]=result.at("targetHead");
            if(q.contains("picks")) {
                if(reviewSeries(h,q,result)) {
                    if(q.at("op")=="replayPreview")pendingReplay=q;
                    start(h,std::move(q));return;
                }
            } else {
                for(auto key:{"originalAuthor","originalEmail","message"})q[key]=result.at(key);
                if(resolveFiles(h,q,result) &&
                   DialogBoxParamW(app,MAKEINTRESOURCEW(REPLAY_DIALOG),h,replayProc,(LPARAM)&q)==IDOK) {
                    start(h,std::move(q));return;
                }
            }
            set(h,STATUS,L"操作已取消，分支和工作区没有改动");controls(h);return;
        }
        if(operation=="stashPreview"){imageReview.replace(h,std::move(pictures));imageReview.metadata(result);displayStash(h,result,context);return;}
        if(operation=="changes" || operation=="history") {
            bool opened=!pendingPath.empty();
            if(opened) {
                auto target=std::exchange(pendingPath,{});
                auto old=std::exchange(relocating,{});
                auto source=result.value("origin",Json::object());
                auto reference=result.value("checkoutReference",Json(nullptr));
                if(!resumed && !switching && !editLibrary(h,[&](auto& list){
                    if(recovered) {
                        list.reclone(recovered->original,target,recovered->repo,source);
                        return;
                    }
                    if(!old.empty()){list.relocate(old,target,source);return;}
                    // A new checkout shares origin. Inherit only this account's
                    // contribution choice, never replace a saved destination.
                    auto repo=source.value("repo","");
                    auto parent=opening && !opening->showList && !list.contains(target)?
                        list.parent(opening->source,repo):Json(nullptr);
                    list.remember(target,source,newRepository);
                    if(parent.is_object())list.setParent(target,repo,nullptr,parent);
                })) {
                    if(recovered || !old.empty()) {
                        if(recovered)set(h,STATUS,L"已克隆到 "+wide(target)+L"，未能更新列表，原记录已保留。");
                        notice.clear();controls(h);if(!localMode)syncToolbar(h);return;
                    }
                    reference=nullptr;
                    notice=L"已打开仓库，但无法保存本机仓库列表。原记录已保留。";
                }
                localView.clearCompare();localView.clearChoices();
                changeList.open=false;changeList.clear(h);
                localView.findDiff=false;set(h,DIFF_QUERY,L"");
                // Reopening the same path can select another copy with the
                // same branch, HEAD and reflogs. Its undo history is distinct.
                if(target==path && (!reference.is_object() || reference!=checkout))forgetHistory(h);
                checkout=std::move(reference);
                path=std::move(target);cursor=0;savedHistory.reset();
            }
            bool fromRecent=!recentTarget.empty();
            if(fromRecent) {
                auto sha=std::exchange(recentTarget,{});
                const auto& commits=result.at("rows");
                if(result.at("version").at("branch")!=version.at("branch") || result.at("version").at("head")!=sha ||
                   commits.empty() || commits.front().at("sha")!=sha) {
                    controls(h);
                    set(h,STATUS,L"最近提交已变化，按 F5 刷新后再查看。");return;
                }
            }
            auto position=std::exchange(pendingHistory,std::nullopt);
            bool log=operation=="history";
            if(opened)savedChange.reset();
            else if(log && !localLog)savedChange=changePosition(h);
            if(log!=localLog || (log && localView.commits.multiple()))cursor=0;
            int restored=-1,offset=0;
            if(!log && savedChange) {
                if(localLog && !revealStash)restored=savedChange->find(path,result);
                if(restored>=0){cursor=restored;offset=savedChange->offset;}
                savedChange.reset();
            }
            render(h,result,log,position);
            if(restored>=0 && restored==cursor && changeList.visible(restored)) {
                int index=int(send(h,ITEMS,LB_GETCURSEL));
                if(index>=0)send(h,ITEMS,LB_SETTOPINDEX,std::max(0,index-offset));
            }
            if(fromRecent)SetFocus(GetDlgItem(h,ITEMS));
            else if(jump && !opened && jump->branch==version.value("branch",""))focusSection(h,jump->target);
#ifdef MYGH_SCREEN_FIXTURE
            if(switching)rememberAccount(h,selected);
#else
            if(opened && !resumed)rememberAccount(h,selected,checkout);
#endif
            if(std::exchange(searchAfterHistory,false) && localLog)focusCompareSearch(h);
            if(!notice.empty()){set(h,STATUS,notice);notice.clear();}
            if(opening && opening->showList) {
                if(localView.worktrees.empty())set(h,STATUS,L"无法读取工作树列表，请按 F5 重试");
                else SendMessageW(h,WM_COMMAND,WORKTREE_PICK,0);
            }
        } else {
            if(operation=="undoPick") {
                localView.clearCompare();cursor=0;
                historyNotice.stage(h,operation,result);
                notice=L"已撤销对 "+wide(result.value("target",""))+L" 的拣选    ·    "+
                    displayCount(result.value("count",1))+L" 个提交";
                if(result.contains("warning"))notice=wide(result.value("warning",""));
            }
            if(operation=="undo" || operation=="reset" || operation=="replay") {
                localView.clearCompare();cursor=0;
                if(operation=="reset") {
                    changeList.clear(h);
                    notice=L"已重置到 "+wide(result.value("sha","").substr(0,8))+
                        (result.value("keptIndex",false)?L"    ·    已保留暂存区和磁盘文件":L"    ·    磁盘文件保持不变");
                } else if(operation=="undo") {
                    bool draft=!this->draft(h).empty();
                    if(!draft) {
                        set(h,LOCAL_SUMMARY,wide(result.value("title","")));
                        set(h,LOCAL_BODY,commitText(result.value("body","")));
                    }
                    notice=draft?L"提交已撤销，保留现有草稿":L"提交已撤销，已恢复提交说明";
                    if(result.value("keptIndex",false))notice+=L"    ·    已保留暂存区";
                } else {
                    if(result.contains("pickUndo"))historyNotice.stage(h,operation,result);
                    notice=(result.value("createdBranch",false)?L"已新建并拣选到 ":result.at("action")=="pick"?L"已拣选到 ":L"已还原更改到 ")+wide(result.value("target",""))+
                        L"    ·    "+wide(result.value("commit","").substr(0,8));
                    if(result.contains("picked"))notice+=L"    ·    共 "+displayCount(result.value("picked",0))+L" 个提交";
                }
                if(result.contains("warning")) {
                    notice=wide(result.value("warning",""));
                    MessageBoxW(h,notice.c_str(),L"请核对本地仓库",MB_ICONWARNING);
                }
            }
            if(operation=="renameBranch") {
                auto name=result.at("renamed").get<std::string>();
                if(result.value("current",true)) {
                    messages.erase(draftKey);
                    draftKey.second=name;
                } else {
                    auto old=messages.extract(std::make_pair(draftKey.first,result.value("previous","")));
                    if(!old.empty())messages.insert_or_assign(std::make_pair(draftKey.first,name),std::move(old.mapped()));
                }
                notice=result.value("firstBranch",false)?L"首次提交将使用 "+wide(name):L"已重命名为 "+wide(name)+L"    ·    远程分支保持不变";
                localView.clearCompare();
            }
            if(operation=="deleteBranch") {
                notice=L"已删除本地分支 "+wide(result.value("deleted",""))+L"    ·    远程分支保持不变";
                localView.clearCompare();
            }
            if(operation=="merge") {
                localView.clearCompare();cursor=0;
                historyNotice.stage(h,operation,result);
                notice=L"合并完成    ·    "+wide(result.value("commit","").substr(0,8));
                if(result.contains("updatedFrom"))notice=L"已从 "+wide(result.value("updatedFrom",""))+L" 更新当前分支    ·    "+wide(result.value("commit","").substr(0,8));
                if(result.contains("warning"))notice=wide(result.value("warning",""));
            }
            if(operation=="stash")notice=L"已搁置全部更改，按 Ctrl+H 查看";
            if(operation=="restoreStash")notice=wide(result.value("warning","已恢复工作区和暂存区"));
            if(operation=="dropStash")notice=L"已丢弃所选搁置记录";
            if(operation=="changeFiles") {
                bool restored=result.value("restore",false);
                int lineCount=result.value("lineCount",0);
                for(const auto& item:result.at("paths")) {
                    auto name=item.get<std::string>();
                    if(lineCount) {
                        localView.toStage.erase(name);
                        bool staged=std::any_of(rows.begin(),rows.end(),[&](const Json& row){
                            return row.value("staged",false) && row.value("path","")==name;
                        });
                        if(!staged) {
                            localView.parts.erase(name);
                            localView.choices[name]=false;
                        }
                        continue;
                    }
                    localView.choices.erase(name);
                    localView.parts.erase(name);
                    localView.toStage.erase(name);
                    if(restored)localView.choices[name]=false;
                }
                if(result.contains("index"))version["index"]=result.at("index");
                auto count=displayCount(result.at("paths").size());
                notice=restored?L"已恢复 "+count+L" 个文件    ·    请重新核对提交勾选":
                    L"已丢弃 "+count+L" 个文件的变更    ·    可从「仓库 → 恢复上次丢弃」找回";
                if(lineCount)notice=(restored?L"已恢复 ":L"已丢弃 ")+displayCount(lineCount)+L" 行工作区变更    ·    暂存区保持不变"+
                    (restored?L"":L"    ·    可从「仓库 → 恢复上次丢弃」找回");
                if(result.contains("warning"))notice=wide(result.value("warning",""));
            }
            if(operation=="appendIgnore") {
                auto count=result.value("added",0);
                notice=count?L"已向 .gitignore 添加 "+displayCount(count)+L" 条规则    ·    已跟踪的文件仍会显示变更":
                    L".gitignore 已有这些规则，文件保持不变";
                if(count) {
                    ignoreEdited(std::any_of(rows.begin(),rows.end(),[](const auto& row) {
                        return row.value("staged",false) && row.value("path","")==".gitignore";
                    }));
                }
            }
            if(operation=="stageLfs") {
                auto name=result.value("path","");
                localView.choices[name]=true;
                localView.parts.erase(name);localView.toStage.erase(name);
                notice=L"已暂存 LFS 指针    ·    "+wide(result.value("sha256","").substr(0,12))+L"    ·    尚未上传对象";
            }
            if((operation=="stage" || operation=="unstage" || operation=="applyHunk" || operation=="applyLines")
               && size_t(cursor)<rows.size()) {
                localView.parts.erase(rows.at(cursor).value("path",""));
                if(operation=="applyLines")notice=rows.at(cursor).value("staged",false)?L"已取消暂存所选行":L"已暂存所选行";
            }
            if(operation=="commit") {
                localView.allowEmpty=false;
                if(result.value("emptyCommit",false)) {
                    emptyCommitHead=result.value("commit","");
                    notice=L"已创建空提交    ·    "+wide(emptyCommitHead.substr(0,8));
                }
                messages.erase(draftKey);
                restoreDraft(h,{});
                if(result.contains("warning"))MessageBoxW(h,wide(result.value("warning","")).c_str(),L"提交已完成",MB_ICONWARNING);
            }
            if(operation=="amend") {
                stopAmend(h);localView.clearCompare();
                notice=L"已修改本地提交    ·    "+wide(result.value("commit","").substr(0,8));
                if(result.contains("warning"))MessageBoxW(h,wide(result.value("warning","")).c_str(),L"提交已修改",MB_ICONWARNING);
            }
            if((operation=="commit" || operation=="amend") && result.value("signed",false))
                notice=L"已用 SSH 签名    ·    本地提交 "+wide(result.value("commit","").substr(0,8));
            if(operation=="checkoutCommit") {
                cursor=0;localView.clearCompare();
                notice=L"已检出 "+wide(result.value("checkedOut","").substr(0,8))+
                    (result.value("stashed",false)?L"    ·    更改已搁置在原分支":L"    ·    分离 HEAD，按 Ctrl+B 切换分支");
            }
            if(operation=="checkout" && result.contains("created"))
                notice=L"已创建并切换到 "+wide(result.value("created",""))+
                    (result.value("stashed",false)?L"    ·    更改已搁置在原分支":L"    ·    仅本地");
            if(operation=="checkout" && !result.contains("created") && pendingCheckout.contains("strategy")) {
                auto target=wide(pendingCheckout.value("target",""));
                notice=pendingCheckout.at("strategy")=="leave"?
                    L"已切换到 "+target+L"    ·    更改已搁置在 "+wide(pendingCheckout.at("version").value("branch","")):
                    L"已将更改带到 "+target;
            }
            if(operation=="checkout" || operation=="createBranch")localView.clearCompare();
            if(push && operation=="commit")finishCommitPush(h,*push,result);
            appendLfsStatus(notice,result);
            start(h,{{"op","changes"}});
        }
    }
    void promptFolder(HWND h,std::string initial={},std::string old={},bool dropped=false) {
        if(!canLeaveAmend(h))return;
        LocalFolder form{old,std::move(initial)};
        auto owner=recentOwner();
        form.dropped=dropped;
        auto result=DialogBoxParamW(app,MAKEINTRESOURCEW(form.repair()?LOCATE_REPO_DIALOG:ADD_LOCAL_DIALOG),
            h,localFolderProc,(LPARAM)&form);
        if(result==LIB_REMOVE){repositoryCommand(h,LIB_REMOVE,old);return;}
        if(result==LIB_RECLONE && form.recovery && !task.valid() && !fetching.job) {
            GitJob job;
            if(selected>=0)job.account=accounts.at(selected);
            job.query={{"op","clone"},{"repo",form.recovery->repo}};
            CloneForm review{job};review.recovery=form.recovery;
            if(DialogBoxParamW(app,MAKEINTRESOURCEW(RECLONE_DIALOG),h,cloneProc,(LPARAM)&review)==IDOK &&
               !task.valid() && !fetching.job && form.recovery->accepts(job))
                cloning.begin(h,job,selected,std::move(form.recovery));
            return;
        }
        if(result!=IDOK || form.path.empty() || task.valid() || owner!=recentOwner())return;
        relocating=std::move(old);pendingPath=std::move(form.path);
        if(form.kind=="plain")start(h,{{"op","init"},{"initialBranch",gitSettings().branch},{"checked",true}});
        else start(h,{{"op","changes"}});
    }
    void open(HWND h,std::string folder={},bool created=false) {
        if(task.valid() || !canLeaveAmend(h))return;
        if(folder.empty()){promptFolder(h);return;}
        relocating.clear();openingCreatedRepository=created;
        pendingPath=std::move(folder);
        start(h,{{"op","changes"}});
    }
    void showListedTrees(HWND h,const std::string& folder) {
        if(task.valid() || !repoLibrary.contains(folder) || !canLeaveAmend(h))return;
        treeOpen=TreeOpen{recentOwner(),folder,folder,true};
        open(h,folder);
    }
    void openReviewed(HWND h,const std::string& folder,RepositoryAccountChange change,const Json& reference) {
        if(task.valid() || !change.matches() || change.listedSource!=folder || !reference.is_object() || !canLeaveAmend(h))return;
        relocating.clear();pendingPath=folder;
        accountChange=std::move(change);
        start(h,{{"op","changes"},{"restoreCheckout",reference}});
    }
    void openAs(HWND h,const std::string& folder,int index,bool created=false) {
        if(task.valid() || folder.empty() || index < -1 || index>=int(accounts.size()) || !canLeaveAmend(h))return;
        if(index==selected){open(h,folder,created);return;}
        accountChange=RepositoryAccountChange{recentOwner(),profileId(index),index,created,
            created?Json(nullptr):RepositoryAccountChange::snapshot(version,origin,gitAuthor,gitEmail,signingPolicy)};
        open(h,folder);
    }
    RepositoryAccountChange treeAccount(int index,bool created) const {
        // A different checkout has its own branch and index. checkWorktree
        // verifies its identity, while the previewed Git settings must match.
        return {recentOwner(),profileId(index),index,created,
            RepositoryAccountChange::snapshot(nullptr,origin,gitAuthor,gitEmail,signingPolicy),true};
    }
    void switchTree(HWND h,const Json& tree,bool created=false,
                    std::optional<RepositoryAccountChange> destination=std::nullopt,
                    const std::string& source={}) {
        if(task.valid() || !tree.contains("identity") || tree.value("current",false))return;
        if(!localView.amendSha.empty()){set(h,STATUS,L"请先完成或取消修改最近提交，再切换工作树");return;}
        auto target=tree.value("path","");
        // Keep the spelling first registered by this account so the same
        // checkout recovers its per-directory drafts and repository alias.
        if(!destination)for(auto& path:repoLibrary.paths) {
            std::error_code ec;
            auto absolute=std::filesystem::absolute(wide(path),ec);
            if(!ec && absolute.lexically_normal()==std::filesystem::path(wide(target))) {target=path;break;}
        }
        relocating.clear();pendingPath=target;
        if(created && !destination)treeOpen=TreeOpen{recentOwner(),source.empty()?path:source,target,false};
        accountChange=std::move(destination);
        start(h,{{"op","changes"},{"worktreeTarget",tree.at("identity")}});
    }
    void resumeMerge(HWND h,bool selectedOnly) {
        if(!localView.canContinue())return;
        if(task.valid()) {
            if(operation=="diff")deferred=selectedOnly?LOCAL_STAGE:LOCAL_COMMIT;
            return;
        }
        const auto& state=localView.mergeState;
        if(localView.remaining()) {
            int i=cursor;
            if(size_t(i)>=rows.size() || !rows.at(i).value("conflict",false)) {
                if(selectedOnly)return;
                i=0;
            }
            start(h,{{"op","mergeFilePreview"},{"version",version},{"mergeHead",state.at("head")},{"path",rows.at(i).at("path")}});
        } else if(!selectedOnly) {
            if(localView.externalSequence()){SendMessageW(h,WM_COMMAND,MERGE_OVERVIEW,0);return;}
            Json q={{"action","finishMerge"},{"version",version},{"mergeHead",state.at("head")},{"staged",staged},
                {"message",state.at("message")},{"originalMessage",state.at("message")},{"author",author},{"email",email}};
            if(DialogBoxParamW(app,MAKEINTRESOURCEW(REPLAY_DIALOG),h,replayProc,(LPARAM)&q)==IDOK)start(h,std::move(q));
        }
    }
    void toggleCommitOption(HWND h,int choice) {
        if(!localMode || localLog || localView.stash || localView.detached || localView.merging() || busy())return;
        if(choice==COMMIT_SPELLING){toggleCommitSpelling(h);return;}
        if(choice==COMMIT_DICTIONARY){manageCommitDictionary(h);return;}
        if(choice==COMMIT_PUSH && canConfigurePush()) {
            auto enabled=!pushPreference();
            if(!editLibrary(h,[&](auto& list){list.setPushAfterCommit(path,origin.value("repo",""),checkout,enabled);}))return;
            set(h,STATUS,enabled?L"已开启提交后推送，确认提交前可取消本次推送":L"已关闭当前工作树的提交后推送");
        } else if(choice==COMMIT_SIGN_OFF)localView.signOff=!localView.signOff;
        else if(choice==COMMIT_ALLOW_EMPTY && localView.amendSha.empty())localView.allowEmpty=!localView.allowEmpty;
        else return;
        commitLabels(h);controls(h);
    }
    bool command(HWND h,int id,int notification) {
        if(patchView.lineDrag.active() && (id==LOCAL_STAGE || id==LOCAL_HUNK || id==LOCAL_COMMIT ||
           id==PICK_ALL || id==LOCAL_TOGGLE))return true;
        if(id==COMMIT_OPTIONS) {
            if(!IsWindowEnabled(GetDlgItem(h,id)) || !IsWindowVisible(GetDlgItem(h,id)))return true;
            auto key=draftKey;
            auto before=version;
            auto menu=commitOptionsMenu(canConfigurePush(),pushPreference());
            RECT anchor{};GetWindowRect(GetDlgItem(h,id),&anchor);
            int choice=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY|TPM_RIGHTALIGN|TPM_BOTTOMALIGN,
                anchor.right,anchor.top,0,h,nullptr);
            DestroyMenu(menu);
            if(key==draftKey && before==version)toggleCommitOption(h,choice);
            return true;
        }
        if(localView.merging()) {
            if(id==LOCAL_COMMIT || id==LOCAL_STAGE || (id==ITEMS && notification==LBN_DBLCLK)) {
                resumeMerge(h,id!=LOCAL_COMMIT);return true;
            }
            if(id==CREDIT_EDIT || id==PICK_ALL || id==LOCAL_TOGGLE || id==LOCAL_HUNK)return true;
        }
        if(id==CREDIT_EDIT && !localLog && !localView.stash && !busy()) {
            if(editCredits(h,people)) {
                showCredits(h);clearCreditNotice(h);controls(h);
            }
            return true;
        }
        if(id==SUMMARY_HINT) {
            SetFocus(GetDlgItem(h,LOCAL_SUMMARY));
            EDITBALLOONTIP tip{sizeof(tip),L"简短的提交摘要更易阅读",L"建议将摘要控制在 50 个字符以内，详细内容可以放进说明。",TTI_INFO};
            send(h,LOCAL_SUMMARY,EM_SHOWBALLOONTIP,0,(LPARAM)&tip);return true;
        }
        if(id==PATCH_VIEW && notification==LBN_SELCHANGE){patchView.updateReview(h);controls(h);return true;}
        if((id==LOCAL_SUMMARY || id==LOCAL_BODY) && notification==EN_CHANGE) {
            if(id==LOCAL_BODY)clearCreditNotice(h);
            if(id==LOCAL_SUMMARY) {
                auto value=text(h,id);
                auto n=std::count_if(value.begin(),value.end(),[](wchar_t c){return !IS_LOW_SURROGATE(c);});
                if(localView.longSummary!=(n>50)){localView.longSummary=n>50;arrange(h);}
            }
            controls(h);return true;
        }
        if(!localLog && !localView.stash && !busy() && (id==PICK_ALL || id==LOCAL_TOGGLE)) {
            if(id==LOCAL_TOGGLE && changeList.multiple()){chooseMarked(h,id);return true;}
            int i=changeList.source(int(send(h,ITEMS,LB_GETCURSEL)));
            if(id==PICK_ALL || i>=0)updateSelection(h,id==PICK_ALL?-2:i);return true;
        }
        if(id==LOG_COPY && localLog && size_t(cursor)<rows.size()) {
            copyCommits(h);return true;
        }
        if(id==ITEMS || id==LOG_FILES){
            if(id==ITEMS && localLog && notification==LBN_DBLCLK && !rows.empty()) {
                SendMessageW(h,WM_COMMAND,LOG_EXPAND,0);return true;
            }
            if(notification==LBN_SELCHANGE && !busy()) {
                bool wasMultiple=changeList.multiple();
                if(id==ITEMS)changeList.resetMarks();
                int selectedFile=id==LOG_FILES?std::max(0,int(send(h,LOG_FILES,LB_GETCURSEL))):0;
                if(localView.stash) {
                    if(id==LOG_FILES)showStash(h,stashPosition,selectedFile);
                    else {cursor=std::max(0,changeList.source(int(send(h,ITEMS,LB_GETCURSEL))));start(h,{{"op","changes"}});}
                    return true;
                }
                fileIndex=selectedFile;
                if(id==ITEMS && localLog) {
                    historyDrag.cancel(h);queuedDrop=nullptr;queuedTag.reset();
                    if(deferred==LOG_REORDER || deferred==LOG_PICK || deferred==LOG_SQUASH || deferred==LOG_UNDO_REWRITE)deferred=0;
                    squashAnchor.clear();
                    int next=int(send(h,ITEMS,LB_GETCURSEL));
                    if(localView.commits.multiple()){selectCommits(h,next,{},next);return true;}
                    localView.commits.anchor=next;
                    localView.files=Json::array();send(h,LOG_FILES,LB_RESETCONTENT);
                }
                preview(h);
                if(wasMultiple){updateMarkedHint(h);arrange(h);}
            }
            return true;
        }
        if(task.valid()) {
            if(operation=="diff" && (id==LFS_CHECKOUT || id==LOCAL_CHANGES || id==LOCAL_HISTORY || id==RELOAD || id==LOG_RECENT))deferred=id;
            return true;
        }
        if(id==LOG_RECENT) {
            if(!recentCommit.current() || !IsWindowVisible(GetDlgItem(h,id)) || version.value("head","")!=recentCommit.sha)return true;
            // A direct visit deliberately leaves a saved comparison and any
            // previously scrolled history position alone until the read succeeds.
            start(h,{{"op","history"}});
            recentTarget=recentCommit.sha;
            return true;
        }
        if(id==LFS_CHECKOUT) {
            if(!localView.detached && !localView.merging())
                start(h,{{"op","checkoutLfsPreview"},{"version",version}});
            return true;
        }
        if(changeList.multiple() && (id==LOCAL_STAGE || id==LOCAL_HUNK))return true;
        if(id==LOCAL_CHANGES || id==LOCAL_HISTORY || id==RELOAD) {
            bool log=id==LOCAL_HISTORY || (id==RELOAD && localLog);
            if(localLog && !log)savedHistory=historyPosition(h);
            start(h,log?localView.historyRequest():Json{{"op","changes"}},log);
        } else if(id==LOCAL_HUNK && stagePickedLines()) {
            const auto& row=rows.at(cursor);
            start(h,{{"op","applyLines"},{"path",row.at("path")},{"staged",row.at("staged")},
                {"version",version},{"lines",patchView.picked()},{"preview",patchView.preview}});
        } else if(id==LOCAL_HUNK && !localView.stash && !localLog && size_t(cursor)<rows.size() && patchView.selected(h)>=0) {
            auto& row=rows.at(cursor);
            start(h,{{"op","applyHunk"},{"path",row.at("path")},{"staged",row.at("staged")},
                {"version",version},{"hunk",patchView.selected(h)},{"preview",patchView.preview}});
        } else if(id==LOCAL_STAGE && !localView.stash && !localLog && size_t(cursor)<rows.size()) {
            auto row=rows.at(cursor);
            if(row.value("moduleOnly",false))return true;
            if(!row.value("staged",false) && row.value("lfsRaw",false)) {
                if(!localView.detached)start(h,{{"op","lfsPreview"},{"path",row.at("path")},{"version",version}});
                return true;
            }
            Json request={{"op",row.value("staged",false)?"unstage":"stage"},{"path",row.at("path")},{"version",version}};
            if(row.contains("moduleHead"))request["moduleHead"]=row.at("moduleHead");
            start(h,std::move(request));
        } else if(id==LOCAL_COMMIT && !localLog && IsWindowEnabled(GetDlgItem(h,LOCAL_COMMIT))) {
            auto message=toUtf8(summary(h));
            auto body=text(h,LOCAL_BODY);
            if(!body.empty())message+="\n\n"+toUtf8(body);
            Json q={{"op","commit"},{"version",version},{"count",localView.selection},{"author",author},{"email",email},{"files",Json::array()}};
            if(!localView.amendSha.empty()) {
                q["op"]="amend";q["sha"]=localView.amendSha;
                message.erase(std::remove(message.begin(),message.end(),'\r'),message.end());
                q["originalAuthor"]=localView.undo.at("author");
                if(!messageChanged(h))message=localView.undo.value("message","");
            }
            for(auto& person:people) {
                if(credited(body,person)) {
                    set(h,STATUS,duplicateNotice);SetFocus(GetDlgItem(h,CREDIT_EDIT));return true;
                }
                q["creditEmails"].push_back(toUtf8(person.email));
            }
            q["message"]=appendCredits(std::move(message),people);
            LargeReview large;
            if(!large.indices.empty()) {
                auto answer=DialogBoxParamW(app,MAKEINTRESOURCEW(LARGE_DIALOG),h,LargeReview::window,(LPARAM)&large);
                if(answer==LARGE_EXCLUDE) {
                    for(auto index:large.indices) {
                        auto name=rows.at(index).value("path","");
                        localView.choices[name]=false;
                        localView.parts.erase(name);
                    }
                    updateSelection(h);
                    set(h,STATUS,L"已取消勾选 "+displayCount(large.indices.size())+L" 个大文件，暂存内容和工作区保持不变");
                }
                if(answer!=IDOK)return true;
            }
            for(const auto& row:rows)if(localView.chosen(row)) {
                Json item={{"path",row.at("path")},{"staged",row.at("staged")}};
                if(row.contains("largeBytes"))item["reviewBytes"]=row.at("largeBytes");
                if(row.contains("moduleHead"))item["moduleHead"]=row.at("moduleHead");
                if(auto part=localView.parts.find(row.value("path",""));part!=localView.parts.end()) {
                    item["lines"]=part->second.keys;item["preview"]=part->second.preview;
                }
                q["files"].push_back(std::move(item));
            }
            q["signingPolicy"]=signingPolicy;
            q["signOff"]=localView.signOff;
            if(emptyCommit())q["emptyCommit"]=true;
            auto push=commitPushJob();
            if(push)q["pushPlan"]=push->query;
            else if(pushPreference() && localView.amendSha.empty())
                q["pushSkipped"]=fetching.job?"抓取尚未结束":origin.value("behind",0)?"分支落后于远程":"请核对跟踪设置";
            auto answer=DialogBoxParamW(app,MAKEINTRESOURCEW(COMMIT_DIALOG),h,confirmCommit,(LPARAM)&q);
            if(answer==CF_REVIEW)filterCommand(h,CF_REVIEW);
            if(answer==IDOK) {
                if(q.contains("pushPlan")) {
                    if(!push || !sameCommitPush(*push)) {
                        set(h,STATUS,L"账号或目标已变化，请重新确认提交和推送");return true;
                    }
                    q["commitCheckout"]=checkout;
                    pendingCommitPush=std::move(push);
                    q.erase("pushPlan");
                }
                q["confirmed"]=true;
                start(h,std::move(q));
            }
        }
        return true;
    }
} desktop;
void refreshStageControls(HWND h){desktop.stageControls(h);}

HMENU commitMenu(size_t row,CommitTagMenu& tagMenu) {
    auto menu=CreatePopupMenu();
    auto add=[&](int id,const wchar_t* caption,bool enabled=true) {
        AppendMenuW(menu,MF_STRING|(enabled?MF_ENABLED:MF_GRAYED),id,caption);
    };
    if(localView.commits.contains(int(row))) {
        auto pick=L"拣选 "+displayCount(localView.commits.rows.size())+L" 个提交…";
        bool hasBase=desktop.branches.size()>1 || rows.at(*localView.commits.rows.rbegin()).value("parents",0)>0;
        add(LOG_PICK,pick.c_str(),!localView.detached && localView.amendSha.empty() &&
            (localView.incoming?localView.comparing():hasBase));
        auto squash=L"压缩 "+displayCount(localView.commits.rows.size())+L" 个提交…";
        add(LOG_SQUASH,squash.c_str(),!localView.detached && !localView.comparing() &&
            localView.amendSha.empty() && localView.undo.is_object());
        auto reorder=L"重排 "+displayCount(localView.commits.rows.size())+L" 个提交…";
        add(LOG_REORDER,reorder.c_str(),historyDrag.allowed() && localView.commits.rows.size()<rows.size());
        AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
        auto label=L"复制 "+displayCount(localView.commits.rows.size())+L" 个提交 ID\tCtrl+C";
        add(LOG_COPY,label.c_str());
        if(localView.summary.rangeInfo.is_object())add(LOG_INCLUDED,L"查看比较范围…",!desktop.task.valid());
        add(LOG_PEOPLE,L"查看所选提交的署名…");
        if(!localView.commits.contiguous())add(LOG_FILL,L"补齐中间提交");
        add(LOG_ONLY,L"仅选择此提交");return menu;
    }
    if(desktop.canUndoRebase() && rows.at(row).at("sha")==desktop.version.at("head"))
        add(UNDO_REBASE,L"撤销上次变基…");
    if(localView.undo.is_object() && rows.at(row).at("sha")==localView.undo.at("sha")) {
        if(desktop.rewriteReceipt.is_object() && !desktop.rewriteReceipt.value("rebase",false) && !localView.comparing() && localView.amendSha.empty())
            add(LOG_UNDO_REWRITE,desktop.rewriteReceipt.value("reorder",false)?L"撤销上次重排…":L"撤销上次压缩…");
        if(localView.undo.contains("message"))add(LOG_AMEND,localView.amendSha.empty()?L"修改最近提交…":L"取消修改");
        if(localView.amendSha.empty())add(LOG_UNDO,L"撤销最近提交…",!fetching.visible());
    }
    bool own=!localView.incoming && !localView.detached;
    add(LOG_RESET,L"重置到此提交…",!localView.comparing() && localView.amendSha.empty() &&
        localView.undo.is_object() && rows.at(row).at("sha")!=desktop.version.at("head"));
    add(LOG_CHECKOUT,L"检出此提交…",!localView.comparing() && localView.amendSha.empty() &&
        rows.at(row).at("sha")!=desktop.version.at("head"));
    add(LOG_REVERT,L"还原此提交的更改…",own);
    add(LOG_REORDER,L"重排此提交…",historyDrag.allowed());
    add(LOG_BRANCH,L"从此提交创建分支…",own && desktop.branchTips.contains(desktop.version.value("branch","")));
    add(TAG_CREATE,L"创建标签…",own);
    auto group=localView.byCommit.find(rows.at(row).value("sha",""));
    bool tagged=group!=localView.byCommit.end();
    if(tagged) {
        bool publish=!localView.detached && desktop.origin.contains("repo") && selected>=0 && !accounts.at(selected).contains("sshRepo");
        tagMenu.append(menu,group->second,LOG_TAGS,L"查看标签详情",true,desktop.revision);
        tagMenu.append(menu,group->second,TAG_PUSH,L"发布标签到 origin",publish,desktop.revision);
        tagMenu.append(menu,group->second,TAG_DELETE,L"删除本地标签",own,desktop.revision);
    }
    add(LOG_PICK,own?L"拣选到其他分支…":L"拣选提交…",own?(desktop.branches.size()>1 || rows.at(row).value("parents",0)>0):
        localView.comparing() && desktop.branchTips.contains(desktop.version.value("branch","")));
    AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
    add(LOG_PEOPLE,L"查看提交署名…");
    add(LOG_COPY,L"复制提交 ID\tCtrl+C");
    if(tagged)tagMenu.append(menu,group->second,LOG_COPY_TAGS,L"复制标签名",true,desktop.revision);
    if(!tagged || group->second.size()>1)add(LOG_COPY_TAGS,tagged?L"复制全部标签名":L"复制标签名",tagged);
    historyLinkMenu(menu,!mygh::historyUrl(desktop.origin.value("repo",""),rows.at(row)).empty(),false);
    return menu;
}
#include "contributors.inc"
#include "range_details.inc"
#include "file_menu.inc"
#include "binary_preview.inc"
#include "file_jump.inc"
#include "commit_jump.inc"
#include "stash_catalog.inc"
#include "merge_overview.inc"
void showCommitMenu(HWND h,LPARAM point,bool toolbar) {
    if(!localLog || !localMode || desktop.busy() || rows.empty())return;
    POINT pt{};
    int row;
    if(toolbar) {
        RECT bounds{};GetWindowRect(GetDlgItem(h,LOG_ACTIONS),&bounds);
        pt={bounds.right,bounds.bottom};
        row=int(send(h,ITEMS,LB_GETCURSEL));
    } else row=contextRow(h,ITEMS,point,pt);
    if(row<0 || size_t(row)>=rows.size())return;
    auto sha=rows.at(row).at("sha");
    auto opened=generation;
    CommitTagMenu tags;
    auto menu=commitMenu(row,tags);
    auto command=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY|TPM_RIGHTBUTTON|(toolbar?TPM_RIGHTALIGN:0),pt.x,pt.y,0,h,nullptr);
    DestroyMenu(menu);
    if(!command || opened!=generation || !localLog || size_t(row)>=rows.size() || rows.at(row).at("sha")!=sha)return;
    if(auto choice=tags.choices.find(command);choice!=tags.choices.end()) {
        if(row==desktop.cursor)desktop.chooseTag(h,choice->second);
        return;
    }
    if((command==LOG_WEB || command==LOG_COPY_WEB) && row!=desktop.cursor)return;
    if(command==LOG_SQUASH)desktop.squashAnchor=sha.get<std::string>();
    if(command==LOG_INCLUDED)showRangeDetails(h,false);
    else if(command==LOG_PEOPLE)showContributors(h,row);
    else if(command==LOG_COPY)desktop.copyCommits(h);
    else if(command==LOG_ONLY)desktop.selectCommits(h,row,{},row);
    else if(command==LOG_FILL)desktop.fillCommitRange(h);
    else if(command==UNDO_REBASE)desktop.undoRebase(h);
    else desktop.historyAction(h,command);
}

int popup(HWND h,int id,HMENU menu) {
    RECT r{};GetWindowRect(GetDlgItem(h,id),&r);
    int choice=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY,r.left,r.bottom,0,h,nullptr);
    DestroyMenu(menu);return choice;
}
std::wstring menuText(std::wstring name) {
    for(size_t n=0;(n=name.find(L'&',n))!=std::wstring::npos;n+=2)name.insert(n,1,L'&');
    return name;
}
bool initialBranch() {
    return desktop.version.is_object() && desktop.version.contains("head") &&
        desktop.version.value("head","").empty() && !desktop.version.value("branch","").empty();
}
bool canNewBranch() {
    return !localView.merging() && (initialBranch() || localView.detached ||
        (desktop.version.is_object() && desktop.branchTips.contains(desktop.version.value("branch",""))));
}
const wchar_t* branchNameProblem(const std::string& name,const Json& branches=desktop.branches) {
    if(name.empty())return L"请填写分支名称。";
    if(!mygh::validBranchName(name) || name=="@" || name.starts_with("refs/"))
        return L"名称无效。请检查空格、连续的点或斜杠等字符。";
    for(const auto& branch:branches) {
        const auto& other=branch.get_ref<const std::string&>();
        if(name==other)return L"已有同名本地分支，请换一个名称。";
        if(name.starts_with(other+"/") || other.starts_with(name+"/"))
            return L"分支路径与已有分支冲突，请换一个名称。";
    }
    return nullptr;
}
struct BranchForm {
    bool rename=false;
    std::string current,name,startPoint;
    bool first=false;
    void validate(HWND h) {
        name=readField(h,NEW_BRANCH);
        auto error=branchNameProblem(name);
        if(rename && name==current)error=L"请输入新的本地分支名称。";
        if(!error && rename && CompareStringOrdinal(wide(name).c_str(),-1,wide(current).c_str(),-1,TRUE)==CSTR_EQUAL)
            error=L"仅改动大小写时，请先改为另一个名称。";
        if(!error && rename) {
            auto it=desktop.messages.find({desktop.draftKey.first,name});
            if(it!=desktop.messages.end() && !it->second.empty())
                error=L"该名称下已有提交草稿，请选择其他名称。";
        }
        enabled(h,IDOK,!error);
        set(h,INFO,error?error:first?L"只更改首次提交使用的分支名。保留暂存区和工作区，不生成提交。":
            rename && desktop.originBranches.contains(current)?
                L"仅修改本地名称，上游仍为 origin/"+wide(desktop.originBranches.value(current,""))+L"。远程分支不会重命名。":
            rename?L"仅修改本地名称。保留文件、提交和现有上游设置，远程分支不会重命名。":
            !startPoint.empty()?L"将从所选提交创建并切换到新的本地分支。当前分支的历史保持不变。":
            L"基于当前提交创建并切换。本地更改将保留在工作区中。");
    }
};
INT_PTR CALLBACK branchProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    auto form=reinterpret_cast<BranchForm*>(GetWindowLongPtrW(h,DWLP_USER));
    if(msg==WM_INITDIALOG) {
        styleDialog(h);form=reinterpret_cast<BranchForm*>(l);
        SetWindowLongPtrW(h,DWLP_USER,l);
        send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
        set(h,HEADING,(form->rename?L"重命名  ":L"新建分支，基于  ")+wide(form->current));
        if(!form->startPoint.empty()) {
            SetWindowTextW(h,L"从此提交创建分支");
            set(h,HEADING,L"从 "+wide(form->startPoint.substr(0,8))+L" 创建    ·    "+wide(form->current));
        } else if(form->first) {
            SetWindowTextW(h,L"设置初始分支");set(h,IDOK,L"使用此名称");
            set(h,HEADING,L"首次提交的分支    ·    "+wide(form->current));
            set(h,NEW_BRANCH,wide(form->name.empty()?form->current:form->name));
        } else if(form->rename) {
            SetWindowTextW(h,L"重命名本地分支");set(h,IDOK,L"重命名");
            set(h,NEW_BRANCH,wide(form->current));
        } else if(!form->name.empty())set(h,NEW_BRANCH,wide(form->name));
        send(h,NEW_BRANCH,EM_SETCUEBANNER,TRUE,(LPARAM)L"例如 feature/navigation");
        form->validate(h);
        if(form->rename){SetFocus(GetDlgItem(h,NEW_BRANCH));send(h,NEW_BRANCH,EM_SETSEL,0,-1);return FALSE;}
        return TRUE;
    }
    if(msg==WM_DRAWITEM)return repositoryDivider(w,l);
    if(msg==WM_COMMAND && form && LOWORD(w)==NEW_BRANCH && HIWORD(w)==EN_CHANGE){form->validate(h);return TRUE;}
    if(msg==WM_COMMAND && form && LOWORD(w)==IDOK) {
        form->validate(h);
        if(!IsWindowEnabled(GetDlgItem(h,IDOK)))return TRUE;
        EndDialog(h,IDOK);return TRUE;
    }
    if(msg==WM_COMMAND && LOWORD(w)==IDCANCEL){EndDialog(h,IDCANCEL);return TRUE;}
    return FALSE;
}
void branchFromHistory(HWND h,const Json& row) {
    if(!desktop.branchTips.contains(desktop.version.value("branch","")) || !desktop.canLeaveAmend(h))return;
    BranchForm form{false,row.value("title",""),{},row.value("sha","")};
    if(DialogBoxParamW(app,MAKEINTRESOURCEW(BRANCH_DIALOG),h,branchProc,(LPARAM)&form)==IDOK)
        desktop.start(h,{{"op","checkout"},{"version",desktop.version},{"target",form.name},
            {"startPoint",form.startPoint},{"confirmed",true}});
}
#include "repository_actions.inc"
#include "branch_start.inc"
#include "new_worktree.inc"
#include "rename_worktree.inc"
#include "remove_worktree.inc"
#include "pull_checks.inc"
#include "branch_pulls.inc"
#include "branch_actions.inc"
#include "branch_badge.inc"
#include "check_popover.inc"
#include "picker.inc"
#include "default_update.inc"
#include "pick_destination.inc"
#include "pull_preview.inc"
bool PatchView::currentSource(HWND h) const {
    if(lineSource.repo.empty() || !IsWindowVisible(GetDlgItem(h,PATCH_VIEW)))return false;
    int row=int(send(h,LOG_FILES,LB_GETCURSEL));
    if(row<0)return false;
    if(independent) {
        auto view=reinterpret_cast<PullPreview*>(GetWindowLongPtrW(h,DWLP_USER));
        return view && &view->patch==this && row==view->index && !view->task.valid() && !view->pending.is_object() &&
            view->repo==lineSource.repo && view->publishedTip==lineSource.tip && view->fileAt(row).gitPath()==lineSource.path;
    }
    if(this!=&patchView || desktop.task.valid() || !localLog || localView.stash || localView.commits.multiple() ||
       desktop.fileIndex!=row || desktop.origin.value("repo","")!=lineSource.repo ||
       size_t(desktop.cursor)>=rows.size() || localView.summary.sha!=lineSource.tip)return false;
    const auto& commit=rows.at(desktop.cursor);
    return commit.value("onOrigin",false) && commit.value("sha","")==lineSource.tip &&
           fileTarget(LOG_FILES,row).gitPath()==lineSource.path;
}
#include "repository_account_picker.inc"
#include "new_repository.inc"
#include "publish.inc"
void toolbarMenu(HWND h,int id) {
    if(desktop.task.valid())return;
    if(id==BRANCH_PICK && !localMode) {
        int at=overviewIndex();
        if(at>=0) {
            remember(h);history.push_back({{"op","branches"},{"repo",history.at(at).at("repo")}});
            refresh(h);
        }
        return;
    }
    if(localMode && (id==BRANCH_PICK || id==REPOSITORY)){pickLocal(h,id);return;}
    HMENU menu=CreatePopupMenu();
    auto add=[&](int command,const std::wstring& label,bool checked=false){
        AppendMenuW(menu,MF_STRING|(checked?MF_CHECKED:0),command,menuText(label).c_str());
    };
    auto separator=[&]{AppendMenuW(menu,MF_SEPARATOR,0,nullptr);};
    if(id==REPOSITORY) {
        add(CREATE_REPO,L"新建仓库…");add(GIT_CLONE,L"克隆仓库…");add(LOCAL_OPEN,L"打开本地仓库…");
        if(localMode)add(LOCAL_INFO,L"在资源管理器中查看");
        if(!repoLibrary.paths.empty())add(RECENT_LOCAL,L"全部本地仓库…");
        if(!repoLibrary.recent.empty())separator();
        int n=2000;
        for(auto& path:repoLibrary.recent)add(n++,repositoryTitle(path)+L"    ·    "+wide(path),localMode && path==desktop.path);
        separator();add(WORKBENCH,selected<0?L"返回欢迎页":L"返回 GitHub 工作台");
    } else {
        int n=2000;
        for(const auto& profile:accounts){add(n,wide(display(profile))+L"    ·    "+routeName(profile),n-2000==selected);++n;}
        if(!accounts.empty())separator();
        if(localMode && !accounts.empty())add(REPO_ACCOUNT,L"切换仓库账号…\tCtrl+Shift+K");
        add(QUICK_LOGIN,L"登录 GitHub…");add(NEW_ACCOUNT,L"添加 Token 或 SSH…");
        if(selected>=0)add(EDIT_ACCOUNT,L"当前账号设置…");
        add(APP_OPTIONS,L"选项…\tCtrl+,");add(APP_APPEARANCE,L"外观…\tCtrl+Shift+Y");add(ACCOUNT_CENTER,L"账号管理…");add(ROUTE_CENTER,L"代理管理…");separator();
        if(selected>=0 && !accounts.at(selected).contains("sshRepo"))add(AUTHORIZE,L"授权其他应用…");
        if(selected>=0)add(EXPORT_ZIP,L"导出加密 ZIP…");
        add(IMPORT_ZIP,L"从加密备份恢复…");
        add(DAV_SYNC,L"WebDAV 同步…");
    }
    auto choice=popup(h,id,menu);
    if(choice==REPO_ACCOUNT && id==ACCOUNTS && localMode)switchRepositoryAccount(h);
    else if(choice>=2000) {
        if(id==REPOSITORY)desktop.open(h,repoLibrary.recent.at(choice-2000));
        else {remember(h);selectAccount(h,choice-2000);}
    } else if(choice==WORKBENCH)selectAccount(h,selected);
    else if(choice==LOCAL_INFO)repositoryCommand(h,LIB_REVEAL,desktop.path);
    else if(choice)SendMessageW(h,WM_COMMAND,choice,0);
}

#include "edit_selection.inc"
struct MenuEntry {
    int command;
    std::wstring title,shortcut;
    bool enabled;
};
bool isMenuEditor(HWND h,HWND field) {
    if(!field || GetParent(field)!=h || !IsWindowVisible(field) || !IsWindowEnabled(field))return false;
    int id=GetDlgCtrlID(field);
    return workspaceInput(id) || id==COMPARE_QUERY;
}
std::vector<MenuEntry> menuEntries(HWND h,int id,EditSelection* opened=nullptr) {
    std::vector<MenuEntry> entries;
    auto add=[&](int command,std::wstring title,bool on=true) {
        auto tab=title.find(L'\t');
        entries.push_back({command,title.substr(0,tab),tab==title.npos?ShortcutGuide::keysFor(command):title.substr(tab+1),on});
    };
    auto separator=[&]{entries.push_back({});};
    auto focus=GetFocus();
    if(TitleBar::menuFocused(h) || focus==GetDlgItem(h,MENU_PANE))focus=titleBar.beforeMenu;
    bool title=focus==GetDlgItem(h,LOG_SUBJECT);
    bool note=localLog && (title || focus==GetDlgItem(h,LOG_MESSAGE)) && IsWindowVisible(focus);
    auto& field=commitLinks.field(title?LOG_SUBJECT:LOG_MESSAGE);
    bool diff=focus==GetDlgItem(h,PATCH_VIEW) && IsWindowVisible(focus);
    bool input=isMenuEditor(h,focus);
    switch(id) {
        case MENU_FILE:
            add(CREATE_REPO,L"新建仓库…");separator();
            add(GIT_CLONE,L"克隆仓库…");
            add(LOCAL_OPEN,L"添加本地仓库…");add(REPOSITORY,L"切换仓库…");
            add(LIB_CLEAR,L"清空最近记录",!repoLibrary.recent.empty() || !repoLibrary.locations.empty());
            separator();add(WORKBENCH,selected<0?L"返回欢迎页":L"GitHub 工作台");
            add(ACCOUNTS,L"账号与代理…");add(APP_OPTIONS,L"选项…");add(APP_APPEARANCE,L"外观…");separator();add(IDCANCEL,L"退出");break;
        case MENU_EDIT: {
            auto target=EditSelection::read(h,focus);
            bool draft=input && (focus==GetDlgItem(h,LOCAL_SUMMARY) || focus==GetDlgItem(h,LOCAL_BODY));
            DWORD first=0,last=0;
            if(input)SendMessageW(focus,EM_GETSEL,WPARAM(&first),LPARAM(&last));
            bool selection=input && first!=last;
            add(WM_UNDO,L"撤销\tCtrl+Z",input && SendMessageW(focus,EM_CANUNDO,0,0));
            add(DRAFT_REDO,L"重做\tCtrl+Y",draft && SendMessageW(focus,EM_CANREDO,0,0));
            separator();add(WM_CUT,L"剪切\tCtrl+X",selection);
            if(target.history) {
                auto label=target.commits.size()>1?L"复制所选提交 ID":L"复制提交 ID";
                add(EDIT_COPY_COMMITS,std::wstring(label)+L"\tCtrl+C",target.canCopy());
            } else if(target.source) {
                auto prefix=std::wstring(target.batch?L"复制选中项的":L"复制");
                add(FILE_COPY_RELATIVE,prefix+L"相对路径\tCtrl+C",target.canCopy());
                add(FILE_COPY_FULL,prefix+L"完整路径\tCtrl+Alt+C",target.canCopy());
                if(!target.file.oldPath.empty())add(FILE_COPY_OLD,L"复制原相对路径");
            } else if(note)add(LOG_COPY_MESSAGE,L"复制\tCtrl+C",field.hasSelection(h));
            else add(diff?DIFF_COPY_TEXT:WM_COPY,L"复制\tCtrl+C",diff?patchView.hasTextSelection():selection);
            if(note)add(LOG_COPY_REFERENCE,L"复制链接地址",field.selectedLink(h)>=0);
            add(WM_PASTE,L"粘贴\tCtrl+V",input && IsClipboardFormatAvailable(CF_UNICODETEXT));
            if(note)add(LOG_SELECT_MESSAGE,title?L"全选提交标题\tCtrl+A":L"全选提交说明\tCtrl+A",!field.content.empty());
            else if(diff)add(DIFF_SELECT_TEXT,patchView.split()?L"全选此栏代码":L"全选差异代码",
                patchView.nextCodeRow(0,1,patchView.rightSide)>=0);
            else if(input)add(EDIT_SELECT_TEXT,L"全选文本\tCtrl+A",GetWindowTextLengthW(focus)>0);
            else if(target.history)add(EDIT_SELECT_COMMITS,L"全选已加载的提交\tCtrl+A",target.canCopy());
            else if(target.changes() && !localView.merging()) {
                add(FILE_SELECT_ALL,L"选中全部可见行",!changeList.indices.empty());
                add(LOCAL_TOGGLE,L"切换选中项的勾选状态",target.index>=0);
                add(PICK_ALL,L"切换全部可见文件",IsWindowEnabled(GetDlgItem(h,PICK_ALL)));
            }
            separator();
            add(DIFF_FIND,patchView.selectedQuery()?L"查找所选代码":L"在差异中查找",IsWindowVisible(GetDlgItem(h,PATCH_VIEW)));
            if(opened)*opened=std::move(target);
            break;
        }
        case MENU_VIEW:
            if(localLog)add(LOG_JUMP,L"查找提交…",canJumpToCommit());
            if(localLog || localView.stash)add(FILE_JUMP,L"定位变更文件…",canJumpToFile(h) ||
                (localView.readingCommit() && !localView.files.empty() && !desktop.busy()));
            else add(CF_TOGGLE_BAR,changeList.open?L"隐藏变更筛选栏":L"显示变更筛选栏");
            add(DIFF_OPTIONS,L"差异选项…",IsWindowVisible(GetDlgItem(h,PATCH_VIEW)));
            add(DIFF_FIND,patchView.selectedQuery()?L"查找所选代码":L"在差异中查找",IsWindowVisible(GetDlgItem(h,PATCH_VIEW)));
            separator();
            add(REPOSITORY,L"仓库列表…");add(BRANCH_PICK,L"分支列表…",!desktop.branches.empty());
            add(WORKTREE_PICK,L"工作树列表…");
            add(LOCAL_SUMMARY,L"转到提交摘要",desktop.canFocusSummary());
            add(LOCAL_CHANGES,L"变更");add(LOCAL_HISTORY,L"历史记录");
            add(STASH_VIEW,localView.stash?L"隐藏已搁置的更改":L"显示已搁置的更改",!localView.stashes.empty());
            add(STASH_CHOOSE,L"查找搁置记录…",!localLog && !localView.stashes.empty() && !desktop.busy() && !localView.merging());
            add(VIEW_FULLSCREEN,fullScreen.active?L"退出全屏":L"进入全屏");
            separator();
            add(VIEW_ZOOM_RESET,L"重置缩放   "+workspaceZoom.caption());
            add(VIEW_ZOOM_IN,L"放大",workspaceZoom.requested<prefs::zoomLevels.back());
            add(VIEW_ZOOM_OUT,L"缩小",workspaceZoom.requested>prefs::zoomLevels.front());
            separator();add(PANE_SHRINK,L"缩窄当前栏");add(PANE_EXPAND,L"加宽当前栏");
            add(PANE_RESET,panes.spec(panes.active(panes.lastControl)).reset);
            separator();add(RELOAD,L"刷新");break;
        case MENU_REPO:
            add(GIT_FETCH,L"抓取 origin",desktop.origin.contains("repo"));
            add(SYNC_PREVIEW,L"预览同步文件…",canPreviewSync());
            add(GIT_PULL,L"拉取 origin（仅快进）",!desktop.syncBranch().empty() && !localView.merging() && !localView.detached && desktop.origin.contains("repo"));
            if(desktop.syncAction()==PUBLISH_REPO)add(PUBLISH_REPO,L"发布仓库…\tCtrl+P");
            else add(GIT_PUSH,L"推送当前分支…",!desktop.syncBranch().empty() && !localView.merging() && !localView.detached && desktop.origin.contains("repo") && !desktop.version.value("head","").empty());
            if(localLog && !localView.pendingTags.empty())
                add(TAG_PENDING,L"待发布标签…  ("+displayCount(localView.pendingTags.size())+L")",desktop.canPublishPending());
            separator();
            if(repoLibrary.isPinned(desktop.path))add(LIB_UNPIN,L"取消置顶");
            else add(LIB_PIN,L"置顶仓库",repoLibrary.contains(desktop.path));
            add(LIB_ALIAS,repoLibrary.aliases.contains(desktop.path)?L"更改仓库别名…":L"创建仓库别名…");
            if(repoLibrary.aliases.contains(desktop.path))add(LIB_RESET,L"移除别名");
            add(LIB_REMOVE,L"移除仓库…");
            add(TREE_NEW,L"新建工作树…",canAddWorktree());
            if(hasTreeArchives())add(TREE_RESTORE,L"恢复已移除的工作树…",!localView.merging() && localView.amendSha.empty());
            add(LFS_CHECKOUT,L"检出 Git LFS 原件…",!localView.merging() && !localView.detached);
            add(REPO_ACCOUNT,L"切换仓库账号…",canSwitchRepositoryAccount());
            add(REPOSITORY_SETTINGS,L"仓库设置…");
            separator();
            add(LIB_WEB,L"在 GitHub 上查看",desktop.origin.contains("repo"));
            add(FORK_ISSUE,L"在 GitHub 新建议题…",desktop.origin.contains("repo"));
            add(TOOL_SHELL,(L"在 "+std::wstring(ExternalTools::terminal(preferences.commandPrompt))+L" 中打开").c_str());
            add(LOCAL_INFO,L"在资源管理器中显示");
            add(TOOL_EDITOR,externalTools.editorCaption());
            add(TOOL_ONCE,L"打开方式…");
            separator();
            add(LOG_COPY,localView.commits.multiple()?L"复制所选提交 ID":L"复制提交 ID",localLog && !rows.empty());
            add(LOG_ACTIONS,localView.commits.multiple()?L"选择操作…":L"提交操作…",localLog && !rows.empty());
            if(!localLog) {
                add(LOG_AMEND,localView.amendSha.empty()?L"修改最近提交…":L"取消修改",localView.undo.contains("message"));
                add(LOG_UNDO,L"撤销最近提交…",!fetching.visible() && localView.undo.is_object() && localView.amendSha.empty());
            }
            add(LOCAL_STAGE,text(h,LOCAL_STAGE).c_str(),IsWindowEnabled(GetDlgItem(h,LOCAL_STAGE)));
            if(!localView.merging() && !localView.detached && fileList(ITEMS)) {
                add(DISCARD_ALL,L"丢弃全部变更…",!rows.empty());
                add(DISCARD_RESTORE,L"恢复上次丢弃…");
            }
            add(LOCAL_COMMIT,localView.merging()?text(h,LOCAL_COMMIT).c_str():localView.detached?L"从此提交新建分支…":localView.pushAfterCommit?L"提交并推送…\tCtrl+Enter":desktop.emptyCommit()?L"创建空提交…\tCtrl+Enter":localView.amendSha.empty()?L"提交勾选的文件…\tCtrl+Enter":L"修改最近提交…\tCtrl+Enter",!localLog && IsWindowEnabled(GetDlgItem(h,LOCAL_COMMIT)));break;
        case MENU_BRANCH:
            if(localView.merging()) {
                add(MERGE_OVERVIEW,std::wstring(localView.overviewTitle())+L"…",localView.canContinue());
                if(localView.externalSequence() && !localView.remaining())break;
                add(LOCAL_COMMIT,text(h,LOCAL_COMMIT).c_str(),localView.canContinue());
                if(!localView.externalSequence()){separator();add(MERGE_ABORT,L"中止合并…",localView.canContinue());}
                break;
            }
            if(localView.detached && !desktop.returnBranch.empty())add(RETURN_BRANCH,L"返回 "+wide(desktop.returnBranch));
            add(NEW_BRANCH,initialBranch()?L"设置初始分支…":L"新建分支…",canNewBranch());
            add(BRANCH_RENAME,L"重命名当前分支…",!localView.detached && !desktop.branches.empty());
            add(BRANCH_DELETE,L"删除已合并的本地分支…",!localView.detached && desktop.branches.size()>1);
            separator();
            add(BRANCH_PICK,L"切换分支…",!desktop.branches.empty());
            {
                auto source=defaultUpdateChoice();
                auto label=source.is_object()?wide(source.value("target","")):std::wstring(L"默认分支");
                if(source.is_object() && source.at("kind")=="parent")label=L"上游 "+label;
                add(BRANCH_UPDATE,L"从 "+label+L" 更新…",!defaultUpdateProblem(source));
            }
            add(LOG_COMPARE,L"选择比较分支…",localView.canCompare);
            add(PR_PREVIEW,desktop.forkParent().is_object()?L"预览 origin 分支差异…":L"预览拉取请求…",canPreviewPull());
            {
                BranchTarget current{desktop.version.value("branch","")};
                auto badge=branchPulls.current();
                add(BRANCH_COMPARE_WEB,L"在 GitHub 上比较分支",!localView.detached && current.allows(BRANCH_COMPARE_WEB));
                add(BRANCH_WEB,L"在 GitHub 上查看分支",!localView.detached && current.allows(BRANCH_WEB));
                if(branchPulls.canInspect())add(BRANCH_CHECKS,L"查看拉取请求检查…");
                if(badge && badge->count==1)add(BRANCH_PULL_WEB,L"在 GitHub 查看拉取请求 "+badge->caption()+L"\tCtrl+R");
                add(BRANCH_PULLS,badge && badge->count>1?L"查看此分支的拉取请求…\tCtrl+R":L"查看此分支的拉取请求…",
                    current.allows(BRANCH_PULLS));
                std::wstring create=desktop.forkParent().is_object()?L"向上游创建拉取请求…":L"在 GitHub 比较并创建拉取请求…";
                add(PULL_COMPARE,create+(badge?L"":L"\tCtrl+R"),!pullCompareUrl().empty());
            }
            separator();
            add(BRANCH_MERGE,L"合并到当前分支…",!localView.detached && !desktop.branches.empty());
            add(BRANCH_SQUASH,L"压缩合并到当前分支…",!localView.detached && !desktop.branches.empty());
            add(BRANCH_REBASE,L"变基当前分支…",!localView.detached && localView.amendSha.empty() && localView.canCompare);
            if(desktop.hasPausedRebase()) {
                add(REBASE_RESUME,L"继续变基…",localView.amendSha.empty());
                add(REBASE_FORGET,L"放弃变基草稿…");
            }
            if(desktop.canUndoRebase())add(UNDO_REBASE,L"撤销上次变基…");
            if(historyNotice.canUndo(UNDO_PICK))add(UNDO_PICK,L"撤销上次拣选…");
            separator();
            add(DISCARD_ALL,L"丢弃全部变更…",!localView.detached && fileList(ITEMS) && !rows.empty());
            add(STASH_SAVE,L"搁置全部更改…",!localView.detached && desktop.changeCount && !desktop.version.value("head","").empty());break;
        case MENU_HELP:
            add(MENU_HELP,L"使用说明");add(SHORTCUT_GUIDE,L"键盘快捷键…");separator();add(BRAND,L"关于 MyGitHub");break;
    }
    return entries;
}
void menuCommand(HWND h,int choice,const EditSelection* opened=nullptr) {
    if(opened && opened->source && *opened!=EditSelection::read(h,GetFocus()))return;
    if(choice==WORKBENCH)selectAccount(h,selected);
    else if(choice==LOCAL_INFO)repositoryCommand(h,LIB_REVEAL,desktop.path);
    else if(choice==MENU_HELP)browser(h,"https://github.com/ht8-team/my_github#readme");
    else if(choice==BRAND)MessageBoxW(h,L"MyGitHub\nWin32 · C++20 · libgit2\n独立开发的第三方 GitHub 客户端",L"关于 MyGitHub",MB_OK);
    else if(choice==LOCAL_SUMMARY || choice==LOCAL_CHANGES || choice==LOCAL_HISTORY)
        desktop.navigateSection(h,choice);
    else if(choice>=PANE_SHRINK && choice<=PANE_RESET)
        panes.step(h,panes.active(panes.lastControl),choice==PANE_RESET?0:choice==PANE_EXPAND?5:-5);
    else if(choice==NEW_BRANCH)createBranch(h);
    else if(choice==EDIT_COPY_COMMITS || choice==EDIT_SELECT_COMMITS ||
            choice==FILE_COPY_RELATIVE || choice==FILE_COPY_FULL || choice==FILE_COPY_OLD) {
        EditSelection current;
        if(!opened){current=EditSelection::read(h,GetFocus());opened=&current;}
        const auto& target=*opened;
        if(!target.canCopy())return;
        if(choice==EDIT_COPY_COMMITS && target.history)desktop.copyCommits(h);
        else if(choice==EDIT_SELECT_COMMITS && target.history)desktop.selectLoadedCommits(h);
        else if(!target.history)target.copyPath(h,choice);
    }
    else if(choice==LOG_COPY_MESSAGE || choice==LOG_SELECT_MESSAGE || choice==LOG_COPY_REFERENCE) {
        auto id=GetDlgCtrlID(GetFocus());
        if(id==LOG_SUBJECT || id==LOG_MESSAGE)commitLinks.field(id).editAction(h,choice);
    }
    else if(choice==DIFF_COPY_TEXT || choice==DIFF_SELECT_TEXT) {
        auto list=GetDlgItem(h,PATCH_VIEW);
        if(!IsWindowVisible(list))return;
        SetFocus(list);
        if(choice==DIFF_COPY_TEXT)patchView.copyCode(h);
        else patchView.selectCode(list,patchView.rightSide);
    }
    else if(choice==WM_UNDO || choice==DRAFT_REDO || choice==WM_CUT || choice==WM_COPY ||
            choice==WM_PASTE || choice==EDIT_SELECT_TEXT) {
        auto edit=GetFocus();
        if(!isMenuEditor(h,edit))return;
        if(choice==EDIT_SELECT_TEXT)SendMessageW(edit,EM_SETSEL,0,-1);
        else if(choice==DRAFT_REDO) {
            if(edit==GetDlgItem(h,LOCAL_SUMMARY) || edit==GetDlgItem(h,LOCAL_BODY))
                SendMessageW(edit,EM_REDO,0,0);
        } else SendMessageW(edit,choice,0,0);
    }
    else SendMessageW(h,WM_COMMAND,choice,0);
}

#include "menu_pane.inc"
#include "clone_progress_view.inc"
