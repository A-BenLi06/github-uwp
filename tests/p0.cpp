#include "../markdown.h"
#include "../device_flow.h"
#include <cassert>
#include <iostream>

int main(){
    using namespace device_flow;
    int delay=5;
    assert(validClient(L"Ov23li00000000000000"));
    assert(!validClient(L"")&&!validClient(L"client id with spaces"));
    assert(!validClient(L"ghp_000000000000000000000000000000000000"));
    assert(interpret(L"authorization_pending",false,delay,0)==State::wait&&delay==5);
    assert(interpret(L"slow_down",false,delay,0)==State::wait&&delay==10);
    assert(interpret(L"slow_down",false,delay,25)==State::wait&&delay==25);
    assert(interpret(L"access_denied",false,delay,0)==State::denied);
    assert(interpret(L"expired_token",false,delay,0)==State::expired);
    assert(interpret(L"incorrect_client_credentials",false,delay,0)==State::failed);
    assert(interpret(L"",false,delay,0)==State::failed);
    assert(interpret(L"",true,delay,0)==State::accepted);
    std::cout<<"Device flow transitions OK\n";
    markdown::Parser doc;
    assert(doc.parse(L"# 你好\n\n> **bold** and [link](https://github.com/)\n\n- [x] done\n- [ ] todo\n\n~~~cpp\nint n=12;\n~~~\n\nA|B\n-|-\nx|y\n\n~~old~~\n"));
    assert(doc.output.front().heading==1);
    assert(doc.output.front().spans[0].text==L"你好");
    auto q=doc.output[1];
    assert(q.quote&&q.spans[0].flags==markdown::Bold&&q.spans.back().href==L"https://github.com/");
    assert(doc.output[2].spans.front().text==L"☑  ");
    assert(doc.output[3].spans.front().text==L"☐  ");
    assert(doc.output[4].code&&doc.output[4].lang==L"cpp");
    assert(doc.output[5].table&&doc.output[6].table);
    assert(doc.output.back().spans.front().flags==markdown::Strike);
    std::cout<<"Markdown OK\n";
    for(auto lang:{L"cpp",L"py",L"diff",L"js",L"txt",L"json",L"xml",L"sql"}){
        std::wstring source=L"int answer=42; // comment\n+添加\n-deleted\n#test\nif (a) return \"x\";\n/*unfinished";
        std::wstring out;
        int colors[8]={};
        syntax::scan(source,lang,[&](syntax::Color color,syntax::View piece){out+=piece;colors[color]++;});
        assert(out==source);
        if(syntax::View(lang)==L"cpp")assert(colors[syntax::Type]&&colors[syntax::Number]&&colors[syntax::Comment]&&colors[syntax::String]);
        if(syntax::View(lang)==L"diff")assert(colors[syntax::Added]&&colors[syntax::Removed]);
        if(syntax::View(lang)==L"txt")assert(colors[syntax::Plain]==1);
    }
    std::cout<<"Syntax highlighting and source preservation OK\n";
}
