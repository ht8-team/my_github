#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <string_view>
#include <vector>

namespace mygh::inline_diff {
struct Range {
    int start,end;
    bool operator==(const Range&) const=default;
};

// One matcher per patch. All offsets refer to the displayed, tab-expanded
// strings. These ranges are presentation data and never modify a Git patch.
class Matcher {
    using Text=std::wstring_view;
    struct Anchor {int left=0,right=0,size=0;};
    std::vector<int> lengths;
    std::size_t remaining;
    static bool boundary(Text text,int i) {
        return i==0 || i==int(text.size()) || text[i]<0xdc00 || text[i]>0xdfff;
    }
    Anchor common(Text a,Text b) {
        // Keep a single row of common suffix lengths. Ignore isolated letters
        // inside unrelated identifiers; a short separator such as ", " counts.
        Anchor best;
        if(a.size()<2 || b.size()<2 || a.size()>1024 || b.size()>1024)return best;
        auto cells=a.size()*b.size();
        if(cells>65536 || cells>remaining)return best;
        remaining-=cells;
        lengths.assign(b.size()+1,0);
        for(int i=1;i<=int(a.size());++i) {
            for(int j=int(b.size());j>0;--j) {
                int n=a[i-1]==b[j-1]?lengths[j-1]+1:0;
                if(n==1 && (!boundary(a,i-1) || !boundary(b,j-1)))n=0;
                lengths[j]=n;
                // Repeated delimiters should pair with the closest occurrence.
                if(n<2 || n<best.size || !boundary(a,i) || !boundary(b,j))continue;
                if(n>best.size || std::abs(i-j)<std::abs(best.left-best.right))
                    best={i-n,j-n,n};
            }
        }
        return best;
    }
    void refine(Text a,Text b,int left,int right,int depth) {
        int head=0,tail=0,limit=int(std::min(a.size(),b.size()));
        while(head<limit && a[head]==b[head])++head;
        while(head && (!boundary(a,head) || !boundary(b,head)))--head;
        while(tail<limit-head && a[a.size()-tail-1]==b[b.size()-tail-1])++tail;
        while(tail && (!boundary(a,int(a.size())-tail) || !boundary(b,int(b.size())-tail)))--tail;
        a=a.substr(head,a.size()-head-tail);b=b.substr(head,b.size()-head-tail);
        left+=head;right+=head;
        auto anchor=depth<6?common(a,b):Anchor{};
        if(anchor.size) {
            refine(a.substr(0,anchor.left),b.substr(0,anchor.right),left,right,depth+1);
            int x=anchor.left+anchor.size,y=anchor.right+anchor.size;
            refine(a.substr(x),b.substr(y),left+x,right+y,depth+1);
        } else if(depth || head || tail) {
            if(!a.empty())removed.push_back({left,left+int(a.size())});
            if(!b.empty())added.push_back({right,right+int(b.size())});
        }
    }
public:
    std::vector<Range> removed,added;
    explicit Matcher(std::size_t budget=2*1024*1024):remaining(budget){}
    void compare(Text before,Text after) {
        removed.clear();added.clear();
        refine(before,after,0,0,0);
    }
};
}
