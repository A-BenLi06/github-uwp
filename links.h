void openLink(S url){
        auto target=p2::parse(url,api.host);
        S k(target.kind),repo(target.repo),arg(target.arg),ref(target.ref);
        if(k.empty()){
            if(history.empty())go(tabs[3]);
            failure(L"链接不受支持或服务器不匹配。当前站点为 "+api.host);
            return;
        }
        if(k==L"inbox"){history.clear();go(tabs[1]);return;}
        if(history.empty())history.push_back(tabs[0]);
        if(k==L"issues"){
            bool pr=arg==L"pulls";
            go({k,pr?L"拉取请求":L"议题",repo,L"repo:"+repo+(pr?L" is:pr is:open":L" is:issue is:open"),L"issues"});
        }else{
            S title=k==L"commit"?S(L"提交详情"):k==L"commits"?S(L"提交历史"):k==L"releases"?S(L"发布版本"):k==L"user"?arg:k==L"runs"?S(L"Actions"):k==L"discussions"?S(L"讨论"):
                arg.empty()?repo:(k==L"tree"||k==L"file")?tail(arg):L"#"+arg;
            go({k,title,repo,arg,ref});
        }
    }
    fire_and_forget pasteLink(){
        if(modal)co_return;
        modal=true;
        try{
            ContentDialog d;
            auto field=input(L"输入或粘贴链接");
            field.PlaceholderText(api.web()+L"/owner/repo");
            field.IsSpellCheckEnabled(false);field.IsTextPredictionEnabled(false);
            d.Title(box_value(L"打开 "+api.host));d.Content(field);
            d.PrimaryButtonText(L"打开");d.SecondaryButtonText(L"取消");
            if(co_await d.ShowAsync()==ContentDialogResult::Primary)openLink(field.Text());
        }catch(hresult_error const& e){failure(e.message());}
        modal=false;
    }
    void OnLaunched(Windows::ApplicationModel::Activation::LaunchActivatedEventArgs const&){
        ensureWindow();
        if(history.empty())go(tabs[0]);
    }
    void OnActivated(Windows::ApplicationModel::Activation::IActivatedEventArgs const& args){
        using namespace Windows::ApplicationModel::Activation;
        ensureWindow();
        if(modal)return;
        try{
            if(args.Kind()==ActivationKind::Protocol)
                openLink(args.as<ProtocolActivatedEventArgs>().Uri().RawUri());
            else if(args.Kind()==ActivationKind::ToastNotification&&!api.login.empty()&&
                args.as<ToastNotificationActivatedEventArgs>().Argument()==offline::bucket(api.login)){
                history.clear();go(tabs[1]);
            }
        }catch(hresult_error const&){if(history.empty())go(tabs[3]);failure(L"无法处理此链接。");}
        if(history.empty())go(tabs[0]);
    }
