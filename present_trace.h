#pragma once
#include "frame_stats.h"
#include <evntcons.h>

// In-memory ETW fallback for DXGI, D3D9 and driver-level Present events.
// No kernel logger, file output, injection or elevation. Windows enforces
// session permissions. Both the provider and the consumer filter the PID.
struct PresentEvents {
    inline static constexpr GUID dxgi={0xca11c036,0x0102,0x4a2d,{0xa6,0xad,0xf0,0x3c,0xfe,0xd5,0xd3,0xc9}};
    inline static constexpr GUID d3d9={0x783aca0a,0x790e,0x4d7f,{0x84,0x51,0xaa,0x85,0x05,0x11,0xc6,0xb9}};
    inline static constexpr GUID dxg={0x802ec45a,0x1e99,0x4b83,{0x99,0x20,0x87,0xc9,0x82,0x77,0xba,0x9d}};
    struct Call { U64 tick,chain;DWORD thread;USHORT stop; };
    Call pending[32];
    DWORD pid;
    U64 lastApi,freq;
    bool preferApi,switched;
    FrameQueue queue;
    static unsigned get32(const BYTE* p){unsigned v;memcpy(&v,p,4);return v;}
    static U64 pointer(const BYTE* p,unsigned bytes){U64 v=0;memcpy(&v,p,bytes);return v;}
    void put(bool api,U64 chain,U64 tick){
        if(api)lastApi=mx(tick,lastApi);
        else if(lastApi&&tick<=lastApi+freq)return;
        if(api!=preferApi){
            preferApi=api;switched=true;queue.clearQueue();
        }
        queue.add(pid,chain,tick);
    }
    void consume(const EVENT_RECORD& e){
        const auto& h=e.EventHeader;
        if(h.ProcessId!=pid||!e.UserData||h.TimeStamp.QuadPart<=0)return;
        const BYTE* data=(const BYTE*)e.UserData;
        const unsigned len=e.UserDataLength,sz=(h.Flags&EVENT_HEADER_FLAG_32_BIT_HEADER)?4u:8u;
        const USHORT id=h.EventDescriptor.Id;
        const U64 tick=(U64)h.TimeStamp.QuadPart;
        if(IsEqualGUID(h.ProviderId,dxg)){
            // Microsoft-Windows-DxgKrnl / Present v1. Use HWND as the
            // chain key. Don't combine these with the runtime's Presents.
            if(id!=184||h.EventDescriptor.Version!=1||len<20+sz)return;
            if(get32(data+16+sz)!=0)return;
            U64 hwnd=pointer(data+4,sz);
            put(false,hwnd?hwnd:get32(data),tick);return;
        }
        bool modern=IsEqualGUID(h.ProviderId,dxgi);
        if(!modern&&!IsEqualGUID(h.ProviderId,d3d9))return;
        if(h.EventDescriptor.Version!=0)return;
        bool begin=modern?(id==42||id==55):id==1;
        if(!begin&&!(modern?(id==43||id==56):id==2))return;
        // Match the result on the same thread. Ignore DXGI_PRESENT_TEST,
        // failed/occluded presents and incomplete start/stop pairs.
        Call* slot=nullptr;
        for(auto& c:pending)if(c.thread==h.ThreadId&&c.tick){slot=&c;break;}
        if(begin){
            if(!slot){
                slot=pending;
                for(auto& c:pending)if(c.tick<slot->tick)slot=&c;
            }
            *slot={};
            if(len<sz+4||(modern&&(get32(data+sz)&1u)))return;
            *slot={tick,pointer(data,sz),h.ThreadId,(USHORT)(id+1)};
        }else if(slot&&slot->stop==id){
            if(len>=4&&get32(data)==0&&tick>=slot->tick&&tick-slot->tick<freq*2)
                put(true,slot->chain,slot->tick);
            *slot={};
        }
    }
    void flush(FrameSeries& series,U64 now){
        if(switched){series.clear();switched=false;}
        queue.flush(series,pid,now);
    }
};
struct PresentTrace {
    struct Properties { EVENT_TRACE_PROPERTIES trace;wchar_t name[96]; };
    PresentEvents events;
    SRWLOCK lock;
    TRACEHANDLE owner,reader;
    HANDLE worker;
    static void WINAPI receive(EVENT_RECORD* rec){
        auto& self=*(PresentTrace*)rec->UserContext;
        if(rec->EventHeader.ProcessId!=self.events.pid)return;
        AcquireSRWLockExclusive(&self.lock);
        self.events.consume(*rec);
        ReleaseSRWLockExclusive(&self.lock);
    }
    static DWORD WINAPI entry(void* obj){
        TRACEHANDLE handle=((PresentTrace*)obj)->reader;
        return ProcessTrace(&handle,1,nullptr,nullptr);
    }
    ULONG enable(const GUID& provider,ULONGLONG keywords,USHORT a,USHORT b=0,USHORT c=0,USHORT d=0){
        // EVENT_FILTER_TYPE_PID and EVENT_FILTER_TYPE_EVENT_ID. Older MinGW
        // headers don't declare the constants or EVENT_FILTER_EVENT_ID.
        struct Ids { BYTE in,reserved;USHORT n,ids[4]; } ids={1,0,(USHORT)(d?4:b?2:1),{a,b,c,d}};
        EVENT_FILTER_DESCRIPTOR filter[2]={
            {(ULONGLONG)&events.pid,sizeof(DWORD),0x80000004u},
            {(ULONGLONG)&ids,4u+2u*ids.n,0x80000200u}
        };
        ENABLE_TRACE_PARAMETERS params={};
        params.Version=ENABLE_TRACE_PARAMETERS_VERSION_2;
        params.FilterDescCount=2;params.EnableFilterDesc=filter;
        return EnableTraceEx2(owner,&provider,EVENT_CONTROL_CODE_ENABLE_PROVIDER,TRACE_LEVEL_VERBOSE,
                              keywords,0,1000,&params);
    }
    void stop(){
        if(owner){
            Properties p={};p.trace.Wnode.BufferSize=sizeof(p);
            // Stop only our own live session, by handle. Never attach to
            // another application's existing named session.
            ControlTraceW(owner,nullptr,&p.trace,EVENT_TRACE_CONTROL_STOP);owner=0;
        }
        if(reader)CloseTrace(reader);
        if(worker){WaitForSingleObject(worker,INFINITE);CloseHandle(worker);}
        reader=0;worker=nullptr;
    }
    ULONG start(DWORD pid,U64 freq){
        events.pid=pid;events.freq=freq;
        wchar_t name[96];
        swprintf(name,96,L"MiniPerf-Present-%lu-%lu",GetCurrentProcessId(),pid);
        Properties p={};auto& t=p.trace;
        t.Wnode.BufferSize=sizeof(p);
        t.Wnode.Flags=WNODE_FLAG_TRACED_GUID;
        t.Wnode.ClientContext=1;
        t.LoggerNameOffset=offsetof(Properties,name);
        t.BufferSize=32;t.MinimumBuffers=4;t.MaximumBuffers=16;t.FlushTimer=1;
        t.LogFileMode=EVENT_TRACE_REAL_TIME_MODE|EVENT_TRACE_NO_PER_PROCESSOR_BUFFERING;
        TRACEHANDLE created=0;
        ULONG err=StartTraceW(&created,name,&t);
        if(err!=ERROR_SUCCESS)return err;
        owner=created;
        EVENT_TRACE_LOGFILEW log={};
        log.LoggerName=name;log.Context=this;
        log.ProcessTraceMode=PROCESS_TRACE_MODE_REAL_TIME|PROCESS_TRACE_MODE_EVENT_RECORD|PROCESS_TRACE_MODE_RAW_TIMESTAMP;
        log.EventRecordCallback=receive;
        reader=OpenTraceW(&log);
        if(reader==(TRACEHANDLE)-1){err=GetLastError();reader=0;stop();return err?err:ERROR_OPEN_FAILED;}
        ULONG dx=enable(PresentEvents::dxgi,2,42,43,55,56);
        ULONG d9=enable(PresentEvents::d3d9,~0ull,1,2);
        ULONG kr=enable(PresentEvents::dxg,0x8000000ull,184);
        if(dx&&d9&&kr){stop();return dx;}
        worker=CreateThread(nullptr,0,entry,this,0,nullptr);
        if(!worker){err=GetLastError();stop();return err?err:ERROR_OPEN_FAILED;}
        return ERROR_SUCCESS;
    }
    bool poll(FrameSeries& series,U64 now){
        if(!worker||WaitForSingleObject(worker,0)!=WAIT_TIMEOUT)return false;
        AcquireSRWLockExclusive(&lock);
        events.flush(series,now);
        ReleaseSRWLockExclusive(&lock);
        return true;
    }
};
