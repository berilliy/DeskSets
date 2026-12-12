#include "explorer.h"
#define KEYPOS SETTINGS L"\\Positions03\\"
#define KEY02 SETTINGS L"\\Layout\\"
typedef struct { Point pt; int width,height; } Saved;
typedef struct {
    int total,identified,read,shared,matched,moved,skip,autoArrange,err,stale;
} Report;
enum { INSPECT, CAPTURE, APPLY, VERIFY, RECHECK, EXIT_HOME };
static Report lastSave,lastLoad;
static H batchIDs[MAXICONS];
static Point batchXY[MAXICONS];
static W sharedDir[CAP];
static const Guid publicID={0xc4aa340d,0xf20f,0x4863,{0xaf,0xef,0xf8,0x7e,0xf2,0xe6,0xba,0x25}};
static int childName(Str dir,Str identity,Str *leaf){
    int n=length(dir);
    if(!n || length(identity)<=n+1 || identity[n]!='\\' ||
       CompareStringOrdinal(dir,n,identity,n,1)!=2)return 0;
    *leaf=identity+n+1;
    for(Str i=*leaf;*i;i++)if(*i=='\\' || *i=='/')return 0;
    return 1;
}
static H layoutKey(const Guid *id,Str root,int create){
    W path[160];
    copy(path,root);
    if(StringFromGUID2(id,path+length(root),40)!=39)return 0;
    H k=0;
    if(create){
        if(RegCreateKeyExW(HKCU,path,0,0,0,3,0,&k,0))return 0;
    }else if(RegOpenKeyExW(HKCU,path,0,1,&k))return 0;
    return k;
}
static int getBin(H key,Str name,void *out,U size){
    U type=0,n=size;
    return key && !RegQueryValueExW(key,name,0,&type,out,&n) && type==3 && n==size;
}
static int isOnScreen(Point pt,int width,int height){
    int x=GetSystemMetrics(76),y=GetSystemMetrics(77);
    // Explorer reports view-relative coordinates, including configurations
    // with a secondary monitor to the left of the primary monitor.
    return pt.x>=(x<0?x:0)-64 && pt.y>=(y<0?y:0)-64 &&
        pt.x<width && pt.y<height;
}
static int samePt(Point a,Point b){return a.x==b.x && a.y==b.y;}
static int sameDesktop(const Guid *id){
    Snapshot s;W expected[CAP],now[CAP];
    return snapshot(&s) && equal(&s.current,id) && pathFor(id,expected) &&
        same(expected,active) && readDesktop(now) && same(now,active);
}
static int homeRestored(const Guid *id){
    W now[CAP];
    return equal(id,&home) && same(active,original) && readDesktop(now) && same(now,original);
}
static int dragging(void){return (GetAsyncKeyState(1)&0x8000) || (GetAsyncKeyState(2)&0x8000);}
// A successful known-folder write does not mean the desktop has finished
// updating. Verify the view before applying or saving any positions, even
// for a never-seen desktop without a layout key.
static W *names[MAXICONS];
static int oldItem(Str path,int verifyDisk){
    if(!path[0] || path[1]!=':' || path[2]!='\\')return 0;
    Str leaf=0;
    if(childName(active,path,&leaf) || childName(sharedDir,path,&leaf)){
        if(!verifyDisk || GetFileAttributesW(path)!=0xffffffff)return 0;
        U error=GetLastError();return error==2 || error==3;
    }
    W parent[CAP];
    int i=length(path);
    while(i && path[i-1]!='\\')i--;
    if(!i || i>CAP)return 0;
    for(int j=0;j<i-1;j++)parent[j]=path[j];
    parent[i-1]=0;
    return same(parent,original) || managed(parent);
}
// Capture runs before SHSetKnownFolderPath. Apply always uses newly enumerated
// PIDLs from the target view. No pointer to an item survives a folder switch.
static Report layout(const Guid *id,int mode,int protectOld){
    Report r={0};
    H key=0,legacy=0;
    int width=GetSystemMetrics(78),height=GetSystemMetrics(79);
    if(width<1 || height<1){r.err=1;return r;}
    if(mode!=INSPECT){
        key=layoutKey(id,KEYPOS,mode==CAPTURE);
        if(mode!=CAPTURE && !equal(id,&home))legacy=layoutKey(id,KEY02,0);
        if(mode==CAPTURE && !key){r.err=2;return r;}
    }
    H v=explorerView();
    if(!v){r.err=3;goto done;}
    const ViewVT *api=VT(ViewVT,v);
    int autoMode=api->autoArrange(v);
    r.autoArrange=(autoMode==0);
    int count=enumerate(v);
    if(count<0){
        forgetView();r.err=4;goto done;
    }
    r.total=count;
    int batch=0;
    for(int i=0;i<count;i++){
        if(!getIdentity(pidls[i],&names[i]))continue;
        r.identified++;
        if(oldItem(names[i],mode==APPLY || mode==EXIT_HOME || lastLoad.stale)){
            r.stale=1;r.err=8;
        }
    }
    if(r.stale || (mode!=INSPECT && (r.autoArrange || (!key && !legacy))))goto releaseItems;
    for(int i=0;i<count;i++){
        H item=pidls[i];
        W *name=names[i];
        if(!name)continue;
        Str leaf=0;
        int local=childName(active,name,&leaf);
        if(!local && childName(sharedDir,name,&leaf))r.shared++;
        Saved saved={0};
        int found=getBin(key,name,&saved,sizeof(saved));
        if(!found && local && legacy && getBin(legacy,leaf,&saved.pt,sizeof(Point))){
            saved.width=width;saved.height=height;found=1;
        }
        int fits=found && saved.width==width && saved.height==height &&
            isOnScreen(saved.pt,width,height);
        if(fits)r.matched++;
        if(mode==CAPTURE || mode==INSPECT){
            Point pos;
            lastCOM=api->position(v,item,&pos);
            if(lastCOM==0 && isOnScreen(pos,width,height)){
                r.read++;
                if(mode==CAPTURE && !(protectOld && found) && (!fits || !samePt(pos,saved.pt))){
                    Saved now={pos,width,height};
                    if(RegSetValueExW(key,name,0,3,&now,sizeof(now)))r.err=2;
                }
            }
        }else if(fits){
            int place=1;
            if(mode==VERIFY || mode==RECHECK){
                Point current;
                lastCOM=api->position(v,item,&current);
                if(lastCOM==0 && samePt(current,saved.pt)){r.read++;place=0;}
            }
            if(place && mode!=VERIFY){
                batchIDs[batch]=item;
                batchXY[batch++]=saved.pt;
            }
        }else if(found)r.skip++;
    }
    if(batch){
        if(dragging() || !(mode==EXIT_HOME?homeRestored(id):sameDesktop(id)))r.err=6;
        else if(!applyPositions(v,batch,batchIDs,batchXY))r.err=5;
        else r.moved=batch;
    }
    if(count && (!r.identified || ((mode==CAPTURE || mode==INSPECT) && !r.read)))r.err=7;
releaseItems:
    for(int i=0;i<count;i++){
        if(names[i])CoTaskMemFree(names[i]);
        names[i]=0;
    }
    freeIDs(count);
done:
    if(key)RegCloseKey(key);
    if(legacy)RegCloseKey(legacy);
    return r;
}
