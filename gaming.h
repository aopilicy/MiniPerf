#pragma once
#include "frames.h"
#include "light_fps.h"
#include "frame_mode.h"
#include "game_windows.h"
#include "graphite.h"
static const int HUD_TIMER=31,PASS_HOTKEY=32;
static FrameView frameView;
static ProcessRow gameView;
static TargetMode targetMode;
static TargetChoice targetChoice;
static bool smartMatch,passThrough,hotKeyOK;
static HWND checkedFront,raisedFor;
static U64 lastScan,raiseAt;
static DWORD captionPid;
static int captionRate=-2;
static U64 nextCaption;
static FrameModeState frameMode;
static bool gameWindow,limitedQuery,forceCheck;
static HANDLE gameHandle;
static HWND front;
static U64 lastFrontCheck;
static bool gameExited,accessDenied;
#ifdef METER_TEST
// Test a foreground handoff without ever activating another user's window.
static HWND testFront;
#endif
static U64 gameSince;
static void selectSource(FrameMode mode,bool force=false){
    if(!gaming)return;
    forceCheck=force;
    gameSince=GetTickCount64();frameMode.reset(mode,gameSince);
    InterlockedExchange(&poller.watchPid,mode!=FRAME_LIGHT?(LONG)gameView.pid:0);
    lightFPS.reset();
    frameView={gameView.pid?(frameMode.perFrame?FR_OPENING:FR_WAIT):FR_IDLE};
    frameReader.request(frameMode.perFrame?gameView.pid:0);
    hot=pressed=NONE;repaint();
}
static void setPassThrough(bool on){
    if((on&&!hotKeyOK)||passThrough==on)return;
    LONG_PTR style=GetWindowLongPtrW(window,GWL_EXSTYLE);
    if(on){
        SetLastError(0);
        if(!SetWindowLongPtrW(window,GWL_EXSTYLE,style|WS_EX_TRANSPARENT|WS_EX_LAYERED)&&GetLastError())return;
        if(!SetLayeredWindowAttributes(window,0,239,LWA_ALPHA)){
            SetWindowLongPtrW(window,GWL_EXSTYLE,style);return;
        }
    }else SetWindowLongPtrW(window,GWL_EXSTYLE,style&~(WS_EX_LAYERED|WS_EX_TRANSPARENT));
    passThrough=on;
    SetWindowPos(window,HWND_TOPMOST,0,0,0,0,SWP_NOACTIVATE|SWP_FRAMECHANGED|SWP_NOMOVE|SWP_NOSIZE);
    hot=pressed=NONE;repaint();
}
static void detachGame(){
    if(gameHandle)CloseHandle(gameHandle);
    gameHandle=nullptr;gameView={};front=nullptr;frameView={};
    InterlockedExchange(&poller.watchPid,0);
    smartMatch=gameWindow=limitedQuery=false;
    raisedFor=nullptr;raiseAt=0;
    frameMode.reset(frameMode.mode,GetTickCount64());
    frameReader.request(0);
}
static bool attachGame(DWORD pid,const ProcessRow* pin,HWND wnd){
    accessDenied=false;
    if(pid<=4||pid==GetCurrentProcessId())return false;
    HANDLE p=OpenProcess(PROCESS_QUERY_INFORMATION|SYNCHRONIZE,FALSE,pid);
    bool limited=!p;
    if(!p)p=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,FALSE,pid);
    if(!p){accessDenied=GetLastError()==ERROR_ACCESS_DENIED;return false;}
    FILETIME create,exited,k,u;
    wchar_t file[2048];DWORD len=2048;
    if(!GetProcessTimes(p,&create,&exited,&k,&u)||!QueryFullProcessImageNameW(p,0,file,&len)||
       WaitForSingleObject(p,0)!=WAIT_TIMEOUT||(pin&&pin->start!=fileTicks(create))){
        CloseHandle(p);return false;
    }
    const wchar_t *shortName=wcsrchr(file,L'\\');shortName=shortName?shortName+1:file;
    if(!pin&&shellProcess(shortName)){CloseHandle(p);return false;}
    if(gameHandle)CloseHandle(gameHandle);
    smartMatch=false;
    gameHandle=p;gameView={};gameView.pid=pid;gameView.start=fileTicks(create);
    strcopy(gameView.name,shortName);
    front=wnd;gameExited=false;limitedQuery=limited;gameWindow=looksLikeGame(wnd);
    selectSource(frameMode.mode);return true;
}
static void setGameTarget(const ProcessRow* fixed,TargetMode mode=SMART_GAME){
    TargetMode before=targetMode;
    targetMode=fixed?PIN_PROCESS:mode;
    gameExited=accessDenied=false;
    targetChoice.reset();lastFrontCheck=lastScan=0;checkedFront=nullptr;
    if(fixed){
        if(fixed!=&gameView&&!attachGame(fixed->pid,fixed,nullptr)){
            detachGame();gameExited=true;frameView={FR_EXIT};
        }
    }else if(targetMode==SMART_GAME&&before!=SMART_GAME&&!smartMatch){
        // A previously followed chat window or a manual non-game selection
        // must not become a sticky game when switching back to smart mode.
        detachGame();
    }else if(!gameView.pid)frameView={FR_IDLE};
    repaint();
}
static bool checkTarget(HWND active,U64 stamp){
    if(targetMode==PIN_PROCESS)return false;
    // Don't change the identity behind an open context menu or a pressed
    // lock button. The next scan revalidates it after the interaction.
    if(GetCapture()||pressed==GAME_LOCK)return false;
    bool changed=active!=checkedFront;
    U64 delay=changed||targetChoice.pending.pid?300u:1250u;
    if(lastFrontCheck&&stamp-lastFrontCheck<delay)return false;
    checkedFront=active;lastFrontCheck=stamp;
    if(targetMode==SMART_GAME){
        if(gameView.pid&&active&&active==front){
            DWORD pid=0;GetWindowThreadProcessId(active,&pid);
            if(pid==gameView.pid){targetChoice.reset();return false;}
        }
        bool scan=!gameView.pid&&(!lastScan||stamp-lastScan>=1200);
        if(scan)lastScan=stamp;
        GameCandidate c=GameWindows::find(active,status.rendering,scan);
        if(!scan&&!gameView.pid&&!c.pid&&targetChoice.pending.pid&&!targetChoice.pending.foreground)return false;
        if(c.pid&&c.pid==gameView.pid&&c.start==gameView.start)front=c.window;
        if(!targetChoice.accept(c,gameView.pid,stamp,status.tick))return false;
        ProcessRow row={};row.pid=c.pid;row.start=c.start;
        if(attachGame(c.pid,&row,c.window)){
            smartMatch=gameWindow=true;return true;
        }
        // A focus handoff can race the observed window disappearing. Keep
        // a working source if the replacement could not be attached.
        if(gameView.pid)accessDenied=false;
        return true;
    }
    if(!active||active==window||active==GetDesktopWindow()||active==GetShellWindow()||
       !IsWindowVisible(active)||IsIconic(active))return false;
    wchar_t cls[96]={};GetClassNameW(active,cls,96);
    DWORD pid=frameWindowPid(active,cls);
    if(pid<=4||pid==GetCurrentProcessId())return false;
    if(pid==gameView.pid){front=active;gameWindow=looksLikeGame(active);return false;}
    if(!attachGame(pid,nullptr,active)){detachGame();front=active;}
    return true;
}
// Bring our own HUD back above an activating borderless game, without
// activating it, stealing keyboard input or continually fighting other apps.
static void keepHudVisible(HWND active,U64 stamp){
    if(!gameView.pid||!active||active==window||IsIconic(window)||!IsWindowVisible(window)){
        raisedFor=nullptr;raiseAt=0;return;
    }
    DWORD pid=0;GetWindowThreadProcessId(active,&pid);
    if(pid!=gameView.pid&&active!=front){raisedFor=nullptr;raiseAt=0;return;}
    if(active!=raisedFor){raisedFor=active;raiseAt=stamp+500;}
    else if(!raiseAt||stamp<raiseAt)return;
    else raiseAt=0;
    SetWindowPos(window,HWND_TOPMOST,0,0,0,0,SWP_NOACTIVATE|SWP_NOMOVE|SWP_NOSIZE|SWP_NOOWNERZORDER);
}
static const wchar_t* frameTitle();
static void updateHudCaption(U64 stamp){
    if(!window)return;
    // Supply the same reading to the task switcher and screen readers.
    // Never carry the previous process' FPS across a target change.
    int rate=frameView.state==FR_READY?iround(frameView.fps):-1;
    if(captionPid==gameView.pid&&captionRate==rate&&nextCaption)return;
    if(captionPid==gameView.pid&&rate>=0&&captionRate>=0&&stamp<nextCaption)return;
    captionPid=gameView.pid;captionRate=rate;nextCaption=stamp+1000;
    const wchar_t* value=rate>=0?fmt(L"%d FPS",rate):L"— FPS";
    SetWindowTextW(window,gameView.pid?fmt(L"%ls · %ls · %ls",TITLE,frameTitle(),value):TITLE);
}
static void gameTick(){
    if(!gaming)return;
    bool change=false;
    if(gameHandle&&WaitForSingleObject(gameHandle,0)!=WAIT_TIMEOUT){
        detachGame();gameExited=targetMode==PIN_PROCESS;change=true;
        targetChoice.reset();lastFrontCheck=lastScan=0;
    }
    HWND active=GetForegroundWindow();
#ifdef METER_TEST
    if(testFront)active=testFront;
#endif
    U64 nowTick=GetTickCount64();
    if(checkTarget(active,nowTick))change=true;
    keepHudVisible(active,nowTick);
    FrameView now={accessDenied?FR_TARGET_DENIED:gameExited?FR_EXIT:FR_IDLE};
    if(gameView.pid){
        FrameView counter={FR_WAIT};
        if(frameMode.mode!=FRAME_DETAIL)counter=lightFPS.read(gameHandle);
        // No vendor service just from opening the panel or focusing a static
        // desktop window. A locked target is an explicit request to try it.
        bool activity=status.watchPid==gameView.pid&&status.tick>=gameSince&&status.watchActive;
        U64 stamp=GetTickCount64();
        bool eligible=targetMode==PIN_PROCESS||forceCheck||gameWindow||activity||(limitedQuery&&!lightFPS.readable);
        bool fresh=counter.state==FR_READY&&qpcNow()-lightFPS.lastFrame<lightFPS.freq*3/4;
        if(frameMode.update(stamp,fresh,lightFPS.readable,eligible)){
            frameReader.request(frameMode.perFrame?gameView.pid:0);
            change=true;
        }
        now=frameMode.perFrame?frameReader.fetch():counter;
        if(frameMode.reconnect(stamp,now.state,activity&&stamp-status.tick<=6000&&(!front||!IsIconic(front)))){
            frameReader.request(gameView.pid);now=frameReader.fetch();change=true;
        }
        // Show the returning counter during the handover if there is no
        // vendor data. Never mix the two types of history.
        if(frameMode.mode==FRAME_AUTO&&frameMode.perFrame&&now.state!=FR_READY&&fresh)
            now=counter;
    }
    if(change||memcmp(&frameView,&now,sizeof(now))){frameView=now;if(!IsIconic(window))repaint();}
    updateHudCaption(nowTick);
}
static void startGameRead(const ProcessRow* fixed){
    Graphite::frame(window,true);
    frameMode.reset(FRAME_AUTO,GetTickCount64());lightFPS.scanAt=0;
    hotKeyOK=RegisterHotKey(window,PASS_HOTKEY,MOD_CONTROL|MOD_SHIFT|MOD_NOREPEAT,'G')!=FALSE;
    setGameTarget(fixed);SetTimer(window,HUD_TIMER,220,nullptr);gameTick();
}
static void endGameRead(){
    KillTimer(window,HUD_TIMER);setPassThrough(false);
    Graphite::frame(window,false);
    if(hotKeyOK)UnregisterHotKey(window,PASS_HOTKEY);
    hotKeyOK=false;targetMode=SMART_GAME;gameExited=accessDenied=false;detachGame();
    captionPid=0;captionRate=-2;nextCaption=0;SetWindowTextW(window,TITLE);
}
static const wchar_t* frameSourceLabel(){
    if(!gameView.pid)return L"等待游戏";
    if(frameView.source==FS_NVIDIA)return L"NVIDIA FrameView";
    if(frameView.source==FS_TRACE)return L"Windows ETW";
    if(frameView.source==FS_SEARCH)return frameView.state==FR_OPENING?L"检测中…":L"逐帧不可用";
    return L"Windows 计数器";
}
static const wchar_t* frameTitle(){
    if(!gameView.pid)return L"游戏模式";
    const wchar_t* name=gameView.name;
    int n=lstrlenW(name);
    const wchar_t* endings[]={L"-Win64-Shipping.exe",L"-Win32-Shipping.exe",L"-WinGDK-Shipping.exe"};
    for(auto s:endings){
        int len=lstrlenW(s);
        if(n>len&&!lstrcmpiW(name+n-len,s))return fmt(L"%.*ls",n-len,name);
    }
    return name;
}
static void drawGame(){
    const Ink mainInk=Graphite::bright,faint=Graphite::label,border=Graphite::edge;
    float w=cv.W;
    Graphite::surface(cv);
    bool good=frameView.state==FR_READY;
    bool detailed=frameView.source!=FS_COUNTER;
    hits.set(GAME_MENU,{5,2,w-104,31});
    hits.set(GAME_LOCK,{w-98,2,43,31});
    hits.set(GAME_MODE,{w-52,2,49,31});
    Hit buttons[]={GAME_MENU,GAME_LOCK,GAME_MODE};for(Hit id:buttons){
        Box b=hits.rect[id];if(hot==id)cv.round(b.x,b.y,b.w,b.h,4,pressed==id?Graphite::pressed:Graphite::hover);
    }
    Graphite::status(cv,good);
    if(passThrough){
        cv.text(L"鼠标穿透    Ctrl + Shift + G 恢复",27,0,w-38,35,12.2f,mainInk,BODY,500);
    }else{
        cv.text(frameTitle(),26,0,w-147,35,12.4f,mainInk,BODY,500);
        cv.chevron(w-113,17.5f,faint,false,3);
        const wchar_t* mode=targetMode==PIN_PROCESS?L"锁定":targetMode==SMART_GAME?L"智能":L"跟随";
        cv.text(mode,w-98,0,43,35,11.8f,targetMode==PIN_PROCESS?mainInk:faint,BODY,targetMode==PIN_PROCESS?600:500,MID);
        cv.vrule(w-54,10,15,border);
        cv.text(L"返回",w-52,0,49,35,12.1f,hot==GAME_MODE?mainInk:Graphite::body,BODY,500,MID);
    }
    const wchar_t* rate=good?fmt(L"%.0f",frameView.fps):L"—";
    cv.text(L"FPS",15,39,92,22,12.9f,Graphite::body,LATIN,600);
    cv.text(rate,13,54,107,53,good&&frameView.fps>=1000?35:46,mainInk,DIGIT);
    cv.vrule(113,48,46,border);
    float second=detailed?frameView.low:frameView.average;
    cv.text(detailed?L"1% LOW":L"30 秒均值",129,40,73,22,11.5f,faint,detailed?TABULAR:BODY,500);
    cv.text(good&&second>0?fmt(L"%.0f",second):L"—",128,60,72,38,23,mainInk,TABULAR,600);
    cv.text(L"帧时间",206,40,75,22,11.8f,faint,BODY,500);
    const wchar_t* tm=good?fmt(frameView.ms<100?L"%.1f":L"%.0f",frameView.ms):L"—";
    float fs=frameView.ms>=1000?16.5f:20.f;
    cv.text(tm,205,60,64,38,fs,mainInk,TABULAR,600);
    cv.text(L"ms",208+cv.measure(tm,fs,TABULAR,600),64,23,34,11.6f,faint,TABULAR);
    if(good&&frameView.n){
        Graphite::lineChart(cv,frameView.trace,frameView.n,frameView.ms);
    }else{
        const wchar_t* msg=targetMode==SMART_GAME?L"正在找游戏，可右键从进程列表选择":L"切到应用窗口后开始采集";
        if(frameView.state==FR_OPENING)msg=frameView.source==FS_NVIDIA?L"正在连接 FrameView…":L"正在连接逐帧数据源…";
        if(frameView.state==FR_WAIT)msg=L"正在等待游戏画面…";
        if(frameView.state==FR_WAIT&&GetTickCount64()-gameSince>2400&&!detailed){
            msg=frameMode.mode==FRAME_LIGHT?L"轻量无读数，请点「自动」或「逐帧」":L"请切到游戏，或点「逐帧」重试";
        }
        if(detailed&&frameView.state==FR_WAIT&&GetTickCount64()-gameSince>8000)
            msg=L"未收到帧，请确认选中游戏而非启动器";
        if(frameView.state==FR_NO_SOURCE)msg=L"未发现可用帧源，请确认选中游戏进程";
        if(frameView.state==FR_DENIED)msg=L"系统未授权帧事件，无可用逐帧来源";
        if(frameView.state==FR_TARGET_DENIED)msg=L"此进程限制访问，请切换到游戏主窗口";
        if(frameView.state==FR_ERROR)msg=L"帧率暂不可用，正在重试";
        if(frameView.state==FR_EXIT)msg=L"进程已退出或无法访问，点「锁定」重选";
        cv.text(msg,15,103,w-30,27,11.8f,Graphite::body);
        cv.rule(15,131,w-30,Graphite::separator);
    }
    GpuData* g=selected(status);
    for(int i=0;i<2;i++){
        float x=15+i*137.f;
        Ink tone=Graphite::body;
        float load=i?(g?g->load:-1.f):status.cpu;
        cv.text(i?L"GPU":L"CPU",x,138,38,27,13.2f,tone,LATIN,600);
        cv.text(pct(load),x+37,138,44,27,13,mainInk,TABULAR,600,RIGHT);
        cv.text(celsius(i?(g?g->temp:-1.f):status.temp),x+81,138,42,27,13,faint,TABULAR,500,RIGHT);
        cv.round(x,168,123,2.6f,1.25f,Graphite::track);
        if(load>0)cv.round(x,168,mx(1.5f,123*load/100),2.6f,1.25f,tone);
        cv.text(i?L"显存":L"内存",x,178,40,29,12.3f,faint);
        const wchar_t* data=i?(g&&g->haveUsed?fmt(L"%.1f GB",g->used/GiB):L"—"):
                                (status.total?fmt(L"%.1f GB",(status.total-status.available)/GiB):L"—");
        cv.text(data,x+35,178,88,29,14,mainInk,TABULAR,500,RIGHT);
    }
    cv.round(13,211,152,27,5,0x0c0c0c);
    cv.round(13,211,152,27,5,0x323232,.7f);
    const Hit keys[]={GAME_AUTO,GAME_LIGHT,GAME_DETAILED};
    const wchar_t* names[]={L"自动",L"轻量",L"逐帧"};
    for(int i=0;i<3;i++){
        Hit id=keys[i];
        float x=15+i*50.f;
        bool on=frameMode.mode==i;
        hits.set(id,{x-1,210,50,29});
        Graphite::segment(cv,{x,213,48,23},on,hot==id,pressed==id);
        cv.text(names[i],x,210,48,29,11.6f,on?mainInk:faint,BODY,on?600:400,MID);
    }
    cv.text(frameSourceLabel(),169,209,w-183,30,11.2f,Graphite::quiet,BODY,400,RIGHT);
    Graphite::finish(cv);
}
