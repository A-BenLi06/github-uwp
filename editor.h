std::map<std::wstring,uint64_t> revisions;
    S personalBucket(S login){return L"personal-"+offline::filename(login);}
    fire_and_forget deleteDraftFile(S bucket,S file){
        try{
            auto dir=co_await offline::folder(bucket);
            auto drafts=co_await dir.GetFolderAsync(L"drafts");
            auto previous=co_await drafts.GetFileAsync(file);
            co_await previous.DeleteAsync(Windows::Storage::StorageDeleteOption::PermanentDelete);
        }catch(hresult_error const&){}
    }
    S draftKey(S key){return L"draft-"+offline::filename(personalBucket(api.login)+L":"+key);}
    void clearDraft(S key){
        auto name=draftKey(key);
        ++revisions[std::wstring(name)];
        try{
            auto old=setting(name);saveSetting(name,L"");
            if(!old.empty())deleteDraftFile(personalBucket(api.login),old);
        }catch(hresult_error const&){}
    }
    fire_and_forget saveDraft(S name,S bucket,S text,S title,TextBlock hint){
        auto rev=++revisions[std::wstring(name)];
        try{
            apartment_context ui;
            co_await resume_after(std::chrono::milliseconds(450));co_await ui;
            if(rev!=revisions[std::wstring(name)]||bucket!=personalBucket(api.login))co_return;
            if(text.empty()&&title.empty()){
                auto old=setting(name);saveSetting(name,L"");hint.Text(L"");
                if(!old.empty())deleteDraftFile(bucket,old);
                co_return;
            }
            auto dir=co_await offline::folder(bucket);
            auto drafts=co_await dir.CreateFolderAsync(L"drafts",Windows::Storage::CreationCollisionOption::OpenIfExists);
            auto entry=json({{L"text",text},{L"title",title}});
            auto bytes=CryptographicBuffer::ConvertStringToBinary(entry.Stringify(),BinaryStringEncoding::Utf8);
            auto encrypted=co_await offline::DataProtectionProvider(L"LOCAL=user").ProtectAsync(bytes);
            if(rev!=revisions[std::wstring(name)])co_return;
            auto file=co_await drafts.CreateFileAsync(name,Windows::Storage::CreationCollisionOption::GenerateUniqueName);
            co_await Windows::Storage::FileIO::WriteBufferAsync(file,encrypted);
            if(rev!=revisions[std::wstring(name)]||bucket!=personalBucket(api.login)){co_await file.DeleteAsync();co_return;}
            auto old=setting(name);
            saveSetting(name,file.Name());hint.Text(L"草稿已保存到本机");
            if(!old.empty())deleteDraftFile(bucket,old);
        }catch(hresult_error const&){hint.Text(L"草稿保存失败");}
    }
    fire_and_forget suggestUser(TextBox field,StackPanel results,S repo){
        auto raw=field.Text();std::wstring_view text(raw);
        auto end=(size_t)field.SelectionStart();
        auto prefix=text.substr(0,end);auto start=prefix.rfind('@');
        results.Children().Clear();
        if(start==prefix.npos||prefix.size()-start>40||prefix.substr(start).find_first_of(L" \r\n\t")!=prefix.npos){
            append(results,label(L"请先在光标前输入 @ 或 @用户名开头"));co_return;
        }
        try{
            auto query=S(prefix.substr(start+1));
            auto url=query.empty()?L"/repos/"+repo+L"/contributors?per_page=6":L"/search/users?q="+esc(query+L" in:login")+L"&per_page=6";
            auto data=co_await api.request(url);
            if(field.Text()!=raw)co_return;
            auto users=query.empty()?A::Parse(data):J::Parse(data).GetNamedArray(L"items");
            if(!users.Size())append(results,label(L"未找到用户"));
            for(auto u:users){
                auto login=str(u.GetObject(),L"login");
                append(results,button(L"@"+login,[field,login,start,end,raw]{
                    if(field.Text()==raw){field.Select((int)start,(int)(end-start));field.SelectedText(L"@"+login+L" ");field.Focus(FocusState::Programmatic);}
                },true));
            }
        }catch(hresult_error const& e){append(results,label(e.message()));}
    }
    IAsyncAction editor(StackPanel panel,TextBox body,S key,S repo,TextBox title=nullptr){
        auto hint=label(L"",12);auto preview=stack(),results=stack();
        auto name=draftKey(key),bucket=personalBucket(api.login);
        auto old=setting(name);
        if(!old.empty())try{
            auto dir=co_await offline::folder(bucket);
            auto drafts=co_await dir.GetFolderAsync(L"drafts");
            auto file=co_await drafts.GetFileAsync(old);
            auto entry=co_await offline::decode(file);
            append(panel,button(L"恢复上次草稿",[body,title,entry]{
                body.Text(str(entry,L"text"));if(title)title.Text(str(entry,L"title"));
            },true));
        }catch(hresult_error const&){}
        auto tools=stack(true);
        append(tools,button(L"预览",[this,body,preview]{
            preview.Children().Clear();markdownText(body.Text(),L"",preview);
        },true));
        append(tools,button(L"@ 补全",[this,body,results,repo]{suggestUser(body,results,repo);},true));
        append(tools,button(L"清草稿",[this,key,hint]{clearDraft(key);hint.Text(L"本地草稿已清除");},true));
        append(panel,tools);append(panel,hint);append(panel,results);append(panel,preview);
        auto save=[this,name,bucket,hint,b=make_weak(body),t=title?make_weak(title):weak_ref<TextBox>()](auto&&,auto&&){
            auto body=b.get(),title=t.get();
            if(body)saveDraft(name,bucket,body.Text(),title?title.Text():S(),hint);
        };
        body.TextChanged(save);if(title)title.TextChanged(save);
    }
