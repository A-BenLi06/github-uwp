bool revisionRef(S ref){
        return (ref.size()==40||ref.size()==64)&&std::wstring_view(ref).find_first_not_of(L"0123456789abcdefABCDEF")==std::wstring_view::npos;
    }
    fire_and_forget forkRepo(S repo){
        if(!canStart())co_return;
        int id=generation;modal=true;
        try{
            auto panel=stack();
            auto owner=input(L"目标组织 · 留空表示个人账号 "+api.user());
            auto name=input(L"新仓库名称",tail(repo));
            CheckBox one;one.Content(box_value(L"只复制默认分支"));one.IsChecked(true);
            append(panel,owner);append(panel,name);append(panel,one);
            append(panel,label(L"GitHub 将在目标账号下创建仓库。私有仓库受组织策略限制。"));
            if(co_await ask(L"Fork "+repo,panel,L"创建 Fork")&&id==generation){
                S org(p1::trim(owner.Text())),target(p1::trim(name.Text()));
                if(!p1::repository((org.empty()?api.user():org)+L"/"+target))
                    throw hresult_error(E_FAIL,L"请检查目标组织或仓库名。");
                auto payload=json({{L"name",target}});
                if(!org.empty())payload.SetNamedValue(L"organization",JsonValue::CreateStringValue(org));
                payload.SetNamedValue(L"default_branch_only",JsonValue::CreateBooleanValue(one.IsChecked().Value()));
                auto result=J::Parse(co_await api.request(L"/repos/"+repo+L"/forks",L"POST",payload.Stringify()));
                S full=str(result,L"full_name");
                if(id==generation&&p1::repository(full)){
                    row(L"打开 "+full,L"Fork 已受理，复制分支可能需要一些时间",link({L"repo",full,full}),Symbol::Accept);
                    list.ScrollIntoView(list.Items().GetAt(list.Items().Size()-1));
                }
            }
        }catch(hresult_error const& e){if(id==generation)failure(e.message());}
        modal=false;
    }
    fire_and_forget watchRepo(S repo){
        if(!canStart())co_return;
        int id=generation;modal=true;
        try{
            S path=L"/repos/"+repo+L"/subscription";
            J state;
            try{state=J::Parse(co_await api.request(path));}
            catch(hresult_error const& e){if(!std::wstring_view(e.message()).starts_with(L"GitHub 404"))throw;}
            int old=state.GetNamedBoolean(L"ignored",false)?2:state.GetNamedBoolean(L"subscribed",false)?1:0;
            auto panel=stack();
            auto mode=choices({L"不关注 · 参与或被提及时通知",L"关注所有活动",L"忽略此仓库的通知"},old);
            append(panel,mode);append(panel,label(L"会更改 GitHub 上的仓库通知订阅。"));
            if(id==generation&&co_await ask(repo,panel,L"保存")&&id==generation){
                int next=mode.SelectedIndex();
                if(next!=old&&next>=0){
                    if(next==0)co_await api.request(path,L"DELETE");
                    else{
                        J body;body.SetNamedValue(L"subscribed",JsonValue::CreateBooleanValue(next==1));
                        body.SetNamedValue(L"ignored",JsonValue::CreateBooleanValue(next==2));
                        co_await api.request(path,L"PUT",body.Stringify());
                    }
                    if(id==generation)failure(L"订阅已更新 · "+unbox_value<S>(mode.SelectedItem()));
                }
            }
        }catch(hresult_error const& e){if(id==generation)failure(e.message());}
        modal=false;
    }
    fire_and_forget writeFile(Route r,S op,S sha=L"",S initial=L""){
        if(!canStart())co_return;
        int id=generation;modal=true;
        try{
            bool create=op==L"new",remove=op==L"delete";
            auto panel=stack();
            auto path=input(L"仓库内路径",create?(r.arg.empty()?S():r.arg+L"/"):r.arg);
            path.IsReadOnly(!create);path.IsSpellCheckEnabled(false);path.IsTextPredictionEnabled(false);
            auto branch=input(L"提交到已有分支",r.extra);
            branch.IsSpellCheckEnabled(false);branch.IsTextPredictionEnabled(false);
            auto message=input(L"提交说明");
            append(panel,path);append(panel,branch);append(panel,message);
            auto text=input(L"文件内容 · UTF-8",initial,true);
            if(!remove){
                text.FontFamily(FontFamily(L"Consolas"));text.MaxHeight(330);
                text.IsSpellCheckEnabled(false);text.IsTextPredictionEnabled(false);
                append(panel,text);
            }else append(panel,label(L"将从目标分支删除这个文件并创建一次提交。"));
            auto title=create?L"新建文件":remove?L"删除文件":L"编辑文件";
            ContentDialog dialog;dialog.Title(box_value(title));
            auto warning=label(L"");append(panel,warning);
            ScrollViewer scroll;scroll.Content(panel);
            scroll.MaxHeight((std::max)(140.,Window::Current().Bounds().Height-230.));
            dialog.Content(scroll);dialog.PrimaryButtonText(L"检查提交");dialog.SecondaryButtonText(L"取消");
            dialog.PrimaryButtonClick([path,branch,message,warning](auto&&,ContentDialogButtonClickEventArgs e){
                if(!p4::validPath(path.Text())||!p4::validPath(p1::trim(branch.Text()))||p1::trim(message.Text()).empty()){
                    warning.Text(L"请检查文件路径、分支并填写提交说明。");e.Cancel(true);
                }
            });
            if(co_await dialog.ShowAsync()==ContentDialogResult::Primary&&id==generation){
                S file=path.Text(),ref(p1::trim(branch.Text())),msg(p1::trim(message.Text()));
                if(!create&&sha.empty())
                    throw hresult_error(E_FAIL,L"请检查路径、分支和提交说明。");
                S endpoint=L"/repos/"+r.repo+L"/contents/"+pathEncode(file);
                auto payload=json({{L"branch",ref},{L"message",msg}});
                if(!create){
                    auto current=J::Parse(co_await api.request(endpoint+L"?ref="+esc(ref)));
                    if(str(current,L"sha")!=sha||str(current,L"type")!=L"file")
                        throw hresult_error(E_FAIL,L"目标分支的文件已变化或内容不同，请从该分支重新打开。");
                    payload.SetNamedValue(L"sha",JsonValue::CreateStringValue(sha));
                }
                if(!remove){
                    auto raw=text.Text();std::wstring normalized;
                    bool crlf=std::wstring_view(initial).find(L"\r\n")!=std::wstring_view::npos;
                    for(size_t i=0;i<raw.size();++i){
                        if(raw[i]=='\r'||raw[i]=='\n'){
                            if(raw[i]=='\r'&&i+1<raw.size()&&raw[i+1]=='\n')++i;
                            normalized+=crlf?L"\r\n":L"\n";
                        }else normalized+=raw[i];
                    }
                    auto bytes=CryptographicBuffer::ConvertStringToBinary(S(normalized),BinaryStringEncoding::Utf8);
                    if(bytes.Length()>250000)throw hresult_error(E_FAIL,L"文件超过编辑上限 250000 字节。");
                    payload.SetNamedValue(L"content",JsonValue::CreateStringValue(CryptographicBuffer::EncodeToBase64String(bytes)));
                }
                auto confirm=stack();
                append(confirm,label(r.repo+L" · "+ref+L"\n"+file+L"\n\n"+msg));
                if(id==generation&&co_await ask(title,confirm,L"提交")&&id==generation){
                    auto result=J::Parse(co_await api.request(endpoint,remove?L"DELETE":L"PUT",payload.Stringify()));
                    auto commit=str(obj(result,L"commit"),L"sha");
                    if(id==generation){
                        if(remove&&!history.empty())history.pop_back();
                        go({L"commit",L"提交详情",r.repo,commit});
                    }
                }
            }
        }catch(hresult_error const& e){if(id==generation)failure(e.message());}
        modal=false;
    }
    void commitDetail(J j,Route r){
        auto c=obj(j,L"commit"),author=obj(c,L"author"),stats=obj(j,L"stats");
        S sha=str(j,L"sha");
        note(str(c,L"message"),19,true);
        note(str(author,L"name")+L" · "+str(author,L"date"));
        note(sha,13,false,true);
        note(L"+"+identifier(stats,L"additions")+L"    −"+identifier(stats,L"deletions")+
             (obj(c,L"verification").GetNamedBoolean(L"verified",false)?L"    已验证签名":L""),16,true);
        if(has(j,L"parents",JsonValueType::Array))for(auto value:j.GetNamedArray(L"parents")){
            auto other=str(value.GetObject(),L"sha");
            row(L"父提交",other,link({L"commit",L"提交详情",r.repo,other}),Symbol::Back);
        }
        row(L"浏览此版本",r.repo,link({L"tree",L"提交快照",r.repo,L"",sha}),Symbol::Folder);
        row(L"提交评论",identifier(c,L"comment_count"),link({L"commitComments",L"提交评论",r.repo,sha}),Symbol::Comment);
        row(L"在浏览器打开",L"",[this,j]{browse(str(j,L"html_url"));},Symbol::Link);
        if(!has(j,L"files",JsonValueType::Array))return;
        auto files=j.GetNamedArray(L"files");
        for(auto v:files){
            auto file=v.GetObject();auto path=str(file,L"filename"),patch=str(file,L"patch");
            S summary=str(file,L"status")+L"   +"+identifier(file,L"additions")+L" −"+identifier(file,L"deletions");
            if(str(file,L"status")==L"removed")note(path+L" · "+summary,15,true);
            else row(path,summary,link({L"file",tail(path),r.repo,path,sha}),Symbol::Document);
            if(!patch.empty())sourceCode(patch,L"diff");else note(L"无可显示的文本差异");
        }
        if(files.Size()==20){++r.page;row(L"更多文件",L"第 "+to_hstring(r.page)+L" 页",link(r));}
    }
    void commitComment(J j,Route r){
        S path=str(j,L"path");
        note(str(obj(j,L"user"),L"login")+L" · "+str(j,L"created_at"),15,true);
        if(!path.empty())note(path+L" · "+identifier(j,L"line"));
        markdownText(str(j,L"body"),str(j,L"html_url"));
        S endpoint=L"/repos/"+r.repo+L"/comments/"+identifier(j);
        reactions(j,endpoint);
        if(!api.login.empty()&&str(obj(j,L"user"),L"login")==api.user()){
            row(L"编辑评论",L"",[this,j,endpoint]{change(L"编辑评论",endpoint,L"PATCH",L"body",L"",str(j,L"body"));},Symbol::Edit);
            command(L"删除评论",endpoint,L"DELETE",L"",L"",Symbol::Delete);
        }
    }
