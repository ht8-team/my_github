constexpr COLORREF toolbar=RGB(36,41,47), blue=RGB(9,105,218), white=RGB(255,255,255);
HFONT bodyFont{},smallFont{},brandFont{},compactFont{},compactBold{};
HWND hovered=nullptr;
COLORREF border(){return dark?RGB(52,61,72):RGB(213,220,228);}
void fonts(HWND h) {
    auto font=[&](HFONT& f,int n,int weight,const wchar_t* face=L"Microsoft YaHei UI") {
        if(f)DeleteObject(f);
        f=CreateFontW(-px(h,n),0,0,0,weight,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,face);
    };
    font(compactFont,12,FW_NORMAL,L"Segoe UI");font(compactBold,13,FW_SEMIBOLD,L"Segoe UI");
    font(heading,16,FW_BOLD);font(brandFont,28,FW_BOLD);
    font(bodyFont,14,FW_NORMAL);font(smallFont,12,FW_NORMAL);font(mono,14,FW_NORMAL,L"Consolas");
    for(int id:{QUERY,FIND_TERM,DIFF_QUERY,DIFF_COUNT,LOCAL_SUMMARY,LOCAL_BODY,HEADING,STATUS})
        send(h,id,WM_SETFONT,(WPARAM)(id==HEADING?heading:(id==STATUS || id==DIFF_COUNT)?smallFont:bodyFont),TRUE);
    for(int id:{LOCAL_SUMMARY,LOCAL_BODY,CF_QUERY}) {
        send(h,id,WM_SETFONT,(WPARAM)compactFont,TRUE);
        send(h,id,EM_SETMARGINS,EC_LEFTMARGIN|EC_RIGHTMARGIN,MAKELONG(px(h,5),px(h,5)));
    }
    send(h,LOG_MESSAGE,WM_SETFONT,(WPARAM)compactFont,TRUE);
    send(h,PATCH_VIEW,LB_SETITEMHEIGHT,0,px(h,19));
    send(h,LOG_FILES,LB_SETITEMHEIGHT,0,px(h,29));
    send(h,ITEMS,LB_SETITEMHEIGHT,0,px(h,56));
}
void fill(HDC dc,RECT r,COLORREF color) {
    SetDCBrushColor(dc,color);FillRect(dc,&r,(HBRUSH)GetStockObject(DC_BRUSH));
}
void label(HDC dc,RECT r,const std::wstring& value,HFONT font,COLORREF color,UINT align=DT_LEFT) {
    auto old=SelectObject(dc,font);
    SetBkMode(dc,TRANSPARENT);SetTextColor(dc,color);
    DrawTextW(dc,value.c_str(),-1,&r,align|DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX);
    SelectObject(dc,old);
}
Gdiplus::Color rgb(COLORREF color) {
    return Gdiplus::Color(GetRValue(color),GetGValue(color),GetBValue(color));
}
void glyph(HDC dc,int id,int x,int y,int size,COLORREF color) {
    Gdiplus::Graphics g(dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.TranslateTransform(float(x),float(y));g.ScaleTransform(size/24.f,size/24.f);
    Gdiplus::Pen p(rgb(color),1.8f);
    p.SetLineJoin(Gdiplus::LineJoinRound);p.SetStartCap(Gdiplus::LineCapRound);p.SetEndCap(Gdiplus::LineCapRound);
    auto line=[&](int x1,int y1,int x2,int y2){g.DrawLine(&p,x1,y1,x2,y2);};
    if(id==BRANCH_PICK || id==BRAND) {
        g.DrawEllipse(&p,3,2,5,5);g.DrawEllipse(&p,3,17,5,5);g.DrawEllipse(&p,16,2,5,5);
        line(6,7,6,17);g.DrawBezier(&p,18,7,18,15,8,10,6,17);
    } else if(id==CF_TOGGLE_BAR) {
        line(2,5,22,5);line(6,12,18,12);line(10,19,14,19);
    } else if(id==LOG_TAGS) {
        Gdiplus::Point points[]={{3,3},{12,3},{22,13},{13,22},{3,12},{3,3}};
        g.DrawLines(&p,points,6);g.DrawEllipse(&p,7,7,3,3);
    } else if(id==RELOAD) {
        g.DrawArc(&p,3,3,18,18,2,295);line(17,1,17,6);line(12,6,17,6);
    } else if(id==ACCOUNTS || id==ACCOUNT_CENTER || id==QUICK_LOGIN) {
        g.DrawEllipse(&p,7,2,10,10);g.DrawArc(&p,3,13,18,17,180,180);
    } else if(id==LOCAL_OPEN) {
        Gdiplus::Point points[]={{2,19},{2,5},{9,5},{12,8},{22,8},{22,19},{2,19}};
        g.DrawLines(&p,points,7);line(2,11,22,11);
    } else if(id==LOCAL_HISTORY) {
        g.DrawEllipse(&p,3,3,18,18);line(12,6,12,12);line(12,12,16,15);
    } else if(id==LOCAL_CHANGES) {
        g.DrawRectangle(&p,4,3,16,18);line(8,9,16,9);line(12,6,12,12);line(8,16,16,16);
    } else if(id==IMPORT_ZIP || id==GIT_CLONE) {
        line(12,2,12,15);line(7,10,12,15);line(17,10,12,15);line(3,15,3,20);line(3,20,21,20);line(21,15,21,20);
    } else if(id==NEW_ACCOUNT) {
        g.DrawEllipse(&p,2,3,10,10);line(11,12,20,21);line(15,16,18,13);line(18,19,21,16);
    } else {
        g.DrawRectangle(&p,4,3,16,18);line(4,16,20,16);line(8,3,8,16);
    }
}
#include "local_draw.inc"
void paintFrame(HWND h,HDC dc) {
    RECT r{};GetClientRect(h,&r);
    auto u=[&](int n){return px(h,n);};
    fill(dc,r,surface);
    int ft=footerTop(h),bar=toolbarHeight(h);
    if(welcome()) {
        int w=r.right*42/100, y=welcomeY(h), mid=w/2;
        fill(dc,{0,0,w,r.bottom},RGB(24,32,46));
        {
            Gdiplus::Graphics g(dc);
            g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            g.SetClip(Gdiplus::Rect(0,0,w,r.bottom));
            g.TranslateTransform(float(mid),float(y+u(130)));
            g.ScaleTransform(u(100)/100.f,u(100)/100.f);
            for(int i=0;i<3;++i) {
                Gdiplus::Pen p(rgb(i==0?RGB(105,182,255):i==1?RGB(63,205,163):RGB(177,146,255)),3.f);
                auto node=[&](int x,int y) {
                    Gdiplus::SolidBrush dot(rgb(RGB(24,32,46)));
                    g.FillEllipse(&dot,x-7,y-7,14,14);g.DrawEllipse(&p,x-7,y-7,14,14);
                };
                if(!i){g.DrawLine(&p,-125,0,125,0);for(int n:{-125,-72,0,72,125})node(n,0);}
                if(i==1){g.DrawBezier(&p,-72,-7,-72,-84,69,-18,72,-75);node(72,-75);node(-6,-44);}
                if(i==2){g.DrawBezier(&p,72,7,72,84,-69,18,-72,75);node(-72,75);node(6,44);}
            }
        }
        label(dc,{0,y+u(238),w,y+u(284)},L"MyGitHub",brandFont,white,DT_CENTER);
        label(dc,{0,y+u(289),w,y+u(318)},L"本地 Git  ·  多账号协作",bodyFont,RGB(179,198,220),DT_CENTER);
        int x=w+(r.right-w-std::min<int>(r.right-w-u(64),u(360)))/2;
        label(dc,{x,y,r.right,y+u(46)},L"开始使用",brandFont,ink);
        label(dc,{x,y+u(48),r.right,y+u(74)},L"拖入仓库文件夹，或登录 GitHub 浏览在线项目。",bodyFont,muted);
        return;
    }
    fill(dc,{0,0,r.right,bar},toolbar);
    fill(dc,{0,ft,r.right,r.bottom},canvas);
    fill(dc,{0,ft,r.right,ft+1},border());
    fill(dc,{0,contentTop(h),r.right,contentTop(h)+1},border());
    if(divider.right) {
        fill(dc,divider,canvas);
        fill(dc,{divider.left,divider.top,divider.left+1,divider.bottom},border());
        if(localMode)localFrame(h,dc,r,bar,ft);
    }
}
#include "patch.inc"
#include "image_draw.inc"
void drawControl(HWND h,const DRAWITEMSTRUCT& d) {
    int id=d.CtlID;auto dc=d.hDC;RECT r=d.rcItem;
    auto u=[&](int n){return px(h,n);};
    auto mid=(r.top+r.bottom)/2;
    bool hit=(d.itemState&ODS_SELECTED)!=0;
    bool hot=hovered==d.hwndItem;
    bool disabled=(d.itemState&ODS_DISABLED)!=0;
    if(id==PATCH_VIEW){patchView.draw(h,d);return;}
    if(id==PIC_VIEW){paintPictures(h,d);return;}
    if(id==GUTTER){reader.gutter(h,d);return;}
    if(localMode && (id==ITEMS || id==LOG_FILES))localRow(h,d);
    else if(id>=PIC_TWO && id<=PIC_DIFF) {
        bool active=id==imageReview.mode;
        fill(dc,r,active?blue:hot || hit?highlight:surface);
        auto line=active?blue:border();
        fill(dc,{0,0,r.right,1},line);fill(dc,{0,r.bottom-1,r.right,r.bottom},line);
        fill(dc,{0,0,1,r.bottom},line);
        if(id==PIC_DIFF)fill(dc,{r.right-1,0,r.right,r.bottom},line);
        label(dc,r,text(h,id),compactFont,active?white:ink,DT_CENTER);
    } else if(id==LOG_TAGS) {
        fill(dc,r,surface);
        tagBadge(h,dc,r,text(h,id),false,hot || hit);
    } else if(id==STASH_VIEW) {
        auto fg=localView.stash?white:ink;
        fill(dc,r,localView.stash?blue:hot?highlight:surface);
        fill(dc,{0,0,r.right,1},border());
        glyph(dc,REPOSITORY,u(10),mid-u(8),u(16),fg);
        label(dc,{u(34),0,r.right-u(22),r.bottom},text(h,id),compactBold,fg);
        label(dc,{r.right-u(21),0,r.right,r.bottom},localView.stash?L"‹":L"›",bodyFont,fg,DT_CENTER);
    } else if(id==CF_TOGGLE_BAR || id==CF_CLEAR) {
        bool toggle=id==CF_TOGGLE_BAR;
        fill(dc,r,hot || hit?highlight:toggle?canvas:surface);
        if(toggle) {
            glyph(dc,id,(r.right-u(17))/2,mid-u(8),u(17),changeList.open?accent:muted);
            fill(dc,{0,r.bottom-1,r.right,r.bottom},border());
        } else label(dc,r,L"×",bodyFont,disabled?muted:ink,DT_CENTER);
    } else if(id==CF_REVIEW) {
        auto fg=dark?RGB(255,210,119):RGB(124,76,0);
        fill(dc,r,dark?(hot?RGB(85,66,32):RGB(61,48,26)):(hot?RGB(255,232,169):RGB(255,245,210)));
        fill(dc,{0,0,r.right,1},border());
        label(dc,r,text(h,id),compactFont,fg,DT_CENTER);
    } else if(id==PICK_ALL) {
        fill(dc,r,hot?highlight:canvas);
        tickBox(h,dc,u(10),mid,changeList.all(),changeList.partial ||
            (changeList.checked && changeList.checked<changeList.eligible),false);
        label(dc,{u(33),0,r.right-u(4),r.bottom},text(h,id),compactFont,ink);
        fill(dc,{0,r.bottom-1,r.right,r.bottom},border());
    } else if(localMode && ((id>=MENU_FILE && id<=MENU_HELP) || id==ACCOUNTS)) {
        fill(dc,r,hot || hit?RGB(62,68,76):RGB(30,34,39));
        if(id==ACCOUNTS) {
            glyph(dc,id,u(12),mid-u(8),u(16),white);
            label(dc,{u(34),0,r.right-u(12),r.bottom},text(h,id)+L"   ▾",compactFont,white,DT_RIGHT);
        } else label(dc,r,text(h,id),compactFont,white,DT_CENTER);
    } else if(id==ITEMS) {
        fill(dc,r,hit?highlight:surface);
        if(d.itemID>=rows.size())return;
        auto& row=rows.at(d.itemID);
        if(hit)fill(dc,{r.left,r.top,r.left+u(3),r.bottom},blue);
        int icon=localMode?(localLog?LOCAL_HISTORY:LOCAL_CHANGES):REPOSITORY;
        bool staged=row.value("staged",false);
        glyph(dc,icon,u(14),mid-u(9),u(18),staged?(dark?RGB(63,199,114):RGB(18,131,66)):hit?accent:muted);
        auto sub=wide(row.value("detail","").substr(0,200));
        sub.resize(std::min(sub.size(),sub.find_first_of(L"\r\n")));
        label(dc,{u(43),r.top+u(4),r.right-u(10),sub.empty()?r.bottom:mid+u(1)},wide(row.value("title","")),bodyFont,hit?accent:ink);
        label(dc,{u(43),mid,r.right-u(10),r.bottom-u(5)},sub,smallFont,muted);
    } else if(id==REPOSITORY || id==BRANCH_PICK || id==RELOAD || id==ACCOUNTS) {
        fill(dc,r,hit?RGB(20,24,29):hot && !disabled?RGB(52,60,70):toolbar);
        fill(dc,{0,0,1,r.bottom},RGB(67,74,83));
        glyph(dc,id,u(12),mid-u(8),u(16),white);
        auto title=id==REPOSITORY?L"当前仓库":id==BRANCH_PICK?(localMode || overviewIndex()>=0?L"当前分支":L"工作区"):
            id==ACCOUNTS?L"GitHub 账号":L"刷新    F5";
        auto value=text(h,id);
        label(dc,{u(38),u(5),r.right-u(14),mid},id==RELOAD && localMode?localView.syncTitle.c_str():title,smallFont,RGB(183,193,205));
        label(dc,{u(38),mid-u(2),r.right-u(24),r.bottom-u(5)},value,compactBold,white);
        if(id!=RELOAD && !disabled) {
            Gdiplus::Graphics g(dc);g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            Gdiplus::Pen pen(rgb(white),1.5f);
            int x=r.right-u(17), y=mid-u(1);
            g.DrawLine(&pen,x-4,y,x,y+4);g.DrawLine(&pen,x,y+4,x+4,y);
        }
    } else {
        bool tab=(id>=NAV && id<NAV+5) || id==WORKBENCH || (id>=REPO_TAB && id<REPO_TAB+7) || id==LOCAL_HISTORY || id==LOCAL_CHANGES;
        bool active=tab && (id==nav || (id==LOCAL_HISTORY && localLog) || (id==LOCAL_CHANGES && !localLog) ||
            (id>=REPO_TAB && id<REPO_TAB+7 && overviewIndex()>=0 && history.back().value("op","")==sections[id-REPO_TAB]));
        bool primary=id==STASH_RESTORE || id==GIT_CLONE || id==OPEN_ROW || id==LOCAL_COMMIT || id==SEARCH;
        bool welcomeAction=id==GIT_CLONE || id==QUICK_LOGIN || id==NEW_ACCOUNT || id==LOCAL_OPEN || id==IMPORT_ZIP;
        fill(dc,r,id==LOCAL_COMMIT?canvas:surface);
        if(tab) {
            if(hot && !disabled)fill(dc,r,canvas);
            fill(dc,{0,r.bottom-(active?u(3):1),r.right,r.bottom},active?blue:border());
        } else {
            auto bg=disabled?canvas:primary?(hit?RGB(5,56,131):hot?RGB(8,86,182):blue):hit?highlight:hot?canvas:surface;
            auto b=CreateSolidBrush(bg);auto p=CreatePen(PS_SOLID,1,primary && !disabled?bg:border());
            auto ob=SelectObject(dc,b),op=SelectObject(dc,p);
            RoundRect(dc,0,0,r.right,r.bottom,u(11),u(11));
            SelectObject(dc,op);SelectObject(dc,ob);DeleteObject(p);DeleteObject(b);
        }
        auto fg=disabled?muted:id==STASH_DROP?(dark?RGB(255,123,114):RGB(175,34,43)):primary?white:active?accent:ink;
        if(welcomeAction)
            glyph(dc,id,u(16),mid-u(9),u(18),fg);
        auto box=r;
        if(welcomeAction)box.left=u(48);
        if(id==LOCAL_CHANGES) {
            auto count=text(h,id);
            auto number=count.substr(count.find_last_of(L' ')+1);
            int start=mid+int(r.right)/2-u(10);
            box.right-=u(27);
            label(dc,box,L"变更",compactFont,ink,DT_CENTER);
            RECT badge{start,mid-u(8),start+u(27),mid+u(8)};
            fill(dc,badge,dark?RGB(52,61,72):RGB(231,235,239));
            label(dc,badge,number,smallFont,ink,DT_CENTER);
            fill(dc,{r.right-1,0,r.right,r.bottom-1},border());
        } else label(dc,box,text(h,id),localMode?compactFont:bodyFont,fg,welcomeAction?DT_LEFT:DT_CENTER);
    }
    if((d.itemState&ODS_FOCUS) && !(d.itemState&ODS_NOFOCUSRECT)){
        InflateRect(&r,-3,-3);DrawFocusRect(dc,&r);
    }
}
