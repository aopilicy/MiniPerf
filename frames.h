#pragma once
#include "frame_pipe.h"
#ifdef WITH_FRAMEVIEW
#include "fv-binding.h"
#endif
// Vendor calls run off the UI thread. A generation number prevents results
// from a previous selection from flashing up for a newly selected process.
struct FrameReader {
    SRWLOCK gate;
    HANDLE wake,thread;
    DWORD wanted;
    unsigned generation;
    bool dying;
    FrameView output;
#ifdef WITH_FRAMEVIEW
    static DWORD WINAPI entry(void* data){((FrameReader*)data)->run();return 0;}
    void send(unsigned iteration,FrameView item){
        AcquireSRWLockExclusive(&gate);
        if(generation==iteration)output=item;
        ReleaseSRWLockExclusive(&gate);
    }
    void run(){
        void *session=nullptr;
        bool initialized=false,started=false;
        FrameSeries* frames=nullptr;
        FramePipe* stream=nullptr;HANDLE pipe=nullptr;U64 lastTick=0;
        unsigned last=0;
        U64 retry=0;
        auto release=[&](){
            if(started)fv_stop(session);
            if(session)fv_destroy(session);
            if(initialized)fv_close();
            initialized=started=false;session=nullptr;
            if(frames)VirtualFree(frames,0,MEM_RELEASE);
            frames=nullptr;stream=nullptr;pipe=nullptr;
        };
        for(;;){
            AcquireSRWLockShared(&gate);
            DWORD pid=wanted;unsigned id=generation;bool finish=dying;
            ReleaseSRWLockShared(&gate);
            if(finish||!pid){
                release();retry=0;
                if(finish)break;
                WaitForSingleObject(wake,INFINITE);continue;
            }
            if(id!=last){if(frames)frames->clear();if(stream)stream->reset();lastTick=0;last=id;retry=0;}
            if(!started){
                if(retry>GetTickCount64()){WaitForSingleObject(wake,1000);continue;}
                send(id,{FR_OPENING});
                int code=fv_open();
                if(!code){
                    initialized=true;code=fv_create(&session);
                    if(!code)code=fv_enable(session);
                    if(!code){code=fv_start(session);if(code==0x14)code=0;}
                    if(!code){started=true;code=fv_pipe(session,&pipe);if(!pipe||pipe==INVALID_HANDLE_VALUE)code=7;}
                }
                if(!code)frames=(FrameSeries*)VirtualAlloc(nullptr,sizeof(FrameSeries)+sizeof(FramePipe),MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
                if(code||!frames){
                    release();
                    send(id,{code==6?FR_NO_SOURCE:FR_ERROR});
                    retry=GetTickCount64()+30000;
                    continue;
                }
                stream=(FramePipe*)(frames+1);lastTick=0;LARGE_INTEGER frequency;QueryPerformanceFrequency(&frequency);frames->freq=(U64)frequency.QuadPart;
                send(id,{FR_WAIT});
            }
            if(!stream->drain(pipe,pid)){
                send(id,{FR_ERROR});release();retry=GetTickCount64()+15000;continue;
            }
            U64 now=qpcNow();
            if(!lastTick||now-lastTick>=frames->freq/5){
                // Advance the SDK's own snapshot queue even when frames come
                // from its pipe. Otherwise it retains each undelivered batch.
                fv_sample(session);
                frames->ingest(stream->items,stream->count,pid,now);stream->count=0;
                send(id,frames->view(now));lastTick=now;
            }
            WaitForSingleObject(wake,10);
        }
    }
#endif
    void request(DWORD pid){
        if(!thread&&!pid)return;
#ifdef WITH_FRAMEVIEW
        if(!wake)wake=CreateEventW(nullptr,FALSE,FALSE,nullptr);
        if(wake&&!thread){
            thread=CreateThread(nullptr,0,entry,this,0,nullptr);
            if(thread)SetThreadPriority(thread,THREAD_PRIORITY_BELOW_NORMAL);
        }
#endif
        AcquireSRWLockExclusive(&gate);
        wanted=pid;generation++;output={pid?(thread?FR_OPENING:FR_NO_SOURCE):FR_IDLE};
        ReleaseSRWLockExclusive(&gate);
        if(wake)SetEvent(wake);
    }
    FrameView fetch(){
        AcquireSRWLockShared(&gate);FrameView result=output;ReleaseSRWLockShared(&gate);return result;
    }
    void stop(){
        if(thread){
            AcquireSRWLockExclusive(&gate);dying=true;ReleaseSRWLockExclusive(&gate);SetEvent(wake);
            WaitForSingleObject(thread,7000);
            CloseHandle(thread);thread=nullptr;
        }
        if(wake)CloseHandle(wake);
        wake=nullptr;
    }
};
static FrameReader frameReader;
static void finishFrameWorker(){frameReader.stop();}
