// Native Rich Edit uses one UTF-16 carriage return per paragraph.
std::wstring normalize(const std::string& input) {
    auto w=wide(input);
    size_t j=0;
    for(size_t i=0;i<w.size();++i) {
        if(w[i]==L'\r' && i+1<w.size() && w[i+1]==L'\n')continue;
        w[j++]=w[i]==L'\n'?L'\r':w[i];
    }
    w.resize(j);
    return w;
}
struct PlainTextStream {
    const BYTE* data;
    size_t remaining;
    static DWORD CALLBACK read(DWORD_PTR cookie,LPBYTE buffer,LONG capacity,LONG* copied) {
        auto& stream=*reinterpret_cast<PlainTextStream*>(cookie);
        auto size=std::min(stream.remaining,static_cast<size_t>(capacity));
        memcpy(buffer,stream.data,size);
        *copied=static_cast<LONG>(size);
        stream.data+=size;
        stream.remaining-=size;
        return 0;
    }
};
struct Reader {
    bool active=false,source=false,jump=false,compact=false;
    std::string original;
    std::wstring content;
    Json parts,edit;
    std::vector<LONG> starts;
    void paint(HWND h) {
        auto edit=GetDlgItem(h,DETAIL);
        SendMessageW(edit,WM_SETREDRAW,FALSE,0);
        SendMessageW(edit,EM_SETREADONLY,FALSE,0);
        // Force literal Unicode instead of relying on Rich Edit format detection.
        PlainTextStream input{reinterpret_cast<const BYTE*>(content.data()),content.size()*sizeof(wchar_t)};
        EDITSTREAM stream{reinterpret_cast<DWORD_PTR>(&input),0,PlainTextStream::read};
        SendMessageW(edit,EM_STREAMIN,SF_TEXT|SF_UNICODE,(LPARAM)&stream);
        SendMessageW(edit,EM_EMPTYUNDOBUFFER,0,0);
        auto format=[&](LONG start,LONG end,int mask) {
            CHARRANGE at{start,end};
            SendMessageW(edit,EM_EXSETSEL,0,(LPARAM)&at);
            CHARFORMAT2W fmt{};
            fmt.cbSize=sizeof fmt;
            fmt.dwMask=CFM_BOLD|CFM_ITALIC|CFM_STRIKEOUT|CFM_UNDERLINE|CFM_FACE|CFM_SIZE|CFM_COLOR;
            fmt.dwEffects=((mask&1)?CFE_BOLD:0)|((mask&2)?CFE_ITALIC:0)|((mask&8)?CFE_STRIKEOUT:0)|((mask&32) && preferences.underlineLinks?CFE_UNDERLINE:0);
            fmt.crTextColor=(mask&32)?accent:(mask&64)?muted:ink;
            fmt.yHeight=compact?((mask&16)?230:190):((mask&16)?300:215);
            if(workspaceZoom.applies(h))fmt.yHeight+=15*(preferences.textSize-13);
            wcscpy_s(fmt.szFaceName,(mask&4)?L"Consolas":chineseUiFace());
            SendMessageW(edit,EM_SETCHARFORMAT,SCF_SELECTION,(LPARAM)&fmt);
        };
        format(0,-1,source?4:0);
        if(!source && parts.is_array()) {
            LONG offset=0;
            for(const auto& part:parts) {
                auto end=offset+static_cast<LONG>(normalize(part.at(1).get_ref<const std::string&>()).size());
                int mask=part.at(0).get<int>();
                if(mask)format(offset,end,mask);
                offset=end;
            }
        }
        SendMessageW(edit,EM_SETREADONLY,TRUE,0);
        SendMessageW(edit,EM_SETSEL,0,0);
        SendMessageW(edit,WM_VSCROLL,SB_TOP,0);
        SendMessageW(edit,WM_SETREDRAW,TRUE,0);
        InvalidateRect(edit,nullptr,TRUE);
        if(auto gutter=GetDlgItem(h,GUTTER))InvalidateRect(gutter,nullptr,TRUE);
    }
    void repaint(HWND h) {
        if(!IsWindowVisible(GetDlgItem(h,DETAIL)))return;
        CHARRANGE range{};POINT scroll{};
        send(h,DETAIL,EM_EXGETSEL,0,(LPARAM)&range);
        send(h,DETAIL,EM_GETSCROLLPOS,0,(LPARAM)&scroll);
        paint(h);
        send(h,DETAIL,EM_EXSETSEL,0,(LPARAM)&range);
        send(h,DETAIL,EM_SETSCROLLPOS,0,(LPARAM)&scroll);
    }
    void display(HWND h,bool raw) {
        jump=false;
        source=raw || parts.empty();
        starts.clear();content.clear();
        if(source) {
            content=normalize(original);
            starts.push_back(0);
            for(size_t i=0;i<content.size();++i)if(content[i]==L'\r')starts.push_back(static_cast<LONG>(i+1));
        } else for(const auto& part:parts)content+=normalize(part.at(1).get_ref<const std::string&>());
        set(h,SOURCE_MODE,source?L"预览":L"源码");
        paint(h);
    }
    void open(HWND h,const Json& result) {
        active=true;
        original=result.value("text","");
        edit=result.value("edit",Json(nullptr));
        parts=result.value("runs",Json::array());
        display(h,false);
    }
    void locate(HWND h,bool line) {
        auto term=text(h,FIND_TERM);
        if(term.empty()){SetFocus(GetDlgItem(h,FIND_TERM));return;}
        size_t start=0,end=0;
        if(line) {
            unsigned long index=wcstoul(term.c_str(),nullptr,10);
            if(term.find_first_not_of(L"0123456789")!=std::wstring::npos || !index || index>starts.size()) {
                set(h,STATUS,L"请输入有效行号");return;
            }
            start=starts[index-1];
            end=index==starts.size()?content.size():starts[index]-1;
        } else {
            CHARRANGE selected{};
            send(h,DETAIL,EM_EXGETSEL,0,(LPARAM)&selected);
            start=content.find(term,selected.cpMax);
            if(start==std::wstring::npos)start=content.find(term);
            if(start==std::wstring::npos){set(h,STATUS,L"未找到匹配文字");return;}
            end=start+term.size();
        }
        SetFocus(GetDlgItem(h,DETAIL));
        CHARRANGE match{static_cast<LONG>(start),static_cast<LONG>(end)};
        send(h,DETAIL,EM_EXSETSEL,0,(LPARAM)&match);
        send(h,DETAIL,EM_SCROLLCARET);
        set(h,STATUS,source?L"第 "+std::to_wstring(std::upper_bound(starts.begin(),starts.end(),start)-starts.begin())+L" 行":L"已定位");
    }
    void copy(HWND h,const wchar_t* success=L"已复制原文",int statusId=STATUS,bool localOnly=false) const {
        bool done=copyUnicode(h,wide(original),localOnly);
        set(h,statusId,done?success:L"无法写入剪贴板");
    }
    // Windows clipboard access is exclusive. Wait briefly for a reader to
    // finish, but never replace data copied by someone else while we waited.
    static bool acquireClipboard(HWND h) {
        DWORD sequence=GetClipboardSequenceNumber();
        if(OpenClipboard(h))return true;
        for(DWORD delay:{5u,10u,20u,30u}) {
            Sleep(delay);
            if(!OpenClipboard(h))continue;
            if(sequence==GetClipboardSequenceNumber())return true;
            CloseClipboard();
            return false;
        }
        return false;
    }
    static bool copyUnicode(HWND h,const std::wstring& w,bool localOnly=false) {
        auto size=(w.size()+1)*sizeof(wchar_t);
        auto mem=GlobalAlloc(GMEM_MOVEABLE,size);
        bool done=false;
        if(mem) {
            if(auto ptr=GlobalLock(mem)) {
                memcpy(ptr,w.c_str(),size);
                GlobalUnlock(mem);
                if(acquireClipboard(h)) {
                    bool ready=EmptyClipboard()!=FALSE;
                    if(ready && localOnly) {
                        // Ask Windows to exclude per-login links from clipboard
                        // history and cloud sync. The foreground clipboard remains usable.
                        auto format=RegisterClipboardFormatW(L"ExcludeClipboardContentFromMonitorProcessing");
                        auto flag=GlobalAlloc(GMEM_MOVEABLE|GMEM_ZEROINIT,sizeof(DWORD));
                        ready=format && flag && SetClipboardData(format,flag);
                        if(!ready && flag)GlobalFree(flag);
                    }
                    done=ready && SetClipboardData(CF_UNICODETEXT,mem);
                    CloseClipboard();
                }
            }
            if(!done)GlobalFree(mem);
        }
        return done;
    }
    void gutter(HWND h,const DRAWITEMSTRUCT& d) const {
        FillRect(d.hDC,&d.rcItem,rail);
        if(!active || !source)return;
        auto font=SelectObject(d.hDC,uiFonts(h).mono);
        SetTextColor(d.hDC,muted);SetBkMode(d.hDC,TRANSPARENT);
        POINTL top{0,0};
        auto first=send(h,DETAIL,EM_CHARFROMPOS,0,(LPARAM)&top);
        auto it=std::lower_bound(starts.begin(),starts.end(),first);
        for(;it!=starts.end();++it) {
            POINTL pos{};
            send(h,DETAIL,EM_POSFROMCHAR,(WPARAM)&pos,*it);
            if(pos.y>d.rcItem.bottom)break;
            auto number=std::to_wstring(it-starts.begin()+1);
            RECT line{0,pos.y+1,d.rcItem.right-5,d.rcItem.bottom};
            DrawTextW(d.hDC,number.c_str(),-1,&line,DT_RIGHT|DT_SINGLELINE|DT_NOPREFIX);
        }
        SelectObject(d.hDC,font);
    }
} reader;

void detail(HWND h,const std::string& s,bool code=false) {
    reader=Reader{};
    reader.content=normalize(s);
    reader.source=code;
    reader.paint(h);
}
