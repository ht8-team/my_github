#pragma once
#include <cstdint>
#include <deque>
#include <string>
#include <utility>

namespace mygh {
// The host supplies offsets in the same units as the text. A pair of states
// preserves both selections even if the caret moves before Undo is pressed.
class EditHistory {
public:
    struct State {
        std::wstring text;
        size_t first=0,last=0;
        bool operator==(const State&) const=default;
    };
    enum class Kind { single,typing,backspace,forwardDelete };
    static constexpr size_t limit=100,units=2*1024*1024;
private:
    struct Change {
        State before,after;
        size_t cost() const {return before.text.size()+after.text.size();}
    };
    std::deque<Change> changes;
    size_t cursor=0,used=0;
    Kind group=Kind::single;
    uint64_t lastEdit=0;
public:
    void separate() {group=Kind::single;}
    void clear() {changes.clear();cursor=used=0;separate();}
    bool can(bool redo) const {return redo?cursor<changes.size():cursor>0;}
    void record(State before,State after,Kind kind,uint64_t now) {
        if(before.text==after.text)return;
        if(before.text.size()+after.text.size()>units){clear();return;}
        if(cursor && changes[cursor-1].after.text!=before.text)clear();
        while(cursor<changes.size()) {
            used-=changes.back().cost();
            changes.pop_back();
        }
        if(kind!=Kind::single && group==kind && cursor && now-lastEdit<=1000 &&
           before.first==before.last && changes.back().after==before) {
            used-=changes.back().after.text.size();
            changes.back().after=std::move(after);
            used+=changes.back().after.text.size();
        } else {
            changes.push_back({std::move(before),std::move(after)});
            used+=changes.back().cost();
        }
        while(changes.size()>limit || used>units) {
            used-=changes.front().cost();changes.pop_front();
        }
        cursor=changes.size();group=kind;lastEdit=now;
    }
    // Advance only when the edit control still contains the expected draft.
    // A rejected restoration must never leave an unrelated redo available.
    template<class Restore>
    bool move(bool redo,const std::wstring& current,Restore restore) {
        separate();
        if(!can(redo))return false;
        const auto& step=changes[redo?cursor:cursor-1];
        if(current!=(redo?step.before:step.after).text || !restore(redo?step.after:step.before)) {
            clear();return false;
        }
        if(redo)++cursor;else --cursor;
        return true;
    }
};
}
