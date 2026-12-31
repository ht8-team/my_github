// No HWND, account, or repository object crosses the dictionary thread boundary.
struct CommitSpelling {
    using Mark=winspelling::Mark;
    using Result=winspelling::Result;
    struct Scope {
        unsigned revision;
        int account;
        std::string owner;
        std::pair<std::string,std::string> draft;
        bool operator==(const Scope&) const=default;
    };
    Scope scope() const {return {generation,selected,settingsOwner(),desktop.draftKey};}
    Scope active{};
    ULONGLONG revision=0,requested=0,due=0;
    bool ready=false;
    Result result;
    std::future<Result> worker;
#ifdef MYGH_SCREEN_FIXTURE
    std::promise<Result> simulated;
    bool testing=false;
#endif
    void repaint(HWND h) const {
        for(int id:{LOCAL_SUMMARY,LOCAL_BODY})if(auto edit=GetDlgItem(h,id))InvalidateRect(edit,nullptr,TRUE);
    }
    void changed(HWND h) {
        ++revision;
        if(!result.marks.empty())repaint(h);
        ready=false;result={};due=GetTickCount64()+400;
    }
    bool usable(HWND h,int id) const {
        auto edit=GetDlgItem(h,id);
        return localMode && !localLog && !localView.stash && !localView.merging() &&
            IsWindowVisible(edit) && IsWindowEnabled(edit) && !completion.composing;
    }
    void poll(HWND h) {
#ifdef MYGH_SCREEN_FIXTURE
        if(!testing)return;
#endif
        if(active!=scope()){active=scope();changed(h);}
        if(worker.valid()) {
            if(worker.wait_for(0s)!=std::future_status::ready)return;
            Result data;
            try {data=worker.get();}catch(...) {}
            if(requested==revision && preferences.commitSpelling && !completion.composing) {
                result=std::move(data);ready=true;repaint(h);
            }
        }
        if(!preferences.commitSpelling || ready || GetTickCount64()<due || !usable(h,LOCAL_SUMMARY))return;
        winspelling::Input input;
        const auto& known=preferences.dictionary(active.owner);
        for(int id:{LOCAL_SUMMARY,LOCAL_BODY}) {
            auto words=mygh::spelling::words(text(h,id),known);
            if(!words.empty())input.emplace_back(id,std::move(words));
        }
        if(input.empty()){ready=true;result.language=L"-";return;}
        requested=revision;
#ifdef MYGH_SCREEN_FIXTURE
        simulated=std::promise<Result>{};worker=simulated.get_future();
#else
        try {worker=std::async(std::launch::async,winspelling::inspect,std::move(input));}
        catch(...) {ready=true;}
#endif
    }
    struct Selection {
        DWORD first=0,last=0;
        bool operator==(const Selection&) const=default;
    };
    static Selection selection(HWND h,int id) {
        Selection range;
        send(h,id,EM_GETSEL,WPARAM(&range.first),LPARAM(&range.last));
        return range;
    }
    void jump(HWND h,int id,bool backwards) {
        if(!preferences.commitSpelling){set(h,STATUS,L"英文拼写检查已关闭，可在提交选项中开启");return;}
        if(!ready || active!=scope()){due=0;set(h,STATUS,L"正在检查英文拼写，请稍后再按 F7");return;}
        if(result.language.empty()){set(h,STATUS,L"Windows 英文词典不可用，可在系统语言选项中安装英语基本输入功能");return;}
        auto& marks=result.marks;
        if(marks.empty()){set(h,STATUS,result.limited?L"已检查前面的英文单词，未发现拼写问题":L"未发现英文拼写问题");return;}
        auto range=selection(h,id);
        size_t chosen=backwards?marks.size()-1:0;
        for(size_t i=0;i<marks.size();++i) {
            auto& mark=marks[i];
            if(mark.field==id?(backwards?mark.word.end()<=range.first:mark.word.start>=range.last):
                (backwards?id==LOCAL_BODY:id==LOCAL_SUMMARY)) {
                chosen=i;if(!backwards)break;
            }
        }
        const auto mark=marks[chosen];
        if(!usable(h,mark.field) || !mark.word.matches(text(h,mark.field)))return;
        completion.close(h);
        SetFocus(GetDlgItem(h,mark.field));
        send(h,mark.field,EM_SETSEL,mark.word.start,mark.word.end());
        send(h,mark.field,EM_SCROLLCARET);
        set(h,STATUS,L"英文拼写  "+std::to_wstring(chosen+1)+L" / "+std::to_wstring(marks.size())+
            (result.limited?L"+":L"")+L"    ·    Shift+F10 查看建议");
    }
    // Start and end character positions also handle a horizontally scrolled
    // Edit. A long word can span more than one visual line in the description.
    template<class Visit>
    static void pieces(HWND edit,const Mark& mark,Visit visit) {
        auto dc=GetDC(edit);if(!dc)return;
        auto old=SelectObject(dc,(HFONT)SendMessageW(edit,WM_GETFONT,0,0));
        TEXTMETRICW font{};GetTextMetricsW(dc,&font);
        RECT clip{};GetClientRect(edit,&clip);
        RECT piece{};
        auto flush=[&] {
            RECT visible{};
            if(IntersectRect(&visible,&clip,&piece))visit(visible);
        };
        for(size_t i=0;i<mark.word.value.size();++i) {
            auto pos=SendMessageW(edit,EM_POSFROMCHAR,mark.word.start+i,0);
            if(pos==-1)continue;
            LONG x=short(LOWORD(pos)),y=short(HIWORD(pos));
            if(!i || piece.top!=y || piece.right<=piece.left) {
                flush();piece={x,y,x,y+font.tmHeight};
            }
            SIZE size{};GetTextExtentPoint32W(dc,mark.word.value.data()+i,1,&size);
            piece.right=x+size.cx;
        }
        flush();SelectObject(dc,old);ReleaseDC(edit,dc);
    }
    void after(HWND h,HWND edit,int id,UINT msg,WPARAM w) {
        if(msg==WM_SETTEXT || msg==WM_IME_STARTCOMPOSITION || msg==WM_IME_ENDCOMPOSITION){changed(h);return;}
        if(result.marks.empty())return;
        if(msg==WM_HSCROLL || msg==WM_VSCROLL || msg==WM_MOUSEWHEEL || msg==EM_SCROLLCARET ||
           msg==WM_KEYDOWN || msg==WM_LBUTTONUP || msg==EM_SETSEL || msg==WM_SETFOCUS || msg==WM_KILLFOCUS) {
            InvalidateRect(edit,nullptr,TRUE);return;
        }
        if((msg!=WM_PAINT && msg!=WM_PRINTCLIENT) || !usable(h,id) || active!=scope())return;
        auto dc=msg==WM_PAINT?GetDC(edit):(HDC)w;
        if(!dc)return;
        auto pen=CreatePen(PS_SOLID,1,dark?RGB(255,130,128):RGB(207,34,46));
        auto old=SelectObject(dc,pen);
        int step=std::max(2,px(h,2));
        for(auto& mark:result.marks)if(mark.field==id)pieces(edit,mark,[&](RECT r) {
            int y=r.bottom-1;
            MoveToEx(dc,r.left,y,nullptr);
            for(int x=r.left+step,n=1;x<=r.right;x+=step,++n)LineTo(dc,x,y-(n%2)*step);
        });
        SelectObject(dc,old);DeleteObject(pen);
        if(msg==WM_PAINT)ReleaseDC(edit,dc);
    }
    std::optional<Mark> hit(HWND h,int id,const POINT* mouse) const {
        if(!preferences.commitSpelling || active!=scope() || !usable(h,id))return {};
        auto range=selection(h,id);
        for(auto& mark:result.marks)if(mark.field==id) {
            bool found=false;
            if(mouse)pieces(GetDlgItem(h,id),mark,[&](RECT r){if(PtInRect(&r,*mouse))found=true;});
            else found=range.first>=mark.word.start && range.last<=mark.word.end();
            if(found && mark.word.matches(text(h,id)))return mark;
        }
        return {};
    }
    enum {Undo=1,Cut,Copy,Paste,Clear,SelectAll,Ignore,Next,Learn,Redo,First=100};
    struct Context {
        int id;
        Scope scope;
        ULONGLONG revision;
        Selection range;
        std::optional<Mark> mark;
    };
    Context context(HWND h,int id,const POINT* mouse=nullptr) const {
        return {id,scope(),revision,selection(h,id),hit(h,id,mouse)};
    }
    HMENU menu(HWND h,const Context& ctx) const {
        auto popup=CreatePopupMenu();
        auto add=[&](int key,const wchar_t* title,bool enable=true) {
            AppendMenuW(popup,MF_STRING|(enable?0:MF_GRAYED),key,title);
        };
        auto line=[&]{AppendMenuW(popup,MF_SEPARATOR,0,nullptr);};
        if(ctx.mark) {
            int index=First;
            for(auto& choice:ctx.mark->choices)add(index++,menuText(choice).c_str());
            if(index==First)add(0,L"没有可用的拼写建议",false);
            add(Ignore,L"忽略此处(&I)");
            add(Learn,L"加入当前账号的词典(&L)",!optionsUnavailable &&
                preferences.dictionary(ctx.scope.owner).size()<mygh::spelling::maxWords);
            line();
        }
        bool selectedText=ctx.range.first!=ctx.range.last;
        add(Undo,L"撤销(&U)\tCtrl+Z",send(h,ctx.id,EM_CANUNDO)!=0);
        add(Redo,L"重做(&R)\tCtrl+Y",send(h,ctx.id,EM_CANREDO)!=0);line();
        add(Cut,L"剪切(&T)\tCtrl+X",selectedText);
        add(Copy,L"复制(&C)\tCtrl+C",selectedText);
        add(Paste,L"粘贴(&P)\tCtrl+V",IsClipboardFormatAvailable(CF_UNICODETEXT));
        add(Clear,L"删除(&D)\tDel",selectedText);
        add(SelectAll,L"全选(&A)\tCtrl+A",GetWindowTextLengthW(GetDlgItem(h,ctx.id))>0);line();
        add(CREDIT_EDIT,L"编辑共同作者…",IsWindowEnabled(GetDlgItem(h,CREDIT_EDIT)));
        add(Next,L"下一处拼写提示(&N)\tF7",preferences.commitSpelling);
        AppendMenuW(popup,MF_STRING|(preferences.commitSpelling?MF_CHECKED:0),COMMIT_SPELLING,L"检查英文拼写(&K)");
        add(COMMIT_DICTIONARY,L"管理提交词典…");
        return popup;
    }
    bool saveDictionary(HWND h,const Scope& target,const mygh::spelling::Dictionary& words) {
        if(optionsUnavailable || target!=scope())return false;
        try {
            auto next=preferences;
            auto profile=next.forAccount(target.owner);
            profile.dictionary=words;
            next.update(target.owner,profile);
            next.save(settingsFolder(),preferences);
            preferences=std::move(next);
        } catch(...) {return false;}
        changed(h);
        return true;
    }
    void apply(HWND h,const Context& ctx,int key) {
        int id=ctx.id;
        if(!key || ctx.revision!=revision || ctx.scope!=scope() || ctx.range!=selection(h,id) || !usable(h,id))return;
        switch(key) {
        case Undo:send(h,id,WM_UNDO);return;
        case Redo:send(h,id,EM_REDO);return;
        case Cut:send(h,id,WM_CUT);return;
        case Copy:send(h,id,WM_COPY);return;
        case Paste:send(h,id,WM_PASTE);return;
        case Clear:send(h,id,WM_CLEAR);return;
        case SelectAll:send(h,id,EM_SETSEL,0,-1);return;
        case CREDIT_EDIT:desktop.command(h,CREDIT_EDIT,BN_CLICKED);return;
        case COMMIT_SPELLING:toggleCommitSpelling(h);return;
        case COMMIT_DICTIONARY:manageCommitDictionary(h);return;
        case Next:jump(h,id,false);return;
        }
        if(!ctx.mark || !preferences.commitSpelling || ctx.scope!=active)return;
        auto& mark=*ctx.mark;
        auto draft=text(h,id);
        if(!mark.word.matches(draft))return;
        if(key==Ignore) {
            std::erase_if(result.marks,[&](const Mark& m){return m.field==id && m.word.start==mark.word.start;});
            repaint(h);return;
        }
        if(key==Learn) {
            auto words=preferences.dictionary(ctx.scope.owner);
            auto value=mygh::spelling::wordKey(mark.word.value);
            if(value.empty() || words.size()>=mygh::spelling::maxWords || !words.insert(value).second)return;
            set(h,STATUS,saveDictionary(h,ctx.scope,words)?
                L"已加入本机提交词典，可在「管理提交词典」中移除":L"无法保存词典，请检查本机选项或重新打开应用");
            return;
        }
        if(size_t(key-First)>=mark.choices.size())return;
        auto& value=mark.choices[key-First];
        if(!mygh::spelling::suggestion(value) ||
            draft.size()-mark.word.value.size()+value.size()>size_t(send(h,id,EM_GETLIMITTEXT)))return;
        send(h,id,EM_SETSEL,mark.word.start,mark.word.end());
        send(h,id,EM_REPLACESEL,TRUE,LPARAM(value.c_str()));
        send(h,id,EM_SCROLLCARET);
    }
    bool input(HWND h,int id,UINT msg,WPARAM w,LPARAM l) {
        if(id!=LOCAL_SUMMARY && id!=LOCAL_BODY)return false;
        if((msg==WM_KEYDOWN || msg==WM_GETDLGCODE) && w==VK_F7 &&
           GetKeyState(VK_CONTROL)>=0 && GetKeyState(VK_MENU)>=0 && usable(h,id)) {
            if(msg==WM_KEYDOWN)jump(h,id,GetKeyState(VK_SHIFT)<0);
            return true;
        }
        if(msg!=WM_CONTEXTMENU || !usable(h,id))return false;
        auto edit=GetDlgItem(h,id);
        SetFocus(edit);completion.close(h);
        POINT point{short(LOWORD(l)),short(HIWORD(l))};
        bool keyboard=point.x==-1 && point.y==-1;
        if(keyboard){GetCaretPos(&point);point.y+=px(h,18);}
        else ScreenToClient(edit,&point);
        auto ctx=context(h,id,keyboard?nullptr:&point);
        auto popup=menu(h,ctx);
        ClientToScreen(edit,&point);
        auto key=TrackPopupMenu(popup,TPM_RETURNCMD|TPM_NONOTIFY|TPM_RIGHTBUTTON,point.x,point.y,0,h,nullptr);
        DestroyMenu(popup);
        apply(h,ctx,key);return true;
    }
} spelling;

#include "commit_dictionary.inc"

void toggleCommitSpelling(HWND h) {
    auto next=preferences;
    next.commitSpelling=!next.commitSpelling;
    try {
        if(optionsUnavailable)throw std::runtime_error("选项不可读");
        next.save(settingsFolder(),preferences);
        preferences=std::move(next);
    } catch(...) {set(h,STATUS,L"无法保存拼写选项，已保留原设置");return;}
    spelling.changed(h);
    set(h,STATUS,preferences.commitSpelling?L"已开启英文拼写检查，按 F7 定位":L"已关闭英文拼写检查");
}
