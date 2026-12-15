#pragma once
#include "sampling.h"
#include "drawing.h"
#include "history.h"
#include <commctrl.h>
#include <dwmapi.h>

static const wchar_t *TITLE=L"性能小窗";
#ifdef METER_TEST
static const wchar_t *CLASS_NAME=L"Desk.SystemMeter.Native.v12";
static const wchar_t *LOCK_NAME=L"Local\\Desk.SystemMeter.QATest.v12";
#else
// Older instances must not swallow a launch of this build.
static const wchar_t *CLASS_NAME=L"Desk.SystemMeter.Native.v122";
static const wchar_t *LOCK_NAME=L"Local\\Desk.SystemMeter.Single.v122";
#endif
enum Hit { NONE, CLOSE_APP, MINIMIZE, MAXIMIZE, MINI_MODE, PIN, PAUSE, INTERVAL, GPU_CHOICE,
    PROCESSES, CORES, SEARCH, CLEAR, HEAD_NAME, HEAD_PID, HEAD_CPU, HEAD_MEM, HEAD_GPU,
    SCROLLBAR, PANE, CORE_LOAD, CORE_THERM, PLOT_CPU, PLOT_GPU, PLOT_RAM, CHIP_CPU,
    SENSOR_INFO, DISMISS, VIEW_TREND, MENU_BUTTON, GAME_MODE, END_CANCEL, END_NOW, GAME_MENU, GAME_LOCK,
    GAME_LIGHT, GAME_DETAILED, GAME_AUTO, HIT_MAX };
struct HitMap {
    Box rect[HIT_MAX]; int count; Hit order[HIT_MAX];
    void clear(){count=0;}
    void set(Hit h,Box b){if(count<HIT_MAX){rect[h]=b;order[count++]=h;}}
    Hit at(float x,float y) const{
        for(int i=count-1;i>=0;i--)if(rect[order[i]].has(x,y))return order[i];
        return NONE;
    }
};
static Canvas cv;
static Sampling poller;
static Sample live;
static Status& status=live.s;
static History history;
static HWND window,editor;
static HBRUSH editBrush;
static float zoom=1;
static bool mini=false,paused=false,pins[2]={false,true},thermals=false,info=false,reverseOrder=true,tracking=false;
static int tab=0,interval=1,gpuChoice=-1;
static Hit sortBy=HEAD_CPU;
static RECT savedFrame={},miniFrame={};
static bool wasMaximized=false;
static int rowIDs[MAX_PROC],filtered=0,first=0,visibleRows=0;
static int coreScroll=0,coreMax=0;
static float mouseX=-100,mouseY=-100,grip=0,barHeight=0;
static bool showUsage=false;
static Box thumb={};
static HitMap hits;
static Hit hot=NONE,pressed=NONE;
static wchar_t search[100]={};
static float pad=26,band=0,section=0,rowHeight=35;
static const float miniW=368,miniH=145;
static const float gameW=290,gameH=242;
static bool gaming=false;
static RECT gameFrame={};
static float smallWidth(){return gaming?gameW:miniW;}
static float smallHeight(){return gaming?gameH:miniH;}
static bool closed=false;
static const wchar_t* fmt(const wchar_t* format,...) {
    static wchar_t text[24][256];static unsigned pos;
    wchar_t *p=text[pos++%24]; va_list args;va_start(args,format);vswprintf(p,256,format,args);va_end(args);
    p[255]=0;return p;
}
static const wchar_t* pct(float value,int decimals=0){
    if(value<0)return L"—";
    return decimals?fmt(L"%.1f%%",value):fmt(L"%.0f%%",value);
}
static const wchar_t* celsius(float value){return validTemp(value)?fmt(L"%.0f°C",value):L"—";}
static const wchar_t* memSize(U64 bytes){
    return bytes>=1073741824ull?fmt(L"%.2f GB",bytes/GiB):fmt(L"%.1f MB",bytes/MiB);
}
static const wchar_t* timeOf(const SYSTEMTIME& d){return fmt(L"%02d:%02d:%02d",d.wHour,d.wMinute,d.wSecond);}
static void repaint(){if(window&&!closed)InvalidateRect(window,nullptr,FALSE);}
static void setSampling(bool rescan=false){
    poller.change(mini||IsIconic(window),paused,interval,gpuChoice,rescan);
}
static int compareRows(const void* a,const void* b){
    auto &x=live.proc[*(const int*)a],&y=live.proc[*(const int*)b];
    int r=0;
    switch(sortBy){
        case HEAD_NAME:r=lstrcmpiW(x.name,y.name);break;
        case HEAD_PID:r=(x.pid>y.pid)-(x.pid<y.pid);break;
        case HEAD_MEM:r=(x.memory>y.memory)-(x.memory<y.memory);break;
        default:{
            float u=sortBy==HEAD_CPU?x.cpu:x.gpu,v=sortBy==HEAD_CPU?y.cpu:y.gpu;
            if((u<0)!=(v<0))return u<0?1:-1;
            r=(u>v)-(u<v);break;
        }
    }
    if(r)return reverseOrder?-r:r;
    if(x.memory!=y.memory)return x.memory>y.memory?-1:1;
    return (x.pid>y.pid)-(x.pid<y.pid);
}
static void filterRows(){
    filtered=0;
    if(!status.procOK)return;
    for(int i=0;i<status.procs;i++){
        auto& r=live.proc[i];
        if(search[0] && FindStringOrdinal(FIND_FROMSTART,r.name,-1,search,-1,TRUE)<0 &&
           !wcsstr(fmt(L"%lu",r.pid),search)) continue;
        rowIDs[filtered++]=i;
    }
    qsort(rowIDs,filtered,sizeof(int),compareRows);
    first=clip(first,0,mx(0,filtered-visibleRows));
}
static float header(){return mini?34.f:56.f;}
static void layout(){
    pad=clip(cv.W*.031f,21.f,38.f);
    band=clip(304.f+(cv.H-680)*.19f,278.f,386.f);
    section=band+55;
    rowHeight=clip(36.f+(cv.H-700)*.008f,32.f,41.f);
    float available=cv.H-section-32-36;
    visibleRows=mx(1,(int)floorf(available/rowHeight+.32f));
    rowHeight=available/visibleRows;
    first=clip(first,0,mx(0,filtered-visibleRows));
}
static void hotButton(Hit id,Box b,bool active=false){
    hits.set(id,b);
    if(hot==id||pressed==id||active)
        cv.round(b.x,b.y,b.w,b.h,5,active?activeFill:pressed==id?hair:hoverFill);
}
static Ink labelInk(Hit id){return (hot==id||pressed==id)?red:textMid;}
static void drawWindowButtons(){
    float w=cv.W,incr=mini?30:43;
    float y=header()*.5f;
    for(int i=0;i<(mini?2:3);i++){
        Hit id=(i==0)?CLOSE_APP:(!mini&&i==1?MAXIMIZE:MINIMIZE);
        float x=w-(i+.5f)*incr;
        Box b={x-incr*.5f,0,incr,header()-1};hits.set(id,b);
        bool glow=hot==id||pressed==id;
        if(glow)cv.fill(b.x,0,b.w,b.h,id==CLOSE_APP?red:hoverFill);
        Ink c=glow&&id==CLOSE_APP?white:ink;
        if(id==CLOSE_APP)cv.cross(x,y,mini?4.25f:5.1f,c);
        else if(id==MINIMIZE)cv.line(x-5,y,x+5,y,c,1.15f);
        else if(IsZoomed(window)){
            cv.round(x-3,y-6,9,9,.8f,c,1);
            cv.fill(x-6,y-3,9,9,glow?hoverFill:sheet);
            cv.round(x-6,y-3,9,9,.8f,c,1);
        }else cv.round(x-5.5f,y-5.5f,11,11,1,c,1.05f);
    }
}
static void drawPause(float x,float y,float size) {
    hotButton(PAUSE,{x-size*.5f,y-size*.5f,size,size},paused);
    Ink c=paused?red:labelInk(PAUSE);
    if(paused){
        cv.line(x-3,y-5,x+5,y,c,1.55f);cv.line(x-3,y+5,x+5,y,c,1.55f);
        cv.line(x-3,y-5,x-3,y+5,c,1.55f);
    }else{cv.line(x-2.5f,y-4,x-2.5f,y+4,c,1.75f);cv.line(x+2.5f,y-4,x+2.5f,y+4,c,1.75f);}
}
static void padIcon(Canvas& c,float x,float y,Ink col){
    c.round(x-8.5f,y-5.6f,17,11.2f,4,col,1.3f);
    c.line(x-5.8f,y,x-2.2f,y,col,1.25f);
    c.line(x-4,y-1.8f,x-4,y+1.8f,col,1.25f);
    c.circle(x+2.3f,y+1,1.05f,col);c.circle(x+5,y-1,1.05f,col);
}
static void drawTop(){
    float w=cv.W;
    cv.fill(0,0,w,header(),sheet);cv.rule(0,header()-1,w);
    drawWindowButtons();
    if(mini){
        cv.seal(12,8,18);
        cv.text(TITLE,38,0,84,33,14,ink,SONG,650);
        hotButton(INTERVAL,{110,4,80,25});
        cv.circle(121,16.8f,3,paused?umber:green);
        cv.text(paused?L"已暂停":fmt(L"每 %d 秒",interval),131,1,50,31,11.5f,paused?umber:muted);
        cv.chevron(181,17,muted,false,2.75f);
        drawPause(w-149,16.5f,26);
        hotButton(PIN,{w-132,3.5f,26,26},pins[1]);cv.pin(w-119,16.5f,pins[1]?red:labelInk(PIN));
        hotButton(MINI_MODE,{w-102,3.5f,34,26});cv.smallIcon(w-85,16.5f,labelInk(MINI_MODE),true);
    }else{
        cv.seal(pad,15,26);
        cv.text(TITLE,pad+36,0,110,54,21,ink,SONG,650);
        if(w>820)cv.text(L"System Monitor",pad+136,2,144,54,17,muted,ITALIC);
        float r=w-129;
        hotButton(GAME_MODE,{r-418,11.5f,100,33});
        padIcon(cv,r-400,28,labelInk(GAME_MODE));
        cv.text(L"游戏模式",r-382,0,63,55,13,labelInk(GAME_MODE),BODY,500);
        cv.vrule(r-312,18,20);
        cv.vrule(r-4,17,22);
        hotButton(MINI_MODE,{r-99,11.5f,83,33});
        cv.smallIcon(r-83,28,labelInk(MINI_MODE),false);
        cv.text(L"迷你窗",r-67,0,48,55,13,labelInk(MINI_MODE),BODY,500);
        hotButton(PIN,{r-142,11.5f,33,33},pins[0]);cv.pin(r-125.5f,28,pins[0]?red:labelInk(PIN));
        cv.vrule(r-154,18,20);
        drawPause(r-180,28,33);
        hotButton(INTERVAL,{r-304,11.5f,104,33});
        cv.circle(r-292,28,3.4f,paused?umber:green);
        cv.text(paused?L"已暂停":fmt(L"实时 · %d 秒",interval),r-282,0,64,55,12.6f,paused?umber:muted);
        cv.chevron(r-214,28,muted,false,3.1f);
    }
}
static const Ink chartInk[]={red,teal,umber};
static void drawMini(){
    cv.fill(0,0,cv.W,cv.H,paper);
    drawTop();
    GpuData* g=selected(status);
    float cw=cv.W/3;
    for(int k=0;k<3;k++){
        float x=k*cw+16,em=35;
        if(k)cv.vrule(k*cw,48,82,hair);
        Ink c=chartInk[k];
        float t=k==0?status.temp:k==1?(g?g->temp:-1):status.ram;
        float use=k==0?status.cpu:k==1?(g?g->load:-1):status.ram;
        cv.text(k==0?L"CPU":k==1?L"GPU":L"RAM",x,42,cw-32,24,14.5f,c,LATIN,600);
        const wchar_t* num=t<0?L"—":fmt(L"%.0f",t);
        float len=cv.measure(num,em,DIGIT);
        cv.text(num,x-1,60,cw-28,44,em,ink,DIGIT);
        if(t>=0)cv.text(k==2?L"%":L"°C",x+len+3,65,30,26,16,ink,LATIN,400);
        cv.text(k==2?(status.total?fmt(L"%.1f GB",(status.total-status.available)/GiB):L"—"):
           (use>=0?fmt(L"利用率 %.0f%%",use):L"利用率 —"),x,102,cw-24,20,12,muted);
        cv.round(x,128,cw-32,2.5f,1.2f,hair);
        if(use>0)cv.round(x,128,(cw-32)*use*.01f,2.5f,1.2f,c);
    }
}
