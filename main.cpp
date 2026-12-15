#include "details.h"
#include <shellapi.h>

static UINT getDpi(HWND w){UINT d=w?GetDpiForWindow(w):GetDpiForSystem();return d?d:96;}
static int dp(float u){return iround(u*zoom);}
static void syncEdit(){
    if(!editor)return;
    if(mini||tab||info||confirmEnd){ShowWindow(editor,SW_HIDE);return;}
    if(IsWindowVisible(editor)){
        int h=dp(23);
        SetWindowPos(editor,nullptr,dp(editBox.x+33),dp(editBox.y+5),dp(editBox.w-62),h,SWP_NOZORDER|SWP_NOACTIVATE);
        SendMessageW(editor,WM_SETFONT,(WPARAM)cv.fonts.get(BODY,dp(12.4f)),TRUE);
    }
}
static void editStart(){
    if(mini||info)return;
    if(tab){tab=0;filterRows();repaint();UpdateWindow(window);}
    ShowWindow(editor,SW_SHOW);syncEdit();SetFocus(editor);SendMessageW(editor,EM_SETSEL,0,-1);
}
static void editEnd(){
    if(!editor)return;
    if(GetFocus()==editor)SetFocus(window);
    ShowWindow(editor,SW_HIDE);repaint();
}
static void togglePause(){
    paused=!paused;history.cut=true;setSampling();repaint();
}
static void togglePin(){
    pins[mini]=!pins[mini];
    SetWindowPos(window,pins[mini]?HWND_TOPMOST:HWND_NOTOPMOST,0,0,0,0,SWP_NOSIZE|SWP_NOMOVE|SWP_NOACTIVATE);
    repaint();
}
static void changeTab(int page){
    editEnd();tab=page;thermals=false;coreScroll=0;
    if(!tab)filterRows();repaint();
}
static RECT workArea(HMONITOR m){
    MONITORINFO info={}; info.cbSize=sizeof(info); GetMonitorInfoW(m,&info);return info.rcWork;
}
static RECT fitWindow(RECT target,RECT screen){
    int w=mn(target.right-target.left,screen.right-screen.left);
    int h=mn(target.bottom-target.top,screen.bottom-screen.top);
    LONG x=clip<LONG>(target.left,screen.left,screen.right-w),y=clip<LONG>(target.top,screen.top,screen.bottom-h);
    return RECT{x,y,x+w,y+h};
}
static bool resumePause=false;
static void returnToPanel(){
    if(gaming){
        endGameRead();
        paused=resumePause;
    }
    if(mini){
        GetWindowRect(window,gaming?&gameFrame:&miniFrame);
        mini=gaming=false;
        SetWindowLongPtrW(window,GWL_STYLE,GetWindowLongPtrW(window,GWL_STYLE)|WS_THICKFRAME|WS_MAXIMIZEBOX);
        RECT pos=fitWindow(savedFrame,workArea(MonitorFromRect(&savedFrame,MONITOR_DEFAULTTONEAREST)));
        SetWindowPos(window,pins[0]?HWND_TOPMOST:HWND_NOTOPMOST,pos.left,pos.top,pos.right-pos.left,pos.bottom-pos.top,SWP_FRAMECHANGED|SWP_NOACTIVATE);
        if(wasMaximized)ShowWindow(window,SW_MAXIMIZE);
    }
    hot=pressed=NONE;mouseX=mouseY=-100;
    setSampling();repaint();
}
static void smallMode(bool play,const ProcessRow* pin){
    info=false;editEnd();
    if(IsIconic(window))ShowWindow(window,SW_RESTORE);
    if(mini&&gaming==play){returnToPanel();return;}
    if(!mini){
        wasMaximized=IsZoomed(window);
        if(wasMaximized)ShowWindow(window,SW_RESTORE);
        GetWindowRect(window,&savedFrame);
    }else if(gaming){
        GetWindowRect(window,&gameFrame);
        endGameRead();paused=resumePause;
    }else GetWindowRect(window,&miniFrame);
    mini=true;gaming=play;
    if(gaming){resumePause=paused;paused=false;}
    RECT pos=gaming?gameFrame:miniFrame;
    if(!pos.right){
        if(gaming){
            RECT a=workArea(MonitorFromRect(&savedFrame,MONITOR_DEFAULTTONEAREST));
            pos.left=a.left+dp(16);pos.top=a.top+dp(16);
        }else{pos.top=savedFrame.top;pos.left=savedFrame.right-dp(miniW);}
    }
    pos.right=pos.left+dp(smallWidth());pos.bottom=pos.top+dp(smallHeight());
    SetWindowLongPtrW(window,GWL_STYLE,GetWindowLongPtrW(window,GWL_STYLE)&~(WS_THICKFRAME|WS_MAXIMIZEBOX));
    pos=fitWindow(pos,workArea(MonitorFromRect(&pos,MONITOR_DEFAULTTONEAREST)));
    hot=pressed=NONE;mouseX=mouseY=-100;
    SetWindowPos(window,(play||pins[1])?HWND_TOPMOST:HWND_NOTOPMOST,pos.left,pos.top,pos.right-pos.left,pos.bottom-pos.top,SWP_FRAMECHANGED|SWP_NOACTIVATE);
    if(play)startGameRead(pin);
    setSampling();repaint();
}
static void switchMode(){smallMode(false,nullptr);}
static void enterGame(const ProcessRow* fixed){smallMode(true,fixed);}
// Read-only launch shortcut for an already running game. Capture its creation
// time and re-check on attachment just as for a row in the process list.
static void enterGameByPid(const wchar_t* arg){
    if(*arg<L'1'||*arg>L'9')return;
    wchar_t* end=nullptr;
    U64 raw=wcstoull(arg,&end,10);
    if(!end||*end||raw<=4||raw>0xffffffffull||raw==GetCurrentProcessId())return;
    ProcessRow row={};row.pid=(DWORD)raw;
    HANDLE h=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,FALSE,row.pid);
    FILETIME t[4]={};
    if(h&&GetProcessTimes(h,t,t+1,t+2,t+3))row.start=fileTicks(t[0]);
    enterGame(&row);
    if(h)CloseHandle(h);
}
static void leaveGame(){if(gaming)returnToPanel();}
#include "menu.h"
static void activate(Hit id){
    if(info&&id!=DISMISS)return;
    if(confirmEnd){
        if(id==END_CANCEL)resumePanel();
        else if(id==END_NOW)endSelected();
        return;
    }
    switch(id){
        case GAME_MODE:if(gaming)leaveGame();else enterGame(nullptr);return;
        case GAME_MENU:choose(id);return;
        case GAME_AUTO:case GAME_LIGHT:case GAME_DETAILED:{
            FrameMode next=id==GAME_AUTO?FRAME_AUTO:id==GAME_LIGHT?FRAME_LIGHT:FRAME_DETAIL;
            if(gaming&&(next!=frameMode.mode||frameView.state!=FR_READY))selectSource(next,true);
            return;
        }
        case GAME_LOCK:
            if(targetMode==PIN_PROCESS)setGameTarget(nullptr);
            else if(gameView.pid)setGameTarget(&gameView);
            else choose(GAME_MENU);
            return;
        case CLOSE_APP:PostMessageW(window,WM_CLOSE,0,0);return;
        case MINIMIZE:ShowWindow(window,SW_MINIMIZE);return;
        case MAXIMIZE:if(!mini)ShowWindow(window,IsZoomed(window)?SW_RESTORE:SW_MAXIMIZE);return;
        case MINI_MODE:switchMode();return;
        case PIN:togglePin();return;
        case PAUSE:togglePause();return;
        case INTERVAL:case MENU_BUTTON:choose(id);return;
        case GPU_CHOICE:if(!paused)choose(id);return;
        case PROCESSES:changeTab(0);return;
        case CHIP_CPU:case CORES:changeTab(1);return;
        case HEAD_NAME:case HEAD_PID:case HEAD_CPU:case HEAD_MEM:case HEAD_GPU:
            reverseOrder=id==sortBy?!reverseOrder:(id!=HEAD_NAME&&id!=HEAD_PID);
            sortBy=id;first=0;filterRows();break;
        case SEARCH:editStart();return;
        case CLEAR:SetWindowTextW(editor,L"");editEnd();break;
        case CORE_THERM:thermals=true;coreScroll=0;break;
        case CORE_LOAD:thermals=false;coreScroll=0;break;
        case SENSOR_INFO:editEnd();info=true;hot=NONE;break;
        case DISMISS:info=false;hot=NONE;break;
        case PLOT_CPU:case PLOT_GPU:case VIEW_TREND:showUsage=!showUsage;break;
        default:break;
    }
    repaint();
}
static bool commandKey(WPARAM key,bool ctrl){
    if(menu.hwnd)return menuKey(key);
    if(confirmEnd){
        if(key==VK_ESCAPE||key==VK_RETURN)resumePanel();
        return true;
    }
    if(holdingRight)return true;
    if(!info&&(key==VK_APPS||(key==VK_F10&&(GetKeyState(VK_SHIFT)&0x8000)))){choose(MENU_BUTTON);return true;}
    if(!info&&ctrl&&key=='G'){activate(GAME_MODE);return true;}
    if(gaming){
        if(key==VK_ESCAPE)leaveGame();
        else if(ctrl&&key=='M')switchMode();
        else if(ctrl&&key=='F'){leaveGame();editStart();}
        return true;
    }
    if(key==VK_ESCAPE){
        if(info)activate(DISMISS);
        else if(GetFocus()==editor||search[0]){SetWindowTextW(editor,L"");editEnd();}
        else if(mini)switchMode();else if(tab)changeTab(0);
        return true;
    }
    if(key==VK_F1 && !mini){activate(info?DISMISS:SENSOR_INFO);return true;}
    if(info)return false;
    if(ctrl&&(key=='T'||key=='M'||key=='F')){
        if(key=='T')togglePin();
        else if(key=='M')switchMode();
        else {if(mini)switchMode();editStart();}
        return true;
    }
    if(GetFocus()==editor)return false;
    if(key==VK_SPACE){togglePause();return true;}
    if(mini)return false;
    if(key==VK_TAB || key==VK_LEFT||key==VK_RIGHT){changeTab(1-tab);return true;}
    if(key==VK_HOME||key==VK_END||key==VK_DOWN||key==VK_UP||key==VK_PRIOR||key==VK_NEXT){
        int& offset=tab?coreScroll:first;int upper=tab?coreMax:mx(0,filtered-visibleRows);
        int add=key==VK_NEXT?visibleRows:key==VK_PRIOR?-visibleRows:key==VK_UP?-1:1;
        offset=key==VK_HOME?0:key==VK_END?upper:clip(offset+add,0,upper);
        repaint();return true;
    }
    return false;
}
static void scroller(float y){
    if(barHeight<=thumb.h)return;
    float ratio=(y-grip-hits.rect[SCROLLBAR].y)/(barHeight-thumb.h);
    int m=tab?coreMax:mx(0,filtered-visibleRows);
    int& offset=tab?coreScroll:first;offset=iround(clip(ratio,0.f,1.f)*m);
    repaint();
}
static void pointer(float x,float y){
    Hit was=hot;float oldX=mouseX,oldY=mouseY;
    mouseX=x;mouseY=y;hot=hits.at(x,y);
    if(pressed==SCROLLBAR){scroller(y);return;}
    if(hot!=was || (hot>=PLOT_CPU&&hot<=PLOT_RAM&&fabsf(x-oldX)>.3f) ||
       (hot==PANE&&(tab||int((y-section-32)/rowHeight)!=int((oldY-section-32)/rowHeight))))repaint();
}
static bool paintTo(HDC dst,bool printing=false){
    RECT b;GetClientRect(window,&b);
    if(!cv.resize(b.right,b.bottom,zoom))return false;
    drawContents();
#ifdef METER_TEST
    static DWORD painted=0;
    SetPropW(window,L"PaintTotal",(HANDLE)(ULONG_PTR)++painted);
#endif
    if(!printing)syncEdit();
    BitBlt(dst,0,0,b.right,b.bottom,cv.dc,0,0,SRCCOPY);
    cv.dirty=true;return true;
}
#ifdef METER_TEST
static LRESULT saveImage(Canvas& bitmap){
            wchar_t path[MAX_PATH];GetModuleFileNameW(nullptr,path,MAX_PATH);
            wchar_t* base=wcsrchr(path,L'\\');if(!base)return 0;
            wcscpy(base+1,L"test.bmp");
            auto* image=_wfopen(path,L"wb");if(!image)return 0;
            DWORD bytes=4*bitmap.width*bitmap.height;
            BITMAPFILEHEADER bf={0x4d42,bytes+54,0,0,54};
            BITMAPINFOHEADER bi={sizeof(bi),bitmap.width,-bitmap.height,1,32,BI_RGB,bytes,0,0,0,0};
            fwrite(&bf,sizeof(bf),1,image);fwrite(&bi,sizeof(bi),1,image);
            fwrite(bitmap.pixels,1,bytes,image);fclose(image);return bytes;
}
#endif
static LRESULT CALLBACK wndProc(HWND h,UINT msg,WPARAM wp,LPARAM lp){
    switch(msg){
        case WM_NCCALCSIZE:
            if(wp && IsZoomed(h)){
                auto* p=(NCCALCSIZE_PARAMS*)lp;
                p->rgrc[0]=workArea(MonitorFromRect(&p->rgrc[0],MONITOR_DEFAULTTONEAREST));
            }
            return 0;
        case WM_GETMINMAXINFO:{
            auto* a=(MINMAXINFO*)lp;
            HMONITOR m=MonitorFromWindow(h,MONITOR_DEFAULTTONEAREST);
            MONITORINFO b={};b.cbSize=sizeof(b);GetMonitorInfoW(m,&b);
            RECT r=b.rcWork;
            a->ptMaxPosition={r.left-b.rcMonitor.left,r.top-b.rcMonitor.top};
            a->ptMaxSize={r.right-r.left,r.bottom-r.top};
            a->ptMinTrackSize={mn<LONG>(dp(mini?smallWidth():740),r.right-r.left),mn<LONG>(dp(mini?smallHeight():564),r.bottom-r.top)};
            if(mini)a->ptMaxTrackSize=a->ptMinTrackSize;
            return 0;
        }
        case WM_CREATE:{
            window=h;zoom=getDpi(h)/96.f;
            int corner=2;DwmSetWindowAttribute(h,33,&corner,sizeof(corner));
            MARGINS margins={1,1,1,1};DwmExtendFrameIntoClientArea(h,&margins);
            editor=CreateWindowExW(0,L"EDIT",L"",WS_CHILD|ES_AUTOHSCROLL,0,0,1,1,h,(HMENU)1001,GetModuleHandleW(nullptr),nullptr);
            if(editor){
                SetWindowSubclass(editor,editProc,1,0);
                SendMessageW(editor,EM_SETLIMITTEXT,95,0);
                SendMessageW(editor,EM_SETCUEBANNER,TRUE,(LPARAM)L"搜索进程或 PID");
            }
            editBrush=CreateSolidBrush(gdiColor(white));
            return 0;
        }
        case WM_CTLCOLOREDIT:
            SetBkColor((HDC)wp,gdiColor(white));SetTextColor((HDC)wp,gdiColor(ink));return (LRESULT)editBrush;
        case WM_COMMAND:
            if((HWND)lp==editor){
                if(HIWORD(wp)==EN_CHANGE){
                    GetWindowTextW(editor,search,100);first=0;filterRows();repaint();
                }else if(HIWORD(wp)==EN_KILLFOCUS){ShowWindow(editor,SW_HIDE);repaint();}
            }
            return 0;
        case WM_NCHITTEST:{
            POINT p={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};ScreenToClient(h,&p);
            RECT b;GetClientRect(h,&b);
            int x=p.x,y=p.y;
            if(info||confirmEnd)return HTCLIENT;
            if(!mini&&!IsZoomed(h)){
                int s=dp(5);bool a=x<s,c=x>=b.right-s,d=y<s,e=y>=b.bottom-s;
                if(d)return a?HTTOPLEFT:c?HTTOPRIGHT:HTTOP;
                if(e)return a?HTBOTTOMLEFT:c?HTBOTTOMRIGHT:HTBOTTOM;
                if(a)return HTLEFT;if(c)return HTRIGHT;
            }
            Hit id=hits.at(x/zoom,y/zoom);
            if(id==NONE&&(mini||y<dp(header())))return HTCAPTION;
            return HTCLIENT;
        }
        case WM_NCLBUTTONDBLCLK:
            if(wp==HTCAPTION){if(mini)returnToPanel();else activate(MAXIMIZE);return 0;}break;
        case WM_NCRBUTTONDOWN:if(wp==HTCAPTION)return 0;break;
        case WM_NCRBUTTONUP:if(wp==HTCAPTION){choose(MENU_BUTTON);return 0;}break;
        case WM_RBUTTONDOWN:{
            if(info||confirmEnd||menu.hwnd||pressed!=NONE)return 0;
            float x=GET_X_LPARAM(lp)/zoom,y=GET_Y_LPARAM(lp)/zoom;
            choosingRow=shownRows.at(x,y,target);
            holdingRight=true;
            if(GetFocus()==editor)editEnd();
            SetCapture(h);repaint();return 0;
        }
        case WM_RBUTTONUP:{
            if(info||confirmEnd||menu.hwnd)return 0;
            bool hit=choosingRow&&holdingRight;holdingRight=false;
            if(GetCapture()==h)ReleaseCapture();
            POINT at={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
            RECT r;GetClientRect(h,&r);
            if(!PtInRect(&r,at)){resumePanel();return 0;}
            ClientToScreen(h,&at);
            popup(hit?TASK_LIST:gaming?HUD_LIST:MAIN_LIST,at);return 0;
        }
        case WM_ACTIVATEAPP:
            if(!wp){closeMenu();if(holdingRight)resumePanel();}
            break;
        case WM_CANCELMODE:closeMenu();if(holdingRight)resumePanel();break;
        case WM_NCMOUSEMOVE:if(hot!=NONE&&pressed==NONE){hot=NONE;repaint();}break;
        case WM_SETCURSOR:
            if(LOWORD(lp)==HTCLIENT){
                Hit id=hot;
                bool hand=id!=NONE && id!=SCROLLBAR && id!=PANE&&id!=PLOT_RAM;
                SetCursor(LoadCursorW(nullptr,id==SEARCH?IDC_IBEAM:hand?IDC_HAND:IDC_ARROW));return TRUE;
            }break;
        case WM_MOUSEMOVE:{
            if(!tracking&&IsWindowVisible(h)){TRACKMOUSEEVENT tr={sizeof(tr),TME_LEAVE,h,0};tracking=TrackMouseEvent(&tr)!=FALSE;}
            pointer(GET_X_LPARAM(lp)/zoom,GET_Y_LPARAM(lp)/zoom);return 0;
        }
        case WM_MOUSELEAVE:tracking=false;if(pressed==NONE)pointer(-100,-100);return 0;
        case WM_LBUTTONDOWN:case WM_LBUTTONDBLCLK:{
            if(menu.hwnd){closeMenu();return 0;}
            if(holdingRight)return 0;
            pointer(GET_X_LPARAM(lp)/zoom,GET_Y_LPARAM(lp)/zoom);
            if(info&&hot==NONE){
                if(fabsf(mouseX-cv.W*.5f)>294||fabsf(mouseY-cv.H*.5f)>252)activate(DISMISS);
                return 0;
            }
            if(hot!=SEARCH&&GetFocus()==editor)editEnd();
            if(confirmEnd&&hot==END_NOW&&
               (msg==WM_LBUTTONDBLCLK||GetTickCount64()-confirmationTime<320))return 0;
            pressed=hot;
            if(pressed!=NONE)SetCapture(h);
            if(pressed==SCROLLBAR){
                grip=mouseY>=thumb.y&&mouseY<thumb.bottom()?mouseY-thumb.y:thumb.h*.5f;
                scroller(mouseY);
            }
            repaint();return 0;
        }
        case WM_LBUTTONUP:{
            pointer(GET_X_LPARAM(lp)/zoom,GET_Y_LPARAM(lp)/zoom);
            Hit id=pressed;pressed=NONE;if(GetCapture()==h)ReleaseCapture();
            if(hot==id&&id!=NONE)activate(id);
            repaint();return 0;
        }
        case WM_CAPTURECHANGED:if(holdingRight)resumePanel();pressed=NONE;repaint();return 0;
        case WM_MOUSEWHEEL:{
            if(info||mini||confirmEnd||choosingRow||menu.hwnd)return 0;
            static int rem=0;rem+=GET_WHEEL_DELTA_WPARAM(wp);
            int d=rem/WHEEL_DELTA;rem-=d*WHEEL_DELTA;
            if(tab)coreScroll=clip(coreScroll-d,0,coreMax);
            else first=clip(first-d*3,0,mx(0,filtered-visibleRows));
            repaint();return 0;
        }
        case WM_DPICHANGED:{
            closeMenu();
            zoom=HIWORD(wp)/96.f;auto* r=(RECT*)lp;
            SetWindowPos(h,nullptr,r->left,r->top,mini?dp(smallWidth()):r->right-r->left,mini?dp(smallHeight()):r->bottom-r->top,SWP_NOZORDER|SWP_NOACTIVATE);
            repaint();return 0;
        }
        case WM_DISPLAYCHANGE:case WM_DEVICECHANGE:setSampling(true);return 0;
        case WM_POWERBROADCAST:
            if(wp==PBT_APMRESUMEAUTOMATIC || wp==PBT_APMRESUMESUSPEND){history.cut=true;setSampling(true);}
            return TRUE;
        case WM_SIZE:
            if(wp==SIZE_MINIMIZED)cv.release();
            else repaint();
            if(window)setSampling();
            return 0;
        case WM_ERASEBKGND:return 1;
        case WM_PAINT:{
            PAINTSTRUCT ps={};HDC dst=BeginPaint(h,&ps);
            if(!IsIconic(h))paintTo(dst);
            EndPaint(h,&ps);return 0;
        }
        case WM_PRINTCLIENT:paintTo((HDC)wp,true);return 0;
        case WM_HOTKEY:
            if(gaming&&wp==PASS_HOTKEY){closeMenu();setPassThrough(!passThrough);}
            return 0;
        case WM_TIMER:
            if(wp==NOTICE_TIMER){KillTimer(h,NOTICE_TIMER);noticeText[0]=0;repaint();}
            if(wp==HUD_TIMER&&gaming)gameTick();
            return 0;
        case WM_METER:
            if(!paused&&!choosingRow&&!confirmEnd&&poller.fetch(live)){
                if(!status.sensors.count)thermals=false;
                history.push(live,interval);if(!mini&&!tab)filterRows();
                if(!IsIconic(h))repaint();
            }
            return 0;
        case WM_CLOSE:closeMenu();if(gaming)endGameRead();DestroyWindow(h);return 0;
        case WM_DESTROY:closed=true;PostQuitMessage(0);return 0;
#ifdef METER_TEST
        case WM_APP+100:if(wp<HIT_MAX)activate((Hit)wp);return 1;
        case WM_APP+101:if(wp==1||wp==2||wp==5){interval=(int)wp;setSampling();}return 1;
        case WM_APP+102:return (LRESULT)(history.n+1000*filtered+10000000*tab);
        case WM_APP+103:if(wp>=96&&wp<=240){zoom=(float)wp/96;repaint();}return 1;
        case WM_APP+104:if(wp<8){gpuChoice=(int)wp;setSampling();}return 1;
        case WM_APP+105:return (LRESULT)(status.tick);
        case WM_APP+107:return (LRESULT)(status.cpu*100);
        case WM_APP+108:return (LRESULT)(status.ram*100);
        case WM_APP+109:return (LRESULT)(status.temp*100);
        case WM_APP+110:return selected(status)?(LRESULT)(selected(status)->temp*100):-1;
        case WM_APP+111:return (LRESULT)status.procs;
        case WM_APP+112:return (LRESULT)(filtered?live.proc[rowIDs[first]].pid:0);
        case WM_APP+113:return (LRESULT)(status.cores);
        case WM_APP+114:return (LRESULT)(status.sensors.count);
        case WM_APP+115:return (LRESULT)(status.gpuIndex);
        case WM_APP+116:return (LRESULT)(status.ghz*100);
        case WM_APP+117:return (LRESULT)sortBy;
        case WM_APP+118:return (LRESULT)first;
        case WM_APP+119:return (LRESULT)(tab|(mini<<1)|(paused<<2)|(showUsage<<3)|(info<<4)|(pins[mini]<<5));
        case WM_APP+120:return selected(status)?(LRESULT)(selected(status)->load*100):-1;
        case WM_APP+121: return (LRESULT)hot;
        case WM_APP+122: return (LRESULT)(history.n);
        case WM_APP+123: return (LRESULT)(filtered);
        case WM_APP+124: return (LRESULT)GetPropW(h,L"PaintTotal");
        case WM_APP+125:{
            RECT r;GetClientRect(h,&r);if(!cv.resize(r.right,r.bottom,zoom))return 0;
            drawContents();return 1;
        }
        case WM_APP+126:return (LRESULT)menu.hwnd;
        case WM_APP+127:return target.pid;
        case WM_APP+128:return confirmEnd;
        case WM_APP+129:return gaming;
        case WM_APP+130:return gameView.pid;
        case WM_APP+131:return (LRESULT)(frameView.fps*100);
        case WM_APP+132:return (LRESULT)(frameView.low*100);
        case WM_APP+133:return (LRESULT)(frameView.ms*100);
        case WM_APP+134:return targetMode==PIN_PROCESS;
        case WM_APP+135:return passThrough;
        case WM_APP+136:return menu.hwnd?(int)menu.kind:-1;
        case WM_APP+137:return (LRESULT)frameView.state;
        case WM_APP+138:return commandKey(wp,lp!=0);
        case WM_APP+139:return (LRESULT)(hotKeyOK);
        case WM_APP+140:return (LRESULT)menu.hotIndex;
        case WM_APP+141:return (LRESULT)(shownRows.top*100);
        case WM_APP+142:return (LRESULT)(shownRows.height*100);
        case WM_APP+143:return (LRESULT)noticeText[0];
        case WM_APP+145:return frameMode.perFrame;
        case WM_APP+148:return frameMode.mode;
        case WM_APP+149:return frameView.source;
        case WM_APP+150:testFront=(HWND)lp;return 1;
        case WM_APP+151:return status.watchPid==gameView.pid&&status.watchActive;
        case WM_APP+152:return (LRESULT)frameView.lastSample;
        case WM_APP+146:return (LRESULT)(frameView.average*100);
        case WM_APP+147:{
            if(!menu.hwnd||!cv.dc)return 0;
            drawContents();menu.draw(cv.dc);drawContents();
            RECT r;GetWindowRect(menu.hwnd,&r);
            POINT pt={r.left,r.top};ScreenToClient(h,&pt);
            BitBlt(cv.dc,pt.x,pt.y,menu.c.width,menu.c.height,menu.c.dc,0,0,SRCCOPY);
            GdiFlush();return saveImage(cv);
        }
        case WM_APP+144:{
            if(!menu.hwnd)return 0;
            menu.draw(cv.dc);
            menu.c.flush();return saveImage(menu.c);
        }
        case WM_APP+106:{
            RECT r;GetClientRect(h,&r);if(!cv.resize(r.right,r.bottom,zoom))return 0;
            drawContents();
            return saveImage(cv);
        }
#endif
    }
    return DefWindowProcW(h,msg,wp,lp);
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,LPWSTR args,int){
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32|LOAD_LIBRARY_SEARCH_USER_DIRS);
#ifdef WITH_FRAMEVIEW
    AddDllDirectory(L"C:\\Program Files\\NVIDIA Corporation\\FrameViewSDK\\bin");
#endif
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    HANDLE guard=CreateMutexW(nullptr,FALSE,LOCK_NAME);
    if(guard&&GetLastError()==ERROR_ALREADY_EXISTS){
        HWND other=FindWindowW(CLASS_NAME,nullptr);
        if(other){ShowWindow(other,IsIconic(other)?SW_RESTORE:SW_SHOW);SetForegroundWindow(other);}
        CloseHandle(guard);return 0;
    }
    INITCOMMONCONTROLSEX common={sizeof(common),ICC_STANDARD_CLASSES};InitCommonControlsEx(&common);
    WNDCLASSEXW cls={};cls.cbSize=sizeof(cls);cls.style=CS_DBLCLKS|CS_HREDRAW|CS_VREDRAW;
    cls.hInstance=instance;cls.lpfnWndProc=wndProc;cls.lpszClassName=CLASS_NAME;
    cls.hIcon=LoadIconW(instance,MAKEINTRESOURCEW(101));cls.hIconSm=(HICON)LoadImageW(instance,MAKEINTRESOURCEW(101),IMAGE_ICON,16,16,LR_DEFAULTCOLOR);
    cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    if(!RegisterClassExW(&cls))return 1;
    WNDCLASSEXW mc={sizeof(WNDCLASSEXW)};
    mc.style=CS_DROPSHADOW;mc.hInstance=instance;mc.lpfnWndProc=menuProc;
    mc.lpszClassName=MENU_CLASS;mc.hCursor=cls.hCursor;
    if(!RegisterClassExW(&mc))return 1;
    zoom=getDpi(nullptr)/96.f;
    POINT origin={};RECT area=workArea(MonitorFromPoint(origin,MONITOR_DEFAULTTOPRIMARY));
    int w=mn<int>(dp(910),area.right-area.left-dp(24)),h=mn<int>(dp(686),area.bottom-area.top-dp(24));
    int x=(area.left+area.right-w)/2,y=(area.top+area.bottom-h)/2;
    window=CreateWindowExW(WS_EX_APPWINDOW,CLASS_NAME,TITLE,WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,x,y,w,h,nullptr,nullptr,instance,nullptr);
    if(!window)return 2;
    status.temp=status.ram=status.cpu=status.ghz=-1;
    if(args&&(!lstrcmpiW(args,L"--mini")||!lstrcmpiW(args,L"/mini")))switchMode();
    if(args&&(!lstrcmpiW(args,L"--game")||!lstrcmpiW(args,L"/game")))enterGame(nullptr);
    else if(args&&!wcsncmp(args,L"--game-pid ",11))enterGameByPid(args+11);
    setSampling();
    if(!poller.start(window)){MessageBoxW(window,L"无法启动采样。请关闭程序后重试。",TITLE,MB_OK|MB_ICONERROR);return 3;}
#ifndef METER_TEST
    ShowWindow(window,gaming?SW_SHOWNOACTIVATE:SW_SHOWNORMAL);UpdateWindow(window);
#endif
    MSG m;
    while(GetMessageW(&m,nullptr,0,0)>0){
        if(m.message==WM_KEYDOWN){
            bool ctrl=(GetKeyState(VK_CONTROL)&0x8000)!=0;
            if(commandKey(m.wParam,ctrl))continue;
            if(m.hwnd==editor&&m.wParam==VK_RETURN){editEnd();continue;}
        }
        TranslateMessage(&m);DispatchMessageW(&m);
    }
    poller.end();finishFrameWorker();cv.release();cv.fonts.freeAll();menu.c.release();menu.c.fonts.freeAll();
    if(editBrush)DeleteObject(editBrush);
    if(guard)CloseHandle(guard);
    return 0;
}
