#include "collector.h"
#include <assert.h>
static Collector meter;
static Sample snap;
int main(){
    meter.init();
    for(int i=0;i<7;i++){
        U64 before=GetTickCount64();
        meter.read(snap,i!=4 && i!=5,i==3?0:-1);
        Status& s=snap.s;
        auto g=selected(s);
        printf("t=%d dt=%llums cores=%d threads=%d procs=%d CPU=%.1f%% temp=%.1f source=%d GHz=%.2f ram=%.1fGB/%.1fGB phys=%.1fGB GPU %d of %d temp=%.1f load=%.2f%% VRAM=%.2f/%.2fGiB WS=%.1fMB\n",
          i,GetTickCount64()-before,s.cores,s.threads,s.procs,s.cpu,s.temp,s.tempSource,s.ghz,
          (s.total-s.available)/GiB,s.total/GiB,s.installed/GiB,s.gpuIndex,s.gpus,g?g->temp:-1,g?g->load:-1,
          g?g->used/GiB:-1,g?g->dedicated/GiB:-1,s.ownRam);
        if(i==1){
            for(int k=0;k<s.cores;k++)printf("%02d e=%d m=%llx %.1f%% %.2f GHz%s",k,s.core[k].efficiency,s.core[k].mask,s.coreLoad[k],s.coreGHz[k],(k%3==2)?"\n":"  ");
            float topcpu=-1,topgpu=-1;double topmem=0,all=0;
            for(int k=0;k<s.procs;k++){
                auto& p=snap.proc[k];topcpu=mx(topcpu,p.cpu);topgpu=mx(topgpu,p.gpu);topmem=mx(topmem,p.memory/MiB);
                if(p.cpu>0)all+=p.cpu;
            }
            printf("\nprocess peak CPU=%.2f%% sumCPU=%.2f%% GPU=%.2f%% Private WS=%.1f MiB\n",topcpu,all,topgpu,topmem);
        }
        fflush(stdout);
        if(i<6) Sleep(1000);
    }
    meter.close();
    return 0;
}
