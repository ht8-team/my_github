std::wstring relativeTime(const Json& row) {
    if(preferences.absolute) {
        std::time_t stamp=row.value("time",0LL);
        std::tm local{};
        wchar_t buffer[32]{};
        if(stamp>0 && localtime_s(&local,&stamp)==0 && std::wcsftime(buffer,32,L"%Y-%m-%d %H:%M",&local))return buffer;
    }
    auto seconds=std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()).count()-row.value("time",0LL);
    if(seconds<60)return L"刚刚";
    if(seconds<3600)return std::to_wstring(seconds/60)+L" 分钟前";
    if(seconds<86400)return std::to_wstring(seconds/3600)+L" 小时前";
    return std::to_wstring(seconds/86400)+L" 天前";
}
void avatar(HWND h,HDC dc,int x,int y,int w,const std::wstring& name) {
    Gdiplus::SolidBrush bg(rgb(RGB(58,113,186)));
    {
        Gdiplus::Graphics g(dc);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);g.FillEllipse(&bg,x,y,w,w);
    }
    if(name.empty())glyph(dc,ACCOUNTS,x+px(h,3),y+px(h,3),w-px(h,6),white);
    else label(dc,{x,y,x+w,y+w},std::wstring(1,wchar_t(towupper(name.front()))),smallFont,white,DT_CENTER);
}
void tickBox(HWND h,HDC dc,int x,int mid,bool on,bool mixed,bool active) {
    int size=px(h,14),y=mid-size/2;
    Gdiplus::Graphics g(dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    Gdiplus::SolidBrush bg(rgb(on || mixed?blue:surface));
    Gdiplus::Pen outline(rgb(active?white:on || mixed?blue:muted),1.f);
    g.FillRectangle(&bg,x,y,size,size);g.DrawRectangle(&outline,x,y,size,size);
    Gdiplus::Pen mark(rgb(white),1.8f);
    if(mixed)g.DrawLine(&mark,x+3,mid,x+size-3,mid);
    else if(on){
        g.DrawLine(&mark,x+size/5,mid,x+size*2/5,y+size*3/4);
        g.DrawLine(&mark,x+size*2/5,y+size*3/4,x+size*4/5,y+size/4);
    }
}
int tagWidth(HWND h,HDC dc,const std::wstring& value) {
    SIZE size{};
    auto old=SelectObject(dc,compactFont);
    GetTextExtentPoint32W(dc,value.data(),int(value.size()),&size);
    SelectObject(dc,old);
    return px(h,30)+int(size.cx);
}
void tagBadge(HWND h,HDC dc,RECT r,const std::wstring& value,bool selected,bool hot=false) {
    auto u=[&](int n){return px(h,n);};
    auto bg=selected?RGB(7,78,162):hot?highlight:dark?RGB(42,51,62):RGB(234,239,244);
    auto brush=CreateSolidBrush(bg);
    auto old=SelectObject(dc,brush),pen=SelectObject(dc,GetStockObject(NULL_PEN));
    RoundRect(dc,r.left,r.top,r.right,r.bottom,u(9),u(9));
    SelectObject(dc,old);SelectObject(dc,pen);DeleteObject(brush);
    auto fg=selected?white:hot?accent:ink;
    glyph(dc,LOG_TAGS,r.left+u(5),(r.top+r.bottom-u(13))/2,u(13),fg);
    label(dc,{r.left+u(22),r.top,r.right-u(5),r.bottom},value,compactFont,fg);
}
void highlightPath(HWND h,HDC dc,RECT box,const std::wstring& name,int index,bool selected) {
    if(changeList.query.empty() || size_t(index)>=changeList.paths.size())return;
    ChangeList::Spans hits;
    if(!changeList.rank(changeList.paths[index],&hits))return;
    auto previous=SelectObject(dc,compactFont);
    SIZE size{};
    std::vector<int> ends(name.size());
    bool fits=GetTextExtentExPointW(dc,name.data(),int(name.size()),INT_MAX,nullptr,ends.data(),&size)
        && size.cx<=box.right-box.left;
    SelectObject(dc,previous);
    // DrawText may replace path components with ellipses in narrow lists.
    if(!fits)return;
    auto bg=selected?RGB(8,70,145):dark?RGB(109,83,25):RGB(255,231,153);
    for(auto [start,stop]:hits)if(stop<=int(ends.size())) {
        int left=start?ends[start-1]:0;
        fill(dc,{box.left+left,box.top+px(h,5),box.left+ends[stop-1],box.bottom-px(h,5)},bg);
    }
}
int labelWidth(HDC dc,const std::wstring& text,HFONT font) {
    auto previous=SelectObject(dc,font);
    SIZE extent{};GetTextExtentPoint32W(dc,text.data(),int(text.size()),&extent);
    SelectObject(dc,previous);
    return extent.cx;
}
// Git paths use forward slashes. Preserve the filename when a native
// DT_PATH_ELLIPSIS would treat the whole string as a single component.
void pathLabel(HDC dc,RECT box,const std::wstring& name,COLORREF fg,COLORREF secondary,HFONT font) {
    auto split=name.find_last_of(L"/\\");
    if(split==name.npos){label(dc,box,name,font,fg);return;}
    auto dir=name.substr(0,split+1),file=name.substr(split+1);
    int room=int(box.right-box.left)-labelWidth(dc,file,font);
    int width=std::min(room,labelWidth(dc,dir,font));
    if(width>0) {
        if(width<labelWidth(dc,dir,font)) {
            dir=L"…/";
            width=labelWidth(dc,dir,font);
            if(width>room)width=0;
        }
        if(width)label(dc,{box.left,box.top,box.left+width,box.bottom},dir,font,secondary);
        box.left+=width;
    }
    label(dc,box,file,font,fg);
}
// Return the remaining right edge so the path and metadata never overlap
// a large line count. Omit zero-only totals for binary and empty changes.
int lineCounts(HWND h,HDC dc,RECT area,const Json& counts) {
    if(!counts.is_object())return area.right;
    auto add=counts.value("added",0ULL),remove=counts.value("removed",0ULL);
    if(!add && !remove)return area.right;
    auto added=L"+"+std::to_wstring(add),removed=L"−"+std::to_wstring(remove);
    int w=labelWidth(dc,removed,compactBold),gap=px(h,8);
    int middle=area.right-w-gap,left=middle-labelWidth(dc,added,compactBold);
    if(left<area.left)return area.right;
    label(dc,{left,area.top,middle,area.bottom},added,compactBold,dark?RGB(86,211,100):RGB(26,127,55));
    label(dc,{middle+gap,area.top,area.right,area.bottom},removed,compactBold,dark?RGB(255,123,114):RGB(207,34,46));
    return left-gap;
}
void localRow(HWND h,const DRAWITEMSTRUCT& d,const Json* preview=nullptr) {
    auto dc=d.hDC;auto r=d.rcItem;int mid=(r.top+r.bottom)/2;
    auto u=[&](int n){return px(h,n);};
    bool files=d.CtlID==LOG_FILES;
    const auto& data=preview?*preview:files?localView.files:rows;
    bool picked=(d.itemState&ODS_SELECTED)!=0;
    bool selected=picked && GetFocus()==d.hwndItem;
    auto fg=selected?white:ink,secondary=selected?white:muted;
    bool hot=listTips.list==d.hwndItem && listTips.index==int(d.itemID);
    fill(dc,r,selected?blue:picked?highlight:hot?canvas:surface);
    int index=files?int(d.itemID):changeList.source(int(d.itemID));
    if(size_t(index)>=data.size())return;
    auto& row=data.at(index);
    if(!selected)fill(dc,{r.left,r.bottom-1,r.right,r.bottom},border());
    if(localLog && !files) {
        auto author=wide(row.value("author",""));
        label(dc,{u(10),r.top+u(4),r.right-u(8),mid},wide(row.value("title","")),compactBold,fg);
        avatar(h,dc,u(10),mid+u(2),u(16),author);
        int right=r.right-u(8);
        auto tag=localView.tagLabel(row);
        if(!tag.empty()) {
            int w=std::min(int(r.right)/2,tagWidth(h,dc,tag));
            tagBadge(h,dc,{right-w,mid+1,right,r.bottom-u(4)},tag,selected);
            right-=w+u(4);
        }
        label(dc,{u(31),mid,right,r.bottom-u(4)},author+L" · "+relativeTime(row),smallFont,secondary);
        return;
    }
    if(!files) {
        if(localView.selectable(row))tickBox(h,dc,u(10),mid,localView.chosen(row),row.contains("pickedLines"),selected);
        else glyph(dc,LOCAL_CHANGES,u(9),mid-u(8),u(16),secondary);
    }
    std::wstring name=wide(row.value("title",""));
    if(row.value("partial",false))name+=row.value("staged",false)?L"  (暂存)":L"  (工作区)";
    RECT box{u(files?10:34),r.top,r.right-u(32),r.bottom};
    if(files && !preview && localView.stash) {
        auto group=wide(row.value("group",""))+L"  ·  ";
        int width=labelWidth(dc,group,compactFont);
        label(dc,{box.left,box.top,box.left+width,box.bottom},group,compactFont,secondary);
        box.left+=width;
    }
    if(!files && !changeList.query.empty() && labelWidth(dc,name,compactFont)<=box.right-box.left) {
        highlightPath(h,dc,box,name,index,selected);
        label(dc,box,name,compactFont,fg);
    } else pathLabel(dc,box,name,fg,secondary,compactFont);
    auto kind=row.value("kind","");
    bool add=kind=="新增",del=kind=="删除";
    int x=r.right-u(23),y=mid-u(6),size=u(12);
    auto color=selected?white:add?(dark?RGB(86,211,100):RGB(26,127,55)):
        del || kind=="冲突"?(dark?RGB(255,123,114):RGB(207,34,46)):dark?RGB(227,179,65):RGB(154,103,0);
    Gdiplus::Graphics g(dc);Gdiplus::Pen pen(rgb(color),1.5f);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.DrawRectangle(&pen,x,y,size,size);
    if(add || del)g.DrawLine(&pen,x+u(3),mid,x+size-u(3),mid);
    if(add)g.DrawLine(&pen,x+size/2,y+u(3),x+size/2,y+size-u(3));
    if(kind=="冲突") {
        g.DrawLine(&pen,x+size/2,y+u(3),x+size/2,mid);
        g.DrawLine(&pen,x+size/2,mid+u(2),x+size/2,mid+u(3));
    } else if(!add && !del)g.DrawEllipse(&pen,x+u(4),y+u(4),u(4),u(4));
}
void localFrame(HWND h,HDC dc,RECT r,int bar,int ft) {
    auto u=[&](int n){return px(h,n);};
    fill(dc,{0,0,r.right,u(28)},RGB(30,34,39));
    glyph(dc,BRAND,u(8),u(5),u(18),white);
    int split=divider.left;
    if(localLog) {
        int bottom=bar+u(localView.historyUnits()),x=fileDivider.right;
        fill(dc,{split+1,bar+u(29),r.right,bar+u(30)},surface);
        fill(dc,{0,bar+u(29),split,bar+u(66)},canvas);
        fill(dc,{split+1,bottom-1,r.right,bottom},border());
        fill(dc,fileDivider,canvas);
        fill(dc,{fileDivider.left,bottom,fileDivider.left+1,ft},border());
        auto& summary=localView.summary;
        if(localView.expanded)
            fill(dc,{split+u(11),bar+u(35),r.right-u(11),bar+u(136)},canvas);
        if(!summary.sha.empty()) {
            int left=split+u(119),mid=bottom-u(19);
            avatar(h,dc,left,mid-u(8),u(16),summary.author);
            left+=u(21);
            int right=r.right-u(15)-localView.tagWidth;
            int top=bottom-u(30),end=bottom-u(8);
            if(localView.tagWidth)right-=u(5);
            int next=lineCounts(h,dc,{left+u(74),top,right,end},summary.totals);
            int who=left+labelWidth(dc,summary.author,compactFont);
            int dateWidth=labelWidth(dc,summary.when,smallFont);
            int date=std::min(who+u(10),next-dateWidth);
            bool showDate=date>=left+u(50);
            label(dc,{left,top,showDate?date-u(8):next,end},summary.author,compactFont,ink);
            if(showDate)label(dc,{date,top,next,end},summary.when,smallFont,muted);
        }
        fill(dc,{split+u(2),bottom,r.right,bottom+u(29)},canvas);
        fill(dc,{split+u(2),bottom+u(29)-1,r.right,bottom+u(29)},border());
        fill(dc,{fileDivider.left,bottom,fileDivider.left+1,bottom+u(29)},border());
        if(!summary.sha.empty())label(dc,{split+u(2),bottom,fileDivider.left,bottom+u(29)},
            std::to_wstring(localView.files.size())+L" 个变更文件",compactFont,ink,DT_CENTER);
        auto i=send(h,LOG_FILES,LB_GETCURSEL);
        if(i>=0 && size_t(i)<localView.files.size()) {
            int edge=lineCounts(h,dc,{x+u(140),bottom,r.right-u(86),bottom+u(29)},summary.file);
            pathLabel(dc,{x+u(10),bottom,edge,bottom+u(29)},wide(localView.files.at(i).value("title","")),ink,muted,compactBold);
        }
    } else {
        int composeBottom=ft-(localView.undo.is_object()?u(47):0);
        fill(dc,{0,composeBottom-u(163),split,ft},canvas);
        fill(dc,{0,composeBottom-u(163),split,composeBottom-u(163)+1},border());
        avatar(h,dc,u(10),composeBottom-u(152),u(23),localView.author);
        if(localView.undo.is_object()) {
            fill(dc,{0,composeBottom,split,composeBottom+1},border());
            bool editing=!localView.amendSha.empty();
            int right=split-u(editing?95:localView.undo.contains("message")?118:66);
            label(dc,{u(10),composeBottom+u(4),right,ft-u(23)},editing?L"正在修改最近提交":
                L"本地提交  ·  "+relativeTime(localView.undo),smallFont,editing?accent:muted);
            label(dc,{u(10),ft-u(23),right,ft-u(4)},wide(localView.undo.value("title","")),compactFont,ink);
        }
        if(localView.stash) {
            int edge=fileDivider.left;
            fill(dc,{split+u(2),bar,r.right,bar+u(43)},surface);
            fill(dc,{split+u(2),bar+u(43),r.right,bar+u(73)},canvas);
            fill(dc,{split+u(2),bar+u(43),r.right,bar+u(43)+1},border());
            fill(dc,{split+u(2),bar+u(73)-1,r.right,bar+u(73)},border());
            fill(dc,fileDivider,canvas);
            fill(dc,{edge,bar+u(43),edge+1,ft},border());
            label(dc,{split+u(12),bar+u(43),edge-u(6),bar+u(73)},
                std::to_wstring(localView.files.size())+L" 项更改",compactBold,ink);
            label(dc,{edge+u(10),bar+u(43),r.right-u(83),bar+u(73)},localView.meta,compactFont,ink);
        } else if(changeList.emptyResult()) {
            fill(dc,{split+u(2),bar,r.right,ft},surface);
            int x=(split+r.right)/2,y=(bar+ft)/2;
            glyph(dc,CF_TOGGLE_BAR,x-u(16),y-u(72),u(32),muted);
            label(dc,{split,y-u(32),r.right,y-u(6)},L"没有匹配的文件",heading,ink,DT_CENTER);
            label(dc,{split,y-u(3),r.right,y+u(20)},L"请调整路径或筛选条件。已勾选的文件会保留。",compactFont,muted,DT_CENTER);
        } else if(rows.empty()) {
            fill(dc,{split+u(2),bar,r.right,ft},surface);
            auto panel=emptyPanel(h,split,r.right,bar,ft);
            int x=panel.left,y=panel.top;
            bool editing=!localView.amendSha.empty();
            label(dc,{x,y,panel.right-u(112),y+u(43)},editing?L"修改最近提交":L"没有本地更改",brandFont,ink);
            label(dc,{x,y+u(44),panel.right-u(110),y+u(69)},editing?L"在左侧编辑提交说明，本次不会改动文件。":
                L"编辑仓库中的文件后，按 F5 查看变更。",bodyFont,muted);
            {
                Gdiplus::Graphics g(dc);g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
                g.TranslateTransform(float(panel.right-u(104)),float(y+u(1)));
                g.ScaleTransform(u(100)/100.f,u(100)/100.f);
                Gdiplus::Pen track(rgb(dark?RGB(75,95,122):RGB(181,198,217)),2.5f);
                Gdiplus::Pen fork(rgb(accent),2.5f),tick(rgb(white),2.2f);
                Gdiplus::SolidBrush paperFill(rgb(surface)),dot(rgb(dark?RGB(35,134,54):RGB(26,127,55)));
                g.DrawLine(&track,2,46,101,46);
                g.DrawBezier(&fork,21,46,38,46,27,15,47,15);
                g.DrawBezier(&fork,47,15,78,15,59,46,83,46);
                for(int at:{20,51}){g.FillEllipse(&paperFill,at-5,41,10,10);g.DrawEllipse(&track,at-5,41,10,10);}
                g.FillEllipse(&paperFill,42,10,10,10);g.DrawEllipse(&fork,42,10,10,10);
                g.FillEllipse(&dot,71,34,24,24);g.DrawLine(&tick,77,46,81,50);g.DrawLine(&tick,81,50,89,41);
            }
            int row=panel.first;
            for(const auto& item:localView.suggestions) {
                bool primary=item.button==EMPTY_ACTION;
                int mid=row+panel.height/2;
                fill(dc,{x,row,panel.right,row+panel.height},primary?highlight:surface);
                fill(dc,{x,row,panel.right,row+1},border());
                fill(dc,{x,row,x+1,row+panel.height},border());
                fill(dc,{panel.right-1,row,panel.right,row+panel.height},border());
                glyph(dc,item.icon,x+u(16),mid-u(11),u(22),primary?accent:muted);
                label(dc,{x+u(52),mid-u(21),panel.right-u(163),mid},item.title,compactBold,ink);
                label(dc,{x+u(52),mid,panel.right-u(163),mid+u(21)},item.subtitle,compactFont,muted);
                row+=panel.height;
            }
            fill(dc,{x,row,panel.right,row+1},border());
        }
    }
}
