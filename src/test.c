// Local simulation, no OS settings changed.
// gcc -std=c11 -fshort-wchar -Wall -Wextra -Wno-unused-parameter test.c -o test && ./test
#include <stdio.h>
#include <assert.h>
#include <string.h>
#include "win.h"
#include "paths.h"
#include "mock_paths.h"
int main(void){
    W target[CAP],a[CAP],b[CAP];Snapshot s;
    network=1;assert(!setupPaths());network=0;
    assert(setupPaths());assert(same(original,L"C:\\Users\\TestUser\\Desktop"));
    choose(original);assert(readDesktop(active));assert(snapshot(&s));home=s.first;
    assert(s.index==1 && s.count==2 && pathFor(&s.current,target) && same(target,original));
    assert(switchPath(target) && !writes);
    current=all[1];assert(snapshot(&s) && s.hasHome && s.index==2);
    assert(pathFor(&current,a) && managed(a));
    assert(!managed(L"C:\\Users\\TestUser\\DeskSets\\Desk-.."));
    assert(!managed(L"C:\\Users\\TestUser\\DeskSets\\Desk-{00000000-0000-0000-0000-000000000000}"));
    assert(!switchPath(L"C:\\Users\\TestUser\\OneDrive\\Desktop"));
    badLink=1;assert(!switchPath(a) && !writes);badLink=0;
    assert(!ownedChange());
    denyJournal=1;assert(!switchPath(a) && !writes && !recorded);denyJournal=0;
    missing=1;assert(switchPath(a) && writes==1 && !missing && notify==1);
    assert(ownedChange() && recorded);
    assert(switchPath(a) && writes==1);
    all[1]=home;all[0]=current;assert(snapshot(&s)&&s.index==1&&s.hasHome);
    assert(pathFor(&s.current,b)&&same(b,a));
    listSize=48;current=all[2];assert(snapshot(&s)&&s.index==3);
    assert(pathFor(&s.current,b)&&!same(a,b));
    denied=1;assert(!switchPath(b)&&same(active,a));denied=0;
    assert(ownedChange()); // failed switch, source remains recoverable
    assert(switchPath(b)&&writes==2 && ownedChange());
    journal.owner=all[0];assert(!ownedChange());journal.owner=home;
    denyJournal=1;
    assert(restore()&&same(active,original)&&writes==3);
    assert(!recorded && !ownedChange());denyJournal=0;
    assert(restore()&&writes==3);
    choose(a);assert(readDesktop(active));assert(restore()&&same(active,original)&&writes==4);
    copy(registry,L"C:\\Users\\TestUser\\OneDrive\\Desktop");
    assert(!switchPath(a)&&writes==4);
    choose(registry);assert(!readDesktop(target)&&!restore()&&writes==4);
    choose(original);assert(switchPath(a));choose(b);
    assert(readDesktop(active) && !ownedChange());copy(active,a);
    assert(!restore()&&!switchPath(original)&&writes==5);
    listSize=17;assert(!snapshot(&s));
    listSize=32;assert(!snapshot(&s));
    listSize=16;assert(snapshot(&s)&&s.index==1&&!s.hasHome);
    listSize=32;all[1]=all[0];current=all[0];assert(!snapshot(&s));
    puts("PASS: paths, GUID mapping, creation, reordering, restore, interruption, denied writes, redirection, inconsistent snapshots.");
}
