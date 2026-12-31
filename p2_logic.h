#pragma once
#include "p1_logic.h"
namespace p2 {
using namespace p1;
inline W host(V raw){
    W s(trim(raw));
    for(auto& c:s)if(c>=L'A'&&c<=L'Z')c+=32;
    if(s.starts_with(L"https://"))s.erase(0,8);
    if(s.ends_with(L"/"))s.pop_back();
    if(s.empty()||s.size()>150||s.find('.')==W::npos||s.back()=='.')return {};
    size_t len=0;
    wchar_t prev=0;
    for(auto c:s){
        if(c=='.'){
            if(!len||prev=='-')return {};
            len=0;
        }else if(++len>63||!((c>='a'&&c<='z')||(c>='0'&&c<='9')||(c=='-'&&len>1)))return {};
        prev=c;
    }
    return prev=='-'?W():s;
}
inline W endpoint(V domain,bool graph){
    if(host(domain)!=domain||domain.empty())return {};
    if(domain==L"github.com"||domain.ends_with(L".ghe.com"))
        return L"https://api."+W(domain)+(graph?L"/graphql":L"");
    return L"https://"+W(domain)+(graph?L"/api/graphql":L"/api/v3");
}
inline bool positive(V n){
    return !n.empty()&&n.size()<=19&&n.front()!=L'0'&&n.find_first_not_of(L"0123456789")==V::npos;
}
struct Target {W kind,repo,arg,ref;};
inline Target parse(V raw,V active){
    auto s=trim(raw);
    if(s.size()>2048)return {};
    if(s.starts_with(L"branch-github://"))s.remove_prefix(16);
    else if(s.starts_with(L"https://"))s.remove_prefix(8);
    else return {};
    s=s.substr(0,s.find_first_of(L"?#"));
    auto slash=s.find('/');
    if(slash==V::npos||s.substr(0,slash)!=active||active.empty())return {};
    s.remove_prefix(slash+1);
    if(s.ends_with(L"/"))s.remove_suffix(1);
    if(s==L"notifications")return {L"inbox"};
    std::vector<W> parts;
    while(!s.empty()){
        auto i=s.find('/');
        auto v=s.substr(0,i);
        if(v.empty()||v==L"."||v==L".."||v.find_first_of(L"\\% \r\n\t:")!=V::npos)return {};
        parts.emplace_back(v);
        if(i==V::npos)break;
        s.remove_prefix(i+1);
    }
    if(parts.empty())return {};
    if(parts.size()==1&&repository(parts[0]+L"/x"))return {L"user",{},parts[0]};
    if(parts.size()<2)return {};
    W repo=parts[0]+L"/"+parts[1];
    if(!repository(repo))return {};
    if(parts.size()==2)return {L"repo",repo};
    auto& type=parts[2];
    if(parts.size()==3){
        if(type==L"releases"||type==L"commits")return {type,repo};
        if(type==L"actions")return {L"runs",repo};
        if(type==L"discussions")return {type,repo};
        if(type==L"issues"||type==L"pulls")return {L"issues",repo,type};
    }
    if(parts.size()==4&&type==L"commit"&&parts[3].size()>=7&&parts[3].size()<=64&&
        parts[3].find_first_not_of(L"0123456789abcdefABCDEF")==W::npos)return {L"commit",repo,parts[3]};
    if(parts.size()==4&&positive(parts[3])){
        if(type==L"issues")return {L"issue",repo,parts[3]};
        if(type==L"pull")return {L"pr",repo,parts[3]};
        if(type==L"discussions"&&parts[3].size()<10)return {L"discussion",repo,parts[3]};
    }
    if(parts.size()==5&&type==L"actions"&&parts[3]==L"runs"&&positive(parts[4]))return {L"run",repo,parts[4]};
    if((type==L"tree"&&parts.size()>=4)||(type==L"blob"&&parts.size()>=5)){
        W path;
        for(size_t i=4;i<parts.size();++i)path+=(i==4?L"":L"/")+parts[i];
        return {type==L"tree"?L"tree":L"file",repo,path,parts[3]};
    }
    return {};
}
}
