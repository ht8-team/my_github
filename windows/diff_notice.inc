// Keep all decorations out of Line::value. Selection, syntax highlighting,
// search offsets and the signed line keys continue to refer to code alone.
static const wchar_t* endingLabel(const Line& line) {
    if(line.ending==Ending::Missing)return L"末尾无换行";
    if(!line.endingChanged)return nullptr;
    return line.ending==Ending::CRLF?L"CRLF":L"LF";
}
void drawEnding(HWND h,HDC dc,const Line& line,RECT area,int x) const {
    auto caption=endingLabel(line);
    if(!caption)return;
    auto u=[&](int n){return px(h,n);};
    int left=x+labelWidth(dc,visibleText(line),uiFonts(h).mono)+u(10);
    if(left>=area.right)return;
    int right=left+labelWidth(dc,caption,uiFonts(h).smallFont)+u(12);
    if(right<=area.left)return;
    bool missing=line.ending==Ending::Missing;
    auto fg=missing?(dark?RGB(255,207,111):RGB(124,72,0)):(dark?RGB(191,219,254):RGB(9,76,154));
    auto bg=missing?(dark?RGB(82,56,21):RGB(255,238,186)):(dark?RGB(28,62,99):RGB(216,234,255));
    auto pen=SelectObject(dc,GetStockObject(NULL_PEN));
    auto brush=SelectObject(dc,GetStockObject(DC_BRUSH));
    SetDCBrushColor(dc,bg);
    RoundRect(dc,left,area.top+u(1),right,area.bottom-u(1),u(7),u(7));
    SelectObject(dc,brush);SelectObject(dc,pen);
    label(dc,{left,area.top,right,area.bottom},caption,uiFonts(h).smallFont,fg,DT_CENTER);
}
static const wchar_t* directionMeaning(wchar_t code) {
    switch(code) {
        case 0x061c:return L"阿拉伯字母标记";
        case 0x200e:return L"左至右标记";
        case 0x200f:return L"右至左标记";
        case 0x202a:return L"左至右嵌入";
        case 0x202b:return L"右至左嵌入";
        case 0x202c:return L"结束方向格式";
        case 0x202d:return L"强制左至右";
        case 0x202e:return L"强制右至左";
        case 0x2066:return L"左至右隔离";
        case 0x2067:return L"右至左隔离";
        case 0x2068:return L"自动方向隔离";
        case 0x2069:return L"结束隔离";
        default:return L"";
    }
}
const wchar_t* directionAction() const {
    return currentDirection<0 || bidi==1?L"定位字符":L"下一处";
}
std::wstring noticeText() const {
    std::wstring message;
    if(bidi && currentDirection<0)message=std::to_wstring(bidi)+L" 个双向控制字符已标出，复制时保留原文";
    else if(bidi) {
        const auto& row=directionAt(currentDirection);
        const auto& line=lines[row.line];
        int pos=row.text.markers[currentDirection-row.first];
        auto c=line.value[pos];
        wchar_t code[12]{};
        std::swprintf(code,std::size(code),L"U+%04X",unsigned(c));
        message=std::to_wstring(currentDirection+1)+L" / "+std::to_wstring(bidi)+L"    ";
        message+=mygh::patch_text::directionName(c);
        message+=L"  ";message+=code;message+=L"   ";message+=directionMeaning(c);
        if(line.oldLine || line.newLine) {
            message+=line.kind==L'-'?L"    旧版 ":line.kind==L'+'?L"    新版 ":L"    ";
            message+=L"第 "+std::to_wstring(line.newLine?line.newLine:line.oldLine)+L" 行";
        }
    }
    if(changedEndings) {
        if(bidi)message+=L"\r\n";
        message+=std::to_wstring(changedEndings)+L" 对行的换行符不同，已在行尾标出";
    }
    return message;
}
void updateNotice(HWND h) const {
    auto caption=noticeText();
    if(bidi)caption+=std::wstring(L"    ")+directionAction();
    set(h,DIFF_NOTICE,caption);
    enabled(h,DIFF_NOTICE,bidi!=0);
    if(auto notice=GetDlgItem(h,DIFF_NOTICE))InvalidateRect(notice,nullptr,FALSE);
}
void nextDirection(HWND h,bool previous=false) {
    auto item=GetDlgItem(h,PATCH_VIEW);
    if(!bidi || lineDrag.active() || textDrag || transition.deadline || !IsWindowVisible(item))return;
    currentDirection=currentDirection<0?(previous?bidi-1:0):(currentDirection+(previous?-1:1)+bidi)%bidi;
    const auto& row=directionAt(currentDirection);
    auto& line=lines[row.line];
    int offset=row.text.markers[currentDirection-row.first];
    resetText(item);
    if(line.gap>=0 && !shown(line)) {
        auto& gap=gaps[line.gap];
        int pos=row.line-gap.marker;
        // Expose just the nearer edge of this fold, leaving other gaps alone.
        if(pos-gap.down<=gap.count-gap.up-pos+1)gap.down=pos;
        else gap.up=gap.count-pos+1;
        arrangeRows(h,true);
    }
    revealOffset(h,{row.line,offset},1);
    updateNotice(h);
    InvalidateRect(item,nullptr,FALSE);
    SendMessageW(h,WM_COMMAND,MAKEWPARAM(PATCH_VIEW,LBN_SELCHANGE),LPARAM(item));
}
static bool noticeKey(HWND item,UINT msg,WPARAM w,LPARAM l) {
    if(w!=VK_RETURN || !IsWindowEnabled(item))return false;
    if(msg==WM_KEYDOWN && !(l&(1L<<30)))SendMessageW(item,BM_CLICK,0,0);
    return msg==WM_GETDLGCODE || msg==WM_KEYDOWN || msg==WM_CHAR;
}
int warningHeight(HWND h) const {
    return px(h,!bidi && !changedEndings?0:bidi && changedEndings?48:30);
}
void drawNotice(HWND h,const DRAWITEMSTRUCT& item) const {
    auto dc=item.hDC;
    auto r=item.rcItem;
    auto u=[&](int n){return px(h,n);};
    auto fg=dark?RGB(255,213,130):RGB(108,66,0);
    bool hot=bidi && (hovered==item.hwndItem || (item.itemState&ODS_SELECTED));
    fill(dc,r,hot?(dark?RGB(71,54,24):RGB(255,238,186)):(dark?RGB(53,43,24):RGB(255,248,221)));
    fill(dc,{r.left,r.bottom-1,r.right,r.bottom},dark?RGB(100,77,33):RGB(231,206,138));
    glyph(dc,FETCH_NOTICE,r.left+u(10),(r.top+r.bottom-u(16))/2,u(16),fg);
    auto caption=noticeText();
    auto splitAt=caption.find(L'\r');
    r.left+=u(33);r.right-=u(6);
    if(bidi) {
        int start=r.right-u(62);
        label(dc,{start,r.top,r.right-u(5),r.bottom},directionAction(),uiFonts(h).smallFont,accent,DT_RIGHT);
        r.right=start-u(5);
        if((item.itemState&ODS_FOCUS) && !(item.itemState&ODS_NOFOCUSRECT)) {
            auto focus=item.rcItem;InflateRect(&focus,-u(2),-u(2));DrawFocusRect(dc,&focus);
        }
    }
    if(splitAt!=caption.npos) {
        auto mid=(r.top+r.bottom)/2;
        label(dc,{r.left,r.top+u(4),r.right,mid},caption.substr(0,splitAt),uiFonts(h).compactFont,fg);
        r.top=mid;r.bottom-=u(4);
        caption.erase(0,splitAt+2);
    }
    label(dc,r,caption,uiFonts(h).compactFont,fg);
}
