#pragma once
using namespace winrt;
using namespace Windows::Foundation;
using namespace Windows::Data::Json;
using namespace Windows::Web::Http;
using namespace Windows::Security::Credentials;
using namespace Windows::Security::Cryptography;
using namespace Windows::UI::Xaml;
using namespace Windows::UI::Xaml::Controls;
using namespace Windows::UI::Xaml::Media;
using namespace Windows::UI::Core;
using S = hstring;
using J = JsonObject;
using A = JsonArray;
using Action = std::function<void()>;

bool has(J const& j,S const& k,JsonValueType type) {
    return j.HasKey(k)&&j.GetNamedValue(k).ValueType()==type;
}
S str(J const& j, S const& k) { return has(j,k,JsonValueType::String)?j.GetNamedString(k):S(); }
int num(J const& j, S const& k) { return has(j,k,JsonValueType::Number)?(int)j.GetNamedNumber(k):0; }
J obj(J const& j, S const& k) { return has(j,k,JsonValueType::Object)?j.GetNamedObject(k):J{}; }
S esc(S const& value) { return Uri::EscapeComponent(value); }
S pathEncode(S path) {
    S result;
    std::wstring_view rest(path);
    while(rest.find('/')!=rest.npos){
        auto pos=rest.find('/');
        result=result+esc(S(rest.substr(0,pos)))+L"/";
        rest.remove_prefix(pos+1);
    }
    return result+esc(S(rest));
}
S tail(S const& s) { return S(std::wstring_view(s).substr(std::wstring_view(s).rfind('/')+1)); }
S date(J j) { return S(std::wstring_view(str(j,L"updated_at")).substr(0,10)); }
J json(std::initializer_list<std::pair<S,S>> fields) {
    J j;
    for(auto& [key,val]:fields) j.SetNamedValue(key,JsonValue::CreateStringValue(val));
    return j;
}
#include "offline.h"
#include "p2_logic.h"
#include <winrt/Windows.UI.Notifications.h>
#include <winrt/Windows.Data.Xml.Dom.h>
void clearAlerts(){
    using namespace Windows::UI::Notifications;
    try{TileUpdateManager::CreateTileUpdaterForApplication().Clear();}catch(hresult_error const&){}
    try{BadgeUpdateManager::CreateBadgeUpdaterForApplication().Clear();}catch(hresult_error const&){}
    try{ToastNotificationManager::History().Clear();}catch(hresult_error const&){}
}
struct Api {
    S token, login, host=L"github.com";
    S user() const {return S(std::wstring_view(login).substr(0,std::wstring_view(login).find('@')));}
    S rest() const {return S(p2::endpoint(host,false));}
    S web() const {return L"https://"+host;}
    bool offlineOnly=setting(L"offlineOnly")==L"yes";
    void useOffline(bool enabled){
        saveSetting(L"offlineOnly",enabled?L"yes":L"no");
        offlineOnly=enabled;
    }
    HttpClient client{nullptr};
    Api(){
        Filters::HttpBaseProtocolFilter filter;
        filter.AllowAutoRedirect(false);
        filter.CacheControl().ReadBehavior(Filters::HttpCacheReadBehavior::MostRecent);
        filter.CacheControl().WriteBehavior(Filters::HttpCacheWriteBehavior::NoCache);
        client=HttpClient(filter);
        try {
            auto name=setting(L"active");
            if(name.empty())name=PasswordVault().FindAllByResource(L"Branch.GitHub").GetAt(0).UserName();
            if(name!=L"-")activate(name);
        } catch(hresult_error const&) {}
    }
    std::vector<S> accounts(){
        std::vector<S> names;
        try{for(auto cred:PasswordVault().FindAllByResource(L"Branch.GitHub"))names.push_back(cred.UserName());}
        catch(hresult_error const&){}
        return names;
    }
    void activate(S name){
        S secret;
        if(!name.empty()){
            auto cred=PasswordVault().Retrieve(L"Branch.GitHub",name);
            cred.RetrievePassword();
            secret=cred.Password();
            if(secret.empty())throw hresult_error(E_FAIL,L"无法读取凭据，请重新登录。");
        }
        auto key=std::wstring_view(name);
        auto pos=key.find('@');
        S domain=pos==key.npos?S(L"github.com"):S(key.substr(pos+1));
        if(domain.empty()||p2::host(domain)!=domain)throw hresult_invalid_argument();
        if(setting(L"active")!=name)clearAlerts();
        saveSetting(L"active",name.empty()?S(L"-"):name);
        host=domain;
        token=secret;
        login=name;
    }
    IAsyncOperation<J> oauth(S endpoint,J body,S server){
        if(server.empty()||p2::host(server)!=server)throw hresult_invalid_argument();
        HttpRequestMessage req(HttpMethod::Post(),Uri(L"https://"+server+L"/login/"+endpoint));
        req.Headers().UserAgent().ParseAdd(L"Branch-UWP/1.7");
        req.Headers().Accept().ParseAdd(L"application/json");
        auto form=single_threaded_map<S,S>();
        for(auto pair:body)form.Insert(pair.Key(),pair.Value().GetString());
        req.Content(HttpFormUrlEncodedContent(form));
        auto response=co_await client.SendRequestAsync(req);
        S text=co_await response.Content().ReadAsStringAsync();
        J result;
        if(!J::TryParse(text,result)||(!response.IsSuccessStatusCode()&&!result.HasKey(L"error")))
            throw hresult_error(E_FAIL,L"GitHub 授权服务不可用，请检查 Client ID 和网络。");
        co_return result;
    }
    IAsyncOperation<S> getPage(S path,Route route,TextBlock notice){
        S name=offline::bucket(login);
        S data;
        bool fromCache=offlineOnly;
        if(!fromCache){
            try{data=co_await request(path);}
            catch(hresult_error const& e){
                if(e.code()==E_ACCESSDENIED)throw;
                fromCache=true;
            }
        }
        if(fromCache){
            J item;
            try{item=co_await offline::read(name,path);}
            catch(hresult_error const&){throw hresult_error(E_FAIL,L"此页没有可用的离线副本，请联网后刷新。");}
            notice.Text(L"离线副本 · "+str(item,L"at"));
            notice.Visibility(Visibility::Visible);
            co_return str(item,L"data");
        }
        try{co_await offline::write(name,path,data,route);}
        catch(hresult_error const&){notice.Text(L"未能保存离线副本");notice.Visibility(Visibility::Visible);}
        co_return data;
    }
    IAsyncOperation<S> request(S path,S method=L"GET",S payload=L"",S candidate=L"",S server=L""){
        if(!server.empty()&&candidate.empty())throw hresult_invalid_argument();
        S base(p2::endpoint(server.empty()?host:server,path.empty()));
        if(base.empty()||(!path.empty()&&path[0]!=L'/'))throw hresult_invalid_argument();
        HttpRequestMessage req(HttpMethod(method),Uri(base+path));
        auto headers=req.Headers();
        headers.UserAgent().ParseAdd(L"Branch-UWP/1.7");
        headers.Accept().ParseAdd(path.empty()?L"application/json":L"application/vnd.github+json");
        S auth=candidate.empty()?token:candidate;
        if(!auth.empty()) headers.Authorization(Headers::HttpCredentialsHeaderValue(L"Bearer",auth));
        if(!payload.empty()) req.Content(HttpStringContent(payload,Windows::Storage::Streams::UnicodeEncoding::Utf8,L"application/json"));
        auto res=co_await client.SendRequestAsync(req);
        S content=co_await res.Content().ReadAsStringAsync();
        if(!res.IsSuccessStatusCode()){
            J error;
            S msg=J::TryParse(content,error)?str(error,L"message"):res.ReasonPhrase();
            throw hresult_error(E_ACCESSDENIED,L"GitHub "+to_hstring((int)res.StatusCode())+L" · "+msg);
        }
        co_return content;
    }
};
