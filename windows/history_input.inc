#include "history_move.inc"
// A single-selection listbox keeps focus and scrolling native. Extended
// selections are painted independently so Ctrl-click can leave holes.
bool historyInput(HWND h,HWND item,UINT msg,WPARAM w,LPARAM l) {
    const auto& selection=localView.commits;
    if(rows.empty() || desktop.busy() || localView.choosing)return false;
    if(msg==WM_GETDLGCODE)return w==VK_ESCAPE && selection.multiple();
    if(msg==WM_CHAR)return w==1 || w==3;
    bool mouse=msg==WM_LBUTTONDOWN;
    if(!mouse && msg!=WM_KEYDOWN)return false;
    bool ctrl=mouse?(w&MK_CONTROL)!=0:GetKeyState(VK_CONTROL)<0;
    bool shift=mouse?(w&MK_SHIFT)!=0:GetKeyState(VK_SHIFT)<0;
    int current=int(send(h,ITEMS,LB_GETCURSEL));
    if(size_t(current)>=rows.size())return false;
    int next=current,last=int(rows.size())-1;
    bool all=false;
    if(mouse) {
        if(!ctrl && !shift && !selection.multiple())return false;
        auto hit=send(h,ITEMS,LB_ITEMFROMPOINT,0,l);
        RECT r{};
        next=LOWORD(hit);
        if(HIWORD(hit) || next>last || send(h,ITEMS,LB_GETITEMRECT,next,(LPARAM)&r)==LB_ERR ||
           !PtInRect(&r,POINT{short(LOWORD(l)),short(HIWORD(l))}))return false;
        SetFocus(item);
    } else {
        if(GetKeyState(VK_MENU)<0)return false;
        if(w==VK_ESCAPE && selection.multiple() && !localView.findDiff) {
            desktop.selectCommits(h,current,{},current);return true;
        }
        all=ctrl && !shift && w=='A';
        if(!all && (!shift || ctrl))return false;
        RECT r{};GetClientRect(item,&r);
        int page=std::max(1,int(r.bottom)/std::max(1,int(send(h,ITEMS,LB_GETITEMHEIGHT)))-1);
        if(!all)switch(w) {
            case VK_UP:--next;break;
            case VK_DOWN:++next;break;
            case VK_HOME:next=0;break;
            case VK_END:next=last;break;
            case VK_PRIOR:next-=page;break;
            case VK_NEXT:next+=page;break;
            default:return false;
        }
        next=std::clamp(next,0,last);
    }
    int anchor=next;
    std::set<int> indices;
    if(shift || all) {
        anchor=selection.anchor<0?current:selection.anchor;
        if(ctrl && shift)indices=selection.rows;
        int end=all?last:std::max(anchor,next);
        for(int i=all?0:std::min(anchor,next);i<=end;++i)indices.insert(i);
    } else if(ctrl && mouse) {
        indices=selection.rows;
        if(indices.empty())indices.insert(current);
        if(!indices.erase(next))indices.insert(next);
        else if(!indices.empty())next=indices.contains(current)?current:*indices.begin();
        anchor=next;
    }
    desktop.selectCommits(h,next,std::move(indices),anchor);
    return true;
}

// The accessible button names remain available even in the compact header.
// Look up the full value only on demand, never from an abbreviated caption.
std::wstring historyMetaHint(HWND h,int id) {
    std::wstring note=text(h,id);
    if(!localView.commits.multiple() && size_t(desktop.cursor)<rows.size()) {
        const auto& row=rows.at(desktop.cursor);
        if(localView.summary.sha!=row.value("sha",""))return {};
        if(id==LOG_COPY)note=L"复制完整提交 ID    Ctrl+C\r\n"+wide(localView.summary.sha);
        if(id==LOG_PEOPLE)note=creditTip(row)+L"\r\n提交时间    "+commitTime(row)+L"\r\n点击查看完整署名";
        if(id==LOG_TAGS)note=L"查看标签详情\r\n"+localView.tagTitle;
        if(id==LOG_ACTIONS)note=L"提交操作    Shift+F10 可在历史列表中打开";
        if(id==LOG_EXPAND)note=localView.expanded?L"收起提交说明    Esc":L"展开提交说明    在历史列表按 Enter";
    }
    return note;
}
