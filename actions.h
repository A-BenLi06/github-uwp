// A single modal owns the pending write. No automatic retry on network failure.
    fire_and_forget change(S question,S path,S method,S field=L"",S fixed=L"",S initial=L"",S sha=L""){
        if(modal)co_return;
        if(api.offlineOnly){go({L"library",L"离线阅读"});co_return;}
        if(api.token.empty()){go({L"login",L"登录"});co_return;}
        modal=true;
        auto id=generation;
        try{
            ContentDialog dlg;
            dlg.Title(box_value(question));
            dlg.PrimaryButtonText(L"确认");
            dlg.SecondaryButtonText(L"取消");
            auto fields=stack();
            TextBox subject,body;
            CheckBox stage;
            bool composing=field==L"line"||field==L"body"||field==L"review";
            S key=method+path+L":"+field+(field==L"line"?str(J::Parse(fixed),L"path"):S());
            ComboBox lineChoice,lastLine;
            std::vector<p1::Line> lines;
            if(field==L"line"){
                lines=p1::lines(sha);
                lineChoice.HorizontalAlignment(HorizontalAlignment::Stretch);
                lineChoice.PlaceholderText(L"选择起始行");
                lastLine.HorizontalAlignment(HorizontalAlignment::Stretch);
                lastLine.Items().Append(box_value(L"仅评论一行"));
                for(auto& line:lines){
                    auto item=box_value(S(line.removed?L"旧 ":L"新 ")+to_hstring(line.n)+L"   "+S(line.preview));
                    lineChoice.Items().Append(item);lastLine.Items().Append(item);
                }
                lastLine.SelectedIndex(0);
                append(fields,lineChoice);
                append(fields,lastLine);
                stage.Content(box_value(L"暂存到审查，稍后统一提交"));append(fields,stage);
            }
            if(field==L"dispatch"){
                subject.PlaceholderText(L"分支或标签");
                subject.Text(fixed);
                append(fields,subject);
            }
            if(!field.empty()){
                body.AcceptsReturn(true);
                body.TextWrapping(TextWrapping::Wrap);
                body.MinHeight(110);
                body.MaxHeight(240);
                body.Text(initial);
                body.PlaceholderText(field==L"dispatch"?L"可选的 inputs JSON 对象":L"正文 · 支持 Markdown");
                ScrollViewer::SetVerticalScrollBarVisibility(body,ScrollBarVisibility::Auto);
                append(fields,body);
                if(composing)co_await editor(fields,body,key,history.back().repo);
            }
            ScrollViewer scroll;
            scroll.MaxHeight((std::max)(140.,Window::Current().Bounds().Height-230.));
            scroll.Content(fields);
            dlg.Content(scroll);
            dlg.PrimaryButtonClick([=](auto&&,ContentDialogButtonClickEventArgs args){
                bool missing=(field==L"dispatch")?subject.Text().empty():
                    (!field.empty() && body.Text().empty() && fixed!=L"APPROVE" && !(fixed==L"COMMENT"&&std::wstring_view(path).ends_with(L"/events")));
                if(field==L"line"){
                    int first=lineChoice.SelectedIndex(),last=lastLine.SelectedIndex()-1;
                    if(first<0)missing=true;
                    else if(last>=0&&!p1::range(lines[first],lines[last])){
                        body.Header(box_value(L"结束行须在同一段、同一侧，且晚于起始行。"));missing=true;
                    }
                }
                if(field==L"dispatch"&&!body.Text().empty()){
                    J parsed;
                    if(!J::TryParse(body.Text(),parsed)){body.Header(box_value(L"请输入有效的 JSON 对象"));missing=true;}
                }
                if(missing)args.Cancel(true);
            });
            auto result=co_await dlg.ShowAsync();
            if(result==ContentDialogResult::Primary && id==generation){
                J data,currentPull;
                if(field==L"review")data=json({{L"event",fixed},{L"body",body.Text()}});
                else if(field==L"line"){
                    auto& start=lines.at(lineChoice.SelectedIndex());
                    auto& line=lastLine.SelectedIndex()>0?lines.at(lastLine.SelectedIndex()-1):start;
                    data=J::Parse(fixed);
                    if(line.n!=start.n){
                        data.SetNamedValue(L"start_line",JsonValue::CreateNumberValue(start.n));
                        data.SetNamedValue(L"start_side",JsonValue::CreateStringValue(start.removed?L"LEFT":L"RIGHT"));
                    }
                    data.SetNamedValue(L"body",JsonValue::CreateStringValue(body.Text()));
                    data.SetNamedValue(L"side",JsonValue::CreateStringValue(line.removed?L"LEFT":L"RIGHT"));
                    data.SetNamedValue(L"line",JsonValue::CreateNumberValue(line.n));
                    S pr(std::wstring_view(path).substr(0,path.size()-9));
                    currentPull=J::Parse(co_await api.request(pr));
                    if(id!=generation||str(obj(currentPull,L"head"),L"sha")!=str(data,L"commit_id"))
                        throw hresult_error(E_FAIL,L"PR 已更新，请重新打开文件变更。");
                }
                else if(field==L"dispatch"){
                    data=json({{L"ref",subject.Text()}});
                    if(!body.Text().empty())data.SetNamedValue(L"inputs",J::Parse(body.Text()));
                }
                else if(!field.empty())data=json({{field,body.Text()}});
                S payload=field.empty()?fixed:data.Stringify();
                loading.IsIndeterminate(true);
                bool staged=field==L"line"&&stage.IsChecked().Value();
                S response;
                if(staged){
                    S pr(std::wstring_view(path).substr(0,path.size()-9));
                    co_await stageLine(pr,currentPull,data);
                }else response=co_await api.request(path,method,payload);
                if(composing)clearDraft(key);
                if(id==generation){
                    if(field==L"line"){
                        auto r=history.back();
                        if(staged){render();failure(L"已暂存。可继续评论，或返回 PR 详情提交审查。");}
                        else go({L"inline",L"代码行评论",r.repo,r.arg});
                    }else if(field==L"dispatch"){
                        go({L"runs",L"工作流运行",history.back().repo});
                    }else if(method==L"PUT" && std::wstring_view(path).ends_with(L"/merge") &&
                             !J::Parse(response).GetNamedBoolean(L"merged",false)){
                        note(str(J::Parse(response),L"message"));
                        loading.IsIndeterminate(false);
                    }else render();
                }
            }
        }catch(hresult_error const& e){
            if(id==generation){
                loading.IsIndeterminate(false);
                note(L"操作未确认 · "+e.message());
                list.ScrollIntoView(list.Items().GetAt(list.Items().Size()-1));
            }
        }
        modal=false;
    }
    void command(S title,S path,S method,S field=L"",S fixed=L"",Symbol glyph=Symbol::Edit){
        row(title,L"",[=,this]{change(title,path,method,field,fixed);},glyph);
    }
    void searchBar(Route r){
        auto fields=stack();
        fields.Margin({20,12,20,10});
        ComboBox type;
        for(auto name:{L"仓库",L"议题与拉取请求",L"用户与组织",L"代码"})type.Items().Append(box_value(name));
        type.SelectedIndex(r.extra==L"issues"?1:r.extra==L"users"?2:r.extra==L"code"?3:0);
        append(fields,type);
        AutoSuggestBox q;
        q.PlaceholderText(L"输入关键词或 GitHub 搜索条件");
        q.Text(r.arg);
        q.QueryIcon(SymbolIcon(Symbol::Find));
        q.Margin({0,8,0,0});
        q.QuerySubmitted([this,type,r](auto&&,AutoSuggestBoxQuerySubmittedEventArgs args){
            S names[]={L"repositories",L"issues",L"users",L"code"};
            if(!args.QueryText().empty()&&type.SelectedIndex()>=0)
                go({L"search",L"搜索",r.repo,args.QueryText(),names[type.SelectedIndex()]});
        });
        append(fields,q);
        add(fields);
        if(!r.repo.empty())note(L"搜索范围 · "+r.repo);
    }
