// An explicit, one-time operation on regular shortcuts from the public desktop.
// The main process runs asInvoker. Explorer handles its own move / UAC UI.
// Never dereference .lnk files, change ACLs, overwrite files, or delete originals.
#define MAX_LINKS 256
#define MAX_TARGETS 64
#define NO_HANDLE ((H)(S)-1)
typedef struct {
    Unknown unk;
    Slot advise,unadvise;
    int (*setFlags)(H,U);
    Slot progressMsg,dialog,props;
    int (*owner)(H,H);
    Slot propsOne,propsMany,renameOne,renameMany;
    int (*move)(H,H,H,Str,H);
    Slot moveMany,copyOne,copyMany,delOne,delMany,newItem;
    int (*perform)(H);
    int (*aborted)(H,int*);
} OpVT;
SLOT(OpVT,setFlags,5);SLOT(OpVT,owner,9);SLOT(OpVT,move,14);
SLOT(OpVT,perform,21);SLOT(OpVT,aborted,22);
static const Guid opClass={0x3ad05575,0x8857,0x4850,{0x92,0x77,0x11,0xb8,0x5b,0xdb,0x8e,0x09}};
static const Guid opIID={0x947aab5f,0x0a5c,0x4c13,{0xb4,0xd6,0x4b,0xf7,0x83,0x6f,0xc9,0xf8}};
static const Guid itemIID={0x43826d1e,0xe718,0x42ee,{0xbc,0x55,0xa1,0xe2,0x61,0xc3,0x7b,0xfe}};
typedef struct { int complete,failed,moved; } Summary;
static W links[MAX_LINKS][260];
static int linkCount,limitReached;
static N linkBytes;
static Guid archiveId;
static W destDirs[MAX_TARGETS][CAP],archive[CAP];
static Guid goals[MAX_TARGETS];
static int goalCount;
static W splitText[2048];
static int validLink(Str s){
    int n=length(s);
    if(n<=4 || n>255 || !(same(s+n-4,L".lnk") || same(s+n-4,L".url")))return 0;
    for(int i=0;i<n;i++)if(s[i]<32 || s[i]=='/' || s[i]=='\\' || s[i]==':' ||
        s[i]=='?' || s[i]=='*' || s[i]=='"' || s[i]=='<' || s[i]=='>' || s[i]=='|')return 0;
    return 1;
}
static int normalLink(U a){
    return a!=0xffffffff && !(a&(2|4|16|0x400|0x1000|0x4000));
}
static int linkPath(W *out,Str dir,Str name){
    if(!validLink(name) || !dir[0] || length(dir)+length(name)+2>260)return 0;
    copy(out,dir);add(out,L"\\");add(out,name);return 1;
}
static int absent(Str path){return GetFileAttributesW(path)==0xffffffff && GetLastError()==2;}
static int freshPublic(void){
    W check[CAP];
    return sharedDir[0] && known(&publicID,check) && same(check,sharedDir) &&
           localDir(sharedDir) && length(sharedDir)<210 && sharedDir[1]==':' &&
           !same(sharedDir,original) && !same(sharedDir,base);
}
static int findShared(void){
    linkCount=limitReached=0;linkBytes=0;
    if(!freshPublic())return -1;
    W mask[CAP];copy(mask,sharedDir);add(mask,L"\\*");
    Found f;H search=FindFirstFileW(mask,&f);
    if(search==NO_HANDLE)return GetLastError()==2?0:-1;
    do{
        if(!normalLink(f.attrs) || f.hi || f.lo>4*1024*1024 || !validLink(f.name))continue;
        if(linkCount==MAX_LINKS){limitReached=1;break;}
        linkBytes+=((N)f.lo+4095)&~4095ULL;
        copy(links[linkCount++],f.name);
    }while(FindNextFileW(search,&f));
    int ok=limitReached || GetLastError()==18;
    FindClose(search);return ok?linkCount:-1;
}
static int sameGoals(void){
    Guid ids[MAX_TARGETS];U size=sizeof(ids);
    if(RegGetValueW(HKCU,DESKS,L"VirtualDesktopIDs",8,0,ids,&size) ||
       size!=(U)goalCount*sizeof(Guid))return 0;
    for(int i=0;i<goalCount;i++)if(!equal(&ids[i],&goals[i]))return 0;
    return 1;
}
static int collectGoals(void){
    U size=sizeof(goals);goalCount=0;
    if(RegGetValueW(HKCU,DESKS,L"VirtualDesktopIDs",8,0,goals,&size) ||
       size%16 || size>sizeof(goals) || size<16 || !localDir(base) || !localDir(original))return 0;
    goalCount=(int)(size/16);
    int primary=0;
    for(int i=0;i<goalCount;i++){
        if(!pathFor(&goals[i],destDirs[i]))return 0;
        if(equal(&goals[i],&home))primary++;
        else if(!managed(destDirs[i]))return 0;
        for(int j=0;j<i;j++)if(same(destDirs[j],destDirs[i]))return 0;
    }
    return primary==1;
}
// Derive a free personal name for each destination independently.
// CopyFileW(..., TRUE) below guards against a racing create after this check.
static int copyName(W *result,Str dir,Str name){
    W leaf[280];
    for(U n=1;n<=999;n++){
        copy(leaf,name);
        if(n>1){
            int ext=length(name)-4;
            leaf[ext]=0;add(leaf,L" (");number(leaf,n);add(leaf,L")");add(leaf,name+ext);
        }
        if(!linkPath(result,dir,leaf))return 0;
        if(absent(result))return 1;
        if(GetFileAttributesW(result)==0xffffffff)return 0;
    }
    return 0;
}
// Probe FILE_ADD_FILE on the directory itself without creating a user file.
// All supported destinations are plain directories under the same profile.
static int canAddFiles(Str dir){
    if(!localDir(dir))return 0;
    H h=CreateFileW(dir,2,7,0,3,0x02000000,0);
    if(h==NO_HANDLE)return 0;
    CloseHandle(h);return 1;
}
#define ARCHIVE_MARK L"PendingArchive1"
static int archivePath(const Guid *id,W *path){
    W tag[40];
    if(!valid(id) || StringFromGUID2(id,tag,40)!=39)return 0;
    copy(path,base);add(path,L"\\Originals-");add(path,tag);
    return 1;
}
static void recoverArchive(void){
    Guid id;W path[CAP];
    if(!getGuid(SETTINGS,ARCHIVE_MARK,&id) || !archivePath(&id,path))return;
    W *t=splitText;
    copy(t,L"The last shortcut transfer may have been interrupted. Check the folder for the originals.\n\n");
    add(t,path);
    add(t,L"\n\nIf a copy is missing, copy the shortcut from this folder. DeskSets does not automatically restore deleted shortcuts.");
    if(box(t,0x30)==1)RegDeleteKeyValueW(HKCU,SETTINGS,ARCHIVE_MARK);
}
static int prepareSplit(void){
    if(!linkCount || !freshPublic() || !sameGoals() || !localDir(base) || !localDir(original))return 0;
    W path[CAP];N freeBytes=0;
    if(CoCreateGuid(&archiveId)!=0 || !archivePath(&archiveId,archive))return 0;
    if(!GetDiskFreeSpaceExW(base,&freeBytes,0,0) ||
       freeBytes<linkBytes*(goalCount+1)+1024*1024)return 0;
    for(int j=0;j<goalCount;j++)
        if(!ensureDir(destDirs[j]) || !canAddFiles(destDirs[j]))return 0;
    for(int i=0;i<linkCount;i++){
        if(!linkPath(path,sharedDir,links[i]) || !normalLink(GetFileAttributesW(path)) ||
           !linkPath(path,archive,links[i]))return 0;
        for(int j=0;j<goalCount;j++)if(!copyName(path,destDirs[j],links[i]))return 0;
    }
    return CreateDirectoryW(archive,0) && canAddFiles(archive);
}
// Reject a shell namespace redirect or a resolved link target: only the
// literal shortcut and the exact, freshly created archive are eligible.
typedef struct {
    Unknown unk;Slot bind,parent;
    int (*path)(H,U,W**);
} ItemVT;
SLOT(ItemVT,path,5);
static int exactItem(Str path,H *out){
    *out=0;
    if(SHCreateItemFromParsingName(path,0,&itemIID,out)<0 || !*out)return 0;
    W *actual=0;
    int hr=VT(ItemVT,*out)->path(*out,0x80058000u,&actual); // SIGDN_FILESYSPATH
    int ok=hr==0 && actual && same(path,actual);
    if(actual)CoTaskMemFree(actual);
    if(!ok){drop(*out);*out=0;}
    return ok;
}
static int queueArchive(void){
    H op=0,target=0;int ok=0,aborted=0;
    if(!sameGoals() || !freshPublic() || !localDir(base) || !localDir(archive) ||
       CoCreateInstance(&opClass,0,1,&opIID,&op)<0 || !op)return 0;
    const OpVT *api=VT(OpVT,op);
    // Preserve extensions on name collisions, leave error and permission UI enabled.
    if(api->setFlags(op,0x00202008)<0 ||
       !exactItem(archive,&target))goto end;
    api->owner(op,window);
    for(int i=0;i<linkCount;i++){
        W src[CAP],dst[CAP];H file=0;
        Str name=links[i];
        if(!linkPath(src,sharedDir,name) || !normalLink(GetFileAttributesW(src)) ||
           !linkPath(dst,archive,name) || !absent(dst) ||
           !exactItem(src,&file))goto end;
        int hr=api->move(op,file,target,0,0);
        drop(file);if(hr<0)goto end;
    }
    if(api->perform(op)>=0 && api->aborted(op,&aborted)>=0 && !aborted)ok=1;
end:
    drop(target);drop(op);return ok;
}
static void keepPosition(const Guid *g,Str src,Str dest){
    Saved old;
    H key=layoutKey(g,KEYPOS,0);
    if(!key)return;
    int found=getBin(key,src,&old,sizeof(old));
    RegCloseKey(key);
    if(found && (key=layoutKey(g,KEYPOS,1))){
        RegSetValueExW(key,dest,0,3,&old,sizeof(old));RegCloseKey(key);
    }
}
// Even cancelled shell operations can have moved some, but not all, items.
// Publish only files whose original is safely in the private archive.
static Summary publishSplit(void){
    Summary s={0};W src[CAP],dst[CAP],old[CAP];
    for(int i=0;i<linkCount;i++){
        Str name=links[i];
        if(!freshPublic() || !linkPath(old,sharedDir,name) || !absent(old) ||
           !localDir(base) || !localDir(archive) || !linkPath(src,archive,name) ||
           !normalLink(GetFileAttributesW(src)))continue;
        s.moved++;
        int made=0;
        for(int j=0;j<goalCount;j++){
            Str dir=destDirs[j];
            if(!localDir(base) || !localDir(archive) || !localDir(dir) ||
               !copyName(dst,dir,name) || !CopyFileW(src,dst,1) ||
               !normalLink(GetFileAttributesW(dst))){s.failed++;continue;}
            made++;
            keepPosition(&goals[j],old,dst);
        }
        if(made==goalCount)s.complete++;
    }
    return s;
}
// No "already asked" bit. Check the real shared folder on every launch.
// Once the original has been moved, deleting a personal copy is permanent:
// this routine never populates desktops from archives or other desktops.
static int suggestSplit(void){
    int count=findShared();
    if(!count)return 1;
    if(count<0 || !collectGoals()){
        box(L"Could not check the public desktop. Deleting a shared shortcut may remove it from all desktops.",0x30);
        return 0;
    }
    W *t=splitText;
    copy(t,L"Shared Windows shortcuts found: ");number(t,count);
    add(t,L". Create independent copies on all existing desktops?\n\n");
    add(t,L"DeskSets will move the originals from ");add(t,sharedDir);
    add(t,L" to your personal DeskSets folder. Other users of this PC will lose these shortcuts from their desktops. This change persists after you exit DeskSets.\n\n");
    add(t,L"If you choose No, deleting a shared shortcut will still remove it from every desktop.");
    if(box(t,0x134)!=6)return 0;
    if(stop || closing || !prepareSplit() ||
       RegSetKeyValueW(HKCU,SETTINGS,ARCHIVE_MARK,3,&archiveId,sizeof(archiveId))){
        box(L"No shortcuts were moved. Check folder permissions and free disk space. Deleting a shared shortcut still removes it from all desktops.",0x30);
        return 0;
    }
    queueArchive();
    Summary s=publishSplit();
    if(s.moved){refresh(active);resuming=1;}
    int complete=s.complete==count && findShared()==0;
    if(!complete){
        copy(t,L"Shortcuts copied to every desktop: ");number(t,s.complete);add(t,L" of ");number(t,count);
        add(t,L". Shortcuts that remain in the public folder are still shared. Restart DeskSets to try again.");
        if(localDir(archive)){add(t,L"\n\nFolder for the original shortcuts\n");add(t,archive);}
        if(s.failed)add(t,L"\n\nSome copies could not be created. You can copy missing shortcuts from this folder.");
        box(t,0x30);
    }
    RegDeleteKeyValueW(HKCU,SETTINGS,ARCHIVE_MARK);
    return complete;
}

// An installer may publish a new shared shortcut while DeskSets is running.
// Do not rescan on a virtual desktop switch. Stop asking after a refusal.
static H publicSignal;
static void stopSharedWatch(void){
    if(publicSignal)FindCloseChangeNotification(publicSignal);
    publicSignal=0;
}
static void armPublic(void){
    stopSharedWatch();
    if(freshPublic()){
        H h=FindFirstChangeNotificationW(sharedDir,0,1);
        if(h!=NO_HANDLE)publicSignal=h;
    }
}
static void scanPublic(void){
    armPublic();publicPending=findShared()!=0;
}
static void checkPublic(void){
    armPublic();
    if(!suggestSplit())stopSharedWatch();
}
static int publicChanged(void){
    if(!publicSignal)return 0;
    U r=WaitForSingleObject(publicSignal,0);
    if(r!=0 && r!=258)stopSharedWatch();
    return r==0;
}
