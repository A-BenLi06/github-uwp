StackPanel loginPanel(S title,S subtitle,bool welcome=false){
        auto panel=stack();
        panel.MaxWidth(440);
        panel.Margin({22,wide?58.:26.,22,24});
        if(welcome){
            Border tile;
            tile.Width(56);tile.Height(56);
            tile.Background(SolidColorBrush(Windows::UI::Color{255,22,75,65}));
            Image logo;
            logo.Source(Imaging::BitmapImage(Uri(L"ms-appx:///Assets/Icon.png")));
            logo.Width(44);logo.Height(44);tile.Child(logo);
            tile.HorizontalAlignment(HorizontalAlignment::Center);
            tile.Margin({0,0,0,16});append(panel,tile);
        }
        auto heading=label(title,26,true),detail=label(subtitle,15);
        detail.Opacity(.8);detail.Margin({0,6,0,22});
        if(welcome){
            heading.TextAlignment(TextAlignment::Center);
            detail.TextAlignment(TextAlignment::Center);
        }
        append(panel,heading);append(panel,detail);
        add(panel);
        return panel;
    }
    Button loginPrimary(S text,Action click){
        auto b=button(text,click);
        try{
            auto templateButton=Markup::XamlReader::Load(LR"(<Button xmlns="http://schemas.microsoft.com/winfx/2006/xaml/presentation" Style="{StaticResource AccentButtonStyle}"/>)").as<Button>();
            b.Style(templateButton.Style());
        }catch(hresult_error const&){}
        b.MinHeight(44);b.Margin({0,14,0,6});
        b.HorizontalAlignment(HorizontalAlignment::Stretch);
        return b;
    }
    Button loginLink(S text,Action click){
        auto b=button(text,click,true);
        b.HorizontalAlignment(HorizontalAlignment::Center);
        b.MinHeight(44);b.Padding({8,4,8,4});
        return b;
    }
    void loginOption(StackPanel panel,Symbol symbol,S title,S detail,Route route){
        auto b=button(title,link(route));
        b.HorizontalAlignment(HorizontalAlignment::Stretch);
        b.HorizontalContentAlignment(HorizontalAlignment::Stretch);
        b.Padding({16,14,14,14});b.Margin({0,0,0,10});
        Grid g;
        SymbolIcon icon(symbol),arrow(Symbol::Forward);
        icon.HorizontalAlignment(HorizontalAlignment::Left);
        arrow.HorizontalAlignment(HorizontalAlignment::Right);arrow.Opacity(.65);
        auto lines=stack();lines.Margin({38,0,30,0});
        append(lines,label(title,16,true));
        auto text=label(detail,13);text.Margin({0,3,0,0});text.Opacity(.8);append(lines,text);
        append(g,icon);append(g,lines);append(g,arrow);b.Content(g);
        Automation::AutomationProperties::SetName(b,title+L"。"+detail);
        append(panel,b);
    }
    void account(S server=L"github.com"){
        bool publicSite=server==L"github.com";
        bool guest=api.login.empty();
        auto panel=loginPanel(publicSite?L"登录 GitHub":L"登录企业账号",
            !publicSite?server:api.offlineOnly?S(L"登录需要网络连接。"):S(L"同步仓库、议题和通知"),true);
        if(!api.offlineOnly){
            auto saved=setting(publicSite?S(L"clientId"):L"clientId-"+server);
            loginOption(panel,Symbol::Permissions,L"设备授权登录",
                device_flow::validClient(saved)?L"OAuth · 在浏览器中确认授权":L"OAuth · 需要应用的 Client ID",
                {L"oauth",L"设备授权",server});
            loginOption(panel,Symbol::Contact,L"个人访问令牌登录",
                L"PAT · 使用已有令牌或创建令牌",{L"pat",L"令牌登录",server});
            if(publicSite)append(panel,loginLink(L"使用 GitHub Enterprise 登录",link({L"enterprise",L"企业登录"})));
        }else append(panel,loginPrimary(L"恢复联网",[this]{api.useOffline(false);render();}));
        if(guest&&publicSite){
            if(!api.accounts().empty())append(panel,loginLink(L"切换已保存的账号",link({L"accounts",L"账号管理"})));
            if(history.back().kind==L"me"||api.offlineOnly)
                append(panel,loginLink(L"离线阅读",link({L"library",L"离线阅读"})));
        }
    }
    void enterprise(){
        auto panel=loginPanel(L"GitHub Enterprise",L"输入公司或组织提供的 HTTPS 域名。");
        auto field=input(L"服务器域名");field.PlaceholderText(L"github.example.com");
        field.IsSpellCheckEnabled(false);field.IsTextPredictionEnabled(false);
        append(panel,field);
        auto help=label(L"支持 Enterprise Server 和 *.ghe.com。",13);help.Opacity(.78);append(panel,help);
        auto hint=label(L"");
        auto next=loginSubmit(field,L"下一步",[this,field,hint]{
            S server(p2::host(field.Text()));
            if(server.empty()){hint.Text(L"请输入完整域名，不含端口和路径。");return;}
            go({L"login",L"选择登录方式",server});
        });
        append(panel,next);append(panel,hint);
    }
    Button loginSubmit(UIElement field,S title,Action click){
        auto action=std::make_shared<Action>(click);
        auto b=loginPrimary(title,[action]{(*action)();});
        field.KeyDown([weak=make_weak(b),invoke=std::weak_ptr<Action>(action)](auto&&,Input::KeyRoutedEventArgs e){
            if(e.Key()!=Windows::System::VirtualKey::Enter)return;
            auto target=weak.get();
            if(!target||!target.IsEnabled())return;
            if(auto fn=invoke.lock()){e.Handled(true);(*fn)();}
        });
        return b;
    }
    void patPage(S server){
        auto panel=loginPanel(L"个人访问令牌",L"登录到 "+server);
        PasswordBox field;field.Header(box_value(L"访问令牌（PAT）"));
        field.PlaceholderText(L"粘贴你的令牌");field.MinHeight(42);
        append(panel,field);
        auto help=label(L"验证成功后，令牌将保存在 Windows 凭据保管库。",13);
        help.Opacity(.78);help.Margin({0,8,0,2});append(panel,help);
        auto status=label(L"");
        auto submit=loginSubmit(field,L"登录",[this,field,status,server]{patLogin(field,status,server);});
        submit.IsEnabled(false);
        field.PasswordChanged([weak=make_weak(submit),status](auto const& sender,auto&&){
            if(auto b=weak.get())b.IsEnabled(!sender.template as<PasswordBox>().Password().empty());
            status.Text(L"");
        });
        append(panel,submit);append(panel,status);
        append(panel,loginLink(L"在 GitHub 创建令牌",[server]{launchSite(server,L"/settings/tokens");}));
    }
    void oauthPage(Route r){
        S server=r.repo;
        S key=server==L"github.com"?S(L"clientId"):L"clientId-"+server;
        auto panel=loginPanel(L"设备授权登录",L"登录到 "+server);
        auto client=input(L"OAuth Client ID",setting(key));
        client.PlaceholderText(L"输入公开的 Client ID");client.MinHeight(42);
        client.IsSpellCheckEnabled(false);client.IsTextPredictionEnabled(false);
        append(panel,client);
        auto help=label(L"获取授权码时会保存 Client ID。请勿输入 Client Secret。",13);
        help.Opacity(.8);append(panel,help);
        auto options=stack();options.Visibility(Visibility::Collapsed);
        CheckBox privateRepos;privateRepos.Content(box_value(L"私有仓库（完整 repo 权限）"));
        privateRepos.IsChecked(std::wstring_view(r.extra).starts_with(L"repo"));
        auto projects=choices({L"不申请",L"只读",L"读写"},std::wstring_view(r.extra).ends_with(L" read:project")?1:
            std::wstring_view(r.extra).ends_with(L" project")?2:0);
        projects.Header(box_value(L"GitHub Projects"));
        append(options,privateRepos);append(options,projects);
        auto summary=label(L"",13);summary.Opacity(.8);
        auto update=[p=make_weak(privateRepos),q=make_weak(projects),summary](auto&&,auto&&){
            auto repo=p.get();auto project=q.get();
            if(repo&&project)summary.Text((repo.IsChecked().Value()?S(L"公开及私有仓库读写"):S(L"公开仓库读写"))+
                L"、通知、组织只读和关注"+(project.SelectedIndex()==1?L"、项目只读":project.SelectedIndex()==2?L"、项目读写":L""));
        };
        update(0,0);privateRepos.Click(update);projects.SelectionChanged(update);
        auto toggle=button(L"更改权限",[options]{
            options.Visibility(options.Visibility()==Visibility::Visible?Visibility::Collapsed:Visibility::Visible);
        },true);
        toggle.Click([options](auto const& sender,auto&&){
            sender.template as<Button>().Content(box_value(options.Visibility()==Visibility::Visible?L"收起权限":L"更改权限"));
        });
        Grid top;top.Margin({0,14,0,0});
        auto caption=label(L"访问权限",15,true);caption.VerticalAlignment(VerticalAlignment::Center);
        toggle.HorizontalAlignment(HorizontalAlignment::Right);append(top,caption);append(top,toggle);
        append(panel,top);append(panel,summary);append(panel,options);
        auto status=label(L"");
        auto submit=loginSubmit(client,L"获取授权码",[this,client,status,key,server,privateRepos,projects]{
            S clientId(p1::trim(client.Text()));
            if(!device_flow::validClient(clientId)){status.Text(L"请检查 Client ID 格式。");return;}
            try{
                saveSetting(key,clientId);
                S scope=privateRepos.IsChecked().Value()?L"repo":L"public_repo";
                if(projects.SelectedIndex()==1)scope=scope+L" read:project";
                if(projects.SelectedIndex()==2)scope=scope+L" project";
                history.back().extra=scope;
                go({L"device",L"设备授权",server,clientId,scope});
            }catch(hresult_error const& e){status.Text(e.message());}
        });
        submit.IsEnabled(!client.Text().empty());
        client.TextChanged([weak=make_weak(submit),status](auto const& sender,auto&&){
            if(auto b=weak.get())b.IsEnabled(!p1::trim(sender.template as<TextBox>().Text()).empty());
            status.Text(L"");
        });
        append(panel,submit);append(panel,status);
        auto guide=stack();guide.Visibility(Visibility::Collapsed);
        append(panel,loginLink(L"如何获取 Client ID？",[guide]{
            guide.Visibility(guide.Visibility()==Visibility::Visible?Visibility::Collapsed:Visibility::Visible);
        }));
        append(guide,label(L"1. 在 "+server+L" 的开发者设置中创建或选择自己的 OAuth App。\n2. 勾选 Enable Device Flow 并保存。\n3. 复制公开的 Client ID，返回此页粘贴。",14));
        append(guide,loginLink(L"打开 OAuth Apps 设置",[server]{launchSite(server,L"/settings/developers");}));
        append(guide,loginLink(L"改用个人访问令牌",[this,server]{
            history.back()={L"pat",L"令牌登录",server};render();
        }));
        append(panel,guide);
        if(!setting(key).empty())append(panel,loginLink(L"清除已保存的 Client ID",[client,key,status]{
            try{saveSetting(key,L"");client.Text(L"");status.Text(L"已清除本机配置。");}
            catch(hresult_error const& e){status.Text(e.message());}
        }));
    }
