static W profile[CAP]=L"C:\\Users\\TestUser",folder[CAP],registry[CAP];
static U listSize=32;
static Guid all[3]={{.a=1},{.a=2},{.a=3}},current={.a=1};
static int writes=0,denied=0,badLink=0,notify=0,missing=0,network=0;
static void choose(Str s){copy(folder,s);copy(registry,s);}
int CompareStringOrdinal(Str a,int n,Str b,int m,int ci){
    int i=0;while(i!=n && i!=m && a[i] && a[i]==b[i])i++;
    if(i==m || i==n)return n==m?2:1;
    return a[i]==b[i]?2:1;
}
U GetFileAttributesW(Str s){
    if(same(s,base) && missing)return 0xffffffff;
    return (same(s,base)&&badLink)?0x410:0x10;
}
U GetDriveTypeW(Str s){return network?4:3;}
static U mockError=2;
U GetLastError(void){return mockError;}
int CreateDirectoryW(Str s,H h){assert(same(s,base));missing=0;return 1;}
void CoTaskMemFree(void *a){}
int SHGetKnownFolderPath(const Guid *id,U flags,H user,W **out){
    *out=equal(id,&profileId)?profile:folder;return 0;
}
int SHSetKnownFolderPath(const Guid *id,U flags,H user,Str dest){
    assert(equal(id,&desktopId));if(denied)return -1;
    writes++;choose(dest);return 0;
}
int SHGetKnownFolderIDList(const Guid *id,U flags,H user,H *out){*out=folder;return 0;}
void SHChangeNotify(int e,U f,const void *s,const void *unused){notify++;}
static Guid pendingArchive;
static Transition journal;
static int recorded,denyJournal;
int RegSetKeyValueW(H h,Str key,Str name,U type,const void *v,U size){
    if(same(key,SETTINGS) && same(name,L"PendingArchive1")){
        assert(type==3 && size==sizeof(Guid));pendingArchive=*(const Guid*)v;return 0;
    }
    if(!same(key,SETTINGS)|| !same(name,JOURNAL) || denyJournal)return 5;
    assert(h==HKCU && type==3 && size==sizeof(journal));
    memcpy(&journal,v,size);recorded=1;return 0;
}
int RegDeleteKeyValueW(H h,Str key,Str name){
    if(same(key,SETTINGS) && same(name,L"PendingArchive1")){pendingArchive=(Guid){0};return 0;}
    if(same(key,SETTINGS) && same(name,JOURNAL)){recorded=0;return 0;}
    return 2;
}
int RegGetValueW(H h,Str key,Str name,U flags,U *type,void *out,U *size){
    if(same(key,SETTINGS)&&same(name,L"PendingArchive1")){
        if(!valid(&pendingArchive))return 2;
        assert(*size==sizeof(Guid));*(Guid*)out=pendingArchive;return 0;
    }
    if(same(key,SETTINGS)&&same(name,JOURNAL)){
        if(!recorded)return 2;
        assert(flags==8&&*size>=sizeof(journal));memcpy(out,&journal,sizeof(journal));
        *size=sizeof(journal);return 0;
    }
    if(same(key,SHELL_DIRS)){copy(out,registry);*type=1;return 0;}
    if(same(name,L"VirtualDesktopIDs")){
        if(*size<listSize)return 234;
        memcpy(out,all,listSize);*size=listSize;return 0;
    }
    if(same(name,L"CurrentVirtualDesktop")){*(Guid*)out=current;return 0;}
    return 2;
}
int StringFromGUID2(const Guid *g,W *s,int cap){
    assert(cap>=39);copy(s,L"{00000000-0000-0000-0000-000000000000}");s[8]+=(W)g->a;return 39;
}
int CLSIDFromString(Str s,Guid *g){
    if(s[8]<'0'||s[8]>'9')return -1;
    *g=(Guid){.a=(U)s[8]-'0'};return 0;
}
