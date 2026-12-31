#include "../p1_logic.h"
#include <cassert>
#include <iostream>
int main(){
    using namespace p1;
    assert((fields(L"bug\r\n good first issue \rbug\nA,B",false)==std::vector<W>{L"bug",L"good first issue",L"A,B"}));
    assert((fields(L"@a, b  @c ,a",true)==std::vector<W>{L"a",L"b",L"c"}));
    assert(fields(L"\n  ",false).empty());
    auto patch=lines(L"@@ -3,3 +3,4 @@ f\n same\n-old\n+new\n++literal\n tail\n\\ No newline at end of file\n@@ -70 +71 @@\n-gone\n+added");
    assert(patch.size()==7&&patch[0].n==3&&!patch[0].removed);
    assert(patch[1].n==4&&patch[1].removed);
    assert(patch[2].n==4&&!patch[2].removed);
    assert(patch[3].n==5&&patch[3].preview==L"++literal");
    assert(patch[4].n==6&&!patch[4].removed);
    assert(patch[5].n==70&&patch[5].removed);
    assert(patch[6].n==71&&!patch[6].removed);
    assert(range(patch[2],patch[4])&&!range(patch[1],patch[2]));
    assert(!range(patch[2],patch[6])&&!range(patch[4],patch[2]));
    assert(lines(L"@@ -0,0 +1,2 @@\n+one\n+two").back().n==2);
    assert(lines(L"@@ -1 +0,0 @@\n-one")[0].removed);
    assert(lines(L"Binary files differ").empty());
    assert(lines(L"@@ -9999999999999 +4 @@\n+bad").empty());
    std::cout<<"Issue fields and unified diff mapping OK\n";
    assert(repository(L"a-b/.github"));
    for(auto v:{L"bad",L"/",L"a/../b",L"../test",L"a/",L"a/b?x",L" a/b"})assert(!repository(v));
    assert(matches(L"mention",L"team_mention",L"PullRequest"));
    assert(matches(L"review_requested",L"review_requested",L"PullRequest"));
    assert(!matches(L"mention",L"comment",L"Issue"));
    assert(matches(L"PullRequest",L"mention",L"PullRequest"));
    assert(matches(L"",L"random",L"other"));
    assert(inbox(L"",L"")==L"/notifications?all=false");
    assert(inbox(L"x/y",L"participating-all")==L"/repos/x/y/notifications?all=true&participating=true");
    std::cout<<"Notification filtering and repository paths OK\n";
}
