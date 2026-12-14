#pragma once
#include "frames.h"
#include "light_fps.h"
#include "graphite.h"
static const int HUD_TIMER=31,PASS_HOTKEY=32;
static FrameView frameView;
static ProcessRow gameView;
static bool gameFixed,passThrough,hotKeyOK,detailed;
static HANDLE gameHandle;
static HWND front;
static U64 lastFrontCheck;
static bool gameExited;
static U64 gameSince;
static void selectSource(bool perFrame){
    if(!gaming)return;
    detailed=perFrame;gameSince=GetTickCount64();
    lightFPS.reset();
    frameView={gameView.pid?(detailed?FR_OPENING:FR_WAIT):FR_IDLE};
    frameReader.request(detailed?gameView.pid:0);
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
    frameReader.request(0);
}
static bool attachGame(DWORD pid,const ProcessRow* pin,HWND wnd){
    if(pid<=4||pid==GetCurrentProcessId())return false;
    HANDLE p=OpenProcess(PROCESS_QUERY_INFORMATION|SYNCHRONIZE,FALSE,pid);
    if(!p)p=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,FALSE,pid);
    if(!p)return false;
    FILETIME create,exited,k,u;
    wchar_t file[1024];DWORD len=1024;
    if(!GetProcessTimes(p,&create,&exited,&k,&u)||!QueryFullProcessImageNameW(p,0,file,&len)||
       WaitForSingleObject(p,0)!=WAIT_TIMEOUT||(pin&&pin->start!=fileTicks(create))){
        CloseHandle(p);return false;
    }
    const wchar_t *shortName=wcsrchr(file,L'\\');shortName=shortName?shortName+1:file;
    if(!pin){
        const wchar_t* skip[]={L"explorer.exe",L"ShellExperienceHost.exe",L"dwm.exe",L"SearchHost.exe",
            L"StartMenuExperienceHost.exe",L"TextInputHost.exe",L"LockApp.exe",L"性能小窗.exe"};
        for(auto s:skip)if(!lstrcmpiW(shortName,s)){CloseHandle(p);return false;}
    }
    if(gameHandle)CloseHandle(gameHandle);
    gameHandle=p;gameView={};gameView.pid=pid;gameView.start=fileTicks(create);
    strcopy(gameView.name,shortName);
    front=wnd;gameExited=false;
    selectSource(detailed);return true;
}
static void setGameTarget(const ProcessRow* fixed){
    gameFixed=fixed!=nullptr;gameExited=false;
    if(fixed){
        if(fixed!=&gameView&&!attachGame(fixed->pid,fixed,nullptr)){
            detachGame();gameExited=true;frameView={FR_EXIT};
        }
    }else front=nullptr;
    lastFrontCheck=0;repaint();
}
static BOOL CALLBACK frameChild(HWND child,LPARAM param){
    wchar_t cls[80]={};
    GetClassNameW(child,cls,80);
    if(!lstrcmpiW(cls,L"Windows.UI.Core.CoreWindow")){
        GetWindowThreadProcessId(child,(DWORD*)param);
        return FALSE;
    }
    return TRUE;
}
static void gameTick(){
    if(!gaming)return;
    bool change=false;
    if(gameHandle&&WaitForSingleObject(gameHandle,0)!=WAIT_TIMEOUT){
        detachGame();gameExited=gameFixed;change=true;
    }
    if(!gameFixed){
        HWND active=GetForegroundWindow();
        if(active&&active!=window&&active!=GetDesktopWindow()&&active!=GetShellWindow()&&active!=front&&
          IsWindowVisible(active)&&!IsIconic(active)&&GetTickCount64()-lastFrontCheck>=350){
            lastFrontCheck=GetTickCount64();
            DWORD pid=0;GetWindowThreadProcessId(active,&pid);
            wchar_t cls[64]={};GetClassNameW(active,cls,64);
            if(!lstrcmpiW(cls,L"ApplicationFrameWindow"))EnumChildWindows(active,frameChild,(LPARAM)&pid);
            if(pid==gameView.pid)front=active;
            else if(pid!=GetCurrentProcessId()){
                if(!attachGame(pid,nullptr,active)){detachGame();front=active;}
                change=true;
            }
        }
    }
    FrameView now=gameView.pid?(detailed?frameReader.fetch():lightFPS.read(gameHandle)):FrameView{gameExited?FR_EXIT:FR_IDLE};
    if(change||memcmp(&frameView,&now,sizeof(now))){frameView=now;if(!IsIconic(window))repaint();}
}
static void startGameRead(const ProcessRow* fixed){
    Graphite::frame(window,true);
    detailed=false;lightFPS.scanAt=0;
    hotKeyOK=RegisterHotKey(window,PASS_HOTKEY,MOD_CONTROL|MOD_SHIFT|MOD_NOREPEAT,'G')!=FALSE;
    setGameTarget(fixed);SetTimer(window,HUD_TIMER,220,nullptr);gameTick();
}
static void endGameRead(){
    KillTimer(window,HUD_TIMER);setPassThrough(false);
    Graphite::frame(window,false);
    if(hotKeyOK)UnregisterHotKey(window,PASS_HOTKEY);
    hotKeyOK=false;gameFixed=false;gameExited=false;detailed=false;detachGame();
}
static void drawGame(){
    const Ink mainInk=Graphite::bright,faint=Graphite::label,border=Graphite::edge;
    float w=cv.W;
    Graphite::surface(cv);
    bool good=frameView.state==FR_READY;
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
        cv.text(gameView.pid?gameView.name:L"游戏模式",26,0,w-147,35,12.4f,mainInk,BODY,500);
        cv.chevron(w-113,17.5f,faint,false,3);
        cv.text(gameFixed?L"锁定":L"跟随",w-98,0,43,35,11.8f,gameFixed?mainInk:faint,BODY,gameFixed?600:500,MID);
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
        const wchar_t* msg=L"切到游戏窗口后开始采集";
        if(frameView.state==FR_OPENING)msg=L"正在连接 FrameView…";
        if(frameView.state==FR_WAIT)msg=L"等待这个进程提交画面";
        if(!detailed&&frameView.state==FR_WAIT&&GetTickCount64()-gameSince>2200)
            msg=L"还没有帧率，可点下方「逐帧」";
        if(frameView.state==FR_NO_SOURCE)msg=L"未找到可用的 NVIDIA FrameView";
        if(frameView.state==FR_ERROR)msg=L"帧率暂不可用，正在重试";
        if(frameView.state==FR_EXIT)msg=L"进程已退出或无法访问，点「锁定」切换";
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
    cv.round(13,211,108,27,5,0x0c0c0c);
    cv.round(13,211,108,27,5,0x323232,.7f);
    for(int i=0;i<2;i++){
        Hit id=i?GAME_DETAILED:GAME_LIGHT;
        float x=15+i*53.f;
        bool on=detailed==(i!=0);
        hits.set(id,{x-1,210,53,29});
        Graphite::segment(cv,{x,213,51,23},on,hot==id,pressed==id);
        cv.text(i?L"逐帧":L"轻量",x,210,51,29,11.6f,on?mainInk:faint,BODY,on?600:400,MID);
    }
    cv.text(detailed?L"NVIDIA FrameView":L"Windows 计数器",125,209,w-140,30,11.4f,Graphite::quiet,BODY,400,RIGHT);
    Graphite::finish(cv);
}
