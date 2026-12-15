#pragma once
#include "common.h"

// Which process to monitor is independent of how we measure its frames.
enum TargetMode { SMART_GAME, PIN_PROCESS, FOLLOW_FOREGROUND };
enum GameKind { NOT_GAME, RENDER_GAME, GAME_RUNTIME, GAME_ENGINE };

static bool endsWithI(const wchar_t* name,const wchar_t* suffix){
    int a=lstrlenW(name),b=lstrlenW(suffix);
    return a>=b&&!lstrcmpiW(name+a-b,suffix);
}
static bool containsI(const wchar_t* text,const wchar_t* piece){
    size_t n=wcslen(piece);
    for(;*text;text++)if(!_wcsnicmp(text,piece,n))return true;
    return false;
}
static bool shellProcess(const wchar_t* exe){
    const wchar_t* ignore[]={L"explorer.exe",L"ShellExperienceHost.exe",L"dwm.exe",
        L"SearchHost.exe",L"StartMenuExperienceHost.exe",L"TextInputHost.exe",
        L"LockApp.exe",L"ApplicationFrameHost.exe",L"性能小窗.exe",L"MiniPerf.exe"};
    for(auto s:ignore)if(!lstrcmpiW(exe,s))return true;
    return false;
}
static bool engineClass(const wchar_t* cls){
    return !lstrcmpiW(cls,L"UnrealWindow")||!lstrcmpiW(cls,L"UnityWndClass")||
           !lstrcmpiW(cls,L"grcWindow")||!lstrcmpiW(cls,L"Valve001")||
           !lstrcmpiW(cls,L"Minecraft");
}
static bool runtimeClass(const wchar_t* cls){
    const wchar_t* types[]={L"GLFW30",L"LWJGL",L"SDL_app",L"SDL2_app",L"SDL3_app"};
    for(auto s:types)if(!lstrcmpiW(cls,s))return true;
    return false;
}
static GameKind classifyGame(const wchar_t* exe,const wchar_t* cls,
                             bool large,bool coversScreen,float load){
    // Fullscreen web apps, animated launchers, editors and recording tools
    // can all be very busy on the 3D engine. Never promote them on load alone.
    if(!*exe||shellProcess(exe)||containsI(cls,L"Chrome_WidgetWin")||
       !lstrcmpiW(cls,L"MozillaWindowClass")||!lstrcmpiW(cls,L"CASCADIA_HOSTING_WINDOW_CLASS")||
       !lstrcmpiW(cls,L"ConsoleWindowClass")||!lstrcmpiW(cls,L"CabinetWClass")||
       containsI(exe,L"Launcher")||containsI(exe,L"CrashReport")||
       containsI(exe,L"WebView")||endsWithI(exe,L"Editor.exe"))return NOT_GAME;
    const wchar_t* ignore[]={L"ChatGPT.exe",L"Codex.exe",L"chrome.exe",L"msedge.exe",L"firefox.exe",
        L"Discord.exe",L"WeChat.exe",L"Weixin.exe",L"QQ.exe",L"ms-teams.exe",L"steam.exe",
        L"steamwebhelper.exe",L"GameBar.exe",L"GameBarFTServer.exe",L"NVIDIA Overlay.exe",
        L"blender.exe",L"obs64.exe",L"Unity.exe",L"vlc.exe",L"mpv.exe",L"Photoshop.exe",
        L"Resolve.exe",L"Adobe Premiere Pro.exe",L"AfterFX.exe",L"devenv.exe"};
    for(auto s:ignore)if(!lstrcmpiW(exe,s))return NOT_GAME;
    if(engineClass(cls)||endsWithI(exe,L"-Win64-Shipping.exe")||endsWithI(exe,L"-Win32-Shipping.exe")||
        endsWithI(exe,L"-WinGDK-Shipping.exe"))return GAME_ENGINE;
    if(runtimeClass(cls))return GAME_RUNTIME;
    // Unknown engines require both window geometry and 3D work. A second
    // independent GPU sample is required by TargetChoice before committing.
    if((coversScreen&&load>=2.f)||(large&&load>=8.f))return RENDER_GAME;
    return NOT_GAME;
}

struct GameCandidate {
    HWND window;
    DWORD pid;
    U64 start;
    GameKind kind;
    bool foreground,iconic;
    float load;
    int score()const{
        if(!pid||kind==NOT_GAME)return 0;
        // A non-game never competes with a game. A known game beats a
        // high-load unknown renderer even if the latter is foreground.
        return (kind==RENDER_GAME?100:500)+(foreground?200:0)+(iconic?0:90)+
               (load>=1?80:0)+(kind==GAME_ENGINE?25:0)+(int)mn(load,50.f);
    }
    bool same(const GameCandidate& other)const{
        return pid==other.pid&&start==other.start;
    }
};

// Selection has no dependency on UI state, a vendor SDK or a list of game
// titles. It is safe to feed it an empty candidate when a desktop app wins
// focus. Keep the last live game until it exits or another game takes focus.
struct TargetChoice {
    GameCandidate pending;
    U64 since,firstSample;
    void reset(){pending={};since=firstSample=0;}
    bool accept(const GameCandidate& c,DWORD current,U64 now,U64 sample){
        if(!c.score()||c.pid==current||(current&&(!c.foreground||c.kind==RENDER_GAME))){
            reset();return false;
        }
        if(!current&&c.kind>=GAME_RUNTIME){reset();return true;}
        if(!pending.same(c)||pending.kind!=c.kind){
            pending=c;since=now;firstSample=sample;return false;
        }
        if(c.kind==RENDER_GAME&&(!firstSample||sample<=firstSample))return false;
        if(now-since<450)return false;
        reset();return true;
    }
};
