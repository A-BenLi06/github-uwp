void publishUnread(S name,int total,S seen,int fresh){
        using namespace Windows::UI::Notifications;
        using Windows::Data::Xml::Dom::XmlDocument;
        S count=to_hstring(total)+(total>=100?L"+":L"");
        if(setting(L"tile-"+name)==L"yes"){
            XmlDocument tile,badge;
            tile.LoadXml(L"<tile><visual><binding template=\"TileMedium\"><text hint-style=\"header\">"+count+
                L"</text><text>未读通知</text><text hint-style=\"captionSubtle\">Branch</text></binding></visual></tile>");
            TileUpdateManager::CreateTileUpdaterForApplication().Update(TileNotification(tile));
            badge.LoadXml(L"<badge value=\""+to_hstring(total)+L"\"/>");
            BadgeUpdateManager::CreateBadgeUpdaterForApplication().Update(BadgeNotification(badge));
        }
        if(setting(L"toast-"+name)==L"yes"){
            if(fresh&&total){
                XmlDocument xml;
                xml.LoadXml(L"<toast launch=\""+offline::bucket(name)+L"\"><visual><binding template=\"ToastGeneric\">"
                    L"<text>GitHub 通知</text><text>"+to_hstring(fresh)+L" 条新动态 · "+count+
                    L" 条未读</text></binding></visual></toast>");
                ToastNotification toast(xml);
                toast.Tag(L"inbox");
                ToastNotificationManager::CreateToastNotifier().Show(toast);
            }else if(!total)ToastNotificationManager::History().Clear();
            saveSetting(L"seen-"+name,seen);
        }
    }
    void alertOptions(){
        note(L"Windows 通知",19,true);
        note(L"只显示数量。首次同步建立基准，之后提醒新增或更新的未读通知。自动更新需打开后台同步。",14);
        for(bool tile:{true,false}){
            S key=(tile?L"tile-":L"toast-")+api.login;
            ToggleSwitch toggle;
            toggle.Header(box_value(tile?L"动态磁贴与角标":L"Toast 通知"));
            toggle.IsOn(setting(key)==L"yes");
            toggle.Margin({20,6,20,6});
            toggle.Toggled([this,key,tile,name=api.login](auto const& sender,auto&&){
                using namespace Windows::UI::Notifications;
                if(name!=api.login)return;
                try{
                    bool enabled=sender.template as<ToggleSwitch>().IsOn();
                    saveSetting(key,enabled?L"yes":L"no");
                    if(!tile)saveSetting(L"seen-"+name,L"");
                    if(enabled){if(!api.offlineOnly)syncNow();}
                    else if(tile){
                        TileUpdateManager::CreateTileUpdaterForApplication().Clear();
                        BadgeUpdateManager::CreateBadgeUpdaterForApplication().Clear();
                    }else ToastNotificationManager::History().Clear();
                }catch(hresult_error const& e){failure(e.message());}
            });
            add(toggle);
        }
    }
