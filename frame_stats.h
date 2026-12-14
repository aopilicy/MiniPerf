#pragma once
#include "common.h"
enum FrameState { FR_IDLE,FR_OPENING,FR_WAIT,FR_READY,FR_NO_SOURCE,FR_ERROR,FR_EXIT };
struct FrameView {
    FrameState state;
    float fps,ms,low,average;
    int n;
    float trace[96];
};
struct FrameMetric {
    unsigned baseVersion;
    U64 time;
    unsigned version;
    U64 pid,chain;
    double ms,displayMs,latency;
    I64 frameId;
};
static_assert(sizeof(FrameMetric)==72);
struct FrameSeries {
    struct Event { U64 tick;float ms; };
    static constexpr unsigned CAP=32768;
    Event samples[CAP];
    float scratch[CAP];
    unsigned head,n;
    U64 freq,lastTime,lowTime,lastArrival;
    float low;
    U64 currentChain;
    bool hasChain;
    struct Stream { U64 id,last;int votes,batch; };
    Stream possible[16];int streams;
    void clear(){
        head=n=0;lastTime=lowTime=lastArrival=0;low=0;currentChain=0;hasChain=false;streams=0;
    }
    const Event& back(unsigned i)const{return samples[(head+CAP-1-i)&(CAP-1)];}
    void accept(const FrameMetric& f){
        if(f.time<=lastTime||!(f.ms>=.05&&f.ms<=5000.))return;
        if(lastTime&&f.time-lastTime>freq*2){n=0;low=0;lowTime=0;}
        samples[head]={f.time,(float)f.ms};
        head=(head+1)&(CAP-1);
        n=mn(n+1,CAP);lastTime=f.time;
        while(n&&lastTime-back(n-1).tick>freq*30)n--;
    }
    // One swap chain at a time. Score recent activity so a launcher, secondary
    // preview or video surface in the same PID cannot inflate the frame rate.
    void ingest(const FrameMetric* src,unsigned count,DWORD pid,U64 now){
        for(int i=0;i<streams;i++){possible[i].batch=0;possible[i].votes=possible[i].votes*3/4;}
        for(unsigned j=0;j<count;j++){
            auto& f=src[j];
            if(f.pid!=pid||!f.time||f.time>now+freq||f.time+8*freq<now||!(f.ms>=.05&&f.ms<=5000.))continue;
            int i=0;
            while(i<streams&&possible[i].id!=f.chain)i++;
            if(i==streams){
                if(streams<16)streams++;
                else{
                    i=0;for(int k=1;k<streams;k++)if(possible[k].last<possible[i].last)i=k;
                    if(possible[i].last+freq>now)continue;
                }
                possible[i]={f.chain,0,0,0};
            }
            auto& p=possible[i];p.last=mx(p.last,f.time);p.batch++;p.votes++;
        }
        Stream *best=nullptr,*prev=nullptr;
        for(int i=0;i<streams;i++){
            auto& s=possible[i];
            if(hasChain&&s.id==currentChain)prev=&s;
            if(s.batch&&(!best||s.votes>best->votes))best=&s;
        }
        if(!best)return;
        if(!prev||(prev->id!=best->id&&(best->votes>prev->votes*1.3f||best->last>prev->last+freq))){
            head=n=0;low=0;lowTime=lastTime=0;hasChain=true;currentChain=best->id;
        }
        U64 before=lastTime;
        for(unsigned j=0;j<count;j++)if(src[j].pid==pid&&src[j].chain==currentChain&&
           src[j].time<=now+freq&&src[j].time+8*freq>=now)accept(src[j]);
        if(lastTime>before)lastArrival=now;
    }
    static int slowest(const void* a,const void* b){
        float x=*(const float*)a,y=*(const float*)b;return (y>x)-(y<x);
    }
    FrameView view(U64 now){
        FrameView result={FR_WAIT};
        // The SDK delivers frames in delayed batches. Their QPC times drive
        // statistics, but freshness is measured from the last new delivery.
        if(!n||now>lastArrival+freq*5/2){clear();return result;}
        unsigned k=0;double duration=0;
        for(;k<n&&lastTime-back(k).tick<freq;k++)duration+=back(k).ms;
        if(!k||duration<=0)return result;
        result.ms=(float)(duration/k);
        result.fps=(float)(k*1000./duration);
        if(n>=100&&(!lowTime||lastTime-lowTime>=freq)){
            for(unsigned j=0;j<n;j++)scratch[j]=back(j).ms;
            qsort(scratch,n,sizeof(float),slowest);
            unsigned slow=(n+99)/100;double total=0;
            for(unsigned j=0;j<slow;j++)total+=scratch[j];
            low=(float)(slow*1000./total);lowTime=lastTime;
        }
        result.low=low;result.state=FR_READY;result.n=(int)mn(n,96u);
        for(int i=0;i<result.n;i++)result.trace[i]=back(result.n-i-1).ms;
        return result;
    }
};
static U64 qpcNow(){
    LARGE_INTEGER q;QueryPerformanceCounter(&q);return (U64)q.QuadPart;
}
