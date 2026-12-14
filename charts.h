#pragma once
#include "panel.h"

static Box plots[3];
static bool loadPlot[3];
static float plotMin[3],plotMax[3];
static float plotValueY(int k,float v){
    return plots[k].bottom()-((v-plotMin[k])/(plotMax[k]-plotMin[k]))*plots[k].h;
}
static void shadeUnder(float x0,float y0,float x1,float y1,Box box,Ink c){
    cv.flush();
    int start=mx(0,cv.px(x0)),end=mn(cv.width,cv.px(x1));
    if(end<=start)return;
    int top=cv.px(box.y),base=cv.px(box.bottom());
    int span=mx(base-top,1);
    for(int x=start;x<end;x++){
        float t=(x-start+.5f)/(end-start);
        int edge=mx(top,cv.px(y0+(y1-y0)*t));
        for(int y=edge;y<base&&y<cv.height;y++){
            Ink& p=cv.pixels[y*cv.width+x];p=mix(p,c,4+((base-y)*46)/span);
        }
    }
}
static float drawGraph(int k,Box b,bool use){
    plots[k]=b;loadPlot[k]=use;
    hits.set((Hit)(PLOT_CPU+k),b);
    const Ink c=chartInk[k];
    float low=200,high=-1;
    for(int i=0;i<history.n;i++){
        float v=history.get(i,k,use);
        if(v>=0){high=mx(high,v);low=mn(low,v);}
    }
    float bottom=0,top=100;
    if(high>=0){
        float mid=(high+low)*.5f;
        float spread=mx((high-low)*1.46f,k==2?16.f:use?30.f:21.f);
        float maximum=use?100.f:125.f;
        spread=mn(maximum,spread);
        bottom=clip(mid-spread*.5f,0.f,maximum-spread);top=bottom+spread;
    }
    plotMin[k]=bottom;plotMax[k]=top;
    cv.rule(b.x,b.bottom(),b.w,hair);
    for(int j=1;j<=2;j++){
        float y=b.y+b.h*(1-j/3.f);
        for(float u=b.x;u<b.right()-2;u+=5.2f)cv.rule(u,y,2.3f,0xdfe2da);
    }
    if(high<0){
        cv.text(status.tick?L"等待读数":L"正在采样",b.x,b.y,b.w,b.h,12,muted,BODY,400,MID);
        return -1;
    }
    float lastX=0,lastY=0;
    bool connected=false;
    for(int i=0;i<history.n;i++){
        float v=history.get(i,k,use);
        if(v<0){connected=false;continue;}
        float x=b.x+history.position(i)*(b.w-3),y=plotValueY(k,v);
        if(connected&&!history.data[i].cut){
            shadeUnder(lastX,lastY,x,y,b,c);
            cv.line(lastX,lastY,x,y,c,1.65f);
        }else cv.circle(x,y,1.25f,c);
        if(i==history.n-1){
            cv.circle(x,y,4.8f,mix(paper,c,45));cv.circle(x,y,2.7f,c);
        }
        connected=true;lastX=x;lastY=y;
    }
    if(history.n<2)cv.text(L"正在记录曲线",b.x,b.y,b.w-13,b.h,11.5f,muted,BODY,400,MID);
    return high;
}
static void chartHover(){
    if(hot<PLOT_CPU||hot>PLOT_RAM||!history.n)return;
    int k=(int)hot-PLOT_CPU;
    Box b=plots[k];
    int j=history.nearest((mouseX-b.x)/(b.w-3));
    float value=history.get(j,k,loadPlot[k]);
    if(j<0||value<0)return;
    auto& m=history.data[j];float x=b.x+history.position(j)*(b.w-3);
    cv.line(x,b.y-3,x,b.bottom(),chartInk[k],.85f);
    cv.circle(x,plotValueY(k,value),4.2f,sheet);cv.circle(x,plotValueY(k,value),2.9f,chartInk[k]);
    const wchar_t* process=k==0?m.cpuProc:k==1?m.gpuProc:m.ramProc;
    bool top=m.hasProcs&&process[0];
    float tw=mn(240.f,b.w),th=top?71.f:50.f;
    float ax=clip(x-tw*.5f,b.x,b.right()-tw),ay=b.y-th-4;
    cv.round(ax,ay,tw,th,5,ink);
    cv.text(timeOf(m.local),ax+12,ay+4,100,21,12.3f,0xe2e8df,TABULAR,500);
    cv.text(k<2?L"单击切换曲线":L"内存利用率",ax+88,ay+4,tw-100,21,11.1f,0xbec9be,BODY,400,RIGHT);
    if(k<2)cv.text(fmt(L"温度 %ls    利用率 %ls",celsius(m.temp[k]),pct(m.usage[k],1)),ax+12,ay+24,tw-24,23,tw<223?12.f:13.f,white);
    else cv.text(fmt(L"已用 %.2f GB    %ls",m.usedRam/GiB,pct(m.usage[2],1)),ax+12,ay+24,tw-24,23,13,white);
    if(top){
        cv.text(fmt(L"最高  %ls",process),ax+12,ay+46,tw-88,22,11.7f,0xe0e5dc);
        cv.text(k==2?memSize(m.topRam):pct(k==0?m.topCpu:m.topGpu,1),ax+tw-72,ay+46,60,22,12,0xe0e5dc,TABULAR,500,RIGHT);
    }
}
static const wchar_t* gpuDescription(GpuData* g,float width){
    if(!g)return status.tick?L"未检测到显卡":L"正在检测显卡";
    const wchar_t* desc=g->name;
    if(cv.measure(desc,13,TABULAR)>width&&!wcsncmp(desc,L"NVIDIA ",7))desc+=7;
    return desc;
}
static void figure(int k,Box cell){
    GpuData* g=selected(status);
    float x=cell.x,w=cell.w,r=x+w;
    Ink c=chartInk[k];
    const wchar_t *tag=k==0?L"CPU":k==1?L"GPU":L"RAM";
    const wchar_t *name=k==0?L"处理器":k==1?L"图形处理器":L"内存";
    cv.chip(k,x+9,87,c);
    cv.text(tag,x+27,70,58,32,18.5f,ink,LATIN,600);
    cv.text(name,x+82,71,w-85,32,12.9f,muted);
    if(k==0)hits.set(CHIP_CPU,{x,68,w,59});
    if(k==1 && status.gpus>1){
        if(!paused)hits.set(GPU_CHOICE,{x,68,w,59});
        float arrow=x+161;
        if(hot==GPU_CHOICE)cv.circle(arrow,87,9,activeFill);
        cv.chevron(arrow,87,paused?hair:hot==GPU_CHOICE?red:muted);
    }
    const wchar_t* desc;
    if(k==0)desc=status.cpuName;
    else if(k==1)desc=gpuDescription(g,w);
    else if(status.installed>=status.total && status.total)desc=fmt(L"已安装 %.0f GB  ·  硬件保留 %.1f GB",status.installed/GiB,(status.installed-status.total)/GiB);
    else desc=status.total?fmt(L"物理内存 %.1f GB",status.total/GiB):L"正在采样";
    cv.text(desc,x,100,w,23,k==2?11.8f:13,muted,k==2?BODY:TABULAR);
    float use=k==0?status.cpu:k==1?(g?g->load:-1.f):status.ram;
    float degree=k==0?status.temp:k==1?(g?g->temp:-1.f):-1.f;
    bool useBig=showUsage||k==2||degree<0;
    float big=useBig?use:degree;
    const wchar_t* main=big<0?L"—":fmt(L"%.0f",big);
    float bigFont=w>220?59.f:53.f;
    if(big>=99.5f)bigFont-=5;
    float nx=cv.measure(main,bigFont,DIGIT);
    cv.text(main,x-1,119,w,73,bigFont,ink,DIGIT);
    if(big>=0)cv.text(useBig?L"%":L"°C",x+nx+3,128,53,37,22.5f,c,LATIN);
    const wchar_t* secondary;
    const wchar_t* label;
    if(k==2){
        label=L"已用内存"; secondary=status.total?fmt(L"%.1f GB",(status.total-status.available)/GiB):L"—";
    }else if(useBig){
        label=L"温度";secondary=degree>=0?celsius(degree):L"未提供";
    }else{
        label=L"利用率"; secondary=pct(use,1);
    }
    float space=mx(55.f,w-nx-35);
    cv.text(label,r-space,131,space,21,11.5f,muted,BODY,400,RIGHT);
    cv.text(secondary,r-space,150,space,35,k==2?19.f:21.f,textMid,TABULAR,500,RIGHT);
    float high=drawGraph(k,{x,198,w,band-240},useBig);
    float y=band-35;
    const wchar_t* peak=useBig?pct(high):celsius(high);
    cv.text(fmt(L"峰值 %ls",peak),x,y,92,25,12,muted);
    const wchar_t* detail;
    if(k==0)detail=status.ghz>0?fmt(L"%.2f GHz",status.ghz):status.cores?fmt(L"%d 核心",status.cores):L"—";
    else if(k==1){
        if(g&&g->dedicated>=512ull*1024*1024&&g->haveUsed)
            detail=fmt(L"显存 %.1f / %.1f GB",g->used/GiB,g->dedicated/GiB);
        else if(g&&g->haveShared)detail=fmt(L"共享 %.1f MB",g->shared/MiB);
        else detail=L"显存 —";
    }else detail=status.total?fmt(L"可用 %.1f GB",status.available/GiB):L"—";
    cv.text(detail,x+79,y,w-79,25,12,textMid,BODY,400,RIGHT);
}
static void drawSummary(){
    float gap=clip(cv.W*.046f,32.f,66.f);
    float cw=(cv.W-2*pad-2*gap)/3;
    cv.fill(0,56,cv.W,band-56,paper);
    for(int i=0;i<3;i++){
        float left=pad+i*(cw+gap);
        if(i)cv.vrule(left-gap*.5f,78,band-98,hair);
        figure(i,{left,56,cw,band-56});
    }
    cv.rule(0,band,cv.W);
}
