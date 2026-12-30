// Keep Rich Edit's native text selection and clipboard. Only explicit, parsed
// references are interactive. Git text never goes through an RTF or URL parser.
struct CommitLinks {
    std::wstring content;
    std::string repo;
    size_t bodyStart=0;
    std::vector<mygh::IssueReference> links;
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
        auto item=GetDlgItem(h,LOG_MESSAGE);
        if(!item)return;
        CHARRANGE range{};POINT scroll{};
        send(h,LOG_MESSAGE,EM_EXGETSEL,0,LPARAM(&range));
        send(h,LOG_MESSAGE,EM_GETSCROLLPOS,0,LPARAM(&scroll));
        send(h,LOG_MESSAGE,EM_SETBKGNDCOLOR,0,canvas);
        CHARFORMAT2W style{};
        style.cbSize=sizeof style;style.dwMask=CFM_COLOR|CFM_UNDERLINE;
        style.crTextColor=ink;
        send(h,LOG_MESSAGE,EM_SETCHARFORMAT,SCF_ALL,LPARAM(&style));
        style.crTextColor=accent;
        style.dwEffects=preferences.underlineLinks?CFE_UNDERLINE:0;
        for(auto& link:links) {
            CHARRANGE where{LONG(link.start),LONG(link.end)};
            send(h,LOG_MESSAGE,EM_EXSETSEL,0,LPARAM(&where));
            send(h,LOG_MESSAGE,EM_SETCHARFORMAT,SCF_SELECTION,LPARAM(&style));
        }
        send(h,LOG_MESSAGE,EM_EXSETSEL,0,LPARAM(&range));
        send(h,LOG_MESSAGE,EM_SETSCROLLPOS,0,LPARAM(&scroll));
        InvalidateRect(item,nullptr,FALSE);
    }
    void display(HWND h,std::wstring prefix,std::wstring body={},std::string repository={}) {
        // Normalize CRLF to Rich Edit's one-character paragraph separators.
        auto paragraphs=[](std::wstring& value) {
            size_t n=0;
            for(size_t i=0;i<value.size();++i) {
                if(value[i]==L'\r' && i+1<value.size() && value[i+1]==L'\n')continue;
                value[n++]=value[i]==L'\n'?L'\r':value[i];
            }
            value.resize(n);
        };
        paragraphs(prefix);paragraphs(body);
        auto offset=prefix.size();
        prefix+=body;
        if(prefix==content && offset==bodyStart && repository==repo)return;
        dismiss(h);
        content=std::move(prefix);repo=std::move(repository);bodyStart=offset;
        pressed=-1;links.clear();
        auto item=GetDlgItem(h,LOG_MESSAGE);
        bool shown=(GetWindowLongPtrW(item,GWL_STYLE)&WS_VISIBLE)!=0;
        if(shown)send(h,LOG_MESSAGE,WM_SETREDRAW,FALSE);
        send(h,LOG_MESSAGE,EM_SETREADONLY,FALSE);
        PlainTextStream input{reinterpret_cast<const BYTE*>(content.data()),content.size()*sizeof(wchar_t)};
        EDITSTREAM stream{reinterpret_cast<DWORD_PTR>(&input),0,PlainTextStream::read};
        send(h,LOG_MESSAGE,EM_STREAMIN,SF_TEXT|SF_UNICODE,LPARAM(&stream));
        std::wstring rendered(content.size()+1,0);
        GETTEXTEX get{DWORD(rendered.size()*sizeof(wchar_t)),GT_DEFAULT,1200,nullptr,nullptr};
        auto count=send(h,LOG_MESSAGE,EM_GETTEXTEX,WPARAM(&get),LPARAM(rendered.data()));
        if(!stream.dwError && !input.remaining && size_t(count)==content.size() &&
           std::wstring_view(rendered.data(),content.size())==content && !mygh::patch_text::hasBidiControl(content)) {
            links=mygh::issueReferences(body,repo);
            for(auto& link:links){link.start+=offset;link.end+=offset;}
        }
        send(h,LOG_MESSAGE,EM_SETSEL,0,0);
        send(h,LOG_MESSAGE,WM_VSCROLL,SB_TOP);
        format(h);
        send(h,LOG_MESSAGE,EM_EMPTYUNDOBUFFER);
        send(h,LOG_MESSAGE,EM_SETREADONLY,TRUE);
        if(shown)send(h,LOG_MESSAGE,WM_SETREDRAW,TRUE);
        InvalidateRect(item,nullptr,TRUE);
    }
    int hit(HWND item,POINT pt) const {
        RECT r{};GetClientRect(item,&r);
        if(!PtInRect(&r,pt))return -1;
        POINTL p{pt.x,pt.y};
        auto at=SendMessageW(item,EM_CHARFROMPOS,0,LPARAM(&p));
        if(at<0 || size_t(at)>content.size())return -1;
        // The nearest insertion point can be just past the last digit.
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
    void open(HWND h,int index) const {
        if(size_t(index)>=links.size())return;
        auto url=links[index].url;
        if(!browser(h,url))set(h,STATUS,L"无法打开默认浏览器");
    }
    bool input(HWND h,HWND item,UINT msg,WPARAM w,LPARAM l) {
        if(msg==WM_KILLFOCUS || (msg==WM_SHOWWINDOW && !w) || msg==WM_LBUTTONDOWN ||
           msg==WM_RBUTTONDOWN || msg==WM_CANCELMODE || msg==EM_SETSEL ||
           (msg==WM_KEYDOWN && w!=VK_RETURN && w!=VK_F8 && w!=VK_SHIFT && w!=VK_CONTROL))
            dismiss(h);
        if(links.empty() || !localMode || !localLog || !IsWindowVisible(item))return false;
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
            DefSubclassProc(item,msg,w,l);
            if(same)open(h,clicked);
            return true;
        }
        if(GetKeyState(VK_CONTROL)<0 || GetKeyState(VK_MENU)<0)return false;
        if(msg==WM_CHAR && w==VK_RETURN)return true;
        if((msg!=WM_GETDLGCODE && msg!=WM_KEYDOWN) || (w!=VK_F8 && w!=VK_RETURN))return false;
        if(msg==WM_GETDLGCODE || (l&(1L<<30)))return true;
        CHARRANGE range{};send(h,LOG_MESSAGE,EM_EXGETSEL,0,LPARAM(&range));
        if(w==VK_RETURN) {
            for(int i=0;i<int(links.size());++i)
                if(links[i].start==size_t(range.cpMin) && links[i].end==size_t(range.cpMax)){open(h,i);break;}
            return true;
        }
        bool reverse=GetKeyState(VK_SHIFT)<0;
        auto next=reverse?&links.back():&links.front();
        if(reverse) {
            for(auto& link:links)if(link.end<=size_t(range.cpMin))next=&link;
        } else for(auto& link:links)if(link.start>=size_t(range.cpMax)){next=&link;break;}
        send(h,LOG_MESSAGE,EM_SETSEL,next->start,next->end);
        send(h,LOG_MESSAGE,EM_SCROLLCARET);
        previousStatus=text(h,STATUS);
        hint=L"按 Enter 打开    "+wide(next->url);
        set(h,STATUS,hint);
        return true;
    }
} commitLinks;
