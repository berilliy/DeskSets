#include "layout.h"
#define TIMER_PLACE 3
#define TIMER_EXIT 4
static int phase,resuming,exitPass;
static Guid folderID;
static N changedAt,due;
static U firstInput;
static int staleWarned;
static U inputTime(void){
    LastInput info={sizeof(LastInput),0};
    return GetLastInputInfo(&info)?info.time:0;
}
static H iconWindow(void){
    H parent=FindWindowExW(0,0,L"Progman",0);
    H def=parent?FindWindowExW(parent,0,L"SHELLDLL_DefView",0):0;
    if(!def){
        parent=0;
        while((parent=FindWindowExW(0,parent,L"WorkerW",0))){
            def=FindWindowExW(parent,0,L"SHELLDLL_DefView",0);
            if(def)break;
        }
    }
    return def?FindWindowExW(def,0,L"SysListView32",0):0;
}
static void ensureIcons(void){
    H list=iconWindow();
    if(list && !(GetWindowLongW(list,-16)&0x10000000)){
        if(box(L"Windows desktop icons are hidden. Show them again?",0x24)==6)
            ShowWindowAsync(list,8); // SW_SHOWNA. This build never hides Explorer.
    }
}
static void clearPhase(void){
    KillTimer(window,TIMER_PLACE);phase=0;due=0;
}
static void later(int next,U ms){
    phase=next;due=GetTickCount64()+ms;
    if(!SetTimer(window,TIMER_PLACE,ms,0))phase=0;
}
static void captureCurrent(int manual);
#include "quick.h"
static void startPlacement(void){
    clearPhase();changedAt=GetTickCount64();firstInput=0;
    lastLoad=(Report){0};
    watchFolder();
    later(1,PLACE_DELAY);
}
static void captureCurrent(int manual){
    if(!valid(&folderID) || dragging())return;
    W now[CAP],expected[CAP];
    if(!pathFor(&folderID,expected) || !same(expected,active) ||
       !readDesktop(now) || !same(now,active))return;
    // Do not overwrite a saved layout with transient positions while Explorer
    // is rebuilding a view or when switching rapidly through several desktops.
    if(!manual && changedAt && GetTickCount64()-changedAt<210)return;
    int protect=!manual && (phase==1 || (changedAt && GetTickCount64()-changedAt<400));
    lastSave=layout(&folderID,CAPTURE,protect);
}
static void placeTick(void){
    if(!phase || !enabled || closing || busy)return;
    N now=GetTickCount64();
    if(now<due)return;
    int currentPhase=phase;
    clearPhase();
    if(!sameDesktop(&folderID))return;
    if(dragging()){
        if(currentPhase==1 && now-changedAt<500)later(1,70);
        return;
    }
    busy=1;
    if(currentPhase==1){
        firstInput=inputTime();
        lastLoad=layout(&folderID,APPLY,0);
        if(!lastLoad.stale && !lastLoad.autoArrange && (lastLoad.err || lastLoad.matched || !lastLoad.total))
            later(2,290);
    }else if(currentPhase==2){
        U recent=inputTime();
        int untouched=firstInput && firstInput==recent;
        Report check=layout(&folderID,untouched?RECHECK:VERIFY,0);
        check.moved+=lastLoad.moved;lastLoad=check;
        if(!check.stale && untouched && !check.autoArrange && (!check.matched || check.err) && now-changedAt<1100)
            later(3,560);
    }else if(firstInput && firstInput==inputTime()){
        lastLoad=layout(&folderID,RECHECK,0);
    }else if(lastLoad.stale){
        lastLoad=layout(&folderID,VERIFY,0);
    }
    if(lastLoad.stale && !dragging() && sameDesktop(&folderID)){
        if(currentPhase==1){
            if(!reloadView())refresh(active);
            later(2,230);
        }else if(currentPhase==2){
            refresh(active);
            later(3,700);
        }else if(!staleWarned){
            staleWarned=1;
            box(L"File Explorer is still showing icons from another desktop. Do not delete them. "
                L"Press F5 on the desktop to refresh it, or choose 'Open desktop folder' in the DeskSets tray menu.",0x30);
        }
    }
    // A complete, verified view needs no additional outgoing capture.
    if(monitorOn && !lastLoad.err && !phase && lastLoad.total>0 &&
        lastLoad.read==lastLoad.total && !mouseDown && firstInput==inputTime())
        layoutDirty=0;
    busy=0;
}
