#pragma once
#include "panel.h"

// Cache the identities that really made it to the screen. The sampler is
// asynchronous and can publish a new sort order before the next WM_PAINT.
struct RowCache {
    ProcessRow rows[256];
    int n;
    float top,height,bottom;
    void reset(float t,float h,int count){
        top=t;height=h;n=mn(256,count);bottom=t+h*n;
        for(int i=0;i<n;i++)rows[i]=live.proc[rowIDs[first+i]];
    }
    bool at(float x,float y,ProcessRow& picked)const{
        if(mini||tab||info||y<top||y>=bottom||height<=0||x<0||x>=cv.W-16)return false;
        int i=(int)((y-top)/height);
        if(i<0||i>=n)return false;
        picked=rows[i];return true;
    }
};
static RowCache shownRows;
static ProcessRow target;
static bool choosingRow=false,confirmEnd=false,holdingRight=false;
static U64 confirmationTime;
static wchar_t noticeText[196];
static const int NOTICE_TIMER=18;
static bool failure=false;
static void notifyResult(const wchar_t* message,bool bad){
    strcopy(noticeText,message);
    failure=bad;SetTimer(window,NOTICE_TIMER,bad?4750:3200,nullptr);repaint();
}
static bool matchesBirth(HANDLE process,U64 start){
    FILETIME born,done,k,u;
    return start && WaitForSingleObject(process,0)==WAIT_TIMEOUT &&
           GetProcessTimes(process,&born,&done,&k,&u) && fileTicks(born)==start;
}
static bool ownUser(HANDLE process){
    HANDLE a=nullptr,b=nullptr;
    if(!OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&a))return false;
    bool same=false;
    if(OpenProcessToken(process,TOKEN_QUERY,&b)){
        alignas(8) BYTE one[sizeof(TOKEN_USER)+SECURITY_MAX_SID_SIZE]={};
        alignas(8) BYTE two[sizeof(TOKEN_USER)+SECURITY_MAX_SID_SIZE]={};DWORD n=0;
        if(GetTokenInformation(a,TokenUser,one,sizeof(one),&n)&&GetTokenInformation(b,TokenUser,two,sizeof(two),&n)){
            same=EqualSid(((TOKEN_USER*)one)->User.Sid,((TOKEN_USER*)two)->User.Sid)!=FALSE;
        }
        CloseHandle(b);
    }
    CloseHandle(a);return same;
}
enum ProcessCheck { READY, GONE, DENIED, SYSTEM_TASK, MY_WINDOW };
static ProcessCheck validateTarget(const ProcessRow& row,bool final,HANDLE* out=nullptr){
    if(row.pid==GetCurrentProcessId())return MY_WINDOW;
    if(row.pid<=4||!row.start)return SYSTEM_TASK;
    DWORD rights=PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE;
    if(final)rights|=PROCESS_TERMINATE;
    HANDLE process=OpenProcess(rights,FALSE,row.pid);
    if(!process)return GetLastError()==ERROR_INVALID_PARAMETER?GONE:DENIED;
    ProcessCheck result=READY;
    DWORD session=0,here=0;
    BOOL critical=TRUE;
    if(!matchesBirth(process,row.start))result=GONE;
    else if(!ProcessIdToSessionId(row.pid,&session)||!ProcessIdToSessionId(GetCurrentProcessId(),&here)||
            here!=session||!session||!IsProcessCritical(process,&critical)||critical||!ownUser(process))result=SYSTEM_TASK;
    else{
        // Windows 10/11: protected and protected-light processes stay read only.
        PROCESS_PROTECTION_LEVEL_INFORMATION protection={};
        if(!GetProcessInformation(process,ProcessProtectionLevelInfo,&protection,sizeof(protection))||
           protection.ProtectionLevel!=PROTECTION_LEVEL_NONE)result=SYSTEM_TASK;
    }
#ifdef METER_TEST
    // The test build can only end the disposable renderer built by our tests.
    if(final && lstrcmpiW(row.name,L"MeterFrameTest.exe"))result=DENIED;
#endif
    if(out&&result==READY)*out=process;
    else CloseHandle(process);
    return result;
}
static const wchar_t* checkLabel(ProcessCheck rc){
    return rc==MY_WINDOW?L"本程序":rc==GONE?L"已退出":rc==SYSTEM_TASK?L"受保护":rc==DENIED?L"无权限":L"";
}
static void resumePanel(){
    choosingRow=confirmEnd=holdingRight=false;
    hot=pressed=NONE;
    if(!paused)PostMessageW(window,WM_METER,0,0);
    repaint();
}
static void endSelected(){
    if(!confirmEnd)return;
    HANDLE process=nullptr;
    ProcessCheck rc=validateTarget(target,true,&process);
    if(rc!=READY){
        notifyResult(rc==GONE?L"原进程已退出，没有结束其他进程。":L"无法结束该进程。它受到保护或当前账户没有权限。",true);
    }else{
        // Check the creation time on the very handle that we will use to stop it.
        if(!matchesBirth(process,target.start))notifyResult(L"原进程已退出。",false);
        else if(!TerminateProcess(process,1))notifyResult(L"系统未允许结束此进程。",true);
        else {
            bool ended=WaitForSingleObject(process,180)==WAIT_OBJECT_0;
            notifyResult(fmt(ended?L"已结束 %ls   ·   PID %lu":L"已请求结束 %ls   ·   PID %lu",target.name,target.pid),false);
            if(ended&&paused){
                for(int i=0;i<status.procs;i++)if(live.proc[i].pid==target.pid&&live.proc[i].start==target.start){
                    live.proc[i]=live.proc[--status.procs];filterRows();break;
                }
            }
            if(!paused&&poller.wake)SetEvent(poller.wake);
        }
        CloseHandle(process);
    }
    resumePanel();
}
static void drawNotice(){
    if(!noticeText[0]||mini||confirmEnd||info)return;
    float w=mn(cv.W-pad*2,cv.measure(noticeText,13,BODY)+56),x=(cv.W-w)*.5f,y=cv.H-88;
    cv.round(x,y,w,38,7,ink);
    cv.circle(x+18,y+19,3.2f,failure?0xff9c83:0x99d5b1);
    cv.text(noticeText,x+30,y,w-44,38,13,sheet);
}
static void drawConfirmEnd(){
    cv.flush();
    for(int i=0;i<cv.width*cv.height;i++)cv.pixels[i]=mix(cv.pixels[i],0x19211c,86);
    hits.clear();
    float w=mn(440.f,cv.W-50),h=225,x=(cv.W-w)*.5f,y=(cv.H-h)*.5f;
    cv.round(x,y,w,h,10,sheet);cv.round(x,y,w,h,10,hair,1);
    cv.text(L"要结束这个进程吗？",x+25,y+14,w-50,38,20,ink,SONG,650);
    cv.rule(x+25,y+62,w-50);
    cv.text(target.name,x+25,y+73,w-163,31,15,ink,BODY,600);
    cv.text(fmt(L"PID %lu",target.pid),x+w-144,y+73,119,31,13,muted,TABULAR,500,RIGHT);
    cv.text(L"强制结束会立即关闭此进程，未保存的内容可能丢失。",x+25,y+105,w-50,32,13,textMid);
    float b=y+h-60;
    Box cancel={x+w-235,b,91,36},stop={x+w-133,b,108,36};
    hits.set(END_CANCEL,cancel);hits.set(END_NOW,stop);
    cv.round(cancel.x,b,cancel.w,36,5,hot==END_CANCEL?hoverFill:sheet);
    cv.round(cancel.x,b,cancel.w,36,5,hair,1);
    cv.text(L"取消",cancel.x,b,cancel.w,36,13,ink,BODY,500,MID);
    cv.round(stop.x,b,stop.w,36,5,pressed==END_NOW?0x762215:hot==END_NOW?0x922b1c:red);
    cv.text(L"强制结束",stop.x,b,stop.w,36,13,white,BODY,600,MID);
}
