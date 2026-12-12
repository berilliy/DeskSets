// DeskSets 1.0 RC1, Windows 11 x64. Native Explorer desktop.
#include "win.h"
#include "paths.h"
#define TITLE L"DeskSets 1.0 RC1 · Windows 11"
#define CALLBACK_MSG 0x8031
#define TIMER_DEBOUNCE 1
#define TIMER_CHECK 2
#define TIMER_TRAY 6
static H window;
static Tray tray;
static U taskbar,failures;
static int stop,busy,enabled,closing,resetView,publicPending;
static U trayRetries;
static Snapshot previous;
static W status[100];
static int box(Str msg,U flags){return MessageBoxW(0,msg,TITLE,flags|0x10000);}
static void number(W *s,U i){
    W digits[12];int n=0;
    do{digits[n++]='0'+(i%10);i/=10;}while(i);
    s+=length(s);while(n)*s++=digits[--n];
    *s=0;
}
#include "startup.h"
#include "integration.h"
#include "split.h"
static void showStatus(void){
    copy(status,L"Desktop ");number(status,previous.index);add(status,L" of ");number(status,previous.count);
    if(equal(&previous.current,&home))add(status,L"   ·   Main");
    copy(tray.tip,L"DeskSets 1.0 RC1   ·   ");add(tray.tip,status);
    if(publicPending)add(tray.tip,L"   ·   Shared shortcuts");
    Shell_NotifyIconW(1,&tray);
}
static void warnShared(void){
    if(!publicPending)return;
    Tray notice=tray;
    notice.flags=0x10;notice.infoflags=2;
    copy(notice.title,L"DeskSets · Shared shortcuts");
    copy(notice.info,L"Deleting a shared shortcut removes it from every desktop. Choose 'Separate shared shortcuts' in the DeskSets tray menu to make independent copies.");
    Shell_NotifyIconW(1,&notice);
}
static void warnRestore(void){
    box(L"DeskSets could not confirm that the original Desktop folder was restored. Check its location in File Explorer.\n\n"
        L"Original desktop: %USERPROFILE%\\Desktop\nAdditional desktops: %USERPROFILE%\\DeskSets\n\n"
        L"Open DeskSets again to try recovery. See README.txt for details.",0x30);
}
static void finish(void){
    if(closing)return;
    closing=1;enabled=0;
    int other=!same(active,original);
    captureCurrent(0);clearPhase();closeMonitor();
    if(!restore()){warnRestore();stop=1;return;}
    if(other && SetTimer(window,TIMER_EXIT,240,0))return;
    stop=1;
}
static void syncNow(void){
    Snapshot s; W target[CAP];
    if(!enabled||busy||closing)return;
    busy=1;
    if(resetView){forgetView();resetView=0;}
    if(!snapshot(&s)){
        if(++failures<6){SetTimer(window,TIMER_DEBOUNCE,380,0);busy=0;return;}
        finish();
        box(L"DeskSets stopped because Windows did not report the active desktop. Use Win + Tab to create another desktop, switch to it, then open DeskSets again.",0x30);
    }else if(!s.hasHome){
        finish();
        box(L"The main desktop was closed. DeskSets stopped and kept the other desktop folders. Open DeskSets again to choose a new main desktop.",0x30);
    }else{
        failures=0;
        int ok=pathFor(&s.current,target);
        int changing=ok && !same(active,target);
        if(changing){
            fastUsed=fastSwitch();
            if(!fastUsed)captureCurrent(0);
            Snapshot check;
            if(!snapshot(&check) || !equal(&check.current,&s.current)){
                SetTimer(window,TIMER_DEBOUNCE,SWITCH_DELAY,0);busy=0;return;
            }
        }
        if(!ok || !switchPath(target)){
            finish();
            box(L"DeskSets stopped because it could not switch folders safely. Check folder permissions and Desktop sync settings.",0x30);
        }else{
            folderID=s.current;
            if(changing || resuming){startPlacement();resuming=0;}
            if(s.index!=previous.index||s.count!=previous.count||!equal(&s.current,&previous.current)){
                previous=s;showStatus();
            }
        }
    }
    busy=0;
}
static void openDir(Str dir){
    if(!localDir(dir)||(S)ShellExecuteW(0,L"open",dir,0,0,1)<=32)
        box(L"Could not open the folder in File Explorer.",0x30);
}
static void menu(void){
    if(busy||!enabled)return;
    syncNow();if(!enabled)return;
    H m=CreatePopupMenu();Point pt={0};
    if(!m)return;
    AppendMenuW(m,0,1,L"Open desktop folder");
    if(publicPending)AppendMenuW(m,0,3,L"Separate shared shortcuts…");
    int state=startupState();
    AppendMenuW(m,(state==START_HERE || state==START_MOVED)?8:0,2,
        state==START_MOVED?L"Disable startup for the previous copy":L"Start with Windows");
    AppendMenuW(m,0x800,0,0);
    AppendMenuW(m,0,6,L"Exit and restore main desktop");
    GetCursorPos(&pt);SetForegroundWindow(window);
    int id=TrackPopupMenu(m,0x102,pt.x,pt.y,0,window,0);
    DestroyMenu(m);PostMessageW(window,0,0,0);
    if(!enabled)return;
    if(id==1)openDir(active);
    if(id==2)startupClick(state);
    if(id==3 && publicPending){
        busy=1;captureCurrent(1);checkPublic();
        publicPending=findShared()!=0;
        busy=0;syncNow();if(enabled)showStatus();
    }
    if(id==6)finish();
}
// Explorer rebuilds the notification area at logon and after a restart.
static int publishTray(void){
    return Shell_NotifyIconW(0,&tray) || Shell_NotifyIconW(1,&tray);
}
static void trayRetry(void){
    if(!enabled || closing || busy)return;
    if(publishTray()){
        trayRetries=0;KillTimer(window,TIMER_TRAY);return;
    }
    if(++trayRetries>=20){
        KillTimer(window,TIMER_TRAY);finish();
        box(L"DeskSets stopped because it could not restore its tray icon after File Explorer restarted.",0x30);
    }
}
static void newExplorer(void){
    resetView=1;resuming=1;trayRetries=0;
    if(!SetTimer(window,TIMER_TRAY,750,0)){
        if(!busy && !publishTray())finish();
    }
    SetTimer(window,TIMER_DEBOUNCE,500,0);
}
static S proc(H w,U msg,N wp,S lp){
    if(msg==CALLBACK_MSG){
        if(lp==0x202 || lp==0x205)menu();
        return 0;
    }
    if(msg==0x113){
        if(wp==TIMER_TRAY){trayRetry();return 0;}
        if(wp==TIMER_IDLE){idleTick();return 0;}
        if(wp==TIMER_PLACE){placeTick();return 0;}
        if(wp==TIMER_EXIT && closing && !busy){
            busy=1;KillTimer(w,TIMER_EXIT);
            Report r=layout(&home,EXIT_HOME,0);
            if(++exitPass>=2 || r.moved || !SetTimer(w,TIMER_EXIT,350,0))stop=1;
            busy=0;return 0;
        }
        if(wp==TIMER_DEBOUNCE)KillTimer(w,wp);
        if(enabled && !busy && wp==TIMER_CHECK && !phase && !dragging() && publicChanged()){
            // Never open a blocking file-operation dialog on a timer.
            int prior=publicPending;scanPublic();showStatus();if(!prior)warnShared();
        }
        if(enabled && (wp==TIMER_DEBOUNCE || wp==TIMER_CHECK))syncNow();
        return 0;
    }
    if(taskbar && msg==taskbar){
        if(enabled)newExplorer();
        return 0;
    }
    if(msg==0x11)return 1; // WM_QUERYENDSESSION
    if(msg==0x16 && wp){enabled=0;restore();stop=1;return 0;}
    if(msg==0x10){if(!busy)finish();return 0;}
    return DefWindowProcW(w,msg,wp,lp);
}
static int startTray(void){
    WindowClass wc={0};
    wc.proc=proc;wc.instance=GetModuleHandleW(0);wc.name=L"DeskSetsLite.Window";
    taskbar=RegisterWindowMessageW(L"TaskbarCreated");
    if(!RegisterClassW(&wc))return 0;
    window=CreateWindowExW(0x80,wc.name,TITLE,0,0,0,0,0,0,0,wc.instance,0);
    if(!window)return 0;
    tray.size=sizeof(Tray);tray.wnd=window;tray.id=1;tray.flags=7;tray.callback=CALLBACK_MSG;
    tray.icon=LoadIconW(wc.instance,(Str)1);
    if(!tray.icon)tray.icon=LoadIconW(0,(Str)32512);
    copy(tray.tip,L"DeskSets 1.0 RC1");
    if(!SetTimer(window,TIMER_CHECK,5000,0))return 0;
    if(publishTray())return 1;
    return SetTimer(window,TIMER_TRAY,750,0)!=0;
}
static int watch(H key,H signal){
    return key && signal && !RegNotifyChangeKeyValue(key,0,4,signal,1);
}
static void run(void){
    H key=0,event=CreateEventW(0,0,0,0);
    RegOpenKeyExW(HKCU,DESKS,0,0x10,&key);
    int armed=watch(key,event);
    // Do the one-time conversion while Desktop still denotes the home folder.
    // A nested Explorer dialog must not process a folder switch mid-operation.
    folderID=home;
    busy=1;
    if(logon)scanPublic();
    else{
        if(findShared()>0)captureCurrent(1);
        checkPublic();publicPending=findShared()!=0;
    }
    busy=0;
    if(stop || closing)goto cleanup;
    enabled=1;
    monitorOn=SetTimer(window,TIMER_IDLE,90,0)!=0;
    watchFolder();syncNow();
    if(logon && enabled)warnShared();
    while(!stop){
        U r=MsgWaitForMultipleObjectsEx(armed?1:0,&event,0xffffffff,0x4ff,4);
        if(r==0xffffffff){finish();break;}
        if(armed && !r){
            armed=watch(key,event);
            SetTimer(window,TIMER_DEBOUNCE,SWITCH_DELAY,0);
        }
        Msg msg;
        while(!stop && PeekMessageW(&msg,0,0,0,1)){
            if(msg.msg==0x12){finish();break;}
            TranslateMessage(&msg);DispatchMessageW(&msg);
        }
    }
cleanup:
    stopSharedWatch();closeMonitor();forgetView();Shell_NotifyIconW(2,&tray);
    if(key)RegCloseKey(key);
    if(event)CloseHandle(event);
}
// Read-only validation for release testing. No writes, switches or dialogs.
static U checkOnly(void){
    Snapshot s;
    if(!setupPaths() || !readDesktop(active))return 11;
    if(!snapshot(&s))return 12;
    if(!known(&publicID,sharedDir) || findShared()<0)return 13;
    H v=explorerView();
    if(!v)return 14;
    int count=enumerate(v);
    if(count>=0)freeIDs(count);
    forgetView();
    return count<0?15:0;
}
static void waitForShell(void){
    // Before creating any windows or acquiring shell COM objects.
    Guid seen={0};
    for(int i=0;i<80;i++){
        Snapshot s;
        if(GetShellWindow() && snapshot(&s)){
            if(equal(&seen,&s.current))return;
            seen=s.current;
        }else seen=(Guid){0};
        Sleep(500);
    }
}
static int recoverFolder(int configured){
    if(same(active,original)){clearChange();return 1;}
    if(!configured || !ownedChange()){
        if(box(L"Windows is still using a desktop folder from a previous session. "
            L"Restore %USERPROFILE%\\Desktop and continue? Files on your other desktops will stay in their folders.",0x124)!=6)return 0;
    }
    if(!restore()){warnRestore();return 0;}
    resuming=1;return 1;
}
static void launch(void){
    Snapshot s;
    if(!setupPaths() || !readDesktop(active)){
        box(L"DeskSets requires the local folder %USERPROFILE%\\Desktop. "
            L"OneDrive Desktop backup, redirected folders and folder links are unsupported.\n\n"
            L"DeskSets did not change any settings.",0x30);return;
    }
    int configured=getGuid(SETTINGS,L"HomeId",&home);
    if(!recoverFolder(configured))return;
    if(!logon)ensureIcons();
    known(&publicID,sharedDir);
    if(!snapshot(&s)){
        box(L"Could not identify the active desktop. Use Win + Tab to create another desktop, switch to it and back, then open DeskSets again.",0x30);return;
    }
    U accepted=0,size=4;
    RegGetValueW(HKCU,SETTINGS,L"Accepted03",16,0,&accepted,&size);
    if(!accepted || !configured){
        if(box(L"Use a separate folder for each virtual desktop?\n\n"
               L"DeskSets changes the Desktop save location for all apps in your Windows account. "
               L"Use the tray menu to exit and restore the original folder.",0x124)!=6)return;
        accepted=1;
        if(RegSetKeyValueW(HKCU,SETTINGS,L"Accepted03",4,&accepted,4)){
            box(L"Could not save DeskSets settings.",0x30);return;
        }
    }
    if(!configured || !s.hasHome){
        if(configured && box(L"The main desktop was closed. Use the original folder on the first desktop? Its previous files will stay in %USERPROFILE%\\DeskSets.",0x124)!=6)return;
        home=s.first;
        if(RegSetKeyValueW(HKCU,SETTINGS,L"HomeId",3,&home,sizeof(home))!=0){
            box(L"Could not save the main desktop assignment.",0x30);return;
        }
    }
    if(!ensureDir(base)||!startTray()){
        box(L"DeskSets could not create its folder or tray icon. Desktop switching has not started.",0x30);return;
    }
    busy=1;recoverArchive();busy=0;
    if(!stop)run();
}
static int acquire(void){
    for(int attempt=0;attempt<55;attempt++){
        H lock=CreateMutexW(0,0,L"Local\\DeskSetsLite.Singleton");
        if(!lock)break;
        if(GetLastError()!=183)return 1;
        CloseHandle(lock);
        if(logon)return 0;
        if(!attempt){
            H old=FindWindowExW(0,0,L"DeskSetsLite.Window",L"DeskSets 0.5 · Windows 11");
            if(!old)old=FindWindowExW(0,0,L"DeskSetsLite.Window",L"DeskSets 0.4 · Windows 11");
            if(!old)old=FindWindowExW(0,0,L"DeskSetsLite.Window",L"DeskSets 0.2 · Windows 11");
            if(!old)old=FindWindowExW(0,0,L"DeskSetsLite.Window",L"DeskSets 0.3 · Windows 11");
            if(!old)break;
            if(box(L"An earlier version of DeskSets is running. Close it normally and start DeskSets 1.0 RC1?",0x24)!=6)return 0;
            if(!PostMessageW(old,0x10,0,0))break;
        }
        Sleep(80);
    }
    box(L"DeskSets is already running or unavailable. Exit from the tray menu and start DeskSets 1.0 RC1 again.",0x40);
    return 0;
}
void entry(void){
    int mode=launchMode();
    if(mode==BAD_ARGS)ExitProcess(2);
    logon=mode==LOGON;
    if(logon && startupState()!=START_HERE)ExitProcess(0);
    if(mode!=CHECK_ONLY && !acquire())ExitProcess(0);
    if(logon)waitForShell();
    if(CoInitializeEx(0,2)<0){
        if(mode!=CHECK_ONLY)box(L"Could not initialize the Windows shell.",0x30);
        ExitProcess(10);
    }
    U result=0;
    if(mode==CHECK_ONLY)result=checkOnly();
    else launch();
    CoUninitialize();ExitProcess(result);
}
