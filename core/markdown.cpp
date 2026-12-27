#include "github.hpp"
#include <md4c.h>
#include <algorithm>

namespace mygh {
namespace {
// The platform renderers consume UTF-8 fragments, avoiding UTF-16 offset drift.
enum Style { Bold=1, Italic=2, Fixed=4, Deleted=8, Heading=16, Link=32, Quote=64 };
struct Document {
    Json parts=Json::array();
    int style=0;
    std::vector<int> stack;
    std::vector<int> counters;
    std::string buffer;
    bool lineStart=true;
    size_t total=0;
    void flush() {
        if(!buffer.empty())parts.push_back(Json::array({style,std::move(buffer)}));
        buffer.clear();
    }
    void push(int mask) {flush();stack.push_back(style);style|=mask;}
    void pop() {flush();style=stack.back();stack.pop_back();}
    void put(const std::string& text) {
        if(text.empty())return;
        total+=text.size();buffer+=text;
        lineStart=text.back()=='\n';
    }
    void newline(){if(!lineStart)put("\n");}
    int limit() const {return parts.size()>4000 || total>1024*1024 || stack.size()>128;}
    void block(MD_BLOCKTYPE type,void* detail,bool enter) {
        if(!enter) {
            if(type==MD_BLOCK_TH || type==MD_BLOCK_TD)put("   │   ");
            else if(type!=MD_BLOCK_DOC)newline();
            if(type==MD_BLOCK_H || type==MD_BLOCK_CODE || (type==MD_BLOCK_P && counters.empty()))put("\n");
            if(type==MD_BLOCK_OL || type==MD_BLOCK_UL)counters.pop_back();
            pop();return;
        }
        int mask=0;
        switch(type) {
            case MD_BLOCK_H: newline();mask=Heading|Bold;break;
            case MD_BLOCK_TH: mask=Bold;break;
            case MD_BLOCK_CODE: newline();mask=Fixed;break;
            case MD_BLOCK_QUOTE: newline();mask=Quote;put("▏ ");break;
            case MD_BLOCK_HR: newline();put("────────────");break;
            case MD_BLOCK_UL: counters.push_back(-1);break;
            case MD_BLOCK_OL: counters.push_back(static_cast<int>(static_cast<MD_BLOCK_OL_DETAIL*>(detail)->start));break;
            case MD_BLOCK_LI: {
                newline();
                auto li=static_cast<MD_BLOCK_LI_DETAIL*>(detail);
                if(!counters.empty())put(std::string(2*(counters.size()-1),' '));
                if(li->is_task)put(li->task_mark==' '?"☐ ":"☑ ");
                else if(counters.empty() || counters.back()<0)put("• ");
                else put(std::to_string(counters.back()++)+". ");
                break;
            }
            default:break;
        }
        push(mask);
    }
    void span(MD_SPANTYPE type,void* detail,bool enter) {
        if(enter) {
            push(type==MD_SPAN_STRONG?Bold:type==MD_SPAN_EM?Italic:type==MD_SPAN_CODE?Fixed:
                 type==MD_SPAN_DEL?Deleted:type==MD_SPAN_A?Link:0);
            if(type==MD_SPAN_IMG)put("[图片 · ");
        } else {
            pop();
            if(type==MD_SPAN_IMG)put("]");
            if(type==MD_SPAN_A) {
                auto href=static_cast<MD_SPAN_A_DETAIL*>(detail)->href;
                if(href.size && href.size<=2048)put(" ("+std::string(href.text,href.size)+")");
            }
        }
    }
};
template<typename F> int safe(void* context,F f) noexcept {
    auto& d=*static_cast<Document*>(context);
    try {f(d);return d.limit();} catch(...){return 1;}
}
}
Json markdown(const std::string& source) {
    Document doc;
    MD_PARSER parser{};
    parser.flags=MD_DIALECT_GITHUB|MD_FLAG_NOHTML;
    parser.enter_block=[](MD_BLOCKTYPE t,void* info,void* ctx){return safe(ctx,[&](Document& d){d.block(t,info,true);});};
    parser.leave_block=[](MD_BLOCKTYPE t,void* info,void* ctx){return safe(ctx,[&](Document& d){d.block(t,info,false);});};
    parser.enter_span=[](MD_SPANTYPE t,void* info,void* ctx){return safe(ctx,[&](Document& d){d.span(t,info,true);});};
    parser.leave_span=[](MD_SPANTYPE t,void* info,void* ctx){return safe(ctx,[&](Document& d){d.span(t,info,false);});};
    parser.text=[](MD_TEXTTYPE t,const MD_CHAR* raw,MD_SIZE n,void* ctx){
        return safe(ctx,[&](Document& d){
            if(t==MD_TEXT_BR || t==MD_TEXT_SOFTBR)d.put("\n");
            else if(t==MD_TEXT_NULLCHAR)d.put("�");
            else d.put(std::string(raw,n));
        });
    };
    if(source.size()>512*1024 || md_parse(source.data(),static_cast<MD_SIZE>(source.size()),&parser,&doc)!=0)
        return Json::array();
    doc.flush();
    return std::move(doc.parts);
}
}
