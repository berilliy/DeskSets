#define CAP 320
#define COUNT(x) (sizeof(x)/sizeof((x)[0]))
static const Guid desktopId={0xb4bfcc3a,0xdb2c,0x424c,{0xb0,0x29,0x7f,0xe9,0x9a,0x87,0xc6,0x41}};
static const Guid profileId={0x5e6c858f,0x0e22,0x4760,{0x9a,0xfe,0xea,0x33,0x17,0xb6,0x71,0x73}};
#define EXPLORER L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer"
#define DESKS EXPLORER L"\\VirtualDesktops"
#define SETTINGS L"Software\\DeskSetsLite"
#define SHELL_DIRS EXPLORER L"\\User Shell Folders"
static W original[CAP],base[CAP],prefix[CAP],active[CAP];
static Guid home;
static int length(Str s){ int n=0; while(s[n]) n++; return n; }
static void copy(W *dst, Str s){ while((*dst++=*s++)){} }
static void add(W *dst,Str s){ copy(dst+length(dst),s); }
static int same(Str a,Str b){ return CompareStringOrdinal(a,-1,b,-1,1)==2; }
static int equal(const Guid *a,const Guid *b){
    for(U i=0;i<sizeof(Guid);i++) if(((const unsigned char*)a)[i]!=((const unsigned char*)b)[i])return 0;
    return 1;
}
static int valid(const Guid *id){
    static const Guid empty={0};
    return !equal(id,&empty);
}
static int localDir(Str s){
    U a=GetFileAttributesW(s);
    return a!=0xffffffff && (a&0x410)==0x10; // no junctions or symbolic links
}
static int ensureDir(Str s){
    if(GetFileAttributesW(s)==0xffffffff && GetLastError()==2) CreateDirectoryW(s,0);
    return localDir(s);
}
static int known(const Guid *id,W *out){
    W *s=0;
    if(SHGetKnownFolderPath(id,0x4000,0,&s)<0 || !s)return 0;
    int ok=length(s)<CAP;
    if(ok)copy(out,s);
    CoTaskMemFree(s);
    return ok;
}
static int setupPaths(void){
    W p[CAP],drive[4];
    if(!known(&profileId,p)||length(p)<4||length(p)>180||p[1]!=':'||p[2]!='\\')return 0;
    drive[0]=p[0];drive[1]=':';drive[2]='\\';drive[3]=0;
    if(GetDriveTypeW(drive)!=3 || !localDir(p))return 0;
    copy(original,p);add(original,L"\\Desktop");
    copy(base,p);add(base,L"\\DeskSets");
    copy(prefix,base);add(prefix,L"\\Desk-");
    return localDir(original);
}
static int pathFor(const Guid *g,W *out){
    if(!valid(g))return 0;
    if(equal(g,&home)){ copy(out,original);return 1; }
    copy(out,prefix);
    return StringFromGUID2(g,out+length(prefix),40)==39;
}
static int managed(Str s){
    int n=length(prefix);
    Guid g; W canonical[CAP];
    if(length(s)!=n+38 || s[n]!='{' || s[n+37]!='}')return 0;
    if(CLSIDFromString(s+n,&g)<0 || !valid(&g))return 0;
    copy(canonical,prefix);
    if(StringFromGUID2(&g,canonical+n,40)!=39)return 0;
    return same(s,canonical);
}
static int readDesktop(W *out){
    W reg[CAP]; U size=sizeof(reg),type=0;
    if(RegGetValueW(HKCU,SHELL_DIRS,L"Desktop",0xffff,&type,reg,&size)!=0 || (type!=1 && type!=2))return 0;
    if(!known(&desktopId,out)||!same(out,reg))return 0;
    return same(out,original)||managed(out);
}
// A journal entry is written *before* changing the known folder. Keep both
// endpoints so that a crash on either side of SHSetKnownFolderPath is recoverable.
// Never infer ownership from the directory name alone or redirect OneDrive.
#define JOURNAL L"PendingSwitch1"
typedef struct { Guid owner,from,to; } Transition;
static int folderGuid(Str path,Guid *id){
    if(same(path,original)){*id=home;return valid(&home);}
    return managed(path) && !CLSIDFromString(path+length(prefix),id) &&
           !equal(id,&home);
}
static int beginChange(Str old,Str next){
    Transition t={.owner=home};
    if(!valid(&home) || !folderGuid(old,&t.from) || !folderGuid(next,&t.to))return 0;
    return RegSetKeyValueW(HKCU,SETTINGS,JOURNAL,3,&t,sizeof(t))==0;
}
static void clearChange(void){
    RegDeleteKeyValueW(HKCU,SETTINGS,JOURNAL);
}
static int ownedChange(void){
    Transition t={0};Guid g;
    U bytes=sizeof(t);
    return valid(&home) && managed(active) && folderGuid(active,&g) &&
        !RegGetValueW(HKCU,SETTINGS,JOURNAL,8,0,&t,&bytes) && bytes==sizeof(t) &&
        equal(&t.owner,&home) && valid(&t.from) && valid(&t.to) &&
        (equal(&g,&t.from)||equal(&g,&t.to));
}
static void refresh(Str path){
    H pidl=0;
    if(SHGetKnownFolderIDList(&desktopId,0,0,&pidl)>=0 && pidl){
        SHChangeNotify(0x1000,0x3000,pidl,0); // UPDATEDIR, FLUSHNOWAIT
        CoTaskMemFree(pidl);
        return; // One namespace refresh, with a path fallback only on failure.
    }
    SHChangeNotify(0x1000,0x5,path,0);
}
static int switchPath(Str dest){
    W before[CAP],after[CAP];
    if(!readDesktop(before)||!same(before,active)||!localDir(original))return 0;
    if(!same(dest,original) && (!managed(dest)||!ensureDir(base)||!ensureDir(dest)))return 0;
    if(same(before,dest))return 1;
    // Returning home must be possible even with a read-only settings key.
    if(!same(dest,original) && !beginChange(before,dest))return 0;
    int hr=SHSetKnownFolderPath(&desktopId,0,0,dest);
    if(!readDesktop(after)){
        // If the registry and the shell briefly disagree, restore may retry
        // only the requested target, never an unrelated external folder.
        if(hr>=0)copy(active,dest);
        return 0;
    }
    if(same(after,dest)){
        copy(active,after);
        if(same(after,original))clearChange();
        refresh(after);
        return hr>=0;
    }
    return 0;
}
static int restore(void){
    W now[CAP];
    if(!readDesktop(now))return 0;
    if(same(now,original)){copy(active,original);clearChange();return 1;}
    if(!same(now,active))return 0;
    return switchPath(original);
}
static int getGuid(Str key,Str value,Guid *out){
    U size=sizeof(Guid);
    return !RegGetValueW(HKCU,key,value,8,0,out,&size) && size==sizeof(Guid) && valid(out);
}
typedef struct { Guid first,current; U index,count; int hasHome; } Snapshot;
static int snapshot(Snapshot *s){
    static Guid list[512];
    U bytes=sizeof(list);
    if(RegGetValueW(HKCU,DESKS,L"VirtualDesktopIDs",8,0,list,&bytes) ||
       bytes<16 || bytes%16 || bytes>sizeof(list))return 0;
    s->count=bytes/16;s->first=list[0];s->hasHome=0;s->index=0;
    if(s->count==1)s->current=list[0];
    else if(!getGuid(DESKS,L"CurrentVirtualDesktop",&s->current))return 0;
    for(U i=0;i<s->count;i++){
        if(!valid(&list[i]))return 0;
        if(equal(&home,&list[i]))s->hasHome=1;
        if(equal(&s->current,&list[i])){
            if(s->index)return 0;
            s->index=i+1;
        }
    }
    return s->index!=0;
}
