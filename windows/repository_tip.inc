// A non-activating, read-only view of the picker's current snapshot. The
// accessible window name and the native fallback use the same unabridged text.
struct RepositoryTip : ListTips {
    struct Field {
        int icon;
        std::wstring name,value;
        COLORREF color;
    };
    std::vector<Field> fields;
    std::wstring title,currentLabel;
    int headerIcon=REPOSITORY;
    bool current=false,keyboard=false;
    HWND card=nullptr;
    struct Line {
        size_t field;
        std::wstring value;
        int top;
        bool first;
    };
    std::vector<Line> lines;
    int header=0;
    void clear() {
        if(card && IsWindowVisible(card)) {
            ShowWindow(card,SW_HIDE);
            visible=false;
        }
        keyboard=false;
        ListTips::clear();
    }
    void close() {
        clear();
        if(card)DestroyWindow(card);
        if(window)DestroyWindow(window);
        window=card=nullptr;
    }
    void begin(std::wstring caption,bool active,int icon,const wchar_t* badge) {
        if(visible && (!card || !IsWindowVisible(card)))ListTips::clear();
        title=std::move(caption);current=active;headerIcon=icon;currentLabel=badge;
        content=title;
        if(active)content+=L"    ·    "+currentLabel;
        fields.clear();
    }
    void add(int icon,std::wstring name,std::wstring value,COLORREF color) {
        if(value.empty())return;
        content+=L"\r\n"+name+L"    "+value;
        fields.push_back({icon,std::move(name),std::move(value),color});
    }
    void details(const std::wstring& path,const std::wstring& remote,const std::wstring& alias,
                 bool active,const RepositoryStatus& status,int source) {
        begin(remote.empty()?path.substr(path.find_last_of(L"\\/")+1):remote,active,REPOSITORY,L"当前仓库");
        if(!alias.empty())add(LOG_TAGS,L"别名",alias,ink);
        add(LOCAL_OPEN,L"路径",path,ink);
        const auto& summary=status.values.at(source);
        if(summary.is_null() || !summary.value("ok",false)) {
            bool failed=summary.is_object() && !summary.value("skipped",false);
            add(failed?FETCH_NOTICE:RELOAD,L"状态",status.notice(source),failed?warning():muted);
            return;
        }
        auto branch=wide(summary.value("branch",""));
        if(summary.value("unborn",false))branch+=L"    ·    尚无提交";
        add(BRANCH_PICK,summary.value("detached",false)?L"分离":L"分支",branch,ink);
        changes(summary);
    }
    void changes(const Json& summary) {
        if(summary.contains("upstream")) {
            add(BRANCH_MERGE,summary.value("inferred",false)?L"对比":L"跟踪",wide(summary.value("upstream","")),ink);
            auto ahead=summary.value("ahead",size_t{}),behind=summary.value("behind",size_t{});
            add(RELOAD,L"进度",ahead || behind?L"↑ 领先 "+displayCount(ahead)+L"    ↓ 落后 "+displayCount(behind):L"与本地跟踪记录一致",accent);
        }
        auto n=summary.value("changed",size_t{});
        auto state=n?displayCount(n)+L" 个文件有改动":std::wstring(L"工作区干净");
        bool conflicts=summary.value("conflicts",false);
        if(conflicts)state+=L"    ·    有冲突";
        add(conflicts?FETCH_NOTICE:LOCAL_CHANGES,L"变更",state,conflicts?warning():n?accent:ink);
    }
    static COLORREF warning(){return dark?RGB(255,183,86):RGB(146,84,0);}

    // Win32 word wrapping can clip an unbroken Git ref or path. Measure actual
    // glyph advances, preferring separators without splitting a UTF-16 pair.
    int measure(HWND h,int width) {
        auto dc=GetDC(h);
        if(!dc)return 0;
        auto u=[&](int n){return px(h,n);};
        lines.clear();
        int y=u(11);
        auto wrap=[&](size_t index,const std::wstring& value,int available,HFONT font,int height) {
            auto old=SelectObject(dc,font);
            size_t start=0;
            while(start<value.size() && lines.size()<24) {
                int count=0;SIZE size{};
                if(!GetTextExtentExPointW(dc,value.data()+start,int(value.size()-start),available,&count,nullptr,&size) || count<=0)break;
                size_t end=start+count;
                if(end<value.size()) {
                    // Keep a long object ID balanced if the monitor cannot fit it on one line.
                    if(index<fields.size() && fields[index].icon==LOG_COPY && value.size()==40 && !start && end>20)
                        end=20;
                    if(IS_HIGH_SURROGATE(value[end-1]))--end;
                    if(end==start)break;
                    auto slash=value.find_last_of(L"\\/ ",end-1);
                    if(slash!=value.npos && slash>=start+(end-start)/2)end=slash+1;
                }
                lines.push_back({index,value.substr(start,end-start),y,start==0});
                y+=height;start=end;
            }
            SelectObject(dc,old);
            return start==value.size();
        };
        bool ok=wrap(fields.size(),title,width-u(current?126:56),compactBold,u(20));
        header=y+u(11);y=header+u(8);
        for(size_t i=0;ok && i<fields.size();++i) {
            ok=wrap(i,fields[i].value,width-u(91),bodyFont,u(21));
            y+=u(5);
        }
        ReleaseDC(h,dc);
        return ok?y+u(6):0;
    }
    void paint(HWND h,HDC dc) const {
        RECT r{};GetClientRect(h,&r);
        auto u=[&](int n){return px(h,n);};
        fill(dc,r,surface);fill(dc,{0,0,r.right,header},canvas);
        fill(dc,{0,header,r.right,header+1},border());
        glyph(dc,headerIcon,u(14),(header-u(18))/2,u(18),accent);
        if(current)label(dc,{r.right-u(81),0,r.right-u(14),header},currentLabel,smallFont,accent,DT_RIGHT);
        for(auto& line:lines) {
            int y=line.top;
            if(line.field==fields.size()) {
                label(dc,{u(40),y,r.right-u(current?84:14),y+u(20)},line.value,compactBold,ink);
                continue;
            }
            auto& field=fields[line.field];
            if(line.first) {
                glyph(dc,field.icon,u(15),y+u(3),u(15),muted);
                label(dc,{u(36),y,u(71),y+u(21)},field.name,smallFont,muted);
            }
            label(dc,{u(75),y,r.right-u(14),y+u(21)},line.value,bodyFont,field.color);
        }
        SetDCBrushColor(dc,border());FrameRect(dc,&r,HBRUSH(GetStockObject(DC_BRUSH)));
    }
    static LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l,UINT_PTR id,DWORD_PTR data) {
        auto self=reinterpret_cast<RepositoryTip*>(data);
        if(msg==WM_MOUSEACTIVATE)return MA_NOACTIVATE;
        if(msg==WM_NCHITTEST)return HTTRANSPARENT;
        if(msg==WM_ERASEBKGND)return TRUE;
        if(msg==WM_PAINT || msg==WM_PRINTCLIENT) {
            PAINTSTRUCT p{};
            HDC dc=msg==WM_PAINT?BeginPaint(h,&p):HDC(w);
            self->paint(h,dc);
            if(msg==WM_PAINT)EndPaint(h,&p);
            return 0;
        }
        if(msg==WM_NCDESTROY){self->card=nullptr;RemoveWindowSubclass(h,proc,id);}
        return DefSubclassProc(h,msg,w,l);
    }
    bool place(HWND h,RECT at) {
        auto u=[&](int n){return px(h,n);};
        RECT panel{};GetWindowRect(h,&panel);
        MONITORINFO monitor{sizeof monitor};
        if(!GetMonitorInfoW(MonitorFromWindow(h,MONITOR_DEFAULTTONEAREST),&monitor))return false;
        auto work=monitor.rcWork;
        int gap=u(8),left=panel.left-work.left-gap,right=work.right-panel.right-gap;
        int preferred=u(394);
        if(headerIcon==WORKTREE_PICK) {
            auto dc=GetDC(h);
            if(dc) {
                for(const auto& field:fields)if(field.icon==LOG_COPY)
                    preferred=std::max(preferred,labelWidth(dc,field.value,bodyFont)+u(94));
                ReleaseDC(h,dc);
            }
        }
        int width=std::min(preferred,std::max(left,right));
        if(width<u(272))return false;
        int height=measure(h,width);
        if(!height || height>work.bottom-work.top)return false;
        int x=right>=width?panel.right+gap:panel.left-gap-width;
        int y=std::clamp<int>(at.bottom-u(35),work.top,work.bottom-height);
        if(!card) {
            card=CreateWindowExW(WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW,L"STATIC",nullptr,WS_POPUP|SS_NOPREFIX,
                x,y,width,height,h,nullptr,app,nullptr);
            if(!card)return false;
            if(!SetWindowSubclass(card,proc,1,DWORD_PTR(this))){DestroyWindow(card);card=nullptr;return false;}
        }
        SetWindowTextW(card,content.c_str());
        if(!SetWindowPos(card,HWND_TOP,x,y,width,height,SWP_NOACTIVATE|SWP_SHOWWINDOW))return false;
        InvalidateRect(card,nullptr,FALSE);
        return true;
    }
    void present(HWND h,int row,RECT at,bool keys) {
        auto item=GetDlgItem(h,PICKER_LIST);
        RECT area{};GetClientRect(item,&area);
        if(!IsWindowVisible(item) || at.bottom<=0 || at.top>=area.bottom){clear();return;}
        auto point=POINT{px(h,16),at.bottom-px(h,12)};
        MapWindowPoints(item,nullptr,reinterpret_cast<POINT*>(&at),2);
        list=item;index=row;keyboard=keys;
        if(place(h,at))visible=true;
        else {
            if(card)ShowWindow(card,SW_HIDE);
            visible=false;
            ListTips::show(item,row,point,content);
            if(!visible)keyboard=false;
        }
    }
};
