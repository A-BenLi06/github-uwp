#pragma once
#include <string>
#include <string_view>
#include <cwctype>
#include <algorithm>

namespace syntax {
using View=std::wstring_view;
enum Color { Plain,Keyword,String,Comment,Number,Type,Added,Removed };
inline std::wstring language(View path){
    auto ext=path.substr(path.rfind(L'.')+1);
    std::wstring s(ext);
    for(auto& c:s)c=(wchar_t)towlower(c);
    return s;
}
inline bool word(View words,View token){
    if(token.size()>40)return false;
    return words.find(L" "+std::wstring(token)+L" ")!=View::npos;
}
inline bool markdown(View lang){return word(L" md markdown mkd mdx mdown ",lang);}
template<class Emit>
void scan(View src,View lang,Emit emit){
    bool python=word(L" py python pyw rb ruby bash shell zsh sh powershell ps1 yaml yml toml ",lang);
    bool xml=word(L" xml xaml html htm svg csproj vcxproj ",lang);
    bool sql=lang==L"sql";
    bool diff=word(L" diff patch ",lang);
    if(!python&&!xml&&!sql&&!diff&&!word(L" c cc c++ cpp cxx h hpp cs csharp c# js jsx javascript ts tsx typescript java kt kotlin rs rust go swift php json jsonc css scss dart m mm ",lang)){
        emit(Plain,src);return;
    }
    constexpr View keywords=L" abstract alignas and as async await bool break case catch class const constexpr continue def default delete do elif else enum except export extends false False final finally fn for foreach from function if implements import in inline interface is lambda let match mod mut namespace new nil none None not null nullptr of operator or override pass private protected public raise readonly ref return self static struct super switch template this throw throws trait true True try type typedef typename typeof undefined using var virtual void while with yield co_await co_return co_yield async package func select where join order by insert into update values create table group on FROM SELECT WHERE JOIN INSERT INTO UPDATE CREATE TABLE AND OR NULL ";
    constexpr View types=L" auto byte char double float int int32 int64 long object short signed size_t string String unsigned wchar_t uint uint32_t bool str i32 u32 number boolean ";
    size_t anchor=0,i=0;
    auto token=[&](Color color,size_t end){
        if(i>anchor)emit(Plain,src.substr(anchor,i-anchor));
        emit(color,src.substr(i,end-i));
        i=anchor=end;
    };
    auto until=[&](View delimiter,size_t start){
        auto end=src.find(delimiter,start);
        return end==View::npos?src.size():end+delimiter.size();
    };
    while(i<src.size()){
        auto rest=src.substr(i);
        wchar_t c=src[i];
        if(diff){
            auto end=until(L"\n",i);
            token(rest.starts_with(L"@@")?Keyword:c==L'+'?Added:c==L'-'?Removed:Plain,end);
        }else if(xml&&rest.starts_with(L"<!--"))token(Comment,until(L"-->",i+4));
        else if((python&&c==L'#')||(sql&&rest.starts_with(L"--"))||(!python&&!xml&&rest.starts_with(L"//")))
            token(Comment,until(L"\n",i));
        else if(!python&&!xml&&rest.starts_with(L"/*"))token(Comment,until(L"*/",i+2));
        else if(c==L'"'||c==L'\''||c==L'\x60'){
            size_t j=i+1;
            while(j<src.size()){
                auto ch=src[j++];
                if(ch==L'\\'&&j<src.size())++j;
                else if(ch==c||(ch==L'\n'&&c!=L'\x60'))break;
            }
            token(String,j);
        }else if(iswdigit(c)){
            size_t j=i+1;
            while(j<src.size()&&(iswalnum(src[j])||src[j]==L'.'||src[j]==L'_'))++j;
            token(Number,j);
        }else if(iswalpha(c)||c==L'_'){
            size_t j=i+1;
            while(j<src.size()&&(iswalnum(src[j])||src[j]==L'_'))++j;
            auto w=src.substr(i,j-i);
            if(xml&&i&&(src[i-1]==L'<'||src[i-1]==L'/'))token(Keyword,j);
            else if(word(keywords,w))token(Keyword,j);
            else if(word(types,w)||(j<src.size()&&(src[j]==L'('||(xml&&src[j]==L'='))))token(Type,j);
            else i=j;
        }else ++i;
    }
    if(anchor<src.size())emit(Plain,src.substr(anchor));
}
}
