S prepare(Route r){
        S k=r.kind,base=L"/repos/"+r.repo;
        if(k==L"projects"||k==L"project"||k==L"board"||k==L"projectItem"){projectPage(r,generation);return L"";}
        if(k==L"deployments"){deployments(r,generation);return L"";}
        if(k==L"artifacts")return base+L"/actions/runs/"+r.arg+L"/artifacts";
        if(k==L"release")return base+L"/releases/"+r.arg;
        if(k==L"commit")return base+L"/commits/"+esc(r.arg)+L"?per_page=20&page="+to_hstring(r.page);
        if(k==L"commitComments"){
            auto comments=base+L"/commits/"+esc(r.arg)+L"/comments";
            command(L"添加提交评论",comments,L"POST",L"body",L"",Symbol::Comment);
            return comments;
        }
        if(k==L"tree"&&!r.extra.empty()&&!revisionRef(r.extra)){
            row(L"新建文件",r.extra+L" · /"+r.arg,[this,r]{writeFile(r,L"new");},Symbol::Add);
        }
        if(k==L"reviewThread"||k==L"pending"||k==L"threads"||k==L"viewed"){reviewPage(r,generation);return L"";}
        if(k==L"pendingLines")return base+L"/pulls/"+r.arg+L"/reviews/"+r.extra+L"/comments";
        if(k==L"timeline")return base+L"/issues/"+r.arg+L"/timeline";
        if(k==L"children"){
            templateLink(r.repo,r.arg);
            row(L"关联已有子议题",L"",[this,r]{attachChild(r);},Symbol::Add);
            return base+L"/issues/"+r.arg+L"/sub_issues";
        }
        if(k==L"templates"){templates(r,generation);return L"";}
        if(k==L"savedInbox"){savedInbox(generation);return L"";}
        if(k==L"joblog"){jobLog(r,generation);return L"";}
        if(k==L"runs"||k==L"run"||k==L"workflows"||k==L"jobs")return workflowPage(r);
        if(k==L"device"){device(r,generation);return L"";}
        if(k==L"oauth"){oauthPage(r);return L"";}
        if(k==L"pat"){patPage(r.repo);return L"";}
        if(k==L"accounts"){accounts();return L"";}
        if(k==L"library"){library(generation);return L"";}
        if(k==L"enterprise"){enterprise();return L"";}
        if(k==L"discussions"||k==L"discussion"||k==L"replies"){discussionPage(r,generation);return L"";}
        if(k==L"login"){account(r.repo.empty()?S(L"github.com"):r.repo);return L"";}
        if((k==L"me"||k==L"inbox")&&api.login.empty()){account();return L"";}
        if(k==L"me"||k==L"home"){
            row(L"离线阅读",api.offlineOnly?L"仅离线 · 点击恢复联网":L"已访问的页面",link({L"library",L"离线阅读"}),Symbol::Download);
        }
        if(k==L"me"){
            row(L"账号管理",api.login,link({L"accounts",L"账号管理"}),Symbol::People);
        }
        if(k==L"home"){
            note(L"我的工作",22,true);
            if(api.login.empty())row(L"登录 GitHub",L"同步你的议题、拉取请求和通知",link(tabs[4]),Symbol::Contact);
            else{
                row(L"分配给我的议题",L"",link({L"issues",L"我的议题",L"",L"is:open is:issue assignee:@me",L"issues"}),Symbol::Comment);
                row(L"我的拉取请求",L"",link({L"issues",L"我的拉取请求",L"",L"is:open is:pr author:@me",L"issues"}),Symbol::Switch);
                row(L"等待我审查",L"",link({L"issues",L"等待我审查",L"",L"is:open is:pr review-requested:@me",L"issues"}),Symbol::Accept);
                projectEntry(L"我的项目",L"");
                row(L"我的仓库",api.login,link({L"repos",L"我的仓库"}),Symbol::Library);
                row(L"星标仓库",L"",link({L"stars",L"星标仓库"}),Symbol::Favorite);
            }
            row(L"搜索 GitHub",L"仓库、用户、议题和代码",link(tabs[3]),Symbol::Find);
            note(api.login.empty()?L"热门仓库":L"最近更新的仓库",20,true);
            return api.login.empty()?L"/search/repositories?q=stars%3A%3E10000&sort=stars":L"/user/repos?sort=updated";
        }
        if(k==L"explore"){
            note(L"按语言探索",21,true);
            for(S lang:{L"C++",L"C#",L"Rust",L"Python",L"TypeScript"})
                row(lang,L"",link({L"search",lang,L"",L"language:"+lang+L" stars:>1000",L"repositories"}),Symbol::Find);
            note(L"近期更新 · 超过 2,000 星",19,true);
            return L"/search/repositories?q=stars%3A%3E2000&sort=updated";
        }
        if(k==L"search"){
            searchBar(r);
            if(r.repo.empty())row(L"打开 GitHub 链接",api.host,[this]{pasteLink();},Symbol::Link);
        }
        if(k==L"issues"&&!r.repo.empty()){
            bool closed=std::wstring_view(r.arg).ends_with(L"is:closed");
            auto other=r;other.page=1;
            auto query=std::wstring_view(r.arg);
            other.arg=S(query.substr(0,query.rfind(' ')))+(closed?L" is:open":L" is:closed");
            row(closed?L"查看开放项":L"查看已关闭项",L"",link(other),Symbol::List);
            row(L"按条件筛选",r.arg,[this,r]{issueFilter(r);},Symbol::Filter);
            if(query.find(L"is:pr")!=query.npos)row(L"创建拉取请求",L"",[this,r]{newPull(r.repo);},Symbol::Add);
            if(query.find(L"is:issue")!=query.npos){
                templateLink(r.repo);
                row(L"里程碑",L"",link({L"milestones",L"里程碑",r.repo}),Symbol::Calendar);
            }
        }
        if(k==L"milestones")return base+L"/milestones?state=all";
        if(k==L"search"||k==L"issues"){
            if(r.arg.empty())return L"";
            if(r.extra==L"code"&&api.token.empty()){account();return L"";}
            S q=r.arg;
            if(k==L"search"&&!r.repo.empty()&&r.extra!=L"users")q=q+L" repo:"+r.repo;
            return L"/search/"+r.extra+L"?q="+esc(q);
        }
        if(k==L"inbox"||k==L"filters"){
            return inboxControls(r);
        }
        if(k==L"me"){
            row(L"退出并移除当前账号",api.login,[this]{forget(api.login);},Symbol::LeaveChat);
            row(L"星标仓库",L"",link({L"stars",L"星标仓库"}),Symbol::Favorite);
            row(L"我的组织",L"",link({L"orgs",L"我的组织"}),Symbol::People);
            return L"/user";
        }
        if(k==L"user")return L"/users/"+esc(r.arg);
        if(k==L"orgs")return L"/user/orgs";
        if(k==L"repos")return r.arg.empty()?L"/user/repos?sort=updated":L"/users/"+esc(r.arg)+L"/repos?sort=updated";
        if(k==L"stars")return L"/user/starred";
        if(k==L"repo")return base;
        if(k==L"tree"||k==L"file")return base+L"/contents/"+pathEncode(r.arg)+(r.extra.empty()?S():L"?ref="+esc(r.extra));
        if(k==L"readme")return base+L"/readme";
        if(k==L"issue"||k==L"pr")return base+(k==L"pr"?L"/pulls/":L"/issues/")+r.arg;
        if(k==L"inline")return base+L"/pulls/"+r.arg+L"/comments";
        if(k==L"diff"||k==L"reviews")return base+L"/pulls/"+r.arg+(k==L"diff"?L"/files":L"/reviews");
        return base+L"/"+k;
    }
    void display(J j,Route r){
        S k=r.kind;
        if(k==L"artifacts")artifactRow(j,r);
        else if(k==L"commitComments")commitComment(j,r);
        else if(k==L"timeline")timeline(j,r);
        else if(k==L"children")childRow(j,r);
        else if(k==L"pendingLines"){note(str(j,L"path")+L" · "+identifier(j,L"line"),15,true);markdownText(str(j,L"body"));}
        else if(k==L"inbox")thread(j);
        else if(k==L"runs"||k==L"workflows"||k==L"jobs")showWorkflow(j,r);
        else if(k==L"milestones")row(L"#"+identifier(j,L"number")+L"   "+str(j,L"title"),str(j,L"state"),[this,j]{browse(str(j,L"html_url"));},Symbol::Calendar);
        else if(k==L"tree")fileRow(j,r);
        else if(k==L"branches"){
            S name=str(j,L"name");
            row(name,L"",link({L"tree",name,r.repo,L"",name}),Symbol::Folder);
            row(L"从此分支创建 PR",name,[this,r,name]{newPull(r.repo,L"",name);},Symbol::Add);
        }else if(k==L"reviews"||k==L"comments"||k==L"inline"){
            note(str(obj(j,L"user"),L"login")+L"   "+str(j,L"state")+L"   "+date(j),15,true);
            if(k==L"inline")sourceCode(str(j,L"path")+L"\n"+str(j,L"diff_hunk"),L"diff");
            markdownText(str(j,L"body"),str(j,L"html_url"));
            if(k!=L"reviews")commentTools(j,r);
        }else if(k==L"diff"){
            diffFile(j,r);
        }else if(k==L"commits"||k==L"releases"){
            auto commit=obj(j,L"commit");
            if(k==L"commits"){
                auto author=obj(commit,L"author");
                row(S(p4::subject(str(commit,L"message"))),str(author,L"name")+L" · "+str(author,L"date"),
                    link({L"commit",L"提交详情",r.repo,str(j,L"sha")}),Symbol::Document);
            }else row(str(j,L"tag_name"),str(j,L"name")+L" · "+str(j,L"published_at"),
                link({L"release",L"发布详情",r.repo,identifier(j)}),Symbol::Download);
        }else if(k==L"orgs"||r.extra==L"users"){
            auto user=str(j,L"login");
            row(user,str(j,L"type"),link({L"user",user,L"",user}),Symbol::Contact,str(j,L"avatar_url"));
        }else if(k==L"issues"||r.extra==L"issues")issueRow(j,r.repo);
        else if(r.extra==L"code"){
            S repo=str(obj(j,L"repository"),L"full_name"),path=str(j,L"path");
            row(path,repo,link({L"file",path,repo,path,str(obj(j,L"repository"),L"default_branch")}),Symbol::Document);
        }else repoRow(j);
    }
    fire_and_forget render(){
        int id=++generation;
        anchors.clear();
        auto r=history.back();
        S k=r.kind;
        list.Items().Clear();
        heading.Text(api.offlineOnly?r.title+L" · 离线":r.title);
        previous.IsEnabled(history.size()>1);
        for(int i=0;i<(int)tabs.size();++i)if(history.front().kind==tabs[i].kind){
            if(modern)modern.SelectedItem(destinations[i]);
            else nav.SelectedIndex(i);
            break;
        }
        loading.IsIndeterminate(true);
        try{
            S url=prepare(r);
            if(url.empty()){loading.IsIndeterminate(false);co_return;}
            bool single=k==L"commit"||k==L"release"||k==L"run"||k==L"repo"||k==L"me"||k==L"user"||k==L"file"||k==L"readme"||k==L"pr"||k==L"issue";
            S paging=L"per_page=20&page="+to_hstring(r.page);
            if(!single&&k!=L"tree")url=url+(std::wstring_view(url).find('?')==std::wstring_view::npos?L"?":L"&")+paging;
            auto notice=label(L"");
            notice.Margin({20,4,20,4});
            notice.Visibility(Visibility::Collapsed);
            add(notice);
            S data=co_await api.getPage(url,r,notice);
            if(id!=generation)co_return;
            if(single){
                J j=J::Parse(data);
                if(k==L"release")releaseDetail(j,r);
                else if(k==L"commit")commitDetail(j,r);
                else if(k==L"run")showWorkflow(j,r);
                else if(k==L"repo")showRepo(j,r);
                else if(k==L"me"||k==L"user"){
                    S login=str(j,L"login");
                    note(login,24,true);
                    projectEntry(login,str(j,L"node_id"));
                    note(str(j,L"name")+L"\n"+str(j,L"bio"));
                    note(to_hstring(num(j,L"followers"))+L" 位关注者    "+to_hstring(num(j,L"following"))+L" 正在关注");
                    row(L"仓库",to_hstring(num(j,L"public_repos"))+L" 个公开仓库",link({L"repos",login,L"",k==L"me"?S():login}),Symbol::Library);
                    if(login!=api.user()&&str(j,L"type")==L"User"){
                        command(L"关注",L"/user/following/"+login,L"PUT",L"",L"",Symbol::Add);
                        command(L"取消关注",L"/user/following/"+login,L"DELETE",L"",L"",Symbol::Remove);
                    }
                    row(L"在浏览器打开",login,[this,j]{browse(str(j,L"html_url"));},Symbol::Link);
                }else if(k==L"issue"||k==L"pr"){
                    if(k==L"issue"&&j.HasKey(L"pull_request")){
                        history.back().kind=L"pr";render();co_return;
                    }
                    showIssue(j,r);
                    if(num(j,L"comments")>0){
                        auto comments=r;comments.kind=L"comments";
                        data=co_await api.getPage(L"/repos/"+r.repo+L"/issues/"+r.arg+L"/comments?"+paging,comments,notice);
                        if(id!=generation)co_return;
                        k=L"comments";single=false;
                    }
                }else showFile(j,r);
            }
            if(!single){
                S arrayName=k==L"artifacts"?L"artifacts":k==L"runs"?L"workflow_runs":k==L"workflows"?L"workflows":k==L"jobs"?L"jobs":
                    std::wstring_view(url).starts_with(L"/search/")?L"items":L"";
                A items=arrayName.empty()?A::Parse(data):J::Parse(data).GetNamedArray(arrayName);
                if(k==L"inbox"&&!r.extra.empty()&&!api.offlineOnly){
                    // Scan a bounded number of pages. Never skip a page with matching results.
                    for(int n=0;n<4&&items.Size()==20;++n){
                        bool match=false;
                        for(auto v:items){
                            auto item=v.GetObject();
                            if(p1::matches(r.extra,str(item,L"reason"),str(obj(item,L"subject"),L"type"))){match=true;break;}
                        }
                        if(match)break;
                        ++r.page;
                        S next=S(p1::inbox(r.repo,r.arg))+L"&per_page=20&page="+to_hstring(r.page);
                        auto nextData=co_await api.getPage(next,r,notice);
                        if(id!=generation)co_return;
                        items=A::Parse(nextData);
                    }
                }
                Route view=r;
                view.kind=k;
                if(!items.Size())note(L"暂无内容");
                if(k==L"inbox")batchControls(items,r);
                int shown=0;
                for(auto value:items){
                    auto j=value.GetObject();
                    if(k==L"inbox"&&!p1::matches(r.extra,str(j,L"reason"),str(obj(j,L"subject"),L"type")))continue;
                    display(j,view);++shown;
                }
                if(k==L"inbox"&&!shown&&items.Size())note(L"已检查到第 "+to_hstring(r.page)+L" 页，没有匹配通知。");
                if(items.Size()==20&&k!=L"tree"){
                    ++r.page;
                    row(L"下一页",to_hstring(r.page),link(r),Symbol::Forward);
                }
            }
        }catch(hresult_error const& e){
            if(id==generation){
                note(L"加载失败 · "+e.message());
                row(L"重试",L"",[this]{render();},Symbol::Refresh);
            }
        }
        if(id==generation)loading.IsIndeterminate(false);
    }
