void projectEntry(S name,S node,S repo=L""){
        row(L"Projects",name,link({L"projects",L"项目",repo,node}),Symbol::List);
    }
    void projectNext(Route r,J conn){
        auto page=obj(conn,L"pageInfo");
        if(page.GetNamedBoolean(L"hasNextPage",false)){
            r.extra=str(page,L"endCursor");++r.page;
            row(L"下一页",L"第 "+to_hstring(r.page)+L" 页",link(r),Symbol::Forward);
        }
    }
    S projectValue(J value){
        for(S k:{L"name",L"title",L"text",L"date",L"value"})if(!str(value,k).empty())return str(value,k);
        if(has(value,L"number",JsonValueType::Number))return value.GetNamedValue(L"number").Stringify();
        return L"";
    }
    J fieldValue(J item,S field){
        auto values=obj(item,L"fieldValues");
        if(has(values,L"nodes",JsonValueType::Array))for(auto v:values.GetNamedArray(L"nodes")){
            if(v.ValueType()==JsonValueType::Object&&str(obj(v.GetObject(),L"field"),L"id")==field)return v.GetObject();
        }
        return J{};
    }
    fire_and_forget projectPage(Route r,int id){
        if(api.token.empty()){row(L"登录后查看 Projects",L"请授予项目读取或编辑权限",link(tabs[4]),Symbol::Contact);co_return;}
        if(api.offlineOnly){note(L"项目需要联网。");co_return;}
        auto status=label(L"正在加载项目…");status.Margin({20,8,20,8});add(status);
        try{
            bool listing=r.kind==L"projects",detail=r.kind==L"projectItem";
            if(listing&&r.arg.empty()){
                r.arg=str(J::Parse(co_await api.request(L"/user")),L"node_id");
                if(id!=generation)co_return;
            }
            auto vars=json({{L"id",r.arg}});
            if(!r.extra.empty())vars.SetNamedValue(L"after",JsonValue::CreateStringValue(r.extra));
            S query;
            if(listing)query=LR"(query($id:ID!,$after:String){node(id:$id){
                ... on ProjectV2Owner{projectsV2(first:20,after:$after){...list}}
                ... on Repository{owner{id} projectsV2(first:20,after:$after){...list}}
            }} fragment list on ProjectV2Connection{pageInfo{endCursor hasNextPage}
                nodes{id title closed number shortDescription items{totalCount}}})";
            else if(detail)query=LR"(query($id:ID!){node(id:$id){... on ProjectV2Item{id type
                content{... on Issue{title number repository{nameWithOwner}} ... on PullRequest{title number repository{nameWithOwner}} ... on DraftIssue{title body}}
                project{id title viewerCanUpdate fields(first:100){nodes{... on ProjectV2FieldCommon{id name dataType}
                    ... on ProjectV2SingleSelectField{options{id name}}
                    ... on ProjectV2IterationField{configuration{iterations{id title} completedIterations{id title}}}
                    ... on ProjectV2MultiSelectField{multiSelectOptions{id name}}}}}
                fieldValues(first:100){nodes{
                    ... on ProjectV2ItemFieldTextValue{text field{...f}}
                    ... on ProjectV2ItemFieldNumberValue{number field{...f}}
                    ... on ProjectV2ItemFieldDateValue{date field{...f}}
                    ... on ProjectV2ItemFieldSingleSelectValue{name optionId field{...f}}
                    ... on ProjectV2ItemFieldIterationValue{title iterationId field{...f}}
                    ... on ProjectV2ItemFieldMultiSelectValue{value options{id} field{...f}}
                }}
            }}} fragment f on ProjectV2FieldCommon{id})";
            else query=LR"(query($id:ID!,$after:String){node(id:$id){... on ProjectV2{
                title url shortDescription viewerCanUpdate closed
                fields(first:100){nodes{... on ProjectV2SingleSelectField{id name options{name}}}}
                items(first:20,after:$after){totalCount pageInfo{endCursor hasNextPage} nodes{id type isArchived
                    content{... on Issue{title number repository{nameWithOwner}} ... on PullRequest{title number repository{nameWithOwner}} ... on DraftIssue{title}}
                    fieldValues(first:100){nodes{
                        ... on ProjectV2ItemFieldSingleSelectValue{name field{... on ProjectV2FieldCommon{id name}}}
                        ... on ProjectV2ItemFieldIterationValue{title field{... on ProjectV2FieldCommon{id name}}}
                    }}
                }}
            }}})";
            J result;
            bool legacy=false;
            try{result=co_await graph(query,vars);}
            catch(hresult_error const& e){
                if(!detail||std::wstring_view(e.message()).find(L"MultiSelect")==std::wstring_view::npos)throw;
                legacy=true;
            }
            if(legacy&&id==generation){
                std::wstring compatible(query);
                for(auto fragment:{L"... on ProjectV2MultiSelectField{multiSelectOptions{id name}}",
                                   L"... on ProjectV2ItemFieldMultiSelectValue{value options{id} field{...f}}"}){
                    auto pos=compatible.find(fragment);
                    if(pos!=compatible.npos)compatible.erase(pos,wcslen(fragment));
                }
                result=co_await graph(S(compatible),vars);
            }
            if(id!=generation)co_return;
            auto node=result.GetNamedObject(L"node");
            status.Visibility(Visibility::Collapsed);
            if(listing){
                auto conn=node.GetNamedObject(L"projectsV2");
                auto owner=r.repo.empty()?r.arg:str(obj(node,L"owner"),L"id");
                if(!owner.empty())row(L"创建项目",r.repo,[this,r,owner]{projectAction(r,L"create",owner);},Symbol::Add);
                for(auto v:conn.GetNamedArray(L"nodes")){
                    auto p=v.GetObject();
                    row(str(p,L"title"),(p.GetNamedBoolean(L"closed",false)?S(L"已关闭 · "):S())+
                        identifier(obj(p,L"items"),L"totalCount")+L" 项 · "+str(p,L"shortDescription"),
                        link({L"project",str(p,L"title"),r.repo,str(p,L"id")}),Symbol::List);
                }
                if(!conn.GetNamedArray(L"nodes").Size())note(L"没有可见项目");
                projectNext(r,conn);
            }else if(detail)projectItem(node,r);
            else projectView(node,r);
        }catch(hresult_error const& e){
            if(id==generation){
                status.Visibility(Visibility::Visible);status.Text(L"项目加载失败 · "+e.message());
                row(L"检查账号权限",L"需要 read:project 或 project，也需要服务器支持 Projects API。",link({L"accounts",L"账号管理"}),Symbol::Permissions);
            }
        }
    }
    void projectView(J project,Route r){
        bool board=r.kind==L"board";
        auto conn=project.GetNamedObject(L"items");
        note(str(project,L"title"),21,true);note(str(project,L"shortDescription"));
        note(identifier(conn,L"totalCount")+L" 项 · 第 "+to_hstring(r.page)+L" 页"+(project.GetNamedBoolean(L"closed",false)?L" · 已关闭":L""));
        auto other=r;other.kind=board?L"project":L"board";
        row(board?L"切换到表格":L"切换到看板",L"按当前页显示",link(other),Symbol::Switch);
        if(project.GetNamedBoolean(L"viewerCanUpdate",false)){
            row(L"添加议题或 PR",L"",[this,r]{projectAction(r,L"add");},Symbol::Add);
            row(L"新建草稿项",L"",[this,r]{projectAction(r,L"draft");},Symbol::Edit);
        }
        row(L"在浏览器打开",L"",[this,project]{browse(str(project,L"url"));},Symbol::Link);
        J group;
        for(auto v:obj(project,L"fields").GetNamedArray(L"nodes")){
            if(v.ValueType()!=JsonValueType::Object)continue;
            auto f=v.GetObject();if(!f.HasKey(L"options"))continue;
            if(!group.Size())group=f;
            if(str(f,L"name")==L"Status"||str(f,L"name")==L"状态"){group=f;break;}
        }
        auto host=stack(board);host.Margin({14,4,14,12});
        std::map<std::wstring,StackPanel> columns;
        auto column=[&](S name){
            auto hit=columns.find(std::wstring(name));if(hit!=columns.end())return hit->second;
            auto panel=stack();panel.Width(226);panel.Margin({4,0,4,0});
            append(panel,label(name,16,true));append(host,panel);
            columns.emplace(std::wstring(name),panel);return panel;
        };
        if(board&&group.Size()){
            note(L"按「"+str(group,L"name")+L"」分组");
            for(auto option:group.GetNamedArray(L"options"))column(str(option.GetObject(),L"name"));
        }
        auto tableRow=[](S name,S state,S extra,bool header){
            auto line=stack(true);
            for(auto pair:{std::pair<S,double>{name,250},{state,135},{extra,210}}){
                auto t=label(pair.first,14,header);t.Width(pair.second);t.Margin({6,6,6,6});append(line,t);
            }
            return line;
        };
        if(!board)append(host,tableRow(L"标题",group.Size()?str(group,L"name"):S(L"状态"),L"迭代与其他字段",true));
        for(auto v:conn.GetNamedArray(L"nodes")){
            auto item=v.GetObject(),content=obj(item,L"content");
            S title=str(content,L"title"),meta=str(obj(content,L"repository"),L"nameWithOwner");
            if(title.empty())title=L"受限条目";
            if(!meta.empty())meta=meta+L"#"+identifier(content,L"number");
            if(item.GetNamedBoolean(L"isArchived",false))title=L"已归档 · "+title;
            S state=projectValue(fieldValue(item,str(group,L"id"))),extra;
            if(state.empty())state=L"未设置";
            for(auto val:obj(item,L"fieldValues").GetNamedArray(L"nodes")){
                if(val.ValueType()!=JsonValueType::Object)continue;
                auto field=obj(val.GetObject(),L"field");
                if(field.Size()&&str(field,L"id")!=str(group,L"id"))extra=extra+str(field,L"name")+L" · "+projectValue(val.GetObject())+L"\n";
            }
            auto b=button(title,link({L"projectItem",L"项目条目",r.repo,str(item,L"id")}));
            b.HorizontalContentAlignment(HorizontalAlignment::Left);b.Margin({0,3,0,3});b.Padding({6,6,6,6});
            auto text=title+(meta.empty()?S():L"\n"+meta);
            if(board){
                b.Width(224);b.Content(label(text+(extra.empty()?S():L"\n"+extra)));append(column(state),b);
            }else{b.Content(tableRow(text,state,extra,false));append(host,b);}
        }
        ScrollViewer sc;sc.HorizontalScrollMode(ScrollMode::Enabled);sc.HorizontalScrollBarVisibility(ScrollBarVisibility::Auto);
        sc.VerticalScrollMode(ScrollMode::Disabled);sc.VerticalScrollBarVisibility(ScrollBarVisibility::Disabled);
        sc.Content(host);add(sc);
        if(!conn.GetNamedArray(L"nodes").Size())note(L"项目暂无条目");
        projectNext(r,conn);
    }

    void projectItem(J item,Route r){
        auto project=obj(item,L"project"),content=obj(item,L"content");
        bool edit=project.GetNamedBoolean(L"viewerCanUpdate",false);
        note(str(project,L"title"));note(str(content,L"title"),21,true);
        auto source=str(obj(content,L"repository"),L"nameWithOwner"),n=identifier(content,L"number");
        if(!source.empty())row(source+L"#"+n,L"打开条目",link({str(item,L"type")==L"PULL_REQUEST"?L"pr":L"issue",L"#"+n,source,n}));
        else markdownText(str(content,L"body"));
        for(auto v:obj(project,L"fields").GetNamedArray(L"nodes")){
            if(v.ValueType()!=JsonValueType::Object)continue;
            auto field=v.GetObject();auto kind=str(field,L"dataType");
            if(kind!=L"TEXT"&&kind!=L"NUMBER"&&kind!=L"DATE"&&kind!=L"SINGLE_SELECT"&&kind!=L"MULTI_SELECT"&&kind!=L"ITERATION")continue;
            auto current=fieldValue(item,str(field,L"id"));auto value=projectValue(current);
            S pid=str(project,L"id");
            if(edit)row(str(field,L"name"),value.empty()?S(L"未设置"):value,[this,r,pid,field,current]{editProjectField(r,pid,field,current);},Symbol::Edit);
            else note(str(field,L"name")+L" · "+value);
        }
        if(edit)row(L"从项目中移除",L"保留仓库中的议题和 PR，草稿将被删除",[this,r,project]{projectAction(r,L"remove",str(project,L"id"));},Symbol::Delete);
    }
    fire_and_forget editProjectField(Route r,S project,J field,J current){
        if(!canStart())co_return;
        int id=generation;modal=true;
        try{
            auto panel=stack();
            auto kind=str(field,L"dataType");
            bool iteration=kind==L"ITERATION",multi=kind==L"MULTI_SELECT",select=kind==L"SINGLE_SELECT"||iteration;
            auto text=input(kind==L"DATE"?L"日期 · YYYY-MM-DD":L"值",projectValue(current),kind==L"TEXT");
            std::vector<S> keys,names;
            std::vector<CheckBox> checks;
            ComboBox combo;
            if(select||multi){
                auto collect=[&](A options){
                    for(auto v:options){
                        auto option=v.GetObject();
                        keys.push_back(str(option,L"id"));names.push_back(str(option,iteration?L"title":L"name"));
                    }
                };
                if(iteration){
                    auto config=field.GetNamedObject(L"configuration");
                    collect(config.GetNamedArray(L"iterations"));collect(config.GetNamedArray(L"completedIterations"));
                }else collect(field.GetNamedArray(multi?L"multiSelectOptions":L"options"));
                if(multi){
                    for(size_t i=0;i<keys.size();++i){
                        CheckBox check;check.Content(box_value(names[i]));
                        if(has(current,L"options",JsonValueType::Array))for(auto v:current.GetNamedArray(L"options"))
                            if(str(v.GetObject(),L"id")==keys[i])check.IsChecked(true);
                        checks.push_back(check);append(panel,check);
                    }
                }else{
                    auto it=std::find(keys.begin(),keys.end(),str(current,iteration?L"iterationId":L"optionId"));
                    combo=choices(names,it==keys.end()?-1:(int)(it-keys.begin()));
                    combo.PlaceholderText(L"选择值");append(panel,combo);
                }
            }else append(panel,text);
            CheckBox clear;clear.Content(box_value(L"清空字段"));append(panel,clear);
            if(co_await ask(str(field,L"name"),panel,L"保存")&&id==generation){
                auto payload=json({{L"projectId",project},{L"itemId",r.arg},{L"fieldId",str(field,L"id")}});
                S query=L"mutation($input:ClearProjectV2ItemFieldValueInput!){clearProjectV2ItemFieldValue(input:$input){clientMutationId}}";
                if(!clear.IsChecked().Value()){
                    J value;
                    if(select){
                        if(combo.SelectedIndex()<0)throw hresult_error(E_FAIL,L"请选择值或勾选清空。");
                        value.SetNamedValue(iteration?L"iterationId":L"singleSelectOptionId",JsonValue::CreateStringValue(keys.at(combo.SelectedIndex())));
                    }else if(multi){
                        A ids;
                        for(size_t i=0;i<checks.size();++i)if(checks[i].IsChecked().Value())ids.Append(JsonValue::CreateStringValue(keys[i]));
                        value.SetNamedValue(L"multiSelectOptionIds",ids);
                    }else if(kind==L"NUMBER"){
                        JsonValue number{nullptr};
                        if(!JsonValue::TryParse(text.Text(),number)||number.ValueType()!=JsonValueType::Number)
                            throw hresult_error(E_FAIL,L"请输入有效数字。");
                        value.SetNamedValue(L"number",number);
                    }else value.SetNamedValue(kind==L"DATE"?L"date":L"text",JsonValue::CreateStringValue(text.Text()));
                    payload.SetNamedValue(L"value",value);
                    query=L"mutation($input:UpdateProjectV2ItemFieldValueInput!){updateProjectV2ItemFieldValue(input:$input){clientMutationId}}";
                }
                J vars;vars.SetNamedValue(L"input",payload);
                co_await graph(query,vars);if(id==generation)render();
            }
        }catch(hresult_error const& e){if(id==generation)failure(e.message());}
        modal=false;
    }
    fire_and_forget projectAction(Route r,S op,S owner=L""){
        if(!canStart())co_return;
        int id=generation;modal=true;
        try{
            auto panel=stack();S query,title;
            auto name=input(L"标题"),body=input(L"说明",L"",true);
            auto repo=input(L"仓库 · owner/repo",r.repo),number=input(L"议题或 PR 编号");
            J payload;
            if(op==L"remove"){
                title=L"移除项目条目？";append(panel,label(L"若为草稿，移除后将无法恢复。仓库中的议题和 PR 不受影响。"));
                query=L"mutation($input:DeleteProjectV2ItemInput!){deleteProjectV2Item(input:$input){clientMutationId}}";
                payload=json({{L"projectId",owner},{L"itemId",r.arg}});
            }else if(op==L"add"){
                title=L"添加到 "+r.title;append(panel,repo);append(panel,number);
                query=L"mutation($input:AddProjectV2ItemByIdInput!){addProjectV2ItemById(input:$input){item{id}}}";
            }else{
                append(panel,name);
                if(op==L"create"){
                    title=L"创建项目";
                    if(!r.repo.empty())append(panel,label(L"在仓库所有者下创建并关联 "+r.repo));
                    query=L"mutation($input:CreateProjectV2Input!){createProjectV2(input:$input){projectV2{id title}}}";
                }else{
                    title=L"新建草稿项";append(panel,body);
                    query=L"mutation($input:AddProjectV2DraftIssueInput!){addProjectV2DraftIssue(input:$input){projectItem{id}}}";
                }
            }
            if(co_await ask(title,panel)&&id==generation){
                if(op==L"add"){
                    if(!p1::repository(repo.Text())||!p2::positive(number.Text()))throw hresult_invalid_argument();
                    auto item=J::Parse(co_await api.request(L"/repos/"+repo.Text()+L"/issues/"+number.Text()));
                    payload=json({{L"projectId",r.arg},{L"contentId",str(item,L"node_id")}});
                }else if(op!=L"remove"){
                    if(p1::trim(name.Text()).empty())throw hresult_error(E_FAIL,L"标题不能为空。");
                    if(op==L"create"){
                        payload=json({{L"ownerId",owner},{L"title",name.Text()}});
                        if(!r.repo.empty())payload.SetNamedValue(L"repositoryId",JsonValue::CreateStringValue(r.arg));
                    }else payload=json({{L"projectId",r.arg},{L"title",name.Text()},{L"body",body.Text()}});
                }
                J vars;vars.SetNamedValue(L"input",payload);
                auto data=co_await graph(query,vars);
                if(id==generation){
                    if(op==L"remove")back();
                    else if(op==L"create"){
                        auto p=obj(obj(data,L"createProjectV2"),L"projectV2");
                        go({L"project",str(p,L"title"),r.repo,str(p,L"id")});
                    }else{
                        auto added=op==L"add"?obj(obj(data,L"addProjectV2ItemById"),L"item"):obj(obj(data,L"addProjectV2DraftIssue"),L"projectItem");
                        go({L"projectItem",L"项目条目",r.repo,str(added,L"id")});
                    }
                }
            }
        }catch(hresult_error const& e){if(id==generation)failure(e.message());}
        modal=false;
    }
