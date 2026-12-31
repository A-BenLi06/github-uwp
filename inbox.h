static constexpr wchar_t syncTask[]=L"Branch.Notifications.v1";
    bool syncing=false;
    bool registered(){
        using namespace Windows::ApplicationModel::Background;
        for(auto pair:BackgroundTaskRegistration::AllTasks())if(pair.Value().Name()==syncTask)return true;
        return false;
    }
    void stopSync(){
        using namespace Windows::ApplicationModel::Background;
        saveSetting(L"syncAccount",L"");
        for(auto pair:BackgroundTaskRegistration::AllTasks()){
            if(pair.Value().Name()==syncTask){pair.Value().Unregister(true);break;}
        }
    }
    bool syncAllowed(S name){
        return !api.offlineOnly&&!name.empty()&&api.login==name&&setting(L"syncAccount")==name&&setting(L"active")==name;
    }
    fire_and_forget toggleSync(){
        using namespace Windows::ApplicationModel::Background;
        if(modal)co_return;
        modal=true;
        int id=generation;
        auto accountName=api.login;
        try{
            if(setting(L"syncAccount")==accountName&&registered()){
                stopSync();render();
            }else{
                auto access=co_await BackgroundExecutionManager::RequestAccessAsync();
                if(id==generation&&accountName==api.login){
                    if(access!=BackgroundAccessStatus::AlwaysAllowed&&access!=BackgroundAccessStatus::AllowedSubjectToSystemPolicy)
                        throw hresult_error(E_ACCESSDENIED,L"Windows 未允许后台活动，请检查系统后台应用设置。");
                    if(!registered()){
                        BackgroundTaskBuilder task;
                        task.Name(syncTask);
                        task.SetTrigger(TimeTrigger(15,false));
                        task.AddCondition(SystemCondition(SystemConditionType::InternetAvailable));
                        task.Register();
                    }
                    saveSetting(L"syncAccount",accountName);
                    render();
                }
            }
        }catch(hresult_error const& e){if(id==generation)failure(e.message());}
        modal=false;
    }
    IAsyncAction syncUnread(S name,bool background){
        if(syncing||name.empty()||api.offlineOnly||api.login!=name)co_return;
        syncing=true;
        try{
            auto bucket=offline::bucket(name);
            int total=0,fresh=0;
            S previous=setting(L"seen-"+name),seen=L"|";
            auto canceled=co_await get_cancellation_token();
            for(int page=1;page<=5;++page){
                if(canceled()||api.offlineOnly||api.login!=name||(background&&!syncAllowed(name)))break;
                auto path=L"/notifications?all=false&per_page=20&page="+to_hstring(page);
                auto data=co_await api.request(path);
                if(canceled()||api.offlineOnly||api.login!=name||(background&&!syncAllowed(name))||bucket!=offline::bucket(name))break;
                auto items=A::Parse(data);
                auto count=items.Size();
                for(auto value:items){
                    auto item=value.GetObject();
                    S stamp=S(std::wstring_view(offline::filename(str(item,L"id")+L":"+str(item,L"updated_at"))).substr(0,24))+L"|";
                    if(!previous.empty()&&std::wstring_view(previous).find(L"|"+stamp)==std::wstring_view::npos)++fresh;
                    seen=seen+stamp;
                }
                if(data.size()>600000)throw hresult_error(E_FAIL,L"通知内容超过缓存上限。");
                auto route=tabs[1];route.page=page;
                co_await offline::write(bucket,path,data,route);
                total+=count;
                if(count<20||page==5){
                    auto at=Windows::Globalization::DateTimeFormatting::DateTimeFormatter(L"shortdate shorttime").Format(winrt::clock::now());
                    if(name==api.login&&!canceled()&&!api.offlineOnly&&bucket==offline::bucket(name)&&(!background||syncAllowed(name))){
                        saveSetting(L"lastSync-"+name,at+L" · 未读 "+to_hstring(total)+(total==100?L"+":L""));
                        publishUnread(name,total,seen,setting(L"seen-"+name)==previous?fresh:0);
                    }
                    break;
                }
            }
        }catch(...){syncing=false;throw;}
        syncing=false;
    }
    void OnBackgroundActivated(Windows::ApplicationModel::Activation::BackgroundActivatedEventArgs const& args){
        auto instance=args.TaskInstance();
        if(instance.Task().Name()!=syncTask)return;
        backgroundSync(instance,instance.GetDeferral());
    }
    fire_and_forget backgroundSync(Windows::ApplicationModel::Background::IBackgroundTaskInstance instance,
                                   Windows::ApplicationModel::Background::BackgroundTaskDeferral deferral){
        auto name=api.login;
        try{
            if(syncAllowed(name)&&!syncing){
                auto work=syncUnread(name,true);
                auto token=instance.Canceled([work](auto&&,auto&&){work.Cancel();});
                try{co_await work;}catch(hresult_canceled const&){}catch(hresult_error const&){
                    if(syncAllowed(name))saveSetting(L"lastSync-"+name,L"后台同步失败，请检查网络和通知权限。");
                }
                instance.Canceled(token);
            }
        }catch(...){}
        try{deferral.Complete();}catch(hresult_error const&){}
    }
    fire_and_forget syncNow(){
        if(syncing||modal)co_return;
        if(api.offlineOnly){go({L"library",L"离线阅读"});co_return;}
        int id=generation;
        loading.IsIndeterminate(true);
        try{
            co_await syncUnread(api.login,false);
            if(id==generation)render();
        }catch(hresult_error const& e){if(id==generation){loading.IsIndeterminate(false);failure(e.message());}}
    }
    S inboxControls(Route r){
        if(!r.repo.empty()&&!p1::repository(r.repo))throw hresult_invalid_argument();
        auto path=p1::inbox(r.repo,r.arg);
        if(r.kind==L"inbox"){
            row(L"已保存的通知",L"本机 · 当前账号",link({L"savedInbox",L"已保存的通知"}),Symbol::Favorite);
            auto options=r;options.kind=L"filters";options.title=L"通知筛选与同步";
            S desc=r.arg==L"all"?L"全部":r.arg==L"participating"?L"我参与的未读":r.arg==L"participating-all"?L"我参与的全部":L"未读";
            if(!r.repo.empty())desc=desc+L" · "+r.repo;
            if(!r.extra.empty())desc=desc+L" · "+r.extra;
            row(L"筛选与同步",desc,link(options),Symbol::Filter);
            if(r.extra.empty()&&!std::wstring_view(r.arg).starts_with(L"participating"))
                command(r.repo.empty()?S(L"所有仓库通知标为已读"):r.repo+L" 全部标为已读",S(path.substr(0,path.find('?'))),L"PUT",L"",L"{}",Symbol::Accept);
            return S(path);
        }
        auto filters=stack();filters.Margin({20,8,20,4});
        auto mode=choices({L"未读",L"全部",L"我参与的未读",L"我参与的全部"},
            r.arg==L"all"?1:r.arg==L"participating"?2:r.arg==L"participating-all"?3:0);
        std::vector<S> codes={L"",L"mention",L"review_requested",L"assign",L"author",L"comment",L"ci_activity",L"Issue",L"PullRequest",L"CheckSuite",L"Release",L"Discussion"};
        auto index=std::find(codes.begin(),codes.end(),r.extra)-codes.begin();
        auto kind=choices({L"全部原因和类型",L"提到我或团队",L"需要我审查",L"分配给我",L"我创建的",L"我评论过",L"持续集成",L"议题",L"拉取请求",L"检查",L"发布",L"讨论"},(int)index);
        auto repo=input(L"仓库 · 留空表示所有仓库",r.repo);
        repo.PlaceholderText(L"owner/repository");
        append(filters,mode);append(filters,kind);append(filters,repo);
        auto hint=label(L"");
        append(filters,button(L"应用筛选",[this,mode,kind,repo,codes,hint]{
            auto raw=repo.Text();S name(p1::trim(raw));
            if(!name.empty()&&!p1::repository(name)){hint.Text(L"请使用 owner/repository 格式。");return;}
            if(mode.SelectedIndex()<0||kind.SelectedIndex()<0)return;
            S states[]={L"",L"all",L"participating",L"participating-all"};
            if(history.size()>1)history.pop_back();
            history.back()={L"inbox",L"通知",name,states[mode.SelectedIndex()],codes[kind.SelectedIndex()]};
            render();
        }));
        append(filters,hint);add(filters);
        note(L"按原因或类型筛选时，联网每次最多查找 100 条。",13);
        auto last=setting(L"lastSync-"+api.login);
        row(L"立即同步未读",last.empty()?L"最多保存最近 100 条":last,[this]{syncNow();},Symbol::Refresh);
        bool enabled=setting(L"syncAccount")==api.login&&registered();
        row(enabled?L"关闭后台同步":L"开启后台同步",L"仅当前账号 · 系统约每 15 分钟调度",[this]{toggleSync();},Symbol::Clock);
        alertOptions();
        return L"";
    }
