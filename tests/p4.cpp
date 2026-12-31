#include "../p4_logic.h"
#include "../p2_logic.h"
#include <cassert>
#include <iostream>
int main(){
    using namespace p4;
    assert(validPath(L"源码/新 文件 #1.cpp"));
    assert(validPath(L".github/workflows/build.yml"));
    assert(validPath(L"feature/issue-1"));
    for(auto path:{L"",L".",L"..",L"/root",L"a//b",L"a/./b",L"a/../b",L"a/",L"a\\b",L"a\nb"})
        assert(!validPath(path));
    assert(!validPath(W(256,'a')));
    assert(extension(L"build.ARM.appx")==L".appx");
    assert(extension(L"src.zip")==L".zip");
    assert(extension(L"a.")==L".bin");
    assert(extension(L"a.bad extension")==L".bin");
    assert(fileName(L"foo/bar?.zip")==L"foo_bar_.zip");
    assert(fileName(L" .. ")==L"download");
    assert(subject(L"first\r\n\nsecond")==L"first");
    assert(sameRun(L"abc",L"abc",L"2",L"2"));
    assert(!sameRun(L"abc",L"abc",L"1",L"2"));
    assert(!sameRun(L"abc",L"def",L"2",L"2"));
    assert(!sameRun(L"",L"",L"1",L"1"));
    assert(!sameRun(L"abc",L"abc",L"",L""));
    auto parse=[](V path){return p2::parse(L"https://github.com/owner/repo/"+W(path),L"github.com");};
    assert(parse(L"releases").kind==L"releases");
    assert(parse(L"commits").kind==L"commits");
    assert(parse(L"commit/01234abcdef").arg==L"01234abcdef");
    assert(parse(L"commit/abcdefg").kind.empty());
    assert(parse(L"commit/1234567/delete").kind.empty());
    std::cout<<"File paths, download names, commit links and deployment checks OK\n";
}
