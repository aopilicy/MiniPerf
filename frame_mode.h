#pragma once
#include "frame_stats.h"

enum FrameMode { FRAME_AUTO, FRAME_LIGHT, FRAME_DETAIL };

// Selection is local to this game session. Never borrow the desktop's FPS,
// or publish data from the last PID while the new source is warming up.
struct FrameModeState {
    FrameMode mode;
    bool perFrame;
    U64 lastLight,recovered,retryAt;
    int retries;

    void reset(FrameMode choice,U64 now){
        mode=choice;perFrame=choice==FRAME_DETAIL;
        lastLight=now;recovered=0;retries=0;retryAt=now+12000;
    }
    // An unsupported process handle can fail on every display source. A
    // successful but flat counter also needs a fallback (DXGI flip model).
    // Wait out a focus change. Require sustained recovery before releasing
    // the event stream, so one stray present can't bounce us between sources.
    bool update(U64 now,bool counterReady,bool readable,bool eligible){
        if(mode!=FRAME_AUTO)return false;
        if(counterReady){
            lastLight=now;
            if(!perFrame)return false;
            if(!recovered)recovered=now;
            if(now-recovered<1500)return false;
            perFrame=false;recovered=0;return true;
        }
        recovered=0;
        if(perFrame||!eligible||now-lastLight<(readable?1800u:900u))return false;
        perFrame=true;retryAt=now+12000;retries=0;return true;
    }
    // If the pipe remains open but stops producing data while the *same*
    // target is actively rendering, reconnect with bounded backoff. An idle
    // or minimized game, a permission error or a missing SDK must not cause a
    // service restart loop. Receiving real data re-arms recovery.
    bool reconnect(U64 now,FrameState state,bool active){
        if(!perFrame)return false;
        if(state==FR_READY){retryAt=now+12000;retries=0;return false;}
        if(!active||state!=FR_WAIT||now<retryAt||retries>=2)return false;
        ++retries;retryAt=now+30000;return true;
    }
};
