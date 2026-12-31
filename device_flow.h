#pragma once
#include <algorithm>
#include <string_view>
namespace device_flow {
enum class State { wait,accepted,denied,expired,failed };
inline State interpret(std::wstring_view error,bool hasToken,int& delay,int serverDelay){
    if(error==L"authorization_pending")return State::wait;
    if(error==L"slow_down"){
        delay=(std::max)(delay+5,serverDelay);
        return State::wait;
    }
    if(error==L"access_denied")return State::denied;
    if(error==L"expired_token")return State::expired;
    return error.empty()&&hasToken?State::accepted:State::failed;
}
inline bool validClient(std::wstring_view id){
    return id.size()>=8&&id.size()<=32&&std::all_of(id.begin(),id.end(),[](wchar_t c){
        return (c>=L'0'&&c<=L'9')||(c>=L'a'&&c<=L'z')||(c>=L'A'&&c<=L'Z')||c==L'_'||c==L'-';
    });
}
}
