// Text selection is in display coordinates, independent of Git line keys.
// One drag stays in its starting column, even across paired replacement rows.
struct TextPoint {
    int row=-1,column=0;
    auto operator<=>(const TextPoint&) const=default;
};
#include "diff_stops.inc"
TextPoint textStart,textEnd;
int preferredColumn=-1;
POINT textPointer{};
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
    preferredColumn=stops.line=-1;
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
int textOffset(HWND item,int index,int x,bool nearest=true) {
    const auto& line=lines[index];
    const auto& value=visibleText(line);
    if(x<=0 || value.empty())return 0;
    auto dc=GetDC(item);auto old=SelectObject(dc,uiFonts(item).mono);
    SIZE size{};int count=0;
    if(GetTextExtentExPointW(dc,value.data(),int(value.size()),x,&count,nullptr,&size)) {
        if(line.direction>=0) {
            const auto& columns=directions[line.direction].text.columns;
            count=int(std::upper_bound(columns.begin(),columns.end(),count)-columns.begin())-1;
        }
        const auto& map=codeStops(index);
        count=map.boundary(count,-1);
        if(nearest && count<int(line.value.size())) {
            int next=map.boundary(count+1,1);
            SIZE a{},b{};
            if(count)GetTextExtentPoint32W(dc,value.data(),visibleColumn(line,count),&a);
            GetTextExtentPoint32W(dc,value.data(),visibleColumn(line,next),&b);
            if(x-a.cx>=b.cx-x)count=next;
        }
    }
    SelectObject(dc,old);ReleaseDC(item,dc);
    return count;
}
void selectWord(int index) {
    if(lines[index].value.empty())return;
    const auto& map=codeStops(index);
    int at=map.boundary(std::min(textStart.column,int(map.kinds.size())-1),-1);
    textStart.column=map.word(map.boundary(at+1,1),-1,false);
    textEnd.column=map.word(at,1,false);
}
void extendCode(HWND h,HWND item,WPARAM key,bool ctrl) {
    if(textStart.row<0) {
        int row=int(send(h,PATCH_VIEW,LB_GETCURSEL));
        if(codeLine(row,rightSide)<0)return;
        textRight=rightSide;textStart=textEnd={row,0};
    }
    auto& p=textEnd;
    int index=codeLine(p.row,textRight);
    if(index<0)return;
    int dir=key==VK_UP || key==VK_LEFT?-1:1;
    bool vertical=key==VK_UP || key==VK_DOWN;
    if(!vertical)preferredColumn=-1;
    if(key==VK_HOME || key==VK_END) {
        bool last=key==VK_END;
        if(ctrl)p.row=nextCodeRow(last?int(display.size())-1:0,last?-1:1,textRight);
        p.column=last?int(lines[codeLine(p.row,textRight)].value.size()):0;
    } else if(!vertical && (dir<0?p.column>0:p.column<int(lines[index].value.size()))) {
        const auto& map=codeStops(index);
        p.column=ctrl?map.word(p.column,dir,true):map.boundary(p.column+dir,dir);
    } else {
        int row=nextCodeRow(p.row+dir,dir,textRight);
        if(row<0)return;
        int next=codeLine(row,textRight);
        if(vertical) {
            if(preferredColumn<0)preferredColumn=p.column;
            p={row,codeStops(next).boundary(preferredColumn,dir)};
        } else p={row,dir<0?int(lines[next].value.size()):0};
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
    if(msg==WM_CANCELMODE || msg==WM_CAPTURECHANGED || msg==WM_DESTROY || msg==WM_KILLFOCUS) {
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
        if(shift && (w==VK_LEFT || w==VK_RIGHT || w==VK_HOME || w==VK_END || (!ctrl && (w==VK_UP || w==VK_DOWN)))) {
            if(press)extendCode(h,item,w,ctrl);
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
    if(timer)pt=textPointer;
    if(msg==WM_SETCURSOR){GetCursorPos(&pt);ScreenToClient(item,&pt);}
    RECT client{};GetClientRect(item,&client);
    if(textDrag && !down && msg!=WM_SETCURSOR) {
        if(!timer)textPointer=pt;
        // Keep the drag in its original code column. Use timer ticks for
        // horizontal movement so pointer event frequency cannot change speed.
        int first=(textRight?int(client.right)/2:0)+gutter(h,textRight)+codePadding(h);
        int end=split() && !textRight?int(client.right)/2:int(client.right);
        bool above=pt.y<0,vertical=above || pt.y>=client.bottom;
        if(vertical)send(h,PATCH_VIEW,WM_VSCROLL,above?SB_LINEUP:SB_LINEDOWN,0);
        if(timer) {
            if(pt.x<first || pt.x>=end) {
                int scroll=GetScrollPos(item,SB_HORZ);
                int dest=std::clamp(scroll+(pt.x<first?-1:1)*px(h,32),0,65535);
                if(dest!=scroll)send(h,PATCH_VIEW,WM_HSCROLL,MAKEWPARAM(SB_THUMBPOSITION,dest));
            } else if(!vertical)return true;
        }
        pt.x=std::clamp(int(pt.x),first,std::max(first,end));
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
        bool extend=msg!=WM_LBUTTONDBLCLK && (w&MK_SHIFT) && textStart.row>=0 && textRight==right;
        if(!extend || x<0 || index<0)resetText(item);
        if(index<0 || x<0)return false;
        SetFocus(item);
        side(right);textRight=right;
        preferredColumn=-1;
        textPointer=pt;
        textEnd={row,textOffset(item,index,x+GetScrollPos(item,SB_HORZ),msg!=WM_LBUTTONDBLCLK)};
        if(!extend)textStart=textEnd;
        if(msg==WM_LBUTTONDBLCLK)selectWord(index);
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
