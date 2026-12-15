#pragma once
#include "common.h"
#include "temperatures.h"
#include "graphics.h"

typedef LONG (WINAPI *SystemQuery)(ULONG,void*,ULONG,ULONG*);
struct CpuTicks { I64 idle,kernel,user,dpc,irq; ULONG interrupts; };
struct NativeName {USHORT length,maximum; wchar_t* data;};
// Prefix of SYSTEM_PROCESS_INFORMATION on Windows x64. All strings and offsets
// are range checked before use. PIDs are paired with their creation time.
struct NativeProc {
    ULONG next,threads;
    I64 privateWS;
    ULONG faults,peakThreads;
    U64 cycles,created,user,kernel;
    NativeName name;
    LONG priority;
    ULONG_PTR pid,parent;
    ULONG handles,session;
    ULONG_PTR key,peakVirtual,virtualSize;
    ULONG pageFaults;
    SIZE_T peakWS,ws;
};
static_assert(sizeof(CpuTicks)==48 && offsetof(NativeProc,ws)==144,"NT layout");

struct CpuFreq {
    PerfApi api;
    CounterStream refMHz, numerator,denominator;
    Buffer buf;
    U64 num[MAX_CORES+1],base[MAX_CORES+1];
    bool ready;
    void init(){
        const GUID set={0xb4fc721a,0x0378,0x476f,{0x89,0xba,0xa5,0xa7,0x9f,0x81,0x0b,0x36}};
        ready=api.init() && refMHz.begin(api,set,17) && numerator.begin(api,set,24) && denominator.begin(api,set,25);
    }
    void close(){refMHz.release(api);numerator.release(api);denominator.release(api);buf.clear();}
    bool values(CounterStream& q,U64 *arr){
        return q.read(api,buf,[&](const wchar_t* name,U64 v,I64,I64){
            if(!wcscmp(name,L"_Total"))arr[MAX_CORES]=v;
            else if(name[0]==L'0' && name[1]==L',' && name[2]>=L'0' && name[2]<=L'9'){
                unsigned i=wcstoul(name+2,nullptr,10);
                if(i<MAX_CORES)arr[i]=v;
            }
        });
    }
    // Weighted estimate over the sampling interval. A parked core may have no
    // reference cycles; no nominal or fictitious current speed is substituted.
    void read(Status& s){
        s.ghz=-1;
        for(int i=0;i<s.cores;i++)s.coreGHz[i]=-1;
        if(!ready)return;
        U64 hz[MAX_CORES+1]={},a[MAX_CORES+1]={},b[MAX_CORES+1]={};
        if(!values(refMHz,hz)||!values(numerator,a)||!values(denominator,b))return;
        double sum[MAX_CORES]={},weight[MAX_CORES]={};
        for(int i=0;i<=MAX_CORES;i++){
            if(num[i] && a[i]>=num[i] && hz[i]>0 && hz[i]<15000 && b[i]){
                DWORD denom=(DWORD)(b[i]-base[i]); // 32-bit base counter wraps
                if(denom>0){
                    double speed=(double)(a[i]-num[i])/(double)denom * hz[i]/100000.;
                    if(speed>.05 && speed<10.){
                        if(i==MAX_CORES)s.ghz=(float)speed;
                        else for(int k=0;k<s.cores;k++)if(s.core[k].mask&(1ull<<i)){
                            sum[k]+=speed*denom; weight[k]+=denom;break;
                        }
                    }
                }
            }
            num[i]=a[i];base[i]=b[i];
        }
        for(int k=0;k<s.cores;k++)if(weight[k]>0)s.coreGHz[k]=(float)(sum[k]/weight[k]);
    }
};
struct CpuMeter {
    CpuTicks last[MAX_CORES];
    int n,logical;
    CoreInfo cores[MAX_CORES];
    wchar_t name[128];
    bool started;
    U64 lastTotal,lastIdle;
    CpuFreq frequency;
    void init(){
        DWORD size=sizeof(name);
        if(RegGetValueW(HKEY_LOCAL_MACHINE,L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0",
           L"ProcessorNameString",RRF_RT_REG_SZ,nullptr,name,&size))strcopy(name,L"CPU");
        const wchar_t* marks[]={L"(R)",L"(TM)"};
        for(auto mark : marks){
            wchar_t *p=wcsstr(name,mark); if(p){wchar_t* e=p+wcslen(mark); memmove(p,e,(wcslen(e)+1)*2);}
        }
        SYSTEM_INFO si;GetNativeSystemInfo(&si); logical=(int)mn(64ul,si.dwNumberOfProcessors);
        BYTE data[16384]; DWORD len=sizeof(data);
        if(GetLogicalProcessorInformationEx(RelationProcessorCore,(PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX)data,&len)){
            for(DWORD pos=0;pos<len && n<MAX_CORES;){
                auto* e=(PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX)(data+pos);
                if(e->Size==0 || e->Size>len-pos)break;
                if(e->Relationship==RelationProcessorCore && e->Processor.GroupCount && e->Processor.GroupMask[0].Group==0){
                    CoreInfo& c=cores[n++];c.mask=e->Processor.GroupMask[0].Mask;
                    c.efficiency=e->Processor.EfficiencyClass;
                }
                pos+=e->Size;
            }
        }
        if(!n){n=logical;for(int i=0;i<n;i++)cores[i].mask=1ull<<i;}
        BYTE minEff=255,maxEff=0;
        for(int i=0;i<n;i++){minEff=mn(minEff,cores[i].efficiency);maxEff=mx(maxEff,cores[i].efficiency);}
        for(int i=0;i<n;i++){
            if(minEff!=maxEff)swprintf(cores[i].label,24,L"%lc 核 %02d",cores[i].efficiency==maxEff?L'P':L'E',i);
            else swprintf(cores[i].label,24,L"核心 %02d",i);
        }
        frequency.init();
    }
    double sample(Status& s,SystemQuery query,bool wantSpeed){
        strcopy(s.cpuName,name);s.logical=logical;s.cores=n;
        memcpy(s.core,cores,n*sizeof(CoreInfo));
        s.cpu=-1;s.ghz=-1;
        for(int i=0;i<n;i++)s.coreLoad[i]=s.coreGHz[i]=-1;
        FILETIME ft[3]={};double capacity=0;
        if(GetSystemTimes(&ft[0],&ft[1],&ft[2])){
            U64 total=fileTicks(ft[1])+fileTicks(ft[2]),idle=fileTicks(ft[0]);
            if(lastTotal && total>lastTotal && idle>=lastIdle){
                capacity=(double)(total-lastTotal);
                s.cpu=percent(capacity-(idle-lastIdle),capacity);
            }
            lastTotal=total;lastIdle=idle;
        }
        CpuTicks tick[MAX_CORES]; ULONG len=0;
        if(query && query(8,tick,sizeof(tick),&len)>=0){
            int count=mn<int>(logical,len/sizeof(CpuTicks));
            if(started)for(int k=0;k<n;k++){
                double elapsed=0,busy=0;
                for(int j=0;j<count;j++)if(cores[k].mask&(1ull<<j)){
                    I64 dt=tick[j].kernel-last[j].kernel+tick[j].user-last[j].user;
                    I64 di=tick[j].idle-last[j].idle;
                    if(dt>0 && di>=0){ elapsed+=dt;busy+=dt-di; }
                }
                s.coreLoad[k]=percent(busy,elapsed);
            }
            memcpy(last,tick,count*sizeof(CpuTicks));started=true;
        }else started=false;
        if(wantSpeed)frequency.read(s);
        return capacity;
    }
};
struct PrevProc { DWORD pid,frame; U64 birth,time; };
struct Processes {
    Buffer buffer;
    PrevProc previous[8192];
    DWORD frame;
    PrevProc* slot(DWORD pid){
        DWORD hash=(pid*2654435761u)>>19;
        PrevProc* stale=nullptr;
        for(int j=0;j<128;j++){
            PrevProc* p=previous+((hash+j)&8191);
            if(!p->frame)return stale?stale:p;
            if(p->pid==pid)return p;
            if(p->frame+1<frame&&!stale)stale=p;
        }
        return stale;
    }
    void skip(){if(buffer.data){buffer.clear();++frame;}}
    void read(Sample& dest,SystemQuery query,double capacity){
        ++frame;
        if(!query || !buffer.size(512*1024))return;
        ULONG len=0;
        for(int attempt=0;;attempt++){
            LONG rc=query(5,buffer.data,buffer.cap,&len);
            if(rc>=0)break;
            if(attempt>=3||(ULONG)rc!=0xc0000004u || len>32*1024*1024 ||
               !buffer.size(mx(len+131072,buffer.cap+262144)))return;
        }
        if(!len || len>buffer.cap)return;
        auto& s=dest.s;
        BYTE* end=buffer.data+len;
        for(BYTE* pos=buffer.data;size_t(end-pos)>=sizeof(NativeProc);){
            auto* info=(NativeProc*)pos;
            if(info->pid && info->pid<=0xffffffffu){
                if(s.procs==MAX_PROC){s.procTruncated=true;break;}
                auto& row=dest.proc[s.procs++];
                row.pid=(DWORD)info->pid;row.start=info->created;row.cpu=row.gpu=-1;
                row.memory=info->privateWS>=0?(U64)info->privateWS:0;
                s.threads+=info->threads;s.handles+=info->handles;
                U64 t=info->kernel+info->user;
                if(auto* p=slot(row.pid)){
                    if(p->frame+1==frame && p->pid==row.pid && p->birth==row.start && t>=p->time)
                        row.cpu=percent((double)(t-p->time),capacity);
                    *p={row.pid,frame,row.start,t};
                }
                size_t begin=(size_t)info->name.data, limit=(size_t)end;
                if(info->name.length && begin>=(size_t)buffer.data && begin<limit && info->name.length<=limit-begin){
                    unsigned chars=mn<unsigned>(87,info->name.length/2);
                    memcpy(row.name,info->name.data,chars*2);
                    row.name[chars]=0;
                }else strcopy(row.name,row.pid==4?L"System":L"系统进程");
            }
            if(!info->next)break;
            if(info->next<sizeof(*info)||info->next>size_t(end-pos))return;
            pos+=info->next;
        }
        s.procOK=s.procs>0;
    }
};
struct Collector {
    CpuMeter cpu;
    Processes proc;
    GpuDriver driver;
    GpuCounters counters;
    AsusCpuThermometer therm;
    SystemQuery query;
    U64 lastOwn,installed;
    void init(){
        query=(SystemQuery)GetProcAddress(GetModuleHandleW(L"ntdll.dll"),"NtQuerySystemInformation");
        cpu.init();driver.init();
        U64 kb=0;
        if(GetPhysicallyInstalledSystemMemory(&kb))installed=kb*1024;
    }
    void reset(){
        cpu.started=false; cpu.lastTotal=0; lastOwn=0;
        memset(cpu.frequency.num,0,sizeof(cpu.frequency.num));
        counters.stamp=0;
        ++proc.frame;
    }
    void read(Sample& dest,bool details,int gpuChoice,DWORD watchPid=0){
        Status& s=dest.s;s={};
        s.watchPid=watchPid;
        s.tick=GetTickCount64();GetLocalTime(&s.local);
        double capacity=cpu.sample(s,query,details);
        MEMORYSTATUSEX m={};m.dwLength=sizeof(m);
        s.ram=-1;s.installed=installed;
        if(GlobalMemoryStatusEx(&m)){
            s.available=m.ullAvailPhys;s.total=m.ullTotalPhys;
            s.ram=percent((double)(s.total-s.available),(double)s.total);
        }
        if(details)proc.read(dest,query,capacity);else proc.skip();
        sampleThermals(therm,s);
        driver.sample(s,gpuChoice); counters.sample(dest,details);
        PROCESS_MEMORY_COUNTERS pm={};
        if(GetProcessMemoryInfo(GetCurrentProcess(),&pm,sizeof(pm)))s.ownRam=(float)(pm.WorkingSetSize/MiB);
        FILETIME f[4]={};s.ownCpu=-1;
        if(GetProcessTimes(GetCurrentProcess(),f,f+1,f+2,f+3)){
            U64 own=fileTicks(f[2])+fileTicks(f[3]);
            if(lastOwn && own>=lastOwn)s.ownCpu=percent((double)(own-lastOwn),capacity);
            lastOwn=own;
        }
    }
    void close(){
        proc.skip();driver.release();counters.release();therm.close();cpu.frequency.close();
    }
};
