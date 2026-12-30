// Inspect the actual dialog image at the coordinates exported by USER32.
// No desktop capture or test-only repaint of the scrollbar is involved.
bool checkScrollImage(HWND owner,HDC dc,int id,bool vertical,bool hot=false) {
    HWND item=GetDlgItem(owner,id);
    SCROLLBARINFO bar{sizeof bar};
    if(!GetScrollBarInfo(item,vertical?OBJID_VSCROLL:OBJID_HSCROLL,&bar) ||
       bar.xyThumbBottom<=bar.xyThumbTop) {
        std::cerr<<"Missing native thumb "<<id<<" vertical="<<vertical<<" start="<<bar.xyThumbTop
                 <<" end="<<bar.xyThumbBottom<<std::endl;return false;
    }
    auto r=bar.rcScrollBar;
    MapWindowPoints(nullptr,owner,reinterpret_cast<POINT*>(&r),2);
    int thickness=vertical?r.right-r.left:r.bottom-r.top;
    int mid=(bar.xyThumbTop+bar.xyThumbBottom)/2;
    auto pixel=[&](int across,int along) {
        return GetPixel(dc,r.left+(vertical?across:along),r.top+(vertical?along:across));
    };
    auto expected=mygh::appearance::blend(surface,dark?0xffffff:0,hot?50:20);
    int colored=0;
    for(int i=0;i<thickness;++i)if(pixel(i,mid)==expected)++colored;
    int width=px(item,hot?8:4);
    if(pixel(0,mid)!=surface || pixel(thickness/2,mid)!=expected || colored!=width) {
        std::cerr<<"Scrollbar "<<id<<" vertical="<<vertical<<" hover="<<hot<<" at "<<r.left<<","<<r.top
                 <<" size "<<thickness<<" thumb "<<bar.xyThumbTop<<".."<<bar.xyThumbBottom
                 <<" background "<<pixel(0,mid)<<"/"<<surface<<" middle "<<pixel(thickness/2,mid)
                 <<"/"<<expected<<" width "<<colored<<"/"<<width<<std::endl;
        return false;
    }
    return true;
}

bool exerciseBranchScroll(HWND h) {
    HWND list=GetDlgItem(h,HINT_LIST);
    auto selection=send(h,HINT_LIST,LB_GETCURSEL);
    auto focus=GetFocus();
    auto read=[&] {
        SCROLLBARINFO bar{sizeof bar};
        GetScrollBarInfo(list,OBJID_VSCROLL,&bar);return bar;
    };
    auto before=read();
    if(before.xyThumbBottom<=before.xyThumbTop || send(h,HINT_LIST,LB_GETTOPINDEX)!=0)return false;
    auto at=MAKELPARAM((before.rcScrollBar.left+before.rcScrollBar.right)/2,
        before.rcScrollBar.top+(before.xyThumbTop+before.xyThumbBottom)/2);
    if(send(h,HINT_LIST,WM_NCHITTEST,0,at)!=HTVSCROLL)return false;
    send(h,HINT_LIST,WM_NCMOUSEMOVE,HTVSCROLL,at);
    if(!snapshot(h,L"worktree-branches-hover"))return false;
    send(h,HINT_LIST,WM_NCMOUSELEAVE);
    auto page=[&](int direction) {
        for(int i=0;i<send(h,HINT_LIST,LB_GETCOUNT);++i) {
            auto prior=send(h,HINT_LIST,LB_GETTOPINDEX);
            send(h,HINT_LIST,WM_VSCROLL,direction);
            if(send(h,HINT_LIST,LB_GETTOPINDEX)==prior)break;
        }
    };
    page(SB_PAGEDOWN);
    auto after=read();
    if(send(h,HINT_LIST,LB_GETTOPINDEX)<50 || after.xyThumbTop<=before.xyThumbTop ||
       !snapshot(h,L"worktree-branches-end")) {
        std::cerr<<"Scroll end top="<<send(h,HINT_LIST,LB_GETTOPINDEX)<<" thumb="
                 <<after.xyThumbTop<<"/"<<before.xyThumbTop<<std::endl;
        return false;
    }
    page(SB_PAGEUP);
    if(send(h,HINT_LIST,LB_GETTOPINDEX)!=0 || GetFocus()!=focus ||
       send(h,HINT_LIST,LB_GETCURSEL)!=selection || read().xyThumbTop!=before.xyThumbTop)return false;
    std::cout<<"PASS native scrollbar hover, hit test, scroll range, selection and edit focus"<<std::endl;
    return true;
}
