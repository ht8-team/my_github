// Keep the native Edit controls (including IME, accessibility and scrolling).
// Only the two commit fields replace the single-operation Windows undo buffer.
struct DraftEdits {
    using History=mygh::EditHistory;
    using State=History::State;
    using Kind=History::Kind;
    History history;
    std::optional<State> composing;
    std::pair<std::string,std::string> draft;
    std::string owner,amend;
    bool nested=false;
    static State read(HWND h,int id) {
        DWORD first=0,last=0;
        send(h,id,EM_GETSEL,WPARAM(&first),LPARAM(&last));
        return {text(h,id),first,last};
    }
    void reset() {history.clear();composing.reset();}
    void bind() {
        auto account=settingsOwner();
        if(draft==desktop.draftKey && owner==account && amend==localView.amendSha)return;
        reset();draft=desktop.draftKey;owner=std::move(account);amend=localView.amendSha;
    }
    bool replay(HWND h,HWND item,int id,bool redo) {
        if(!localMode || localLog || localView.stash || localView.merging() || composing ||
           !IsWindowVisible(item) || !IsWindowEnabled(item))return false;
        completion.close(h);
        nested=true;
        bool ok=history.move(redo,text(h,id),[&](const State& target) {
            if(target.text.size()>size_t(send(h,id,EM_GETLIMITTEXT)))return false;
            send(h,id,EM_SETSEL,0,-1);
            send(h,id,EM_REPLACESEL,FALSE,LPARAM(target.text.c_str()));
            send(h,id,EM_SETSEL,target.first,target.last);
            send(h,id,EM_SCROLLCARET);
            return text(h,id)==target.text;
        });
        nested=false;
        return ok;
    }
    LRESULT dispatch(HWND h,HWND item,int id,UINT msg,WPARAM w,LPARAM l) {
        auto original=[&]{return DefSubclassProc(item,msg,w,l);};
        if(nested)return original();
        if(msg==WM_SETTEXT || msg==EM_EMPTYUNDOBUFFER || msg==WM_NCDESTROY ||
           (msg==EM_REPLACESEL && !w)) {
            reset();return original();
        }
        if(msg==EM_CANUNDO || msg==EM_CANREDO || msg==WM_UNDO || msg==EM_UNDO || msg==EM_REDO) {
            bind();
            if(msg==EM_CANUNDO || msg==EM_CANREDO)return !composing && history.can(msg==EM_CANREDO);
            return replay(h,item,id,msg==EM_REDO);
        }
        // TranslateMessage also queues a control character for these keys.
        if(msg==WM_CHAR && (w==26 || w==25 || w==1) && !composing)return 0;
        if((msg==WM_KEYDOWN || msg==WM_GETDLGCODE) && !composing &&
           GetKeyState(VK_CONTROL)<0 && GetKeyState(VK_MENU)>=0 &&
           (w=='Z' || (GetKeyState(VK_SHIFT)>=0 && (w=='Y' || w=='A')))) {
            if(msg==WM_GETDLGCODE)return original()|DLGC_WANTMESSAGE;
            if(w=='A')send(h,id,EM_SETSEL,0,-1);
            else {bind();replay(h,item,id,w=='Y' || GetKeyState(VK_SHIFT)<0);}
            return 0;
        }
        if(msg==WM_IME_STARTCOMPOSITION) {
            bind();history.separate();
            if(!composing)composing=read(h,id);
        }
        if(composing) {
            auto result=original();
            if((msg==WM_IME_ENDCOMPOSITION || msg==WM_KILLFOCUS) && composing) {
                bind();
                if(composing)history.record(std::move(*composing),read(h,id),Kind::single,GetTickCount64());
                composing.reset();
            }
            return result;
        }
        if(msg==WM_KILLFOCUS || msg==WM_LBUTTONDOWN || msg==EM_SETSEL ||
           (msg==WM_KEYDOWN && w>=VK_PRIOR && w<=VK_DOWN))history.separate();
        if(msg!=WM_CHAR && msg!=WM_PASTE && msg!=WM_CUT && msg!=WM_CLEAR && msg!=EM_REPLACESEL &&
           msg!=WM_IME_CHAR && msg!=WM_IME_COMPOSITION && msg!=WM_UNICHAR &&
           !(msg==WM_KEYDOWN && (w==VK_DELETE || w==VK_INSERT)))return original();
        bind();
        auto before=read(h,id);
        auto kind=msg==WM_CHAR && w>=32 && w!=127?Kind::typing:
            msg==WM_CHAR && w==VK_BACK?Kind::backspace:
            msg==WM_KEYDOWN && w==VK_DELETE && GetKeyState(VK_SHIFT)>=0?Kind::forwardDelete:Kind::single;
        nested=true;
        auto result=original();
        nested=false;
        history.record(std::move(before),read(h,id),kind,GetTickCount64());
        return result;
    }
} draftEdits[2];
