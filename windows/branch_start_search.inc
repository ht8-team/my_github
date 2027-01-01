// Each row retains its source index even when ranking changes the order.
// Remember a real source through an empty result, including a local branch
// whose literal name is identical to a remote-tracking ref.
int remembered=0;
bool hashMatch(const Choice& choice) const {
    return search.query.size()>=4 && choice.sha.starts_with(search.query);
}
void filter(HWND h,bool keepSource=false) {
    details.clear();
    if(size_t(index)<choices.size())remembered=index;
    auto inputText=text(h,QUERY);
    enabled(h,PICKER_CLEAR,!inputText.empty());
    auto value=trimCommitField(std::move(inputText));
    search.query=ChangeList::fold(value);
    std::vector<std::pair<int,int>> hits;
    hits.reserve(choices.size());
    for(int i=0;i<int(choices.size());++i) {
        const auto& choice=choices[i];
        int score=choice.title==value?90000:choice.folded==search.query?80000:
            hashMatch(choice)?70000:search.rank(choice.folded);
        if(score)hits.emplace_back(score,i);
    }
    if(!search.query.empty())std::stable_sort(hits.begin(),hits.end(),[](auto a,auto b){return a.first>b.first;});
    send(h,PICK_START,WM_SETREDRAW,FALSE);
    send(h,PICK_START,LB_RESETCONTENT);
    send(h,PICK_START,LB_INITSTORAGE,hits.size(),0);
    int selectedRow=0;
    for(auto [score,i]:hits) {
        const auto& choice=choices[i];
        auto caption=choice.title+L"    "+choice.role+L"    "+(choice.sha.empty()?L"待抓取":choice.sha);
        auto row=send(h,PICK_START,LB_ADDSTRING,0,LPARAM(caption.c_str()));
        if(row<0 || send(h,PICK_START,LB_SETITEMDATA,row,i)==LB_ERR) {
            send(h,PICK_START,LB_RESETCONTENT);
            set(h,OPT_EMPTY,L"无法加载分支列表，请关闭窗口再试。");break;
        }
        if(i==remembered && (keepSource || score==hits.front().first))selectedRow=int(row);
    }
    int count=int(send(h,PICK_START,LB_GETCOUNT));
    send(h,PICK_START,WM_SETREDRAW,TRUE);
    ShowWindow(GetDlgItem(h,OPT_EMPTY),count?SW_HIDE:SW_SHOWNA);
    ShowWindow(GetDlgItem(h,PICK_START),count?SW_SHOWNA:SW_HIDE);
    if(count)send(h,PICK_START,LB_SETCURSEL,selectedRow);
    set(h,RANGE_COUNT,displayCount(count)+L" / "+displayCount(choices.size()));
    update(h);
    InvalidateRect(GetDlgItem(h,PICK_START),nullptr,TRUE);
}
void clear(HWND h) {
    SetFocus(GetDlgItem(h,QUERY));set(h,QUERY,L"");
}
void describe(HWND h,int row) {
    auto source=send(h,PICK_START,LB_GETITEMDATA,row);
    RECT r{};
    if(size_t(source)>=choices.size() || send(h,PICK_START,LB_GETITEMRECT,row,LPARAM(&r))==LB_ERR)return;
    RECT view{};GetClientRect(GetDlgItem(h,PICK_START),&view);
    if(r.bottom<=0 || r.top>=view.bottom) {
        send(h,PICK_START,LB_SETTOPINDEX,row);
        if(send(h,PICK_START,LB_GETITEMRECT,row,LPARAM(&r))==LB_ERR)return;
    }
    if(!details.window)details.init(h);
    details.clear();details.list=GetDlgItem(h,PICK_START);details.index=row;
    const auto& choice=choices[source];
    details.show(details.list,row,{px(h,18),r.bottom-px(h,10)},
        choice.title+L"\r\n"+choice.role+L"    "+(choice.sha.empty()?L"待抓取":choice.sha));
}
static LRESULT CALLBACK input(HWND item,UINT msg,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR data) {
    auto& view=*reinterpret_cast<BranchStart*>(data);
    auto h=GetParent(item);
    int id=GetDlgCtrlID(item);
    if(msg==WM_IME_STARTCOMPOSITION)view.composing=true;
    if(msg==WM_IME_ENDCOMPOSITION || msg==WM_KILLFOCUS)view.composing=false;
    if(msg==WM_KILLFOCUS || msg==WM_MOUSEWHEEL || msg==WM_VSCROLL || msg==WM_MOUSELEAVE ||
       msg==WM_LBUTTONDOWN || msg==LB_SETTOPINDEX)view.details.clear();
    if(id==PICK_START && (msg==WM_MOUSEMOVE || msg==WM_MOUSEHOVER)) {
        auto hit=SendMessageW(item,LB_ITEMFROMPOINT,0,l);
        int row=HIWORD(hit)?-1:LOWORD(hit);
        RECT r{};
        if(row<0 || SendMessageW(item,LB_GETITEMRECT,row,LPARAM(&r))==LB_ERR ||
           !PtInRect(&r,POINT{short(LOWORD(l)),short(HIWORD(l))}))row=-1;
        if(view.details.index!=row)view.details.clear();
        if(msg==WM_MOUSEHOVER && !(w&MK_LBUTTON) && row>=0)view.describe(h,row);
        else if(msg==WM_MOUSEMOVE) {
            TRACKMOUSEEVENT track{sizeof track,TME_HOVER|TME_LEAVE,item,450};TrackMouseEvent(&track);
        }
    }
    if(msg==WM_CHAR && !view.composing && (w==6 || w==VK_RETURN || w==VK_ESCAPE))return 0;
    if(msg!=WM_GETDLGCODE && msg!=WM_KEYDOWN)return DefSubclassProc(item,msg,w,l);
    if(view.composing) {
        if(msg==WM_GETDLGCODE && (w==VK_RETURN || w==VK_ESCAPE || w==VK_DOWN || w==VK_UP))
            return DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l);
        return DefSubclassProc(item,msg,w,l);
    }
    // A held key may reach another control or even a newly opened dialog.
    // Claim repeats before the dialog manager activates the default button.
    if(w==VK_RETURN || w==VK_ESCAPE) {
        auto key=msg==WM_KEYDOWN?l:l?reinterpret_cast<const MSG*>(l)->lParam:0;
        if(key&(1L<<30))return msg==WM_GETDLGCODE?DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l):0;
    }
    bool find=w=='F' && GetKeyState(VK_CONTROL)<0 && GetKeyState(VK_MENU)>=0 && GetKeyState(VK_SHIFT)>=0;
    bool field=id==QUERY,info=w==VK_F1 && (field || id==PICK_START);
    bool arrow=field && (w==VK_UP || w==VK_DOWN);
    bool dismiss=w==VK_ESCAPE && (view.details.visible || GetWindowTextLengthW(GetDlgItem(h,QUERY)));
    bool enter=w==VK_RETURN && (field || id==PICK_START);
    if(!find && !arrow && !dismiss && !enter && !info) {
        if(msg==WM_KEYDOWN)view.details.clear();
        return DefSubclassProc(item,msg,w,l);
    }
    if(msg==WM_GETDLGCODE)return DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l);
    if(!arrow && (l&(1L<<30)))return 0;
    bool showing=view.details.visible;
    view.details.clear();
    int row=int(send(h,PICK_START,LB_GETCURSEL));
    if(find){SetFocus(GetDlgItem(h,QUERY));send(h,QUERY,EM_SETSEL,0,-1);}
    else if(dismiss){if(!showing)view.clear(h);}
    else if(info){if(!showing && row>=0)view.describe(h,row);}
    else if(arrow && row>=0) {
        int count=int(send(h,PICK_START,LB_GETCOUNT));
        send(h,PICK_START,LB_SETCURSEL,std::clamp(row+(w==VK_UP?-1:1),0,count-1));
        view.update(h);
    } else if(enter && row>=0) {
        SetFocus(GetDlgItem(h,NEW_BRANCH));
        send(h,NEW_BRANCH,EM_SETSEL,0,-1);
    }
    return 0;
}
