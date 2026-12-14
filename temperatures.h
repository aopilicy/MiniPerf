#pragma once
#include "common.h"

// Read-only access to existing telemetry. No driver, device writes or WMI polling.
struct AsusCpuThermometer {
    HANDLE device;
    U64 nextTry;
    void close() {
        if (device && device!=INVALID_HANDLE_VALUE) CloseHandle(device);
        device=nullptr;
    }
    float read() {
        U64 now=GetTickCount64();
        if(!device && now>=nextTry){
            device=CreateFileW(L"\\\\.\\ATKACPI",GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,
                               nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
            if(device==INVALID_HANDLE_VALUE){device=nullptr;nextTry=now+30000;}
        }
        if(!device) return -1.f;
        // ASUS WMI DSTS ("get device status"), CPU thermal sensor, no input value.
        DWORD request[]={0x53545344u,8,0x00120094u,0},answer[4]={},received=0;
        if(!DeviceIoControl(device,0x0022240cu,request,sizeof(request),answer,sizeof(answer),&received,nullptr)
           || received<sizeof(DWORD)){
            close();nextTry=now+4000;return -1.f;
        }
        int temp=(int)answer[0]-0x10000;
        return validTemp(temp)?(float)temp:-1.f;
    }
};

struct SharedView {
    HANDLE file;
    const BYTE* data;
    size_t bytes;
    bool open(const wchar_t *name,size_t limit=0){
        file=OpenFileMappingW(FILE_MAP_READ,FALSE,name);
        if(!file) return false;
        data=(const BYTE*)MapViewOfFile(file,FILE_MAP_READ,0,0,limit);
        if(!data){CloseHandle(file);file=nullptr;return false;}
        MEMORY_BASIC_INFORMATION m={};
        bytes=VirtualQuery(data,&m,sizeof(m))?m.RegionSize:0;
        if(limit) bytes=mn(bytes,limit);
        return true;
    }
    void close(){if(data)UnmapViewOfFile(data); if(file)CloseHandle(file);data=nullptr;file=nullptr;}
};
static void putTemp(CoreSensors& s,float value,const wchar_t *name) {
    if(!validTemp(value)||s.count>=MAX_CORES) return;
    int i=s.count++;
    s.value[i]=value; strcopy(s.label[i],name);
    if(value>s.high){s.high=value;s.hottest=i;}
}
// Public Core Temp shared-memory prefix, four-byte alignment.
struct CtShared {
    uint32_t load[256],tj[128],nCore,nCPU;
    float degrees[256],vid,speed,bus,mult;
    char name[100];
    uint8_t fahrenheit,delta,tdp,power;
};
static_assert(offsetof(CtShared,degrees)==1544 && sizeof(CtShared)==2688,"Core Temp layout");
static bool parseCoreTemp(const CtShared& a,CoreSensors& out) {
    if(!a.nCore || a.nCore>256 || !a.nCPU || a.nCPU>128 || a.nCPU*a.nCore>256 ||
        a.delta>1 || a.fahrenheit>1) return false;
    int total=mn(MAX_CORES,(int)(a.nCore*a.nCPU));
    for(int i=0;i<total;i++) {
        float t=a.degrees[i];
        if(!(t>=-50.f && t<=302.f)) continue;
        if(a.fahrenheit) t=(t-(a.delta?0.f:32.f))*5.f/9.f;
        if(a.delta) {
            unsigned j=a.tj[i/a.nCore];
            if(j<45 || j>130) continue;
            t=(float)j-t;
        }
        wchar_t label[24];swprintf(label,24,L"核心 %02d",i);
        putTemp(out,t,label);
    }
    if(out.count)out.source=TEMP_CORETEMP;
    return out.count>0;
}
static bool readCoreTemp(CoreSensors& out) {
    SharedView v={};
    if(!v.open(L"CoreTempMappingObjectEx",sizeof(CtShared)) &&
       !v.open(L"Global\\CoreTempMappingObjectEx",sizeof(CtShared)) &&
       !v.open(L"CoreTempMappingObject",sizeof(CtShared))) return false;
    CtShared copy={};
    if(v.bytes>=sizeof(copy)) memcpy(&copy,v.data,sizeof(copy));
    v.close(); // allowing the section to disappear as soon as the provider exits
    return parseCoreTemp(copy,out);
}

#pragma pack(push,1)
struct HwiHeader {
    DWORD signature,version,revision;
    I64 polledAt;
    DWORD sOff,sStride,sCount,rOff,rStride,rCount;
};
struct HwiGroup {DWORD id,instance; char original[128],title[128];};
struct HwiValue {DWORD kind,group,id; char original[128],title[128],units[16]; double now;};
#pragma pack(pop)
static_assert(sizeof(HwiHeader)==44 && offsetof(HwiValue,now)==284,"SM2 layout");
static bool parseHwinfo(const BYTE* data,size_t bytes,CoreSensors& out) {
    if(!data || bytes<sizeof(HwiHeader)) return false;
    HwiHeader h;memcpy(&h,data,sizeof(h));
    if(h.signature!=0x48576953u || h.version!=2 || h.sStride<sizeof(HwiGroup)||h.rStride<sizeof(HwiValue) ||
       h.rCount>65536 || h.sCount>4096 || h.sOff<sizeof(h)||h.rOff<sizeof(h)||
       h.sOff+(U64)h.sCount*h.sStride>bytes || h.rOff+(U64)h.rCount*h.rStride>bytes) return false;
    FILETIME now; GetSystemTimeAsFileTime(&now);
    I64 utc=(I64)(fileTicks(now)/10000000)-11644473600ll;
    if(h.polledAt<utc-30 || h.polledAt>utc+5)return false;
    for(DWORD i=0;i<h.rCount;i++){
        HwiValue v;memcpy(&v,data+h.rOff+(size_t)i*h.rStride,sizeof(v));
        if(v.kind!=1 || v.group>=h.sCount)continue;
        HwiGroup g;memcpy(&g,data+h.sOff+(size_t)v.group*h.sStride,sizeof(g));
        g.original[127]=v.original[127]=v.units[15]=0;
        if(!strstr(g.original,"CPU")||strstr(g.original,"GPU"))continue;
        double t=v.now;
        if(strchr(v.units,'F')) t=(t-32)*5/9;
        if(!validTemp(t))continue;
        if(!_stricmp(v.original,"CPU Package") || !_stricmp(v.original,"CPU (Tctl/Tdie)")){
            if(out.package<0 || strstr(g.original,"DTS"))out.package=(float)t;
            continue;
        }
        // Do not accept distances to TjMax, ratios, averages, CCD or cluster sensors.
        const char* p=v.original;
        wchar_t prefix=0;
        if((p[0]=='P'||p[0]=='E') && p[1]=='-'){prefix=(wchar_t)p[0];p+=2;}
        if(_strnicmp(p,"Core ",5)) continue;
        p+=5;
        if(*p=='#')++p;
        if(*p<'0'||*p>'9') continue;
        char* end=nullptr; long n=strtol(p,&end,10);
        if(n<0||n>255||(*end && strcmp(end," (Tdie)"))) continue;
        wchar_t label[24];
        if(prefix) swprintf(label,24,L"%lc 核 %02ld",prefix,n);
        else swprintf(label,24,L"核心 %02ld",n);
        bool seen=false;
        for(int j=0;j<out.count;j++)if(!wcscmp(out.label[j],label)){seen=true;break;}
        if(!seen)putTemp(out,(float)t,label);
    }
    if(out.count||out.package>0)out.source=TEMP_HWI;
    return out.source==TEMP_HWI;
}
static bool readHwinfo(CoreSensors& out) {
    SharedView v={};
    if(!v.open(L"Global\\HWiNFO_SENS_SM2") && !v.open(L"HWiNFO_SENS_SM2")) return false;
    bool result=parseHwinfo(v.data,v.bytes,out);
    v.close();
    return result;
}
static void sampleThermals(AsusCpuThermometer& asus,Status& s) {
    CoreSensors& c=s.sensors;
    c.high=c.package=-1; c.hottest=-1;
    if(!readCoreTemp(c))readHwinfo(c);
    s.temp=asus.read();s.tempSource=TEMP_NONE;
    if(s.temp>=0) s.tempSource=TEMP_ATK;
    else if(c.package>0){s.temp=c.package;s.tempSource=TEMP_HWI;}
    else if(c.count){s.temp=c.high;s.tempSource=c.source;}
}
