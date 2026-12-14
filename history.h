#pragma once
#include "common.h"

struct Moment {
    U64 tick;
    SYSTEMTIME local;
    float temp[2],usage[3],topCpu,topGpu;
    wchar_t cpuProc[88],gpuProc[88],ramProc[88];
    U64 topRam,usedRam;
    LUID device;
    TempSource source;
    int period;
    bool cut,hasProcs;
};
struct History {
    Moment data[96];int n;bool cut;
    void push(Sample& packet,int interval){
        Status& s=packet.s;
        if(n && s.tick<=data[n-1].tick)return;
        int drop=0;
        while(drop<n && s.tick-data[drop].tick>60000+200)drop++;
        if(!drop&&n>=96)drop=1;
        if(drop){n-=drop;memmove(data,data+drop,n*sizeof(Moment));}
        Moment m={};
        auto* g=selected(s);
        m.tick=s.tick;m.local=s.local;m.source=s.tempSource;
        m.usage[0]=s.cpu; m.usage[1]=g?g->load:-1;m.usage[2]=s.ram;
        m.temp[0]=s.temp;m.temp[1]=g?g->temp:-1;
        if(g)m.device=g->luid;
        m.hasProcs=s.procOK;m.usedRam=s.total-s.available;
        for(int i=0;i<s.procs;i++){
            auto& p=packet.proc[i];
            if(p.cpu>m.topCpu){m.topCpu=p.cpu;strcopy(m.cpuProc,p.name);}
            if(p.gpu>m.topGpu){m.topGpu=p.gpu;strcopy(m.gpuProc,p.name);}
            if(p.memory>m.topRam){m.topRam=p.memory;strcopy(m.ramProc,p.name);}
        }
        m.period=interval;
        m.cut=cut || (n && s.tick-data[n-1].tick>(U64)mx(interval,data[n-1].period)*1750+300);
        cut=false;
        if(n>0 && s.tick-data[n-1].tick<550&&!m.cut){
            m.cut=data[n-1].cut; data[n-1]=m;
        }else data[n++]=m;
    }
    float get(int i,int k,bool byLoad) const {
        if(i<0||i>=n)return -1;
        const Moment& m=data[i];
        if(k==1&&!equalLuid(m.device,data[n-1].device))return -1;
        if(k==0&&!byLoad&&m.source!=data[n-1].source)return -1;
        return k<2&&!byLoad?m.temp[k]:m.usage[k];
    }
    int span()const{
        if(n<2)return 10;
        return clip((int)((data[n-1].tick-data[0].tick+500)/1000),10,60);
    }
    float position(int i)const{
        if(!n)return 0;
        return clip(1.f-(data[n-1].tick-data[i].tick)/(span()*1000.f),0.f,1.f);
    }
    int nearest(float f)const {
        int index=-1;
        float distance=2;
        for(int i=0;i<n;i++) {
            float d=fabsf(position(i)-f);
            if(d<distance){index=i;distance=d;}
        }
        return index>=0 && distance<mx(1.3f,data[index].period*.72f)/span()?index:-1;
    }
};
