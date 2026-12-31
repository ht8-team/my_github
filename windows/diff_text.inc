// Text selection is in display coordinates, independent of Git line keys.
// One drag stays in its starting column, even across paired replacement rows.
struct TextPoint {
    int row=-1,column=0;
    auto operator<=>(const TextPoint&) const=default;
};
TextPoint textStart,textEnd;
bool textRight=false,textDrag=false;
static constexpr UINT_PTR scrollTextTimer=0x634;
bool hasTextSelection() const {return textStart.row>=0 && textStart!=textEnd;}
// The finder uses the tab-expanded text shown in the patch. Copy has
// different semantics: it restores the original tabs and control characters.
struct SelectedQuery {Hit hit;std::wstring_view term;};
std::optional<SelectedQuery> selectedQuery() const {
    if(textDrag || !hasTextSelection() || textStart.row!=textEnd.row)return {};
    int line=codeLine(textStart.row,textRight);
    if(line<0)return {};
    auto [first,last]=std::minmax(textStart.column,textEnd.column);
    std::wstring_view value=lines[line].value;
    if(first<0 || size_t(last)>value.size() || last-first>32767)return {};
    auto term=value.substr(first,last-first);
    if(mygh::patch_text::hasBidiControl(term) ||
       std::any_of(term.begin(),term.end(),[](wchar_t c){return c<L' ';}) ||
       std::all_of(term.begin(),term.end(),[](wchar_t c){return std::iswspace(c);}))return {};
    return SelectedQuery{{line,first},term};
}
int codeLine(int row,bool right) const {
    int index=logical(row,right);
    if(index<0)return -1;
    auto kind=lines[index].kind;
    return kind==L' ' || kind==L'+' || kind==L'-'?index:-1;
}
int nextCodeRow(int row,int step,bool right) const {
    while(size_t(row)<display.size()) {
        if(codeLine(row,right)>=0)return row;
        row+=step;
    }
    return -1;
}
void resetText(HWND item) {
    bool drag=std::exchange(textDrag,false);
    if(drag) {
        KillTimer(item,scrollTextTimer);
        if(GetCapture()==item)ReleaseCapture();
    }
    if(hasTextSelection() && item)InvalidateRect(item,nullptr,FALSE);
    textStart=textEnd={};
}
bool selectedTextRow(int row,bool right) const {
    return hasTextSelection() && right==textRight && row>=std::min(textStart.row,textEnd.row) &&
        row<=std::max(textStart.row,textEnd.row) && codeLine(row,right)>=0;
}
std::pair<int,int> textRange(int row,int size) const {
    auto [first,last]=std::minmax(textStart,textEnd);
    return {row==first.row?first.column:0,row==last.row?last.column:size};
}
void selectCode(HWND item,bool right) {
    int first=nextCodeRow(0,1,right),last=nextCodeRow(int(display.size())-1,-1,right);
    if(first<0 || last<0)return;
    resetText(item);
    side(right);textRight=right;textStart={first,0};
    textEnd={last,int(lines[codeLine(last,right)].value.size())};
    InvalidateRect(item,nullptr,FALSE);
}
// Copy a whole tab as a tab. If an endpoint cuts a tab, only the highlighted
// portion of that tab is represented by spaces.
void appendCode(std::wstring& result,int index,int from,int to) const {
    auto it=std::lower_bound(tabbed.begin(),tabbed.end(),size_t(index),
        [](const auto& entry,size_t i){return entry.first<i;});
    if(it==tabbed.end() || it->first!=size_t(index)) {
        result.append(lines[index].value,from,to-from);return;
    }
    int pos=0;
    for(auto c:it->second) {
        if(pos>=to)break;
        int end=pos+(c==L'\t'?int(preferences.tabs)-pos%int(preferences.tabs):1);
        if(pos>=from && end<=to)result+=c;
        else if(end>from)result.append(std::min(to,end)-std::max(from,pos),L' ');
        pos=end;
    }
}
std::wstring selectedCode() const {
    std::wstring result;
    if(!hasTextSelection())return result;
    auto [first,last]=std::minmax(textStart,textEnd);
    for(int row=first.row;row<=last.row;++row) {
        int index=codeLine(row,textRight);
        if(index<0)continue;
        auto [from,to]=textRange(row,int(lines[index].value.size()));
        if(row!=first.row)result+=L"\r\n";
        appendCode(result,index,from,to);
    }
    return result;
}
void copyCode(HWND h) const {
    auto value=selectedCode();
    if(value.empty())return;
    bool ok=Reader::copyUnicode(h,value);
    if(!independent)set(h,STATUS,ok?L"已复制所选代码":L"无法写入剪贴板");
    else if(!ok)MessageBeep(MB_ICONWARNING);
}
static int boundary(const std::wstring& value,int pos,int direction) {
    pos=std::clamp(pos,0,int(value.size()));
    if(pos>0 && pos<int(value.size()) && IS_HIGH_SURROGATE(value[pos-1]) && IS_LOW_SURROGATE(value[pos]))
        pos+=direction;
    return pos;
}
int textOffset(HWND item,int index,int x) const {
    const auto& line=lines[index];
    const auto& value=visibleText(line);
    if(x<=0 || value.empty())return 0;
    auto dc=GetDC(item);auto old=SelectObject(dc,uiFonts(item).mono);
    SIZE size{};int count=0;
    if(GetTextExtentExPointW(dc,value.data(),int(value.size()),x,&count,nullptr,&size) && count<int(value.size())) {
        count=boundary(value,count,-1);
        int next=boundary(value,count+1,1);
        SIZE a{},b{};
        if(count)GetTextExtentPoint32W(dc,value.data(),count,&a);
        GetTextExtentPoint32W(dc,value.data(),next,&b);
        if(x-a.cx>=b.cx-x)count=next;
    }
    SelectObject(dc,old);ReleaseDC(item,dc);
    return line.direction<0?count:directions[line.direction].text.original(count);
}
void selectWord(const std::wstring& value) {
    if(value.empty())return;
    int at=boundary(value,std::min(textStart.column,int(value.size())-1),-1);
    auto category=[](wchar_t c){return !mygh::patch_text::directionName(c).empty()?2:std::iswspace(c)?0:std::iswalnum(c) || c==L'_' || c>=128?1:2;};
    int type=category(value[at]),end=at+1;
    if(type!=2) {
        while(at && category(value[at-1])==type)--at;
        while(end<int(value.size()) && category(value[end])==type)++end;
    }
    textStart.column=at;textEnd.column=end;
}
void extendCode(HWND h,HWND item,WPARAM key) {
    if(textStart.row<0) {
        int row=int(send(h,PATCH_VIEW,LB_GETCURSEL));
        if(codeLine(row,rightSide)<0)return;
        textRight=rightSide;textStart=textEnd={row,0};
    }
    auto& p=textEnd;
    const auto& current=lines[codeLine(p.row,textRight)].value;
    int dir=key==VK_UP || key==VK_LEFT?-1:1;
    if(key==VK_HOME)p.column=0;
    else if(key==VK_END)p.column=int(current.size());
    else if((key==VK_LEFT && p.column) || (key==VK_RIGHT && p.column<int(current.size())))
        p.column=boundary(current,p.column+dir,dir);
    else {
        int row=nextCodeRow(p.row+dir,dir,textRight);
        if(row<0)return;
        const auto& next=lines[codeLine(row,textRight)].value;
        p={row,key==VK_LEFT?int(next.size()):key==VK_RIGHT?0:boundary(next,p.column,dir)};
    }
    send(h,PATCH_VIEW,LB_SETCURSEL,p.row);
    int visible=std::max(1,width(h)/(split()?2:1)-gutter(h,textRight)-codePadding(h)-px(h,4));
    auto dc=GetDC(item);auto old=SelectObject(dc,uiFonts(item).mono);
    SIZE extent{};
    const auto& line=lines[codeLine(p.row,textRight)];
    if(p.column)GetTextExtentPoint32W(dc,visibleText(line).data(),visibleColumn(line,p.column),&extent);
    SelectObject(dc,old);ReleaseDC(item,dc);
    int x=GetScrollPos(item,SB_HORZ);
    if(extent.cx<x || extent.cx>x+visible) {
        int dest=std::clamp(int(extent.cx)-(extent.cx<x?visible/5:visible*4/5),0,65535);
        send(h,PATCH_VIEW,WM_HSCROLL,MAKEWPARAM(SB_THUMBPOSITION,dest));
    }
    InvalidateRect(item,nullptr,FALSE);
    SendMessageW(h,WM_COMMAND,MAKEWPARAM(PATCH_VIEW,LBN_SELCHANGE),LPARAM(item));
}
bool textInput(HWND h,HWND item,UINT msg,WPARAM w,LPARAM l) {
    if(msg==WM_CANCELMODE || msg==WM_CAPTURECHANGED || msg==WM_DESTROY) {
        if(textDrag)resetText(item);
        return false;
    }
    if(msg==WM_SHOWWINDOW && !w && textDrag)resetText(item);
    if(display.empty() || lineDrag.active() || !IsWindowVisible(item))return false;
    if(msg==WM_COPY){copyCode(h);return true;}
    if(msg==WM_CHAR && (w==1 || w==3 || w==6))return true;
    if(msg==WM_KEYDOWN || msg==WM_GETDLGCODE) {
        bool ctrl=GetKeyState(VK_CONTROL)<0,shift=GetKeyState(VK_SHIFT)<0;
        if(GetKeyState(VK_MENU)<0)return false;
        bool press=msg==WM_KEYDOWN;
        if(ctrl && ((!shift && w=='F') || (w==VK_F3 && selectedQuery()))) {
            if(press && !textDrag) {
                SendMessageW(h,WM_COMMAND,DIFF_FIND,0);
                if(w==VK_F3) {
                    SendMessageW(h,WM_COMMAND,shift?DIFF_PREV:DIFF_NEXT,0);
                    SetFocus(item);
                }
            }
            return true;
        }
        if(ctrl && shift && w==VK_INSERT && currentSource(h)) {
            if(press && !textDrag && !(l&(1L<<30))) {
                int row=int(send(h,PATCH_VIEW,LB_GETCURSEL));
                copyLineLink(h,row,rightSide,lineLink(row,rightSide).url);
            }
            return true;
        }
        if(ctrl && !shift && (w=='C' || w==VK_INSERT)) {
            if(press)copyCode(h);
            return true;
        }
        if(ctrl && !shift && w=='A' && (textStart.row>=0 || !total)) {
            if(press)selectCode(item,rightSide);
            return true;
        }
        if(w==VK_ESCAPE && textStart.row>=0) {
            if(press)resetText(item);
            return true;
        }
        if(textDrag)return w==VK_DELETE || w==VK_SPACE || w==VK_RETURN || w==VK_ADD || w==VK_SUBTRACT;
        if(!ctrl && shift && (w==VK_LEFT || w==VK_RIGHT || w==VK_UP || w==VK_DOWN || w==VK_HOME || w==VK_END)) {
            if(press)extendCode(h,item,w);
            return true;
        }
        if(hasTextSelection() && (w==VK_DELETE || w==VK_SPACE))return true;
        if(press && ((w>=VK_PRIOR && w<=VK_DOWN) || w==VK_SPACE))resetText(item);
        return false;
    }
    bool down=msg==WM_LBUTTONDOWN || msg==WM_LBUTTONDBLCLK;
    bool timer=msg==WM_TIMER && w==scrollTextTimer;
    if(!down && msg!=WM_SETCURSOR && !(textDrag && (msg==WM_MOUSEMOVE || msg==WM_LBUTTONUP || timer)))return false;
    POINT pt{short(LOWORD(l)),short(HIWORD(l))};
    if(timer || msg==WM_SETCURSOR){GetCursorPos(&pt);ScreenToClient(item,&pt);}
    RECT client{};GetClientRect(item,&client);
    if(textDrag && !down && msg!=WM_SETCURSOR) {
        if(pt.y<0 || pt.y>=client.bottom)send(h,PATCH_VIEW,WM_VSCROLL,pt.y<0?SB_LINEUP:SB_LINEDOWN,0);
        else if(timer)return true;
        pt.y=std::clamp(pt.y,0L,std::max(0L,client.bottom-1));
    } else if(!PtInRect(&client,pt))return false;
    bool right=textDrag?textRight:split() && pt.x>=client.right/2;
    int height=std::max(1,int(send(h,PATCH_VIEW,LB_GETITEMHEIGHT)));
    int row=int(send(h,PATCH_VIEW,LB_GETTOPINDEX))+pt.y/height;
    int index=codeLine(row,right);
    int x=pt.x-(right?client.right/2:0)-gutter(h,right)-codePadding(h);
    if(msg==WM_SETCURSOR) {
        if(!textDrag && (x<0 || index<0))return false;
        SetCursor(LoadCursorW(nullptr,IDC_IBEAM));return true;
    }
    if(down) {
        bool extend=(w&MK_SHIFT) && textStart.row>=0 && textRight==right;
        if(!extend || x<0 || index<0)resetText(item);
        if(index<0 || x<0)return false;
        SetFocus(item);
        side(right);textRight=right;
        textEnd={row,textOffset(item,index,x+GetScrollPos(item,SB_HORZ))};
        if(!extend)textStart=textEnd;
        if(msg==WM_LBUTTONDBLCLK)selectWord(lines[index].value);
        else {
            SetCapture(item);textDrag=GetCapture()==item;
            if(textDrag)SetTimer(item,scrollTextTimer,60,nullptr);
        }
        send(h,PATCH_VIEW,LB_SETCURSEL,row);
        SendMessageW(h,WM_COMMAND,MAKEWPARAM(PATCH_VIEW,LBN_SELCHANGE),LPARAM(item));
    } else {
        if(index<0) {
            int step=row>=textStart.row?-1:1;
            row=nextCodeRow(std::min(row,int(display.size())-1),step,right);
            index=codeLine(row,right);
            if(index>=0)textEnd={row,step<0?int(lines[index].value.size()):0};
        } else textEnd={row,textOffset(item,index,x+GetScrollPos(item,SB_HORZ))};
        if(msg==WM_LBUTTONUP) {
            textDrag=false;KillTimer(item,scrollTextTimer);
            if(GetCapture()==item)ReleaseCapture();
        }
    }
    InvalidateRect(item,nullptr,FALSE);
    return true;
}
