#pragma once
#include "p1_logic.h"
namespace p4{
using namespace p1;
inline bool validPath(V path){
    if(path.empty()||path.back()==L'/'||path.size()>4096)return false;
    while(!path.empty()){
        auto i=path.find('/');
        auto part=path.substr(0,i);
        if(part.empty()||part==L"."||part==L".."||part.size()>255||
            std::any_of(part.begin(),part.end(),[](wchar_t c){return c<32||c=='\\';}))return false;
        if(i==V::npos)break;
        path.remove_prefix(i+1);
    }
    return true;
}
inline W fileName(V name){
    W out;
    for(auto c:name){
        if(out.size()>=150)break;
        out+=c<32||V(L"<>:\"/\\|?*").find(c)!=V::npos?L'_':c;
    }
    if(!out.empty()&&out.back()>=0xd800&&out.back()<=0xdbff)out.pop_back();
    while(!out.empty()&&(out.back()==L'.'||out.back()==L' '))out.pop_back();
    return out.empty()?L"download":out;
}
inline W extension(V name){
    auto dot=name.rfind('.');
    if(dot!=V::npos&&dot>0&&name.size()-dot<=16&&dot+1<name.size()&&
        name.substr(dot+1).find_first_not_of(L"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789")==V::npos)
        return W(name.substr(dot));
    return L".bin";
}
inline bool sameRun(V oldSha,V newSha,V attempt,V current){
    return !oldSha.empty()&&oldSha==newSha&&!attempt.empty()&&attempt==current;
}
inline W subject(V message){return W(message.substr(0,message.find_first_of(L"\r\n")));}
}
