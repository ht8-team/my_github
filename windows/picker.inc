#include "pull_quick.inc"
#include "pull_dialog.inc"
// A local branch name alone is not evidence that GitHub can compare its tip.
std::string pullCompareUrl() {
    const auto& origin=desktop.origin;
    auto branch=desktop.version.value("branch","");
    if(!origin.contains("repo") || !desktop.branchTips.contains(branch) ||
       origin.value("ahead",-1)!=0 || origin.value("behind",-1)!=0)return {};
    branch=desktop.syncBranch();
    if(branch.empty())return {};
    auto parent=desktop.forkParent();
    if(parent.is_object())return mygh::parentPullUrl(origin.value("repo",""),parent,branch);
    if(desktop.defaultBranch.empty() || branch==desktop.defaultBranch)return {};
    return "https://github.com/"+origin.value("repo","")+"/compare/"+
        mygh::encode(desktop.defaultBranch)+"..."+mygh::encode(branch)+"?expand=1";
}
#include "toolbar_foldout.inc"
#include "repository_status.inc"
#include "repository_tip.inc"
struct Picker {
    int anchor;
    std::vector<std::wstring> entries;
    int current=-1,choice=-1;
    bool hasRemote=false,merge=false,squash=false,deleting=false;
    bool newPick=false,rebase=false,switchAfterPick=true;
    std::vector<std::string> sources;
    size_t localCount=0;
    int requested=-1,running=-1;
    ULONGLONG due=0;
    std::future<LocalResult> task;
    Json request,plan;
    std::optional<RepositoryProfile> preferredProfile;
    void chooseProfile(HWND h,const RepositoryProfile& profile) {
        int index=selectedRow(h);
        if(!repository() || size_t(index)>=entries.size() || status.unavailable(index) ||
           status.owner!=recentOwner() || !profile.matches(toUtf8(entries.at(index))))return;
        preferredProfile=profile;
        choice=index;
        EndDialog(h,REPO_ACCOUNT);
    }
    int selectedRow(HWND h) const {
        auto pos=send(h,PICKER_LIST,LB_GETCURSEL);
        return pos<0?-1:int(send(h,PICKER_LIST,LB_GETITEMDATA,pos));
    }
    BranchTarget branchTarget(int index) const {
        auto target=detailScope.value_or(BranchTarget{});
        target.name=toUtf8(entries.at(index));target.tracking=hasRemote && size_t(index)>=localCount;
        if(detailScope)target.expectedTip=items.at(index).branchHead;
        return target;
    }
    void selectSource(HWND h) {
        if(!merge)return;
        requested=selectedRow(h);
        due=GetTickCount64()+140;
        plan=nullptr;
        enabled(h,IDOK,false);set(h,IDOK,L"继续");
        set(h,INFO,requested<0?L"没有匹配的分支":L"正在检查提交与冲突…");
    }
    void preview(HWND h) {
        if(task.valid()) {
            if(task.wait_for(0s)!=std::future_status::ready)return;
            auto result=task.get();
            if(running==requested && requested==selectedRow(h)) {
                plan=std::move(result.data);
                if(!plan.value("ok",false)){set(h,INFO,wide(plan.value("error","无法预览合并")));return;}
                if(plan.value("mode","")=="current"){set(h,INFO,L"当前分支已包含该来源的全部提交。");return;}
                auto count=std::to_wstring(plan.value("commits",0));
                if(rebase) {
                    bool conflict=plan.contains("conflictSha"),ff=plan.at("mode")=="fastForward";
                    std::wstring summary=ff?L"可直接快进 "+count+L" 个提交，无需重放。":L"将在新基底上重放 "+count+L" 个本地提交。";
                    if(conflict)summary+=L"第 "+std::to_wstring(plan.value("position",0))+L" 个提交有冲突。";
                    else if(!ff)summary+=L"未发现冲突。";
                    set(h,INFO,summary);
                    set(h,IDOK,conflict?L"处理冲突…":ff?L"核对快进…":L"核对变基…");
                    enabled(h,IDOK,true);return;
                }
                size_t conflicts=plan.at("conflicts").size();
                auto summary=L"来源有 "+count+L" 个新提交。";
                if(conflicts)summary+=L"需要处理 "+std::to_wstring(conflicts)+L" 个文件冲突。";
                else if(plan.at("mode")=="fastForward")summary+=L"可直接快进，无需创建合并提交。";
                else summary+=squash?L"未发现冲突，可压缩为一个提交。":L"未发现冲突，可自动合并。";
                set(h,INFO,summary);
                set(h,IDOK,conflicts?L"处理冲突…":L"核对合并…");enabled(h,IDOK,true);
            }
        }
        if(plan.is_object() || requested<0 || size_t(requested)>=sources.size() || GetTickCount64()<due)return;
        running=requested;
        request={{"op","mergePreview"},{"target",sources.at(running)},{"remote",size_t(running)>=localCount},
            {"squash",squash},{"version",desktop.version},{"author",desktop.author},{"email",desktop.email}};
        if(rebase) {
            request["op"]="rebasePreview";request["action"]="rebase";
            auto& tips=request.at("remote").get<bool>()?desktop.trackingTips:desktop.branchTips;
            if(tips.contains(sources.at(running)))request["targetHead"]=tips.at(sources.at(running));
        }
        task=std::async(std::launch::async,[folder=desktop.path,q=request]{return LocalResult{mygh::local(folder,q),{}};});
    }
    #include "pull_list.inc"
    #include "picker_list.inc"
    // Both the toolbar flyout and the inline history list ignore headers
    // and require the release to land on the row where the press began.
    int pointer(HWND dialog,HWND item,UINT msg,WPARAM w,LPARAM l) {
        if(msg==WM_MOUSEMOVE || msg==WM_MOUSELEAVE) {
            int row=msg==WM_MOUSEMOVE?hitRow(dialog,l):-1;
            bool overPin=pinHit(dialog,row,l);
            if(hot!=row || pinHot!=overPin) {
                if(!repoTips.keyboard)repoTips.clear();
                hot=row;pinHot=overPin;InvalidateRect(item,nullptr,FALSE);
                if(pullTab && !quick.keyboard) {
                    if(row<0)quick.leave();else quick.hide();
                }
                if(row>=0) {
                    TRACKMOUSEEVENT track{sizeof track,DWORD(TME_LEAVE|((pullTab || directories() || branchPanel() || anchor==LOG_COMPARE)?TME_HOVER:0)),item,250};
                    TrackMouseEvent(&track);
                }
            }
            return 1;
        }
        if(msg==WM_LBUTTONDOWN || msg==WM_LBUTTONDBLCLK) {
            bool afterPin=std::exchange(lastClickPinned,false);
            pressed=hitRow(dialog,l);
            pinPressed=pinHit(dialog,pressed,l);
            // A pin can move the row under the pointer on the first release.
            if((afterPin || pinPressed) && msg==WM_LBUTTONDBLCLK){pressed=-1;pinPressed=false;return 1;}
            if(pressed>=0) {
                SetFocus(item);SendMessageW(item,LB_SETCURSEL,pressed,0);SetCapture(item);
            }
            return 1;
        }
        if(msg==WM_LBUTTONUP) {
            int prior=std::exchange(pressed,-1);
            bool pin=std::exchange(pinPressed,false);
            if(GetCapture()==item) {
                ReleaseCapture();
                if(prior>=0 && prior==hitRow(dialog,l) && prior==send(dialog,PICKER_LIST,LB_GETCURSEL) &&
                   pin==pinHit(dialog,prior,l)) {
                    if(!pin)return 2;
                    lastClickPinned=true;
                    int index=selectedRow(dialog);
                    if(size_t(index)<items.size())pinSelected(dialog,items[index].pinned?LIB_UNPIN:LIB_PIN);
                }
            }
            return 1;
        }
        if(msg==WM_CAPTURECHANGED || msg==WM_CANCELMODE){pressed=-1;pinPressed=false;}
        return 0;
    }
};
LRESULT CALLBACK pickerKeys(HWND item,UINT msg,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR) {
    auto dialog=GetParent(item);
    auto state=reinterpret_cast<Picker*>(GetWindowLongPtrW(dialog,DWLP_USER));
    if(!state)return DefSubclassProc(item,msg,w,l);
    bool search=GetDlgCtrlID(item)==QUERY;
    bool list=GetDlgCtrlID(item)==PICKER_LIST;
    bool clear=GetDlgCtrlID(item)==PICKER_CLEAR;
    if(search && (msg==WM_IME_STARTCOMPOSITION || msg==WM_IME_ENDCOMPOSITION || msg==WM_KILLFOCUS))
        state->composing=msg==WM_IME_STARTCOMPOSITION;
    if(search && state->composing && (w==VK_ESCAPE || w==VK_RETURN || w==VK_DOWN || w==VK_UP)) {
        if(msg==WM_GETDLGCODE)return DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l);
        if(msg==WM_KEYDOWN)return DefSubclassProc(item,msg,w,l);
    }
    if(clear && trackButtonHover(item,msg))return TRUE;
    if((msg==WM_GETDLGCODE || msg==WM_KEYDOWN) && GetKeyState(VK_CONTROL)>=0 &&
       GetKeyState(VK_SHIFT)>=0 && GetKeyState(VK_MENU)>=0 && !state->composing) {
        bool escape=w==VK_ESCAPE && (search || list || clear) && !state->repoTips.visible && state->quick.index<0 &&
            IsWindowVisible(GetDlgItem(dialog,PICKER_CLEAR));
        bool add=state->repository() && GetDlgCtrlID(item)==PICKER_ADD && w==VK_DOWN;
        bool blank=search && w==VK_RETURN &&
            ((state->repository() && state->search.query.find_first_not_of(L" \t\r\n　")==std::wstring::npos) ||
             (state->branchPanel() && state->search.query.empty() && GetWindowTextLengthW(item)>0));
        if(escape || add || blank || (clear && w==VK_RETURN)) {
            if(msg==WM_GETDLGCODE)return DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l);
            if(!(l&(1L<<30)) && !blank)SendMessageW(dialog,WM_COMMAND,add?PICKER_ADD:PICKER_CLEAR,0);
            return 0;
        }
    }
    // A keyboard action in the repository list belongs to the filtered row.
    // Clicking a different toolbar button still changes panels for the active checkout.
    if(state->repository() && (search || list) && (msg==WM_GETDLGCODE || msg==WM_KEYDOWN) &&
       GetKeyState(VK_CONTROL)<0) {
        bool shift=GetKeyState(VK_SHIFT)<0,alt=GetKeyState(VK_MENU)<0;
        bool toggle=!shift && w=='D',move=shift && (w==VK_UP || w==VK_DOWN);
        if(!alt && !state->composing && (toggle || move)) {
            if(msg==WM_GETDLGCODE)return DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l);
            auto index=state->selectedRow(dialog);
            if(!(l&(1L<<30)) && size_t(index)<state->items.size()) {
                int command=toggle?(state->items[index].pinned?LIB_UNPIN:LIB_PIN):(w==VK_UP?LIB_PIN_UP:LIB_PIN_DOWN);
                SendMessageW(dialog,WM_COMMAND,command,0);
            }
            return 0;
        }
        int action=w=='K' && shift && !alt?REPO_ACCOUNT:
            w=='W' && shift!=alt?(shift?TREE_NEW:WORKTREE_PICK):0;
        if(action) {
            if(msg==WM_GETDLGCODE)return DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l);
            if(!(l&(1L<<30)))SendMessageW(dialog,WM_COMMAND,action,0);
            return 0;
        }
    }
    if(state->toolbar() && (msg==WM_GETDLGCODE || msg==WM_KEYDOWN)) {
        bool ctrl=GetKeyState(VK_CONTROL)<0,shift=GetKeyState(VK_SHIFT)<0;
        int target=ctrl && !shift && w=='W' && GetKeyState(VK_MENU)<0?WORKTREE_PICK:
            ctrl && !shift && w=='B'?BRANCH_PICK:ctrl && !shift && w=='T'?REPOSITORY:0;
        bool create=state->canCreate() && ctrl && shift && w=='N' && !state->pullTab &&
            GetKeyState(VK_MENU)>=0 && !state->composing;
        bool addTree=ctrl && shift && w=='W' && GetKeyState(VK_MENU)>=0 && canAddWorktree();
        bool accept=(list || search) && w==VK_RETURN;
        if(target || create || addTree || accept) {
            if(msg==WM_GETDLGCODE)return DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l);
            if(!(l&(1L<<30))) {
                if(target)SendMessageW(dialog,WM_APP+73,target,0);
                else if(create && list && state->branchPanel() && state->selectedRow(dialog)>=0 &&
                        !initialBranch() && !localView.detached)SendMessageW(dialog,WM_COMMAND,BRANCH_FROM,0);
                else SendMessageW(dialog,WM_COMMAND,addTree?TREE_NEW:create?PICKER_ADD:IDOK,0);
            }
            return 0;
        }
        if((search || list) && !ctrl && !shift && (w==VK_DOWN || w==VK_UP)) {
            int count=int(send(dialog,PICKER_LIST,LB_GETCOUNT));
            int row=int(send(dialog,PICKER_LIST,LB_GETCURSEL));
            if(search || row==(w==VK_DOWN?count-1:0)) {
                if(msg==WM_GETDLGCODE)return DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l);
                bool follow=state->repoTips.keyboard && search && count;
                bool preview=state->quick.keyboard && search && count;
                state->quick.hide();state->repoTips.clear();
                if(search && count) {
                    send(dialog,PICKER_LIST,LB_SETCURSEL,w==VK_DOWN?0:count-1);
                    SetFocus(GetDlgItem(dialog,PICKER_LIST));
                    if(follow)state->describeRepository(dialog,w==VK_DOWN?0:count-1,true);
                    if(preview)state->showQuick(dialog,w==VK_DOWN?0:count-1,true);
                } else if(list) {
                    SetFocus(GetDlgItem(dialog,QUERY));send(dialog,QUERY,EM_SETSEL,0,-1);
                }
                return 0;
            }
        }
    }
    if(state->branchPanel() && (list || search) && (msg==WM_GETDLGCODE || msg==WM_KEYDOWN)) {
        bool copy=list && w=='C' && GetKeyState(VK_CONTROL)<0 && GetKeyState(VK_MENU)>=0 && GetKeyState(VK_SHIFT)>=0;
        bool compare=w=='B' && GetKeyState(VK_CONTROL)<0 && GetKeyState(VK_SHIFT)<0 && GetKeyState(VK_MENU)>=0;
        int command=compare?BRANCH_COMPARE_LOCAL:copy?BRANCH_COPY_NAME:w==VK_F2?BRANCH_RENAME:list && w==VK_DELETE?BRANCH_DELETE:0;
        if(command || w==VK_F1 || (w==VK_ESCAPE && state->repoTips.visible)) {
            if(msg==WM_GETDLGCODE)return DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l);
            if(l&(1L<<30))return 0;
            if(w==VK_F1 && !state->repoTips.keyboard)
                state->describeRepository(dialog,int(send(dialog,PICKER_LIST,LB_GETCURSEL)),true);
            else {
                state->repoTips.clear();
                if(command)SendMessageW(dialog,WM_COMMAND,command,0);
            }
            return 0;
        }
        if(msg==WM_KEYDOWN) {
            bool follow=state->repoTips.keyboard && (w==VK_DOWN || w==VK_UP ||
                (list && (w==VK_HOME || w==VK_END || w==VK_PRIOR || w==VK_NEXT)));
            if(!follow)state->repoTips.clear();
        }
    }
    if((state->directories() || state->branchPanel() || state->pullTab) && search && msg==WM_CONTEXTMENU && l==-1) {
        return send(dialog,PICKER_LIST,WM_CONTEXTMENU,(WPARAM)GetDlgItem(dialog,PICKER_LIST),-1);
    }
    if(state->directories() && (msg==WM_GETDLGCODE || msg==WM_KEYDOWN)) {
        bool ctrl=GetKeyState(VK_CONTROL)<0;
        bool plainList=list && GetKeyState(VK_SHIFT)>=0 && GetKeyState(VK_MENU)>=0;
        int action=state->trees()?
            (w==VK_F2 && !ctrl?TREE_RENAME:w==VK_F5?TREE_REFRESH:plainList && !ctrl && w==VK_DELETE?TREE_REMOVE:
             plainList && ctrl && w=='C'?TREE_COPY_PATH:0):
            plainList && !ctrl && w==VK_F2?LIB_ALIAS:plainList && !ctrl && w==VK_DELETE?LIB_REMOVE:
            plainList && ctrl && w=='C'?LIB_COPY_PATH:
            w==VK_F5?RELOAD:ctrl && w=='N'?CREATE_REPO:ctrl && w=='O'?(GetKeyState(VK_SHIFT)<0?GIT_CLONE:LOCAL_OPEN):
            w==VK_RETURN && GetDlgCtrlID(item)!=PICKER_ADD?IDOK:0;
        if(action || w==VK_F1 || (state->repoTips.visible && w==VK_ESCAPE)) {
            if(msg==WM_GETDLGCODE)return DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l);
            if(l&(1L<<30))return 0;
            auto& tip=state->repoTips;
            if(w==VK_F1 && !tip.keyboard)state->describeRepository(dialog,int(send(dialog,PICKER_LIST,LB_GETCURSEL)),true);
            else {
                if(action!=RELOAD)tip.clear();
                if(action)SendMessageW(dialog,WM_COMMAND,action,0);
            }
            return 0;
        }
        if(msg==WM_KEYDOWN) {
            bool follow=state->repoTips.keyboard && (list || search) &&
                (w==VK_DOWN || w==VK_UP || (list && (w==VK_HOME || w==VK_END || w==VK_PRIOR || w==VK_NEXT)));
            if(!follow)state->repoTips.clear();
        }
    }
    if(state->pullTab && (msg==WM_GETDLGCODE || msg==WM_KEYDOWN)) {
        if(w==VK_F1 || (w==VK_ESCAPE && state->quick.index>=0)) {
            if(msg==WM_GETDLGCODE)return DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l);
            if(l&(1L<<30))return 0;
            if(w==VK_ESCAPE || state->quick.keyboard)state->quick.hide();
            else state->showQuick(dialog,int(send(dialog,PICKER_LIST,LB_GETCURSEL)),true);
            return 0;
        }
        bool follow=list && state->quick.keyboard && (w==VK_DOWN || w==VK_UP || w==VK_HOME ||
            w==VK_END || w==VK_PRIOR || w==VK_NEXT);
        if(msg==WM_KEYDOWN && !follow)state->quick.hide();
    }
    if(state->tabs() && ((w==VK_TAB && GetKeyState(VK_CONTROL)<0) || (state->pullTab && w==VK_F5))) {
        if(msg==WM_GETDLGCODE)return DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l);
        if(msg==WM_KEYDOWN) {
            if(w==VK_TAB)state->switchTab(dialog,!state->pullTab);else state->loadPulls(dialog,1);
            return 0;
        }
    }
    if(search && state->anchor==LOG_PICK && IsWindowVisible(GetDlgItem(dialog,PICK_START)) &&
       (w==VK_DOWN || w==VK_UP) && (msg==WM_GETDLGCODE || msg==WM_KEYDOWN)) {
        if(msg==WM_GETDLGCODE)return DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l);
        SetFocus(GetDlgItem(dialog,PICK_START));return 0;
    }
    if(search && (w==VK_DOWN || w==VK_UP)) {
        if(msg==WM_GETDLGCODE)return DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l);
        if(msg==WM_KEYDOWN) {
            int count=int(send(dialog,PICKER_LIST,LB_GETCOUNT));
            if(count>0) {
                int current=int(send(dialog,PICKER_LIST,LB_GETCURSEL));
                send(dialog,PICKER_LIST,LB_SETCURSEL,std::clamp(current+(w==VK_DOWN?1:-1),0,count-1));
                if(state->anchor==LOG_PICK)SendMessageW(dialog,WM_COMMAND,MAKEWPARAM(PICKER_LIST,LBN_SELCHANGE),LPARAM(item));
                else if(state->repoTips.keyboard)state->describeRepository(dialog,int(send(dialog,PICKER_LIST,LB_GETCURSEL)),true);
                else state->selectSource(dialog);
            }
            return 0;
        }
    }
    if(msg==WM_SETFOCUS || msg==WM_KILLFOCUS) {
        InvalidateRect(dialog,nullptr,TRUE);
        InvalidateRect(GetDlgItem(dialog,PICKER_LIST),nullptr,FALSE);
    }
    if(GetDlgCtrlID(item)==PICKER_LIST && !state->merge) {
        if((state->pullTab || state->directories() || state->branchPanel()) && (msg==WM_VSCROLL || msg==WM_MOUSEWHEEL || msg==LB_SETTOPINDEX ||
           msg==WM_LBUTTONDOWN || msg==WM_RBUTTONDOWN || msg==WM_CONTEXTMENU)) {
            state->quick.hide();state->repoTips.clear();state->hot=-1;
        }
        if((state->pullTab || state->directories() || state->branchPanel()) && msg==WM_MOUSEHOVER) {
            int row=state->hitRow(dialog,l);
            if(row>=0 && row==state->hot && !(w&MK_LBUTTON) && !state->repoTips.keyboard && !state->quick.keyboard) {
                if(state->pinHit(dialog,row,l)) {
                    auto index=send(dialog,PICKER_LIST,LB_GETITEMDATA,row);
                    state->repoTips.clear();
                    state->repoTips.show(item,row,{short(LOWORD(l)),short(HIWORD(l))},
                        state->items.at(index).pinned?L"取消置顶    Ctrl+D":L"置顶仓库    Ctrl+D");
                } else if(state->directories() || state->branchPanel())state->describeRepository(dialog,row);
                else state->showQuick(dialog,row,false);
            }
            return 0;
        }
        if((state->pullTab || state->directories() || state->branchPanel()) && msg==WM_CONTEXTMENU) {
            POINT point{short(LOWORD(l)),short(HIWORD(l))};
            if(l==-1) {
                RECT row{};
                auto selectedRow=SendMessageW(item,LB_GETCURSEL,0,0);
                if(selectedRow<0 || SendMessageW(item,LB_GETITEMRECT,selectedRow,(LPARAM)&row)==LB_ERR)return 0;
                point={row.left+px(item,25),row.bottom};ClientToScreen(item,&point);
            } else {
                auto client=point;ScreenToClient(item,&client);
                int row=state->hitRow(dialog,MAKELPARAM(client.x,client.y));
                if(row<0)return 0;
                SendMessageW(item,LB_SETCURSEL,row,0);
            }
            HMENU menu{};
            std::optional<RepositoryMenu> repositoryPopup;
            std::optional<Picker::PullTarget> pullPopup;
            int treeIndex=-1;
            if(state->trees()) {
                treeIndex=state->selectedRow(dialog);
                menu=state->treeMenu(treeIndex);
                if(!menu)return 0;
            } else if(state->repository()) {
                auto index=state->selectedRow(dialog);
                if(size_t(index)>=state->entries.size())return 0;
                repositoryPopup.emplace(toUtf8(state->entries[index]));
                menu=repositoryPopup->build(false,state->status.unavailable(index));
                if(!state->search.query.empty())for(int id:{LIB_PIN_UP,LIB_PIN_DOWN})
                    EnableMenuItem(menu,id,MF_BYCOMMAND|MF_GRAYED);
            } else if(state->branchPanel()) {
                int index=state->selectedRow(dialog);
                if(size_t(index)>=state->entries.size())return 0;
                menu=state->branchTarget(index).menu(false,state->items.at(index).unavailable);
            } else {
                pullPopup=state->pullTarget(dialog);
                if(!pullPopup)return 0;
                menu=CreatePopupMenu();
                AppendMenuW(menu,MF_STRING,IDOK,L"查看详情并检出…");
                AppendMenuW(menu,MF_STRING|(canAddWorktree()?0:MF_GRAYED),PULL_TREE,L"在新工作树中检出…\tCtrl+Shift+W");
                AppendMenuW(menu,MF_STRING,PICKER_EXTRA,L"在 GitHub 查看");
                AppendMenuW(menu,MF_STRING,PULL_COPY,L"复制链接");
            }
            int id=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY,point.x,point.y,0,dialog,nullptr);
            DestroyMenu(menu);
            if(!id || !IsWindow(dialog) || GetWindowLongPtrW(dialog,DWLP_USER)!=LONG_PTR(state))return 0;
            // TrackPopupMenu dispatches timers. A refresh can replace the
            // selected row or update the tip while the menu is on screen.
            if(pullPopup && state->pullTarget(dialog)!=pullPopup)return 0;
            if(treeIndex>=0 && (treeIndex!=state->selectedRow(dialog) || !state->matchesTree(treeIndex)))return 0;
            if(repositoryPopup) {
                auto index=state->selectedRow(dialog);
                if(size_t(index)>=state->entries.size() || toUtf8(state->entries[index])!=repositoryPopup->path)return 0;
                if(auto it=repositoryPopup->profiles.find(id);it!=repositoryPopup->profiles.end()) {
                    state->chooseProfile(dialog,it->second);return 0;
                }
            }
            SendMessageW(dialog,WM_COMMAND,id,0);
            return 0;
        }
        int result=state->pointer(dialog,item,msg,w,l);
        if(state->anchor==LOG_PICK) {
            if(result && (msg==WM_LBUTTONDOWN || msg==WM_LBUTTONDBLCLK))
                SendMessageW(dialog,WM_COMMAND,MAKEWPARAM(PICKER_LIST,LBN_SELCHANGE),LPARAM(item));
        } else if(result==2)SendMessageW(dialog,WM_COMMAND,IDOK,0);
        if(result)return 0;
    }
    return DefSubclassProc(item,msg,w,l);
}
INT_PTR CALLBACK pickerProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    auto state=reinterpret_cast<Picker*>(GetWindowLongPtrW(h,DWLP_USER));
    if(msg==WM_MEASUREITEM && w==PICKER_LIST) {
        reinterpret_cast<MEASUREITEMSTRUCT*>(l)->itemHeight=state?state->rowHeight(h):px(h,30);
        return TRUE;
    }
    if(msg==WM_INITDIALOG) {
        state=reinterpret_cast<Picker*>(l);
        SetWindowLongPtrW(h,DWLP_USER,l);styleDialog(h);state->bindRepo();state->prepare();
        bool repo=state->repository();
        send(h,QUERY,EM_SETCUEBANNER,TRUE,(LPARAM)(repo?L"筛选仓库":state->trees()?L"筛选目录、分支或 SHA":state->deleting?L"筛选要删除的分支":
            state->anchor==PR_BASE?L"筛选 origin 目标分支":L"筛选分支"));
        if(state->toolbar()) {
            // Match the edge of the toolbar button with no system popup frame.
            SetWindowLongPtrW(h,GWL_STYLE,GetWindowLongPtrW(h,GWL_STYLE)&~WS_BORDER);
            SetWindowPos(h,nullptr,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE|SWP_FRAMECHANGED);
        }
        if(state->merge) {
            send(h,PICKER_LIST,LB_SETITEMHEIGHT,0,state->rowHeight(h));
            fitDialogRows(h,PICKER_LIST,state->sources.size());
            SetWindowSubclass(GetDlgItem(h,QUERY),darkCue,1,0);
            send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
            if(state->rebase) {
                SetWindowTextW(h,L"变基当前分支");
                set(h,HEADING,L"为 "+wide(desktop.version.value("branch",""))+L" 选择新基底");
                send(h,QUERY,EM_SETCUEBANNER,TRUE,(LPARAM)L"筛选本地或 origin 分支");
            } else set(h,HEADING,(state->squash?L"压缩合并到  ":L"合并到  ")+wide(desktop.version.value("branch","")));
            if(!SetTimer(h,1,50,nullptr)){EndDialog(h,IDCANCEL);return TRUE;}
        } else {
            if(state->tabs() || state->toolbar()) {
                if(state->tabs()) {
                    CheckRadioButton(h,PICKER_BRANCHES,PICKER_PULLS,PICKER_BRANCHES);
                    state->pullCaption(h);
                }
                for(int id:{PICKER_BRANCHES,PICKER_PULLS,PICKER_ADD,PICKER_EXTRA,IDOK,PULL_MORE,PULL_SCOPE_CLEAR})
                    SetWindowSubclass(GetDlgItem(h,id),pickerKeys,1,0);
            }
            if(state->directories() || state->branchPanel()) {
                state->repoTips.init(h);
                if(!state->toolbar())SetWindowSubclass(GetDlgItem(h,PICKER_ADD),pickerKeys,1,0);
            }
            SetWindowSubclass(GetDlgItem(h,PICKER_CLEAR),pickerKeys,1,0);
            state->layout(h);
            SetWindowSubclass(GetDlgItem(h,QUERY),darkCue,1,0);
            if(state->trees())enabled(h,PICKER_ADD,canAddWorktree());
            set(h,PICKER_ADD,state->trees()?L"新建工作树…":(state->deleting || state->anchor==PR_BASE)?L"取消":repo?L"添加":L"新建分支…");
            if(!state->trees() && !state->deleting && state->anchor!=PR_BASE) {
                if(repo)set(h,PICKER_EXTRA,L"克隆仓库…");
                else {
                    set(h,PICKER_EXTRA,L"选择分支合并到 "+wide(desktop.version.value("branch",""))+L"…");
                    enabled(h,PICKER_ADD,state->canCreate());
                    if(localView.detached) {
                        set(h,PICKER_EXTRA,desktop.returnBranch.empty()?L"从此提交新建分支…":L"返回 "+wide(desktop.returnBranch));
                        enabled(h,PICKER_EXTRA,true);
                    } else enabled(h,PICKER_EXTRA,state->canCreate() && (desktop.branches.size()>1 || !desktop.trackingNames.empty()));
                }
            }
        }
        for(int id:{QUERY,PICKER_LIST})SetWindowSubclass(GetDlgItem(h,id),pickerKeys,1,0);
        state->filter(h);
        if(!state->initialRef.empty())state->scopePulls(h,state->initialRef);
        SetFocus(GetDlgItem(h,QUERY));return FALSE;
    }
    if(!state)return FALSE;
    if(msg==WM_WINDOWPOSCHANGED && state->toolbar()) {
        auto flags=reinterpret_cast<WINDOWPOS*>(l)->flags;
        if(flags&SWP_HIDEWINDOW)state->foldout.close();
        else if(flags&SWP_SHOWWINDOW)state->foldout.show(h,state->anchor);
    }
    if(msg==WM_APP+73 && state->toolbar()) {
        bool swap=(w==REPOSITORY || w==BRANCH_PICK || w==WORKTREE_PICK) && w!=state->anchor;
        EndDialog(h,swap?int(w):IDCANCEL);return TRUE;
    }
    if(msg==WM_DESTROY) {
        KillTimer(h,Picker::detailTimer);
        if(state->directories())state->status.stop(h);
        state->foldout.close();
        state->repoTips.close();
        state->quick.close();
        if(state->pullTask.valid())jobs.push_back({0,std::move(state->pullTask)});
    }
    if(msg==WM_APP+72 && state->pullTab && w==size_t(state->quick.index) && w<state->pulls.size()) {
        state->choice=int(w);EndDialog(h,PULL_WEB);return TRUE;
    }
    if(msg==WM_TIMER && w==Picker::detailTimer){state->pollBranchDetails(h);return TRUE;}
    if(msg==WM_TIMER && w==RepositoryStatus::timer && state->directories()) {
        auto& tip=state->repoTips;
        if(state->trees()) {
            if(!tip.visible)state->status.requests.clear();
            else if(!state->matchesTree(int(send(h,PICKER_LIST,LB_GETITEMDATA,tip.index)))) {
                tip.clear();state->status.stop(h);return TRUE;
            }
        }
        int updated=state->status.poll(h,state->entries,state->trees()?&state->treeRows:nullptr);
        if(updated>=0 && tip.visible && tip.index>=0 && send(h,PICKER_LIST,LB_GETITEMDATA,tip.index)==updated)
            state->describeRepository(h,tip.index,tip.keyboard);
        return TRUE;
    }
    if(msg==WM_TIMER && w==4){state->quick.expire();return TRUE;}
    if(msg==WM_TIMER && w==3){state->pollChecks(h);return TRUE;}
    if(msg==WM_TIMER && w==2 && state->tabs()){state->pollPulls(h);return TRUE;}
    if(msg==WM_TIMER && state->merge){state->preview(h);return TRUE;}
    if(msg==WM_DRAWITEM && w==PICKER_CLEAR) {
        state->drawClear(h,*reinterpret_cast<DRAWITEMSTRUCT*>(l));return TRUE;
    }
    if(msg==WM_DRAWITEM && w==PICKER_LIST) {
        state->draw(h,*reinterpret_cast<DRAWITEMSTRUCT*>(l));return TRUE;
    }
    if(!state->merge) {
        if(msg==WM_ERASEBKGND || msg==WM_PRINTCLIENT){state->background(h,(HDC)w);return TRUE;}
        if(msg==WM_LBUTTONDOWN) {
            auto frame=state->searchFrame(h);
            if(PtInRect(&frame,POINT{short(LOWORD(l)),short(HIWORD(l))})){SetFocus(GetDlgItem(h,QUERY));return TRUE;}
        }
        if(msg==WM_ACTIVATE && LOWORD(w)==WA_INACTIVE && IsWindowVisible(h)){EndDialog(h,IDCANCEL);return TRUE;}
    }
    if(msg!=WM_COMMAND)return FALSE;
    int id=LOWORD(w);
    if(id==PICKER_CLEAR){state->clearSearch(h);return TRUE;}
    if(id==QUERY && HIWORD(w)==EN_CHANGE){if(!state->settingQuery)state->filter(h);return TRUE;}
    if(id==PICKER_BRANCHES || id==PICKER_PULLS){state->switchTab(h,id==PICKER_PULLS);return TRUE;}
    if(state->pullTab) {
        if(id==PULL_SCOPE_CLEAR){state->scopePulls(h,{});return TRUE;}
        if(id==PICKER_EXTRA && state->headings.empty()) {
            if(!IsWindowEnabled(GetDlgItem(h,id)) || !IsWindowVisible(GetDlgItem(h,id)))return TRUE;
            switch(state->emptyAction()) {
                case Picker::Empty::all:state->scopePulls(h,{});break;
                case Picker::Empty::clear:state->clearSearch(h);break;
                case Picker::Empty::branch:EndDialog(h,PICKER_ADD);break;
                case Picker::Empty::compare:EndDialog(h,PULL_COMPARE);break;
                case Picker::Empty::web:EndDialog(h,PICKER_PULLS);break;
                case Picker::Empty::none:break;
            }
            return TRUE;
        }
        if(id==PICKER_ADD || id==PULL_MORE) {
            if(id==PICKER_ADD || state->more)state->loadPulls(h,id==PICKER_ADD?1:state->loadedPage+1);
            return TRUE;
        }
        if(id==TREE_NEW)id=PULL_TREE;
        if(id==PULL_TREE && !canAddWorktree())return TRUE;
        if(id==IDOK || id==PICKER_EXTRA || id==PULL_COPY || id==PULL_TREE) {
            int index=state->selectedRow(h);
            if(size_t(index)>=state->pulls.size())return TRUE;
            state->choice=index;
            EndDialog(h,id==IDOK?PULL_OPEN:id==PICKER_EXTRA?PULL_WEB:id);return TRUE;
        }
    }
    if(id==PICKER_LIST && HIWORD(w)==LBN_SELCHANGE) {
        if(state->pullTab && state->quick.keyboard)state->showQuick(h,int(send(h,PICKER_LIST,LB_GETCURSEL)),true);
        else if(state->repoTips.keyboard)state->describeRepository(h,int(send(h,PICKER_LIST,LB_GETCURSEL)),true);
        else state->selectSource(h);
        return TRUE;
    }
    if(id==IDCANCEL || (id==PICKER_ADD && (state->deleting || state->anchor==PR_BASE))){EndDialog(h,IDCANCEL);return TRUE;}
    if(state->branchPanel() && branchAction(id)) {
        auto index=state->selectedRow(h);
        if(size_t(index)<state->entries.size() && state->branchTarget(index).allows(id)) {
            if(id==BRANCH_PULLS)state->scopePulls(h,state->branchTarget(index).upstream());
            else {state->choice=index;EndDialog(h,id);}
        }
        return TRUE;
    }
    if(state->repository() && (id==REPO_ACCOUNT || id==WORKTREE_PICK || id==TREE_NEW ||
       id==REPOSITORY_SETTINGS || id==TOOL_EDITOR || id==TOOL_SHELL || id==LIB_REVEAL)) {
        if(state->status.unavailable(state->selectedRow(h))) {
            state->describeRepository(h,int(send(h,PICKER_LIST,LB_GETCURSEL)),true);
            return TRUE;
        }
        if(id==REPO_ACCOUNT && !canSwitchRepositoryAccount(true))return TRUE;
        int index=state->selectedRow(h);
        if(size_t(index)<state->entries.size() && state->status.owner==recentOwner()) {
            state->choice=index;EndDialog(h,id);
        }
        return TRUE;
    }
    if(id==TREE_NEW && state->toolbar()) {
        if(canAddWorktree()) {
            if(state->branchPanel()) {
                auto index=state->selectedRow(h);
                if(size_t(index)<state->items.size() && !state->items.at(index).worktreePath.empty()) {
                    state->describeRepository(h,int(send(h,PICKER_LIST,LB_GETCURSEL)));return TRUE;
                }
                state->choice=index;
            }
            EndDialog(h,TREE_NEW);
        }
        return TRUE;
    }
    if(state->trees()) {
        if(id==TREE_REFRESH || id==TREE_RESTORE){EndDialog(h,id);return TRUE;}
        if(id==PICKER_ADD){if(canAddWorktree())EndDialog(h,TREE_NEW);return TRUE;}
        int source=state->selectedRow(h);
        if(!state->matchesTree(source))return TRUE;
        const auto& tree=state->treeRows.at(source);
        if(id==TREE_REMOVE){if(canRemoveTree(tree)){state->choice=source;EndDialog(h,id);}return TRUE;}
        if(id==TREE_RENAME && !canRenameTree(tree))return TRUE;
        if(id==TREE_COPY_BRANCH || id==TREE_COPY_HEAD) {
            if(state->status.unavailable(source) || Picker::treeCopy(tree,id).empty())return TRUE;
            state->choice=source;EndDialog(h,id);return TRUE;
        }
        if(id==TREE_COPY_PATH || id==TREE_COPY_NAME || id==TREE_RENAME) {
            state->choice=source;EndDialog(h,id);return TRUE;
        }
        if(id==IDOK && tree.value("unavailable",false)) {
            state->describeRepository(h,int(send(h,PICKER_LIST,LB_GETCURSEL)),true);return TRUE;
        }
    }
    if(state->repository()) {
        if(pinCommand(id)){state->pinSelected(h,id);return TRUE;}
        if(id==RELOAD) {
            state->status.refresh(h,state->selectedRow(h));
            if(state->repoTips.keyboard)state->describeRepository(h,int(send(h,PICKER_LIST,LB_GETCURSEL)),true);
            else state->repoTips.clear();
            return TRUE;
        }
        if(id==PICKER_ADD) {
            auto menu=CreatePopupMenu();
            AppendMenuW(menu,MF_STRING,GIT_CLONE,L"克隆仓库…\tCtrl+Shift+O");
            AppendMenuW(menu,MF_STRING,CREATE_REPO,L"新建仓库…\tCtrl+N");
            AppendMenuW(menu,MF_STRING,LOCAL_OPEN,L"添加本地仓库…\tCtrl+O");
            id=popup(h,id,menu);
            if(!id)return TRUE;
        }
        if(id==CREATE_REPO || id==GIT_CLONE || id==LOCAL_OPEN){EndDialog(h,id);return TRUE;}
        if(id==LIB_LOCATE || repositoryAction(id)) {
            auto index=state->selectedRow(h);
            if(size_t(index)<state->entries.size()){state->choice=index;EndDialog(h,id);}
            return TRUE;
        }
    }
    if(id==PICKER_EXTRA && !state->merge && !state->deleting &&
       IsWindowEnabled(GetDlgItem(h,id))) {EndDialog(h,id);return TRUE;}
    if(id==PICKER_ADD && !state->merge && IsWindowEnabled(GetDlgItem(h,id))) {
        if(state->canCreate())state->proposed=toUtf8(trimCommitField(text(h,QUERY)));
        EndDialog(h,id);return TRUE;
    }
    if(id==IDOK) {
        if(!IsWindowEnabled(GetDlgItem(h,IDOK)))return TRUE;
        int source=state->selectedRow(h);
        if(source<0 && state->canCreate() && !state->search.query.empty()) {
            state->proposed=toUtf8(trimCommitField(text(h,QUERY)));EndDialog(h,PICKER_ADD);return TRUE;
        }
        if(state->repository() && state->status.unavailable(source)) {
            state->choice=source;EndDialog(h,LIB_LOCATE);return TRUE;
        }
        if(state->merge && (source!=state->running || source!=state->requested || !state->plan.is_object()))return TRUE;
        if(size_t(source)<state->entries.size()){state->choice=source;EndDialog(h,IDOK);}
        return TRUE;
    }
    return FALSE;
}
void createBranch(HWND h,bool rename=false,std::string proposed={}) {
    if(!desktop.canLeaveAmend(h))return;
    auto current=desktop.version.value("branch","");
    if(!canNewBranch() || (rename && localView.detached)){set(h,STATUS,L"请先切换到可用的本地分支");return;}
    if(!rename && !localView.detached && !initialBranch()) {
        chooseBranchStart(h,std::move(proposed));return;
    }
    bool first=initialBranch();
    rename=rename || first;
    if(rename && !localView.stashes.empty()){set(h,STATUS,L"请先处理当前分支的搁置记录，再进行重命名");return;}
    BranchForm form{rename,current,std::move(proposed),{},first};
    if(DialogBoxParamW(app,MAKEINTRESOURCEW(BRANCH_DIALOG),h,branchProc,(LPARAM)&form)==IDOK)
        desktop.start(h,{{"op",rename?"renameBranch":"createBranch"},{"version",desktop.version},{"target",form.name},{"confirmed",true},{"firstBranch",first}});
}
void chooseBranchToDelete(HWND h) {
    Picker picker{BRANCH_PICK};
    picker.deleting=true;
    std::vector<std::string> names;
    for(const auto& branch:desktop.branches) {
        auto name=branch.get<std::string>();
        if(!BranchTarget{name}.removable())continue;
        names.push_back(name);picker.entries.push_back(wide(name));
    }
    if(names.empty()){set(h,STATUS,L"没有其他可删除的本地分支");return;}
    if(DialogBoxParamW(app,MAKEINTRESOURCEW(PICKER_DIALOG),h,pickerProc,(LPARAM)&picker)!=IDOK ||
       picker.choice<0 || size_t(picker.choice)>=names.size())return;
    BranchTarget{names.at(picker.choice)}.run(h,BRANCH_DELETE);
}
void pickLocal(HWND h,int id,std::string ref) {
    Picker picker{id};picker.initialRef=std::move(ref);
    if(id==WORKTREE_PICK) {
        localView.showTrees=true;arrange(h);
        for(auto& tree:localView.worktrees) {
            if(tree.value("current",false))picker.current=int(picker.entries.size());
            picker.entries.push_back(wide(tree.value("path","")));
        }
    } else if(id==REPOSITORY || id==RECENT_LOCAL) {
        for(auto& folder:repoLibrary.paths) {
            if(folder==desktop.path && localMode)picker.current=int(picker.entries.size());
            picker.entries.push_back(wide(folder));
        }
    } else for(auto& branch:desktop.branches) {
        if(branch==desktop.version.at("branch"))
            picker.current=int(picker.entries.size());
        picker.entries.push_back(wide(branch.get<std::string>()));
    }
    picker.localCount=picker.entries.size();
    if(id==BRANCH_PICK && !desktop.remoteBranches.empty()) {
        picker.hasRemote=true;
        for(auto& branch:desktop.remoteBranches)
            picker.entries.push_back(L"origin/"+wide(branch.value("name","")));
    }
    auto answer=DialogBoxParamW(app,MAKEINTRESOURCEW(PICKER_DIALOG),h,pickerProc,(LPARAM)&picker);
    if(picker.trees()){localView.showTrees=false;arrange(h);}
    if(picker.repository() && size_t(picker.choice)<picker.entries.size() &&
       (answer==WORKTREE_PICK || answer==TREE_NEW)) {
        auto folder=toUtf8(picker.entries.at(picker.choice));
        if(picker.status.owner!=recentOwner() || !repoLibrary.contains(folder) || desktop.task.valid())return;
        if(localMode && folder==desktop.path) {
            if(answer==TREE_NEW)newWorktree(h);
            else desktop.start(h,{{"op","worktrees"}});
        } else if(localMode && !localView.amendSha.empty())set(h,STATUS,L"请先完成或取消修改最近提交");
        else if(answer==TREE_NEW)newListedWorktree(h,folder);
        else desktop.showListedTrees(h,folder);
        return;
    }
    if(picker.toolbar() && (answer==REPOSITORY || answer==BRANCH_PICK || answer==WORKTREE_PICK)) {
        PostMessageW(h,WM_COMMAND,answer,0);return;
    }
    if(picker.branchPanel() && size_t(picker.choice)<picker.entries.size() &&
       branchAction(int(answer))) {
        picker.branchTarget(picker.choice).run(h,int(answer));
        return;
    }
    if(answer==TREE_NEW) {
        if(picker.branchPanel() && size_t(picker.choice)<picker.entries.size()) {
            auto target=picker.branchTarget(picker.choice);
            if(!target.matches() || target.tip().empty()){set(h,STATUS,L"分支已变化，请刷新仓库后重试");return;}
            newWorktreeFromBranch(h,picker.entries[picker.choice],target.tracking);
        } else newWorktree(h);
        return;
    }
    if(picker.trees()) {
        if(answer==TREE_RESTORE)archiveTree(h,nullptr);
        else if(answer==TREE_REFRESH)desktop.start(h,{{"op","worktrees"}});
        else if(picker.matchesTree(picker.choice)) {
            const auto& tree=picker.treeRows.at(picker.choice);
            if(answer==TREE_COPY_PATH || answer==TREE_COPY_NAME || answer==TREE_COPY_BRANCH || answer==TREE_COPY_HEAD) {
                auto value=Picker::treeCopy(tree,int(answer));
                if(value.empty())return;
                set(h,STATUS,Reader::copyUnicode(h,value)?L"已复制  "+value:L"无法写入剪贴板，请重试");
            } else if(answer==TREE_RENAME)renameTree(h,tree);
            else if(answer==TREE_REMOVE)archiveTree(h,tree);
            else if(answer==IDOK && picker.choice!=picker.current)desktop.switchTree(h,tree);
        }
        return;
    }
    if(answer==PULL_COMPARE || answer==PICKER_PULLS) {
        if(desktop.contributionRepo()!=picker.repo || picker.repo.empty())return;
        if(answer==PULL_COMPARE)SendMessageW(h,WM_COMMAND,PULL_COMPARE,0);
        else browser(h,"https://github.com/"+picker.repo+"/pulls");
        return;
    }
    if(answer==PULL_OPEN || answer==PULL_WEB || answer==PULL_COPY || answer==PULL_TREE) {
        if(size_t(picker.choice)>=picker.pulls.size())return;
        GitJob identity;
        if(selected>=0)identity.account=accounts.at(selected);
        if(!picker.samePullTarget())return;
        PullReview form{picker.pulls.at(picker.choice).data,picker.repo,{},picker.accountId,identity.route(),&picker.checks};
        form.worktree=answer==PULL_TREE;
        if(answer==PULL_WEB)browser(h,form.url());
        else if(answer==PULL_COPY){Reader link;link.original=form.url();link.copy(h,L"已复制拉取请求链接");}
        else reviewPull(h,form);
        return;
    }
    if(picker.repository()) {
        if(picker.status.owner!=recentOwner())return;
        if(answer==CREATE_REPO || answer==GIT_CLONE || answer==LOCAL_OPEN)SendMessageW(h,WM_COMMAND,answer,0);
        else if(size_t(picker.choice)<picker.entries.size()) {
            auto path=toUtf8(picker.entries[picker.choice]);
            if(answer==IDOK && picker.choice!=picker.current)desktop.open(h,path);
            else if(answer==LIB_LOCATE && repoLibrary.contains(path) && !desktop.task.valid())desktop.promptFolder(h,path,path);
            else if(answer==REPO_ACCOUNT && repoLibrary.contains(path))switchRepositoryAccount(h,path,picker.preferredProfile);
            else if(answer==REPOSITORY_SETTINGS)openListedRepositorySettings(h,path);
            else if(repositoryAction(int(answer)))repositoryCommand(h,int(answer),path);
        }
        return;
    }
    if(answer==PICKER_EXTRA) {
        if(localView.detached && desktop.returnBranch.empty())createBranch(h);
        else SendMessageW(h,WM_COMMAND,localView.detached?RETURN_BRANCH:BRANCH_MERGE,0);
        return;
    }
    if(answer!=IDOK && answer!=PICKER_ADD)return;
    bool add=answer==PICKER_ADD;
    if(add)createBranch(h,false,std::move(picker.proposed));
    else if(size_t(picker.choice)>=desktop.branches.size()) {
        auto& item=desktop.remoteBranches.at(size_t(picker.choice)-desktop.branches.size());
        desktop.switchFromPicker(h,{{"op","checkout"},{"version",desktop.version},{"target",item.at("name")},{"remoteTip",item.at("tip")}});
    } else if(picker.choice!=picker.current) {
        auto target=desktop.branches.at(picker.choice).get<std::string>();
        if(!desktop.branchTips.contains(target)){set(h,STATUS,L"请刷新分支列表后重试");return;}
        desktop.switchFromPicker(h,{{"op","checkout"},{"version",desktop.version},{"target",target},{"expectedTip",desktop.branchTips.at(target)},{"followWorktree",true}});
    }
}
void chooseMerge(HWND h,int id) {
    if(desktop.task.valid() || !localMode)return;
    bool squash=id==BRANCH_SQUASH,rebase=id==BRANCH_REBASE;
    if(rebase && !localView.amendSha.empty()){set(h,STATUS,L"请先结束修改提交");return;}
    auto current=desktop.version.value("branch","");
    std::string target="origin/"+desktop.syncBranch();
    bool remote=id==MERGE_ORIGIN;
    if(!remote) {
        Picker picker{BRANCH_PICK};
        picker.merge=true;picker.squash=squash;picker.rebase=rebase;
        for(const auto& local:desktop.branches) {
            auto name=local.get<std::string>();
            if(name==current)continue;
            picker.sources.push_back(name);picker.entries.push_back(wide(name));
        }
        picker.localCount=picker.sources.size();
        for(const auto& other:desktop.trackingNames) {
            auto name=other.get<std::string>();
            picker.sources.push_back(name);picker.entries.push_back(wide(name)+L"   ·   远程");
        }
        if(picker.sources.empty()){set(h,STATUS,L"暂无其他分支，请先抓取或创建分支");return;}
        auto answer=DialogBoxParamW(app,MAKEINTRESOURCEW(MERGE_PICK_DIALOG),h,pickerProc,(LPARAM)&picker);
        if(picker.task.valid()) {
            // Let the existing worker finish without blocking Escape or starting a second Git operation.
            desktop.operation="discardPreview";desktop.task=std::move(picker.task);desktop.controls(h);return;
        }
        if(answer!=IDOK || picker.choice<0 || picker.choice!=picker.running || !picker.plan.value("ok",false))return;
        if(rebase){desktop.reviewRebase(h,std::move(picker.request),picker.plan);return;}
        if(confirmMerge(h,picker.request,picker.plan))desktop.start(h,std::move(picker.request));
        else set(h,STATUS,L"已取消合并，工作区没有改动");
        return;
    }
    if(desktop.syncBranch().empty() || !desktop.origin.contains("repo")){set(h,STATUS,L"请检查 origin 和跟踪分支设置");return;}
    desktop.start(h,{{"op","mergePreview"},{"originBranch",desktop.syncBranch()},{"repo",desktop.origin.at("repo")},{"target",target},{"remote",remote},{"squash",squash},
        {"version",desktop.version},{"author",desktop.author},{"email",desktop.email}});
}
