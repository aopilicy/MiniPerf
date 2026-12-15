#pragma once
#include "game_target.h"
#include <dwmapi.h>

static BOOL CALLBACK frameChild(HWND child,LPARAM param){
    wchar_t cls[80]={};GetClassNameW(child,cls,80);
    if(lstrcmpiW(cls,L"Windows.UI.Core.CoreWindow"))return TRUE;
    GetWindowThreadProcessId(child,(DWORD*)param);
    return FALSE;
}
static DWORD frameWindowPid(HWND wnd,const wchar_t* cls){
    DWORD pid=0;GetWindowThreadProcessId(wnd,&pid);
    if(!lstrcmpiW(cls,L"ApplicationFrameWindow"))EnumChildWindows(wnd,frameChild,(LPARAM)&pid);
    return pid;
}
static bool coversDisplay(HWND wnd,RECT client){
    MONITORINFO mi={};mi.cbSize=sizeof(mi);
    if(!GetMonitorInfoW(MonitorFromWindow(wnd,MONITOR_DEFAULTTONEAREST),&mi))return false;
    return client.right>=mi.rcMonitor.right-mi.rcMonitor.left-2&&
           client.bottom>=mi.rcMonitor.bottom-mi.rcMonitor.top-2;
}
static bool looksLikeGame(HWND wnd){
    if(!wnd)return false;
    wchar_t cls[96]={};GetClassNameW(wnd,cls,96);
    RECT r={};
    return engineClass(cls)||runtimeClass(cls)||(GetClientRect(wnd,&r)&&coversDisplay(wnd,r));
}

// Use only the owning executable and the window's class, never users'
// window titles. Revalidate the process birth time at the point of use.
struct GameWindows {
    HWND active;
    const RenderLoads* rendering;
    GameCandidate best;
    void consider(HWND wnd){
        if(!wnd||!IsWindowVisible(wnd)||wnd==GetShellWindow()||wnd==GetDesktopWindow())return;
        LONG_PTR ex=GetWindowLongPtrW(wnd,GWL_EXSTYLE);
        if(ex&(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE))return;
        wchar_t cls[96]={};GetClassNameW(wnd,cls,96);
        DWORD pid=frameWindowPid(wnd,cls);
        if(pid<=4||pid==GetCurrentProcessId())return;
        bool iconic=IsIconic(wnd)!=FALSE;
        RECT r={};
        if(!iconic&&(!GetClientRect(wnd,&r)||r.right<320||r.bottom<180))return;
        DWORD cloaked=0;
        if(SUCCEEDED(DwmGetWindowAttribute(wnd,DWMWA_CLOAKED,&cloaked,sizeof(cloaked)))&&cloaked)return;
        HANDLE p=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
        if(!p)return;
        FILETIME ft[4]={};wchar_t path[2048];DWORD len=2048;
        bool ok=GetProcessTimes(p,ft,ft+1,ft+2,ft+3)&&QueryFullProcessImageNameW(p,0,path,&len);
        CloseHandle(p);
        if(!ok)return;
        const wchar_t* exe=wcsrchr(path,L'\\');exe=exe?exe+1:path;
        float load=rendering->get(pid);
        bool full=!iconic&&coversDisplay(wnd,r);
        bool large=!iconic&&r.right>=640&&r.bottom>=360;
        GameKind kind=classifyGame(exe,cls,large,full,load);
        if(kind==NOT_GAME)return;
        // A minimized game can still be the right target after Alt+Tab.
        // Never infer an unknown one from an arbitrary busy background app.
        if(kind==RENDER_GAME&&wnd!=active&&!full)return;
        GameCandidate c={wnd,pid,fileTicks(ft[0]),kind,wnd==active,iconic,load};
        if(c.score()>best.score())best=c;
    }
    static BOOL CALLBACK visit(HWND wnd,LPARAM data){
        auto& scan=*(GameWindows*)data;
        if(wnd!=scan.active)scan.consider(wnd);
        return TRUE;
    }
    static GameCandidate find(HWND active,const RenderLoads& rendering,bool includeBackground){
        GameWindows scan={active,&rendering,{}};
        scan.consider(active);
        if(includeBackground&&scan.best.kind<GAME_RUNTIME)
            EnumWindows(visit,(LPARAM)&scan);
        return scan.best;
    }
};
