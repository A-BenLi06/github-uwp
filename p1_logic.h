#pragma once
#include <string>
#include <string_view>
#include <vector>
#include <algorithm>
namespace p1 {
using V=std::wstring_view;
using W=std::wstring;
inline V trim(V v){
    auto a=v.find_first_not_of(L" \r\t\n");
    return a==V::npos?V():v.substr(a,v.find_last_not_of(L" \r\t\n")-a+1);
}
inline std::vector<W> fields(V input,bool users){
    std::vector<W> out;
    while(!input.empty()){
        auto i=input.find_first_of(users?L", \t\r\n":L"\r\n");
        auto s=trim(input.substr(0,i));
        if(users&&s.starts_with(L"@"))s.remove_prefix(1);
        if(!s.empty()&&std::find(out.begin(),out.end(),s)==out.end())out.emplace_back(s);
        if(i==V::npos)break;
        input.remove_prefix(i+1);
    }
    return out;
}
inline bool repository(V name){
    auto i=name.find('/');
    return i>0&&i!=V::npos&&i+1<name.size()&&name.find('/',i+1)==V::npos&&
        name.substr(0,i)!=L".."&&name.substr(i+1)!=L".."&&name.substr(0,i)!=L"."&&name.substr(i+1)!=L"."&&
        std::all_of(name.begin(),name.end(),[](auto c){return (c>=L'0'&&c<=L'9')||(c>=L'a'&&c<=L'z')||(c>=L'A'&&c<=L'Z')||c==L'-'||c==L'.'||c==L'_'||c==L'/';});
}
inline int number(V& s){
    if(s.empty()||s.front()<L'0'||s.front()>L'9')return -1;
    int n=0;
    while(!s.empty()&&s.front()>=L'0'&&s.front()<=L'9'){
        if(n>100000000)return -1;
        n=n*10+(s.front()-L'0');s.remove_prefix(1);
    }
    return n;
}
struct Line {int n;bool removed;W preview;int hunk;};
inline bool range(const Line& a,const Line& b){
    return a.hunk==b.hunk&&a.removed==b.removed&&a.n<b.n;
}
inline std::vector<Line> lines(V patch){
    int left=0,right=0,hunk=0;
    bool active=false;
    std::vector<Line> result;
    while(!patch.empty()){
        auto nl=patch.find(L'\n');
        auto s=patch.substr(0,nl);
        patch=nl==V::npos?V{}:patch.substr(nl+1);
        if(s.starts_with(L"@@ -")){
            ++hunk;
            active=false;s.remove_prefix(4);
            left=number(s);
            if(s.starts_with(L",")){s.remove_prefix(1);if(number(s)<0)continue;}
            if(!s.starts_with(L" +"))continue;
            s.remove_prefix(2);right=number(s);
            if(s.starts_with(L",")){s.remove_prefix(1);if(number(s)<0)continue;}
            active=left>=0&&right>=0&&s.starts_with(L" @@");
        }else if(active&&!s.empty()){
            wchar_t op=s.front();
            if(op!=L'+'&&op!=L'-'&&op!=L' ')continue;
            int n=op==L'-'?left:right;
            if(n>0)result.push_back({n,op==L'-',W(s.substr(0,120)),hunk});
            if(op!=L'+')++left;
            if(op!=L'-')++right;
        }
    }
    return result;
}
inline bool matches(V filter,V reason,V type){
    if(filter.empty())return true;
    if(filter==L"mention")return reason==L"mention"||reason==L"team_mention";
    if(filter==L"Issue"||filter==L"PullRequest"||filter==L"CheckSuite"||filter==L"Release"||filter==L"Discussion")return filter==type;
    return filter==reason;
}
inline W inbox(V repo,V mode){
    W p=repo.empty()?L"/notifications":L"/repos/"+W(repo)+L"/notifications";
    p+=mode==L"all"||mode==L"participating-all"?L"?all=true":L"?all=false";
    if(mode.starts_with(L"participating"))p+=L"&participating=true";
    return p;
}
}
