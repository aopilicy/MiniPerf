#include "../game_target.h"
static int passed;
#define CHECK(cond) do{ if(!(cond)){printf("FAIL %s at %d\n",#cond,__LINE__);return 1;} ++passed; }while(0)
int main(){
    auto busy=[](const wchar_t* exe,const wchar_t* cls){
        return classifyGame(exe,cls,true,true,92.f);
    };
    // An active GPU, fullscreen geometry and even misleading engine classes
    // cannot by themselves turn a desktop application into the target.
    CHECK(!busy(L"ChatGPT.exe",L"WinUIDesktopWin32WindowClass"));
    CHECK(!busy(L"chatgpt.EXE",L"UnrealWindow"));
    CHECK(!busy(L"Codex.exe",L"custom"));
    CHECK(!busy(L"AWebApp.exe",L"Chrome_WidgetWin_1"));
    CHECK(!busy(L"chat.exe",L"MozillaWindowClass"));
    CHECK(!busy(L"gameLauncherCN.exe",L"UnityWndClass"));
    CHECK(!busy(L"GameLauncher-Win64-Shipping.exe",L"UnrealWindow"));
    CHECK(!busy(L"CrashReportClient.exe",L"UnrealWindow"));
    CHECK(!busy(L"UnrealEditor.exe",L"UnrealWindow"));
    CHECK(!busy(L"blender.exe",L"GHOST_WindowClass"));
    CHECK(!busy(L"obs64.exe",L"Qt"));
    CHECK(!busy(L"explorer.exe",L"CabinetWClass"));
    CHECK(!busy(L"dwm.exe",L""));
    CHECK(!busy(L"MiniPerf.exe",L""));
    CHECK(!busy(L"",L"UnrealWindow"));
    CHECK(classifyGame(L"Example-Win64-Shipping.exe",L"Game",false,false,0)==GAME_ENGINE);
    CHECK(classifyGame(L"Another-WinGDK-Shipping.EXE",L"Game",false,false,0)==GAME_ENGINE);
    CHECK(classifyGame(L"Game.exe",L"UnrealWindow",false,false,0)==GAME_ENGINE);
    CHECK(classifyGame(L"Game.exe",L"UnityWndClass",false,false,0)==GAME_ENGINE);
    CHECK(classifyGame(L"javaw.exe",L"GLFW30",false,false,0)==GAME_RUNTIME);
    CHECK(classifyGame(L"Game.exe",L"LWJGL",false,false,0)==GAME_RUNTIME);
    CHECK(classifyGame(L"Game.exe",L"SDL3_app",false,false,0)==GAME_RUNTIME);
    CHECK(!classifyGame(L"unknown.exe",L"custom",true,true,0));
    CHECK(!classifyGame(L"unknown.exe",L"custom",false,false,92));
    CHECK(!classifyGame(L"unknown.exe",L"custom",true,false,1));
    CHECK(classifyGame(L"unknown.exe",L"custom",true,false,45)==RENDER_GAME);
    CHECK(classifyGame(L"unknown.exe",L"custom",true,true,3)==RENDER_GAME);

    GameCandidate game={nullptr,10,100,GAME_ENGINE,false,false,38};
    GameCandidate chat={nullptr,20,120,busy(L"ChatGPT.exe",L"Window"),true,false,84};
    GameCandidate other={nullptr,30,140,GAME_RUNTIME,true,false,5};
    GameCandidate weak={nullptr,40,160,RENDER_GAME,true,false,88};
    TargetChoice s={};
    CHECK(game.score()>chat.score()&&chat.score()==0);
    CHECK(game.score()>weak.score());
    CHECK(other.score()>game.score());
    CHECK(s.accept(game,0,100,0));             // game running before HUD
    CHECK(!s.accept(chat,game.pid,200,0));     // Alt+Tab into a chat client
    CHECK(!s.accept({},game.pid,5000,0));      // desktop
    CHECK(!s.accept(weak,game.pid,6000,1000)); // unknown busy renderer
    CHECK(!s.accept(weak,game.pid,7000,2000));
    CHECK(!s.accept(other,game.pid,7700,0));   // brief task switch
    CHECK(!s.accept(chat,game.pid,8000,0));
    CHECK(!s.accept(other,game.pid,9010,0));
    CHECK(!s.accept(other,game.pid,9270,0));
    CHECK(s.accept(other,game.pid,9610,0));    // intentional game switch
    CHECK(!s.accept(game,other.pid,10100,0));  // background games stay put
    CHECK(!s.accept(chat,0,11000,0));          // exit, with chat still active
    game.iconic=true;
    CHECK(s.accept(game,0,12000,0));           // minimized but recognized
    CHECK(!s.accept(weak,0,13000,100));
    CHECK(!s.accept(weak,0,14500,100));        // same stale GPU sample
    CHECK(s.accept(weak,0,15300,200));
    CHECK(!s.accept(weak,0,16000,300));
    weak.start++;                              // PID reused
    CHECK(!s.accept(weak,0,18000,400));
    CHECK(s.accept(weak,0,19000,500));
    RenderLoads loads={};
    loads.add(4,99);loads.add(9,.1f);
    CHECK(!loads.get(4)&&!loads.get(9));
    for(DWORD i=10;i<20;i++)loads.add(i,(float)i);
    CHECK(loads.get(10)==0&&loads.get(11)==0&&loads.get(19)==19);
    loads.add(17,34);loads.add(17,16);
    CHECK(loads.get(17)==34);
    printf("Passed %d game target tests\n",passed);
}
