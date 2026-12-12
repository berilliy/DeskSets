// Keep the normal desktop. Track file name changes using a directory handle.
// Check mouse buttons only to notice a desktop drag, never hook keyboard input.
#define TIMER_IDLE 5
#define SWITCH_DELAY 32
#define PLACE_DELAY 95
static H directorySignal,desktopRoot,desktopList;
static int layoutDirty=1,monitorOn,mouseDown;
static N saveDue;
static int fastUsed;
static void closeMonitor(void){
    if(directorySignal)FindCloseChangeNotification(directorySignal);
    directorySignal=0;
}
static void dirtyLater(U ms){
    layoutDirty=1;saveDue=GetTickCount64()+ms;
}
static void watchFolder(void){
    closeMonitor();
    mouseDown=0;
    if(!monitorOn)return;
    H h=FindFirstChangeNotificationW(active,0,7); // names, directories and attributes
    if(h!=(H)(S)-1)directorySignal=h;
    desktopList=iconWindow();
    desktopRoot=desktopList?GetAncestor(desktopList,2):0;
    dirtyLater(900);
}
static void pollChanges(void){
    if(!directorySignal)return;
    U code=WaitForSingleObject(directorySignal,0);
    if(code==258)return;
    dirtyLater(290);
    if(code!=0 || !FindNextChangeNotification(directorySignal))closeMonitor();
}
static int fastSwitch(void){
    pollChanges();
    return monitorOn && directorySignal && desktopRoot && !layoutDirty && !mouseDown;
}
static void idleTick(void){
    if(!enabled || !monitorOn || closing || busy)return;
    pollChanges();
    if(dragging()){
        Point pt;
        if(GetForegroundWindow()==desktopRoot ||
           (desktopList && GetCursorPos(&pt) && WindowFromPoint(pt)==desktopList)){
            mouseDown=1;dirtyLater(230);
            // Never position over a user drag.
            if(phase>1)clearPhase();
        }
        return;
    }
    if(mouseDown){mouseDown=0;dirtyLater(200);}
    if(phase || !layoutDirty || GetTickCount64()<saveDue)return;
    if(!sameDesktop(&folderID))return;
    busy=1;
    captureCurrent(1);
    layoutDirty=lastSave.err!=0;
    saveDue=GetTickCount64()+3000;
    busy=0;
}
