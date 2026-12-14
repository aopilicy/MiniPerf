#include "../collector.h"
#include "../history.h"
#include <stdio.h>
static Sample packet;
static Collector worker;
static History logBook;
static int passed;
#define CHECK(c) do{if(!(c)){fprintf(stderr,"FAIL %s at %d\n",#c,__LINE__);return 1;}else passed++;}while(0)
int main(){
    CoreSensors d={};
    CtShared c={};
    c.nCore=24; c.nCPU=1;
    for(int i=0;i<24;i++)c.degrees[i]=45.f+i;
    CHECK(parseCoreTemp(c,d));CHECK(d.source==TEMP_CORETEMP && d.count==24);
    CHECK(d.hottest==23 && d.high==68);
    d={};c.fahrenheit=1;c.nCore=1;c.degrees[0]=158;
    CHECK(parseCoreTemp(c,d));CHECK(d.value[0]==70.f);
    d={};c.delta=1;c.fahrenheit=0;c.tj[0]=105;c.degrees[0]=23;
    CHECK(parseCoreTemp(c,d));CHECK(d.high==82);
    d={};c.nCore=0;CHECK(!parseCoreTemp(c,d));c.nCore=0xf0000000;CHECK(!parseCoreTemp(c,d));
    d={};c.nCore=1;c.degrees[0]=NAN;CHECK(!parseCoreTemp(c,d));
    BYTE sm[8192]={};HwiHeader* h=(HwiHeader*)sm;
    h->signature=0x48576953;h->version=2;h->revision=2;
    FILETIME now;GetSystemTimeAsFileTime(&now);h->polledAt=fileTicks(now)/10000000-11644473600ull;
    h->sOff=64;h->sStride=sizeof(HwiGroup);h->sCount=1;
    h->rOff=h->sOff+h->sStride;h->rStride=328;h->rCount=5;
    auto g=(HwiGroup*)(sm+h->sOff);strcpy(g->original,"CPU [#0]: Intel Core Ultra: DTS");
    const char* labels[]={"P-core 0","E-core 2","CPU Package","Core 1 Distance to TjMAX","Core Temperatures"};
    double vals[]={61,64,71,39,90};
    for(int i=0;i<5;i++){
       auto v=(HwiValue*)(sm+h->rOff+i*h->rStride);
       v->kind=1;v->group=0;strcpy(v->original,labels[i]);strcpy(v->units,"C");v->now=vals[i];
    }
    d={};d.package=-1;
    CHECK(parseHwinfo(sm,sizeof(sm),d));
    CHECK(d.source==TEMP_HWI&&d.package==71.f&&d.count==2&&d.high==64.f);
    d={};h->polledAt-=100;CHECK(!parseHwinfo(sm,sizeof(sm),d));h->polledAt+=100;
    CHECK(!parseHwinfo(sm,364,d));h->rStride=0;CHECK(!parseHwinfo(sm,sizeof(sm),d));
    h->rStride=328;h->rCount=0xffffffff;CHECK(!parseHwinfo(sm,sizeof(sm),d));
    h->rCount=5;h->sOff=0xfffffffc;CHECK(!parseHwinfo(sm,sizeof(sm),d));
    CHECK(!validTemp(0));CHECK(!validTemp(NAN));CHECK(!validTemp(5000));CHECK(validTemp(65));
    const wchar_t *tail;LUID id;
    CHECK(parseLuid(L"luid_0x00000000_0x00013667_phys_0_eng_0",id,tail));
    CHECK(id.LowPart==0x13667 && !wcscmp(tail,L"_eng_0"));
    CHECK(!parseLuid(L"wrong",id,tail));
    CHECK(percent(1,2)==50 && percent(-1,0)==-1 && percent(100,90)==100);
    for(int i=0;i<6000;i++){
        packet.s.tick=(i+1)*1000ull;packet.s.temp=65;packet.s.cpu=8;
        packet.s.gpus=1;packet.s.gpu[0].luid.LowPart=1;packet.s.gpu[0].temp=56;
        logBook.push(packet,1);
    }
    CHECK(logBook.n==61);CHECK(logBook.span()==60);
    CHECK(logBook.get(60,0,false)==65.f && logBook.get(0,0,true)==8.f);
    CHECK(logBook.nearest(1.f)==60 && logBook.nearest(.5f)==30);
    packet.s.tick+=1000;packet.s.gpu[0].luid.LowPart=2;
    logBook.push(packet,1);CHECK(logBook.get(59,1,false)==-1.f);
    packet.s.tick+=300000;logBook.push(packet,1);CHECK(logBook.n==1);
    puts("Fixture checks completed");
    worker.init();worker.read(packet,true,-1);Sleep(1150);worker.read(packet,true,-1);
    auto& s=packet.s;
    CHECK(s.cores==24&&s.logical==24);
    CHECK(s.cpu>=0&&s.cpu<=100);CHECK(s.ram>0&&s.ram<100);
    CHECK(s.procOK&&s.procs>100);CHECK(s.tempSource==TEMP_ATK && validTemp(s.temp));
    CHECK(s.ghz>.1f&&s.ghz<6.0f);CHECK(s.gpus==2);
    auto gpu=selected(s);
    CHECK(gpu&&gpu->temp>1 && gpu->load>=0&&gpu->load<=100&&gpu->haveUsed&&gpu->used<=gpu->dedicated);
    double coreSum=0;for(int k=0;k<24;k++){CHECK(s.coreLoad[k]>=0&&s.coreLoad[k]<=100);coreSum+=s.coreLoad[k];}
    printf("CPU %.1f%%, mean of 24 cores %.1f%%, GPU %.1f C RAM %.2f%%\n",s.cpu,coreSum/24,gpu->temp,s.ram);
    CHECK(fabs(s.cpu-coreSum/24)<3.);
    worker.read(packet,false,-1);
    CHECK(!packet.s.procOK&&packet.s.procs==0&&worker.proc.buffer.data==nullptr);
    worker.close();
    printf("%d checks passed\n",passed);
    return 0;
}
