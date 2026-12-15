#pragma once
#include "frame_pipe.h"
#include "present_trace.h"
#ifdef WITH_FRAMEVIEW
#include "fv-binding.h"
#endif

// The UI never waits for an SDK connection or for ETW buffers. Each PID or
// mode change invalidates the entire previous stream, including queued data.
struct FrameReader {
    SRWLOCK gate;
    HANDLE wake,thread;
    DWORD wanted;
    unsigned generation;
    bool dying;
    FrameView output;
    static DWORD WINAPI entry(void* data){((FrameReader*)data)->run();return 0;}
    bool current(unsigned id){
        AcquireSRWLockShared(&gate);
        bool match=!dying&&generation==id;
        ReleaseSRWLockShared(&gate);
        return match;
    }
    void send(unsigned id,FrameSource source,FrameView item){
        item.source=source;
        AcquireSRWLockExclusive(&gate);
        if(generation==id&&!dying)output=item;
        ReleaseSRWLockExclusive(&gate);
    }
    // A normal user may not be allowed to start a trace. In that case
    // Windows returns an error and we fall through without a UAC prompt.
    ULONG trace(DWORD pid,unsigned id,FrameSeries& frames,PresentTrace& trace){
        ULONG rc=trace.start(pid,frames.freq);
        if(rc)return rc;
        send(id,FS_TRACE,{FR_WAIT});
#ifdef WITH_FRAMEVIEW
        U64 lastValid=GetTickCount64();
#endif
        while(current(id)){
            U64 now=qpcNow();
            if(!trace.poll(frames,now)){rc=ERROR_READ_FAULT;break;}
            FrameView v=frames.view(now);
            send(id,FS_TRACE,v);
#ifdef WITH_FRAMEVIEW
            if(v.state==FR_READY)lastValid=GetTickCount64();
            else if(GetTickCount64()-lastValid>=5200){rc=ERROR_NO_DATA;break;}
#endif
            WaitForSingleObject(wake,200);
        }
        trace.stop();
        return rc;
    }
#ifdef WITH_FRAMEVIEW
    int nvidia(DWORD pid,unsigned id,FrameSeries& frames,FramePipe& stream){
        void* session=nullptr;HANDLE pipe=nullptr;
        send(id,FS_NVIDIA,{FR_OPENING});
        int code=fv_open();
        if(code)return code;
        code=fv_create(&session);
        if(!code)code=fv_enable(session);
        if(!code){code=fv_start(session);if(code==0x14)code=0;}
        bool started=code==0;
        if(started){
            code=fv_pipe(session,&pipe);
            if(!pipe||pipe==INVALID_HANDLE_VALUE)code=7;
        }
        if(!code){
            send(id,FS_NVIDIA,{FR_WAIT});
            U64 lastTick=0;
            while(current(id)){
                if(!stream.drain(pipe,pid)){code=7;break;}
                U64 now=qpcNow();
                if(!lastTick||now-lastTick>=frames.freq/5){
                    // Advance the vendor snapshot queue as well as its pipe.
                    // FV_NO_DATA/FV_MORE_DATA are normal between batches.
                    int result=fv_sample(session);
                    if(result==4||result==7||result==0x15){code=result;break;}
                    stream.flush(frames,pid,now);
                    send(id,FS_NVIDIA,frames.view(now));lastTick=now;
                }
                WaitForSingleObject(wake,10);
            }
        }
        if(started)fv_stop(session);
        if(session)fv_destroy(session);
        fv_close();
        return code;
    }
#endif
    void run(){
        LARGE_INTEGER frequency;QueryPerformanceFrequency(&frequency);
        for(;;){
            AcquireSRWLockShared(&gate);
            DWORD pid=wanted;unsigned id=generation;bool done=dying;
            ReleaseSRWLockShared(&gate);
            if(done)break;
            if(!pid){WaitForSingleObject(wake,INFINITE);continue;}
            send(id,FS_SEARCH,{FR_OPENING});
            // Both readers share a single allocation. Only one may be live.
            size_t bytes=sizeof(FrameSeries)+mx(sizeof(FramePipe),sizeof(PresentTrace));
            auto* frames=(FrameSeries*)VirtualAlloc(nullptr,bytes,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
            FrameState error=FR_ERROR;
            if(frames){
                frames->freq=(U64)frequency.QuadPart;
                ULONG rc=trace(pid,id,*frames,*(PresentTrace*)(frames+1));
                if(rc==ERROR_ACCESS_DENIED||rc==ERROR_PRIVILEGE_NOT_HELD)error=FR_DENIED;
                else if(rc==ERROR_NO_DATA)error=FR_NO_SOURCE;
#ifdef WITH_FRAMEVIEW
                if(current(id)){
                    frames->clear();
                    auto& stream=*(FramePipe*)(frames+1);stream.reset();stream.since=qpcNow();
                    int code=nvidia(pid,id,*frames,stream);
                    if(code!=6)error=FR_ERROR;
                    else if(error!=FR_DENIED)error=FR_NO_SOURCE;
                }
#endif
                VirtualFree(frames,0,MEM_RELEASE);
            }
            if(!current(id))continue;
            send(id,FS_SEARCH,{error});
            // No re-opening an unavailable provider every UI tick. Target and
            // mode changes wake this immediately. Transient failures retry.
            WaitForSingleObject(wake,error==FR_ERROR?8000:INFINITE);
        }
    }
    void request(DWORD pid){
        if(!thread&&!pid)return;
        if(!wake)wake=CreateEventW(nullptr,FALSE,FALSE,nullptr);
        if(wake&&!thread){
            thread=CreateThread(nullptr,0,entry,this,0,nullptr);
            if(thread)SetThreadPriority(thread,THREAD_PRIORITY_BELOW_NORMAL);
        }
        AcquireSRWLockExclusive(&gate);
        wanted=pid;generation++;output={pid?(thread?FR_OPENING:FR_ERROR):FR_IDLE};
        output.source=FS_SEARCH;
        ReleaseSRWLockExclusive(&gate);
        if(wake)SetEvent(wake);
    }
    FrameView fetch(){
        AcquireSRWLockShared(&gate);FrameView result=output;ReleaseSRWLockShared(&gate);return result;
    }
    void stop(){
        if(thread){
            AcquireSRWLockExclusive(&gate);dying=true;ReleaseSRWLockExclusive(&gate);SetEvent(wake);
            if(WaitForSingleObject(thread,7000)!=WAIT_OBJECT_0)return;
            CloseHandle(thread);thread=nullptr;
        }
        if(wake)CloseHandle(wake);
        wake=nullptr;
    }
};
static FrameReader frameReader;
static void finishFrameWorker(){frameReader.stop();}
