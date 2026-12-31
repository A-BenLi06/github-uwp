void timeline(J j,Route r){
        auto event=str(j,L"event");
        auto actor=str(obj(j,L"actor"),L"login");
        if(actor.empty())actor=str(obj(j,L"user"),L"login");
        S detail=str(obj(j,L"label"),L"name")+str(obj(j,L"assignee"),L"login")+str(obj(j,L"milestone"),L"title");
        if(event==L"renamed")detail=str(obj(j,L"rename"),L"from")+L" → "+str(obj(j,L"rename"),L"to");
        if(event==L"committed"){detail=str(j,L"message");actor=str(obj(j,L"author"),L"name");}
        static const std::map<std::wstring,S> events={
            {L"commented",L"评论"},{L"labeled",L"添加标签"},{L"unlabeled",L"移除标签"},{L"assigned",L"指派"},
            {L"unassigned",L"取消指派"},{L"closed",L"关闭"},{L"reopened",L"重新打开"},{L"cross-referenced",L"引用"},
            {L"renamed",L"更改标题"},{L"committed",L"提交"},{L"referenced",L"关联提交"},{L"merged",L"合并"},
            {L"sub_issue_added",L"添加子议题"},{L"sub_issue_removed",L"移除子议题"},{L"reviewed",L"审查"},
            {L"milestoned",L"设置里程碑"},{L"demilestoned",L"移除里程碑"}};
        auto found=events.find(std::wstring(event));
        note(actor+L" · "+(found==events.end()?event:found->second)+L"  "+detail,15,true);
        note(str(j,L"created_at")+str(j,L"submitted_at")+L" "+str(j,L"state"),12);
        markdownText(str(j,L"body"),str(j,L"html_url"));
        auto source=obj(obj(j,L"source"),L"issue");
        if(source.HasKey(L"number"))issueRow(source,r.repo);
        auto commit=str(j,L"commit_id");
        if(!commit.empty())row(commit,L"查看关联提交",link({L"commit",L"提交详情",r.repo,commit}),Symbol::Document);
        if(event==L"commented")quoteRow(j,r);
    }
    void quoteRow(J j,Route r){
        if(str(j,L"body").empty())return;
        S path=L"/repos/"+r.repo+L"/issues/"+r.arg+L"/comments";
        if(r.kind==L"inline")path=L"/repos/"+r.repo+L"/pulls/"+r.arg+L"/comments/"+
            (j.HasKey(L"in_reply_to_id")?identifier(j,L"in_reply_to_id"):identifier(j))+L"/replies";
        row(L"引用回复",L"",[this,j,path]{
            std::wstring quote=L"> ";
            for(auto ch:str(j,L"body"))if(ch!='\r')quote+=ch=='\n'?std::wstring(L"\r> "):std::wstring(1,ch);
            change(L"引用回复",path,L"POST",L"body",L"",S(quote+L"\r\r"));
        },Symbol::Comment);
    }
    void childRow(J j,Route r){
        issueRow(j,r.repo);
        auto child=identifier(j);
        if(p2::positive(child))command(L"移除子议题关联 #"+identifier(j,L"number"),L"/repos/"+r.repo+L"/issues/"+r.arg+L"/sub_issue",
            L"DELETE",L"",L"{\"sub_issue_id\":"+child+L"}",Symbol::Remove);
    }
    fire_and_forget attachChild(Route r){
        if(!canStart())co_return;
        modal=true;int id=generation;
        try{
            auto panel=stack();auto repo=input(L"仓库",r.repo),n=input(L"议题编号");
            append(panel,repo);append(panel,n);
            if(co_await ask(L"关联已有子议题",panel,L"下一步")){
                if(!p1::repository(repo.Text())||!p2::positive(n.Text()))throw hresult_invalid_argument();
                auto child=J::Parse(co_await api.request(L"/repos/"+repo.Text()+L"/issues/"+n.Text()));
                if(child.HasKey(L"pull_request")||!p2::positive(identifier(child)))throw hresult_invalid_argument();
                auto confirm=stack();append(confirm,label(repo.Text()+L"#"+n.Text()+L" · "+str(child,L"title")));
                if(co_await ask(L"添加到 #"+r.arg,confirm,L"关联")){
                    co_await api.request(L"/repos/"+r.repo+L"/issues/"+r.arg+L"/sub_issues",L"POST",L"{\"sub_issue_id\":"+identifier(child)+L"}");
                    if(id==generation)render();
                }
            }
        }catch(hresult_error const& e){if(id==generation)failure(e.message());}
        modal=false;
    }
    void issueExtras(J j,Route r){
        row(L"时间线",L"评论、状态和关联事件",link({L"timeline",L"时间线",r.repo,r.arg}),Symbol::Clock);
        quoteRow(j,r);
        if(r.kind!=L"issue")return;
        auto summary=obj(j,L"sub_issues_summary");
        row(L"子议题",summary.Size()?to_hstring(num(summary,L"completed"))+L" / "+to_hstring(num(summary,L"total"))+L" 完成":S(L"查看或关联子议题"),link({L"children",L"子议题",r.repo,r.arg}),Symbol::List);
        auto parent=str(j,L"parent_issue_url"),prefix=api.rest()+L"/repos/";
        if(std::wstring_view(parent).starts_with(prefix)){
            auto raw=std::wstring_view(parent).substr(prefix.size());
            S repo(raw.substr(0,raw.find(L"/issues/"))),n=tail(parent);
            if(p1::repository(repo)&&p2::positive(n))row(L"父议题",repo+L"#"+n,link({L"issue",L"#"+n,repo,n}));
        }
    }
    void templateLink(S repo,S parent=L""){
        row(parent.empty()?L"新建议题":L"创建子议题",L"空白、Markdown 模板或 Issue Forms",
            link({L"templates",L"选择模板",repo,parent}),Symbol::Add);
    }
    fire_and_forget templates(Route r,int id){
        row(L"空白议题",r.repo,[this,r]{editIssue(r.repo,L"",J{},r.arg);},Symbol::Add);
        row(L"在浏览器选择模板",L"包含自定义链接和组织默认模板",[this,r]{browse(api.web()+L"/"+r.repo+L"/issues/new/choose");},Symbol::Link);
        if(api.offlineOnly||api.token.empty()){note(L"请联网并登录后加载模板。");co_return;}
        auto status=label(L"正在读取模板…");add(status);
        try{
            auto vars=json({{L"owner",S(std::wstring_view(r.repo).substr(0,std::wstring_view(r.repo).find('/')))},{L"name",tail(r.repo)}});
            auto result=co_await graph(L"query($owner:String!,$name:String!){repository(owner:$owner,name:$name){issueTemplates{name filename about title body labels(first:50){nodes{name}} assignees(first:20){nodes{login}}}}}",vars);
            if(id!=generation)co_return;
            auto repo=obj(result,L"repository");
            if(has(repo,L"issueTemplates",JsonValueType::Array))for(auto value:repo.GetNamedArray(L"issueTemplates")){
                auto item=value.GetObject();
                auto file=str(item,L"filename");std::wstring_view f(file);
                if(f.ends_with(L".yml")||f.ends_with(L".yaml"))continue;
                for(S key:{L"labels",L"assignees"}){
                    auto group=obj(item,key);
                    if(group.HasKey(L"nodes"))item.SetNamedValue(key,group.GetNamedArray(L"nodes"));
                }
                row(str(item,L"name"),str(item,L"about"),[this,r,item]{editIssue(r.repo,L"",item,r.arg);},Symbol::Document);
            }
            status.Text(L"");
        }catch(hresult_error const& e){if(id==generation)status.Text(e.message());}
        if(id!=generation)co_return;
        try{
            auto files=A::Parse(co_await api.request(L"/repos/"+r.repo+L"/contents/.github/ISSUE_TEMPLATE"));
            if(id!=generation)co_return;
            for(auto v:files){
                auto name=str(v.GetObject(),L"name");std::wstring_view n(name);
                if(n==L"config.yml"||n==L"config.yaml"||(!n.ends_with(L".yml")&&!n.ends_with(L".yaml")))continue;
                row(name,L"Issue Form",[this,r,name]{issueForm(r,name);},Symbol::List);
            }
        }catch(hresult_error const& e){if(id==generation&&std::wstring_view(e.message()).find(L"404")==std::wstring_view::npos)status.Text(e.message());}
    }

    fire_and_forget issueForm(Route r,S file){
        if(!canStart())co_return;
        modal=true;int id=generation;
        try{
            auto blob=J::Parse(co_await api.request(L"/repos/"+r.repo+L"/contents/.github/ISSUE_TEMPLATE/"+esc(file)));
            if(num(blob,L"size")>100000)throw hresult_invalid_argument();
            auto bytes=CryptographicBuffer::DecodeFromBase64String(str(blob,L"content"));
            auto doc=forms::Parser().parse(to_string(CryptographicBuffer::ConvertBinaryToString(BinaryStringEncoding::Utf8,bytes)));
            auto panel=stack();
            std::vector<std::function<S()>> values;
            auto warning=label(L"");
            for(auto& field:doc["body"].children){
                auto& attr=field["attributes"];auto type=field["type"].value;
                S name=to_hstring(attr["label"].value);
                if(type=="markdown"){markdownText(to_hstring(attr["value"].value),L"",panel);continue;}
                bool required=field["validations"]["required"].yes();
                append(panel,label(name+(required?L" *":L""),16,true));
                if(!attr["description"].value.empty())append(panel,label(to_hstring(attr["description"].value)));
                std::function<S()> read;
                if(type=="input"||type=="textarea"){
                    auto box=input(L"",to_hstring(attr["value"].value),type=="textarea");
                    box.PlaceholderText(to_hstring(attr["placeholder"].value));append(panel,box);
                    read=[box]{return box.Text();};
                }else if(type=="dropdown"&&!attr["multiple"].yes()){
                    std::vector<S> names;
                    for(auto& option:attr["options"].children)names.push_back(to_hstring(option.value));
                    int selected=-1;
                    if(!attr["default"].value.empty()){
                        auto s=to_hstring(attr["default"].value);
                        std::wstring_view v(s);selected=p1::number(v);if(selected>=(int)names.size())selected=-1;
                    }
                    auto box=choices(names,selected);append(panel,box);
                    read=[box]{return box.SelectedIndex()<0?S():unbox_value<S>(box.SelectedItem());};
                }else if(type=="checkboxes"||type=="dropdown"){
                    std::vector<std::pair<CheckBox,bool>> checks;
                    for(auto& option:attr["options"].children){
                        CheckBox box;box.Content(label(to_hstring(type=="dropdown"?option.value:option["label"].value)));
                        append(panel,box);checks.emplace_back(box,option["required"].yes());
                    }
                    read=[checks,type]{
                        S text;bool any=false;
                        for(auto& pair:checks){
                            bool checked=pair.first.IsChecked().Value();any|=checked;
                            if(pair.second&&!checked)throw hresult_error(E_FAIL,L"请勾选必选项。");
                            auto caption=pair.first.Content().as<TextBlock>().Text();
                            if(type=="dropdown"){if(checked)text=text+caption+L"\n";}
                            else text=text+(checked?L"- [x] ":L"- [ ] ")+caption+L"\n";
                        }
                        return any?text:S();
                    };
                }else throw hresult_error(E_FAIL,L"此模板包含未支持的字段，请使用浏览器。");
                values.push_back([name,required,read]{
                    auto v=read();
                    if(required&&p1::trim(v).empty())throw hresult_error(E_FAIL,L"请填写 "+name);
                    return L"### "+name+L"\n\n"+(v.empty()?S(L"_No response_"):v)+L"\n\n";
                });
            }
            if(values.empty())throw hresult_invalid_argument();
            append(panel,warning);
            ContentDialog dialog;dialog.Title(box_value(to_hstring(doc["name"].value)));
            ScrollViewer scroll;scroll.Content(panel);scroll.MaxHeight((std::max)(150.,Window::Current().Bounds().Height-230.));
            dialog.Content(scroll);dialog.PrimaryButtonText(L"检查正文");dialog.SecondaryButtonText(L"取消");
            J draft=json({{L"title",to_hstring(doc["title"].value)}});
            for(auto key:{"labels","assignees"}){
                A items;
                for(auto& n:doc[key].children)items.Append(json({{std::string(key)=="labels"?L"name":L"login",to_hstring(n.value)}}));
                draft.SetNamedValue(to_hstring(key),items);
            }
            dialog.PrimaryButtonClick([draft,values,warning](auto&&,ContentDialogButtonClickEventArgs e){
                try{S text;for(auto& value:values)text=text+value();draft.SetNamedValue(L"body",JsonValue::CreateStringValue(text));}
                catch(hresult_error const& err){warning.Text(err.message());e.Cancel(true);}
            });
            if(id==generation&&co_await dialog.ShowAsync()==ContentDialogResult::Primary){
                modal=false;editIssue(r.repo,L"",draft,r.arg);co_return;
            }
        }catch(hresult_error const& e){if(id==generation)failure(e.message());}
        catch(std::exception const&){if(id==generation)failure(L"无法读取此 YAML 模板，请在浏览器打开。");}
        modal=false;
    }
