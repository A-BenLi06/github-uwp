#pragma once
#define MD4C_USE_UTF16
#include "vendor/md4c/md4c.h"
#include "syntax.h"
#include <vector>

namespace markdown {
using W=std::wstring;
using V=std::wstring_view;
enum StyleBits { Bold=1,Italic=2,Mono=4,Strike=8 };
struct Part {W text,href; unsigned flags;};
struct Block {
    unsigned heading=0,indent=0;
    bool quote=false,code=false,rule=false,table=false;
    W lang;
    std::vector<Part> spans;
};

struct Parser {
    std::vector<Block> output;
    Block block;
    std::vector<unsigned> list;
    std::vector<std::pair<unsigned,W>> styles;
    W href,bullet;
    unsigned flags=0,quotes=0,cells=0;
    size_t pieces=0;
    void flush(){
        if(!block.spans.empty()||block.rule){
            block.quote=quotes>0;
            block.indent=(unsigned)list.size();
            output.push_back(std::move(block));
        }
        block=Block{};
    }
    void add(V text){
        if(text.empty())return;
        if(!bullet.empty()){
            block.spans.push_back({bullet,L"",Bold});
            bullet.clear();
        }
        if(!block.spans.empty()&&block.spans.back().flags==flags&&block.spans.back().href==href)
            block.spans.back().text.append(text);
        else{
            block.spans.push_back({W(text),href,flags});
            ++pieces;
        }
    }
    static W attr(MD_ATTRIBUTE const& a){return a.text&&a.size<=4096?W(a.text,a.size):W();}
    int begin(MD_BLOCKTYPE type,void* data){
        if(type!=MD_BLOCK_TH&&type!=MD_BLOCK_TD)flush();
        switch(type){
        case MD_BLOCK_QUOTE: ++quotes;break;
        case MD_BLOCK_UL:list.push_back(0);break;
        case MD_BLOCK_OL:list.push_back(((MD_BLOCK_OL_DETAIL*)data)->start);break;
        case MD_BLOCK_LI:{
            auto d=(MD_BLOCK_LI_DETAIL*)data;
            if(d->is_task)bullet=d->task_mark==L' '?L"☐  ":L"☑  ";
            else if(!list.empty()&&list.back())bullet=std::to_wstring(list.back()++)+L".  ";
            else bullet=L"•  ";
            break;
        }
        case MD_BLOCK_H:block.heading=((MD_BLOCK_H_DETAIL*)data)->level;break;
        case MD_BLOCK_HR:block.rule=true;break;
        case MD_BLOCK_CODE:block.code=true;block.lang=attr(((MD_BLOCK_CODE_DETAIL*)data)->lang);break;
        case MD_BLOCK_TR:block.table=true;cells=0;break;
        case MD_BLOCK_TH:case MD_BLOCK_TD:
            if(cells++)add(L"   │   ");
            if(type==MD_BLOCK_TH)flags|=Bold;
            break;
        default:break;
        }
        return output.size()>1400||pieces>5000;
    }
    void end(MD_BLOCKTYPE type){
        if(type==MD_BLOCK_TD||type==MD_BLOCK_TH){flags&=~Bold;return;}
        flush();
        if(type==MD_BLOCK_LI)bullet.clear();
        if((type==MD_BLOCK_UL||type==MD_BLOCK_OL)&&!list.empty())list.pop_back();
        if(type==MD_BLOCK_QUOTE&&quotes)--quotes;
    }
    void span(MD_SPANTYPE type,void* data){
        styles.emplace_back(flags,href);
        switch(type){
        case MD_SPAN_STRONG:flags|=Bold;break;
        case MD_SPAN_EM:flags|=Italic;break;
        case MD_SPAN_CODE:flags|=Mono;break;
        case MD_SPAN_DEL:flags|=Strike;break;
        case MD_SPAN_A:href=attr(((MD_SPAN_A_DETAIL*)data)->href);break;
        case MD_SPAN_IMG:
            if(href.empty())href=attr(((MD_SPAN_IMG_DETAIL*)data)->src);
            add(L"▧ ");break;
        default:break;
        }
    }
    void text(MD_TEXTTYPE type,V s){
        if(type==MD_TEXT_BR||type==MD_TEXT_SOFTBR)add(L"\n");
        else if(type==MD_TEXT_NULLCHAR)add(L"�");
        else if(type==MD_TEXT_ENTITY){
            if(s==L"&amp;")add(L"&");else if(s==L"&gt;")add(L">");
            else if(s==L"&lt;")add(L"<");else if(s==L"&quot;")add(L"\"");
            else if(s==L"&nbsp;")add(L" ");else add(s);
        }else add(s);
    }
    bool parse(V source){
        MD_PARSER parser{};
        parser.flags=MD_DIALECT_GITHUB|MD_FLAG_NOHTML;
        parser.enter_block=[](MD_BLOCKTYPE t,void* d,void* ctx){return static_cast<Parser*>(ctx)->begin(t,d);};
        parser.leave_block=[](MD_BLOCKTYPE t,void*,void* ctx){static_cast<Parser*>(ctx)->end(t);return 0;};
        parser.enter_span=[](MD_SPANTYPE t,void* d,void* ctx){
            auto& p=*static_cast<Parser*>(ctx);
            if(p.styles.size()>64)return 1;
            p.span(t,d);return 0;
        };
        parser.leave_span=[](MD_SPANTYPE,void*,void* ctx){
            auto& p=*static_cast<Parser*>(ctx);
            if(p.styles.empty())return 1;
            p.flags=p.styles.back().first;p.href=std::move(p.styles.back().second);p.styles.pop_back();return 0;
        };
        parser.text=[](MD_TEXTTYPE t,const MD_CHAR* s,MD_SIZE n,void* ctx){
            auto& p=*static_cast<Parser*>(ctx);
            p.text(t,V(s,n));return p.pieces>5000?1:0;
        };
        return md_parse(source.data(),(MD_SIZE)source.size(),&parser,this)==0;
    }
};
}
