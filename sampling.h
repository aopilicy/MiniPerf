#pragma once
#include "collector.h"
const UINT WM_METER=WM_APP+76;
struct Sampling {
    HWND receiver;
    HANDLE thread,wake;
    volatile LONG stopped,options,rescan,watchPid;
    SRWLOCK gate;
    Sample incoming,working;
    LONG published;
    U64 serial,seen;
    Collector collector;

    static DWORD WINAPI run(void* obj){
        auto& a=*(Sampling*)obj;
        a.collector.init();
        bool reset=true,prime=true,wasLite=false;
        while(!InterlockedCompareExchange(&a.stopped,0,0)){
            LONG opt=InterlockedCompareExchange(&a.options,0,0);
            if(opt&0x20){
                reset=prime=true;
                a.collector.proc.skip();
                WaitForSingleObject(a.wake,INFINITE);continue;
            }
            if(InterlockedExchange(&a.rescan,0)){
                a.collector.driver.nextScan=0;
                a.collector.counters.release();a.collector.counters.nextTry=0;
                a.collector.therm.close();a.collector.therm.nextTry=0;
                reset=prime=true;
            }
            if(wasLite && !(opt&0x10))prime=true;
            wasLite=(opt&0x10)!=0;
            if(reset){a.collector.reset();reset=false;}
            U64 start=GetTickCount64();
            int choice=(int)(opt>>8)-1;
            DWORD watch=(DWORD)InterlockedCompareExchange(&a.watchPid,0,0);
            a.collector.read(a.working,!(opt&0x10),choice,watch);
            if(InterlockedCompareExchange(&a.stopped,0,0))break;
            if(opt==InterlockedCompareExchange(&a.options,0,0)){
                AcquireSRWLockExclusive(&a.gate);
                a.incoming.s=a.working.s;
                memcpy(a.incoming.proc,a.working.proc,a.working.s.procs*sizeof(ProcessRow));
                a.published=opt;a.serial++;
                ReleaseSRWLockExclusive(&a.gate);
                PostMessageW(a.receiver,WM_METER,0,0);
            }
            DWORD interval=prime?340:(opt&0xf)*1000;prime=false;
            U64 elapsed=GetTickCount64()-start;
            WaitForSingleObject(a.wake,elapsed>=interval?50:interval-(DWORD)elapsed);
        }
        a.collector.close();return 0;
    }
    void change(bool lite,bool paused,int interval,int index,bool hardware=false){
        LONG opt=interval|(lite?0x10:0)|(paused?0x20:0)|((index+1)<<8);
        if(hardware)InterlockedExchange(&rescan,1);
        LONG old=InterlockedExchange(&options,opt);
        if(wake&&(old!=opt||hardware))SetEvent(wake);
    }
    bool start(HWND window){
        receiver=window;
        wake=CreateEventW(nullptr,FALSE,FALSE,nullptr);
        if(!wake)return false;
        thread=CreateThread(nullptr,0,run,this,0,nullptr);
        if(thread)SetThreadPriority(thread,THREAD_PRIORITY_BELOW_NORMAL);
        return thread!=nullptr;
    }
    bool fetch(Sample& result){
        bool got=false;
        AcquireSRWLockShared(&gate);
        if(seen!=serial&&published==InterlockedCompareExchange(&options,0,0)){
            result.s=incoming.s;
            memcpy(result.proc,incoming.proc,incoming.s.procs*sizeof(ProcessRow));
            seen=serial;got=true;
        }
        ReleaseSRWLockShared(&gate);
        return got;
    }
    void end(){
        InterlockedExchange(&stopped,1);if(wake)SetEvent(wake);
        if(thread){WaitForSingleObject(thread,2500);CloseHandle(thread);}
        if(wake)CloseHandle(wake);
    }
};
