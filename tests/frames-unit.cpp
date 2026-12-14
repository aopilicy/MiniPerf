#include "../frame_pipe.h"
#include "../light_fps.h"
static FramePipe p;
static FrameSeries s;
static int passed;
#define CHECK(c) do{ if(!(c)){printf("FAIL %s at %d\n",#c,__LINE__);return 1;} passed++; }while(0)
int main(){
    char buf[1024]={};
    auto put=[](const char* q){p.feed(q,(DWORD)strlen(q),42);};
    put("ProcessId,SwapChainAddress,QpcTime,MsBetweenPresents,MsBetweenDisplayChange,MsPCLatency\r\n");
    put("43,0x1,89000,16.5,0,0\r\n");CHECK(!p.count);
    put("42,0x00AbC,90000,16.");CHECK(!p.count);put("250,0,0\r\n");
    CHECK(p.count==1&&p.items[0].chain==0xABC&&p.items[0].ms==16.25);
    put("42,0xabc,90000,16.250,0,0\r\n42,0xabc,89000,16.0,0,0\n");CHECK(p.count==1);
    put("42,0x0,93000,1844674407370951.000,0,0\n42,0x0,93000,NaN,0,0\n");
    put("42,0x0,93000,0,0,0\n42,0x0,93000,0.00001,0,0\n42,0x0,93000,-1.000,0,0\n");
    CHECK(p.count==1);
    memset(buf,'1',sizeof(buf));buf[sizeof(buf)-1]='\n';p.feed(buf,sizeof(buf),42);CHECK(p.count==1);
    p.reset();s.clear();s.freq=1000000;
    for(unsigned i=0;i<360;i++){
        sprintf(buf,"42,0x1,%u,%.3f,1,0\n",10000000u+i*10000u,10.);put(buf);
        if(i%4==0){sprintf(buf,"42,0x2,%u,40.000,1,0\n",10000000u+i*10000u);put(buf);}
    }
    CHECK(p.count==450);
    s.ingest(p.items,p.count,42,15000000);auto v=s.view(15000000);
    CHECK(s.currentChain==1&&s.n==360&&v.n==96);
    CHECK(v.state==FR_READY&&v.fps==100&&v.ms==10&&v.low==100);
    s.ingest(p.items,p.count,42,16000000);CHECK(s.n==360);
    v=s.view(16900000);CHECK(v.state==FR_READY&&v.low==100);
    v=s.view(18000000);CHECK(v.state==FR_WAIT&&v.fps==0&&v.low==0&&!v.n);
    s.clear();p.reset();U64 t=17000000;
    for(int i=0;i<200;i++){
        float dt=(i%100)==0?50.f:10.f;t+=(U64)(dt*1000);
        sprintf(buf,"42,0x0,%llu,%.3f,0,0\n",t,dt);put(buf);
    }
    s.ingest(p.items,p.count,42,t+1100000);
    v=s.view(t+1100000);CHECK(v.low==20);CHECK(v.fps>94&&v.fps<99);
    FrameMetric a={};a.time=t+3000000;a.pid=42;a.ms=25;a.chain=3;
    s.ingest(&a,1,42,a.time+10000);v=s.view(a.time+10000);
    CHECK(v.state==FR_READY&&v.fps==40&&v.low==0&&s.currentChain==3);
    s.clear();a.chain=2;a.ms=1;
    for(int i=0;i<60000;i++){
        a.time+=1000;s.accept(a);
    }
    CHECK(s.n==30001);s.lastArrival=a.time;v=s.view(a.time);CHECK(v.fps==1000&&v.low==1000);
    lightFPS.reset();lightFPS.freq=1000000;
    for(int i=0;i<220;i++)lightFPS.append(500000+i*250000,250000,30);
    v=lightFPS.v;CHECK(v.fps==120&&v.average==120&&v.low==0&&v.n==96);
    lightFPS.append(60000000,250000,0);CHECK(lightFPS.v.state==FR_WAIT&&lightFPS.v.fps==0);
    printf("Passed %d frame tests\n",passed);
}
