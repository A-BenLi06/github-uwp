#pragma once
#include <winrt/Windows.Security.Cryptography.DataProtection.h>
#include <winrt/Windows.Security.Cryptography.Core.h>
#include <winrt/Windows.Storage.Streams.h>
#include <winrt/Windows.Globalization.DateTimeFormatting.h>

struct Route {
    S kind,title,repo,arg,extra;
    int page=1;
};
S setting(S key){
    auto values=Windows::Storage::ApplicationData::Current().LocalSettings().Values();
    return values.HasKey(key)?unbox_value_or<S>(values.Lookup(key),L""):S();
}
void saveSetting(S key,S value){
    Windows::Storage::ApplicationData::Current().LocalSettings().Values().Insert(key,box_value(value));
}

namespace offline {
using namespace Windows::Storage;
using Windows::Security::Cryptography::DataProtection::DataProtectionProvider;
using Windows::Security::Cryptography::Core::HashAlgorithmProvider;
S bucket(S login){
    auto key=L"cache-"+login;
    auto id=setting(key);
    if(id.empty()){
        id=CryptographicBuffer::EncodeToHexString(CryptographicBuffer::GenerateRandom(16));
        saveSetting(key,id);
    }
    return L"pages-"+id;
}
S filename(S path){
    auto bytes=CryptographicBuffer::ConvertStringToBinary(path,BinaryStringEncoding::Utf8);
    auto digest=HashAlgorithmProvider::OpenAlgorithm(L"SHA256").HashData(bytes);
    return CryptographicBuffer::EncodeToHexString(digest)+L".bin";
}
IAsyncOperation<StorageFolder> folder(S name){
    co_return co_await ApplicationData::Current().LocalCacheFolder().CreateFolderAsync(name,CreationCollisionOption::OpenIfExists);
}
IAsyncOperation<J> decode(StorageFile f){
    auto encrypted=co_await FileIO::ReadBufferAsync(f);
    auto bytes=co_await DataProtectionProvider().UnprotectAsync(encrypted);
    co_return J::Parse(CryptographicBuffer::ConvertBinaryToString(BinaryStringEncoding::Utf8,bytes));
}
IAsyncOperation<J> read(S name,S path){
    auto dir=co_await folder(name);
    auto file=co_await dir.GetFileAsync(filename(path));
    auto item=co_await decode(file);
    if(str(item,L"path")!=path)throw hresult_error(E_FAIL);
    co_return item;
}
IAsyncAction write(S name,S path,S data,Route r){
    if(data.size()>600000)co_return;
    auto dir=co_await folder(name);
    auto stamp=Windows::Globalization::DateTimeFormatting::DateTimeFormatter(L"shortdate shorttime").Format(winrt::clock::now());
    J entry=json({{L"path",path},{L"data",data},{L"at",stamp},{L"kind",r.kind},{L"title",r.title},
                  {L"repo",r.repo},{L"arg",r.arg},{L"extra",r.extra}});
    entry.SetNamedValue(L"page",JsonValue::CreateNumberValue(r.page));
    auto raw=CryptographicBuffer::ConvertStringToBinary(entry.Stringify(),BinaryStringEncoding::Utf8);
    auto bytes=co_await DataProtectionProvider(L"LOCAL=user").ProtectAsync(raw);
    auto file=co_await dir.CreateFileAsync(L"new.tmp",CreationCollisionOption::GenerateUniqueName);
    co_await FileIO::WriteBufferAsync(file,bytes);
    co_await file.RenameAsync(filename(path),NameCollisionOption::ReplaceExisting);
    auto files=co_await dir.GetFilesAsync();
    if(files.Size()>40){
        std::vector<StorageFile> sorted;
        for(auto f:files)if(f.FileType()==L".bin")sorted.push_back(f);
        std::sort(sorted.begin(),sorted.end(),[](StorageFile const& a,StorageFile const& b){return a.DateCreated()>b.DateCreated();});
        for(size_t i=40;i<sorted.size();++i)co_await sorted[i].DeleteAsync(StorageDeleteOption::PermanentDelete);
    }
}
IAsyncOperation<A> recent(S name){
    auto dir=co_await folder(name);
    auto files=co_await dir.GetFilesAsync();
    std::vector<StorageFile> sorted;
    for(auto f:files)if(f.FileType()==L".bin")sorted.push_back(f);
    std::sort(sorted.begin(),sorted.end(),[](StorageFile const& a,StorageFile const& b){return a.DateCreated()>b.DateCreated();});
    A result;
    for(auto file:sorted){
        try{
            auto entry=co_await decode(file);
            entry.Remove(L"data");
            entry.Remove(L"path");
            if(str(entry,L"kind")!=L"comments")result.Append(entry);
        }catch(hresult_error const&){}
    }
    co_return result;
}
IAsyncAction clear(S login){
    auto name=bucket(login);
    saveSetting(L"cache-"+login,L"");
    auto dir=co_await folder(name);
    co_await dir.DeleteAsync(StorageDeleteOption::PermanentDelete);
}
}
