// The Run entry is per-user. Never change StartupApproved or other applications.
// Writes happen only after a menu click. Moving the portable EXE requires
// removing the old registration and enabling it again from the new location.
#define RUN_KEY L"Software\\Microsoft\\Windows\\CurrentVersion\\Run"
#define RUN_NAME L"DeskSets"
#define RUN_SWITCH L"--desksets-startup"
#define RUN_MARK L"StartupCommand"
enum { START_OFF, START_HERE, START_MOVED, START_FOREIGN, START_ERROR };
enum { NORMAL, LOGON, CHECK_ONLY, BAD_ARGS };
static int logon;
static int launchMode(void){
    int count=0;
    W **args=CommandLineToArgvW(GetCommandLineW(),&count);
    if(!args)return BAD_ARGS;
    int mode=count==1?NORMAL:BAD_ARGS;
    if(count==2){
        if(same(args[1],RUN_SWITCH))mode=LOGON;
        else if(same(args[1],L"--check"))mode=CHECK_ONLY;
    }
    LocalFree(args);
    return mode;
}
static int runCommand(W *out,int registering){
    W path[CAP],temp[CAP];
    U n=GetModuleFileNameW(0,path,CAP);
    if(n<7 || n>=CAP || n+3+length(RUN_SWITCH)>259 || path[1]!=':' || path[2]!='\\' ||
       !same(path+n-4,L".exe"))return 0;
    for(U i=0;i<n;i++)if(path[i]<32 || path[i]=='"')return 0;
    if(registering){
        W drive[]={path[0],':','\\',0};
        if(GetDriveTypeW(drive)!=3)return 0;
        U t=GetTempPathW(CAP,temp);
        if(!t || t>=CAP || (n>=t && CompareStringOrdinal(path,t,temp,t,1)==2))return 0;
    }
    copy(out,L"\"");add(out,path);add(out,L"\" ");add(out,RUN_SWITCH);
    return 1;
}
static int readString(Str key,Str name,W *buf){
    U bytes=sizeof(W)*CAP;
    int r=RegGetValueW(HKCU,key,name,2,0,buf,&bytes);
    if(r)return r;
    if(!bytes || bytes>sizeof(W)*CAP || bytes%2 || buf[bytes/2-1]!=0 ||
       bytes!=(U)(length(buf)+1)*2)return 13;
    return 0;
}
static int writeString(Str key,Str name,Str value){
    return !RegSetKeyValueW(HKCU,key,name,1,value,(length(value)+1)*sizeof(W));
}
static int startupState(void){
    W value[CAP],cmd[CAP];
    int err=readString(RUN_KEY,RUN_NAME,value);
    if(err==2 || err==3)return START_OFF;
    if(err)return START_ERROR;
    if(runCommand(cmd,0) && same(cmd,value))return START_HERE;
    int n=length(value),tail=length(L".exe\" " RUN_SWITCH);
    if(n>tail+3 && value[0]=='"' && same(value+n-tail,L".exe\" " RUN_SWITCH) &&
       !readString(SETTINGS,RUN_MARK,cmd) && same(cmd,value))return START_MOVED;
    return START_FOREIGN;
}
static int setStartup(int prior){
    W cmd[CAP];
    if(prior==START_OFF){
        if(!runCommand(cmd,1) || startupState()!=START_OFF)return 0;
        if(!writeString(SETTINGS,RUN_MARK,cmd))return 0;
        if(startupState()!=START_OFF || !writeString(RUN_KEY,RUN_NAME,cmd)){
            RegDeleteKeyValueW(HKCU,SETTINGS,RUN_MARK);return 0;
        }
        return startupState()==START_HERE;
    }
    if((prior!=START_HERE && prior!=START_MOVED) || startupState()!=prior)return 0;
    if(RegDeleteKeyValueW(HKCU,RUN_KEY,RUN_NAME) || startupState()!=START_OFF)return 0;
    RegDeleteKeyValueW(HKCU,SETTINGS,RUN_MARK);
    return 1;
}
static void startupClick(int prior){
    if(prior==START_FOREIGN || prior==START_ERROR){
        box(L"The DeskSets startup entry is already in use or inaccessible. DeskSets left it unchanged.",0x30);return;
    }
    if(!setStartup(prior)){
        box(L"Could not change the startup setting. Extract DeskSets.exe to a permanent folder on a local drive. Check the path length and your permissions.",0x30);
    }
}
