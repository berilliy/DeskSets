// Real test files under a temporary directory. Only the Windows bindings are mocked.
#define _GNU_SOURCE
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>
#include <errno.h>
#include "app.c"
#define GetFileAttributesW unusedAttrs
#define CreateDirectoryW unusedMkdir
#define SHGetKnownFolderPath unusedKnown
#include "mock_paths.h"
#undef GetFileAttributesW
#undef CreateDirectoryW
#undef SHGetKnownFolderPath
static W publicArea[]=L"C:\\Users\\Public\\Desktop";
static U tokenCount;
static int deny,cancelAfter,copyFail,noSpace,readOnly;
int GetDiskFreeSpaceExW(Str path,N *available,N *total,N *freeBytes){
    assert(same(path,base));*available=noSpace?32:1024ULL*1024*1024;return 1;
}
H CreateFileW(Str path,U access,U share,H sec,U create,U flags,H tmpl){
    assert(access==2 && share==7 && create==3 && flags==0x02000000 && localDir(path));
    return readOnly?NO_HANDLE:(H)55;
}
int CloseHandle(H h){assert(h==(H)55);return 1;}
static char *fs(Str path){
    static char pool[16][512];static int n;
    char *p=pool[n++%16];int i;
    assert(path[0]=='C' && path[1]==':' && path[2]=='\\');
    for(i=0;path[i];i++){assert(i<510 && path[i]<128);p[i]=path[i]=='\\'?'/':(char)path[i];}
    p[i]=0;assert(!strstr(p,".."));return p;
}
U GetFileAttributesW(Str p){
    struct stat s;
    if(lstat(fs(p),&s)<0){mockError=errno==ENOENT?2:5;return 0xffffffff;}
    return S_ISDIR(s.st_mode)?16:S_ISLNK(s.st_mode)?0x400:0x20;
}
int CreateDirectoryW(Str s,H ignored){return !mkdir(fs(s),0700);}
int SHGetKnownFolderPath(const Guid *id,U flags,H h,W **out){
    if(equal(id,&publicID))*out=publicArea;
    else if(equal(id,&profileId))*out=profile;
    else *out=folder;
    return 0;
}
int CoCreateGuid(Guid *id){*id=(Guid){.a=++tokenCount};return 0;}
static void makeFile(Str dir,Str leaf,const char *value){
    W path[CAP];copy(path,dir);add(path,L"\\");add(path,leaf);
    FILE *f=fopen(fs(path),"wx");assert(f);assert(fputs(value,f)>=0);fclose(f);
}
static void checkFile(Str dir,Str leaf,const char *value){
    W path[CAP];copy(path,dir);add(path,L"\\");add(path,leaf);
    if(!value){assert(absent(path));return;}
    FILE *f=fopen(fs(path),"r");assert(f);char buf[60];
    assert(fgets(buf,sizeof(buf),f));assert(!strcmp(buf,value));fclose(f);
}
int CopyFileW(Str from,Str to,int exclusive){
    assert(exclusive);if(copyFail)return 0;
    FILE *s=fopen(fs(from),"r");assert(s);
    FILE *t=fopen(fs(to),"wx");if(!t){fclose(s);return 0;}
    int ch;while((ch=fgetc(s))!=EOF)fputc(ch,t);fclose(t);fclose(s);return 1;
}
static int idx;
static Str files[]={L"Test.lnk",L"Browser.url",L"Report.docx",L"Folder.lnk",L"Link.lnk",L"Cafe.lnk"};
int FindNextFileW(H h,Found *f){
    while(idx<(int)COUNT(files)){
        W path[CAP];copy(path,publicArea);add(path,L"\\");add(path,files[idx]);
        copy(f->name,files[idx++]);f->hi=0;f->lo=12;f->attrs=GetFileAttributesW(path);
        if(f->attrs!=0xffffffff)return 1;
    }
    mockError=18;return 0;
}
H FindFirstFileW(Str path,Found *f){
    idx=0;if(FindNextFileW(0,f))return (H)9;
    mockError=2;return NO_HANDLE;
}
int FindClose(H h){return 1;}
typedef struct {const ItemVT *api;W name[CAP];} File;
static File fileList[24];static int nextFile,taskCount;
static File *tasks[24];
static U release(H o){return 1;}
static int redirected;
static int actual(H o,U type,W **out){
    assert(type==0x80058000u);
    *out=redirected && !same(((File*)o)->name,archive)?original:((File*)o)->name;
    return 0;
}
static const ItemVT fileVT={.unk={.release=release},.path=actual};
int SHCreateItemFromParsingName(Str p,H ctx,const Guid *id,H*out){
    assert(equal(id,&itemIID));File *f=&fileList[nextFile++];f->api=&fileVT;
    copy(f->name,p);*out=f;return 0;
}
static int flags(H o,U f){assert(f&8);return 0;}
static int owner(H o,H h){return 0;}
static int enqueue(H o,H from,H to,Str newName,H sink){
    File *s=from,*dst=to;assert(same(dst->name,archive));assert(!newName);
    tasks[taskCount++]=s;return 0;
}
static int perform(H o){
    if(deny)return -1;
    for(int i=0;i<taskCount;i++){
        if(cancelAfter==i)return -1;
        Str name=0;W out[CAP];
        assert(childName(publicArea,tasks[i]->name,&name));
        assert(linkPath(out,archive,name) && absent(out));
        assert(!rename(fs(tasks[i]->name),fs(out)));
    }
    return 0;
}
static int wasAborted(H o,int *a){*a=0;return 0;}
static const OpVT opVT={.unk={.release=release},.setFlags=flags,.owner=owner,.move=enqueue,.perform=perform,.aborted=wasAborted};
static const OpVT *fakeOp=&opVT;
int CoCreateInstance(const Guid *cls,H parent,U context,const Guid *iid,H *out){
    assert(equal(cls,&opClass) && context==1 && equal(iid,&opIID));taskCount=nextFile=0;*out=&fakeOp;return 0;
}
int RegOpenKeyExW(H h,Str key,U a,U b,H *out){return 2;}
int RegCloseKey(H h){return 0;}
int RegCreateKeyExW(H h,Str key,U a,W*n,U x,U y,H z,H*out,U*d){return 5;}
int RegQueryValueExW(H h,Str n,U*a,U*b,void*c,U*d){return 2;}
int RegSetValueExW(H h,Str n,U a,U b,const void*c,U d){return 5;}
static int signalNow;
H FindFirstChangeNotificationW(Str d,int b,U f){
    assert(same(d,sharedDir) && !b && f==1);signalNow=0;return (H)51;
}
int FindCloseChangeNotification(H h){assert(h==(H)51);return 1;}
U WaitForSingleObject(H h,U ms){assert(h==(H)51 && !ms);return signalNow?0:258;}
static int dialogs,accept;
int MessageBoxW(H h,Str m,Str title,U flags){
    dialogs++;
    if(flags&4){assert(flags&0x100);return accept?6:7;}
    return 1;
}
int main(int argc,char**argv){
    assert(argc==2 && chdir(argv[1])==0);
    assert(!mkdir("C:",0700) && !mkdir("C:/Users",0700) && !mkdir("C:/Users/Public",0700));
    copy(profile,L"C:\\Users\\Alice");
    assert(CreateDirectoryW(profile,0) && CreateDirectoryW(L"C:\\Users\\Alice\\Desktop",0));
    assert(CreateDirectoryW(publicArea,0) && setupPaths());
    assert(ensureDir(base));copy(sharedDir,publicArea);home=all[0];listSize=48;
    assert(!validLink(L"..\\foo.lnk")&&!validLink(L"abc:xyz.lnk")&&!validLink(L"File.exe"));
    makeFile(publicArea,files[0],"game");makeFile(publicArea,files[1],"website");
    makeFile(publicArea,files[2],"private data");makeFile(publicArea,files[5],"new");
    makeFile(original,files[5],"keep");
    assert(!mkdir("C:/Users/Public/Desktop/Folder.lnk",0700));
    assert(!symlink("Test.lnk","C:/Users/Public/Desktop/Link.lnk"));
    assert(findShared()==3);
    // A cancelled offer must not suppress the prompt next time.
    checkPublic();assert(!publicSignal && dialogs==1 && !tokenCount);
    checkFile(publicArea,files[0],"game");checkFile(original,files[0],0);
    assert(findShared()==3 && collectGoals());
    listSize=32;assert(!prepareSplit());listSize=48;
    noSpace=1;assert(!prepareSplit());noSpace=0;
    readOnly=1;assert(!prepareSplit());readOnly=0;
    checkFile(publicArea,files[0],"game");
    assert(prepareSplit());
    redirected=1;assert(!queueArchive());redirected=0;
    checkFile(publicArea,files[0],"game");
    deny=1;assert(!queueArchive());Summary s=publishSplit();
    assert(!s.moved);checkFile(original,files[0],0);
    checkFile(publicArea,files[1],"website");deny=0;
    assert(prepareSplit());
    cancelAfter=1;assert(!queueArchive());s=publishSplit();
    assert(s.complete==1 && s.moved==1 && !s.failed);
    checkFile(archive,files[0],"game");
    checkFile(publicArea,files[0],0);checkFile(publicArea,files[1],"website");
    for(int j=0;j<3;j++)checkFile(destDirs[j],files[0],"game");
    W personal[CAP];assert(linkPath(personal,destDirs[1],files[0]));
    assert(!unlink(fs(personal)));
    checkFile(destDirs[1],files[0],0);checkFile(original,files[0],"game");
    checkFile(destDirs[2],files[0],"game");checkFile(archive,files[0],"game");
    assert(findShared()==2);cancelAfter=-1;
    assert(collectGoals() && prepareSplit() && queueArchive());
    makeFile(destDirs[2],files[1],"arrived during move");
    s=publishSplit();assert(s.complete==2 && !s.failed);
    checkFile(destDirs[2],files[1],"arrived during move");
    checkFile(destDirs[2],L"Browser (2).url","website");
    checkFile(original,L"Cafe (2).lnk","new");checkFile(original,files[5],"keep");
    checkFile(publicArea,files[2],"private data");checkFile(publicArea,files[5],0);
    // A later launch must never resurrect a deleted personal copy.
    assert(findShared()==0);checkPublic();assert(dialogs==1 && publicSignal && !publicChanged());
    checkFile(destDirs[1],files[0],0);
    assert(linkPath(personal,original,files[1]) && !unlink(fs(personal)));
    checkFile(destDirs[1],files[1],"website");
    checkFile(destDirs[2],L"Browser (2).url","website");
    // A new shared link should be handled even with only one desktop.
    listSize=16;makeFile(publicArea,files[1],"replacement");
    signalNow=1;assert(publicChanged());accept=1;checkPublic();assert(dialogs==2 && resuming && notify && !publicChanged());
    checkFile(original,files[1],"replacement");checkFile(publicArea,files[1],0);
    checkFile(destDirs[1],files[1],"website");checkFile(destDirs[1],L"Browser (2).url",0);
    // Copy failure never loses the original or overwrites its namesake.
    makeFile(publicArea,files[0],"another");copyFail=1;
    suggestSplit();assert(dialogs==4);
    checkFile(archive,files[0],"another");checkFile(original,files[0],"game");
    checkFile(original,L"Test (2).lnk",0);
    assert(!valid(&pendingArchive));pendingArchive=archiveId;
    recoverArchive();assert(!valid(&pendingArchive) && dialogs==5);
    recoverArchive();assert(dialogs==5);
    checkFile(archive,files[0],"another");checkFile(original,L"Test (2).lnk",0);
    copyFail=0;int was=dialogs;
    scanPublic();assert(!publicPending && dialogs==was && publicSignal);
    makeFile(publicArea,files[0],"new public shortcut");
    scanPublic();assert(publicPending && dialogs==was && publicSignal);
    checkFile(publicArea,files[0],"new public shortcut");
    puts("PASS: logon scans without consent or changes.");
    puts("PASS: low disk, unwritable destinations, interrupted archive migration.");
    puts("PASS: real test files on 3 desktops, independent deletion both ways, retry, no resurrection, 1 desktop, collisions, links, documents, denied/partial moves, failed copy.");
}
