#include "../frame_pipe.h"
#include "../light_fps.h"
#include "../frame_mode.h"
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
    CHECK(p.count==1&&p.items[0].chain==0xABC&&p.items[0].time==90000);
    put("42,0xabc,90000,16.250,0,0\r\n42,0xabc,89000,16.0,0,0\n");
    CHECK(p.count==2&&p.items[0].time==89000&&p.items[1].time==90000);
    put("42,0x0,93000,1844674407370951.000,0,0\n42,0x0,94000,NaN,0,0\n");
    put("42,0x0,93000,0,0,0\n42,0x0,93000,0.00001,0,0\n42,0x0,95000,-1.000,0,0\n");
    CHECK(p.count==3);
    memset(buf,'1',sizeof(buf));buf[sizeof(buf)-1]='\n';p.feed(buf,sizeof(buf),42);CHECK(p.count==3);
    p.reset();s.clear();s.freq=1000000;
    for(unsigned i=0;i<360;i++){
        sprintf(buf,"42,0x1,%u,%.3f,1,0\n",10000000u+i*10000u,10.);put(buf);
        if(i%4==0){sprintf(buf,"42,0x2,%u,40.000,1,0\n",10000000u+i*10000u);put(buf);}
    }
    CHECK(p.count==450);
    p.flush(s,42,14800000);p.flush(s,42,15000000);auto v=s.view(15000000);
    CHECK(s.currentChain==1&&s.n==359&&v.n==96);
    CHECK(v.state==FR_READY&&v.fps==100&&v.ms==10&&v.low==100);
    p.flush(s,42,16000000);CHECK(s.n==359);
    v=s.view(16900000);CHECK(v.state==FR_READY&&v.low==100);
    v=s.view(18000000);CHECK(v.state==FR_WAIT&&v.fps==0&&v.low==0&&!v.n);
    // The SDK repeats overlapping blocks and can emit a late row with an
    // unsigned-wrapped duration. Reordering its QPC restores the actual rate.
    p.reset();s.clear();s.freq=12000000;
    for(unsigned chunk=0;chunk<10;chunk++){
        unsigned start=chunk*30;
        for(int replay=0;replay<3;replay++)for(unsigned i=0;i<30;i++){
            unsigned j=start+((i%3==0)?i:i%3==1?i+1:i-1);
            sprintf(buf,"42,0x777,%u,%s,0,0\n",24000000u+j*100000u,i%3==2?"1844674407370947.0":"16.666");put(buf);
        }
        p.flush(s,42,30000000+start*100000);
    }
    p.flush(s,42,60000000);v=s.view(60000000);
    CHECK(s.n==299&&v.fps>119.99&&v.fps<120.01&&v.low>119.99&&v.low<120.01);
    p.reset();s.clear();s.freq=1000000;
    // Two records arrive in another poll. Identical replays are still ignored.
    put("42,1,500000,0,0,0\n42,1,520000,20,0,0\n");p.flush(s,42,570000);
    put("42,1,510000,1844674407370947.0,0,0\n42,1,520000,10,0,0\n");p.flush(s,42,770000);
    CHECK(s.n==2&&s.view(770000).fps==100);
    put("42,1,510000,10,0,0\n42,1,520000,10,0,0\n");CHECK(!p.count);
    put("42,1,9999999999999,10,0,0\n");p.flush(s,42,970000);CHECK(!p.count&&s.n==2);
    CHECK(s.view(3400000).state==FR_WAIT);
    s.clear();p.reset();U64 t=17000000;
    p.add(42,0,t);
    for(int i=0;i<200;i++){
        float dt=(i%100)==0?50.f:10.f;t+=(U64)(dt*1000);
        sprintf(buf,"42,0x0,%llu,%.3f,0,0\n",t,dt);put(buf);
    }
    p.flush(s,42,t+900000);p.flush(s,42,t+1100000);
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
    FrameModeState mode={};
    mode.reset(FRAME_AUTO,100);
    CHECK(!mode.update(999,false,false,true));
    CHECK(mode.update(1000,false,false,true)&&mode.perFrame);
    CHECK(!mode.update(1100,true,true,true)&&mode.perFrame);
    CHECK(!mode.update(2099,false,true,true)&&mode.perFrame);
    CHECK(!mode.update(3100,true,true,true)&&mode.perFrame);
    CHECK(mode.update(4600,true,true,true)&&!mode.perFrame);
    CHECK(!mode.update(6500,false,true,false)&&!mode.perFrame);
    CHECK(mode.update(6501,false,true,true)&&mode.perFrame);
    mode.reset(FRAME_AUTO,6800);
    CHECK(!mode.update(8000,false,true,true)&&!mode.perFrame);
    CHECK(mode.update(8600,false,true,true)&&mode.perFrame);
    mode.reset(FRAME_LIGHT,0);CHECK(!mode.update(10000,false,false,true)&&!mode.perFrame);
    mode.reset(FRAME_DETAIL,0);CHECK(!mode.update(10000,true,true,true)&&mode.perFrame);
    mode.reset(FRAME_AUTO,10000);CHECK(!mode.perFrame&&!mode.recovered);
    CHECK(!mode.reconnect(30000,FR_WAIT,true));
    mode.reset(FRAME_DETAIL,20000);
    CHECK(!mode.reconnect(31000,FR_WAIT,true));
    CHECK(!mode.reconnect(32001,FR_WAIT,false));
    CHECK(!mode.reconnect(32001,FR_DENIED,true));
    CHECK(mode.reconnect(32002,FR_WAIT,true));
    CHECK(!mode.reconnect(40000,FR_WAIT,true));
    CHECK(mode.reconnect(63000,FR_WAIT,true));
    CHECK(!mode.reconnect(120000,FR_WAIT,true));
    CHECK(!mode.reconnect(125000,FR_READY,true));
    CHECK(mode.reconnect(140000,FR_WAIT,true));
    p.reset();p.since=70000000;p.add(42,77,69000000);CHECK(!p.count);
    p.add(42,77,70010000);CHECK(p.count==1);
    printf("Passed %d frame tests\n",passed);
}
