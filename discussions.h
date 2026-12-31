IAsyncOperation<J> graph(S query,J vars){
        if(api.token.empty()||api.offlineOnly)throw hresult_access_denied();
        auto message=json({{L"query",query}});
        message.SetNamedValue(L"variables",vars);
        auto text=co_await api.request(L"",L"POST",message.Stringify());
        J result=J::Parse(text);
        if(has(result,L"errors",JsonValueType::Array)&&result.GetNamedArray(L"errors").Size())
            throw hresult_error(E_FAIL,str(result.GetNamedArray(L"errors").GetObjectAt(0),L"message"));
        co_return result.GetNamedObject(L"data");
    }
    fire_and_forget postDiscussion(Route r,S discussion,S reply=L"",J categories=nullptr){
        if(!canStart())co_return;
        modal=true;
        int id=generation;
        try{
            ContentDialog d;
            auto panel=stack();
            auto title=input(L"标题"),body=input(L"正文 · Markdown",L"",true);
            ComboBox category;
            std::vector<S> ids,names;
            if(categories){
                for(auto v:categories.GetNamedArray(L"nodes")){
                    auto c=v.GetObject();
                    ids.push_back(str(c,L"id"));names.push_back(str(c,L"name"));
                }
                if(ids.empty())throw hresult_error(E_FAIL,L"没有可用的分类。");
                auto i=std::find(ids.begin(),ids.end(),r.arg);
                category=choices(names,i==ids.end()?0:int(i-ids.begin()));
                category.Header(box_value(L"分类"));
                append(panel,category);append(panel,title);
            }
            append(panel,body);
            S key=L"discussion/"+discussion+L"/"+reply;
            co_await editor(panel,body,key,r.repo,title);
            ScrollViewer scroll;scroll.Content(panel);
            scroll.MaxHeight((std::max)(140.,Window::Current().Bounds().Height-230.));
            d.Title(box_value(categories?L"发起讨论":reply.empty()?L"发表评论":L"回复评论"));
            d.Content(scroll);d.PrimaryButtonText(L"发布");d.SecondaryButtonText(L"取消");
            d.PrimaryButtonClick([title,body,create=bool(categories)](auto&&,ContentDialogButtonClickEventArgs const& e){
                if(p1::trim(body.Text()).empty()||(create&&p1::trim(title.Text()).empty())){
                    body.Header(box_value(L"请填写所有字段"));e.Cancel(true);
                }
            });
            if(co_await d.ShowAsync()==ContentDialogResult::Primary&&id==generation){
                J fields=json({{L"body",body.Text()}});
                S query;
                if(categories){
                    fields.SetNamedValue(L"title",JsonValue::CreateStringValue(title.Text()));
                    fields.SetNamedValue(L"repositoryId",JsonValue::CreateStringValue(discussion));
                    fields.SetNamedValue(L"categoryId",JsonValue::CreateStringValue(ids.at(category.SelectedIndex())));
                    query=L"mutation($input:CreateDiscussionInput!){createDiscussion(input:$input){discussion{number}}}";
                }else{
                    fields.SetNamedValue(L"discussionId",JsonValue::CreateStringValue(discussion));
                    if(!reply.empty())fields.SetNamedValue(L"replyToId",JsonValue::CreateStringValue(reply));
                    query=L"mutation($input:AddDiscussionCommentInput!){addDiscussionComment(input:$input){comment{id}}}";
                }
                J vars;vars.SetNamedValue(L"input",fields);
                auto data=co_await graph(query,vars);clearDraft(key);
                if(id==generation){
                    if(categories){
                        auto n=to_hstring(num(obj(obj(data,L"createDiscussion"),L"discussion"),L"number"));
                        go({L"discussion",L"#"+n,r.repo,n});
                    }else render();
                }
            }
        }catch(hresult_error const& e){if(id==generation)failure(e.message());}
        modal=false;
    }
    fire_and_forget answer(S comment,bool mark){
        if(!canStart())co_return;
        modal=true;int id=generation;
        try{
            ContentDialog d;
            d.Title(box_value(mark?L"将这条评论标为答案？":L"取消答案标记？"));
            d.PrimaryButtonText(L"确定");d.SecondaryButtonText(L"取消");
            if(co_await d.ShowAsync()==ContentDialogResult::Primary&&id==generation){
                auto vars=json({{L"id",comment}});
                co_await graph(mark?L"mutation($id:ID!){markDiscussionCommentAsAnswer(input:{id:$id}){discussion{id}}}":
                    L"mutation($id:ID!){unmarkDiscussionCommentAsAnswer(input:{id:$id}){discussion{id}}}",vars);
                if(id==generation)render();
            }
        }catch(hresult_error const& e){if(id==generation)failure(e.message());}
        modal=false;
    }
    void discussionBody(J item){
        note((item.GetNamedBoolean(L"isAnswer",false)?S(L"✓ 已采纳   "):S())+
            str(obj(item,L"author"),L"login")+L" · "+S(std::wstring_view(str(item,L"createdAt")).substr(0,10)),15,true);
        markdownText(str(item,L"body"),str(item,L"url"));
    }
    fire_and_forget discussionPage(Route r,int id){
        bool listing=r.kind==L"discussions",replies=r.kind==L"replies";
        auto url=api.web()+L"/"+r.repo+L"/discussions"+(listing||replies?S():L"/"+r.arg);
        row(L"在浏览器打开",r.repo,[this,url]{browse(url);},Symbol::Link);
        if(api.token.empty()){row(L"登录后读取讨论",L"需要 GitHub GraphQL 访问权限",link(tabs[4]),Symbol::Contact);co_return;}
        if(api.offlineOnly){note(L"讨论需要联网。");co_return;}
        auto status=label(L"正在加载讨论…");status.Margin({20,6,20,6});add(status);
        try{
            J vars;
            S query;
            if(!replies){
                std::wstring_view repo(r.repo);
                vars=json({{L"owner",S(repo.substr(0,repo.find('/')))},{L"name",tail(r.repo)}});
            }
            if(!r.extra.empty())vars.SetNamedValue(L"after",JsonValue::CreateStringValue(r.extra));
            if(listing){
                if(!r.arg.empty())vars.SetNamedValue(L"category",JsonValue::CreateStringValue(r.arg));
                query=LR"(query($owner:String!,$name:String!,$after:String,$category:ID){
                    repository(owner:$owner,name:$name){id discussionCategories(first:100){nodes{id name}}
                    discussions(first:20,after:$after,categoryId:$category,orderBy:{field:UPDATED_AT,direction:DESC}){
                    pageInfo{hasNextPage endCursor} nodes{title number isAnswered category{name} comments{totalCount} author{login}}}}})";
            }else if(replies){
                vars.SetNamedValue(L"id",JsonValue::CreateStringValue(r.arg));
                query=LR"(query($id:ID!,$after:String){node(id:$id){... on DiscussionComment{
                    body url author{login} createdAt discussion{id}
                    replies(first:20,after:$after){pageInfo{hasNextPage endCursor}
                    nodes{body url author{login} createdAt}}}}})";
            }else{
                if(!p2::positive(r.arg)||r.arg.size()>9)throw hresult_invalid_argument();
                vars.SetNamedValue(L"number",JsonValue::CreateNumberValue(_wtoi(r.arg.c_str())));
                query=LR"(query($owner:String!,$name:String!,$number:Int!,$after:String){
                    repository(owner:$owner,name:$name){discussion(number:$number){id title body url createdAt author{login}
                    comments(first:20,after:$after){pageInfo{hasNextPage endCursor}
                    nodes{id body url createdAt author{login} isAnswer viewerCanMarkAsAnswer viewerCanUnmarkAsAnswer replies{totalCount}}}}}})";
            }
            auto data=co_await graph(query,vars);
            if(id!=generation)co_return;
            status.Visibility(Visibility::Collapsed);
            auto repo=obj(data,L"repository");
            auto item=replies?obj(data,L"node"):listing?repo:obj(repo,L"discussion");
            auto conn=item.GetNamedObject(listing?L"discussions":replies?L"replies":L"comments");
            auto key=str(replies?obj(item,L"discussion"):item,L"id");
            if(listing){
                auto cats=item.GetNamedObject(L"discussionCategories");
                row(L"发起讨论",L"选择分类并发布",[this,r,key,cats]{postDiscussion(r,key,L"",cats);},Symbol::Add);
                std::vector<S> names={L"所有分类"},ids={L""};
                int selected=0;
                for(auto val:cats.GetNamedArray(L"nodes")){
                    auto c=val.GetObject();names.push_back(str(c,L"name"));ids.push_back(str(c,L"id"));
                    if(ids.back()==r.arg)selected=int(ids.size()-1);
                }
                auto box=choices(names,selected);box.Margin({20,6,20,6});
                box.SelectionChanged([this,r,ids,selected](auto const& sender,auto&&){
                    int i=sender.template as<ComboBox>().SelectedIndex();
                    if(i>=0&&i!=selected)go({L"discussions",L"讨论",r.repo,ids[i]});
                });add(box);
            }else{
                if(!replies)note(str(item,L"title"),22,true);
                discussionBody(item);
                row(replies?L"回复评论":L"发表评论",L"",[this,r,key,replies]{postDiscussion(r,key,replies?r.arg:S());},Symbol::Comment);
            }
            auto nodes=conn.GetNamedArray(L"nodes");
            if(!nodes.Size())note(L"暂无内容");
            for(auto v:nodes){
                auto c=v.GetObject();
                if(listing){
                    S n=to_hstring(num(c,L"number"));
                    row(str(c,L"title"),str(obj(c,L"category"),L"name")+L" · "+str(obj(c,L"author"),L"login")+L" · "+
                        to_hstring(num(obj(c,L"comments"),L"totalCount"))+L" 条评论"+(c.GetNamedBoolean(L"isAnswered",false)?L" · 已解答":L""),
                        link({L"discussion",L"#"+n,r.repo,n}),Symbol::Comment);
                }else{
                    discussionBody(c);
                    if(!replies){
                        S cid=str(c,L"id");
                        row(L"查看回复或参与讨论",to_hstring(num(obj(c,L"replies"),L"totalCount"))+L" 条回复",
                            link({L"replies",L"回复",r.repo,cid}),Symbol::Message);
                        bool mark=c.GetNamedBoolean(L"viewerCanMarkAsAnswer",false);
                        if(mark||c.GetNamedBoolean(L"viewerCanUnmarkAsAnswer",false))
                            row(mark?L"标为答案":L"取消答案标记",L"",[this,cid,mark]{answer(cid,mark);},Symbol::Accept);
                    }
                }
            }
            auto info=obj(conn,L"pageInfo");
            if(info.GetNamedBoolean(L"hasNextPage",false)){
                r.extra=str(info,L"endCursor");row(L"下一页",L"",link(r),Symbol::Forward);
            }
        }catch(hresult_error const& e){
            if(id==generation){
                status.Visibility(Visibility::Visible);status.Text(L"无法读取讨论 · "+e.message());
                row(L"重试",L"请确认服务器支持讨论且账号有访问权限",[this]{render();},Symbol::Refresh);
            }
        }
    }
