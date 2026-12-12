// Desktop COM view. ABI declarations below are limited to the exact interface
// members used in the Windows SDK. No Explorer process memory or window hooks.
typedef struct { unsigned short vt, r1, r2, r3; N data[2]; } Variant;
_Static_assert(sizeof(Variant)==24,"Win64 VARIANT");
typedef int (*Query)(H,const Guid*,H*);
typedef U (*Release)(H);
typedef void (*Slot)(void);
typedef struct {Query query; Slot addRef; Release release;} Unknown;
typedef struct {
    Unknown unk;
    Slot dispatch[4],count,item,newEnum,reg,pending,revoke,navigate,activate;
    int (*find)(H,Variant*,Variant*,int,int*,int,H*);
} WindowsVT;
typedef struct {Unknown unk;int (*service)(H,const Guid*,const Guid*,H*);} ServiceVT;
typedef struct {Unknown unk;Slot oleWindow[2],methods[10];int (*activeView)(H,H*);} BrowserVT;
typedef struct {
    Unknown unk;
    Slot mode,setMode,folder;
    int (*item)(H,int,H*);
    int (*count)(H,U,int*);
    int (*items)(H,U,const Guid*,H*);
    Slot marked,focused;
    int (*position)(H,H,Point*);
    Slot spacing,defaultSpacing;
    int (*autoArrange)(H);
    Slot select;
    int (*place)(H,U,H*,Point*,U);
} ViewVT;
typedef struct {Unknown unk;int (*next)(H,U,H*,U*);} EnumVT;
#define SLOT(t,m,n) _Static_assert(__builtin_offsetof(t,m)==(n)*8,"COM method offset")
SLOT(WindowsVT,find,15);SLOT(ServiceVT,service,3);SLOT(BrowserVT,activeView,15);
SLOT(ViewVT,position,11);SLOT(ViewVT,autoArrange,14);SLOT(ViewVT,place,16);
#define VT(t,obj) (*(const t *const *)(obj))
static void drop(H obj){if(obj)VT(Unknown,obj)->release(obj);}
static const Guid shellClass={0x9ba05972,0xf6a8,0x11cf,{0xa4,0x42,0x00,0xa0,0xc9,0x0a,0x8f,0x39}};
static const Guid shellIID={0x85cb6900,0x4d95,0x11cf,{0x96,0x0c,0x00,0x80,0xc7,0xf4,0xee,0x85}};
static const Guid providerIID={0x6d5140c1,0x7436,0x11ce,{0x80,0x34,0x00,0xaa,0x00,0x60,0x09,0xfa}};
static const Guid browserSID={0x4c96be40,0x915c,0x11cf,{0x99,0xd3,0x00,0xaa,0x00,0x4a,0xe8,0x37}};
static const Guid browserIID={0x000214e2,0,0,{0xc0,0,0,0,0,0,0,0x46}};
static const Guid viewIID={0xcde725b0,0xccc9,0x4519,{0x91,0x7e,0x32,0x5d,0x72,0xfa,0xb4,0xce}};
static const Guid enumIID={0x000214f2,0,0,{0xc0,0,0,0,0,0,0,0x46}};
static H shellView;
static int lastCOM;
static void forgetView(void){H old=shellView;shellView=0;drop(old);}
static H explorerView(void){
    if(shellView)return shellView;
    H windows=0,disp=0,service=0,browser=0,view=0,result=0;
    Variant location={0},empty={0};
    location.vt=3; // VT_I4, CSIDL_DESKTOP = 0
    int hwnd=0;
    lastCOM=CoCreateInstance(&shellClass,0,4,&shellIID,&windows);
    if(lastCOM>=0 && windows)
        lastCOM=VT(WindowsVT,windows)->find(windows,&location,&empty,8,&hwnd,1,&disp);
    if(lastCOM==0 && disp)
        lastCOM=VT(Unknown,disp)->query(disp,&providerIID,&service);
    if(lastCOM>=0 && service)
        lastCOM=VT(ServiceVT,service)->service(service,&browserSID,&browserIID,&browser);
    if(lastCOM>=0 && browser)
        lastCOM=VT(BrowserVT,browser)->activeView(browser,&view);
    if(lastCOM>=0 && view)
        lastCOM=VT(Unknown,view)->query(view,&viewIID,&result);
    drop(view);drop(browser);drop(service);drop(disp);drop(windows);
    if(lastCOM>=0)shellView=result;
    else drop(result);
    return shellView;
}
// Ask Explorer to re-read a view only when it still shows the old folder.
typedef struct {Unknown unk;Slot ole[2],accelerate,modeless,activate;int (*refresh)(H);} ShellViewVT;
SLOT(ShellViewVT,refresh,8);
static const Guid shellViewIID={0x000214e3,0,0,{0xc0,0,0,0,0,0,0,0x46}};
static int reloadView(void){
    H v=explorerView(),sv=0;
    if(!v || VT(Unknown,v)->query(v,&shellViewIID,&sv)<0 || !sv)return 0;
    int hr=VT(ShellViewVT,sv)->refresh(sv);
    drop(sv);
    return hr==0;
}
// PIDLs are returned by Explorer and live only until the end of this pass.
#define MAXICONS 4096
static H pidls[MAXICONS];
static void freeIDs(int count){
    for(int i=0;i<count;i++){CoTaskMemFree(pidls[i]);pidls[i]=0;}
}
static int enumerate(H v){
    const ViewVT *api=VT(ViewVT,v);
    int count=0,n=0;
    lastCOM=api->count(v,2,&count); // SVGIO_ALLVIEW
    if(lastCOM<0 || count<0 || count>MAXICONS)return -1;
    if(!count)return 0;
    H en=0;
    lastCOM=api->items(v,2,&enumIID,&en);
    if(lastCOM>=0 && en){
        while(n<count){
            U got=0,want=(U)(count-n);if(want>64)want=64;
            lastCOM=VT(EnumVT,en)->next(en,want,pidls+n,&got);
            if(lastCOM<0 || !got)break;
            n+=(int)got;
            if(lastCOM==1)break;
        }
        drop(en);
        if(n==count)return n;
        freeIDs(n);
    }
    // Fallback for shell views that reject batched enumeration.
    for(int i=0;i<count;i++){
        pidls[i]=0;lastCOM=api->item(v,i,&pidls[i]);
        if(lastCOM<0 || !pidls[i]){freeIDs(i);return -1;}
    }
    return count;
}
static int getIdentity(H pidl,W **out){
    *out=0;
    // A desktop-relative PIDL is absolute in the shell namespace.
    if(SHGetNameFromIDList(pidl,0x80028000u,out)>=0 && *out)return 1;
    return SHGetNameFromIDList(pidl,0x80018001u,out)>=0 && *out;
}
static int applyPositions(H v,int count,H *ids,Point *points){
    if(count==0)return 1;
    const ViewVT *api=VT(ViewVT,v);
    // SVSI_POSITIONITEM | SVSI_NOSTATECHANGE. Leave the selection and focus untouched.
    lastCOM=api->place(v,(U)count,ids,points,0x80000080u);
    if(lastCOM==0)return 1;
    for(int i=0;i<count;i++){
        lastCOM=api->place(v,1,ids+i,points+i,0x80);
        if(lastCOM!=0)return 0;
    }
    return 1;
}
