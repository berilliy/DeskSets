// Simulated Windows shell. Build with the command in test.sh.
#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "app.c"
#include "mock_paths.h"

static int touched,watchFails;
H FindFirstChangeNotificationW(Str path,int b,U flags){assert(same(path,active)&&!b&&flags==7);return watchFails?(H)(S)-1:(H)101;}
int FindCloseChangeNotification(H h){assert(h==(H)101);return 1;}
int FindNextChangeNotification(H h){touched=0;return 1;}
U WaitForSingleObject(H h,U ms){assert(!ms);return touched?0:258;}
H GetAncestor(H h,U what){return (H)20;}
H GetForegroundWindow(void){return (H)20;}
int GetCursorPos(Point *pt){return 0;}
H WindowFromPoint(Point pt){return (H)22;}
static N clockMs=10000;
static int blocked,arrange,press,batched=1,iconCount=3,positionCalls,putCalls,shown,oldRunning,styles;
static int trayFailures,dialogs,saw05;
static int guiTime=90,deniedCOM,oldClosed,dialogChoice=6;
static int maxWidth=1920;
static W keypath[10][CAP],entryname[10][12][CAP];
static unsigned char data[10][12][32];
static U lens[10][12];
static int keys;
static int findKey(Str path){
    for(int i=1;i<=keys;i++)if(same(keypath[i],path))return i;
    return 0;
}
int RegCreateKeyExW(H h,Str k,U res,W* c,U o,U perms,H sa,H *out,U *disp){
    assert(h==HKCU && perms==3);
    int i=findKey(k);
    if(!i){i=++keys;assert(i<10);copy(keypath[i],k);}
    *out=(H)(N)i;return 0;
}
int RegOpenKeyExW(H h,Str k,U o,U access,H *out){
    int i=findKey(k);*out=(H)(N)i;return i?0:2;
}
int RegCloseKey(H h){return 0;}
int RegQueryValueExW(H k,Str n,U *unused,U *type,void *b,U *sz){
    int i=(int)(N)k;
    for(int j=0;j<12;j++)if(same(entryname[i][j],n)){
        *type=3;if(*sz<lens[i][j])return 234;
        *sz=lens[i][j];memcpy(b,data[i][j],*sz);return 0;
    }
    return 2;
}
int RegSetValueExW(H k,Str n,U r,U type,const void *b,U sz){
    int i=(int)(N)k;assert(i>0 && i<=keys && type==3 && sz<=32);
    if(blocked)return 5;
    for(int j=0;j<12;j++){
        if(!entryname[i][j][0] || same(entryname[i][j],n)){
            copy(entryname[i][j],n);memcpy(data[i][j],b,sz);lens[i][j]=sz;return 0;
        }
    }
    assert(0);return 1;
}
int GetSystemMetrics(int i){return i==78?maxWidth:i==79?1080:0;}
N GetTickCount64(void){return clockMs;}
short GetAsyncKeyState(int i){assert(i==1 || i==2);return press?-32768:0;}
int GetLastInputInfo(LastInput *in){in->time=guiTime;return 1;}
N SetTimer(H h,N id,U ms,H f){return id;}
int KillTimer(H h,N id){return 1;}
int MessageBoxW(H h,Str msg,Str title,U flags){dialogs++;return dialogChoice;}
int Shell_NotifyIconW(U a,Tray*b){return !trayFailures;}
H FindWindowExW(H p,H prev,Str c,Str name){
    if(same(c,L"DeskSetsLite.Window")){
        if(!same(name,L"DeskSets 0.5 · Windows 11"))return 0;
        saw05++;return oldRunning?(H)31:0;
    }
    if(same(c,L"Progman"))return (H)20;
    if(same(c,L"SHELLDLL_DefView"))return (H)21;
    if(same(c,L"SysListView32"))return (H)22;
    return 0;
}
int GetWindowLongW(H h,int attr){assert(h==(H)22 && attr==-16);return styles;}
int ShowWindowAsync(H h,int flag){assert(h==(H)22 && flag==8);styles=0x10000000;shown++;return 1;}
int PostMessageW(H h,U m,N a,S b){assert(h==(H)31 && m==16);oldClosed++;oldRunning=0;return 1;}
H CreateMutexW(H h,int b,Str n){mockError=oldRunning?183:0;return (H)99;}
int CloseHandle(H h){return 1;}
void Sleep(U t){clockMs+=t;}
static Point coords[3];
static W location[CAP],otherFolder[CAP];
static int behind,reloads,holdView,refreshDenied;
static int line,rel;
static int getCount(H h,U flags,int *n){assert(flags==2);*n=iconCount;return 0;}
static int pos(H h,H item,Point *pt){*pt=coords[(N)item-1];positionCalls++;return 0;}
static int setMany(H h,U n,H *items,Point *pt,U flags){
    if(!batched && n>1)return -1;
    assert(flags==0x80000080 || flags==0x80);
    for(U i=0;i<n;i++)coords[(N)items[i]-1]=pt[i];
    putCalls++;return 0;
}
static int autoMode(H h){return arrange?0:1;}
static U releaseMock(H obj){rel++;return 1;}
static int next(H en,U count,H *ids,U *got){
    if(!batched && count>1)return -1;
    *got=0;
    while(line<iconCount && *got<count){ids[(*got)++]=(H)(N)(++line);}
    return *got<count;
}
static const EnumVT enumVT={.unk={.release=releaseMock},.next=next};
static const EnumVT *enumObj=&enumVT;
static int sequence(H h,U f,const Guid *id,H *out){
    assert(f==2 && equal(id,&enumIID));line=0;*out=&enumObj;return 0;
}
static int at(H h,int index,H *out){*out=(H)(N)(index+1);return 0;}
static int reload(H v){
    reloads++;
    if(!holdView)behind=0;
    return 0;
}
static const ShellViewVT nativeVT={.unk={.release=releaseMock},.refresh=reload};
static const ShellViewVT *nativeObj=&nativeVT;
static int queryNative(H h,const Guid *id,H *out){
    assert(equal(id,&shellViewIID));if(refreshDenied)return -1;
    *out=&nativeObj;return 0;
}
static const ViewVT viewVT={.unk={.query=queryNative,.release=releaseMock},.count=getCount,.position=pos,
    .place=setMany,.autoArrange=autoMode,.items=sequence,.item=at};
static const ViewVT *viewObj=&viewVT;
static int queryFolder(H src,const Guid *id,H *out){
    assert(equal(id,&viewIID));*out=&viewObj;return 0;
}
static const Unknown shellVT={.query=queryFolder,.release=releaseMock};
static const Unknown *shellObj=&shellVT;
static int getView(H h,H *out){*out=&shellObj;return 0;}
static const BrowserVT browserVT={.unk={.release=releaseMock},.activeView=getView};
static const BrowserVT *browserObj=&browserVT;
static int getService(H h,const Guid *id,const Guid *iid,H *out){
    assert(equal(id,&browserSID) && equal(iid,&browserIID));*out=&browserObj;return 0;
}
static const ServiceVT svt={.unk={.release=releaseMock},.service=getService};
static const ServiceVT *srvObj=&svt;
static int getProvider(H h,const Guid *iid,H *out){
    assert(equal(iid,&providerIID));*out=&srvObj;return 0;
}
static const Unknown dispVT={.query=getProvider,.release=releaseMock};
static const Unknown *dispObj=&dispVT;
static int swFind(H h,Variant *a,Variant *b,int desktop,int *wnd,int need,H *out){
    assert(a->vt==3 && a->data[0]==0 && b->vt==0 && desktop==8 && need==1);
    *out=&dispObj;return 0;
}
static const WindowsVT winVT={.unk={.release=releaseMock},.find=swFind};
static const WindowsVT *winObj=&winVT;
int CoCreateInstance(const Guid *cls,H outer,U flags,const Guid *id,H *out){
    if(deniedCOM)return -1;
    assert(equal(cls,&shellClass) && flags==4 && equal(id,&shellIID));
    *out=&winObj;return 0;
}
int SHGetNameFromIDList(H pidl,U type,W **name){
    assert(type==0x80028000);
    if(pidl==(H)1){copy(location,behind?otherFolder:active);add(location,L"\\Sample.txt");*name=location;}
    else if(pidl==(H)2)*name=L"C:\\Users\\Public\\Desktop\\Shared.lnk";
    else *name=L"::{645FF040-5081-101B-9F08-00AA002F954E}";
    return 0;
}
static void switchTo(Guid g){
    current=g;clockMs+=1000;syncNow();
    assert(!stop && equal(&folderID,&g));
    coords[0]=(Point){15,15};coords[1]=(Point){15,95};coords[2]=(Point){15,175};
}
static void waitLayout(void){
    for(int i=0;i<4 && phase;i++){clockMs=due;placeTick();}
}
int main(void){
    oldRunning=1;logon=1;
    assert(!acquire() && !dialogs && oldRunning && !oldClosed && !saw05);logon=0;
    dialogChoice=7;assert(!acquire() && !oldClosed && oldRunning);
    dialogChoice=6;assert(acquire() && oldClosed==1 && !oldRunning && saw05==2);
    assert(setupPaths());choose(original);copy(active,original);
    copy(sharedDir,L"C:\\Users\\Public\\Desktop");
    home=folderID=all[0];enabled=1;
    ensureIcons();assert(shown==1);
    ensureIcons();assert(shown==1);
    styles=0;dialogChoice=7;ensureIcons();assert(shown==1);dialogChoice=6;
    syncNow();assert(!writes && !notify);
    Point middle={943,520},corner={160,70};
    coords[0]=middle;coords[1]=(Point){221,42};coords[2]=(Point){45,38};
    Report inspect=layout(&home,INSPECT,0);
    assert(inspect.shared==1 && inspect.read==3 && !putCalls && !keys);
    assert(rel==6);
    switchTo(all[1]);assert(lastSave.read==3 && keys==1);waitLayout();
    assert(!putCalls);
    coords[0]=corner;switchTo(home);
    assert(lastSave.read==3 && keys==2);
    waitLayout();assert(samePt(coords[0],middle) && coords[1].x==221 && putCalls==1);
    switchTo(all[1]);batched=0;waitLayout();assert(samePt(coords[0],corner) && putCalls==4);
    batched=1;switchTo(home);clockMs=due;placeTick();
    assert(samePt(coords[0],middle));coords[0]=(Point){16,16};waitLayout();
    assert(samePt(coords[0],middle));
    switchTo(all[1]);clockMs=due;placeTick();
    guiTime++;coords[0]=(Point){692,341};waitLayout();
    assert(coords[0].x==692); // a real move after the first pass must win
    switchTo(home);waitLayout();assert(samePt(coords[0],middle));
    switchTo(all[1]);waitLayout();assert(coords[0].x==692);
    // Simulate a race with the timer and a rapid user switch.
    int putsBefore=putCalls;
    switchTo(home);current=all[1];waitLayout();assert(putCalls==putsBefore);
    syncNow();waitLayout();assert(coords[0].x==692);
    switchTo(home);waitLayout();assert(samePt(coords[0],middle));
    // Earlier layout remains valid through a sequence of rapid passes.
    for(int i=0;i<300;i++){
        clockMs+=140;current=all[(i+1)%2];syncNow();
        coords[0]=(Point){15,15};
    }
    waitLayout();assert(samePt(coords[0],middle));
    putsBefore=putCalls;
    arrange=1;switchTo(all[1]);waitLayout();
    assert(lastLoad.autoArrange && putsBefore==putCalls);arrange=0;
    maxWidth=1280;Report changed=layout(&all[1],APPLY,0);
    assert(changed.skip==3 && !changed.moved);maxWidth=1920;
    press=1;Report dontTouch=layout(&all[1],APPLY,0);assert(dontTouch.err==6 && !dontTouch.moved);press=0;
    blocked=1;coords[0]=(Point){711,77};
    assert(layout(&all[1],CAPTURE,0).err==2);blocked=0;
    forgetView();deniedCOM=1;assert(layout(&all[1],INSPECT,0).err==3);deniedCOM=0;
    assert(layout(&all[1],INSPECT,0).read==3);
    // Read the old per-file registry format only for personal files on extra desktops.
    listSize=48;H legacy=layoutKey(&all[2],KEY02,1);
    Point old={527,253};RegSetValueExW(legacy,L"Sample.txt",0,3,&old,sizeof(old));
    RegSetValueExW(legacy,L"Shared.lnk",0,3,&old,sizeof(old));
    switchTo(all[2]);waitLayout();assert(samePt(coords[0],old) && coords[1].x==15);
    // Monitored, idle desktops do not block a switch on per-icon COM reads.
    monitorOn=1;watchFolder();
    clockMs+=1200;idleTick();assert(!layoutDirty);
    int reads=positionCalls;
    switchTo(all[1]);assert(fastUsed && reads==positionCalls);waitLayout();
    clockMs+=1200;idleTick();assert(!layoutDirty);
    press=1;idleTick();assert(mouseDown && layoutDirty);
    coords[0]=middle;press=0;idleTick();clockMs+=220;idleTick();
    assert(!layoutDirty && !mouseDown);
    reads=positionCalls;switchTo(home);assert(fastUsed && positionCalls==reads);waitLayout();
    switchTo(all[1]);waitLayout();assert(samePt(coords[0],middle));
    touched=1;coords[0]=corner;
    switchTo(home);assert(!fastUsed);waitLayout();
    switchTo(all[1]);waitLayout();assert(samePt(coords[0],corner));
    watchFails=1;watchFolder();assert(!fastSwitch());watchFails=0;watchFolder();
    switchTo(all[2]);waitLayout();
    iconCount=0;
    assert(layout(&all[2],CAPTURE,0).total==0);
    iconCount=3;
    // Do not persist, or put positions on, icons from the outgoing view.
    assert(!reloads);
    copy(otherFolder,active);
    switchTo(home);behind=1;
    assert(layout(&home,CAPTURE,0).stale);
    putsBefore=putCalls;clockMs=due;placeTick();
    assert(lastLoad.stale && reloads==1 && !behind && !staleWarned && putCalls==putsBefore);
    waitLayout();assert(!lastLoad.stale && samePt(coords[0],middle));
    // Even under auto-arrange the source folder must be checked.
    copy(otherFolder,active);
    switchTo(all[1]);behind=1;arrange=1;waitLayout();
    assert(reloads==2 && !behind && !staleWarned);arrange=0;
    copy(otherFolder,active);switchTo(all[2]);
    behind=holdView=1;
    putsBefore=putCalls;waitLayout();
    assert(lastLoad.stale && reloads==3 && staleWarned && putCalls==putsBefore);
    behind=holdView=0;
    refreshDenied=1;assert(!reloadView());refreshDenied=0;
    finish();assert(same(active,original) && closing);
    assert(layout(&home,EXIT_HOME,0).moved==3 && samePt(coords[0],middle));
    // Simulate process restart with matching / missing journal records.
    closing=stop=0;enabled=1;current=home;
    W path[CAP];assert(pathFor(&all[1],path));
    assert(switchPath(path) && ownedChange());
    int n=dialogs;dialogChoice=7;
    assert(recoverFolder(1) && same(active,original) && !recorded && dialogs==n);
    choose(path);copy(active,path);
    assert(!recoverFolder(1) && same(active,path) && dialogs==n+1);
    dialogChoice=6;assert(recoverFolder(1) && same(active,original));
    assert(switchPath(path));denied=1;
    assert(!recoverFolder(1) && same(active,path) && recorded);denied=0;
    assert(recoverFolder(1) && !recorded);
    // Explorer restarts. Preserve in-flight COM pointers until the next sync.
    trayFailures=1;newExplorer();assert(resetView && resuming);
    trayRetry();trayRetry();assert(trayRetries==2 && enabled);
    trayFailures=0;trayRetry();assert(!trayRetries);
    syncNow();assert(!resetView && !resuming && phase);waitLayout();
    switchTo(all[1]);waitLayout();assert(ownedChange());
    trayFailures=1;newExplorer();
    for(int t=0;t<20;t++)trayRetry();
    assert(closing && !enabled && same(active,original) && !recorded);
    puts("PASS lifecycle: update 0.5, duplicate logon, restart recovery, prior release recovery, denied restore, tray retries and safe stop.");
    puts("PASS native layout: visibility, COM discovery, public vs personal, legacy, drag, 300 switches, stale events and wrong-folder views, recovery, display changes, fallback, exit.");
}
