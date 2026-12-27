// Coordinates are device pixels derived from the window's current DPI.
int px(HWND h,int n){return MulDiv(n,GetDpiForWindow(h),96);}
bool welcome(){return !localMode && selected<0;}
int toolbarHeight(HWND h){return px(h,62);}
int contentTop(HWND h){return toolbarHeight(h)+px(h,44);}
int footerTop(HWND h){RECT r{};GetClientRect(h,&r);return r.bottom-px(h,30);}
int welcomeY(HWND h){RECT r{};GetClientRect(h,&r);return (r.bottom-px(h,370))/2;}
void arrange(HWND h) {
    RECT r{};GetClientRect(h,&r);
    auto u=[&](int n){return px(h,n);};
    int width=r.right,bottom=footerTop(h),bar=toolbarHeight(h),top=contentTop(h);
    auto place=[&](int id,int x,int y,int w,int height) {
        auto item=GetDlgItem(h,id);
        MoveWindow(item,x,y,std::max(w,1),std::max(height,1),TRUE);
        ShowWindow(item,SW_SHOWNA);
    };
    auto hide=[&](int id){ShowWindow(GetDlgItem(h,id),SW_HIDE);};
    bool start=welcome(),online=!start && !localMode;
    bool tabs=online && overviewIndex()>=0;
    bool reading=online && reader.active;
    bool changes=localMode && !localLog;
    for(int id:{BRAND,EDIT_ACCOUNT,EXPORT_ZIP,AUTHORIZE})hide(id);
    if(start) {
        int x=width*42/100, w=std::min(width-x-u(64),u(360));
        x+=(width-x-w)/2;
        int y=welcomeY(h)+u(92);
        for(int id:{LOCAL_OPEN,QUICK_LOGIN,NEW_ACCOUNT,IMPORT_ZIP}) {
            place(id,x,y,w,u(43));y+=u(52);
        }
        place(ACCOUNT_CENTER,x,y+u(12),w/2-u(4),u(35));
        place(ROUTE_CENTER,x+w/2+u(4),y+u(12),w/2-u(4),u(35));
    } else for(int id:{LOCAL_OPEN,QUICK_LOGIN,NEW_ACCOUNT,IMPORT_ZIP,ACCOUNT_CENTER,ROUTE_CENTER})hide(id);
    splitStart=0;splitWidth=std::max(width,1);
    int split=std::clamp(width*splitPercent/100,u(260),std::max(u(260),width-u(360)));
    if(!start) {
        int first=std::clamp(split,u(244),std::max(u(244),width-u(505))),last=width-u(186);
        place(REPOSITORY,0,0,first,bar);
        place(BRANCH_PICK,first,0,last-first-u(142),bar);
        place(RELOAD,last-u(142),0,u(142),bar);
        place(ACCOUNTS,last,0,width-last,bar);
    } else for(int id:{REPOSITORY,BRANCH_PICK,RELOAD,ACCOUNTS})hide(id);
    if(online) {
        int x=u(10);
        for(int id:{WORKBENCH,NAV,NAV+1,NAV+2,NAV+3,NAV+4}) {
            int w=u(id==WORKBENCH?57:id==NAV+3?113:id==NAV+2?65:85);
            place(id,x,bar,w,u(44));x+=w;
        }
        place(QUERY,x+u(12),bar+u(9),width-x-u(90),u(26));
        place(SEARCH,width-u(72),bar+u(7),u(60),u(30));
        place(BACK_BUTTON,u(10),top+u(7),u(62),u(30));
        place(HEADING,u(84),top+u(4),width-u(186),u(36));
        if(!reading)place(OPEN_ROW,width-u(86),top+u(7),u(74),u(30));else hide(OPEN_ROW);
        top+=u(44);
    } else for(int id:{WORKBENCH,NAV,NAV+1,NAV+2,NAV+3,NAV+4,QUERY,SEARCH,BACK_BUTTON,HEADING,OPEN_ROW})hide(id);
    for(int i=0;i<7;++i) {
        if(tabs)place(REPO_TAB+i,width*i/7,top,width*(i+1)/7-width*i/7,u(38));
        else hide(REPO_TAB+i);
    }
    if(tabs)top+=u(38);
    int x=width-u(10);
    for(int id:{EDIT_BLOB,SOURCE_MODE,COPY_TEXT,GO_LINE,FIND_NEXT}) {
        if(reading && (id!=EDIT_BLOB || reader.edit.is_object()) && (id!=SOURCE_MODE || !reader.parts.empty()) && (id!=GO_LINE || reader.source)) {
            int w=u(id==FIND_NEXT?104:84);
            x-=w;place(id,x,top+u(4),w-u(4),u(30));
        } else hide(id);
    }
    if(reading) {
        place(FIND_TERM,u(14),top+u(5),x-u(20),u(28));top+=u(40);
    } else hide(FIND_TERM);
    if(localMode) {
        place(LOCAL_CHANGES,0,bar,split/2,u(44));
        place(LOCAL_HISTORY,split/2,bar,split-split/2,u(44));
        place(HEADING,split+u(18),bar+u(5),width-split-u(152),u(34));
        if(changes)place(LOCAL_STAGE,width-u(124),bar+u(7),u(112),u(30));
    } else {hide(LOCAL_CHANGES);hide(LOCAL_HISTORY);}
    hide(LOCAL_INFO);
    if(changes) {
        place(LOCAL_SUMMARY,u(12),bottom-u(146),split-u(24),u(29));
        place(LOCAL_BODY,u(12),bottom-u(109),split-u(24),u(57));
        place(LOCAL_COMMIT,u(12),bottom-u(43),split-u(24),u(33));
    } else for(int id:{LOCAL_STAGE,LOCAL_SUMMARY,LOCAL_BODY,LOCAL_COMMIT})hide(id);
    divider={};
    if(!localMode || rows.empty())hide(PATCH_VIEW);
    if(start){hide(ITEMS);hide(DETAIL);hide(GUTTER);}
    else {
        if(!reading) {
            divider={split,localMode?bar:top,split+u(6),bottom};
            place(ITEMS,0,top+1,split,bottom-top-1-(changes?u(158):0));
        } else hide(ITEMS);
        int left=reading?0:split+u(6), gutter=reading && reader.source?u(62):0;
        if(gutter)place(GUTTER,left,top,gutter,bottom-top);else hide(GUTTER);
        if(localMode && !rows.empty()) {
            hide(DETAIL);
            place(PATCH_VIEW,left,top+1,width-left,bottom-top-1);
        } else place(DETAIL,left+gutter+u(14),top+u(12),width-left-gutter-u(14),bottom-top-u(16));
    }
    int margin=start?width*42/100+u(14):u(14);
    place(STATUS,margin,bottom+1,width-margin-u(10),u(28));
    InvalidateRect(h,nullptr,TRUE);
}
