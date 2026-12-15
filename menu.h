#pragma once
// A small, owned native popup. Its canvas, typography and grid are the same
// as the panel's. The popup can extend beyond a mini window on every monitor.
enum MenuKind { MAIN_LIST, GPU_LIST, TASK_LIST, HUD_LIST, EDIT_LIST };
enum Action { GAP=0, PAUSE_ITEM=20, PIN_ITEM, MINI_ITEM, INFO_ITEM, QUIT_ITEM,
    PLAY_ITEM, FOLLOW_ITEM, LOCK_ITEM, MONITOR_ITEM, KILL_ITEM, RETURN_ITEM, PASS_ITEM,
    CUT_ITEM, COPY_ITEM, PASTE_ITEM, SELECT_ITEM, RETRY_FRAMES, SMART_ITEM, PICK_ITEM, GPU_FIRST=101 };
struct MenuItem {
    int key;
    wchar_t text[132],hint[36];
    Box b;
    bool on,disabled;
};
static const wchar_t *MENU_CLASS=L"Desk.SystemMeter.Menu.v12";
struct MenuPanel {
    HWND hwnd;
    MenuKind kind;
    Canvas c;
    int count,hotIndex,down;
    float width,height,scale;
    MenuItem items[22];
    wchar_t title[100],sub[44];
    void gap(){
        MenuItem& it=items[count++];it={};it.b={14,height,width-28,11};height+=11;
    }
    void add(int key,const wchar_t* label,const wchar_t* hint=L"",bool checked=false,bool disabled=false){
        MenuItem& it=items[count++];it={};it.key=key;
        strcopy(it.text,label);strcopy(it.hint,hint);
        it.disabled=disabled;it.on=checked;
        it.b={7,height,width-14,34};height+=34;
    }
    void build(MenuKind style){
        kind=style;hotIndex=down=-1;count=0;
        title[0]=sub[0]=0;width=236;height=8;
        if(kind==TASK_LIST){
            width=274;
            strcopy(title,target.name);strcopy(sub,fmt(L"PID %lu",target.pid));height=66;
            ProcessCheck rc=validateTarget(target,false);
            add(MONITOR_ITEM,L"在游戏模式中查看帧率",L"",false,rc==GONE||rc==MY_WINDOW||target.pid<=4);
            gap();
            add(KILL_ITEM,L"结束进程…",checkLabel(rc),false,rc!=READY);
        }else if(kind==GPU_LIST){
            width=332;
            for(int i=0;i<status.gpus;i++)width=mx(width,cv.measure(status.gpu[i].name,13,BODY)+65);
            width=mn(width,490.f);
            strcopy(title,L"监控显卡");height=40;
            for(int i=0;i<status.gpus;i++)add(GPU_FIRST+i,status.gpu[i].name,L"",i==status.gpuIndex);
        }else if(kind==EDIT_LIST){
            width=183;
            DWORD a=0,b=0;SendMessageW(editor,EM_GETSEL,(WPARAM)&a,(LPARAM)&b);
            add(CUT_ITEM,L"剪切",L"Ctrl+X",false,a==b);
            add(COPY_ITEM,L"复制",L"Ctrl+C",false,a==b);
            add(PASTE_ITEM,L"粘贴",L"Ctrl+V",false,!IsClipboardFormatAvailable(CF_UNICODETEXT));
            gap();add(SELECT_ITEM,L"全选",L"Ctrl+A",false,!search[0]);
        }else if(kind==HUD_LIST){
            width=268;height=66;
            strcopy(title,gameView.pid?gameView.name:L"游戏模式");
            width=clip(cv.measure(title,14.3f,BODY,600)+40,268.f,440.f);
            strcopy(sub,gameView.pid?fmt(L"PID %lu   ·   %ls",gameView.pid,frameSourceLabel()):
                targetMode==SMART_GAME?L"正在寻找游戏":targetMode==PIN_PROCESS?L"进程不可用":L"等待前台窗口");
            add(SMART_ITEM,L"智能识别游戏",L"默认",targetMode==SMART_GAME);
            add(LOCK_ITEM,L"锁定当前进程",L"",targetMode==PIN_PROCESS,!gameView.pid);
            add(FOLLOW_ITEM,L"跟随所有前台应用",L"",targetMode==FOLLOW_FOREGROUND);
            add(PICK_ITEM,L"从进程列表选择…",L"Ctrl+F");
            gap();
            add(PASS_ITEM,L"鼠标穿透",hotKeyOK?L"Ctrl+Shift+G":L"快捷键冲突",false,!hotKeyOK);
            add(RETRY_FRAMES,L"重新检测帧率",L"自动",false,!gameView.pid);
            gap();
            add(RETURN_ITEM,L"返回主面板",L"Ctrl+G");
            add(QUIT_ITEM,L"退出性能小窗",L"Alt+F4");
        }else{
            strcopy(title,L"刷新间隔");strcopy(sub,paused?L"已暂停":L"实时");
            height=39;int times[]={1,2,5};
            for(int i=0;i<3;i++){
                float start=height;
                add(times[i],fmt(L"%d 秒",times[i]),L"",interval==times[i]);
                items[count-1].b={12+i*72.f,start,68,29};
                height=start;
            }
            height+=33;gap();
            add(PAUSE_ITEM,paused?L"继续采样":L"暂停采样",L"空格");
            add(PIN_ITEM,L"窗口置顶",L"Ctrl+T",pins[mini]);
            add(MINI_ITEM,mini?L"展开面板":L"迷你窗",L"Ctrl+M");
            add(PLAY_ITEM,L"游戏模式",L"Ctrl+G");
            if(!mini)add(INFO_ITEM,L"数据说明",L"F1");
            gap();add(QUIT_ITEM,L"退出性能小窗",L"Alt+F4");
        }
        height+=8;
    }
    void check(float x,float y,Ink color){
        c.line(x-4.8f,y,x-1.6f,y+3.4f,color,1.6f);
        c.line(x-1.6f,y+3.4f,x+5,y-4,color,1.6f);
    }
    void smallSymbol(int key,float x,float y,Ink color,bool on){
        if(key==PLAY_ITEM||key==MONITOR_ITEM){padIcon(c,x,y,color);return;}
        if(key==MINI_ITEM||key==RETURN_ITEM){c.smallIcon(x,y,color,mini);return;}
        if(key==PIN_ITEM){c.pin(x,y,color);return;}
        if(key==PAUSE_ITEM){
            if(paused){
                c.line(x-3,y-5,x+5,y,color);c.line(x-3,y+5,x+5,y,color);
                c.line(x-3,y-5,x-3,y+5,color);
            }else{
                c.line(x-2.2f,y-4,x-2.2f,y+4,color,1.7f);
                c.line(x+2.2f,y-4,x+2.2f,y+4,color,1.7f);
            }
        }else if(key==INFO_ITEM){
            c.circle(x,y,6.2f,color,1.2f);c.circle(x,y-2.9f,.9f,color);c.line(x,y,x,y+3,color,1.3f);
        }else if(key==KILL_ITEM||key==QUIT_ITEM){
            if(key==KILL_ITEM)c.round(x-6,y-6,12,12,2,color,1.2f);
            if(key==KILL_ITEM)c.round(x-2.4f,y-2.4f,4.8f,4.8f,1,color);
            else c.cross(x,y,4.8f,color);
        }else if(key==PASS_ITEM){
            c.line(x-4,y-6,x-3,y+5,color);c.line(x-4,y-6,x+5,y+1,color);
            c.line(x-3,y+5,x,y+2,color);c.line(x,y+2,x+5,y+1,color);
            c.line(x,y+2,x+3,y+6,color);
        }else if(on)check(x,y,color);
    }
    void draw(HDC dst){
        RECT r;GetClientRect(hwnd,&r);
        if(!c.resize(r.right,r.bottom,scale))return;
        bool dark=kind==HUD_LIST;
        if(dark)Graphite::surface(c,true);
        else c.fill(0,0,c.W,c.H,sheet);
        c.round(0,0,c.W,c.H,6,dark?Graphite::edge:hair,.85f);
        if(kind==MAIN_LIST||kind==GPU_LIST){
            c.text(title,17,4,c.W-108,34,12.2f,textMid,BODY,600);
            if(kind==MAIN_LIST){
                c.circle(c.W-64,21,2.65f,paused?umber:green);
                c.text(sub,c.W-57,4,44,34,11.7f,muted);
            }
        }else if(kind==TASK_LIST||kind==HUD_LIST){
            c.text(title,17,8,c.W-34,24,14.3f,dark?Graphite::bright:ink,BODY,600);
            c.text(sub,17,31,c.W-34,21,12,dark?Graphite::label:muted,TABULAR,500);
            c.rule(16,60,c.W-32,dark?Graphite::edge:hair);
        }
        for(int i=0;i<count;i++){
            MenuItem& item=items[i];
            Box b=item.b;float y=b.y+b.h*.5f;
            if(item.key==GAP){c.rule(b.x,y,b.w,dark?Graphite::edge:hair);continue;}
            bool sel=hotIndex==i&&!item.disabled;
            bool segment=item.key<10;
            bool danger=item.key==KILL_ITEM;
            bool selected=item.on;
            Ink color=item.disabled?0x959c94:danger||selected||sel?red:ink;
            if(dark)color=item.disabled?0x878787:selected||sel?Graphite::bright:Graphite::body;
            if(segment){
                c.round(b.x,b.y,b.w,b.h,5,selected?red:sel?activeFill:hoverFill);
                c.text(item.text,b.x,b.y,b.w,b.h,12.6f,selected?white:color,BODY,selected?600:500,MID);
                continue;
            }
            if(sel)c.round(b.x,b.y,b.w,b.h,5,dark?(down==i?Graphite::pressed:Graphite::hover):
                          down==i?0xf2ded5:danger?0xfce8e1:hoverFill);
            if(kind!=EDIT_LIST)smallSymbol(item.key,24,y,sel||danger||selected||item.disabled?color:dark?Graphite::label:textMid,selected);
            float left=kind==EDIT_LIST?18:43;
            float hint=*item.hint?c.measure(item.hint,12.2f,BODY)+13:0;
            c.text(item.text,left,b.y,c.W-left-16-hint,b.h,13,color,BODY,selected?600:500);
            if(hint)c.text(item.hint,c.W-17-hint,b.y,hint,b.h,12.2f,dark?Graphite::label:item.disabled?quiet:muted,BODY,400,RIGHT);
        }
        if(dark)Graphite::finish(c);
        c.flush();BitBlt(dst,0,0,c.width,c.height,c.dc,0,0,SRCCOPY);c.dirty=true;
    }
    int index(float x,float y){
        for(int i=0;i<count;i++)if(items[i].key&&!items[i].disabled&&items[i].b.has(x,y))return i;
        return -1;
    }
    void hover(int i){if(hotIndex!=i){hotIndex=i;if(hwnd)InvalidateRect(hwnd,nullptr,FALSE);}}
    void move(int step){
        int i=hotIndex<0?(step<0?0:-1):hotIndex;
        for(int j=0;j<count;j++){
            i=(i+step+count)%count;
            if(!items[i].disabled&&items[i].key){hover(i);break;}
        }
    }
};
static MenuPanel menu;
static void closeMenu(bool keepRow=false){
    HWND w=menu.hwnd;if(!w)return;
    menu.hwnd=nullptr;
    if(GetCapture()==w)ReleaseCapture();
    DestroyWindow(w);menu.c.release();
    if(!keepRow&&choosingRow)resumePanel();
    hot=pressed=NONE;repaint();
}
static void menuAction(int key){
    bool stop=key==KILL_ITEM;
    closeMenu(stop);
    if(key>=GPU_FIRST&&key<GPU_FIRST+status.gpus){gpuChoice=key-GPU_FIRST;setSampling();first=0;}
    else if(key==1||key==2||key==5){interval=key;setSampling();}
    else if(key==PAUSE_ITEM)togglePause();
    else if(key==PIN_ITEM)togglePin();
    else if(key==MINI_ITEM)switchMode();
    else if(key==INFO_ITEM){editEnd();info=true;}
    else if(key==QUIT_ITEM)PostMessageW(window,WM_CLOSE,0,0);
    else if(key==PLAY_ITEM)enterGame(nullptr);
    else if(key==RETURN_ITEM)leaveGame();
    else if(key==SMART_ITEM)setGameTarget(nullptr);
    else if(key==FOLLOW_ITEM)setGameTarget(nullptr,FOLLOW_FOREGROUND);
    else if(key==PICK_ITEM){leaveGame();editStart();}
    else if(key==LOCK_ITEM&&gameView.pid)setGameTarget(&gameView);
    else if(key==RETRY_FRAMES&&gameView.pid)selectSource(FRAME_AUTO,true);
    else if(key==PASS_ITEM)setPassThrough(true);
    else if(key==MONITOR_ITEM)enterGame(&target);
    else if(stop&&choosingRow){
        editEnd();
        ProcessCheck check=validateTarget(target,false);
        if(check==READY){confirmationTime=GetTickCount64();confirmEnd=true;choosingRow=false;SetFocus(window);}
        else{resumePanel();notifyResult(check==GONE?L"原进程已退出。":L"系统不允许结束此进程。",true);}
    }else if(key>=CUT_ITEM&&key<=SELECT_ITEM){
        UINT msg[]={WM_CUT,WM_COPY,WM_PASTE,EM_SETSEL};
        SendMessageW(editor,msg[key-CUT_ITEM],0,key==SELECT_ITEM?-1:0);
    }
    repaint();
}
static bool menuKey(WPARAM key){
    if(!menu.hwnd)return false;
    if(key==VK_ESCAPE||key==VK_APPS)closeMenu();
    else if(key==VK_UP||key==VK_LEFT)menu.move(-1);
    else if(key==VK_DOWN||key==VK_RIGHT||key==VK_TAB)menu.move(1);
    else if((key==VK_RETURN||key==VK_SPACE)&&menu.hotIndex>=0)menuAction(menu.items[menu.hotIndex].key);
    return true;
}
static LRESULT CALLBACK menuProc(HWND h,UINT msg,WPARAM wp,LPARAM lp){
    if(msg==WM_ERASEBKGND)return 1;
    if(msg==WM_MOUSEACTIVATE)return MA_NOACTIVATE;
    if(h!=menu.hwnd)return DefWindowProcW(h,msg,wp,lp);
    switch(msg){
        case WM_PAINT:{PAINTSTRUCT ps;HDC dst=BeginPaint(h,&ps);menu.draw(dst);EndPaint(h,&ps);return 0;}
        case WM_PRINTCLIENT:menu.draw((HDC)wp);return 0;
        case WM_MOUSEMOVE:case WM_LBUTTONDOWN:case WM_LBUTTONUP:{
            float x=GET_X_LPARAM(lp)/menu.scale,y=GET_Y_LPARAM(lp)/menu.scale;
            int i=menu.index(x,y);
            menu.hover(i);SetCursor(LoadCursorW(nullptr,i<0?IDC_ARROW:IDC_HAND));
            if(msg==WM_LBUTTONDOWN){
                if(!Box{0,0,menu.width,menu.height}.has(x,y)){closeMenu();return 0;}
                menu.down=i;InvalidateRect(h,nullptr,FALSE);
            }else if(msg==WM_LBUTTONUP){
                int was=menu.down;menu.down=-1;
                if(was==i&&i>=0)menuAction(menu.items[i].key);
                else InvalidateRect(h,nullptr,FALSE);
            }
            return 0;
        }
        case WM_MOUSEWHEEL:case WM_RBUTTONDOWN:case WM_MBUTTONDOWN:case WM_CANCELMODE:
        case WM_CAPTURECHANGED:case WM_CLOSE:closeMenu();return 0;
    }
    return DefWindowProcW(h,msg,wp,lp);
}
static void popup(MenuKind type,POINT pt){
    if(menu.hwnd)closeMenu();
    if(type!=EDIT_LIST&&GetFocus()==editor)editEnd();
    menu.build(type);menu.scale=zoom;
    int w=dp(menu.width),h=dp(menu.height);
    RECT screen=workArea(MonitorFromPoint(pt,MONITOR_DEFAULTTONEAREST));
    if(pt.y+h>screen.bottom&&pt.y-h>=screen.top)pt.y-=h;
    if(pt.x+w>screen.right&&pt.x-w>=screen.left)pt.x-=w;
    RECT r=fitWindow({pt.x,pt.y,pt.x+w,pt.y+h},screen);
    HWND v=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,MENU_CLASS,L"",WS_POPUP,
        r.left,r.top,w,h,window,nullptr,GetModuleHandleW(nullptr),nullptr);
    if(!v){if(choosingRow)resumePanel();return;}
    int round=3;DwmSetWindowAttribute(v,33,&round,sizeof(round));
    if(type==HUD_LIST)Graphite::frame(v,true);
    else{COLORREF edge=gdiColor(hair);DwmSetWindowAttribute(v,34,&edge,sizeof(edge));}
    menu.hwnd=v;
#ifndef METER_TEST
    SetWindowPos(v,HWND_TOP,0,0,0,0,SWP_NOACTIVATE|SWP_SHOWWINDOW|SWP_NOMOVE|SWP_NOSIZE);
    UpdateWindow(v);
    SetCapture(v);
#endif
    hot=pressed=NONE;repaint();
}
static void choose(Hit id){
    if(confirmEnd||info)return;
    Box b=hits.rect[id];
    POINT at={dp(b.x),dp(b.bottom()+5)};
    if(id==MENU_BUTTON)GetCursorPos(&at);else ClientToScreen(window,&at);
    popup(gaming?HUD_LIST:id==GPU_CHOICE?GPU_LIST:MAIN_LIST,at);
}
static LRESULT CALLBACK editProc(HWND h,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR){
    if(msg==WM_CONTEXTMENU){
        POINT p={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
        if(p.x==-1&&p.y==-1){p={0,dp(24)};ClientToScreen(h,&p);}
        popup(EDIT_LIST,p);return 0;
    }
    return DefSubclassProc(h,msg,wp,lp);
}
