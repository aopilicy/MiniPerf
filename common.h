#pragma once
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#include <windows.h>
#include <windowsx.h>
#include <psapi.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>
#include <math.h>
#include <wchar.h>
#include <string.h>

typedef unsigned long long U64;
typedef long long I64;
template<class T> static inline T mn(T a,T b){ return a < b ? a:b; }
template<class T> static inline T mx(T a,T b){ return a > b ? a:b; }
template<class T> static inline T clip(T a,T lo,T hi){ return mx(lo,mn(a,hi)); }
template<size_t N> static inline void strcopy(wchar_t (&a)[N],const wchar_t* s){
    lstrcpynW(a,s?s:L"",(int)N);
}
static inline float percent(double part, double total) {
    return total>0 ? (float)clip(100.*part/total,0.,100.) : -1.f;
}
static inline bool validTemp(double t) { return t>=1.0 && t<=125.0; }
const double MiB=1048576., GiB=1073741824.;
const int MAX_CORES=64, MAX_GPU=8, MAX_PROC=4096;
enum TempSource { TEMP_NONE, TEMP_ATK, TEMP_HWI, TEMP_CORETEMP };
struct CoreInfo {
    wchar_t label[24]; // OS physical core numbers are independent of temperature sensor IDs.
    U64 mask;
    BYTE efficiency;
};
struct CoreSensors {
    TempSource source;
    int count, hottest;
    float high, package, value[MAX_CORES];
    wchar_t label[MAX_CORES][24];
};
struct GpuData {
    wchar_t name[128];
    LUID luid;
    U64 dedicated, used, shared;
    bool haveUsed,haveShared;
    float temp,load;
};
struct ProcessRow {
    wchar_t name[88];
    DWORD pid;
    U64 memory, start;
    float cpu,gpu;
};
// A few large 3D workloads from the existing GPU counter pass. The HUD
// doesn't need to poll every process or infer FPS from this information.
struct RenderLoads {
    struct Entry {DWORD pid;float load;};
    Entry top[8];
    void add(DWORD pid,float load){
        if(pid<=4||load<1.f)return;
        Entry* least=top;
        for(auto& e:top){
            if(e.pid==pid){e.load=mx(e.load,load);return;}
            if(e.load<least->load)least=&e;
        }
        if(load>least->load)*least={pid,load};
    }
    float get(DWORD pid)const{
        for(auto& e:top)if(e.pid==pid)return e.load;
        return 0;
    }
};
struct Status {
    U64 tick;
    SYSTEMTIME local;
    wchar_t cpuName[128];
    int logical,cores;
    CoreInfo core[MAX_CORES];
    float coreLoad[MAX_CORES],coreGHz[MAX_CORES],ghz;
    int threads,handles;
    float cpu, temp, ram, ownRam, ownCpu;
    TempSource tempSource;
    CoreSensors sensors;
    U64 total,available,installed;
    int gpus,gpuIndex;
    GpuData gpu[MAX_GPU];
    DWORD watchPid;
    bool watchActive;
    RenderLoads rendering;
    bool procOK, procTruncated;
    int procs;
};
struct Sample {
    Status s;
    ProcessRow proc[MAX_PROC];
};
static inline GpuData* selected(Status& s){
    return s.gpus>0 && s.gpuIndex>=0 && s.gpuIndex<s.gpus ? &s.gpu[s.gpuIndex]:nullptr;
}
static inline bool equalLuid(LUID a,LUID b){return a.LowPart==b.LowPart && a.HighPart==b.HighPart;}
static inline U64 fileTicks(const FILETIME& f){return ((U64)f.dwHighDateTime<<32)|f.dwLowDateTime;}
struct Buffer {
    BYTE* data; DWORD cap;
    bool size(DWORD need) {
        if(need<=cap) return true;
        if(need>64*1024*1024) return false;
        DWORD n=(need+65535u)&~65535u;
        BYTE *next=(BYTE*)VirtualAlloc(nullptr,n,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE);
        if(!next) return false;
        clear(); data=next;cap=n;return true;
    }
    void clear(){if(data) VirtualFree(data,0,MEM_RELEASE); data=nullptr;cap=0;}
};
static_assert(sizeof(void*)==8, "Build for x64 Windows");
