S workflowPage(Route r){
        S base=L"/repos/"+r.repo+L"/actions";
        if(r.kind==L"runs"){
            if(r.page==1){
                row(L"工作流列表",L"选择工作流或手动触发",link({L"workflows",L"工作流",r.repo,L"",r.extra}),Symbol::List);
                auto option=choices({L"所有状态",L"失败",L"进行中",L"排队中",L"成功",L"已取消"},
                    r.title==L"失败"?1:r.title==L"进行中"?2:r.title==L"排队中"?3:r.title==L"成功"?4:r.title==L"已取消"?5:0);
                option.Margin({20,6,20,6});
                option.SelectionChanged([this,r](auto const& sender,auto&&){
                    auto box=sender.template as<ComboBox>();
                    int i=box.SelectedIndex();if(i<0)return;
                    const S status[]={L"",L"failure",L"in_progress",L"queued",L"success",L"cancelled"};
                    auto next=r;
                    next.title=i?unbox_value<S>(box.SelectedItem()):S(L"工作流运行");
                    auto arg=std::wstring_view(r.arg);
                    next.arg=S(arg.substr(0,arg.find('|')))+L"|"+status[i];
                    go(next);
                });
                add(option);
            }
            std::wstring_view arg(r.arg);auto split=arg.find('|');
            auto target=arg.substr(0,split);
            S query;
            if(target.starts_with(L"sha:"))query=L"?head_sha="+esc(S(target.substr(4)));
            else if(!target.empty())base=base+L"/workflows/"+esc(S(target));
            if(split!=arg.npos&&split+1<arg.size())query=query+(query.empty()?L"?":L"&")+L"status="+esc(S(arg.substr(split+1)));
            return base+L"/runs"+query;
        }
        if(r.kind==L"workflows")return base+L"/workflows";
        if(r.kind==L"run")return base+L"/runs/"+r.arg;
        if(r.kind==L"jobs")return base+L"/runs/"+r.arg+L"/jobs";
        return L"";
    }
    S outcome(J j){
        auto result=str(j,L"conclusion");
        return result.empty()?str(j,L"status"):result;
    }
    void showWorkflow(J j,Route r){
        auto id=identifier(j);
        auto name=str(j,L"name");
        S base=L"/repos/"+r.repo+L"/actions";
        if(r.kind==L"workflows"){
            row(name,str(j,L"path")+L" · "+str(j,L"state"),link({L"runs",name,r.repo,id,r.extra}),Symbol::Play);
            if(str(j,L"state")==L"active"){
                row(L"手动运行 "+name,L"需要 workflow_dispatch 事件和写入权限",[this,r,id,name,base]{
                    change(L"运行 "+name,base+L"/workflows/"+id+L"/dispatches",L"POST",L"dispatch",r.extra);
                },Symbol::Play);
            }
        }else if(r.kind==L"runs"){
            auto title=str(j,L"display_title");
            row(L"#"+identifier(j,L"run_number")+L"  "+(title.empty()?name:title),
                outcome(j)+L" · "+name+L" · "+str(j,L"head_branch")+L" · "+date(j),
                link({L"run",L"运行 #"+identifier(j,L"run_number"),r.repo,id}),Symbol::Play);
        }else if(r.kind==L"run"){
            S path=base+L"/runs/"+id;
            note(str(j,L"display_title"),20,true);
            note(name+L" · "+outcome(j)+L" · "+str(j,L"event"));
            note(str(j,L"head_branch")+L" · "+str(obj(j,L"actor"),L"login")+L" · "+str(j,L"updated_at"));
            note(str(j,L"head_sha"),13,false,true);
            row(L"部署审批",L"环境、审查者和待审批部署",link({L"deployments",L"部署审批",r.repo,id}),Symbol::Permissions);
            row(L"构建产物",L"Artifacts · 下载 ZIP",link({L"artifacts",L"构建产物",r.repo,id}),Symbol::Download);
            row(L"查看提交",str(j,L"head_branch"),link({L"commit",L"提交详情",r.repo,str(j,L"head_sha")}),Symbol::Document);
            row(L"作业与步骤",L"查看运行日志",link({L"jobs",L"作业",r.repo,id}),Symbol::List);
            if(str(j,L"status")==L"completed"){
                command(L"重新运行全部作业 #"+identifier(j,L"run_number"),path+L"/rerun",L"POST",L"",L"",Symbol::Refresh);
                if(outcome(j)==L"failure")command(L"仅重新运行失败作业",path+L"/rerun-failed-jobs",L"POST",L"",L"",Symbol::Refresh);
            }else command(L"取消运行 #"+identifier(j,L"run_number"),path+L"/cancel",L"POST",L"",L"",Symbol::Cancel);
            row(L"在 GitHub 查看运行",L"",[this,j]{browse(str(j,L"html_url"));},Symbol::Link);
        }else{
            note(name+L" · "+outcome(j),18,true);
            if(has(j,L"steps",JsonValueType::Array))for(auto step:j.GetNamedArray(L"steps")){
                auto s=step.GetObject();note(identifier(s,L"number")+L".  "+str(s,L"name")+L"  ·  "+outcome(s));
            }
            if(str(j,L"status")==L"completed"){
                row(L"查看日志",L"在线读取 · 最多显示前 512 KiB",link({L"joblog",name,r.repo,id,str(j,L"html_url")}),Symbol::Document);
                command(L"重新运行作业 "+name,base+L"/jobs/"+id+L"/rerun",L"POST",L"",L"",Symbol::Refresh);
            }
            row(L"在 GitHub 查看作业",L"",[this,j]{browse(str(j,L"html_url"));},Symbol::Link);
        }
    }
    fire_and_forget jobLog(Route r,int id){
        using namespace Windows::Storage::Streams;
        row(L"在 GitHub 查看完整日志",r.title,[this,r]{browse(r.extra);},Symbol::Link);
        if(api.offlineOnly){note(L"日志仅在线读取，不会缓存。");co_return;}
        auto status=label(L"正在加载日志…");status.Margin({20,8,20,8});add(status);
        try{
            HttpRequestMessage request(HttpMethod::Get(),Uri(api.rest()+L"/repos/"+r.repo+L"/actions/jobs/"+r.arg+L"/logs"));
            request.Headers().UserAgent().ParseAdd(L"Branch-UWP/1.7");
            if(!api.token.empty())request.Headers().Authorization(Headers::HttpCredentialsHeaderValue(L"Bearer",api.token));
            auto result=co_await api.client.SendRequestAsync(request,HttpCompletionOption::ResponseHeadersRead);
            if(id!=generation)co_return;
            if((int)result.StatusCode()==302){
                auto url=result.Headers().Location();
                if(!url||url.SchemeName()!=L"https"||!url.UserName().empty()||!url.Password().empty())
                    throw hresult_error(E_FAIL);
                // Use a new request with no Authorization header. The temporary URL is never stored.
                HttpRequestMessage download(HttpMethod::Get(),url);
                result=co_await api.client.SendRequestAsync(download,HttpCompletionOption::ResponseHeadersRead);
            }
            if(!result.IsSuccessStatusCode()){
                status.Text(L"无法读取日志 · HTTP "+to_hstring((int)result.StatusCode())+L"。请检查登录、权限和日志保留期。");
                co_return;
            }
            auto stream=co_await result.Content().ReadAsInputStreamAsync();
            DataReader reader(stream);
            reader.InputStreamOptions(InputStreamOptions::Partial);
            constexpr uint32_t limit=512*1024;
            while(reader.UnconsumedBufferLength()<=limit){
                if(!(co_await reader.LoadAsync(16384)))break;
                if(id!=generation)co_return;
            }
            if(id!=generation)co_return;
            bool cut=reader.UnconsumedBufferLength()>limit;
            auto bytes=reader.ReadBuffer(cut?limit:reader.UnconsumedBufferLength());
            S text;
            for(int n=0;n<4;++n){
                try{text=CryptographicBuffer::ConvertBinaryToString(BinaryStringEncoding::Utf8,bytes);break;}
                catch(hresult_error const&){if(!cut||n==3)throw;bytes.Length(bytes.Length()-1);}
            }
            status.Text(cut?L"日志过长，已截取前 512 KiB。":L"作业日志");
            note(text,13,false,true);
        }catch(hresult_error const&){if(id==generation)status.Text(L"日志暂不可用，请刷新重试或在 GitHub 查看。");}
    }
