#include "fields.inc"
#include "choices.inc"
void glyph(HDC dc,int id,int x,int y,int size,COLORREF color);
void drawMergeLabel(HWND item,HDC dc,RECT r,const std::wstring& caption,COLORREF fg);
// Leave native button state, accessibility, default-button handling and
// keyboard navigation intact. Paint push buttons and checks in the app palette.
LRESULT CALLBACK dialogButton(HWND item,UINT msg,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR forwardOnly) {
    if(msg!=WM_PAINT && msg!=WM_PRINTCLIENT) {
        auto result=DefSubclassProc(item,msg,w,l);
        if(msg==BM_SETCHECK || msg==BM_SETSTATE || msg==WM_SETFOCUS || msg==WM_KILLFOCUS || msg==WM_ENABLE)
            InvalidateRect(item,nullptr,FALSE);
        return result;
    }
    PAINTSTRUCT paint{};
    HDC dc=msg==WM_PAINT?BeginPaint(item,&paint):(HDC)w;
    RECT r{};GetClientRect(item,&r);
    auto caption=text(GetParent(item),GetDlgCtrlID(item));
    auto type=GetWindowLongPtrW(item,GWL_STYLE)&BS_TYPEMASK;
    auto state=SendMessageW(item,BM_GETSTATE,0,0);
    bool active=IsWindowEnabled(item);
    bool radio=type==BS_AUTORADIOBUTTON || type==BS_RADIOBUTTON;
    if(radio && (GetWindowLongPtrW(item,GWL_STYLE)&BS_PUSHLIKE)) {
        bool on=(state&BST_CHECKED)!=0;
        FillRect(dc,&r,on?paper:rail);
        RECT rule=r;rule.top=rule.bottom-(on?MulDiv(3,GetDpiForWindow(item),96):1);
        SetDCBrushColor(dc,on?blue:dark?RGB(52,61,72):RGB(213,220,228));
        FillRect(dc,&rule,(HBRUSH)GetStockObject(DC_BRUSH));
        auto font=SelectObject(dc,(HFONT)SendMessageW(item,WM_GETFONT,0,0));
        SetTextColor(dc,!active?muted:on?accent:ink);SetBkMode(dc,TRANSPARENT);
        constexpr UINT format=DT_SINGLELINE|DT_CENTER|DT_VCENTER|DT_NOPREFIX;
        auto split=caption.find(L"   ");
        if(GetDlgCtrlID(item)==PICKER_PULLS && split!=caption.npos) {
            // Keep the count in the accessible window text as well as the badge.
            auto count=caption.substr(split+3);caption.resize(split);
            SIZE title{},digits{};
            GetTextExtentPoint32W(dc,caption.c_str(),int(caption.size()),&title);
            GetTextExtentPoint32W(dc,count.c_str(),int(count.size()),&digits);
            auto unit=[&](int n){return MulDiv(n,GetDpiForWindow(item),96);};
            int width=digits.cx+unit(12),height=unit(16);
            RECT name=r;name.left=(r.right-title.cx-unit(6)-width)/2;name.right=name.left+title.cx;
            DrawTextW(dc,caption.c_str(),-1,&name,format);
            RECT badge{name.right+unit(6),(r.bottom-height)/2,name.right+unit(6)+width,(r.bottom-height)/2+height};
            auto pen=SelectObject(dc,GetStockObject(NULL_PEN));
            auto brush=SelectObject(dc,GetStockObject(DC_BRUSH));
            SetDCBrushColor(dc,dark?RGB(52,61,72):RGB(225,231,237));
            RoundRect(dc,badge.left,badge.top,badge.right,badge.bottom,height,height);
            SelectObject(dc,brush);SelectObject(dc,pen);SetTextColor(dc,ink);
            DrawTextW(dc,count.c_str(),-1,&badge,format);
        } else DrawTextW(dc,caption.c_str(),-1,&r,format);
        SelectObject(dc,font);
        if(GetFocus()==item && !(SendMessageW(item,WM_QUERYUISTATE,0,0)&UISF_HIDEFOCUS)) {
            InflateRect(&r,-4,-4);DrawFocusRect(dc,&r);
        }
        if(msg==WM_PAINT)EndPaint(item,&paint);
        return 0;
    }
    bool check=type==BS_AUTOCHECKBOX || radio;
    int id=GetDlgCtrlID(item);
    bool addRepository=id==PICKER_ADD && caption==L"添加";
    bool removing=GetDlgItem(GetParent(item),LIB_TITLE) && GetDlgItem(GetParent(item),LIB_PATH) &&
        !GetDlgItem(GetParent(item),LIB_NAME) && !GetDlgItem(GetParent(item),LIB_BROWSE);
    bool drop=id==REPO_RECENT || id==REPO_ACCOUNT_PATH || id==TREE_BRANCHES || id==PICK_PARENT || id==TOOL_CHOICE || id==OPT_SHELL || addRepository || id==CLONE_ACCOUNT || id==OPT_ADD || id==OPT_WIDTH || (id>=OPT_DATE && id<=OPT_NUMBER) || id==OPT_ACCOUNT || id==REPO_PROFILE || id==REPO_IGNORE || id==REPO_LICENSE || id==PUBLISH_ACCOUNT || id==PUBLISH_ORG;
    bool resetting=GetDlgItem(GetParent(item),RESET_RANGE)!=nullptr;
    bool branchDelete=GetDlgItem(GetParent(item),BRANCH_IMPACT)!=nullptr;
    bool review=GetDlgItem(GetParent(item),REFERENCE_URL) || GetDlgItem(GetParent(item),SYNC_FROM) || branchDelete || resetting || GetDlgItem(GetParent(item),DISCARD_LIST)!=nullptr || GetDlgItem(GetParent(item),MERGE_FILES)!=nullptr;
    if(GetDlgItem(GetParent(item),STASH_DROP_FILES))review=true;
    bool discard=review && id==IDOK && (branchDelete || (resetting && !forwardOnly) || caption==L"中止合并" || caption.starts_with(L"丢弃"));
    if(GetDlgItem(GetParent(item),LIB_TITLE) && GetDlgItem(GetParent(item),ITEMS))review=true;
    if(GetDlgItem(GetParent(item),MANAGED_SOURCE) || GetDlgItem(GetParent(item),PROFILE_HEADING))review=true;
    if(GetDlgItem(GetParent(item),LFS_HASH) || GetDlgItem(GetParent(item),LFS_FILES))review=true;
    if(GetDlgItem(GetParent(item),LARGE_LIST)) {
        review=true;discard=id==IDOK && caption==L"仍要继续";
    }
    if(GetDlgItem(GetParent(item),TAG_DETAILS)) {
        review=true;
        discard=id==IDOK && caption==L"删除本地标签";
    }
    bool treeAction=GetDlgItem(GetParent(item),TREE_ARCHIVES) && !check;
    if(treeAction && id==IDOK)discard=caption.starts_with(L"移除");
    // A dialog's default action can change with focus. It must never
    // override the native checked state or hide a white tick on white.
    bool primary=check?(state&BST_CHECKED)!=0:
        (review || treeAction || GetDlgItem(GetParent(item),COMMIT_PROFILES))?id==IDOK:
        !removing && !drop && type==BS_DEFPUSHBUTTON;
    if(!check && GetDlgItem(GetParent(item),IDENTITY_LOCAL))primary=id==IDOK;
    bool focus=GetFocus()==item;
    int unit=MulDiv(15,GetDpiForWindow(item),96);
    auto box=r;
    if(check){box.top=(r.bottom-unit)/2;box.bottom=box.top+unit;box.right=unit;}
    auto action=discard?(state&BST_PUSHED?RGB(164,14,37):RGB(199,34,53)):blue;
    auto bg=!active?canvas:primary?action:state&BST_PUSHED?highlight:surface;
    auto brush=CreateSolidBrush(bg);
    auto pen=CreatePen(PS_SOLID,1,primary && active?action:dark?RGB(74,87,103):RGB(184,196,210));
    auto originalBrush=SelectObject(dc,brush),originalPen=SelectObject(dc,pen);
    FillRect(dc,&r,paper);
    if(radio)Ellipse(dc,box.left,box.top,box.right,box.bottom);
    else RoundRect(dc,box.left,box.top,box.right,box.bottom,unit/2,unit/2);
    if(radio && (state&BST_CHECKED)) {
        auto dot=CreateSolidBrush(surface);
        auto previous=SelectObject(dc,dot);
        InflateRect(&box,-unit/4,-unit/4);
        Ellipse(dc,box.left,box.top,box.right,box.bottom);
        SelectObject(dc,previous);DeleteObject(dot);
    } else if(check && (state&BST_CHECKED)) {
        auto tick=CreatePen(PS_SOLID,2,active?RGB(255,255,255):muted);
        SelectObject(dc,tick);MoveToEx(dc,unit/4,box.top+unit/2,nullptr);
        LineTo(dc,unit*2/5,box.top+unit*3/4);LineTo(dc,unit*4/5,box.top+unit/4);
        SelectObject(dc,pen);DeleteObject(tick);
    }
    SelectObject(dc,originalBrush);SelectObject(dc,originalPen);
    DeleteObject(brush);DeleteObject(pen);
    if(check)r.left=unit*3/2;
    auto old=SelectObject(dc,(HFONT)SendMessageW(item,WM_GETFONT,0,0));
    SetBkMode(dc,TRANSPARENT);auto color=(id==MERGE_ABORT || (removing && id==IDOK))?(dark?RGB(255,123,114):RGB(180,35,42)):ink;
    SetTextColor(dc,!active?muted:primary && !check?RGB(255,255,255):color);
    auto content=r;
    if(drop) {
        content.left+=unit/2;content.right-=addRepository?unit*3/2:2*unit;
        int x=r.right-unit,y=r.bottom/2;
        auto arrow=CreatePen(PS_SOLID,1,active?ink:muted);
        auto prev=SelectObject(dc,arrow);
        MoveToEx(dc,x-unit/4,y-unit/8,nullptr);LineTo(dc,x,y+unit/8);LineTo(dc,x+unit/4,y-unit/8);
        SelectObject(dc,prev);DeleteObject(arrow);
    }
    if(id==PICKER_ADD && IsDlgButtonChecked(GetParent(item),PICKER_PULLS)==BST_CHECKED)
        glyph(dc,RELOAD,(r.right-unit)/2,(r.bottom-unit)/2,unit,active?ink:muted);
    else if(id==PICKER_EXTRA && caption.starts_with(L"选择分支合并到 "))
        drawMergeLabel(item,dc,content,caption,active?ink:muted);
    else DrawTextW(dc,caption.c_str(),-1,&content,DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX|(check || (drop && !addRepository)?DT_LEFT:DT_CENTER));
    SelectObject(dc,old);
    if(focus && !(SendMessageW(item,WM_QUERYUISTATE,0,0)&UISF_HIDEFOCUS)){
        InflateRect(&r,-3,-3);DrawFocusRect(dc,&r);
    }
    if(msg==WM_PAINT)EndPaint(item,&paint);
    return 0;
}
LRESULT CALLBACK dialogColors(HWND h,UINT msg,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR) {
    if(msg==WM_DRAWITEM && l && reinterpret_cast<DRAWITEMSTRUCT*>(l)->CtlType==ODT_COMBOBOX) {
        choices::draw(*reinterpret_cast<DRAWITEMSTRUCT*>(l));return TRUE;
    }
    if(msg==WM_COMMAND && l && (HIWORD(w)==CBN_DROPDOWN || HIWORD(w)==CBN_CLOSEUP || HIWORD(w)==CBN_SELCHANGE)) {
        DWORD_PTR data{};
        if(GetWindowSubclass(HWND(l),choices::face,1,&data)) {
            if(HIWORD(w)==CBN_DROPDOWN)choices::fitPopup(HWND(l));
            InvalidateRect(HWND(l),nullptr,FALSE);
        }
    }
    if(msg==WM_CTLCOLORLISTBOX && scrollbars::useSystem) {
        wchar_t name[32]{};GetClassNameW(HWND(l),name,32);
        if(!_wcsicmp(name,L"ComboLBox"))return DefSubclassProc(h,msg,w,l);
    }
    if(msg==WM_CTLCOLORDLG)return (LRESULT)paper;
    if(msg==WM_CTLCOLORSTATIC || msg==WM_CTLCOLOREDIT || msg==WM_CTLCOLORBTN || msg==WM_CTLCOLORLISTBOX) {
        int id=GetDlgCtrlID((HWND)l);
        bool hint=id==PROFILE_COUNT || id==PROFILE_SOURCE || id==TAG_SAMPLE_EMPTY || (id==ROUTE_TITLE && (GetDlgItem(h,TAG_CHOICE) || GetDlgItem(h,TAG_NAME))) || id==OPT_SWITCH_HINT || id==OPT_SUMMARY_NOTE || id==OPT_INDICATORS_HINT || id==OPT_INDICATORS_KEY || id==OPT_REFRESH_HINT || id==OPT_UNDERLINE_HINT || id==OPT_MARKS_HINT || id==RULES_PENDING || id==DISCARD_SCOPE || id==IGNORE_SCOPE || id==COMMIT_SOURCE || id==COMMIT_PROFILE || id==TOOL_PATH || id==OPT_EDITOR_NOTE || id==OPT_SHELL_NOTE || id==CLONE_FOLDER_NAME || id==LIB_REMOTE || id==CLONE_NOTE || id==CLONE_EMPTY || id==CLONE_STATUS || id==OPT_ACCOUNT_HINT || id==OPT_REOPEN_HINT || id==OPT_EMPTY || id==OPT_ABOUT || id==OPT_GIT_HINT || id==OPT_NETWORK_HINT || (id==INFO && !GetDlgItem(h,PR_FOOTNOTE)) || id==PR_FOOTNOTE || id==PULL_META ||
            id==PULL_ROUTE || id==NETWORK_HINT || id==WEB_HINT || id==WEB_SETUP_HINT || id==REPO_GUIDE || id==TREE_SOURCE || id==PUBLISH_HINT || id==DEVICE_STEP || id==DEVICE_TIME;
        SetTextColor((HDC)w,id==COMMIT_EMAIL_WARNING?(dark?RGB(227,179,65):RGB(154,103,0)):
            id==VERIFY_CODE?accent:hint || id==COMMIT_EMAIL_HINT?muted:ink);
        SetBkColor((HDC)w,surface);
        return (LRESULT)paper;
    }
    return DefSubclassProc(h,msg,w,l);
}
// Size the initial viewport once. Filtering must not move a button under
// the pointer. Use client height so bordered lists keep complete rows.
void fitDialogRows(HWND h,int id,size_t count) {
    auto list=GetDlgItem(h,id);
    RECT area{},client{},frame{};
    GetWindowRect(list,&area);GetClientRect(list,&client);
    MapWindowPoints(nullptr,h,reinterpret_cast<POINT*>(&area),2);
    int height=int(send(h,id,LB_GETITEMHEIGHT));
    if(height<=0 || !count || client.bottom<height)return;
    int used=int(std::min(count,size_t(client.bottom/height)))*height;
    int gap=client.bottom-used;
    if(gap<=0)return;
    SetWindowPos(list,nullptr,0,0,area.right-area.left,area.bottom-area.top-gap,SWP_NOMOVE|SWP_NOZORDER);
    for(auto item=GetWindow(h,GW_CHILD);item;item=GetWindow(item,GW_HWNDNEXT)) {
        RECT r{};GetWindowRect(item,&r);MapWindowPoints(nullptr,h,reinterpret_cast<POINT*>(&r),2);
        if(r.top>=area.bottom)SetWindowPos(item,nullptr,r.left,r.top-gap,0,0,SWP_NOSIZE|SWP_NOZORDER);
    }
    GetWindowRect(h,&frame);
    SetWindowPos(h,nullptr,frame.left,frame.top+gap/2,frame.right-frame.left,frame.bottom-frame.top-gap,SWP_NOZORDER);
}
void styleDialog(HWND h,bool forwardOnly=false) {
    BOOL useDark=dark;
    DwmSetWindowAttribute(h,20,&useDark,sizeof useDark);
    SetWindowSubclass(h,dialogColors,1,0);
    bool decorate=GetDlgItem(h,DICTIONARY_COUNT) || GetDlgItem(h,REFERENCE_URL) || GetDlgItem(h,POOL_PORT) || GetDlgItem(h,IDENTITY_LOCAL) || GetDlgItem(h,AUTH_TARGET) || (GetDlgItem(h,MERGE_NOTE) && GetDlgItem(h,BODY_INPUT)) || GetDlgItem(h,DISCARD_LIST) || GetDlgItem(h,IGNORE_RULES) || GetDlgItem(h,CREDIT_COUNT) || (GetDlgItem(h,CF_REVIEW) && GetDlgItem(h,AUTHOR_NAME)) || GetDlgItem(h,LIB_TITLE) || GetDlgItem(h,ACCOUNT_MORE) || GetDlgItem(h,CLONE_TARGET) || GetDlgItem(h,OPT_NAV) || GetDlgItem(h,AUTH_WEB) || GetDlgItem(h,FILTER_GROUP) || GetDlgItem(h,ROUTE_NAME) || GetDlgItem(h,VERIFY_CODE) ||
        GetDlgItem(h,NEW_BRANCH) || GetDlgItem(h,REPO_NAME) || (GetDlgItem(h,PICKER_LIST) && GetDlgItem(h,HEADING));
    decorate=decorate || GetDlgItem(h,RANGE_COUNT) || GetDlgItem(h,FILE_JUMP_COUNT) || GetDlgItem(h,SYNC_FROM) || GetDlgItem(h,REPO_ACCOUNT_ROUTE) || GetDlgItem(h,SERIES_LIST) || GetDlgItem(h,LFS_HASH) || GetDlgItem(h,PEOPLE_IDENTITY) || GetDlgItem(h,SIGN_FINGERPRINT);
    decorate=decorate || GetDlgItem(h,TAG_CHOICE) || GetDlgItem(h,TAG_NAME) || GetDlgItem(h,DAV_UPLOAD) ||
        (GetDlgItem(h,ACCOUNTS) && GetDlgItem(h,PASS_INPUT));
    decorate=decorate || GetDlgItem(h,MANAGED_SOURCE) || GetDlgItem(h,PROFILE_HEADING);
    if(decorate) {
        SetWindowLongPtrW(h,GWL_STYLE,GetWindowLongPtrW(h,GWL_STYLE)|WS_CLIPCHILDREN);
        SetWindowSubclass(h,dialogFields,2,0);
    }
    for(auto item=GetWindow(h,GW_CHILD);item;item=GetWindow(item,GW_HWNDNEXT)) {
        wchar_t type[40]{};
        GetClassNameW(item,type,40);
        scrollbars::attach(item);
        if(!_wcsicmp(type,L"ComboBox"))choices::attach(h,item);
        if(decorate && _wcsicmp(type,L"Edit")==0)insetField(h,item);
        if(_wcsicmp(type,L"Button")==0) {
            auto style=GetWindowLongPtrW(item,GWL_STYLE)&BS_TYPEMASK;
            if(style==BS_PUSHBUTTON || style==BS_DEFPUSHBUTTON || style==BS_AUTOCHECKBOX || style==BS_AUTORADIOBUTTON || style==BS_RADIOBUTTON)
                SetWindowSubclass(item,dialogButton,1,forwardOnly);
        }
    }
}
