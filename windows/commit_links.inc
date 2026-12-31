// The address comes from a local copy. A message pump during the dialog
// may replace the selection or the backing commit altogether.
INT_PTR CALLBACK referenceProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    if(msg==WM_INITDIALOG) {
        auto link=reinterpret_cast<const mygh::HistoryReference*>(l);
        SetWindowLongPtrW(h,DWLP_USER,l);
        styleDialog(h);
        set(h,HEADING,wide(link->host));
        send(h,HEADING,WM_SETFONT,WPARAM(heading),TRUE);
        set(h,REFERENCE_URL,wide(link->url));
        send(h,REFERENCE_URL,EM_SETSEL,0,0);
        SetFocus(GetDlgItem(h,IDCANCEL));
        return FALSE;
    }
    if(msg!=WM_COMMAND)return FALSE;
    int id=LOWORD(w);
    if(id==IDCANCEL){EndDialog(h,IDCANCEL);return TRUE;}
    if(id!=IDOK && id!=LOG_COPY_REFERENCE)return FALSE;
    auto link=reinterpret_cast<const mygh::HistoryReference*>(GetWindowLongPtrW(h,DWLP_USER));
    if(!link || text(h,REFERENCE_URL)!=wide(link->url) || text(h,HEADING)!=wide(link->host)) {
        EndDialog(h,IDCANCEL);return TRUE;
    }
    if(id==IDOK)EndDialog(h,IDOK);
    else set(h,INFO,Reader::copyUnicode(h,wide(link->url))?L"已复制链接地址":L"无法写入剪贴板，请重试");
    return TRUE;
}

// Keep Rich Edit's native selection and clipboard. Never interpret Git text as RTF.
struct CommitText {
    const int control;
    explicit CommitText(int id):control(id){}
    std::wstring content;
    size_t messageEnd=0;
    bool full=false;
    int previewHeight(HWND h) const {
        // Font fallback (notably CJK and emoji) can make adjacent paragraphs
        // taller than Segoe UI. Measure the wrapped lines in the control.
        auto lines=send(h,control,EM_GETLINECOUNT);
        bool subject=control==LOG_SUBJECT;
        int low=px(h,subject?28:30),high=px(h,subject?96:80);
        if(lines<=1)return low;
        if(!subject && lines>=5)return high;
        auto y=[&](int line) {
            POINTL point{};
            auto start=send(h,control,EM_LINEINDEX,line);
            send(h,control,EM_POSFROMCHAR,WPARAM(&point),start);
            return int(point.y);
        };
        int first=y(0),prior=first,tallest=px(h,22);
        // Stop at the next line boundary. A fixed pixel cap can leave
        // part of a fourth line visible with a CJK or emoji fallback font.
        if(subject && lines>3) {
            int height=y(3)-first;
            if(height>high)height=y(2)-first;
            return std::clamp(height,low,high);
        }
        for(int i=1;i<lines;++i) {
            int current=y(i);
            tallest=std::max(tallest,current-prior);
            prior=current;
        }
        return std::clamp(prior-first+tallest+px(h,4),low,high);
    }
    std::vector<mygh::HistoryReference> links;
    uint64_t revision=0;
    int pressed=-1;
    std::wstring hint,previousStatus;
    void dismiss(HWND h) {
        if(hint.empty())return;
        // Never overwrite a newer fetch, error or user-action message.
        if(text(h,STATUS)==hint)set(h,STATUS,previousStatus);
        hint.clear();previousStatus.clear();
    }
    POINT start{};
    void format(HWND h) const {
        auto item=GetDlgItem(h,control);
        if(!item)return;
        CHARRANGE range{};POINT scroll{};
        send(h,control,EM_EXGETSEL,0,LPARAM(&range));
        send(h,control,EM_GETSCROLLPOS,0,LPARAM(&scroll));
        send(h,control,EM_SETBKGNDCOLOR,0,control==LOG_SUBJECT?surface:canvas);
        CHARFORMAT2W style{};
        style.cbSize=sizeof style;style.dwMask=CFM_COLOR|CFM_UNDERLINE|CFM_BOLD;
        style.crTextColor=ink;
        style.dwEffects=control==LOG_SUBJECT?CFE_BOLD:0;
        send(h,control,EM_SETCHARFORMAT,SCF_ALL,LPARAM(&style));
        if(full) {
            auto apply=[&](size_t begin,size_t end,COLORREF color,DWORD effects) {
                if(begin>=end)return;
                CHARRANGE where{LONG(begin),LONG(end)};
                send(h,control,EM_EXSETSEL,0,LPARAM(&where));
                style.crTextColor=color;style.dwEffects=effects;
                send(h,control,EM_SETCHARFORMAT,SCF_SELECTION,LPARAM(&style));
            };
            apply(0,std::min(messageEnd,content.find(L'\r')),ink,CFE_BOLD);
            apply(messageEnd,content.size(),muted,0);
        }
        style.dwMask=CFM_COLOR|CFM_UNDERLINE;
        style.crTextColor=accent;
        style.dwEffects=preferences.underlineLinks?CFE_UNDERLINE:0;
        for(auto& link:links) {
            CHARRANGE where{LONG(link.start),LONG(link.end)};
            send(h,control,EM_EXSETSEL,0,LPARAM(&where));
            send(h,control,EM_SETCHARFORMAT,SCF_SELECTION,LPARAM(&style));
        }
        send(h,control,EM_EXSETSEL,0,LPARAM(&range));
        send(h,control,EM_SETSCROLLPOS,0,LPARAM(&scroll));
        InvalidateRect(item,nullptr,FALSE);
    }
    void replace(HWND h,std::wstring next,size_t bodyLength=0,const std::string& repo={},bool interactive=false) {
        dismiss(h);
        content=std::move(next);messageEnd=bodyLength;
        ++revision;pressed=-1;links.clear();
        auto item=GetDlgItem(h,control);
        bool shown=(GetWindowLongPtrW(item,GWL_STYLE)&WS_VISIBLE)!=0;
        if(shown)send(h,control,WM_SETREDRAW,FALSE);
        send(h,control,EM_SETREADONLY,FALSE);
        PlainTextStream input{reinterpret_cast<const BYTE*>(content.data()),content.size()*sizeof(wchar_t)};
        EDITSTREAM stream{reinterpret_cast<DWORD_PTR>(&input),0,PlainTextStream::read};
        send(h,control,EM_STREAMIN,SF_TEXT|SF_UNICODE,LPARAM(&stream));
        std::wstring rendered(content.size()+1,0);
        GETTEXTEX get{DWORD(rendered.size()*sizeof(wchar_t)),GT_DEFAULT,1200,nullptr,nullptr};
        auto count=send(h,control,EM_GETTEXTEX,WPARAM(&get),LPARAM(rendered.data()));
        if(interactive && messageEnd && !stream.dwError && !input.remaining && size_t(count)==content.size() &&
           std::wstring_view(rendered.data(),content.size())==content)
            links=mygh::historyReferences(std::wstring_view(content).substr(0,messageEnd),repo);
        send(h,control,EM_SETSEL,0,0);
        send(h,control,WM_VSCROLL,SB_TOP);
        format(h);
        send(h,control,EM_EMPTYUNDOBUFFER);
        send(h,control,EM_SETREADONLY,TRUE);
        if(shown)send(h,control,WM_SETREDRAW,TRUE);
        InvalidateRect(item,nullptr,TRUE);
    }
    int hit(HWND item,POINT pt) const {
        RECT r{};GetClientRect(item,&r);
        if(!PtInRect(&r,pt))return -1;
        POINTL p{pt.x,pt.y};
        auto at=SendMessageW(item,EM_CHARFROMPOS,0,LPARAM(&p));
        if(at<0 || size_t(at)>content.size())return -1;
        // The nearest insertion point can be just past the last character.
        for(int i=0;i<int(links.size());++i) {
            auto& link=links[i];
            if(size_t(at)<link.start || size_t(at)>link.end)continue;
            for(size_t pos=at?size_t(at)-1:0;pos<=size_t(at);++pos) {
                if(pos<link.start || pos>=link.end)continue;
                POINTL a{},b{};
                SendMessageW(item,EM_POSFROMCHAR,WPARAM(&a),pos);
                SendMessageW(item,EM_POSFROMCHAR,WPARAM(&b),pos+1);
                if(pt.y>=a.y && pt.y<a.y+px(GetParent(item),16) && pt.x>=a.x &&
                   pt.x<(a.y==b.y?b.x:a.x+px(GetParent(item),8)))return i;
            }
        }
        return -1;
    }
    int selectedLink(HWND h) const {
        CHARRANGE range{};send(h,control,EM_EXGETSEL,0,LPARAM(&range));
        for(int i=0;i<int(links.size());++i)
            if(links[i].start==size_t(range.cpMin) && links[i].end==size_t(range.cpMax))return i;
        return -1;
    }
    bool current(HWND h,int index,uint64_t expected) const {
        return expected==revision && size_t(index)<links.size() && localMode && localLog &&
            IsWindow(h) && IsWindowVisible(GetDlgItem(h,control));
    }
    void referenceAction(HWND h,int index,uint64_t expected,int action) {
        if(!current(h,index,expected))return;
        auto link=links[index];
        if(action==LOG_COPY_REFERENCE) {
            dismiss(h);
            set(h,STATUS,Reader::copyUnicode(h,wide(link.url))?L"已复制链接地址":L"无法写入剪贴板，请重试");
        } else if(action==LOG_OPEN_REFERENCE) {
            if(!link.host.empty() && DialogBoxParamW(app,MAKEINTRESOURCEW(REFERENCE_DIALOG),h,
                referenceProc,LPARAM(&link))!=IDOK)return;
            if(current(h,index,expected) && !browser(h,link.url))set(h,STATUS,L"无法打开默认浏览器");
        }
    }
    HMENU referenceMenu(HWND h,int index) const {
        auto menu=CreatePopupMenu();
        if(size_t(index)<links.size()) {
            AppendMenuW(menu,MF_STRING,LOG_OPEN_REFERENCE,links[index].host.empty()?L"在 GitHub 查看":L"核对并打开网址…");
            AppendMenuW(menu,MF_STRING,LOG_COPY_REFERENCE,L"复制链接地址");
            AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
        }
        AppendMenuW(menu,MF_STRING|(hasSelection(h)?0:MF_GRAYED),LOG_COPY_MESSAGE,L"复制所选文字\tCtrl+C");
        AppendMenuW(menu,MF_STRING,LOG_SELECT_MESSAGE,L"全选\tCtrl+A");
        return menu;
    }
    void contextMenu(HWND h,HWND item,LPARAM l) {
        SetFocus(item);
        POINT point{short(LOWORD(l)),short(HIWORD(l))};
        int index;
        if(l==-1) {
            index=selectedLink(h);
            GetCaretPos(&point);point.y+=px(h,18);
            ClientToScreen(item,&point);
        } else {
            auto at=point;ScreenToClient(item,&at);
            index=hit(item,at);
        }
        auto expected=revision;
        auto menu=referenceMenu(h,index);
        auto id=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY|TPM_RIGHTBUTTON,point.x,point.y,0,h,nullptr);
        DestroyMenu(menu);
        if(!id || !IsWindow(item) || expected!=revision)return;
        if(id==LOG_COPY_MESSAGE || id==LOG_SELECT_MESSAGE)editAction(h,id);
        else referenceAction(h,index,expected,id);
    }
    bool hasSelection(HWND h) const {
        CHARRANGE range{};
        send(h,control,EM_EXGETSEL,0,LPARAM(&range));
        return range.cpMax>range.cpMin;
    }
    void editAction(HWND h,int command) {
        auto item=GetDlgItem(h,control);
        if(!localMode || !localLog || !IsWindowVisible(item) || content.empty())return;
        SetFocus(item);
        if(command==LOG_COPY_REFERENCE)referenceAction(h,selectedLink(h),revision,command);
        else if(command==LOG_SELECT_MESSAGE)send(h,control,EM_SETSEL,0,-1);
        else if(command==LOG_COPY_MESSAGE && hasSelection(h))send(h,control,WM_COPY);
    }
    bool input(HWND h,HWND item,UINT msg,WPARAM w,LPARAM l) {
        if((msg==WM_GETDLGCODE || msg==WM_KEYDOWN || msg==WM_CHAR) &&
           GetKeyState(VK_CONTROL)<0 && GetKeyState(VK_MENU)>=0 && GetKeyState(VK_SHIFT)>=0) {
            if(msg==WM_CHAR)return w==1 || w==3;
            if(w=='A' || w=='C') {
                if(msg==WM_KEYDOWN && !(l&(1L<<30)))editAction(h,w=='A'?LOG_SELECT_MESSAGE:LOG_COPY_MESSAGE);
                return true;
            }
        }
        if(msg==WM_KILLFOCUS || (msg==WM_SHOWWINDOW && !w) || msg==WM_LBUTTONDOWN ||
           msg==WM_RBUTTONDOWN || msg==WM_CANCELMODE || msg==EM_SETSEL ||
           (msg==WM_KEYDOWN && w!=VK_RETURN && w!=VK_F8 && w!=VK_SHIFT && w!=VK_CONTROL))
            dismiss(h);
        if(!localMode || !localLog || !IsWindowVisible(item))return false;
        if(msg==WM_CONTEXTMENU && !content.empty()){contextMenu(h,item,l);return true;}
        if(links.empty())return false;
        if(msg==WM_SETCURSOR && LOWORD(l)==HTCLIENT) {
            POINT pt{};GetCursorPos(&pt);ScreenToClient(item,&pt);
            if(hit(item,pt)>=0){SetCursor(LoadCursorW(nullptr,IDC_HAND));return true;}
        }
        POINT pt{short(LOWORD(l)),short(HIWORD(l))};
        if(msg==WM_LBUTTONDOWN) {
            start=pt;
            pressed=w&(MK_CONTROL|MK_SHIFT)?-1:hit(item,pt);
        }
        if(msg==WM_CANCELMODE || msg==WM_CAPTURECHANGED || msg==WM_KILLFOCUS ||
           (msg==WM_MOUSEMOVE && (std::abs(pt.x-start.x)>px(h,3) || std::abs(pt.y-start.y)>px(h,3))))pressed=-1;
        if(msg==WM_LBUTTONUP && pressed>=0) {
            int clicked=std::exchange(pressed,-1);
            bool same=hit(item,pt)==clicked;
            auto expected=revision;
            DefSubclassProc(item,msg,w,l);
            if(same)referenceAction(h,clicked,expected,LOG_OPEN_REFERENCE);
            return true;
        }
        if(GetKeyState(VK_CONTROL)<0 || GetKeyState(VK_MENU)<0)return false;
        if(msg==WM_CHAR && w==VK_RETURN)return true;
        if((msg!=WM_GETDLGCODE && msg!=WM_KEYDOWN) || (w!=VK_F8 && w!=VK_RETURN))return false;
        if(msg==WM_GETDLGCODE || (l&(1L<<30)))return true;
        if(w==VK_RETURN) {
            referenceAction(h,selectedLink(h),revision,LOG_OPEN_REFERENCE);
            return true;
        }
        CHARRANGE range{};send(h,control,EM_EXGETSEL,0,LPARAM(&range));
        bool reverse=GetKeyState(VK_SHIFT)<0;
        auto next=reverse?&links.back():&links.front();
        if(reverse) {
            for(auto& link:links)if(link.end<=size_t(range.cpMin))next=&link;
        } else for(auto& link:links)if(link.start>=size_t(range.cpMax)){next=&link;break;}
        send(h,control,EM_SETSEL,next->start,next->end);
        send(h,control,EM_SCROLLCARET);
        previousStatus=text(h,STATUS);
        hint=next->host.empty()?L"按 Enter 打开    "+wide(next->url):L"按 Enter 核对网址    "+wide(next->host);
        set(h,STATUS,hint);
        return true;
    }
};

struct CommitLinks : CommitText {
    CommitLinks():CommitText(LOG_MESSAGE){}
    CommitText subject{LOG_SUBJECT};
    std::wstring message,details;
    std::string repo,email;
    bool single=false;
    CommitText& field(int id) {
        if(id==LOG_SUBJECT)return subject;
        return *this;
    }
    void format(HWND h) const {
        CommitText::format(h);
        subject.format(h);
    }
    void load(HWND h,const Json& row,std::wstring raw,std::string address,std::string repository) {
        auto info=creditDetails(row,address);
        if(single && raw==message && info==details && repo==repository && email==address)return;
        message=std::move(raw);details=std::move(info);
        repo=std::move(repository);email=std::move(address);
        single=true;
        render(h);
    }
    void refreshCredits(HWND h,const Json& row) {
        if(!single)return;
        auto info=creditDetails(row,email);
        if(details==info)return;
        bool changedDirection=mygh::patch_text::hasBidiControl(details)!=mygh::patch_text::hasBidiControl(info);
        details=std::move(info);
        if(full || changedDirection)render(h);
    }
    void syncMode(HWND h) {
        if(single && full!=localView.readingCommit())render(h);
    }
    void render(HWND h) {
        full=localView.readingCommit();
        // Use the original first line. libgit2's summary can join several
        // lines, duplicating text already shown in the preview.
        auto begin=message.find_first_not_of(L"\r \t");
        auto first=begin==message.npos?message.npos:message.find(L'\r',begin);
        auto start=full?0:first==message.npos?message.npos:message.find_first_not_of(L'\r',first);
        std::wstring next=start==message.npos?std::wstring{}:message.substr(start);
        while(!next.empty() && next.back()==L'\r')next.pop_back();
        auto length=next.size();
        // Hidden text must not be able to reorder a visible reference.
        bool safe=!mygh::patch_text::hasBidiControl(message) && !mygh::patch_text::hasBidiControl(details);
        if(full || begin==message.npos) {
            if(!subject.content.empty())subject.replace(h,{});
        } else {
            auto previous=message.rfind(L'\r',begin);
            auto offset=previous==message.npos?0:previous+1;
            auto title=message.substr(offset,first-offset);
            auto size=title.size();
            subject.replace(h,std::move(title),size,repo,safe);
        }
        if(full) {
            if(!next.empty())next+=L"\r\r";
            next+=details;
        }
        replace(h,std::move(next),length,repo,safe);
    }
    void display(HWND h,std::wstring list) {
        // Range summaries and a pending selection have no interactive links.
        size_t n=0;
        for(size_t i=0;i<list.size();++i) {
            if(list[i]==L'\r' && i+1<list.size() && list[i+1]==L'\n')continue;
            list[n++]=list[i]==L'\n'?L'\r':list[i];
        }
        list.resize(n);
        if(!single && list==content)return;
        single=full=false;
        repo.clear();message.clear();details.clear();email.clear();
        if(!subject.content.empty())subject.replace(h,{});
        replace(h,std::move(list));
    }
} commitLinks;
