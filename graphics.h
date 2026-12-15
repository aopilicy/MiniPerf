#pragma once
#include "common.h"

// x64 WDDM adapter interface. No DXGI device is created. The headers below
// intentionally describe only the input/output records used by this program.
struct Adapter { UINT handle; LUID id; ULONG sources; BOOL precise; };
struct EnumList { ULONG count; Adapter* entries; };
struct AdapterQuery { UINT handle,type; void* data; UINT size; };
struct PerfInfo {
    UINT physical;
    U64 memoryHz,maxHz,ocHz,bandwidth,pcie;
    ULONG fan,power,temperature;
    BYTE overrideState;
};
struct GpuDriver {
    LONG (WINAPI *list)(EnumList*);
    LONG (WINAPI *ask)(AdapterQuery*);
    LONG (WINAPI *close)(UINT*);
    UINT handles[MAX_GPU];
    GpuData cards[MAX_GPU];
    int count;
    U64 nextScan;
    void init(){
        HMODULE mod=GetModuleHandleW(L"gdi32.dll");
        if(!mod)mod=LoadLibraryExW(L"gdi32.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
        if(!mod)return;
        list=(decltype(list))GetProcAddress(mod,"D3DKMTEnumAdapters2");
        ask=(decltype(ask))GetProcAddress(mod,"D3DKMTQueryAdapterInfo");
        close=(decltype(close))GetProcAddress(mod,"D3DKMTCloseAdapter");
    }
    void release(){
        for(int i=0;i<count;i++)close(handles+i);
        count=0;
    }
    template<class T> bool get(UINT handle,UINT type,T& data){
        AdapterQuery q={handle,type,&data,sizeof(T)};
        return ask(&q)>=0;
    }
    void scan(){
        release();
        nextScan=GetTickCount64()+30000;
        if(!list || !ask || !close)return;
        Adapter a[32]={};
        EnumList l={32,a};
        if(list(&l)<0)return;
        for(ULONG k=0;k<mn(l.count,32ul);k++){
            UINT h=a[k].handle,flags=0;
            wchar_t desc[4096]={};
            U64 size[3]={};
            get(h,15,flags);
            if((flags&4u) || count>=MAX_GPU ||
               (!get(h,65,desc) && !get(h,66,desc)) || !desc[0]){
                close(&h);continue;
            }
            desc[4095]=0;
            if(wcsstr(desc,L"Microsoft Basic")||wcsstr(desc,L"Remote Display")){close(&h);continue;}
            get(h,3,size);
            GpuData& g=cards[count]; g={};
            g.luid=a[k].id;g.dedicated=size[0];strcopy(g.name,desc);
            g.temp=g.load=-1;
            handles[count++]=h;
        }
    }
    void sample(Status& s,int preferred){
        if(GetTickCount64()>=nextScan)scan();
        s.gpus=count; s.gpuIndex=0;
        for(int i=0;i<count;i++){
            s.gpu[i]=cards[i];
            if(cards[i].dedicated>cards[s.gpuIndex].dedicated)s.gpuIndex=i;
        }
        if(preferred>=0 && preferred<count)s.gpuIndex=preferred;
        // Avoid waking a second GPU just for its temperature.
        if(count){
            PerfInfo v={};
            if(get(handles[s.gpuIndex],62,v) && validTemp(v.temperature*.1))
                s.gpu[s.gpuIndex].temp=v.temperature*.1f;
        }
    }
};
static_assert(sizeof(Adapter)==20 && sizeof(PerfInfo)==64,"WDDM structure mismatch");

// Minimal SDK Perflib v2 consumer records. The names avoid collisions with
// headers supplied by different MinGW versions. IDs are independent of locale.
struct PerfRequest {
    GUID guid; DWORD status,size,counter,instance,index,reserved;
    wchar_t filter[4];
};
struct DataHeader {DWORD size,num; I64 stamp,time100ns,freq; SYSTEMTIME time;};
struct CounterHeader {DWORD status,type,size,reserved;};
struct Multi {DWORD size,num;};
struct Instance {DWORD size,id;};
struct CounterValue {DWORD bytes,size;};
static_assert(sizeof(PerfRequest)==48 && sizeof(DataHeader)==48,"Perflib structure mismatch");
struct PerfApi {
    ULONG (WINAPI *open)(LPCWSTR,HANDLE*);
    ULONG (WINAPI *add)(HANDLE,PerfRequest*,DWORD);
    ULONG (WINAPI *query)(HANDLE,DataHeader*,DWORD,DWORD*);
    ULONG (WINAPI *close)(HANDLE);
    bool init(){
        HMODULE dll=GetModuleHandleW(L"advapi32.dll");
        open=(decltype(open))GetProcAddress(dll,"PerfOpenQueryHandle");
        add=(decltype(add))GetProcAddress(dll,"PerfAddCounters");
        query=(decltype(query))GetProcAddress(dll,"PerfQueryCounterData");
        close=(decltype(close))GetProcAddress(dll,"PerfCloseQueryHandle");
        return open && add && query && close;
    }
};
struct CounterStream {
    HANDLE handle;
    void release(PerfApi& api){if(handle)api.close(handle); handle=nullptr;}
    bool begin(PerfApi& api,GUID type,DWORD id){
        PerfRequest q={type,0,sizeof(PerfRequest),id,0xffffffffu,0,0,L"*"};
        if(api.open(nullptr,&handle)) return false;
        if(api.add(handle,&q,sizeof(q))||q.status){release(api);return false;}
        return true;
    }
    template<typename Visitor> bool read(PerfApi& api,Buffer& buf,Visitor visit){
        if(!handle)return false;
        if(!buf.size(128*1024))return false;
        DWORD size=0,rc=api.query(handle,(DataHeader*)buf.data,buf.cap,&size);
        if(rc==ERROR_NOT_ENOUGH_MEMORY||rc==ERROR_MORE_DATA||rc==ERROR_INSUFFICIENT_BUFFER){
            if(!size||!buf.size(size+32768))return false;
            rc=api.query(handle,(DataHeader*)buf.data,buf.cap,&size);
        }
        if(rc || size>buf.cap || size<sizeof(DataHeader)+sizeof(CounterHeader)+sizeof(Multi))return false;
        const auto* d=(DataHeader*)buf.data;
        if(d->num!=1 || d->size>size || d->size<sizeof(*d)+24)return false;
        const auto* c=(const CounterHeader*)(d+1);
        if(c->status||c->type!=4||c->size<24||c->size>d->size-sizeof(*d))return false;
        const auto* m=(const Multi*)(c+1);
        if(m->size>c->size-sizeof(*c) || m->size<8)return false;
        const BYTE *p=(const BYTE*)(m+1), *end=(const BYTE*)m+m->size;
        for(DWORD i=0;i<m->num;i++){
            if(end-p<16)return false;
            const auto* item=(const Instance*)p;
            if(item->size<16 || (item->size&7) || item->size>size_t(end-p))return false;
            const wchar_t* name=(const wchar_t*)(item+1);
            if(!wmemchr(name,0,(item->size-8)/2)) return false;
            p+=item->size;
            if(end-p<16)return false;
            const auto* val=(const CounterValue*)p;
            if((val->bytes!=8 && val->bytes!=4) || val->size<16 || (val->size&7) || val->size>size_t(end-p))return false;
            U64 v=0; memcpy(&v,val+1,val->bytes);
            visit(name,v,d->stamp,d->freq);
            p+=val->size;
        }
        return true;
    }
};
static bool parseLuid(const wchar_t* name,LUID& id,const wchar_t*& tail){
    if(wcsncmp(name,L"luid_0x",7))return false;
    wchar_t *e=nullptr;
    id.HighPart=(LONG)wcstoul(name+7,&e,16);
    if(!e || wcsncmp(e,L"_0x",3))return false;
    id.LowPart=wcstoul(e+3,&e,16);
    if(!e || wcsncmp(e,L"_phys_0",7))return false;
    tail=e+7;return true;
}
struct EngineTime {DWORD pid,frame; unsigned engine; U64 running;};
struct GpuCounters {
    PerfApi api;
    CounterStream load,dedicated,shared;
    Buffer temp;
    EngineTime previous[8192];
    DWORD frame;
    I64 stamp;
    LUID last;
    DWORD watched;
    U64 last3D;
    bool ready;
    U64 nextTry;
    void init(){
        const GUID engine={0x978c167d,0x4764,0x4d9c,{0x98,0x24,0x14,0x74,0x73,0x51,0xdc,0x81}};
        const GUID memory={0xbe2139c7,0xab81,0x424d,{0xb1,0x07,0xd8,0x7f,0x7c,0x93,0x22,0xac}};
        nextTry=GetTickCount64()+30000;
        if(!api.init())return;
        load.begin(api,engine,1);
        dedicated.begin(api,memory,2);
        shared.begin(api,memory,3);
        ready=load.handle || dedicated.handle || shared.handle;
    }
    void release(){
        load.release(api);dedicated.release(api);shared.release(api);
        temp.clear();ready=false;stamp=0;
    }
    EngineTime* track(DWORD pid,unsigned engine) {
        DWORD h=((pid*2654435761u)^(engine*2246822519u))>>19;
        EngineTime* stale=nullptr;
        for(int i=0;i<128;i++){
            auto& slot=previous[(h+i)&8191];
            if(!slot.frame) return stale?stale:&slot;
            if(slot.pid==pid && slot.engine==engine)return &slot;
            if(slot.frame+1<frame && !stale)stale=&slot;
        }
        return stale;
    }
    void sample(Sample& snap,bool details) {
        Status& s=snap.s;
        GpuData* gpu=selected(s);
        if(!gpu)return;
        if(!ready && GetTickCount64()>=nextTry)init();
        if(!ready)return;
        if(!equalLuid(last,gpu->luid)){stamp=0;last=gpu->luid;}
        ++frame;
        double sums[256]={}; I64 next=0;
        U64 active3D=0;
        bool valid=false,found=false;
        bool ok=load.read(api,temp,[&](const wchar_t* name,U64 v,I64 now,I64 freq){
            next=now;
            if(wcsncmp(name,L"pid_",4))return;
            wchar_t* e=nullptr;DWORD pid=wcstoul(name+4,&e,10);
            if(!e || *e!=L'_')return;
            // Notice activity across *all* adapters, even if the user chose
            // to show another card's temperature. This is only a signal to
            // try a frame reader, never a substitute for a present event.
            if(s.watchPid&&pid==s.watchPid&&wcsstr(e,L"_engtype_3D"))active3D+=v;
            LUID id;const wchar_t *tail;
            if(!parseLuid(e+1,id,tail)||!equalLuid(id,gpu->luid)||wcsncmp(tail,L"_eng_",5))return;
            unsigned unit=wcstoul(tail+5,nullptr,10);
            if(unit>=256)return;
            found=true;
            auto* p=track(pid,unit);
            if(!p)return;
            if(stamp>0 && now>stamp && freq>0 && p->frame+1==frame && p->pid==pid && p->engine==unit){
                valid=true;
                // Deltas are unsigned because some WDDM counters have a negative origin.
                double part=(v-p->running)*((double)freq/100000.)/(double)(now-stamp);
                if(part>0 && part<130.){
                    part=mn(100.,part);
                    sums[unit]+=part;
                    if(!details&&wcsstr(tail,L"_engtype_3D"))s.rendering.add(pid,(float)part);
                    if(details)for(int k=0;k<s.procs;k++)if(snap.proc[k].pid==pid){
                        snap.proc[k].gpu=mx(snap.proc[k].gpu,(float)part);
                        break;
                    }
                }
            }
            *p={pid,frame,unit,v};
        });
        s.watchActive=ok&&s.watchPid&&s.watchPid==watched&&active3D&&active3D!=last3D;
        watched=ok?s.watchPid:0;last3D=active3D;
        if(ok&&found&&valid){
            gpu->load=0;
            for(double t:sums)gpu->load=mx(gpu->load,(float)mn(100.,t));
            if(details)for(int i=0;i<s.procs;i++) snap.proc[i].gpu=mx(snap.proc[i].gpu,0.f);
        }
        stamp=ok?next:0;
        if(!ok && GetTickCount64()>nextTry) {release();nextTry=0;return;}
        for(int k=0;k<(details?2:1);k++){
            (k?shared:dedicated).read(api,temp,[&](const wchar_t* name,U64 v,I64,I64){
                LUID id;const wchar_t *tail;
                if(!parseLuid(name,id,tail)||!equalLuid(id,gpu->luid))return;
                if(k){gpu->shared=v;gpu->haveShared=true;}
                else{gpu->used=v;gpu->haveUsed=true;}
            });
        }
    }
};
