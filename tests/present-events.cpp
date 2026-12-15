#include "../present_trace.h"
static PresentEvents decoder;
static FrameSeries series;
static int passed;
#define CHECK(c) do{ if(!(c)){printf("FAIL %s at %d\n",#c,__LINE__);return 1;} passed++; }while(0)

// Provider payloads from the Windows DXGI, D3D9 and DxgKrnl manifests. This
// test requires neither tracing rights nor a vendor SDK or an active game.
static void event(const GUID& source,USHORT id,U64 ts,DWORD pid=27,DWORD thread=5,
                  U64 chain=700, DWORD flags=0,bool wow=false,unsigned clip=48){
    EVENT_RECORD r={};auto& h=r.EventHeader;
    h.ProviderId=source;h.ProcessId=pid;h.ThreadId=thread;
    h.Flags=wow?EVENT_HEADER_FLAG_32_BIT_HEADER:EVENT_HEADER_FLAG_64_BIT_HEADER;
    h.TimeStamp.QuadPart=ts;h.EventDescriptor.Id=id;
    BYTE bytes[48]={};unsigned size=wow?4:8;
    if(id==184){
        h.EventDescriptor.Version=1;
        memcpy(bytes+4,&chain,size);memcpy(bytes+16+size,&flags,4);
    }else if(id==43||id==56||id==2)memcpy(bytes,&flags,4);
    else{memcpy(bytes,&chain,size);memcpy(bytes+size,&flags,4);}
    r.UserData=bytes;r.UserDataLength=(USHORT)clip;
    decoder.consume(r);
}
int main(){
    const auto dx=decoder.dxgi,d9=decoder.d3d9,kr=decoder.dxg;
    decoder.pid=27;decoder.freq=series.freq=1000000;
    event(dx,42,100000,19);event(dx,43,100060,19);
    event(dx,42,100000,27,6,100,1);event(dx,43,100070,27,6);
    event(dx,42,100100);event(dx,43,100180,27,5,100,0x087a0001);
    event(dx,42,100200,27,5,100,0,false,5);event(dx,43,100210);
    event(dx,42,100300);event(dx,43,100400,27,5,700,0x887a0005);
    event(kr,184,100300,27,1,100,1);
    CHECK(!decoder.queue.count);
    for(unsigned i=0;i<121;i++){
        U64 t=1000000+i*10000;
        event(kr,184,t,27,1,70);
        event(dx,42,t);event(dx,42,t+1,27,8,9999);
        event(dx,43,t+100);
        event(kr,184,t+200,27,1,70);
    }
    CHECK(decoder.queue.count==121);
    decoder.flush(series,2300000);decoder.flush(series,2500000);
    auto f=series.view(2500000);
    CHECK(f.state==FR_READY&&f.fps==100&&f.ms==10&&f.low==100);
    CHECK(series.currentChain==700&&series.n==120);
    event(kr,184,3400000,27,7,80);
    event(kr,184,3420000,27,7,80);
    event(kr,184,3440000,27,7,80);
    decoder.flush(series,3500000);decoder.flush(series,3700000);
    CHECK(series.view(3700000).fps==50&&series.n==2&&series.currentChain==80);
    for(unsigned i=0;i<110;i++){
        U64 t=4000000+i*5000;
        event(d9,1,t,27,11,801,0,true);event(d9,2,t+30,27,11,801,0,true);
    }
    decoder.flush(series,4700000);decoder.flush(series,4900000);
    CHECK(series.currentChain==801&&series.view(4900000).fps==200);
    event(dx,55,5200000,27,21,7);event(dx,56,5200050,27,22,7);
    CHECK(!decoder.queue.count);
    event(dx,56,5200050,27,21,7);
    CHECK(decoder.queue.count==1&&decoder.queue.items[0].chain==7);
    CHECK(series.view(7600000).state==FR_WAIT);
    printf("Passed %d Windows event tests\n",passed);
}
