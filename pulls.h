IAsyncOperation<bool> ask(S title,StackPanel panel,S primary=L"确认"){
        ContentDialog d;d.Title(box_value(title));
        ScrollViewer sc;sc.Content(panel);
        sc.MaxHeight((std::max)(140.,Window::Current().Bounds().Height-230.));
        d.Content(sc);d.PrimaryButtonText(primary);d.SecondaryButtonText(L"取消");
        co_return co_await d.ShowAsync()==ContentDialogResult::Primary;
    }
    fire_and_forget newPull(S repo,S base=L"",S head=L""){
        if(!canStart())co_return;
        int id=generation;modal=true;
        try{
            S root=L"/repos/"+repo;
            if(base.empty())base=str(J::Parse(co_await api.request(root)),L"default_branch");
            if(id!=generation){modal=false;co_return;}
            auto fields=stack();
            auto from=input(L"源分支",head),to=input(L"目标分支",base);
            append(fields,from);append(fields,to);
            auto branches=A::Parse(co_await api.request(root+L"/branches?per_page=100"));
            std::vector<S> names={L"选择分支或直接输入名称"};
            for(auto item:branches)names.push_back(str(item.GetObject(),L"name"));
            for(auto field:{from,to}){
                auto box=choices(names);box.Header(field.Header());
                box.SelectionChanged([field](auto const& sender,auto&&){
                    auto b=sender.template as<ComboBox>();
                    if(b.SelectedIndex()>0)field.Text(unbox_value<S>(b.SelectedItem()));
                });append(fields,box);
            }
            if(id==generation&&co_await ask(repo,fields,L"比较分支")){
                head=S(p1::trim(from.Text()));base=S(p1::trim(to.Text()));
                if(head.empty()||base.empty()||head==base||head==L".."||base==L"..")
                    throw hresult_error(E_FAIL,L"请选择两个不同的分支。");
                S compare=root+L"/compare/"+esc(base)+L"..."+esc(head);
                auto diff=J::Parse(co_await api.request(compare));
                if(!num(diff,L"ahead_by"))throw hresult_error(E_FAIL,L"源分支没有新增提交。");
                auto panel=stack();
                auto title=input(L"标题",head),body=input(L"说明 · Markdown",L"",true);
                append(panel,title);append(panel,body);
                S key=L"pull/"+repo+L"/"+base+L"..."+head;
                co_await editor(panel,body,key,repo,title);
                CheckBox draft;draft.Content(box_value(L"创建为草稿"));append(panel,draft);
                append(panel,label(to_hstring(num(diff,L"ahead_by"))+L" 个新增提交 · 文件预览（最多 300 个）"));
                for(auto v:diff.GetNamedArray(L"files")){
                    auto file=v.GetObject();
                    append(panel,label(str(file,L"filename")+L"  +"+to_hstring(num(file,L"additions"))+L" −"+to_hstring(num(file,L"deletions")),14,true));
                    auto patch=str(file,L"patch");
                    if(!patch.empty()){
                        auto preview=label(L"",13);preview.FontFamily(FontFamily(L"Consolas"));
                        append(panel,button(L"展开或收起差异",[preview,patch]{preview.Text(preview.Text().empty()?patch:S());},true));
                        append(panel,preview);
                    }
                }
                if(id==generation&&co_await ask(head+L" → "+base,panel,L"创建 PR")){
                    if(p1::trim(title.Text()).empty())throw hresult_error(E_FAIL,L"标题不能为空。");
                    auto fresh=J::Parse(co_await api.request(compare));
                    if(str(fresh,L"permalink_url").empty()||str(fresh,L"permalink_url")!=str(diff,L"permalink_url"))throw hresult_error(E_FAIL,L"分支已更新，请重新比较。");
                    auto payload=json({{L"base",base},{L"head",head},{L"title",title.Text()},{L"body",body.Text()}});
                    payload.SetNamedValue(L"draft",JsonValue::CreateBooleanValue(draft.IsChecked().Value()));
                    auto created=J::Parse(co_await api.request(root+L"/pulls",L"POST",payload.Stringify()));
                    clearDraft(key);
                    S n=identifier(created,L"number");
                    if(id==generation)go({L"pr",L"#"+n,repo,n});
                }
            }
        }catch(hresult_error const& e){if(id==generation)failure(e.message());}
        modal=false;
    }
    fire_and_forget managePull(Route r,J pr,S op){
        if(!canStart())co_return;
        int id=generation;modal=true;
        try{
            auto panel=stack();
            S root=L"/repos/"+r.repo,path=root+L"/pulls/"+r.arg;
            J head=obj(pr,L"head"),source=obj(head,L"repo");
            S branch=str(head,L"ref"),sha=str(head,L"sha");
            if(op==L"request"){
                auto users=input(L"用户名 · 逗号分隔"),teams=input(L"团队 slug · 逗号分隔");
                append(panel,users);append(panel,teams);
                if(co_await ask(L"请求审查",panel)){
                    J payload;
                    auto u=listValues(users.Text(),true),t=listValues(teams.Text(),true);
                    if(!u.Size()&&!t.Size())throw hresult_invalid_argument();
                    payload.SetNamedValue(L"reviewers",u);payload.SetNamedValue(L"team_reviewers",t);
                    co_await api.request(path+L"/requested_reviewers",L"POST",payload.Stringify());
                }
            }else if(op==L"merge"){
                auto current=J::Parse(co_await api.request(path));
                if(!current.GetNamedBoolean(L"mergeable",false)||current.GetNamedBoolean(L"draft",false)||
                    str(obj(current,L"head"),L"sha")!=sha||str(obj(current,L"base"),L"ref")!=str(obj(pr,L"base"),L"ref"))
                    throw hresult_error(E_FAIL,L"分支已变化、存在冲突、仍为草稿或正在计算合并状态。请刷新检查。");
                std::vector<S> methods;
                J repo=obj(obj(current,L"base"),L"repo");
                for(S m:{L"merge",L"squash",L"rebase"})
                    if(repo.GetNamedBoolean(m==L"merge"?S(L"allow_merge_commit"):L"allow_"+m+L"_merge",true))methods.push_back(m);
                if(methods.empty())throw hresult_error(E_FAIL,L"此仓库未允许合并。");
                auto method=choices(methods);
                append(panel,label(str(head,L"label")+L" → "+str(obj(current,L"base"),L"label")));
                append(panel,label(L"当前状态 · "+str(current,L"mergeable_state")+L"。分支规则由 GitHub 最终校验。"));
                append(panel,method);
                if(co_await ask(L"合并 #"+r.arg,panel,L"合并")){
                    auto payload=json({{L"sha",sha},{L"merge_method",methods.at(method.SelectedIndex())}});
                    auto result=J::Parse(co_await api.request(path+L"/merge",L"PUT",payload.Stringify()));
                    if(!result.GetNamedBoolean(L"merged",false))throw hresult_error(E_FAIL,str(result,L"message"));
                }
            }else if(op==L"delete"){
                auto name=str(source,L"full_name");
                append(panel,label(name+L" · "+branch+L"\n将删除远端分支，此操作不能撤销。"));
                if(co_await ask(L"删除已合并的源分支？",panel,L"删除分支")){
                    if(!p1::repository(name)||branch.empty()||!pr.GetNamedBoolean(L"merged",false))throw hresult_invalid_argument();
                    auto target=L"/repos/"+name;
                    auto ref=J::Parse(co_await api.request(target+L"/branches/"+esc(branch)));
                    if(str(obj(ref,L"commit"),L"sha")!=sha||ref.GetNamedBoolean(L"protected",true)||
                        str(J::Parse(co_await api.request(target)),L"default_branch")==branch)
                        throw hresult_error(E_FAIL,L"无法删除受保护、默认或已更新的分支。");
                    co_await api.request(target+L"/git/refs/heads/"+pathEncode(branch),L"DELETE");
                }
            }else{
                auto vars=json({{L"id",str(pr,L"node_id")}});
                if(co_await ask(op==L"ready"?L"标为可审查？":L"转换为草稿？",panel))
                    co_await graph(op==L"ready"?L"mutation($id:ID!){markPullRequestReadyForReview(input:{pullRequestId:$id}){pullRequest{id}}}":
                        L"mutation($id:ID!){convertPullRequestToDraft(input:{pullRequestId:$id}){pullRequest{id}}}",vars);
            }
            if(id==generation)render();
        }catch(hresult_error const& e){if(id==generation)failure(e.message());}
        modal=false;
    }

    IAsyncOperation<J> pending(S node){
        auto vars=json({{L"id",node},{L"author",api.user()}});
        auto data=co_await graph(LR"(query($id:ID!,$author:String!){node(id:$id){... on PullRequest{
            reviews(first:1,states:[PENDING],author:$author){nodes{id fullDatabaseId commit{oid} comments{totalCount}}}}}})",vars);
        auto nodes=obj(obj(data,L"node"),L"reviews").GetNamedArray(L"nodes");
        co_return nodes.Size()?nodes.GetObjectAt(0):J{};
    }
    IAsyncAction stageLine(S pr,J current,J data){
        auto review=co_await pending(str(current,L"node_id"));
        auto sha=str(data,L"commit_id");
        data.Remove(L"commit_id");
        if(!review.Size()){
            A comments;comments.Append(data);
            auto payload=json({{L"commit_id",sha}});payload.SetNamedValue(L"comments",comments);
            co_await api.request(pr+L"/reviews",L"POST",payload.Stringify());
        }else{
            if(str(obj(review,L"commit"),L"oid")!=sha)throw hresult_error(E_FAIL,L"待提交审查对应较早的提交，请先处理原审查。");
            if(data.HasKey(L"start_line")){
                data.SetNamedValue(L"startLine",data.GetNamedValue(L"start_line"));data.Remove(L"start_line");
                data.SetNamedValue(L"startSide",data.GetNamedValue(L"start_side"));data.Remove(L"start_side");
            }
            data.SetNamedValue(L"pullRequestReviewId",JsonValue::CreateStringValue(str(review,L"id")));
            J vars;vars.SetNamedValue(L"input",data);
            co_await graph(L"mutation($input:AddPullRequestReviewThreadInput!){addPullRequestReviewThread(input:$input){thread{id}}}",vars);
        }
    }
    fire_and_forget reviewPage(Route r,int id){
        if(api.token.empty()||api.offlineOnly){note(L"请登录并联网后查看审查。");co_return;}
        auto status=label(L"加载中…");add(status);
        try{
            if(r.kind==L"pending"){
                auto review=co_await pending(r.extra);
                if(id!=generation)co_return;
                status.Text(review.Size()?L"待提交评论 · "+identifier(obj(review,L"comments"),L"totalCount"):S(L"暂无待提交审查。在文件变更中选择代码行并勾选暂存。"));
                auto base=L"/repos/"+r.repo+L"/pulls/"+r.arg+L"/reviews";
                S path=base;
                if(review.Size()){
                    note(L"对应提交 · "+str(obj(review,L"commit"),L"oid"));
                    auto key=identifier(review,L"fullDatabaseId");if(!p2::positive(key))throw hresult_invalid_argument();
                    path=base+L"/"+key;
                    command(L"放弃整份待提交审查",path,L"DELETE",L"",L"",Symbol::Delete);
                    row(L"查看暂存评论",L"",link({L"pendingLines",L"暂存评论",r.repo,r.arg,key}),Symbol::Comment);
                    path=path+L"/events";
                }
                for(S event:{L"COMMENT",L"APPROVE",L"REQUEST_CHANGES"}){
                    S title=event==L"COMMENT"?L"仅评论":event==L"APPROVE"?L"批准更改":L"要求修改";
                    command(L"提交审查 · "+title,path,L"POST",L"review",event);
                }
                co_return;
            }
            bool files=r.kind==L"viewed";
            auto vars=json({{L"id",r.arg}});
            if(!r.extra.empty())vars.SetNamedValue(L"after",JsonValue::CreateStringValue(r.extra));
            if(r.kind==L"reviewThread"){
                auto result=co_await graph(LR"(query($id:ID!,$after:String){node(id:$id){... on PullRequestReviewThread{
                    path line pullRequest{number} comments(first:20,after:$after){pageInfo{hasNextPage endCursor}
                    nodes{fullDatabaseId body url author{login} createdAt diffHunk replyTo{fullDatabaseId}}}}}})",vars);
                if(id!=generation)co_return;
                auto thread=result.GetNamedObject(L"node"),conn=thread.GetNamedObject(L"comments");
                status.Text(str(thread,L"path")+L" · "+identifier(thread,L"line"));
                bool first=true;
                for(auto v:conn.GetNamedArray(L"nodes")){
                    auto comment=v.GetObject();
                    if(first)sourceCode(str(comment,L"diffHunk"),L"diff");
                    first=false;discussionBody(comment);
                    auto root=comment.HasKey(L"replyTo")&&has(comment,L"replyTo",JsonValueType::Object)?obj(comment,L"replyTo"):comment;
                    auto key=identifier(root,L"fullDatabaseId");
                    if(p2::positive(key)){
                        auto path=L"/repos/"+r.repo+L"/pulls/"+identifier(obj(thread,L"pullRequest"),L"number")+L"/comments/"+key+L"/replies";
                        command(L"回复会话",path,L"POST",L"body",L"",Symbol::Comment);
                    }
                }
                auto page=obj(conn,L"pageInfo");
                if(page.GetNamedBoolean(L"hasNextPage",false)){r.extra=str(page,L"endCursor");row(L"下一页",L"",link(r));}
                co_return;
            }
            auto data=co_await graph(files?LR"(query($id:ID!,$after:String){node(id:$id){... on PullRequest{
                files(first:20,after:$after){pageInfo{hasNextPage endCursor} nodes{path viewerViewedState}}}}})":
                LR"(query($id:ID!,$after:String){node(id:$id){... on PullRequest{
                reviewThreads(first:20,after:$after){pageInfo{hasNextPage endCursor}
                nodes{id path line isResolved viewerCanResolve viewerCanUnresolve comments(first:1){totalCount nodes{body url author{login}}}}}}}})",vars);
            if(id!=generation)co_return;
            auto conn=obj(data,L"node").GetNamedObject(files?L"files":L"reviewThreads");
            auto nodes=conn.GetNamedArray(L"nodes");status.Text(nodes.Size()?L"":L"暂无内容");
            for(auto v:nodes){
                auto j=v.GetObject();S path=str(j,L"path");
                if(files){
                    bool read=str(j,L"viewerViewedState")==L"VIEWED";
                    row(path,read?L"已查看 · 取消标记":L"标为已查看",[this,r,path,read]{reviewMark(r.arg,path,read);},read?Symbol::Accept:Symbol::Document);
                }else{
                    bool done=j.GetNamedBoolean(L"isResolved",false);
                    auto comments=obj(j,L"comments");
                    note(path+L"  "+identifier(j,L"line")+(done?L" · 已解决":L" · 未解决"),16,true);
                    for(auto first:comments.GetNamedArray(L"nodes")){
                        auto item=first.GetObject();markdownText(str(item,L"body"),str(item,L"url"));
                        row(L"查看完整会话",identifier(comments,L"totalCount")+L" 条评论",link({L"reviewThread",L"审查会话",r.repo,str(j,L"id")}),Symbol::Comment);
                    }
                    if(j.GetNamedBoolean(done?L"viewerCanUnresolve":L"viewerCanResolve",false))
                        row(done?L"重新打开会话":L"解决会话",L"",[this,j,done]{reviewMark(str(j,L"id"),L"",done);},Symbol::Accept);
                }
            }
            auto page=obj(conn,L"pageInfo");
            if(page.GetNamedBoolean(L"hasNextPage",false)){r.extra=str(page,L"endCursor");row(L"下一页",L"",link(r));}
        }catch(hresult_error const& e){if(id==generation)status.Text(e.message());}
    }
    fire_and_forget reviewMark(S node,S path,bool undo){
        if(!canStart())co_return;
        modal=true;int id=generation;
        try{
            auto vars=json({{L"id",node}});
            S q;
            if(path.empty())q=undo?L"mutation($id:ID!){unresolveReviewThread(input:{threadId:$id}){thread{id}}}":
                L"mutation($id:ID!){resolveReviewThread(input:{threadId:$id}){thread{id}}}";
            else{
                vars.SetNamedValue(L"path",JsonValue::CreateStringValue(path));
                q=undo?L"mutation($id:ID!,$path:String!){unmarkFileAsViewed(input:{pullRequestId:$id,path:$path}){clientMutationId}}":
                    L"mutation($id:ID!,$path:String!){markFileAsViewed(input:{pullRequestId:$id,path:$path}){clientMutationId}}";
            }
            co_await graph(q,vars);if(id==generation)render();
        }catch(hresult_error const& e){if(id==generation)failure(e.message());}
        modal=false;
    }
    void pullTools(Route r,J j,bool open,bool merged){
        auto node=str(j,L"node_id");
        row(L"审查会话",L"查看、解决或重新打开",link({L"threads",L"审查会话",r.repo,node}),Symbol::Comment);
        row(L"文件查看进度",L"标记已查看的文件",link({L"viewed",L"文件查看进度",r.repo,node}),Symbol::List);
        if(open){
            row(L"继续或提交审查",L"暂存评论、批准、要求修改、放弃审查",link({L"pending",L"代码审查",r.repo,r.arg,node}),Symbol::Edit);
            row(L"请求审查",namesOf(j,L"requested_reviewers",L"login",L", "),[this,r,j]{managePull(r,j,L"request");},Symbol::People);
            bool draft=j.GetNamedBoolean(L"draft",false);
            row(draft?L"标为可审查":L"转换为草稿",L"",[this,r,j,draft]{managePull(r,j,draft?L"ready":L"draft");},Symbol::Edit);
            if(!draft)row(L"合并选项",str(j,L"mergeable_state"),[this,r,j]{managePull(r,j,L"merge");},Symbol::Switch);
        }else if(merged&&!str(obj(obj(j,L"head"),L"repo"),L"full_name").empty())
            row(L"删除已合并的源分支",str(obj(j,L"head"),L"label"),[this,r,j]{managePull(r,j,L"delete");},Symbol::Delete);
    }
