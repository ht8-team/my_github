constexpr COLORREF white=RGB(255,255,255);

HWND hovered=nullptr;
COLORREF border(){return dark?RGB(52,61,72):RGB(213,220,228);}
// Choose an installed UI face with native Chinese glyphs. A missing
// family passed to CreateFont can silently map to a serif bitmap face.
const wchar_t* chineseUiFace() {
    static const auto face=[]() -> const wchar_t* {
        auto dc=GetDC(nullptr);
        const wchar_t* result=L"Segoe UI";
        for(auto name:{L"Microsoft YaHei UI",L"Microsoft YaHei",L"DengXian",L"Noto Sans CJK SC",L"Microsoft JhengHei UI"}) {
            LOGFONTW request{};
            request.lfCharSet=DEFAULT_CHARSET;
            wcscpy_s(request.lfFaceName,name);
            request.lfHeight=-16;
            auto font=CreateFontIndirectW(&request);
            if(!font)continue;
            auto old=SelectObject(dc,font);
            WORD glyphs[2]{};
            wchar_t actual[LF_FACESIZE]{};
            bool found=GetTextFaceW(dc,LF_FACESIZE,actual)>0 && !_wcsicmp(actual,name) &&
                GetGlyphIndicesW(dc,L"仓库",2,glyphs,GGI_MARK_NONEXISTING_GLYPHS)==2 &&
                glyphs[0]!=0xffff && glyphs[1]!=0xffff;
            SelectObject(dc,old);DeleteObject(font);
            if(found){result=name;break;}
        }
        ReleaseDC(nullptr,dc);
        return result;
    }();
    return face;
}
FontSet createFonts(int dpi,int size=0) {
    bool dialog=!size;
    if(dialog)size=12;
    FontSet f;
    auto font=[&](HFONT& dest,int n,int weight,const wchar_t* face=nullptr,bool italic=false) {
        dest=CreateFontW(-MulDiv(n,dpi,9600),0,0,0,weight,italic,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,face?face:chineseUiFace());
    };
    font(f.compactFont,size,FW_NORMAL);font(f.compactBold,std::max(13,size),FW_SEMIBOLD);
    font(f.aliasFont,size,FW_NORMAL,L"Segoe UI",true);
    font(f.cleanFont,24,FW_LIGHT);font(f.emojiFont,17,FW_NORMAL,L"Segoe UI Emoji");
    int extra=std::max(0,size-13);
    font(f.heading,16+extra,FW_SEMIBOLD);font(f.brandFont,28,FW_BOLD);
    font(f.cloneFont,32,FW_LIGHT);
    font(f.bodyFont,14+extra,FW_NORMAL);font(f.smallFont,12+extra,FW_NORMAL);
    font(f.mono,dialog?14:size+1,FW_NORMAL,L"Consolas");
    auto dc=GetDC(nullptr);
    auto measure=[&](HFONT font) {
        auto old=SelectObject(dc,font);
        TEXTMETRICW tm{};GetTextMetricsW(dc,&tm);
        SelectObject(dc,old);
        return int(tm.tmHeight);
    };
    f.metrics={measure(f.compactFont),measure(f.bodyFont),measure(f.mono)};
    ReleaseDC(nullptr,dc);
    return f;
}
void fonts(HWND h,bool systemChanged=true) {
    if(systemChanged) {
        dialogFonts.release();
        dialogFonts=createFonts(GetDpiForWindow(h)*100);
    }
    auto old=std::exchange(workspaceFonts,createFonts(workspaceDpi(h),preferences.textSize));
    auto& f=workspaceFonts;
    for(int id:{QUERY,FIND_TERM,DIFF_QUERY,DIFF_COUNT,HEADING,STATUS}) {
        auto face=id==HEADING?(localMode?f.compactBold:f.heading):(id==STATUS || id==DIFF_COUNT)?f.smallFont:f.bodyFont;
        send(h,id,WM_SETFONT,(WPARAM)face,TRUE);
    }
    for(int id:{LOCAL_SUMMARY,LOCAL_BODY,CF_QUERY,COMPARE_QUERY}) {
        send(h,id,WM_SETFONT,(WPARAM)f.compactFont,TRUE);
        send(h,id,EM_SETMARGINS,EC_LEFTMARGIN|EC_RIGHTMARGIN,0);
    }
    send(h,LOG_SUBJECT,WM_SETFONT,(WPARAM)f.compactBold,TRUE);
    send(h,STASH_HINT,WM_SETFONT,(WPARAM)f.smallFont,TRUE);
    send(h,LOG_MESSAGE,WM_SETFONT,(WPARAM)f.compactFont,TRUE);
    commitLinks.format(h);
    send(h,DETAIL,EM_SETZOOM,workspaceZoom.percent,100);
    send(h,PATCH_VIEW,LB_SETITEMHEIGHT,0,std::max(px(h,19+2*(preferences.textSize-13)),
        std::max(f.metrics.code,f.metrics.compact)+px(h,2)));
    send(h,LOG_FILES,LB_SETITEMHEIGHT,0,px(h,29));
    if(!localMode)send(h,ITEMS,LB_SETITEMHEIGHT,0,px(h,56));
    old.release();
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
constexpr int draftPullGlyph=-1;
void glyph(HDC dc,int id,int x,int y,int size,COLORREF color) {
    Gdiplus::Graphics g(dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.TranslateTransform(float(x),float(y));g.ScaleTransform(size/24.f,size/24.f);
    Gdiplus::Pen p(rgb(color),1.8f);
    p.SetLineJoin(Gdiplus::LineJoinRound);p.SetStartCap(Gdiplus::LineCapRound);p.SetEndCap(Gdiplus::LineCapRound);
    auto line=[&](int x1,int y1,int x2,int y2){g.DrawLine(&p,x1,y1,x2,y2);};
    if(id==DIFF_PREV || id==DIFF_NEXT) {
        int y=id==DIFF_PREV?8:16;
        line(5,24-y,12,y);line(12,y,19,24-y);
    } else if(id==DIFF_CLOSE) {
        line(5,5,19,19);line(5,19,19,5);
    } else if(id==DIFF_OPTIONS) {
        g.DrawEllipse(&p,4,4,16,16);g.DrawEllipse(&p,9,9,6,6);
        g.TranslateTransform(12.f,12.f);
        Gdiplus::Pen tooth(rgb(color),3.5f);
        for(int i=0;i<8;++i){g.DrawLine(&tooth,0,-11,0,-8);g.RotateTransform(45.f);}
    } else if(id==LIB_PIN || id==LIB_UNPIN) {
        Gdiplus::Point pin[]={{9,3},{21,15},{17,15},{13,18},{12,21},{3,12},{6,11},{9,7}};
        if(id==LIB_UNPIN) {
            Gdiplus::SolidBrush head(rgb(color));
            g.FillPolygon(&head,pin,8);
        }
        g.DrawPolygon(&p,pin,8);line(8,16,2,22);
    } else if(id==CLONE_LOCK) {
        g.DrawRectangle(&p,4,10,16,11);g.DrawArc(&p,7,2,10,10,180,180);
        line(7,7,7,10);line(17,7,17,10);line(12,14,12,17);
    } else if(id==CLONE_FORK) {
        g.DrawEllipse(&p,2,2,6,6);g.DrawEllipse(&p,16,2,6,6);g.DrawEllipse(&p,9,16,6,6);
        line(5,8,5,11);line(19,8,19,11);line(5,11,19,11);line(12,11,12,16);
    } else if(id==OPT_UNDERLINE) {
        g.DrawEllipse(&p,10,2,4,4);
        line(3,8,12,10);line(12,10,21,8);line(12,10,12,14);
        line(12,14,7,22);line(12,14,17,22);
    } else if(id==OPT_LIGHT) {
        g.DrawEllipse(&p,7,7,10,10);line(12,1,12,4);line(12,20,12,23);line(1,12,4,12);line(20,12,23,12);
        line(4,4,6,6);line(18,18,20,20);line(4,20,6,18);line(18,6,20,4);
    } else if(id==OPT_ACCOUNT) {
        g.DrawEllipse(&p,2,2,20,20);g.DrawEllipse(&p,7,2,10,20);line(2,12,22,12);
    } else if(id==QUERY) {
        g.DrawEllipse(&p,3,3,13,13);line(14,14,21,21);
    } else if(id==CREDIT_EDIT) {
        g.DrawEllipse(&p,4,3,8,8);g.DrawArc(&p,1,13,14,14,180,180);
        g.DrawArc(&p,10,3,8,8,-76,154);g.DrawArc(&p,9,13,13,14,-78,78);
    } else if(id==FETCH_NOTICE) {
        g.DrawEllipse(&p,2,2,20,20);line(12,7,12,13);line(12,17,12,17);
    } else if(id==CONFLICT_NOTICE) {
        line(12,2,1,21);line(1,21,23,21);line(23,21,12,2);
        line(12,9,12,14);line(12,17,12,17);
    } else if(id==SUMMARY_HINT) {
        g.DrawArc(&p,5,2,14,14,145,250);line(6,13,9,17);line(18,13,15,17);
        line(9,17,15,17);line(10,20,14,20);line(11,22,13,22);
    } else if(id==TOOL_EDITOR) {
        line(7,6,1,12);line(1,12,7,18);line(17,6,23,12);line(23,12,17,18);line(14,3,10,21);
    } else if(id==EMPTY_WEB) {
        line(10,4,3,4);line(3,4,3,21);line(3,21,20,21);line(20,21,20,14);
        line(13,3,21,3);line(21,3,21,11);line(21,3,10,14);
    } else if(id==PICKER_LIST) {
        line(3,12,9,18);line(9,18,21,5);
    } else if(id==FORK_ISSUE) {
        g.DrawEllipse(&p,2,2,20,20);
        Gdiplus::SolidBrush dot(rgb(color));g.FillEllipse(&dot,9,9,6,6);
    } else if(id==PICKER_PULLS || id==draftPullGlyph) {
        g.DrawEllipse(&p,2,2,5,5);g.DrawEllipse(&p,2,17,5,5);g.DrawEllipse(&p,16,17,5,5);
        line(5,7,5,17);
        if(id==draftPullGlyph) {
            Gdiplus::SolidBrush dot(rgb(color));
            for(int y:{2,7,12})g.FillEllipse(&dot,17,y,3,3);
        } else {
            line(18,17,18,8);line(18,8,15,5);line(15,5,11,5);
            line(14,2,11,5);line(14,8,11,5);
        }
    } else if(id==BRANCH_PICK || id==BRAND) {
        g.DrawEllipse(&p,3,2,5,5);g.DrawEllipse(&p,3,17,5,5);g.DrawEllipse(&p,16,2,5,5);
        line(6,7,6,17);g.DrawBezier(&p,18,7,18,15,8,10,6,17);
    } else if(id==BRANCH_MERGE) {
        g.DrawEllipse(&p,3,2,5,5);g.DrawEllipse(&p,3,17,5,5);g.DrawEllipse(&p,16,13,5,5);
        line(5,7,5,17);g.DrawBezier(&p,5,7,5,14,10,15,16,15);
    } else if(id==PR_FILE_ACTIONS) {
        Gdiplus::SolidBrush dot(rgb(color));
        for(int x:{2,10,18})g.FillEllipse(&dot,x,10,4,4);
    } else if(id==FILE_JUMP || id==LOG_JUMP) {
        g.DrawEllipse(&p,3,3,13,13);line(14,14,21,21);
    } else if(id==CF_TOGGLE_BAR) {
        line(2,5,22,5);line(6,12,18,12);line(10,19,14,19);
    } else if(id==LOG_EXPAND) {
        // Paired chevrons show whether the next action opens or folds the note.
        int tip=localView.expanded?9:2,edge=localView.expanded?3:8;
        line(5,edge,12,tip);line(12,tip,19,edge);
        line(5,24-edge,12,24-tip);line(12,24-tip,19,24-edge);
    } else if(id==LOG_SUBJECT) {
        line(1,12,6,12);g.DrawEllipse(&p,6,6,12,12);line(18,12,23,12);
    } else if(id==LOG_COPY) {
        g.DrawRectangle(&p,8,8,13,13);
        line(15,5,15,3);line(15,3,3,3);line(3,3,3,15);line(3,15,5,15);
    } else if(id==LOG_TAGS) {
        Gdiplus::Point points[]={{3,3},{12,3},{22,13},{13,22},{3,12},{3,3}};
        g.DrawLines(&p,points,6);g.DrawEllipse(&p,7,7,3,3);
    } else if(id==LOG_WEB) {
        line(12,21,12,3);line(4,11,12,3);line(20,11,12,3);
    } else if(id==PUBLISH_REPO || id==GIT_PUSH || id==GIT_PULL) {
        int from=id==GIT_PULL?3:15,to=id==GIT_PULL?15:3;
        line(12,from,12,to);line(7,to+(from-to)/2,12,to);line(17,to+(from-to)/2,12,to);
        line(3,15,3,20);line(3,20,21,20);line(21,15,21,20);
    } else if(id==RELOAD) {
        g.DrawArc(&p,3,3,18,18,2,295);line(17,1,17,6);line(12,6,17,6);
    } else if(id==ACCOUNTS || id==ACCOUNT_CENTER || id==QUICK_LOGIN) {
        g.DrawEllipse(&p,7,2,10,10);g.DrawArc(&p,3,13,18,17,180,180);
    } else if(id==CREATE_REPO) {
        line(18,9,18,3);line(18,3,3,3);line(3,3,3,20);line(3,20,11,20);
        line(3,15,11,15);line(7,3,7,15);line(17,12,17,22);line(12,17,22,17);
    } else if(id==LOCAL_OPEN || id==WORKTREE_PICK) {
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
#include "welcome.inc"
#include "title_draw.inc"
void drawDirectory(HWND h,const Directory& directory,const DRAWITEMSTRUCT& item) {
    auto u=[&](int n){return px(h,n);};
    auto dc=item.hDC;auto rect=item.rcItem;
    bool picked=(item.itemState&ODS_SELECTED)!=0;
    fill(dc,rect,picked?highlight:surface);
    if(item.itemID>=directory.visible.size())return;
    int i=directory.visible[item.itemID];
    if(i<0) {
        int mid=(rect.top+rect.bottom)/2;
        if(picked)fill(dc,{0,rect.top,u(3),rect.bottom},blue);
        glyph(dc,REPOSITORY,u(18),mid-u(11),u(22),muted);
        label(dc,{u(56),rect.top+u(4),rect.right-u(16),mid},selected<0?L"本地档案   ·   当前":L"本地档案",uiFonts(h).bodyFont,picked?accent:ink);
        label(dc,{u(56),mid,rect.right-u(16),rect.bottom-u(5)},L"不使用已登录账号",uiFonts(h).smallFont,muted);
        return;
    }
    const auto& profile=directory.items().at(i);
    bool current=!directory.routes && selected==i;
    auto title=directory.routes?wide(profile.value("name","")):wide(display(profile));
    if(current)title+=L"   ·   当前账号";
    auto detail=directory.routes?wide(profile.value("host",""))+L":"+std::to_wstring(profile.value("port",0)):
        profile.contains("sshRepo")?wide(profile.value("sshRepo","")):L"GitHub.com";
    if(!directory.routes && !pool::binding(profile).id.empty())
        detail+=L"   ·   本机端口 "+std::to_wstring(profile.value("port",0));
    if(!directory.routes)for(auto field:{"group","note"}) {
        auto value=profile.value(field,"");
        if(!value.empty())detail+=L"   ·   "+wide(value);
    }
    int mid=(rect.top+rect.bottom)/2;
    if(picked)fill(dc,{0,rect.top,u(3),rect.bottom},blue);
    avatar(h,dc,u(14),mid-u(15),u(30),wide(profile.value(directory.routes?"name":"login","")));
    label(dc,{u(56),rect.top+u(4),rect.right-u(102),mid},title,uiFonts(h).bodyFont,picked?accent:ink);
    label(dc,{u(56),mid,rect.right-u(102),rect.bottom-u(5)},detail,uiFonts(h).smallFont,muted);
    RECT badge{rect.right-u(89),mid-u(12),rect.right-u(15),mid+u(12)};
    fill(dc,badge,picked?surface:canvas);label(dc,badge,routeName(profile),uiFonts(h).compactBold,ink,DT_CENTER);
    fill(dc,{u(56),rect.bottom-1,rect.right,rect.bottom},border());
}
void drawDiffSearch(HWND h,HDC dc) {
    auto field=GetDlgItem(h,DIFF_QUERY);
    if(!IsWindowVisible(field))return;
    auto r=inputBounds(h,field);
    inputFrame(h,dc,r,GetFocus()==field);
    glyph(dc,QUERY,r.left+px(h,6),(r.top+r.bottom)/2-px(h,8),px(h,16),muted);
}
bool trackButtonHover(HWND item,UINT msg) {
    if(msg==WM_MOUSEMOVE && hovered!=item) {
        TRACKMOUSEEVENT event{sizeof event,TME_LEAVE,item,0};
        TrackMouseEvent(&event);hovered=item;InvalidateRect(item,nullptr,FALSE);
    }
    if(msg==WM_MOUSELEAVE || msg==WM_NCDESTROY) {
        if(hovered==item)hovered=nullptr;
        if(msg==WM_MOUSELEAVE)InvalidateRect(item,nullptr,FALSE);
    }
    if(msg==WM_SETCURSOR && IsWindowEnabled(item)){SetCursor(LoadCursorW(nullptr,IDC_HAND));return true;}
    return false;
}
bool diffSearchButton(HWND h,const DRAWITEMSTRUCT& d) {
    int id=d.CtlID;
    if(id==REVIEW_INFO) {
        auto r=d.rcItem;
        auto& fonts=uiFonts(h);
        fill(d.hDC,r,canvas);
        int x=px(h,10);
        label(d.hDC,{x,0,x+px(h,38),r.bottom},L"修改",fonts.compactBold,accent);
        bool shortcuts=r.right>px(h,415);
        label(d.hDC,{x+px(h,40),0,r.right-px(h,shortcuts?136:6),r.bottom},text(h,id),fonts.compactFont,ink);
        if(shortcuts)
            label(d.hDC,{r.right-px(h,132),0,r.right-px(h,8),r.bottom},L"Shift+F7  /  F7",fonts.smallFont,muted,DT_RIGHT);
        return true;
    }
    if(id==DIFF_CONTEXT) {
        auto dc=d.hDC;auto r=d.rcItem;
        bool hot=hovered==d.hwndItem || (d.itemState&ODS_SELECTED);
        auto caption=text(h,id);
        bool extra=caption.starts_with(L"展开 ");
        fill(dc,r,surface);
        auto brush=SelectObject(dc,GetStockObject(DC_BRUSH));
        auto pen=SelectObject(dc,GetStockObject(DC_PEN));
        SetDCBrushColor(dc,hot || extra?highlight:canvas);
        SetDCPenColor(dc,hot?accent:border());
        RoundRect(dc,0,0,r.right,r.bottom,px(h,9),px(h,9));
        SelectObject(dc,pen);SelectObject(dc,brush);
        label(dc,r,caption,uiFonts(h).compactFont,extra || hot?accent:ink,DT_CENTER);
        if(d.itemState&ODS_FOCUS){InflateRect(&r,-3,-3);DrawFocusRect(dc,&r);}
        return true;
    }
    bool reviewing=id>=REVIEW_PREV && id<=REVIEW_CLOSE;
    if(!reviewing && id!=DIFF_CLEAR && id!=DIFF_PREV && id!=DIFF_NEXT && id!=DIFF_CLOSE)return false;
    bool hot=hovered==d.hwndItem || (d.itemState&ODS_SELECTED);
    auto r=d.rcItem;
    auto fg=(d.itemState&ODS_DISABLED)?border():hot || id==DIFF_CLEAR?accent:ink;
    fill(d.hDC,r,hot?highlight:reviewing?canvas:surface);
    if(id==DIFF_CLEAR) {
        if(!(d.itemState&ODS_DISABLED))label(d.hDC,r,L"清空",uiFonts(h).compactFont,fg,DT_CENTER);
    } else {
        int size=px(h,16);
        int icon=id==REVIEW_PREV?DIFF_PREV:id==REVIEW_NEXT?DIFF_NEXT:id==REVIEW_CLOSE?DIFF_CLOSE:id;
        glyph(d.hDC,icon,(r.right-size)/2,(r.bottom-size)/2,size,fg);
    }
    if(d.itemState&ODS_FOCUS){InflateRect(&r,-1,-1);DrawFocusRect(d.hDC,&r);}
    return true;
}
void drawWorkspaceInputs(HWND h,HDC dc) {
    drawDiffSearch(h,dc);
    for(int id:{LOCAL_SUMMARY,LOCAL_BODY,CF_QUERY}) {
        auto field=GetDlgItem(h,id);
        if(!IsWindowVisible(field))continue;
        auto rect=inputBounds(h,field);
        inputFrame(h,dc,rect,GetFocus()==field);
    }
}
void paintFrame(HWND h,HDC dc) {
    RECT r{};GetClientRect(h,&r);
    auto u=[&](int n){return px(h,n);};
    fill(dc,r,surface);
    int ft=footerTop(h),bar=toolbarHeight(h);
    if(cloning.job){cloning.draw(h,dc,r);titleBar.draw(h,dc,r);return;}
    if(welcome()){welcomeFrame(h,dc,r);return;}
    fill(dc,{0,0,r.right,bar},toolbar);
    titleBar.draw(h,dc,r);
    if(noticeHeight(h)) {
        int end=bar+noticeHeight(h);
        fill(dc,{0,bar,r.right,end-1},noticeBar()==NoticeBar::fetch?fetchNotice.background():surface);
        fill(dc,{0,end-1,r.right,end},border());
        bar=end;
    }
    fill(dc,{0,ft,r.right,r.bottom},canvas);
    fill(dc,{0,ft,r.right,ft+1},border());
    fill(dc,{0,contentTop(h),r.right,contentTop(h)+1},border());
    if(divider.right) {
        fill(dc,divider,canvas);
        fill(dc,{divider.left,divider.top,divider.left+1,divider.bottom},border());
        if(localMode){localFrame(h,dc,r,bar,ft);drawWorkspaceInputs(h,dc);}
    }
}
#include "emoji.inc"
#include "patch.inc"
#include "checkout_notice.inc"
#include "image_draw.inc"
void diffButton(HWND h,const DRAWITEMSTRUCT& d,bool filtered,COLORREF background) {
    auto u=[&](int n){return px(h,n);};
    auto dc=d.hDC;auto r=d.rcItem;
    bool active=GetPropW(d.hwndItem,L"MyGitHub.DiffPanel")!=nullptr;
    bool hot=active || hovered==d.hwndItem || (d.itemState&ODS_SELECTED);
    auto fg=(d.itemState&ODS_DISABLED)?muted:filtered || hot?accent:ink;
    fill(dc,r,hot?highlight:background);
    int mid=(r.top+r.bottom)/2;
    if(filtered)label(dc,{r.left,0,r.right-u(33),r.bottom},L"已过滤",uiFonts(h).compactFont,fg,DT_CENTER);
    glyph(dc,DIFF_OPTIONS,r.right-u(32),mid-u(8),u(16),fg);
    auto x=r.right-u(9);
    POINT arrow[]={{x-u(4),mid-u(2)},{x+u(4),mid-u(2)},{x,mid+u(2)}};
    auto brush=SelectObject(dc,GetStockObject(DC_BRUSH)),pen=SelectObject(dc,GetStockObject(NULL_PEN));
    SetDCBrushColor(dc,fg);Polygon(dc,arrow,3);SelectObject(dc,brush);SelectObject(dc,pen);
    if(d.itemState&ODS_FOCUS){InflateRect(&r,-1,-1);DrawFocusRect(dc,&r);}
}
std::wstring changeTabNumber(const std::wstring& caption) {
    auto start=caption.find_first_of(L"0123456789");
    return start==caption.npos?L"":caption.substr(start);
}
void countTab(HWND h,HDC dc,RECT r,const std::wstring& title,const std::wstring& number,HFONT font,COLORREF color) {
    if(number.empty()){label(dc,r,title,font,color,DT_CENTER);return;}
    auto u=[&](int n){return px(h,n);};
    int w=std::max(u(19),labelWidth(dc,number,uiFonts(h).smallFont)+u(10));
    int gap=u(5),mid=(r.top+r.bottom)/2;
    int width=std::min(labelWidth(dc,title,font),std::max(0,int(r.right-r.left)-w-gap));
    int left=(r.left+r.right-w-width-gap)/2,start=left+width+gap;
    label(dc,{left,r.top,start-gap,r.bottom},title,font,color);
    RECT badge{start,mid-u(8),start+w,mid+u(8)};
    auto brush=SelectObject(dc,GetStockObject(DC_BRUSH));
    auto pen=SelectObject(dc,GetStockObject(NULL_PEN));
    SetDCBrushColor(dc,dark?RGB(52,61,72):RGB(231,235,239));
    RoundRect(dc,badge.left,badge.top,badge.right,badge.bottom,u(16),u(16));
    SelectObject(dc,pen);SelectObject(dc,brush);
    label(dc,badge,number,uiFonts(h).smallFont,ink,DT_CENTER);
}
void fileJumpButton(HWND h,const DRAWITEMSTRUCT& d) {
    auto r=d.rcItem;
    bool active=!(d.itemState&ODS_DISABLED) && (hovered==d.hwndItem || (d.itemState&(ODS_SELECTED|ODS_FOCUS)));
    fill(d.hDC,r,active?highlight:canvas);
    int size=px(h,16);
    glyph(d.hDC,d.CtlID,(r.right-size)/2,(r.bottom-size)/2,size,active?accent:muted);
    if((d.itemState&ODS_FOCUS) && !(d.itemState&ODS_NOFOCUSRECT)) {
        InflateRect(&r,-2,-2);DrawFocusRect(d.hDC,&r);
    }
}
void drawControl(HWND h,const DRAWITEMSTRUCT& d) {
    int id=d.CtlID;auto dc=d.hDC;RECT r=d.rcItem;
    auto u=[&](int n){return px(h,n);};
    auto mid=(r.top+r.bottom)/2;
    bool hit=(d.itemState&ODS_SELECTED)!=0;
    bool hot=hovered==d.hwndItem;
    bool disabled=(d.itemState&ODS_DISABLED)!=0;
    if(id==BRANCH_BADGE){drawBranchBadge(h,d,hot,hit);return;}
    if(id==ZOOM_HINT) {
        fill(dc,r,dark?RGB(9,13,18):RGB(49,56,65));
        label(dc,r,text(h,id),uiFonts(h).heading,white,DT_CENTER);
        return;
    }
    if(id==VIEW_FULLSCREEN || id==FULLSCREEN_HINT){fullScreen.draw(h,d,hot || hit);return;}
    if(TitleBar::control(id)){titleBar.button(h,d,hot,hit);return;}
    if(welcome() && (id==IMPORT_ZIP || id==ACCOUNT_CENTER || id==ROUTE_CENTER || id==APP_OPTIONS || id==RECENT_LOCAL)) {
        fill(dc,r,surface);
        label(dc,r,text(h,id),uiFonts(h).smallFont,hot?blue:accent);
        if(d.itemState&ODS_FOCUS)DrawFocusRect(dc,&r);
        return;
    }
    if(diffSearchButton(h,d))return;
    if(id==DIFF_OPTIONS){diffButton(h,d,localView.ignoreWhitespace(),localLog || localView.stash?canvas:surface);return;}
    if(id==FILE_JUMP || id==LOG_JUMP){fileJumpButton(h,d);return;}
    if(id==PATCH_VIEW){patchView.draw(h,d);return;}
    if(id==DIFF_NOTICE){patchView.drawNotice(h,d);return;}
    if(id==DIFF_CHECKOUT){CheckoutNotice::draw(h,d,hot || hit);return;}
    if(id==MOVE_VIEW){drawMove(h,d,localView.files);return;}
    if(id==PIC_VIEW){paintPictures(h,d);return;}
    if(id==GUTTER){reader.gutter(h,d);return;}
    if(id==CONFLICT_NOTICE || id==CONFLICT_REVIEW)conflictNotice.draw(h,d,hot,hit,disabled);
    else if(id==HISTORY_NOTICE || HistoryNotice::button(id))historyNotice.draw(h,d,hot,hit,disabled);
    else if(id==FETCH_NOTICE || FetchNotice::button(id))fetchNotice.draw(h,d,hot,hit,disabled);
    else if(localMode && (id==ITEMS || id==LOG_FILES))localRow(h,d);
    else if(id>=PIC_TWO && id<=PIC_DIFF) {
        bool active=id==imageReview.mode;
        fill(dc,r,active?blue:hot || hit?highlight:surface);
        auto line=active?blue:border();
        fill(dc,{0,0,r.right,1},line);fill(dc,{0,r.bottom-1,r.right,r.bottom},line);
        fill(dc,{0,0,1,r.bottom},line);
        if(id==PIC_DIFF)fill(dc,{r.right-1,0,r.right,r.bottom},line);
        label(dc,r,text(h,id),uiFonts(h).compactFont,active?white:ink,DT_CENTER);
    } else if(id==LOG_RECENT) {
        bool link=!disabled && (hot || hit || GetFocus()==d.hwndItem);
        fill(dc,r,hit?highlight:canvas);
        auto box=r;InflateRect(&box,-u(4),0);
        label(dc,box,recentCommit.title,uiFonts(h).compactFont,disabled?muted:link?accent:ink);
        if(link && preferences.underlineLinks) {
            int end=std::min<int>(box.right,box.left+labelWidth(dc,recentCommit.title,uiFonts(h).compactFont));
            fill(dc,{box.left,box.bottom-u(2),end,box.bottom-u(2)+1},accent);
        }
    } else if(id==COMMIT_IDENTITY) {
        fill(dc,r,hot || hit?highlight:canvas);
        avatar(h,dc,u(1),u(1),u(23),localView.author);
        if(localView.emailWarning) {
            Gdiplus::Graphics g(dc);
            g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            g.ScaleTransform(u(25)/25.f,u(25)/25.f);
            Gdiplus::SolidBrush rim(rgb(canvas)),gold(rgb(RGB(255,196,47))),mark(rgb(RGB(64,43,0)));
            g.FillEllipse(&rim,11,11,15,15);g.FillEllipse(&gold,13,13,12,12);
            g.FillRectangle(&mark,18,15,2,5);g.FillEllipse(&mark,18,21,2,2);
        }
    } else if(id==COMMIT_OPTIONS) {
        bool active=localView.signOff || localView.allowEmpty || localView.pushAfterCommit;
        fill(dc,r,hot || hit || active?highlight:surface);
        glyph(dc,DIFF_OPTIONS,(r.right-u(16))/2,mid-u(8),u(16),disabled?muted:active || hot || hit?accent:muted);
    } else if(id==CREDIT_EDIT || id==SUMMARY_HINT) {
        bool hint=id==SUMMARY_HINT;
        auto fg=disabled?muted:hot || hit?accent:hint?(dark?RGB(227,179,65):RGB(154,103,0)):muted;
        fill(dc,r,hot || hit?highlight:surface);
        glyph(dc,id,hint?u(2):u(3),mid-u(8),u(16),fg);
        if(!hint)label(dc,{u(25),0,r.right-u(4),r.bottom},text(h,id),uiFonts(h).compactFont,fg);
    } else if(id==EMPTY_PR_MORE || (id==EMPTY_ACTION && !localView.suggestions.empty() &&
              !localView.suggestions.front().compareUrl.empty())) {
        bool arrow=id==EMPTY_PR_MORE,open=IsWindowVisible(GetDlgItem(h,EMPTY_PR_CHOICES));
        auto bg=disabled?canvas:(hit || (arrow && open))?actionDown:hot?actionHover:blue;
        auto fg=disabled?muted:white;
        fill(dc,r,highlight);
        auto pen=SelectObject(dc,GetStockObject(DC_PEN)),brush=SelectObject(dc,GetStockObject(DC_BRUSH));
        SetDCPenColor(dc,disabled?border():bg);SetDCBrushColor(dc,bg);
        RoundRect(dc,arrow?-u(9):0,0,r.right+(arrow?0:u(9)),r.bottom,u(11),u(11));
        SelectObject(dc,brush);SelectObject(dc,pen);
        if(arrow) {
            fill(dc,{0,0,1,r.bottom},disabled?border():mygh::appearance::blend(blue,white,36));
            Gdiplus::Graphics g(dc);g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            Gdiplus::SolidBrush marker(rgb(fg));
            int x=r.right/2,dy=open?-u(2):u(2);
            Gdiplus::Point triangle[]={{x-u(4),mid-dy},{x+u(4),mid-dy},{x,mid+dy}};
            g.FillPolygon(&marker,triangle,3);
        } else label(dc,r,text(h,id),uiFonts(h).compactFont,fg,DT_CENTER);
    } else if(id==TOOL_SETTINGS) {
        fill(dc,r,hot || hit?highlight:surface);
        label(dc,r,L"选项",uiFonts(h).compactFont,disabled?muted:accent,DT_CENTER);
    } else if(id==COMPARE_END) {
        fill(dc,r,hot || hit?highlight:surface);
        label(dc,r,L"×",uiFonts(h).bodyFont,hot?accent:muted,DT_CENTER);
    } else if(id>=COMPARE_BEHIND && id<=COMPARE_OPTIONS) {
        bool merge=id==COMPARE_MERGE || id==COMPARE_OPTIONS;
        bool left=id==COMPARE_BEHIND || id==COMPARE_MERGE;
        bool selectedHalf=merge || (left==localView.incoming);
        auto bg=selectedHalf?(hit?actionDown:hot?actionHover:blue):hot?highlight:surface;
        auto fg=selectedHalf?white:disabled?muted:ink;
        fill(dc,r,canvas);
        auto pen=SelectObject(dc,GetStockObject(DC_PEN)),brush=SelectObject(dc,GetStockObject(DC_BRUSH));
        SetDCPenColor(dc,selectedHalf?bg:border());SetDCBrushColor(dc,bg);
        RoundRect(dc,left?0:-u(9),0,r.right+(left?u(9):0),r.bottom,u(10),u(10));
        SelectObject(dc,brush);SelectObject(dc,pen);
        if(id==COMPARE_OPTIONS) {
            fill(dc,{0,0,1,r.bottom},RGB(91,159,233));
            label(dc,r,L"▾",uiFonts(h).bodyFont,fg,DT_CENTER);
        } else {
            RECT box=r;
            if(merge){glyph(dc,BRANCH_MERGE,u(10),mid-u(8),u(16),fg);box.left+=u(30);box.right-=u(10);}
            label(dc,box,text(h,id),uiFonts(h).compactFont,fg,DT_CENTER);
        }
    } else if(id==LOG_INCLUDED || id==LOG_EXCLUDED) {
        fill(dc,r,hit?highlight:hot?canvas:surface);
        label(dc,r,text(h,id),uiFonts(h).compactBold,disabled?muted:accent,DT_CENTER);
        if(hot || hit)fill(dc,{u(8),r.bottom-u(2),r.right-u(8),r.bottom},accent);
    } else if((id==LOG_EXPAND || id==LOG_ACTIONS) && !localView.commits.multiple()) {
        auto fg=disabled?muted:hot || hit?accent:ink;
        fill(dc,r,surface);
        if(hot || hit) {
            auto brush=SelectObject(dc,GetStockObject(DC_BRUSH));
            auto pen=SelectObject(dc,GetStockObject(NULL_PEN));
            auto prior=SetDCBrushColor(dc,hit?highlight:canvas);
            RoundRect(dc,0,0,r.right,r.bottom,u(8),u(8));
            SetDCBrushColor(dc,prior);SelectObject(dc,pen);SelectObject(dc,brush);
        }
        if(id==LOG_EXPAND) {
            glyph(dc,id,u(5),mid-u(8),u(16),fg);
            label(dc,{u(24),0,r.right-u(2),r.bottom},localView.expanded?L"收起":L"展开",uiFonts(h).compactFont,fg);
        } else glyph(dc,PR_FILE_ACTIONS,(r.right-u(16))/2,mid-u(8),u(16),fg);
    } else if(id==LOG_PEOPLE) {
        drawPeopleLink(h,dc,r,hot,hit,disabled);
    } else if(id==LOG_COPY) {
        auto fg=disabled?muted:hot?accent:ink;
        fill(dc,r,hit?highlight:hot?canvas:surface);
        if(localView.commits.multiple())label(dc,{u(4),0,r.right-u(22),r.bottom},L"复制全部 ID",uiFonts(h).compactFont,fg);
        else {
            glyph(dc,LOG_SUBJECT,u(2),mid-u(8),u(16),hot?accent:muted);
            label(dc,{u(22),0,r.right-u(22),r.bottom},wide(localView.summary.sha.substr(0,8)),uiFonts(h).mono,fg);
        }
        glyph(dc,id,r.right-u(19),mid-u(8),u(16),fg);
    } else if(id==LOG_TAGS) {
        fill(dc,r,surface);
        tagBadge(h,dc,r,text(h,id),false,hot || hit);
    } else if(id==STASH_CHOOSE) {
        auto fg=disabled?muted:hot?accent:ink;
        fill(dc,r,surface);
        auto brush=SelectObject(dc,GetStockObject(DC_BRUSH)),pen=SelectObject(dc,GetStockObject(DC_PEN));
        SetDCPenColor(dc,hot?accent:border());SetDCBrushColor(dc,hit?highlight:hot?canvas:surface);
        RoundRect(dc,0,0,r.right,r.bottom,u(9),u(9));
        SelectObject(dc,pen);SelectObject(dc,brush);
        label(dc,{u(9),0,r.right-u(25),r.bottom},text(h,id),uiFonts(h).compactBold,fg);
        Gdiplus::Graphics g(dc);g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        Gdiplus::SolidBrush arrow(rgb(fg));
        int x=r.right-u(13);
        Gdiplus::Point triangle[]={{x-u(4),mid-u(2)},{x+u(4),mid-u(2)},{x,mid+u(2)}};
        g.FillPolygon(&arrow,triangle,3);
    } else if(id==STASH_VIEW) {
        auto fg=localView.stash?white:ink;
        fill(dc,r,localView.stash?blue:hot?highlight:surface);
        fill(dc,{0,0,r.right,1},border());
        glyph(dc,REPOSITORY,u(10),mid-u(8),u(16),fg);
        label(dc,{u(34),0,r.right-u(22),r.bottom},text(h,id),uiFonts(h).compactBold,fg);
        label(dc,{r.right-u(21),0,r.right,r.bottom},localView.stash?L"‹":L"›",uiFonts(h).bodyFont,fg,DT_CENTER);
    } else if(id==CF_OPTIONS) {
        bool open=GetPropW(d.hwndItem,L"MyGitHub.FilterPanel")!=nullptr;
        int groups=changeList.groups();
        auto fg=disabled?muted:groups || open?accent:ink;
        fill(dc,r,surface);
        auto brush=SelectObject(dc,GetStockObject(DC_BRUSH));
        auto pen=SelectObject(dc,GetStockObject(DC_PEN));
        SetDCBrushColor(dc,open || hit || hot?highlight:surface);
        SetDCPenColor(dc,open || groups?accent:border());
        RoundRect(dc,0,0,r.right,r.bottom,u(9),u(9));
        SelectObject(dc,pen);SelectObject(dc,brush);
        glyph(dc,CF_TOGGLE_BAR,u(groups?5:10),mid-u(8),u(16),fg);
        if(groups) {
            RECT badge{u(22),mid-u(8),u(38),mid+u(8)};
            {
                Gdiplus::Graphics g(dc);g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
                Gdiplus::SolidBrush dot(rgb(disabled?muted:blue));
                g.FillEllipse(&dot,int(badge.left),int(badge.top),u(16),u(16));
            }
            label(dc,badge,displayCount(groups),uiFonts(h).smallFont,white,DT_CENTER);
        }
        int x=u(groups?44:37),dy=open?-u(2):u(2);
        Gdiplus::Graphics g(dc);g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        Gdiplus::SolidBrush arrow(rgb(fg));
        Gdiplus::Point triangle[]={{x-u(4),mid-dy},{x+u(4),mid-dy},{x,mid+dy}};
        g.FillPolygon(&arrow,triangle,3);
    } else if(id==CF_TOGGLE_BAR || id==CF_PATH_CLEAR) {
        bool toggle=id==CF_TOGGLE_BAR;
        fill(dc,r,!disabled && (hot || hit)?highlight:toggle?canvas:surface);
        if(toggle) {
            glyph(dc,changeList.open?DIFF_PREV:id,(r.right-u(17))/2,mid-u(8),u(17),changeList.open?accent:muted);
            fill(dc,{0,r.bottom-1,r.right,r.bottom},border());
        } else if(!changeList.query.empty())glyph(dc,DIFF_CLOSE,(r.right-u(14))/2,mid-u(7),u(14),hot?accent:muted);
    } else if(id==MERGE_OVERVIEW) {
        fill(dc,r,hot || hit?highlight:canvas);
        label(dc,r,text(h,id)+L"  ›",uiFonts(h).compactFont,disabled?muted:accent,DT_CENTER);
    } else if(id==CF_REVIEW) {
        auto fg=dark?RGB(255,210,119):RGB(124,76,0);
        fill(dc,r,dark?(hot?RGB(85,66,32):RGB(61,48,26)):(hot?RGB(255,232,169):RGB(255,245,210)));
        fill(dc,{0,0,r.right,1},border());
        label(dc,r,text(h,id),uiFonts(h).compactFont,fg,DT_CENTER);
    } else if(id==PICK_ALL) {
        fill(dc,r,hot?highlight:canvas);
        if(!localView.merging())tickBox(h,dc,u(10),mid,changeList.all(),changeList.partial ||
            (changeList.checked && changeList.checked<changeList.eligible),false);
        label(dc,{u(localView.merging()?6:30),0,r.right-u(4),r.bottom},text(h,id),uiFonts(h).compactFont,ink,changeList.open?DT_LEFT:DT_CENTER);
        fill(dc,{0,r.bottom-1,r.right,r.bottom},border());
    } else if(localMode && ((id>=MENU_FILE && id<=MENU_HELP) || id==ACCOUNTS)) {
        if(id==titleBar.openMenu) {
            fill(dc,r,surface);
            label(dc,r,text(h,id),uiFonts(h).compactFont,ink,DT_CENTER);
            return;
        }
        bool menuFocus=TitleBar::menu(id) && TitleBar::menuFocused(h);
        if(menuFocus && GetFocus()==d.hwndItem)hot=true;
        auto color=hot || hit || titleBar.active?white:RGB(164,170,178);
        fill(dc,r,hot || hit?RGB(62,68,76):toolbar);
        fill(dc,{0,r.bottom-1,r.right,r.bottom},RGB(0,0,0));
        if(id==ACCOUNTS) {
            auto name=text(h,id);
            int left=std::max<int>(u(34),r.right-u(30)-labelWidth(dc,name,uiFonts(h).compactFont));
            glyph(dc,id,left-u(22),mid-u(8),u(16),color);
            label(dc,{left,0,r.right-u(28),r.bottom},name,uiFonts(h).compactFont,color);
            label(dc,{r.right-u(24),0,r.right-u(8),r.bottom},L"▾",uiFonts(h).compactFont,color,DT_CENTER);
        } else if(menuFocus) {
            auto name=text(h,id)+L"(&"+TitleBar::accessKeys[id-MENU_FILE]+L")";
            auto old=SelectObject(dc,uiFonts(h).compactFont);
            SetBkMode(dc,TRANSPARENT);SetTextColor(dc,color);
            DrawTextW(dc,name.c_str(),-1,&r,DT_SINGLELINE|DT_VCENTER|DT_CENTER);
            SelectObject(dc,old);
        } else label(dc,r,text(h,id),uiFonts(h).compactFont,color,DT_CENTER);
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
        label(dc,{u(43),r.top+u(4),r.right-u(10),sub.empty()?r.bottom:mid+u(1)},wide(row.value("title","")),uiFonts(h).bodyFont,hit?accent:ink);
        label(dc,{u(43),mid,r.right-u(10),r.bottom-u(5)},sub,uiFonts(h).smallFont,muted);
    } else if(id==BRANCH_PICK && branchProgress.visible()) {
        branchProgress.draw(h,dc,r);
    } else if(localMode && fetching.visible() && (id==RELOAD || id==SYNC_MORE)) {
        fetching.draw(h,dc,r,id,hit,hot,disabled);
    } else if(id==SYNC_MORE) {
        bool open=GetPropW(d.hwndItem,L"MyGitHub.SyncPanel")!=nullptr;
        fill(dc,r,open?surface:hit?RGB(20,24,29):hot && !disabled?RGB(52,60,70):toolbar);
        fill(dc,{r.right-1,0,r.right,r.bottom},open?border():RGB(67,74,83));
        Gdiplus::Graphics g(dc);g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        Gdiplus::SolidBrush arrow(rgb(open?ink:disabled?RGB(153,163,175):white));
        int x=r.right/2,dy=open?-u(2):u(2);
        Gdiplus::Point triangle[]={{x-u(4),mid-dy},{x+u(4),mid-dy},{x,mid+dy}};
        g.FillPolygon(&arrow,triangle,3);
    } else if(id==REPOSITORY || id==WORKTREE_PICK || id==BRANCH_PICK || id==RELOAD || id==ACCOUNTS) {
        bool open=localMode && (GetPropW(d.hwndItem,L"MyGitHub.Foldout") || (id==BRANCH_PICK && historyDrag.panel));
        auto fg=open?ink:white;
        fill(dc,r,open?surface:hit?RGB(20,24,29):hot && !disabled?RGB(52,60,70):toolbar);
        if(!open)fill(dc,{0,0,1,r.bottom},RGB(67,74,83));
        if(localMode && id==RELOAD)fill(dc,{r.right-1,0,r.right,r.bottom},RGB(67,74,83));
        RECT caption{u(36),mid-u(2),r.right-u(id==RELOAD?10:24),r.bottom-u(5)};
        bool hasPull=localMode && id==BRANCH_PICK && paintBranchBadge(h,dc,caption,mid,open);
        glyph(dc,hasPull?PICKER_PULLS:id==RELOAD && localMode?localView.syncIcon:id,u(10),mid-u(8),u(16),fg);
        auto title=id==REPOSITORY?L"当前仓库":id==WORKTREE_PICK?L"当前工作树":id==BRANCH_PICK?(localView.externalPick()?L"正在拣选":localView.externalRebase()?L"正在变基":localMode && localView.detached?L"分离 HEAD":localMode || overviewIndex()>=0?L"当前分支":L"工作区"):
            id==ACCOUNTS?L"GitHub 账号":L"刷新    F5";
        auto value=text(h,id);
        RECT detail{u(36),u(5),hasPull?caption.right:r.right-u(14),mid};
        if(localMode && id==RELOAD && localView.syncMenu) {
            // Desktop places the sync action above its smaller status line.
            detail.top=mid-u(2);detail.bottom=r.bottom-u(5);
            caption.top=u(5);caption.bottom=mid+u(2);
        }
        label(dc,detail,id==RELOAD && localMode?localView.syncTitle.c_str():title,uiFonts(h).smallFont,open?muted:RGB(183,193,205));
        if(localMode && id==RELOAD) {
            auto at=value.find(L"  ↓");
            if(at==value.npos)at=value.find(L"  ↑");
            if(at!=value.npos) {
                auto counts=value.substr(at);
                value.resize(at);
                label(dc,caption,counts,uiFonts(h).smallFont,fg,DT_RIGHT);
                caption.right-=labelWidth(dc,counts,uiFonts(h).smallFont)+u(4);
                if(labelWidth(dc,value,uiFonts(h).compactBold)>caption.right-caption.left && value.ends_with(L" origin"))
                    value.resize(value.size()-7);
            }
        }
        if(localMode && id==BRANCH_PICK)branchLabel(dc,caption,value,uiFonts(h).compactBold,fg);
        else label(dc,caption,value,uiFonts(h).compactBold,fg);
        if(id!=RELOAD && !disabled) {
            Gdiplus::Graphics g(dc);g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            Gdiplus::SolidBrush arrow(rgb(fg));
            int x=r.right-u(16),dy=open?-u(2):u(2);
            Gdiplus::Point triangle[]={{x-u(4),mid-dy},{x+u(4),mid-dy},{x,mid+dy}};
            g.FillPolygon(&arrow,triangle,3);
        }
    } else {
        bool tab=(id>=NAV && id<NAV+5) || id==WORKBENCH || (id>=REPO_TAB && id<REPO_TAB+7) || id==LOCAL_HISTORY || id==LOCAL_CHANGES;
        bool active=tab && (id==nav || (id==LOCAL_HISTORY && localLog) || (id==LOCAL_CHANGES && !localLog) ||
            (id>=REPO_TAB && id<REPO_TAB+7 && overviewIndex()>=0 && history.back().value("op","")==sections[id-REPO_TAB]));
        bool primary=id==CF_RELAX || id==BINARY_REVEAL || id==MODULE_OPEN || id==LOG_FILL || id==CLONE_RETRY || id==STASH_RESTORE || id==QUICK_LOGIN || id==OPEN_ROW || id==LOCAL_COMMIT || id==SEARCH || id==EMPTY_ACTION;
        bool welcomeAction=id==GIT_CLONE || id==QUICK_LOGIN || id==NEW_ACCOUNT || id==LOCAL_OPEN || id==CREATE_REPO || id==IMPORT_ZIP;
        fill(dc,r,(id==LOCAL_COMMIT || id==LOG_AMEND || id==LOG_UNDO)?canvas:id==EMPTY_ACTION?highlight:surface);
        if(tab) {
            if(hot && !disabled)fill(dc,r,canvas);
            fill(dc,{0,r.bottom-(active?u(3):1),r.right,r.bottom},active?blue:border());
        } else {
            auto bg=disabled?canvas:primary?(hit?actionDown:hot?actionHover:blue):hit?highlight:hot?canvas:surface;
            if(disabled && id==LOCAL_COMMIT)bg=mygh::appearance::blend(canvas,blue,dark?26:12);
            auto b=CreateSolidBrush(bg);auto p=CreatePen(PS_SOLID,1,primary && !disabled?bg:border());
            auto ob=SelectObject(dc,b),op=SelectObject(dc,p);
            RoundRect(dc,0,0,r.right,r.bottom,u(11),u(11));
            SelectObject(dc,op);SelectObject(dc,ob);DeleteObject(p);DeleteObject(b);
        }
        auto fg=disabled?muted:id==STASH_DROP?(dark?RGB(255,123,114):RGB(175,34,43)):primary?white:active?accent:ink;
        if(welcomeAction)
            glyph(dc,id,u(16),mid-u(9),u(18),fg);
        auto box=r;
        if(welcomeAction)box.left=u(42);
        if(id==TOOL_EDITOR) {
            auto caption=text(h,id);
            auto fits=[&]{return labelWidth(dc,caption,uiFonts(h).compactFont)+u(20)<=r.right;};
            if(!fits() && caption.starts_with(L"在 ") && caption.ends_with(L" 中打开"))
                caption=caption.substr(2,caption.size()-6);
            if(!fits())caption=L"在编辑器中打开";
            label(dc,box,caption,uiFonts(h).compactFont,fg,DT_CENTER);
        } else if(id==LOCAL_COMMIT)paintCommitCaption(h,dc,box,fg);
        else if(id==LOCAL_CHANGES) {
            countTab(h,dc,r,L"变更",changeTabNumber(text(h,id)),uiFonts(h).compactFont,ink);
            fill(dc,{r.right-1,0,r.right,r.bottom-1},border());
        } else label(dc,box,text(h,id),localMode?uiFonts(h).compactFont:uiFonts(h).bodyFont,fg,welcomeAction?DT_LEFT:DT_CENTER);
    }
    if((d.itemState&ODS_FOCUS) && !(d.itemState&ODS_NOFOCUSRECT)){
        InflateRect(&r,-3,-3);DrawFocusRect(dc,&r);
    }
}
