ComboBox choices(std::vector<S> names,int selected=0){
        ComboBox box;
        box.HorizontalAlignment(HorizontalAlignment::Stretch);
        box.Margin({0,4,0,8});
        for(auto title:names)box.Items().Append(box_value(title));
        box.SelectedIndex(selected);
        return box;
    }
    TextBox input(S title,S text=L"",bool multiline=false){
        TextBox t;
        t.Header(box_value(title));
        t.AcceptsReturn(multiline);t.Text(text);
        t.Margin({0,2,0,6});
        if(multiline){
            t.TextWrapping(TextWrapping::Wrap);
            t.MinHeight(62);t.MaxHeight(160);
            ScrollViewer::SetVerticalScrollBarVisibility(t,ScrollBarVisibility::Auto);
        }
        return t;
    }
    void failure(S msg){
        note(msg);
        list.ScrollIntoView(list.Items().GetAt(list.Items().Size()-1));
    }
    bool canStart(){
        if(modal)return false;
        if(api.offlineOnly){go({L"library",L"离线阅读"});return false;}
        if(api.token.empty()){go({L"login",L"登录"});return false;}
        return true;
    }
    S namesOf(J item,S key,S attribute,S sep){
        S result;
        if(has(item,key,JsonValueType::Array))for(auto val:item.GetNamedArray(key)){
            if(!result.empty())result=result+sep;
            result=result+str(val.GetObject(),attribute);
        }
        return result;
    }
    A listValues(S value,bool users){
        A values;
        for(auto& name:p1::fields(value,users))values.Append(JsonValue::CreateStringValue(name));
        return values;
    }
    fire_and_forget issueFilter(Route r){
        if(modal)co_return;
        modal=true;
        int id=generation;
        try{
            auto query=std::wstring_view(r.arg);
            bool pr=query.find(L" is:pr ")!=query.npos;
            auto prefix=L"repo:"+r.repo+(pr?L" is:pr":L" is:issue");
            auto end=query.rfind(L" is:");
            S existing;
            if(query.starts_with(prefix)&&end!=query.npos&&end>prefix.size())
                existing=S(p1::trim(query.substr(prefix.size(),end-prefix.size())));
            auto filters=input(L"关键词或 GitHub 搜索条件",existing);
            filters.PlaceholderText(L"例如 author:octocat");
            auto labelName=input(L"标签");
            auto assigned=input(L"负责人");
            assigned.PlaceholderText(L"用户名或 @me");
            auto milestone=input(L"里程碑名称");
            auto mode=choices({L"开放",L"已关闭"},query.ends_with(L"is:closed")?1:0);
            auto panel=stack();append(panel,mode);append(panel,filters);append(panel,labelName);
            append(panel,assigned);append(panel,milestone);
            ContentDialog dialog;
            dialog.Title(box_value(L"筛选 · "+r.repo));
            ScrollViewer scroll;scroll.Content(panel);
            scroll.MaxHeight((std::max)(140.,Window::Current().Bounds().Height-230.));
            dialog.Content(scroll);
            dialog.PrimaryButtonText(L"应用");dialog.SecondaryButtonText(L"取消");
            if(co_await dialog.ShowAsync()==ContentDialogResult::Primary&&id==generation){
                auto text=prefix;
                if(!filters.Text().empty())text=text+L" "+filters.Text();
                if(!labelName.Text().empty())text=text+L" label:\""+labelName.Text()+L"\"";
                if(!assigned.Text().empty())text=text+L" assignee:"+assigned.Text();
                if(!milestone.Text().empty())text=text+L" milestone:\""+milestone.Text()+L"\"";
                r.arg=text+(mode.SelectedIndex()==1?L" is:closed":L" is:open");
                r.page=1;
                go(r);
            }
        }catch(hresult_error const& e){if(id==generation)failure(e.message());}
        modal=false;
    }
    fire_and_forget editIssue(S repo,S number,J item,S parent=L""){
        if(!canStart())co_return;
        int id=generation;
        modal=true;
        try{
            bool create=number.empty();
            ContentDialog dialog;
            dialog.Title(box_value(create?L"新建议题 · "+repo:L"编辑 #"+number));
            dialog.PrimaryButtonText(create?L"创建":L"保存");
            dialog.SecondaryButtonText(L"取消");
            auto panel=stack();
            auto title=input(L"标题",str(item,L"title"));
            auto body=input(L"正文 · Markdown",str(item,L"body"),true);
            auto tags=input(L"标签 · 每行一个",namesOf(item,L"labels",L"name",L"\r"),true);
            auto owners=input(L"负责人 · 用户名用逗号分隔",namesOf(item,L"assignees",L"login",L", "));
            auto milestone=obj(item,L"milestone");
            auto ms=input(L"里程碑编号 · 留空移除",milestone.HasKey(L"number")?to_hstring(num(milestone,L"number")):S());
            S key=L"issue/"+repo+L"/"+number+L"/"+parent;
            append(panel,title);append(panel,body);
            auto oldTitle=title.Text(),oldBody=body.Text(),oldTags=tags.Text(),oldOwners=owners.Text(),oldMs=ms.Text();
            co_await editor(panel,body,key,repo,title);
            append(panel,tags);append(panel,owners);append(panel,ms);
            append(panel,label(L"标签、负责人和里程碑需要仓库管理权限。请使用仓库中已有的名称或编号。",13));
            auto warning=label(L"");append(panel,warning);
            ScrollViewer scroller;scroller.Content(panel);
            scroller.MaxHeight((std::max)(140.,Window::Current().Bounds().Height-230.));
            dialog.Content(scroller);
            dialog.PrimaryButtonClick([=](auto&&,ContentDialogButtonClickEventArgs args){
                auto raw=ms.Text();std::wstring_view v(raw);
                bool invalid=!v.empty()&&(p1::number(v)<=0||!v.empty());
                if(p1::trim(title.Text()).empty()||invalid){
                    warning.Text(invalid?L"请输入正整数里程碑编号。":L"标题不能为空。");
                    args.Cancel(true);
                    if(invalid)ms.Focus(FocusState::Programmatic);else title.Focus(FocusState::Programmatic);
                }
            });
            if(co_await dialog.ShowAsync()==ContentDialogResult::Primary&&id==generation){
                J data;
                if(create||title.Text()!=oldTitle)data.SetNamedValue(L"title",JsonValue::CreateStringValue(title.Text()));
                if(create||body.Text()!=oldBody)data.SetNamedValue(L"body",JsonValue::CreateStringValue(body.Text()));
                if((create&&!tags.Text().empty())||tags.Text()!=oldTags)data.SetNamedValue(L"labels",listValues(tags.Text(),false));
                if((create&&!owners.Text().empty())||owners.Text()!=oldOwners)data.SetNamedValue(L"assignees",listValues(owners.Text(),true));
                if(ms.Text()!=oldMs){
                    auto raw=ms.Text();std::wstring_view v(raw);
                    data.SetNamedValue(L"milestone",raw.empty()?JsonValue::CreateNullValue():JsonValue::CreateNumberValue(p1::number(v)));
                }
                if(data.Size()){
                    loading.IsIndeterminate(true);
                    auto url=L"/repos/"+repo+L"/issues"+(create?S():L"/"+number);
                    auto response=co_await api.request(url,create?L"POST":L"PATCH",data.Stringify());
                    if(id==generation){
                        auto saved=J::Parse(response);clearDraft(key);
                        if(create&&!parent.empty()){
                            try{
                                co_await api.request(L"/repos/"+repo+L"/issues/"+parent+L"/sub_issues",L"POST",L"{\"sub_issue_id\":"+identifier(saved)+L"}");
                            }catch(hresult_error const& e){
                                loading.IsIndeterminate(false);
                                failure(L"已创建 #"+identifier(saved,L"number")+L"，关联失败，请使用关联已有子议题。"+e.message());
                                modal=false;co_return;
                            }
                        }
                        bool skipped=false;
                        for(auto key:{L"labels",L"assignees"})if(data.HasKey(key)){
                            auto actual=namesOf(saved,key,S(key)==L"labels"?L"name":L"login",L"\n");
                            auto values=p1::fields(actual,false);
                            if(values.size()!=data.GetNamedArray(key).Size())skipped=true;
                            for(auto value:data.GetNamedArray(key))
                                if(std::find(values.begin(),values.end(),std::wstring(value.GetString()))==values.end())skipped=true;
                        }
                        if(data.HasKey(L"milestone")&&num(obj(saved,L"milestone"),L"number")!=num(data,L"milestone"))skipped=true;
                        if(create){
                            S n=to_hstring(num(saved,L"number"));
                            go({L"issue",L"#"+n,repo,n});
                        }else render();
                        if(skipped)note(L"部分管理字段未被 GitHub 采用，请检查权限和输入。");
                    }
                }
            }
        }catch(hresult_error const& e){if(id==generation){loading.IsIndeterminate(false);failure(e.message());}}
        modal=false;
    }
    void issueControls(J j,Route r,S url){
        S owners=namesOf(j,L"assignees",L"login",L", ");
        J ms=obj(j,L"milestone");
        if(!owners.empty())note(L"负责人 · "+owners);
        if(ms.HasKey(L"number"))note(L"里程碑 #"+to_hstring(num(ms,L"number"))+L" · "+str(ms,L"title"));
        if(r.kind==L"issue"){
            row(L"编辑议题",L"标题、正文、标签、负责人、里程碑",[this,j,r]{editIssue(r.repo,r.arg,j);},Symbol::Edit);
            row(L"查看里程碑编号",L"",link({L"milestones",L"里程碑",r.repo}),Symbol::Calendar);
            bool locked=j.GetNamedBoolean(L"locked",false);
            command(locked?L"解锁讨论":L"锁定讨论",url+L"/lock",locked?L"DELETE":L"PUT",L"",L"",Symbol::Permissions);
        }
        reactions(j,url);
    }
    void reactions(J item,S url){
        auto summary=obj(item,L"reactions");
        S counts;
        auto kinds=reactionKeys();
        for(int i=0;i<8;++i){
            int n=num(summary,kinds[i]);
            if(n)counts=counts+reactionIcons()[i]+L" "+to_hstring(n)+L"    ";
        }
        row(L"表情回应",counts,[this,url,summary]{react(url+L"/reactions",summary);},Symbol::Emoji);
    }
    std::vector<S> reactionKeys(){return {L"+1",L"-1",L"laugh",L"hooray",L"confused",L"heart",L"rocket",L"eyes"};}
    std::vector<S> reactionIcons(){return {L"👍",L"👎",L"😄",L"🎉",L"😕",L"❤️",L"🚀",L"👀"};}
    fire_and_forget react(S path,J summary){
        if(!canStart())co_return;
        int id=generation;
        modal=true;
        try{
            auto keys=reactionKeys(),icons=reactionIcons();
            auto panel=stack();
            for(int i=0;i<8;++i)icons[i]=icons[i]+L"   "+keys[i]+L"    "+to_hstring(num(summary,keys[i]));
            auto type=choices(icons);
            append(panel,type);
            auto op=choices({L"添加回应",L"撤回我的回应"});
            append(panel,op);
            ContentDialog d;
            d.Title(box_value(L"表情回应"));d.Content(panel);
            d.PrimaryButtonText(L"确认");d.SecondaryButtonText(L"取消");
            if(co_await d.ShowAsync()==ContentDialogResult::Primary&&id==generation&&type.SelectedIndex()>=0){
                auto key=keys.at(type.SelectedIndex());
                loading.IsIndeterminate(true);
                if(op.SelectedIndex()==1){
                    S mine;
                    for(int page=1;mine.empty();++page){
                        auto data=co_await api.request(path+L"?content="+esc(key)+L"&per_page=100&page="+to_hstring(page));
                        if(id!=generation)break;
                        auto items=A::Parse(data);
                        for(auto v:items){
                            auto reaction=v.GetObject();
                            if(str(obj(reaction,L"user"),L"login")==api.user()&&str(reaction,L"content")==key){
                                mine=identifier(reaction);break;
                            }
                        }
                        if(items.Size()<100)break;
                    }
                    if(id==generation){
                        if(mine.empty())throw hresult_error(E_FAIL,L"没有找到你添加的这个回应。");
                        co_await api.request(path+L"/"+mine,L"DELETE");
                    }
                }else{
                    auto payload=json({{L"content",key}});
                    co_await api.request(path,L"POST",payload.Stringify());
                }
                if(id==generation)render();
            }
        }catch(hresult_error const& e){if(id==generation){loading.IsIndeterminate(false);failure(e.message());}}
        modal=false;
    }
    S identifier(J value,S key=L"id"){
        if(has(value,key,JsonValueType::Number))return to_hstring((uint64_t)value.GetNamedNumber(key));
        return str(value,key);
    }
    void commentTools(J j,Route r){
        quoteRow(j,r);
        bool review=r.kind==L"inline";
        auto id=identifier(j);
        if(id.empty())return;
        S base=L"/repos/"+r.repo;
        S endpoint=base+(review?L"/pulls/comments/":L"/issues/comments/")+id;
        if(review){
            S root=j.HasKey(L"in_reply_to_id")?identifier(j,L"in_reply_to_id"):id;
            command(L"回复该讨论",base+L"/pulls/"+r.arg+L"/comments/"+root+L"/replies",L"POST",L"body",L"",Symbol::Comment);
        }
        reactions(j,endpoint);
        if(!api.login.empty()&&api.user()==str(obj(j,L"user"),L"login")){
            row(L"编辑我的评论",L"",[this,j,endpoint]{change(L"编辑评论",endpoint,L"PATCH",L"body",L"",str(j,L"body"));},Symbol::Edit);
            command(L"删除我的评论",endpoint,L"DELETE",L"",L"",Symbol::Delete);
        }
    }
    void diffFile(J j,Route r){
        S path=str(j,L"filename"),patch=str(j,L"patch");
        J head;
        if(!J::TryParse(r.extra,head)){note(L"请从 PR 详情重新打开变更。");return;}
        auto source=str(head,L"repo"),branch=str(head,L"ref"),sha=str(head,L"sha");
        if(!source.empty()&&str(j,L"status")!=L"removed")
            row(path,L"查看或编辑 · "+branch,link({L"file",path,source,path,branch}),Symbol::Document);
        else note(path,16,true);
        if(patch.empty()){note(L"没有文本差异，文件可能为二进制或过大。");return;}
        auto lines=p1::lines(patch);
        if(!lines.empty()&&!sha.empty()){
            row(L"选择代码行并评论",path,[this,r,path,sha,patch]{
                auto data=json({{L"commit_id",sha},{L"path",path}});
                change(L"评论 · "+path,L"/repos/"+r.repo+L"/pulls/"+r.arg+L"/comments",L"POST",L"line",data.Stringify(),L"",patch);
            },Symbol::Comment);
        }
        sourceCode(patch,L"diff");
    }
