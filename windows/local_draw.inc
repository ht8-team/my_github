void avatar(HWND h,HDC dc,int x,int y,int w,const std::wstring& name) {
    Gdiplus::SolidBrush bg(rgb(RGB(58,113,186)));
    {
        Gdiplus::Graphics g(dc);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);g.FillEllipse(&bg,x,y,w,w);
    }
    if(name.empty())glyph(dc,ACCOUNTS,x+px(h,3),y+px(h,3),w-px(h,6),white);
    else label(dc,{x,y,x+w,y+w},std::wstring(1,wchar_t(towupper(name.front()))),uiFonts(h).smallFont,white,DT_CENTER);
}
void fileBox(Gdiplus::Graphics& g,Gdiplus::Pen& pen,Gdiplus::SolidBrush* brush=nullptr) {
    Gdiplus::GraphicsPath path;
    path.AddArc(1,1,4,4,180.f,90.f);path.AddArc(11,1,4,4,270.f,90.f);
    path.AddArc(11,11,4,4,0.f,90.f);path.AddArc(1,11,4,4,90.f,90.f);
    path.CloseFigure();
    if(brush)g.FillPath(brush,&path);
    g.DrawPath(&pen,&path);
}
void tickBox(HWND h,HDC dc,int x,int mid,bool on,bool mixed,bool active) {
    using namespace Gdiplus;
    Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.TranslateTransform(float(x),float(mid-px(h,7)));
    g.ScaleTransform(px(h,14)/16.f,px(h,14)/16.f);
    SolidBrush bg(rgb(on || mixed?blue:surface));
    Pen outline(rgb(active?white:on || mixed?blue:muted),1.2f);
    fileBox(g,outline,&bg);
    Pen mark(rgb(white),2.f);mark.SetStartCap(LineCapRound);mark.SetEndCap(LineCapRound);
    mark.SetLineJoin(LineJoinRound);
    if(mixed)g.DrawLine(&mark,4,8,12,8);
    else if(on){Point tick[]={{4,8},{7,11},{12,5}};g.DrawLines(&mark,tick,3);}
}
void fileStatus(HWND h,HDC dc,int x,int mid,const std::string& kind,bool selected) {
    using namespace Gdiplus;
    bool add=kind=="新增",del=kind=="删除",conflict=kind=="冲突";
    bool rename=kind=="重命名",copy=kind=="复制";
    auto color=selected?white:rename || copy?accent:add?(dark?RGB(86,211,100):RGB(26,127,55)):
        del || conflict?(dark?RGB(255,123,114):RGB(207,34,46)):dark?RGB(227,179,65):RGB(154,103,0);
    Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.TranslateTransform(float(x),float(mid-px(h,8)));
    g.ScaleTransform(px(h,16)/16.f,px(h,16)/16.f);
    Pen pen(rgb(color),1.45f);pen.SetLineJoin(LineJoinRound);
    pen.SetStartCap(LineCapRound);pen.SetEndCap(LineCapRound);
    SolidBrush dot(rgb(color));
    if(conflict) {
        Point diamond[]={{8,0},{16,8},{8,16},{0,8}};
        g.DrawPolygon(&pen,diamond,4);g.DrawLine(&pen,8,4,8,8);g.FillEllipse(&dot,7,10,2,2);
        return;
    }
    if(copy) {
        g.DrawRectangle(&pen,5,5,10,10);
        Point source[]={{2,10},{1,10},{1,1},{10,1},{10,2}};g.DrawLines(&pen,source,5);
        return;
    }
    fileBox(g,pen);
    if(rename) {
        g.DrawLine(&pen,4,8,12,8);g.DrawLine(&pen,9,5,12,8);g.DrawLine(&pen,9,11,12,8);return;
    }
    if(add || del)g.DrawLine(&pen,5,8,11,8);
    if(add)g.DrawLine(&pen,8,5,8,11);
    if(!add && !del)g.FillEllipse(&dot,5,5,6,6);
}
int tagWidth(HWND h,HDC dc,const std::wstring& value) {
    SIZE size{};
    auto old=SelectObject(dc,uiFonts(h).compactFont);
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
    label(dc,{r.left+u(22),r.top,r.right-u(5),r.bottom},value,uiFonts(h).compactFont,fg);
}
int labelWidth(HDC dc,const std::wstring& text,HFONT font) {
    auto previous=SelectObject(dc,font);
    SIZE extent{};GetTextExtentPoint32W(dc,text.data(),int(text.size()),&extent);
    SelectObject(dc,previous);
    return extent.cx;
}
#include "people_draw.inc"
// Keep the right-hand indicators centered as a group. Both text rows use
// the same remaining width, including when the sidebar is dragged narrower.
int historyIndicators(HWND h,HDC dc,RECT row,const Json& commit,bool picked,bool focused) {
    auto u=[&](int n){return px(h,n);};
    int right=row.right-u(12),mid=(row.top+row.bottom)/2;
    auto tag=localView.tagLabel(commit);
    bool outgoing=!commit.value("onOrigin",true);
    if(!outgoing && tag.empty())return right;
    auto bg=focused?white:dark?(picked?RGB(80,93,109):RGB(53,65,79)):
                               (picked?RGB(199,213,230):RGB(231,236,242));
    auto fg=focused?RGB(26,35,46):ink;
    auto brush=SelectObject(dc,GetStockObject(DC_BRUSH));
    auto pen=SelectObject(dc,GetStockObject(NULL_PEN));
    auto prior=SetDCBrushColor(dc,bg);
    if(outgoing) {
        RoundRect(dc,right-u(24),mid-u(8),right,mid+u(8),u(16),u(16));
        glyph(dc,LOG_WEB,right-u(19),mid-u(7),u(14),fg);
        right-=u(28);
    }
    if(!tag.empty()) {
        int room=right-std::max(int(row.right)/2,u(70));
        int width=std::min(room,labelWidth(dc,tag,uiFonts(h).smallFont)+u(10));
        if(width>=u(24)) {
            RoundRect(dc,right-width,mid-u(8),right,mid+u(8),u(6),u(6));
            label(dc,{right-width+u(5),mid-u(9),right-u(5),mid+u(9)},tag,uiFonts(h).smallFont,fg);
            right-=width+u(4);
        }
    }
    SetDCBrushColor(dc,prior);SelectObject(dc,pen);SelectObject(dc,brush);
    return right-u(4);
}
#include "clean_view.inc"
#include "path_label.inc"
#include "move_preview.inc"
// Return the remaining right edge so the path and metadata never overlap
// a large line count. Omit zero-only totals for binary and empty changes.
int lineCounts(HWND h,HDC dc,RECT area,const Json& counts) {
    if(!counts.is_object())return area.right;
    auto add=counts.value("added",0ULL),remove=counts.value("removed",0ULL);
    if(!add && !remove)return area.right;
    auto added=L"+"+displayCount(add),removed=L"−"+displayCount(remove);
    int w=labelWidth(dc,removed,uiFonts(h).compactBold),gap=px(h,8);
    int middle=area.right-w-gap,left=middle-labelWidth(dc,added,uiFonts(h).compactBold);
    if(left<area.left)return area.right;
    label(dc,{left,area.top,middle,area.bottom},added,uiFonts(h).compactBold,dark?RGB(86,211,100):RGB(26,127,55));
    label(dc,{middle+gap,area.top,area.right,area.bottom},removed,uiFonts(h).compactBold,dark?RGB(255,123,114):RGB(207,34,46));
    return left-gap;
}
void localRow(HWND h,const DRAWITEMSTRUCT& d,const Json* preview=nullptr) {
    auto dc=d.hDC;auto r=d.rcItem;int mid=(r.top+r.bottom)/2;
    auto u=[&](int n){return px(h,n);};
    bool files=d.CtlID==LOG_FILES;
    const auto& data=preview?*preview:files?localView.files:rows;
    bool picked=(d.itemState&ODS_SELECTED)!=0 ||
        (!files && localLog && localView.commits.contains(int(d.itemID))) ||
        (!files && !localLog && !localView.stash && changeList.marked.contains(int(d.itemID)));
    bool moving=!files && localLog && historyDrag.active();
    if(moving)picked=historyDrag.source.contains(int(d.itemID));
    bool selected=picked && GetFocus()==d.hwndItem;
    auto fg=selected?white:ink,secondary=selected?white:muted;
    bool hot=listTips.list==d.hwndItem && listTips.index==int(d.itemID);
    fill(dc,r,selected?blue:picked?highlight:hot?canvas:surface);
    int index=files?int(d.itemID):changeList.source(int(d.itemID));
    if(size_t(index)>=data.size())return;
    auto& row=data.at(index);
    if(!selected)fill(dc,{r.left,r.bottom-1,r.right,r.bottom},border());
    if(localLog && !files) {
        if(!moving && localView.summary.marked(row,picked))
            fill(dc,{r.left,r.top,r.left+u(4),r.bottom},selected?white:accent);
        auto author=creditCaption(row);
        bool combine=moving && historyDrag.target==index;
        int right=combine?r.right-u(58):historyIndicators(h,dc,r,row,picked,selected);
        if(combine) {
            fill(dc,r,highlight);fg=ink;secondary=muted;
            int edge=u(2);
            for(auto rect:{RECT{0,r.top,r.right,r.top+edge},RECT{0,r.bottom-edge,r.right,r.bottom},
                           RECT{0,r.top,edge,r.bottom},RECT{r.right-edge,r.top,r.right,r.bottom}})
                fill(dc,rect,accent);
            label(dc,{right,r.top,r.right-u(4),r.bottom},L"压缩",uiFonts(h).compactBold,accent,DT_CENTER);
        }
        label(dc,{u(10),r.top+u(4),right,mid},wide(row.value("title","")),uiFonts(h).compactBold,fg);
        int left=drawPeople(h,dc,u(10),mid+u(2),right,commitPeople(row),author,
            combine?highlight:selected?blue:picked?highlight:hot?canvas:surface,hot && !moving);
        auto when=relativeTime(row);
        int room=right-left;
        auto stamp=L" · "+when;
        if(labelWidth(dc,stamp,uiFonts(h).smallFont)>room-u(42))stamp=L" · "+commitTime(row,false);
        int split=right-labelWidth(dc,stamp,uiFonts(h).smallFont);
        if(split>=left+u(27)) {
            split=std::min(split,left+labelWidth(dc,author,uiFonts(h).smallFont));
            label(dc,{left,mid,split,r.bottom-u(4)},author,uiFonts(h).smallFont,secondary);
            label(dc,{split,mid,right,r.bottom-u(4)},stamp,uiFonts(h).smallFont,secondary);
        } else if(room>0)label(dc,{left,mid,right,r.bottom-u(4)},author,uiFonts(h).smallFont,secondary);
        if(moving && (historyDrag.slot==index || historyDrag.slot==index+1)) {
            bool top=historyDrag.slot==index;
            int y=top?r.top:r.bottom-u(2);
            auto color=selected?white:accent;
            fill(dc,{u(4),y,r.right-u(4),y+u(2)},color);
            int dot=top?y:y-u(2);
            fill(dc,{u(2),dot,u(7),dot+u(4)},color);
            fill(dc,{r.right-u(7),dot,r.right-u(2),dot+u(4)},color);
        }
        return;
    }
    if(!files) {
        if(localView.selectable(row))tickBox(h,dc,u(10),mid,localView.chosen(row),row.contains("pickedLines"),selected);
        else glyph(dc,LOCAL_CHANGES,u(9),mid-u(8),u(16),secondary);
    }
    std::wstring name=wide(row.value("title",""));
    RECT box{u(files?10:30),r.top,r.right-u(31),r.bottom};
    if(row.contains("largeBytes") || row.value("lfs",false) || row.value("gitlink",false) || row.value("partial",false) || (!files && localView.merging())) {
        auto layer=row.value("lfsRaw",false)?L"LFS 原件":row.value("lfs",false)?L"LFS":
            row.contains("largeBytes") && !row.value("partial",false)?(row.value("overLimit",false)?L"超限":L"大文件"):
            row.value("moduleOnly",false)?L"仅内部":row.value("gitlink",false) && !row.value("partial",false)?L"子模块":
            row.value("conflict",false)?L"冲突":row.value("staged",false)?L"暂存":L"工作区";
        int start=box.right-labelWidth(dc,layer,uiFonts(h).compactFont);
        label(dc,{start,box.top,box.right,box.bottom},layer,uiFonts(h).compactFont,secondary);
        box.right=start-u(6);
    }
    if(files && !preview && localView.stash) {
        auto group=wide(row.value("group",""))+L"  ·  ";
        int width=labelWidth(dc,group,uiFonts(h).compactFont);
        label(dc,{box.left,box.top,box.left+width,box.bottom},group,uiFonts(h).compactFont,secondary);
        box.left+=width;
    }
    if(files)previewPath(h,dc,box,row,fg,secondary,uiFonts(h).compactFont);
    else pathLabel(dc,box,name,fg,secondary,uiFonts(h).compactFont,h,index,selected);
    fileStatus(h,dc,r.right-u(26),mid,row.value("kind",""),selected);
}
void localFrame(HWND h,HDC dc,RECT r,int bar,int ft) {
    auto u=[&](int n){return px(h,n);};
    int split=divider.left;
    if(localLog) {
        int bottom=localView.historyBottom,x=fileDivider.right;
        fill(dc,{split+1,bar+u(29),r.right,bar+u(30)},surface);
        int listTop=contentTop(h)+u(localView.comparing() && !localView.choosing?73:39);
        fill(dc,{0,contentTop(h),split,listTop},canvas);
        fill(dc,{0,listTop-1,split,listTop},border());
        auto field=compareBounds(h,split);
        inputFrame(h,dc,field,localView.choosing);
        glyph(dc,BRANCH_PICK,field.left+u(7),field.top+u(5),u(16),muted);
        if(localView.choosing && !send(h,PICKER_LIST,LB_GETCOUNT)) {
            label(dc,{u(8),listTop+u(16),split-u(8),listTop+u(42)},L"没有匹配的分支",uiFonts(h).compactBold,ink,DT_CENTER);
            label(dc,{u(8),listTop+u(42),split-u(8),listTop+u(65)},L"换个名称试试。",uiFonts(h).compactFont,muted,DT_CENTER);
        }
        if(!localView.choosing && localView.mergeOffer()) {
            fill(dc,{0,ft-u(70),split,ft},canvas);
            fill(dc,{0,ft-u(70),split,ft-u(70)+1},border());
            const auto& state=localView.mergeStatus;
            auto caption=state=="conflict"?L"合并前需要解决冲突":state=="fastForward"?L"可以快进合并":
                         state=="clean"?L"未发现合并冲突":L"预览时检查合并状态";
            auto tone=state=="conflict"?(dark?RGB(227,179,65):RGB(154,103,0)):muted;
            label(dc,{u(8),ft-u(66),split-u(8),ft-u(41)},caption,uiFonts(h).compactFont,tone,DT_CENTER);
        }
        if(localView.comparing() && rows.empty()) {
            fill(dc,{split+u(2),bar,r.right,ft},surface);
            bool same=!localView.ahead && !localView.behind;
            if(!localView.choosing)label(dc,{u(8),listTop+u(16),split-u(8),listTop+u(42)},
                localView.incoming?L"没有落后的提交":L"没有领先的提交",uiFonts(h).compactFont,muted,DT_CENTER);
            int center=(split+r.right)/2,mid=(bar+ft)/2;
            glyph(dc,BRANCH_PICK,center-u(21),mid-u(61),u(42),muted);
            int left=split+u(20),right=r.right-u(20);
            label(dc,{left,mid-u(5),right,mid+u(25)},same?L"两个分支的提交完全相同":
                localView.incoming?L"当前分支已包含对方的所有提交":L"当前分支没有独有的提交",uiFonts(h).heading,ink,DT_CENTER);
            label(dc,{left,mid+u(28),right,mid+u(54)},same?L"选择其他分支进行比较，或结束比较返回完整历史。":
                localView.incoming?L"选择「领先」查看当前分支独有的提交。":L"选择「落后」查看对方分支独有的提交。",uiFonts(h).bodyFont,muted,DT_CENTER);
            return;
        }
        fill(dc,{split+1,bottom-1,r.right,bottom},border());
        if(fileDivider.right) {
            fill(dc,fileDivider,canvas);
            fill(dc,{fileDivider.left,bottom,fileDivider.left+1,ft},border());
        }
        auto& summary=localView.summary;
        if(IsWindowVisible(GetDlgItem(h,LOG_MESSAGE)))
            fill(dc,{split+u(11),bar+u(35),r.right-u(11),bottom-u(33)},canvas);
        if(!summary.sha.empty() && !localView.commits.multiple()) {
            int right=r.right-u(15)-localView.tagWidth-(localView.tagWidth?u(5):0);
            lineCounts(h,dc,{split+u(115)+localView.peopleWidth+u(6),bottom-u(30),right,bottom-u(8)},summary.totals);
        } else if(summary.rangeInfo.is_object()) {
            lineCounts(h,dc,{split+u(323),bottom-u(30),r.right-u(20)-localView.tagWidth,bottom-u(8)},summary.totals);
        } else if(!summary.sha.empty()) {
            int left=split+u(119),mid=bottom-u(19);
            glyph(dc,LOCAL_HISTORY,left,mid-u(8),u(16),muted);
            left+=u(21);
            int right=r.right-u(15)-localView.tagWidth;
            int top=bottom-u(30),end=bottom-u(8);
            if(localView.tagWidth)right-=u(5);
            int next=lineCounts(h,dc,{left+u(74),top,right,end},summary.totals);
            int who=left+labelWidth(dc,summary.author,uiFonts(h).compactFont);
            int dateWidth=labelWidth(dc,summary.when,uiFonts(h).smallFont);
            int date=std::min(who+u(10),next-dateWidth);
            bool showDate=date>=left+u(50);
            label(dc,{left,top,showDate?date-u(8):next,end},summary.author,uiFonts(h).compactFont,ink);
            if(showDate)label(dc,{date,top,next,end},summary.when,uiFonts(h).smallFont,muted);
        }
        if(localView.readingCommit())return;
        if(!localView.commits.contiguous()) {
            int mid=(bottom+ft)/2,center=(split+r.right)/2;
            glyph(dc,LOCAL_HISTORY,center-u(19),mid-u(67),u(38),muted);
            label(dc,{split+u(12),mid-u(23),r.right-u(12),mid+u(2)},L"所选提交不连续",uiFonts(h).heading,ink,DT_CENTER);
            label(dc,{split+u(12),mid+u(2),r.right-u(12),mid+u(23)},localView.detached?
                L"按住 Shift 选择连续范围，或补齐中间提交以查看差异。":
                L"可右击拣选所选提交，或补齐中间提交以查看差异。",uiFonts(h).compactFont,muted,DT_CENTER);
            return;
        }
        fill(dc,{split+u(2),bottom,r.right,bottom+u(29)},canvas);
        fill(dc,{split+u(2),bottom+u(29)-1,r.right,bottom+u(29)},border());
        fill(dc,{fileDivider.left,bottom,fileDivider.left+1,bottom+u(29)},border());
        if(!summary.sha.empty())label(dc,{split+u(2),bottom,fileDivider.left-u(29),bottom+u(29)},
            displayCount(localView.files.size())+L" 个变更文件",uiFonts(h).compactFont,ink,DT_CENTER);
        auto i=send(h,LOG_FILES,LB_GETCURSEL);
        if(i>=0 && size_t(i)<localView.files.size()) {
            int edge=lineCounts(h,dc,{x+u(140),bottom,r.right-u(16+diffButtonWidth(localView.ignoreWhitespace())),bottom+u(29)},summary.file);
            previewPath(h,dc,{x+u(10),bottom,edge,bottom+u(29)},localView.files.at(i),ink,muted,uiFonts(h).compactBold);
        }
    } else {
        int composeBottom=ft-(localView.undo.is_object()?u(47):0);
        int composeTop=composeBottom-composerHeight(h);
        fill(dc,{0,composeTop,split,ft},canvas);
        fill(dc,{0,composeTop,split,composeTop+1},border());
        if(localView.merging()) {
            bool blocked=!localView.canContinue();
            auto tone=blocked || localView.remaining()?(dark?RGB(227,179,65):RGB(154,103,0)):accent;
            fill(dc,{0,composeTop,split,composeTop+u(2)},tone);
            label(dc,{u(12),composeTop+u(6),split-u(blocked?10:88),composeTop+u(30)},localView.externalRebase()?localView.rebaseProgress():
                blocked?L"Git 操作进行中":L"合并到  "+text(h,BRANCH_PICK),uiFonts(h).compactBold,ink);
            auto detail=blocked?L"当前仅限查看，请检查底部提示":localView.remaining()?
                L"双击冲突文件，逐个解决并暂存":localView.externalRebase()?L"已解决冲突，请在原工具中继续":L"冲突已解决，请核对全部暂存变更";
            label(dc,{u(12),composeTop+u(28),split-u(10),composeTop+u(50)},detail,uiFonts(h).smallFont,muted);
        }
        if(localView.undo.is_object()) {
            fill(dc,{0,composeBottom,split,composeBottom+1},border());
            bool editing=!localView.amendSha.empty();
            int right=split-u(editing?95:localView.undo.contains("message")?118:66);
            auto caption=editing?L"正在修改最近提交":L"本地提交  ·  "+relativeTime(localView.undo);
            if(!editing && labelWidth(dc,caption,uiFonts(h).smallFont)>right-u(10))caption=L"本地提交";
            label(dc,{u(10),composeBottom+u(4),right,ft-u(23)},caption,uiFonts(h).smallFont,editing?accent:muted);
            label(dc,{u(10),ft-u(23),right,ft-u(4)},wide(localView.undo.value("title","")),uiFonts(h).compactFont,ink);
        }
        if(localView.stash) {
            int edge=fileDivider.left;
            fill(dc,{split+u(2),bar,r.right,bar+u(43)},surface);
            fill(dc,{split+u(2),bar+u(43),r.right,bar+u(73)},canvas);
            fill(dc,{split+u(2),bar+u(43),r.right,bar+u(43)+1},border());
            fill(dc,{split+u(2),bar+u(73)-1,r.right,bar+u(73)},border());
            fill(dc,fileDivider,canvas);
            fill(dc,{edge,bar+u(43),edge+1,ft},border());
            label(dc,{split+u(12),bar+u(43),edge-u(30),bar+u(73)},
                displayCount(localView.files.size())+L" 项更改",uiFonts(h).compactBold,ink);
            RECT header{edge+u(10),bar+u(43),r.right-u(16+diffButtonWidth(localView.ignoreWhitespace())),bar+u(73)};
            auto i=size_t(send(h,LOG_FILES,LB_GETCURSEL));
            if(i<localView.files.size() && localView.files.at(i).contains("oldPath"))
                previewPath(h,dc,header,localView.files.at(i),ink,muted,uiFonts(h).compactBold);
            else label(dc,header,localView.meta,uiFonts(h).compactFont,ink);
        } else if(changeList.multiple()) {
            drawSelectedFiles(h,dc,{split+u(2),bar,r.right,ft});
        } else if(changeList.emptyResult()) {
            fill(dc,{split+u(2),bar,r.right,ft},surface);
            int x=(split+r.right)/2,y=(bar+ft)/2;
            glyph(dc,CF_TOGGLE_BAR,x-u(16),y-u(92),u(32),muted);
            label(dc,{split,y-u(52),r.right,y-u(26)},L"没有匹配的文件",uiFonts(h).heading,ink,DT_CENTER);
            auto filters=changeList.caption();
            if(!changeList.query.empty()) {
                if(!filters.empty())filters+=L"   ·   ";
                filters+=L"路径 “"+text(h,CF_QUERY)+L"”";
            }
            label(dc,{split+u(16),y-u(25),r.right-u(16),y-u(3)},filters,uiFonts(h).compactFont,ink,DT_CENTER);
            label(dc,{split,y-u(3),r.right,y+u(20)},L"请调整路径或筛选条件。已勾选的文件会保留。",uiFonts(h).compactFont,muted,DT_CENTER);
        } else if(rows.empty()) {
            fill(dc,{split+u(2),bar,r.right,ft},surface);
            if(localView.merging())label(dc,{split+u(16),bar,r.right-u(16),ft},localView.canContinue()?
                localView.externalRebase()?L"本步没有暂存差异，请在原工具中核对":L"文件与当前分支一致，仍需完成合并":L"请在原工具中继续操作",uiFonts(h).heading,ink,DT_CENTER);
            else drawCleanView(h,dc,emptyPanel(h,split,r.right,bar,ft));
        }
    }
}
