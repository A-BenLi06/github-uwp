void repoRow(J j){
        S name=str(j,L"full_name");
        S meta=L"★ "+to_hstring(num(j,L"stargazers_count"))+L"    "+str(j,L"language")+L"    "+date(j);
        auto desc=str(j,L"description");
        row(name,desc.empty()?meta:desc+L"\n"+meta,link({L"repo",name,name}),Symbol::Library,str(obj(j,L"owner"),L"avatar_url"));
    }
    void issueRow(J j,S repo){
        auto url=str(j,L"repository_url");
        auto prefix=api.rest()+L"/repos/";
        if(std::wstring_view(url).starts_with(prefix))repo=S(std::wstring_view(url).substr(prefix.size()));
        bool pr=j.HasKey(L"pull_request");
        S n=to_hstring(num(j,L"number"));
        row(str(j,L"title"),repo+L" #"+n+L"   "+str(j,L"state")+L"   "+date(j),
            link({pr?L"pr":L"issue",L"#"+n,repo,n}),pr?Symbol::Switch:Symbol::Comment);
    }
    void fileRow(J j,Route r){
        auto path=str(j,L"path");
        bool dir=str(j,L"type")==L"dir";
        row(str(j,L"name"),dir?L"":to_hstring(num(j,L"size"))+L" B",
            link({dir?L"tree":L"file",str(j,L"name"),r.repo,path,r.extra}),dir?Symbol::Folder:Symbol::Document);
    }
    void thread(J j){
        auto sub=obj(j,L"subject");
        S repo=str(obj(j,L"repository"),L"full_name"),type=str(sub,L"type"),n=tail(str(sub,L"url"));
        Action open=[this,repo]{browse(api.web()+L"/"+repo);};
        if((type==L"Issue"||type==L"PullRequest")&&!n.empty())
            open=link({type==L"Issue"?L"issue":L"pr",L"#"+n,repo,n});
        if(type==L"Discussion")open=p2::positive(n)?link({L"discussion",L"#"+n,repo,n}):link({L"discussions",L"讨论",repo});
        if(type==L"CheckSuite")open=link({L"runs",L"Actions",repo});
        if(type==L"Release")open=p2::positive(n)?link({L"release",L"发布详情",repo,n}):link({L"releases",L"发布版本",repo});
        row(str(sub,L"title"),repo+L" · "+str(j,L"reason")+L" · "+date(j),open,j.GetNamedBoolean(L"unread",false)?Symbol::Mail:Symbol::Read);
        auto path=L"/notifications/threads/"+str(j,L"id");
        auto tools=stack(true);tools.Margin({12,0,0,6});
        if(j.GetNamedBoolean(L"unread",false))append(tools,button(L"标为已读",[this,path]{change(L"标为已读",path,L"PATCH");},true));
        append(tools,button(L"完成",[this,path]{change(L"完成并移出收件箱",path,L"DELETE");},true));
        append(tools,button(L"忽略",[this,path]{change(L"忽略此讨论",path+L"/subscription",L"PUT",L"",L"{\"ignored\":true}");},true));
        add(tools);
    }
    void showRepo(J j,Route r){
        S repo=r.repo,branch=str(j,L"default_branch");
        note(repo,23,true);
        note(str(j,L"description"));
        note(L"★ "+to_hstring(num(j,L"stargazers_count"))+L"     Fork "+to_hstring(num(j,L"forks_count"))+L"     "+str(j,L"language"));
        row(L"代码",branch,link({L"tree",repo,repo,L"",branch}),Symbol::Folder);
        row(L"README",L"",link({L"readme",L"README",repo,L"",branch}),Symbol::Document);
        row(L"分支",L"",link({L"branches",L"分支",repo}),Symbol::Switch);
        row(L"提交历史",L"",link({L"commits",L"提交历史",repo}),Symbol::Clock);
        projectEntry(repo,str(j,L"node_id"),repo);
        row(L"GitHub Actions",L"工作流、运行和日志",link({L"runs",L"Actions",repo,L"",branch}),Symbol::Play);
        if(j.GetNamedBoolean(L"has_discussions",true))row(L"讨论",L"Discussions",link({L"discussions",L"讨论",repo}),Symbol::Message);
        row(L"议题",L"",link({L"issues",L"议题",repo,L"repo:"+repo+L" is:issue is:open",L"issues"}),Symbol::Comment);
        row(L"创建拉取请求",L"比较分支并创建 PR",[this,repo,branch]{newPull(repo,branch);},Symbol::Add);
        row(L"拉取请求",L"",link({L"issues",L"拉取请求",repo,L"repo:"+repo+L" is:pr is:open",L"issues"}),Symbol::Switch);
        row(L"搜索仓库代码",L"",link({L"search",L"代码搜索",repo,L"",L"code"}),Symbol::Find);
        row(L"发布版本",L"",link({L"releases",L"发布版本",repo}),Symbol::Download);
        auto owner=str(obj(j,L"owner"),L"login");
        row(owner,L"仓库所有者",link({L"user",owner,L"",owner}),Symbol::Contact);
        templateLink(repo);
        row(L"Fork",L"复制到个人账号或组织",[this,repo]{forkRepo(repo);},Symbol::Switch);
        row(L"查看 Fork 列表",identifier(j,L"forks_count"),link({L"forks",L"Fork",repo}),Symbol::Library);
        row(L"Watch",L"查看或更改仓库通知订阅",[this,repo]{watchRepo(repo);},Symbol::Mail);
        command(L"加星",L"/user/starred/"+repo,L"PUT",L"",L"",Symbol::Favorite);
        command(L"取消星标",L"/user/starred/"+repo,L"DELETE",L"",L"",Symbol::UnFavorite);
        row(L"在浏览器打开",repo,[this,repo]{browse(api.web()+L"/"+repo);},Symbol::Link);
    }
    void showIssue(J j,Route r){
        S base=L"/repos/"+r.repo, issue=base+L"/issues/"+r.arg,pr=base+L"/pulls/"+r.arg;
        auto user=str(obj(j,L"user"),L"login");
        bool open=str(j,L"state")==L"open",merged=j.GetNamedBoolean(L"merged",false);
        note(str(j,L"title"),22,true);
        row(user,r.repo+L" · "+(merged?S(L"已合并"):str(j,L"state"))+L" · "+date(j),
            link({L"user",user,L"",user}),Symbol::Contact,str(obj(j,L"user"),L"avatar_url"));
        markdownText(str(j,L"body"),str(j,L"html_url"));
        if(j.HasKey(L"labels")){
            S names;
            for(auto tag:j.GetNamedArray(L"labels"))names=names+str(tag.GetObject(),L"name")+L"    ";
            if(!names.empty())note(names,14,true);
        }
        issueControls(j,r,issue);
        issueExtras(j,r);
        command(L"添加评论",issue+L"/comments",L"POST",L"body",L"",Symbol::Comment);
        if(!merged)command(open?L"关闭":L"重新打开",issue,L"PATCH",L"",
            json({{L"state",open?L"closed":L"open"}}).Stringify(),Symbol::Accept);
        if(open&&r.kind==L"issue")command(L"关闭为不计划处理",issue,L"PATCH",L"",
            json({{L"state",L"closed"},{L"state_reason",L"not_planned"}}).Stringify(),Symbol::Cancel);
        if(!open&&!str(j,L"state_reason").empty())note(L"关闭原因 · "+str(j,L"state_reason"));
        if(r.kind==L"pr"){
            auto head=obj(j,L"head");
            S source=str(obj(head,L"repo"),L"full_name");
            note(str(head,L"label")+L" → "+str(obj(j,L"base"),L"ref")+L"    +"+to_hstring(num(j,L"additions"))+L"   −"+to_hstring(num(j,L"deletions")));
            auto info=json({{L"repo",source},{L"ref",str(head,L"ref")},{L"sha",str(head,L"sha")}});
            row(L"文件变更",to_hstring(num(j,L"changed_files")),link({L"diff",L"文件变更",r.repo,r.arg,info.Stringify()}),Symbol::Document);
            row(L"Actions 检查",L"当前提交的工作流运行",link({L"runs",L"Actions",r.repo,L"sha:"+str(head,L"sha")}),Symbol::Play);
            row(L"审查记录",L"",link({L"reviews",L"审查记录",r.repo,r.arg}),Symbol::List);
            row(L"代码行评论",L"",link({L"inline",L"代码行评论",r.repo,r.arg}),Symbol::Comment);
            pullTools(r,j,open,merged);
        }
        row(L"在浏览器打开",L"",[this,j]{browse(str(j,L"html_url"));},Symbol::Link);
        note(L"评论 · "+to_hstring(num(j,L"comments")),18,true);
    }
    void showFile(J j,Route r){
        S path=str(j,L"path"),url=str(j,L"html_url");
        row(path,r.extra,[this,url]{browse(url);},Symbol::Link);
        bool editable=r.kind==L"file"&&!r.extra.empty()&&!revisionRef(r.extra)&&str(j,L"type")==L"file";
        auto deletion=[this,r,j,path,editable]{
            if(editable)row(L"删除文件",r.extra+L" · "+path,[this,r,j]{writeFile(r,L"delete",str(j,L"sha"));},Symbol::Delete);
        };
        if(num(j,L"size")>250000 || str(j,L"encoding")!=L"base64"){
            deletion();note(L"文件过大或格式不支持，请在浏览器查看。");return;
        }
        auto bytes=CryptographicBuffer::DecodeFromBase64String(str(j,L"content"));
        S content=CryptographicBuffer::ConvertBinaryToString(BinaryStringEncoding::Utf8,bytes);
        if(std::wstring_view(content).find(L'\0')!=std::wstring_view::npos){deletion();note(L"无法预览二进制文件");return;}
        if(editable && CryptographicBuffer::Compare(bytes,
            CryptographicBuffer::ConvertStringToBinary(content,BinaryStringEncoding::Utf8))){
            row(L"编辑文件",L"提交到 "+r.extra,[=,this]{
                writeFile(r,L"edit",str(j,L"sha"),content);
            },Symbol::Edit);
        }
        deletion();
        auto lang=syntax::language(path);
        if(syntax::markdown(lang)||r.kind==L"readme")markdownText(content,url);
        else sourceCode(content,S(lang));
    }
    #include "routes.h"
