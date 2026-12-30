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
    int left=x+labelWidth(dc,line.value,uiFonts(h).mono)+u(10);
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
std::wstring noticeText() const {
    std::wstring message;
    if(bidi)message=L"含双向控制字符，显示顺序可能与源码不同";
    if(changedEndings) {
        if(bidi)message+=L"\r\n";
        message+=std::to_wstring(changedEndings)+L" 对行的换行符不同，已在行尾标出";
    }
    return message;
}
int warningHeight(HWND h) const {
    return px(h,!bidi && !changedEndings?0:bidi && changedEndings?48:30);
}
void drawNotice(HWND h,const DRAWITEMSTRUCT& item) const {
    auto dc=item.hDC;
    auto r=item.rcItem;
    auto u=[&](int n){return px(h,n);};
    auto fg=dark?RGB(255,213,130):RGB(108,66,0);
    fill(dc,r,dark?RGB(53,43,24):RGB(255,248,221));
    fill(dc,{r.left,r.bottom-1,r.right,r.bottom},dark?RGB(100,77,33):RGB(231,206,138));
    glyph(dc,FETCH_NOTICE,r.left+u(10),(r.top+r.bottom-u(16))/2,u(16),fg);
    auto caption=noticeText();
    auto splitAt=caption.find(L'\r');
    r.left+=u(33);r.right-=u(6);
    if(splitAt!=caption.npos) {
        auto mid=(r.top+r.bottom)/2;
        label(dc,{r.left,r.top+u(4),r.right,mid},caption.substr(0,splitAt),uiFonts(h).compactFont,fg);
        r.top=mid;r.bottom-=u(4);
        caption.erase(0,splitAt+2);
    }
    label(dc,r,caption,uiFonts(h).compactFont,fg);
}
