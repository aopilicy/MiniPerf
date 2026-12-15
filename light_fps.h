#pragma once
#include "graphics.h"
#include "frame_stats.h"
// Optional x64 WDDM source counters. Their coverage varies with the driver
// and presentation model. Never substitute desktop or GPU activity for a
// missing per-process count. The second source can be enabled explicitly.
struct LightFPS {
    struct SourceQuery {
        ULONG kind;LUID adapter;HANDLE process;
        ULONG presented,canceled,queued,padding;
        BYTE unused[0x320-40];DWORD source,reserved;
    };
    static_assert(sizeof(SourceQuery)==0x328&&offsetof(SourceQuery,presented)==24);
    using Query=LONG(WINAPI*)(SourceQuery*);
    Query query;
    struct Source { LUID id;DWORD index,last;bool valid; };
    Source sources[32];int count;
    struct Period { U64 tick,span;unsigned frames; };
    Period periods[160];int n,head;
    U64 nowBefore,lastFrame,freq,scanAt;
    FrameView v;
    bool readable;
    void scan(){
        count=0;scanAt=GetTickCount64()+30000;
        auto mod=GetModuleHandleW(L"gdi32.dll");if(!mod)return;
        query=(Query)GetProcAddress(mod,"D3DKMTQueryStatistics");
        auto list=(LONG(WINAPI*)(EnumList*))GetProcAddress(mod,"D3DKMTEnumAdapters2");
        auto close=(LONG(WINAPI*)(UINT*))GetProcAddress(mod,"D3DKMTCloseAdapter");
        if(!list||!close||!query)return;
        Adapter a[32]={};EnumList l={32,a};
        if(list(&l)<0)return;
        for(ULONG k=0;k<mn(l.count,32ul);k++){
            for(ULONG j=0;j<mn(a[k].sources,16ul)&&count<32;j++){
                Source src={a[k].id,j};
                sources[count++]=src;
            }
            close(&a[k].handle);
        }
    }
    void reset(){
        n=head=0;nowBefore=lastFrame=0;v={FR_WAIT};readable=false;
        for(int i=0;i<count;i++)sources[i].valid=false;
        LARGE_INTEGER f;QueryPerformanceFrequency(&f);freq=f.QuadPart;
    }
    void append(U64 now,U64 span,unsigned delta){
        if(delta)lastFrame=now;
        if(!lastFrame||now>lastFrame+2*freq){n=head=0;v={FR_WAIT};return;}
        periods[head]={now,span,delta};head=(head+1)%160;n=mn(n+1,160);
        U64 frames=0,total=0,ticks=0,allTicks=0;
        for(int i=0;i<n;i++){
            const auto& p=periods[(head+159-i)%160];
            if(now-p.tick>30*freq)break;
            if(ticks<freq){ticks+=p.span;frames+=p.frames;}
            total+=p.frames;allTicks+=p.span;
        }
        if(!frames||ticks<freq/3)return;
        v.fps=(float)((double)frames*freq/ticks);
        v.ms=1000.f/v.fps;
        v.average=(float)((double)total*freq/allTicks);
        v.state=FR_READY;
        if(v.n==96){memmove(v.trace,v.trace+1,sizeof(float)*95);v.n=95;}
        v.trace[v.n++]=v.ms;
    }
    FrameView read(HANDLE process){
        if(!process)return {FR_IDLE};
        if(GetTickCount64()>=scanAt){
            // Preserve elapsed counts across the periodic adapter refresh.
            Source old[32];int oldCount=count;
            memcpy(old,sources,sizeof(sources));scan();
            for(int i=0;i<count;i++)for(int j=0;j<oldCount;j++){
                if(sources[i].index==old[j].index&&equalLuid(sources[i].id,old[j].id)){
                    sources[i]=old[j];break;
                }
            }
        }
        if(!query||!count){readable=false;return {FR_WAIT};}
        U64 now=qpcNow(),span=now-nowBefore;
        if(nowBefore&&span<freq/6)return v;
        if(span>=freq*3)reset();
        unsigned delta=0;readable=false;
        for(int i=0;i<count;i++){
            auto& src=sources[i];
            SourceQuery q={};q.kind=8;q.adapter=src.id;q.process=process;q.source=src.index;
            if(query(&q)<0){src.valid=false;continue;}
            readable=true;
            if(src.valid){
                DWORD diff=q.presented-src.last;
                if(diff<=(double)span*10000/freq+2.)delta=mx(delta,(unsigned)diff);
            }
            src.last=q.presented;src.valid=true;
        }
        if(nowBefore&&span)append(now,span,delta);
        nowBefore=now;
        return v;
    }
};
static LightFPS lightFPS;
