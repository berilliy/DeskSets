// Per-user startup consent, ownership, path quoting and logon timing.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "app.c"
#define RegGetValueW mockReadOther
#define RegSetKeyValueW mockWriteOther
#define RegDeleteKeyValueW mockDeleteOther
#include "mock_paths.h"
#undef RegGetValueW
#undef RegSetKeyValueW
#undef RegDeleteKeyValueW
static W entryValue[CAP],marker[CAP];
static W module[CAP]=L"C:\\Users\\Zo\u00eb Garc\u00eda\\My Apps\\DeskSets.exe";
static int denyRead,denyWrite,denyDelete,denyMarker,changes,argcMock;
static int reads,loops,ready;
static W *arguments[3];
W *GetCommandLineW(void){return module;}
W **CommandLineToArgvW(Str text,int *n){*n=argcMock;return arguments;}
H LocalFree(H h){assert(h==arguments);return 0;}
U GetModuleFileNameW(H h,W *out,U n){
    if((U)length(module)>=n)return n;
    copy(out,module);return length(out);
}
U GetTempPathW(U n,W *out){copy(out,L"C:\\Temp\\");return length(out);}
int RegGetValueW(H h,Str key,Str name,U flags,U *type,void *out,U *size){
    if(!same(key,RUN_KEY)&&!same(name,RUN_MARK))
        return mockReadOther(h,key,name,flags,type,out,size);
    assert(h==HKCU && flags==2 && (same(name,RUN_NAME)||same(name,RUN_MARK)));
    reads++;
    if(denyRead)return 5;
    Str src=same(key,RUN_KEY)?entryValue:marker;
    if(!*src)return 2;
    U bytes=(length(src)+1)*2;
    if(bytes>*size)return 234;
    memcpy(out,src,bytes);*size=bytes;return 0;
}
int RegSetKeyValueW(H h,Str key,Str name,U type,const void *v,U n){
    assert(h==HKCU && type==1 && (U)(length(v)+1)*2==n);
    if(same(key,RUN_KEY)){
        assert(same(name,RUN_NAME));if(denyWrite)return 5;
        copy(entryValue,v);changes++;
    }else{
        assert(same(key,SETTINGS)&&same(name,RUN_MARK));
        if(denyMarker)return 5;
        copy(marker,v);
    }
    return 0;
}
int RegDeleteKeyValueW(H h,Str key,Str name){
    assert(h==HKCU);
    if(same(key,RUN_KEY)){
        assert(same(name,RUN_NAME));if(denyDelete)return 5;
        entryValue[0]=0;changes++;
    }else{assert(same(key,SETTINGS)&&same(name,RUN_MARK));marker[0]=0;}
    return 0;
}
H GetShellWindow(void){return loops>=ready?(H)1:0;}
void Sleep(U ms){assert(ms==500);loops++;}
int main(void){
    argcMock=1;arguments[0]=module;
    assert(launchMode()==NORMAL && startupState()==START_OFF && !changes);
    argcMock=2;arguments[1]=RUN_SWITCH;
    assert(launchMode()==LOGON);
    arguments[1]=L"--check";assert(launchMode()==CHECK_ONLY);
    arguments[1]=L"--install";assert(launchMode()==BAD_ARGS);
    argcMock=3;assert(launchMode()==BAD_ARGS);
    assert(setStartup(START_OFF) && changes==1 && startupState()==START_HERE);
    assert(same(entryValue,L"\"C:\\Users\\Zo\u00eb Garc\u00eda\\My Apps\\DeskSets.exe\" --desksets-startup"));
    assert(!setStartup(START_OFF) && changes==1);
    denyDelete=1;assert(!setStartup(START_HERE) && startupState()==START_HERE);denyDelete=0;
    assert(setStartup(START_HERE) && !*marker && !*entryValue && changes==2);
    assert(setStartup(START_OFF));
    copy(module,L"D:\\Apps\\DeskSets.exe");
    assert(startupState()==START_MOVED && !setStartup(START_HERE));
    assert(setStartup(START_MOVED) && setStartup(START_OFF));
    copy(entryValue,L"\"C:\\Unrelated\\App.exe\" --desksets-startup");
    assert(startupState()==START_FOREIGN && !setStartup(START_HERE) && !setStartup(START_OFF));
    assert(!setStartup(START_FOREIGN) && changes==5);
    entryValue[0]=marker[0]=0;
    denyRead=1;assert(startupState()==START_ERROR && !setStartup(START_OFF));denyRead=0;
    denyMarker=1;assert(!setStartup(START_OFF) && !*entryValue);denyMarker=0;
    denyWrite=1;assert(!setStartup(START_OFF) && !*marker);denyWrite=0;
    network=1;assert(!setStartup(START_OFF));network=0;
    copy(module,L"C:\\Temp\\FromZip\\DeskSets.exe");assert(!setStartup(START_OFF));
    copy(module,L"C:\\a\"b.exe");assert(!setStartup(START_OFF));
    copy(module,L"C:\\");for(int i=3;i<250;i++)module[i]='x';
    copy(module+250,L".exe");assert(!setStartup(START_OFF));
    assert(changes==5 && !*entryValue);
    ready=8;waitForShell();assert(loops==9);
    loops=0;ready=90;waitForShell();assert(loops==80);
    loops=0;ready=0;listSize=17;waitForShell();assert(loops==80);
    assert(reads>10 && !writes && !recorded);
    puts("PASS startup: quoted Unicode path, opt-in/out, moved EXE, no takeover, denied writes, invalid paths, CLI, shell readiness and timeout.");
}
