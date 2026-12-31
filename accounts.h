void resetHome(){
        history.clear();
        go(tabs[0]);
    }
    void accounts(){
        note(L"账号管理",22,true);
        for(auto name:api.accounts()){
            bool active=name==api.login;
            row(name,(active?S(L"当前账号 · "):S(L"切换账号 · "))+
                (setting(L"method-"+name)==L"OAuth"?L"OAuth":L"PAT"),[this,name]{
                if(modal)return;
                try{api.activate(name);resetHome();}catch(hresult_error const& e){note(e.message());}
            },active?Symbol::Accept:Symbol::Contact);
            row(L"移除 "+name,L"清除该账号的本地凭据、草稿、已保存通知和离线内容",[this,name]{forget(name);},Symbol::Remove);
        }
        if(!api.login.empty()){
            row(L"切换到访客",L"已保存的账号仍可切换回来",[this]{
                if(modal)return;
                try{api.activate(L"");resetHome();}catch(hresult_error const& e){note(e.message());}
            },Symbol::LeaveChat);
        }
        row(L"添加或重新授权账号",L"OAuth 或个人访问令牌",link({L"login",L"登录 GitHub"}),Symbol::Add);
    }
    fire_and_forget forget(S name){
        if(modal)co_return;
        modal=true;
        try{
            ContentDialog d;
            d.Title(box_value(L"移除 "+name+L"？"));
            d.Content(box_value(L"将删除此设备上的凭据、草稿、已保存通知和离线副本。若要撤销授权，请在 GitHub 设置中操作。"));
            d.PrimaryButtonText(L"移除");d.SecondaryButtonText(L"取消");
            if(co_await d.ShowAsync()==ContentDialogResult::Primary){
                PasswordVault v;
                if(setting(L"syncAccount")==name)stopSync();
                for(S key:{L"lastSync-",L"tile-",L"toast-",L"seen-"})saveSetting(key+name,L"");
                v.Remove(v.Retrieve(L"Branch.GitHub",name));
                if(name==api.login)api.activate(L"");
                saveSetting(L"method-"+name,L"");
                history.clear();go({L"accounts",L"账号管理"});
                auto personal=co_await offline::folder(personalBucket(name));
                co_await personal.DeleteAsync(Windows::Storage::StorageDeleteOption::PermanentDelete);
                co_await offline::clear(name);
            }
        }catch(hresult_error const& e){note(e.message());}
        modal=false;
    }
    #include "login.h"
    IAsyncAction connect(S token,S method,int id,S server){
        auto data=co_await api.request(L"/user",L"GET",L"",token,server);
        if(id!=generation)co_return;
        S name=str(J::Parse(data),L"login");
        if(name.empty()||name.size()>64||!p1::repository(name+L"/x"))throw hresult_error(E_FAIL,L"无法确认当前用户。");
        if(server!=L"github.com")name=name+L"@"+server;
        // Credentials may have narrower permissions than the previous grant.
        co_await offline::clear(name);
        if(id!=generation)co_return;
        PasswordVault().Add(PasswordCredential(L"Branch.GitHub",name,token));
        saveSetting(L"method-"+name,method);
        api.activate(name);
        resetHome();
    }
    fire_and_forget patLogin(PasswordBox field,TextBlock status,S server){
        if(modal)co_return;
        modal=true;
        field.IsEnabled(false);
        status.Text(L"正在验证令牌…");
        try{
            co_await connect(field.Password(),L"PAT",generation,server);
            field.Password(L"");
        }catch(hresult_error const& e){
            status.Text(std::wstring_view(e.message()).starts_with(L"GitHub 401")?
                S(L"令牌无效或已过期。请确认令牌属于 "+server+L"。"):e.message());
        }
        field.IsEnabled(true);
        modal=false;
    }
    void cancelDevice(){
        if(history.size()>1)history.pop_back();
        else history.back()={L"login",L"登录 GitHub"};
        render();
    }
    fire_and_forget device(Route r,int id){
        auto panel=loginPanel(L"在浏览器中授权",r.repo);
        auto status=label(L"正在获取一次性授权码…");
        auto steps=stack();
        auto retry=loginPrimary(L"重新获取授权码",[this]{render();});
        retry.Visibility(Visibility::Collapsed);
        append(panel,steps);append(panel,status);append(panel,retry);
        append(panel,loginLink(L"返回登录设置",[this]{cancelDevice();}));
        auto failed=[steps,retry,status](S message){
            steps.Visibility(Visibility::Collapsed);
            status.Text(message);
            retry.Visibility(Visibility::Visible);
        };
        try{
            auto scope=r.extra+L" notifications read:org user:follow";
            auto body=json({{L"client_id",r.arg},{L"scope",scope}});
            auto grant=co_await api.oauth(L"device/code",body,r.repo);
            if(id!=generation)co_return;
            S deviceCode=str(grant,L"device_code"),code=str(grant,L"user_code");
            if(deviceCode.empty()||code.empty()){
                failed(L"无法获取授权码，请确认 Client ID 并启用 Device Flow。 "+str(grant,L"error"));co_return;
            }
            int interval=(std::max)(5,num(grant,L"interval"));
            int ttl=num(grant,L"expires_in");
            auto deadline=winrt::clock::now()+std::chrono::seconds(ttl);
            auto display=label(code,30,true);display.IsTextSelectionEnabled(true);
            display.TextAlignment(TextAlignment::Center);display.Margin({0,0,0,14});
            append(steps,display);
            append(steps,label(L"在 "+r.repo+L"/login/device 输入上方代码，核对权限后返回 Branch。"));
            append(steps,label(L"授权码约 "+to_hstring((ttl+59)/60)+L" 分钟内有效，请勿分享。",13));
            append(steps,loginPrimary(L"打开验证页面",[r]{launchSite(r.repo,L"/login/device");}));
            status.Text(L"等待授权完成…");
            auto exchange=json({{L"client_id",r.arg},{L"device_code",deviceCode},
                {L"grant_type",L"urn:ietf:params:oauth:grant-type:device_code"}});
            apartment_context ui;
            while(id==generation){
                co_await resume_after(std::chrono::seconds(interval));
                co_await ui;
                if(id!=generation)co_return;
                if(winrt::clock::now()>=deadline)break;
                auto result=co_await api.oauth(L"oauth/access_token",exchange,r.repo);
                if(id!=generation)co_return;
                auto error=str(result,L"error");
                auto token=str(result,L"access_token");
                auto state=device_flow::interpret(error,!token.empty(),interval,num(result,L"interval"));
                using device_flow::State;
                if(state==State::wait)continue;
                if(state==State::expired)break;
                if(state!=State::accepted){
                    failed(state==State::denied?S(L"你已拒绝授权。"):L"授权未完成 · "+error);
                    co_return;
                }
                status.Text(L"正在确认账号…");
                co_await connect(token,L"OAuth",id,r.repo);
                co_return;
            }
            failed(L"授权码已过期。");
        }catch(hresult_error const& e){failed(L"授权失败 · "+e.message());}
    }
    fire_and_forget library(int id){
        note(api.login.empty()?S(L"访客的离线阅读"):api.login+L" 的离线阅读",20,true);
        row(api.offlineOnly?L"恢复联网":L"仅使用离线内容",L"离线时不发送写入请求",[this]{
            api.useOffline(!api.offlineOnly);render();
        },Symbol::World);
        row(L"清空本账号缓存",L"仅删除已保存的页面",[this]{clearPages();},Symbol::Delete);
        try{
            auto entries=co_await offline::recent(offline::bucket(api.login));
            if(id!=generation)co_return;
            if(!entries.Size())note(L"暂无离线内容。联网访问过的页面会自动保存。");
            for(auto v:entries){
                auto e=v.GetObject();
                Route r{str(e,L"kind"),str(e,L"title"),str(e,L"repo"),str(e,L"arg"),str(e,L"extra"),num(e,L"page")};
                row(r.title,r.repo+L"  "+str(e,L"at"),link(r),Symbol::Document);
            }
        }catch(hresult_error const& e){if(id==generation)note(e.message());}
    }
    fire_and_forget clearPages(){
        if(modal)co_return;
        modal=true;
        try{
            ContentDialog dlg;
            dlg.Title(box_value(L"清除当前账号的离线内容？"));
            dlg.PrimaryButtonText(L"清除");dlg.SecondaryButtonText(L"取消");
            if(co_await dlg.ShowAsync()==ContentDialogResult::Primary){
                co_await offline::clear(api.login);render();
            }
        }catch(hresult_error const& e){note(e.message());}
        modal=false;
    }
