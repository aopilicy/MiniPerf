#pragma once
#include "frame_stats.h"

// FrameView streams text over a local pipe. Parse complete rows only, retain
// only the chosen PID, and do not record raw data to disk.
struct FramePipe {
    char line[256],chunk[16384];
    struct Seen { U64 chain,time; } seen[16];
    int used,chains;
    bool tooLong;
    unsigned count;
    FrameMetric items[2048];
    void reset(){chains=used=0;count=0;tooLong=false;}
    static bool number(const char*& p,U64& result,bool hex=false){
        U64 v=0;int n=0;
        if(hex&&p[0]=='0'&&(p[1]=='x'||p[1]=='X'))p+=2;
        else hex=false;
        while(*p){
            int d=(*p>='0'&&*p<='9')?*p-'0':(hex&&*p>='A'&&*p<='F')?*p-'A'+10:
                  (hex&&*p>='a'&&*p<='f')?*p-'a'+10:-1;
            if(d<0)break;
            if(++n>(hex?16:19))return false;
            v=v*(hex?16:10)+d;p++;
        }
        result=v;return n>0;
    }
    void parse(DWORD pid){
        const char* p=line;
        U64 app,chain,time,whole;
        if(!number(p,app)||app!=pid||*p++!=','||!number(p,chain,true)||*p++!=','||
           !number(p,time)||!time||*p++!=','||!number(p,whole)||whole>5000)return;
        double ms=(double)whole;
        if(*p=='.'){
            p++;double fraction=.1;
            while(*p>='0'&&*p<='9'){ms+=fraction*(*p++-'0');fraction*=.1;}
        }
        if(*p!=','||!(ms>=.05&&ms<=5000.)||count>=2048)return;
        int k=0;while(k<chains&&seen[k].chain!=chain)k++;
        if(k==chains){
            if(k>=16){
                k=0;for(int i=1;i<16;i++)if(seen[i].time<seen[k].time)k=i;
            }else chains++;
            seen[k]={chain,0};
        }
        if(time<=seen[k].time)return;
        seen[k].time=time;
        auto& e=items[count++];e.pid=pid;e.chain=chain;e.time=time;e.ms=ms;
    }
    void feed(const char* input,DWORD n,DWORD pid){
        for(DWORD i=0;i<n;i++){
            char ch=input[i];
            if(ch=='\r'||ch=='\n'||ch==0){
                if(used&&!tooLong){line[used]=0;parse(pid);}
                tooLong=false;used=0;
            }else if(used<255)line[used++]=ch;
            else tooLong=true;
        }
    }
    bool drain(HANDLE pipe,DWORD pid){
        for(int i=0;i<48;i++){
            DWORD available=0,n=0;
            if(!PeekNamedPipe(pipe,nullptr,0,nullptr,&available,nullptr))return false;
            if(!available)break;
            if(!ReadFile(pipe,chunk,mn<DWORD>(sizeof(chunk),available),&n,nullptr)&&GetLastError()!=ERROR_MORE_DATA)return false;
            if(!n)break;
            feed(chunk,n,pid);
        }
        return true;
    }
};
