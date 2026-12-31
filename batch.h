void batchControls(A items,Route r){
        A filtered;
        for(auto v:items){
            auto j=v.GetObject();
            if(p1::matches(r.extra,str(j,L"reason"),str(obj(j,L"subject"),L"type")))filtered.Append(v);
        }
        if(filtered.Size())row(L"批量处理",L"选择本页通知",[this,filtered]{batchEdit(filtered);},Symbol::List);
    }
    IAsyncOperation<Windows::Storage::StorageFolder> savedFolder(){
        auto dir=co_await offline::folder(personalBucket(api.login));
        co_return co_await dir.CreateFolderAsync(L"saved",Windows::Storage::CreationCollisionOption::OpenIfExists);
    }
    fire_and_forget savedInbox(int id){
        try{
            auto dir=co_await savedFolder();
            auto files=co_await dir.GetFilesAsync();
            if(id!=generation)co_return;
            if(!files.Size())note(L"暂无已保存通知");
            int offset=(history.back().page-1)*20;
            for(int i=offset;i<(int)files.Size()&&i<offset+20;i++){
                auto f=files.GetAt(i);
                auto j=co_await offline::decode(f);
                if(id!=generation)co_return;
                thread(j);
                row(L"取消本地保存",L"",[this,f]{removeSaved(f);},Symbol::Remove);
            }
            if(offset+20<(int)files.Size()){auto next=history.back();++next.page;row(L"下一页",L"",link(next));}
        }catch(hresult_error const& e){if(id==generation)failure(e.message());}
    }
    fire_and_forget removeSaved(Windows::Storage::StorageFile file){
        int id=generation;
        try{co_await file.DeleteAsync();if(id==generation)render();}
        catch(hresult_error const& e){if(id==generation)failure(e.message());}
    }
    fire_and_forget batchEdit(A items){
        if(!canStart())co_return;
        int id=generation;modal=true;
        try{
            auto panel=stack();
            auto mode=choices({L"标为已读",L"完成并移出收件箱",L"保存到本机",L"取消订阅并忽略"});
            append(panel,mode);
            CheckBox all;all.Content(box_value(L"本页全选"));append(panel,all);
            std::vector<CheckBox> boxes;
            for(auto val:items){
                auto j=val.GetObject();
                CheckBox box;box.Content(label(str(obj(j,L"repository"),L"full_name")+L" · "+str(obj(j,L"subject"),L"title")));
                append(panel,box);boxes.push_back(box);
            }
            all.Click([boxes](auto const& sender,auto&&){
                for(auto b:boxes)b.IsChecked(sender.template as<CheckBox>().IsChecked());
            });
            if(co_await ask(L"批量处理本页通知",panel,L"下一步")){
                std::vector<J> selected;
                for(unsigned i=0;i<boxes.size();i++)if(boxes[i].IsChecked().Value())selected.push_back(items.GetObjectAt(i));
                if(selected.empty())throw hresult_error(E_FAIL,L"未选择任何通知。");
                auto confirm=stack();append(confirm,label(unbox_value<S>(mode.SelectedItem())+L" · "+to_hstring(selected.size())+L" 条"));
                if(co_await ask(L"确认批量操作",confirm)){
                    int op=mode.SelectedIndex(),ok=0;
                    loading.IsIndeterminate(true);
                    S errors;
                    for(auto j:selected){
                        if(id!=generation)break;
                        try{
                            S n=str(j,L"id");
                            if(!p2::positive(n))throw hresult_invalid_argument();
                            auto path=L"/notifications/threads/"+n;
                            if(op==2){
                                auto dir=co_await savedFolder();
                                auto raw=CryptographicBuffer::ConvertStringToBinary(j.Stringify(),BinaryStringEncoding::Utf8);
                                auto data=co_await offline::DataProtectionProvider(L"LOCAL=user").ProtectAsync(raw);
                                auto file=co_await dir.CreateFileAsync(n,Windows::Storage::CreationCollisionOption::ReplaceExisting);
                                co_await Windows::Storage::FileIO::WriteBufferAsync(file,data);
                            }else if(op==3)co_await api.request(path+L"/subscription",L"PUT",L"{\"subscribed\":false,\"ignored\":true}");
                            else co_await api.request(path,op==1?L"DELETE":L"PATCH");
                            ++ok;
                        }catch(hresult_error const& e){errors=errors+L"\n"+str(obj(j,L"subject"),L"title")+L" · "+e.message();}
                    }
                    if(id==generation){render();failure(L"已处理 "+to_hstring(ok)+L" / "+to_hstring(selected.size())+errors);}
                }
            }
        }catch(hresult_error const& e){if(id==generation){loading.IsIndeterminate(false);failure(e.message());}}
        modal=false;
    }
