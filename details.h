#pragma once
#include "charts.h"
#include "process_actions.h"
#include "gaming.h"
static Box editBox;
static void tabs(){
    float x=pad,y=band+1,h=54,r=cv.W-pad;
    cv.fill(0,y,cv.W,cv.H-y,white);
    for(int i=0;i<2;i++){
        Hit id=i?CORES:PROCESSES;
        bool on=tab==i;
        hits.set(id,{x-3,y,i?116.f:90.f,h});
        Ink c=on||hot==id?red:textMid;
        cv.text(i?L"CPU 核心":L"进程",x,y,i?86.f:50.f,h,16,c,BODY,on?700:500);
        if(status.tick){
            int count=i?status.cores:(search[0]?filtered:status.procs);
            if(i||status.procOK)cv.text(fmt(L"%d",count),x+(i?80.f:42.f),y+1,47,h,13.2f,on?red:muted,TABULAR,500);
        }
        if(on)cv.fill(x,y+h-2,i?98.f:69.f,2.2f,red);
        x+=103;
    }
    if(!tab){
        float w=clip(cv.W*.225f,178.f,256.f);
        editBox={r-w,y+11,w,32};
        hits.set(SEARCH,editBox);
        if(cv.W>786)cv.text(L"右键进程可查看更多操作",r-w-225,y,208,54,11.7f,quiet,BODY,400,RIGHT);
        cv.round(r-w,y+11,w,32,5,GetFocus()==editor||hot==SEARCH?textMid:hair,1);
        cv.circle(r-w+16,y+25.8f,5.8f,muted,1.3f);
        cv.line(r-w+20,y+30,r-w+24,y+34,muted,1.35f);
        if(search[0]){hits.set(CLEAR,{r-29,y+11,29,32});cv.cross(r-15,y+27,3.7f,labelInk(CLEAR));}
        if(!IsWindowVisible(editor)&&!info) {
            cv.text(search[0]?search:L"搜索进程或 PID",r-w+33,y+11,w-60,32,12.4f,search[0]?ink:quiet);
        }
    }else{
        if(status.sensors.count){
            bool t=thermals;
            hotButton(CORE_LOAD,{r-165,y+11,78,32},!t);
            hotButton(CORE_THERM,{r-80,y+11,80,32},t);
            cv.text(L"利用率",r-165,y+11,78,32,13,!t?red:textMid,BODY,500,MID);
            cv.text(L"核心温度",r-80,y+11,80,32,13,t?red:textMid,BODY,500,MID);
        }else {
            int large=0,small=0;
            for(int i=0;i<status.cores;i++){
                if(status.core[i].efficiency>0)large++;else small++;
            }
            const wchar_t* detail=large&&small?fmt(L"性能核 %d     能效核 %d     逻辑处理器 %d",large,small,status.logical):
                   fmt(L"%d 个核心    %d 个逻辑处理器",status.cores,status.logical);
            cv.text(detail,r-340,y,340,h,12.5f,muted,BODY,400,RIGHT);
        }
    }
    cv.rule(0,section,cv.W);
}
static void drawScroll(int total,int view,int offset,float top,float area){
    barHeight=0;
    if(total<=view||area<20)return;
    hits.set(SCROLLBAR,{cv.W-16,top,16,area});
    barHeight=area;
    float h=mx(25.f,area*view/total);
    float t=top+(area-h)*offset/(total-view);
    thumb={cv.W-10,t,5,h};
    cv.round(thumb.x,thumb.y,thumb.w,thumb.h,2.5f,hot==SCROLLBAR||pressed==SCROLLBAR?muted:0xc4cac1);
}
static void table(){
    float y=section+1,w=cv.W-2*pad;
    float unit=mn(w*.191f,230.f),pid=mx(73.f,w*.105f),name=w-unit*3-pid;
    float col[]={pad,pad+name,pad+name+pid,pad+w-2*unit,pad+w-unit,pad+w};
    const wchar_t* title[]={L"进程名称",L"PID",L"CPU",L"内存",L"GPU"};
    cv.fill(0,y,cv.W,31,0xf6f7f3);
    for(int i=0;i<5;i++){
        float left=col[i],cw=col[i+1]-col[i];
        Hit id=(Hit)(HEAD_NAME+i);bool on=sortBy==id;
        hits.set(id,{left,y,cw,31});
        if(hot==id)cv.fill(left,y,cw,31,hoverFill);
        Ink c=on?red:muted;
        float rr=col[i+1]-(i==4?0:11.f);
        float tx=i==0?left+35:rr-cv.measure(title[i],12.4f,BODY,500);
        cv.text(title[i],tx,y,92,30,12.4f,c,BODY,500);
        if(on)cv.chevron(i?tx-11:tx+64,y+15,c,!reverseOrder);
    }
    cv.rule(0,y+30.5f,cv.W);
    float top=y+31;
    hits.set(PANE,{pad,top,w,cv.H-36-top});
    float maxCpu=0,maxGpu=0;U64 maxMem=0;
    for(int i=0;i<filtered;i++){
        auto& p=live.proc[rowIDs[i]];
        maxCpu=mx(maxCpu,p.cpu);maxGpu=mx(maxGpu,p.gpu);maxMem=mx(maxMem,p.memory);
    }
    int n=mn(filtered-first,visibleRows);
    shownRows.reset(top,rowHeight,n);
    for(int j=0;j<n;j++){
        int idx=j+first;
        auto& p=live.proc[rowIDs[idx]];
        float t=top+j*rowHeight;
        bool focus=(choosingRow||confirmEnd)&&target.pid==p.pid&&target.start==p.start;
        bool hover=focus||(hot==PANE&&mouseY>=t&&mouseY<t+rowHeight);
        if(hover)cv.fill(0,t,cv.W,rowHeight,focus?activeFill:0xf8f8f4);
        if(focus)cv.fill(0,t,3,rowHeight,red);
        if(j>0 && !hover)cv.rule(pad,t,w,fine);
        cv.text(fmt(L"%02d",idx+1),pad,t,33,rowHeight,12.3f,idx<3?red:quiet,TABULAR,500);
        cv.text(p.name,pad+35,t,name-38,rowHeight,13.6f,ink,BODY,500);
        cv.text(fmt(L"%lu",p.pid),col[1]+3,t,pid-14,rowHeight,13,muted,TABULAR,400,RIGHT);
        for(int k=0;k<3;k++){
            Ink c=k==0?red:k==1?umber:teal;
            float xx=col[k+2],rr=col[k+3]-(k==2?0:11.f);
            float ratio=0;
            const wchar_t* v=L"—";
            if(k==0){v=pct(p.cpu,1); if(maxCpu>0)ratio=p.cpu/maxCpu;}
            if(k==1){v=memSize(p.memory);if(maxMem>0)ratio=(float)((double)p.memory/maxMem);}
            if(k==2){v=pct(p.gpu,1);if(maxGpu>0)ratio=p.gpu/maxGpu;}
            float room=rr-xx-(k==1?90.f:79.f);
            if(room>=19){
                float mid=t+rowHeight*.5f;
                cv.round(xx+14,mid-1.5f,room,3,1.45f,0xebeee9);
                if(ratio>.0001f)
                    cv.round(xx+14,mid-1.5f,mx(1.5f,room*ratio),3,1.45f,mix(c,white,36));
            }
            bool key=sortBy==(Hit)(HEAD_CPU+k);
            cv.text(v,xx+4,t,rr-xx-4,rowHeight,13.8f,(key&&ratio>0)?c:ink,TABULAR,key?600:400,RIGHT);
        }
    }
    if(!n){
        const wchar_t* text=!status.tick?L"正在读取进程…":!status.procOK?(paused?L"继续采样后更新进程":L"等待读取进程"):L"没有匹配的进程";
        cv.text(text,pad,top,w,rowHeight*visibleRows,15,muted,BODY,400,MID);
    }
    drawScroll(filtered,visibleRows,first,top+4,rowHeight*visibleRows-8);
}
static void coreGrid(){
    auto& s=status;auto& sensors=s.sensors;
    bool temps=thermals&&sensors.count;
    float y=section+1,w=cv.W-2*pad;
    int count=temps?sensors.count:s.cores;
    if(count<=0){cv.text(L"等待核心数据",pad,y,w,120,14,muted,BODY,400,MID);return;}
    float avail=cv.H-y-36;
    int cols=w<720?6:w>=1120?8:6;
    int rows=(count+cols-1)/cols;
    if(avail<234 && count>18)cols=8;
    rows=(count+cols-1)/cols;
    int shown=mn(rows,mx(1,(int)((avail-43)/47)));
    coreMax=mx(0,rows-shown);coreScroll=clip(coreScroll,0,coreMax);
    float rowH=mn(95.f,(avail-46)/shown),cw=w/cols;
    float top=y+9;
    hits.set(PANE,{pad,top,w,avail-10});
    for(int j=0;j<shown;j++){
        for(int i=0;i<cols;i++){
            int id=(j+coreScroll)*cols+i;
            if(id>=count)break;
            float x=pad+i*cw,t=top+j*rowH,gap=cw>118?13:9;
            bool hover=hot==PANE&&Box{x,t,cw,rowH}.has(mouseX,mouseY);
            if(hover)cv.fill(x+1,t+1,cw-2,rowH-2,paper);
            if(j)cv.rule(x,t,cw,fine);
            if(i)cv.vrule(x,t+6,rowH-12,hair);
            const wchar_t* label=temps?sensors.label[id]:s.core[id].label;
            float reading=temps?sensors.value[id]:s.coreLoad[id];
            Ink c=temps?(id==sensors.hottest?red:umber):(label[0]==L'E'?teal:red);
            cv.text(label,x+gap,t+rowH*.1f,cw-2*gap,rowH*.34f,11.8f,c,BODY,500);
            float valSize=rowH>57?17.f:14.f;
            cv.text(temps?celsius(reading):pct(reading),x+gap,t+rowH*.36f,cw-2*gap,rowH*.39f,valSize,ink,TABULAR,600);
            if(!temps && cw>110 && s.coreGHz[id]>0)
                cv.text(fmt(L"%.2f GHz",s.coreGHz[id]),x+gap+40,t+rowH*.4f,cw-2*gap-40,rowH*.33f,10.7f,muted,TABULAR,400,RIGHT);
            float u=t+rowH*.81f;
            cv.round(x+gap,u,cw-2*gap,3,1.5f,hair);
            if(reading>0)cv.round(x+gap,u,(cw-2*gap)*mn(100.f,reading)*.01f,3,1.5f,c);
        }
    }
    float by=top+shown*rowH+4;
    cv.rule(pad,by,w);
    const wchar_t* msg;
    if(temps){
        msg=fmt(L"%ls    ·    最热的核心   %ls    %ls",sensors.source==TEMP_HWI?L"HWiNFO":L"Core Temp",
          sensors.label[sensors.hottest],celsius(sensors.high));
    }else if(sensors.count){
        msg=fmt(L"按 Windows 核心编号排列     ·     最高核心温度 %ls",celsius(sensors.high));
    }else msg=s.tempSource==TEMP_ATK?L"华硕提供一个 CPU 温度。此处显示各核心利用率，频率为采样期间的估算值。":
                 L"此处显示各核心利用率。未读取到单独的核心温度。";
    cv.text(msg,pad,by,w-145,31,11.8f,muted);
    cv.text(fmt(L"%d 个线程",s.threads),pad+w-135,by,135,31,11.8f,muted,BODY,400,RIGHT);
    drawScroll(rows,shown,coreScroll,top+4,shown*rowH-8);
}
static void footer(){
    float w=cv.W,y=cv.H-36;
    cv.fill(0,y,w,36,paper);cv.rule(0,y,w);
    cv.circle(pad+3,y+18,3.1f,paused?umber:green);
    cv.text(!status.tick?L"正在采样":fmt(L"%ls  %ls",paused?L"暂停于":L"更新于",timeOf(status.local)),pad+14,y,132,36,11.6f,muted);
    cv.vrule(pad+139,y+11,14);
    Box action={pad+147,y+5,153,26};
    hotButton(VIEW_TREND,action);
    cv.text(fmt(L"近 %d 秒 · %ls曲线",history.span(),showUsage?L"利用率":L"温度"),action.x+8,y,128,36,11.7f,labelInk(VIEW_TREND));
    cv.line(action.x+134,y+15,action.x+144,y+15,muted,1);
    cv.line(action.x+141,y+12,action.x+144,y+15,muted,1);
    cv.line(action.x+134,y+21,action.x+144,y+21,muted,1);
    cv.line(action.x+134,y+21,action.x+137,y+24,muted,1);
    float right=w-pad;
    if(status.ownRam>0){
        float rs=right-114;
        cv.text(fmt(L"本程序  %.1f MB",status.ownRam),rs-124,y,124,36,11.7f,muted,BODY,400,RIGHT);
    }
    cv.vrule(right-96,y+11,14);
    hotButton(SENSOR_INFO,{right-84,y+5,88,26});
    cv.circle(right-71,y+18,6.25f,labelInk(SENSOR_INFO),1.2f);
    cv.circle(right-71,y+15.2f,.9f,labelInk(SENSOR_INFO));
    cv.line(right-71,y+17.4f,right-71,y+21,labelInk(SENSOR_INFO),1.25f);
    cv.text(L"数据说明",right-57,y,57,36,11.8f,labelInk(SENSOR_INFO),BODY,400,RIGHT);
}
static void aboutOverlay(){
    cv.flush();
    for(int j=0;j<cv.width*cv.height;j++)cv.pixels[j]=mix(cv.pixels[j],0x141e19,76);
    float w=mn(588.f,cv.W-55),h=504.f,x=(cv.W-w)/2,y=(cv.H-h)/2;
    cv.round(x,y,w,h,10,sheet);cv.round(x,y,w,h,10,hair,1);
    cv.text(L"数据说明",x+27,y+14,160,47,21,ink,SONG,650);
    cv.text(L"System Monitor   /   1.2",x+139,y+18,250,42,15,muted,ITALIC);
    cv.rule(x+27,y+65,w-54);
    hits.clear();
    hotButton(DISMISS,{x+w-48,y+16,32,32});cv.cross(x+w-32,y+32,4.5f,textMid);
    const wchar_t* a=status.tempSource==TEMP_ATK?L"华硕固件提供一个 CPU 温度，不能代表每个核心。":
       status.tempSource==TEMP_NONE?L"未读到 CPU 温度，界面会保留横线。":
       (status.sensors.package>0?L"HWiNFO 提供 CPU 封装温度。":L"当前显示传感器报告的最高核心温度。");
    const wchar_t* b=status.sensors.count?fmt(L"%ls 已提供 %d 个核心温度，可在「CPU 核心」里查看。",
                status.sensors.source==TEMP_HWI?L"HWiNFO":L"Core Temp",status.sensors.count):
      L"若已运行 Core Temp 或开启 HWiNFO 共享内存，可自动读取分核温度。";
    const wchar_t* labels[]={L"处理器",L"温度",L"显卡",L"内存",L"曲线",L"游戏"};
    const wchar_t* one[]={L"利用率为采样期间处理器忙碌时间的占比，按整机算力折算。",a,
       L"温度由显卡驱动报告。利用率取所选显卡最忙的引擎。",
       L"内存按 Windows 可使用的物理容量计算。进程列显示专用工作集。",
       L"最多展示最近 60 秒的读数。峰值取自这段时间的采样点。",
       L"「自动」优先读系统计数器，游戏无读数时尝试 Windows 事件和 FrameView。"};
    const wchar_t* two[]={L"频率根据 Windows 性能计数器估算。空闲核心可能暂无读数。",b,
       L"点 GPU 标题切换显卡。显存按 Windows 统计，驱动预留空间不计入。",
       L"页脚显示本程序的总工作集。表格中各列的条长相对该列最大值。",
       L"悬停查看采样时刻和占用最高的进程。退出后清空，不写入日志。",
       L"「轻量」只用系统计数器。「逐帧」会多占内存，可查看 1% Low。"};
    for(int i=0;i<6;i++){
        float yy=y+77+i*61;
        cv.text(labels[i],x+27,yy,79,24,13.2f,red,BODY,600);
        cv.text(one[i],x+107,yy,w-126,24,12.6f,ink);
        cv.text(two[i],x+107,yy+23,w-126,24,12.4f,muted);
    }
    cv.rule(x+27,y+h-58,w-54);
    cv.text(L"空格  暂停       Ctrl + G  游戏模式       Ctrl + M  迷你窗       Ctrl + F  搜索",x+27,y+h-54,w-54,46,12.2f,textMid);
}
static void drawContents(){
    layout();hits.clear();
    if(gaming)drawGame();
    else if(mini)drawMini();
    else{
        cv.fill(0,0,cv.W,cv.H,white);
        drawTop();drawSummary();tabs();
        if(tab)coreGrid();else table();
        footer();
        chartHover();
        if(info)aboutOverlay();
        if(confirmEnd)drawConfirmEnd();
        drawNotice();
    }
    cv.flush();
}
