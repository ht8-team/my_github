bool repositoryDivider(WPARAM,LPARAM);
// Only a working copy has checkout predictions. Keep them separate from the
// actual old/new pairs described by the shared diff header.
struct CheckoutNotice {
    static void draw(HWND h,const DRAWITEMSTRUCT& d,bool hot) {
        auto u=[&](int n){return px(h,n);};
        auto r=d.rcItem;
        auto dc=d.hDC;
        auto fg=dark?RGB(255,213,130):RGB(108,66,0);
        fill(dc,r,hot?(dark?RGB(71,54,24):RGB(255,238,186)):(dark?RGB(53,43,24):RGB(255,248,221)));
        fill(dc,{r.left,r.bottom-1,r.right,r.bottom},dark?RGB(100,77,33):RGB(231,206,138));
        if(!hasCheckoutNotice())return;
        int mid=(r.top+r.bottom)/2;
        glyph(dc,FETCH_NOTICE,u(10),mid-u(8),u(16),fg);
        constexpr wchar_t action[]=L"查看详情";
        RECT extent{};
        auto old=SelectObject(dc,uiFonts(h).smallFont);
        DrawTextW(dc,action,-1,&extent,DT_SINGLELINE|DT_NOPREFIX|DT_CALCRECT);
        SelectObject(dc,old);
        int start=r.right-u(12)-extent.right;
        label(dc,{u(33),r.top,start-u(8),r.bottom},patchView.checkoutSummary(),uiFonts(h).compactFont,fg);
        label(dc,{start,r.top,r.right-u(10),r.bottom},action,uiFonts(h).smallFont,accent,DT_RIGHT);
        if((d.itemState&ODS_FOCUS) && !(d.itemState&ODS_NOFOCUSRECT)) {
            InflateRect(&r,-2,-2);DrawFocusRect(dc,&r);
        }
    }
    static constexpr const char* keys[]={"before","normalized","after"};
    static constexpr const wchar_t* phases[]={L"当前文件",L"暂存后（预计）",L"检出后（预计）"};
    static void table(HWND h,const DRAWITEMSTRUCT& d,const Json& data) {
        auto dc=d.hDC;
        auto u=[&](int n){return px(h,n);};
        auto bounds=d.rcItem;
        int edge=bounds.right;
        int col1=edge/2,col2=edge*3/4;
        for(int i=0;i<4;++i) {
            RECT r{0,bounds.bottom*i/4,edge,bounds.bottom*(i+1)/4};
            fill(dc,r,!i?canvas:i==3?highlight:surface);
            fill(dc,{0,r.bottom-1,edge,r.bottom},border());
            label(dc,{u(12),r.top,col1,r.bottom},i?phases[i-1]:L"版本",i?uiFonts(h).bodyFont:uiFonts(h).compactBold,i?ink:muted);
            for(int n=0;n<2;++n) {
                auto value=i?displayCount(data.at(keys[i-1]).value(n?"crlf":"lf",0)):std::wstring(n?L"CRLF":L"LF");
                label(dc,{n?col2:col1,r.top,(n?edge:col2)-u(16),r.bottom},value,i?uiFonts(h).mono:uiFonts(h).compactBold,
                      i==3?accent:i?ink:muted,DT_RIGHT);
            }
        }
    }
    static INT_PTR CALLBACK window(HWND h,UINT msg,WPARAM w,LPARAM l) {
        auto data=reinterpret_cast<const Json*>(GetWindowLongPtrW(h,DWLP_USER));
        if(msg==WM_INITDIALOG) {
            SetWindowLongPtrW(h,DWLP_USER,l);styleDialog(h);
            auto& detail=*reinterpret_cast<const Json*>(l);
            send(h,HEADING,WM_SETFONT,(WPARAM)uiFonts(h).heading,TRUE);
            set(h,HEADING,L"预计有 "+displayCount(detail.value("count",0))+L" 处换行从 "+
                wide(detail.value("from",""))+L" 转为 "+wide(detail.value("to","")));
            set(h,EOL_PATH,wide(detail.value("path","")));
            std::wstring description;
            for(int i=0;i<3;++i) {
                auto& row=detail.at(keys[i]);
                description+=std::wstring(phases[i])+L"   LF "+displayCount(row.value("lf",0))+
                             L"   CRLF "+displayCount(row.value("crlf",0))+L"\r\n";
            }
            set(h,EOL_TABLE,description);
            auto rules=detail.value("attributes","");
            set(h,EOL_RULES,L"文件属性    "+(rules.empty()?std::wstring(L"未指定换行规则"):wide(rules)));
            auto setting=[&](const char* key) {
                auto value=detail.value(key,"");
                return value.empty()?std::wstring(L"默认"):wide(value);
            };
            send(h,EOL_CONFIG,WM_SETFONT,(WPARAM)uiFonts(h).smallFont,TRUE);
            set(h,EOL_CONFIG,L"core.autocrlf="+setting("autocrlf")+L"     core.eol="+setting("eol")+
                L"     core.safecrlf="+setting("safecrlf"));
            set(h,INFO,detail.value("safecrlf","")=="true"?
                L"core.safecrlf 已开启，Git 可能拒绝这次转换。请先核对文件换行和仓库规则。":
                L"按当前规则模拟整文件暂存和检出，不会修改文件或暂存区。\r\n表中只统计换行符，末行没有换行符时不计入。");
            return TRUE;
        }
        if(msg==WM_DRAWITEM && data) {
            if(w!=EOL_TABLE)return repositoryDivider(w,l);
            table(h,*reinterpret_cast<DRAWITEMSTRUCT*>(l),*data);return TRUE;
        }
        if(msg==WM_COMMAND && LOWORD(w)==EOL_HELP) {
            browser(h,"https://docs.github.com/get-started/git-basics/configuring-git-to-handle-line-endings");
            return TRUE;
        }
        if(msg==WM_CLOSE || (msg==WM_COMMAND && (LOWORD(w)==IDCANCEL || LOWORD(w)==IDOK))) {
            EndDialog(h,IDCANCEL);return TRUE;
        }
        return FALSE;
    }
};
