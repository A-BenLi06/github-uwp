#include "../p2_logic.h"
#include <cassert>
#include <iostream>
int main(){
    using namespace p2;
    assert(host(L" HTTPS://Git.Example.org/ ")==L"git.example.org");
    for(auto bad:{L"",L"http://a.com",L"evil.com@host.com",L"a.com/other",L"a.com:80",L".example.org",L"x..com",L"x-.com",L"a.com?x",L"local",L"x.com\\file"})
        assert(host(bad).empty());
    assert(endpoint(L"github.com",false)==L"https://api.github.com");
    assert(endpoint(L"github.com",true)==L"https://api.github.com/graphql");
    assert(endpoint(L"corp.ghe.com",false)==L"https://api.corp.ghe.com");
    assert(endpoint(L"corp.example.com",true)==L"https://corp.example.com/api/graphql");
    assert(endpoint(L"corp.example.com",false)==L"https://corp.example.com/api/v3");
    assert(endpoint(L"evil.example.com/user",true).empty());
    auto link=[](V s){return parse(s,L"github.com");};
    auto t=link(L"branch-github://github.com/microsoft/terminal/issues/123?x=1#comment");
    assert(t.repo==L"microsoft/terminal"&&t.kind==L"issue"&&t.arg==L"123");
    assert(link(L"https://github.com/x/y/pull/10").kind==L"pr");
    assert(link(L"https://github.com/x/y/discussions/2").kind==L"discussion");
    assert(link(L"https://github.com/x/y/discussions").kind==L"discussions");
    assert(link(L"https://github.com/x/y/actions/runs/12345678901").kind==L"run");
    assert(link(L"https://github.com/x/y/blob/main/src/a.cpp").arg==L"src/a.cpp");
    assert(link(L"https://github.com/notifications").kind==L"inbox");
    assert(parse(L"branch-github://corp.example.com/a/b",L"corp.example.com").kind==L"repo");
    for(auto bad:{L"http://github.com/x/y",L"https://github.com.evil.org/x/y",L"https://github.com@other.com/x/y",
        L"branch-github://corp.example.com/a/b",L"https://github.com/a/b/issues/0",L"https://github.com/a/b/pull/2/merge",
        L"https://github.com/a/b/blob/main/../foo",L"https://github.com/a/b/tree/main/%2Fetc",L"https://github.com/a/b/actions/runs/0"})
        assert(link(bad).kind.empty());
    assert(matches(L"Discussion",L"mention",L"Discussion"));
    std::cout<<"P2 enterprise and deep links passed\n";
}
