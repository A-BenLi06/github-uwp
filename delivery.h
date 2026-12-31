void releaseDetail(J release,Route r){
        S root=L"/repos/"+r.repo+L"/releases";
        note(str(release,L"tag_name")+L"   "+str(release,L"name"),21,true);
        note(str(obj(release,L"author"),L"login")+L" · "+str(release,L"published_at")+
            (release.GetNamedBoolean(L"draft",false)?L" · 草稿":release.GetNamedBoolean(L"prerelease",false)?L" · 预发布":L""));
        markdownText(str(release,L"body"),str(release,L"html_url"));
        reactions(release,root+L"/"+identifier(release));
        row(L"在浏览器打开",r.repo,[this,release]{browse(str(release,L"html_url"));},Symbol::Link);
        note(L"下载附件",18,true);
        auto assets=release.GetNamedArray(L"assets");
        if(!assets.Size())note(L"此版本没有上传附件。");
        for(auto value:assets){
            auto file=value.GetObject();
            auto name=str(file,L"name"),path=root+L"/assets/"+identifier(file);
            auto size=(uint64_t)file.GetNamedNumber(L"size",0);
            row(name,to_hstring(size)+L" B · "+identifier(file,L"download_count")+L" 次下载",
                [this,path,name,size]{downloadFile(path,name,size);},Symbol::Download);
        }
        auto tag=str(release,L"tag_name");
        if(!tag.empty()&&tag!=L"."&&tag!=L".."){
            auto path=L"/repos/"+r.repo+L"/zipball/"+esc(tag);
            row(L"源代码 ZIP",tag,[this,path,tag]{downloadFile(path,tag+L".zip");},Symbol::Download);
        }
    }
    void artifactRow(J artifact,Route r){
        auto name=str(artifact,L"name");
        if(artifact.GetNamedBoolean(L"expired",false)){note(name+L" · 已过期");return;}
        auto path=L"/repos/"+r.repo+L"/actions/artifacts/"+identifier(artifact)+L"/zip";
        row(name,identifier(artifact,L"size_in_bytes")+L" B · 到期 "+str(artifact,L"expires_at"),
            [this,path,name]{downloadFile(path,name+L".zip");},Symbol::Download);
    }
    fire_and_forget downloadFile(S path,S name,uint64_t expected=0){
        using namespace Windows::Storage;
        using namespace Windows::Storage::Streams;
        if(modal)co_return;
        if(api.offlineOnly){failure(L"请联网后下载。");co_return;}
        modal=true;int id=generation;
        try{
            Pickers::FileSavePicker picker;
            picker.SuggestedStartLocation(Pickers::PickerLocationId::Downloads);
            auto safe=p4::fileName(name),ext=p4::extension(safe);
            auto types=single_threaded_vector<S>();types.Append(S(ext));
            picker.FileTypeChoices().Insert(L"文件 "+S(ext),types);
            if(safe.ends_with(ext))safe.resize(safe.size()-ext.size());
            picker.SuggestedFileName(S(safe));
            auto dest=co_await picker.PickSaveFileAsync();
            if(dest&&id==generation){
                loading.IsIndeterminate(true);
                Uri uri(api.rest()+path);
                HttpResponseMessage result{nullptr};
                for(int hop=0;hop<=4;++hop){
                    HttpRequestMessage req(HttpMethod::Get(),uri);
                    req.Headers().UserAgent().ParseAdd(L"Branch-UWP/1.7");
                    if(!hop){
                        req.Headers().Accept().ParseAdd(std::wstring_view(path).find(L"/releases/assets/")!=std::wstring_view::npos?
                            L"application/octet-stream":L"application/vnd.github+json");
                        if(!api.token.empty())req.Headers().Authorization(Headers::HttpCredentialsHeaderValue(L"Bearer",api.token));
                    }
                    result=co_await api.client.SendRequestAsync(req,HttpCompletionOption::ResponseHeadersRead);
                    int code=(int)result.StatusCode();
                    if(code==200)break;
                    if(code!=301&&code!=302&&code!=303&&code!=307&&code!=308)
                        throw hresult_error(E_FAIL,L"下载失败 · HTTP "+to_hstring(code));
                    auto next=result.Headers().Location();
                    if(hop==4||!next||next.SchemeName()!=L"https"||next.Host().empty()||!next.UserName().empty()||!next.Password().empty())
                        throw hresult_error(E_FAIL,L"下载重定向无效。");
                    uri=next;
                }
                auto inputStream=co_await result.Content().ReadAsInputStreamAsync();
                auto transaction=co_await dest.OpenTransactedWriteAsync();
                auto stream=transaction.Stream();stream.Size(0);
                auto count=co_await RandomAccessStream::CopyAsync(inputStream,stream.GetOutputStreamAt(0));
                if(expected&&expected!=count)throw hresult_error(E_FAIL,L"附件大小与版本记录不一致。");
                co_await transaction.CommitAsync();
                if(id==generation)failure(L"已保存 "+dest.Name()+L" · "+to_hstring(count)+L" B");
            }
        }catch(hresult_error const& e){
            if(id==generation)failure(e.code()==E_FAIL?e.message():L"无法保存文件 · "+to_hstring(e.code().value));
        }
        if(id==generation)loading.IsIndeterminate(false);
        modal=false;
    }
    fire_and_forget deployments(Route r,int id){
        if(api.token.empty()||api.offlineOnly){note(L"请登录并联网查看部署审批。");co_return;}
        auto status=label(L"正在检查待审批环境…");status.Margin({20,8,20,8});add(status);
        try{
            S path=L"/repos/"+r.repo+L"/actions/runs/"+r.arg;
            auto run=J::Parse(co_await api.request(path));
            if(id!=generation)co_return;
            auto items=A::Parse(co_await api.request(path+L"/pending_deployments"));
            if(id!=generation)co_return;
            status.Text(items.Size()?L"待审批环境 · "+to_hstring(items.Size()):S(L"当前没有待审批的环境。"));
            note(r.repo+L" · "+str(run,L"name")+L" #"+identifier(run,L"run_number"));
            note(str(run,L"head_branch")+L" · "+str(run,L"head_sha"),13,false,true);
            for(auto v:items){
                auto pending=v.GetObject(),env=obj(pending,L"environment");
                note(str(env,L"name"),19,true);
                if(num(pending,L"wait_timer"))note(L"等待计时 · "+identifier(pending,L"wait_timer")+L" 分钟");
                if(has(pending,L"reviewers",JsonValueType::Array))for(auto who:pending.GetNamedArray(L"reviewers")){
                    auto reviewer=obj(who.GetObject(),L"reviewer");
                    note(L"审查者 · "+str(reviewer,L"login")+str(reviewer,L"name"));
                }
                if(pending.GetNamedBoolean(L"current_user_can_approve",false)){
                    for(bool approve:{true,false})row(approve?L"批准部署":L"拒绝部署",str(env,L"name"),
                        [this,r,run,env,approve]{decideDeployment(r,run,env,approve);},approve?Symbol::Accept:Symbol::Cancel);
                }else note(L"当前账号不能审批此环境。");
            }
        }catch(hresult_error const& e){if(id==generation)status.Text(e.message());}
    }
    fire_and_forget decideDeployment(Route r,J run,J env,bool approve){
        if(!canStart())co_return;
        int id=generation;modal=true;
        try{
            auto panel=stack();
            S name=str(env,L"name"),sha=str(run,L"head_sha"),decision=approve?L"批准部署":L"拒绝部署";
            append(panel,label(r.repo+L" · "+name+L"\n"+str(run,L"name")+L" #"+identifier(run,L"run_number")+
                L" · "+str(run,L"head_branch")+L"\n"+sha));
            auto comment=input(L"审批意见",L"",true);append(panel,comment);
            if(co_await ask(decision+L"？",panel,decision)&&id==generation){
                S path=L"/repos/"+r.repo+L"/actions/runs/"+r.arg;
                auto current=J::Parse(co_await api.request(path));
                auto pending=A::Parse(co_await api.request(path+L"/pending_deployments"));
                bool valid=false;
                for(auto entry:pending){
                    auto j=entry.GetObject(),target=obj(j,L"environment");
                    if(identifier(target)==identifier(env)&&str(target,L"name")==name&&j.GetNamedBoolean(L"current_user_can_approve",false))valid=true;
                }
                if(!valid||id!=generation||!p4::sameRun(sha,str(current,L"head_sha"),identifier(run,L"run_attempt"),identifier(current,L"run_attempt")))
                    throw hresult_error(E_FAIL,L"部署、重试次数或权限已变化，请刷新后确认。");
                A ids;ids.Append(env.GetNamedValue(L"id"));
                auto body=json({{L"state",approve?L"approved":L"rejected"},{L"comment",comment.Text()}});
                body.SetNamedValue(L"environment_ids",ids);
                co_await api.request(path+L"/pending_deployments",L"POST",body.Stringify());
                if(id==generation){render();note(decision+L" · "+name);}
            }
        }catch(hresult_error const& e){if(id==generation)failure(e.message());}
        modal=false;
    }
