#pragma once
#include "panel.h"

// Neutral tones for the game window only. Draw in the existing canvas.
// No new bitmap, GPU surface, animation timer, or external texture.
namespace Graphite {
    constexpr Ink bright=0xf6f6f6, body=0xe3e3e3, label=0xb7b7b7, quiet=0xa3a3a3,
        edge=0x404040, separator=0x333333, line=0xdfdfdf, hover=0x353535,
        pressed=0x484848, track=0x2c2c2c, rim=0x515151;
    static inline Ink gray(unsigned k){return k*0x010101u;}
    static void frame(HWND h,bool dark){
        BOOL useDark=dark?TRUE:FALSE;
        COLORREF color=dark?RGB(61,61,61):0xffffffffu;
        DwmSetWindowAttribute(h,20,&useDark,sizeof(useDark));
        DwmSetWindowAttribute(h,34,&color,sizeof(color));
    }
    static void surface(Canvas& c,bool menu=false){
        c.flush();
        int width=c.width,height=c.height;
        int split=c.px(menu?60.f:35.f),foot=c.px(207.f);
        if(width<=0||height<=0)return;
        // A constant, subpixel-strength grain breaks up the gradient. Its seed
        // depends on position only, so identical pixels never shimmer.
        const int dx=(6<<16)/width;
        for(int y=0;y<height;y++){
            int luma=menu?22:12;
            if(y<split)luma=(menu?32:31)-(7*y)/mx(1,split);
            else if(menu)luma=23-5*(y-split)/mx(1,height-split);
            else if(y>=foot)luma=19-3*(y-foot)/mx(1,height-foot);
            else luma=18-7*(y-split)/mx(1,foot-split);
            unsigned seed=(unsigned)(y+173)*0x9e3779b9u;
            int start=luma<<16;
            Ink* row=c.pixels+(size_t)y*width;
            for(int x=0,s=6<<16;x<width;x++,s-=dx){
                seed=seed*1664525u+1013904223u;
                int noise=int(seed>>15)-65536;
                row[x]=gray((unsigned)(start+s+noise+32768)>>16);
            }
        }
        c.rule(0,0,c.W,0x494949);
        if(!menu){
            c.rule(0,35,c.W,0x3a3a3a);
            c.rule(0,35+1/c.scale,c.W,0x0c0c0c);
            c.rule(0,207,c.W,separator);
        }
    }
    static void finish(Canvas& c){
        // Keep the font rasterizer's subpixel fringes neutral against black.
        c.flush();
        for(int i=0;i<c.width*c.height;i++){
            unsigned v=c.pixels[i];
            unsigned lum=(((v>>16)&255u)*54u+((v>>8)&255u)*183u+(v&255u)*19u+128u)>>8;
            c.pixels[i]=gray(lum);
        }
    }
    static void lineChart(Canvas& c,const float* samples,int n,float mean){
        const float left=15,right=c.W-15,top=106,bottom=130;
        float cap=mn(95.f,mx(20.f,mean*2.f));
        float x[96],y[96];
        n=clip(n,0,96);
        if(!n)return;
        c.rule(left,bottom,right-left,separator);
        for(int j=0;j<=8;j++){
            float tx=left+(right-left)*j/8.f;
            c.vrule(tx,bottom-(j%2?1.5f:3.f),j%2?1.5f:3.f,0x505050);
        }
        c.flush();
        for(int j=0;j<n;j++){
            x[j]=right-(right-left)*(n-1-j)/95.f;
            y[j]=bottom-(bottom-top)*clip(samples[j]/cap,0.f,1.f);
            if(!j)continue;
            int x0=c.px(x[j-1]),x1=c.px(x[j]),b=mn(c.height,c.px(bottom));
            for(int px=mx(0,x0);px<mn(c.width,x1);px++){
                float a=(px-x0+.5f)/mx(1,x1-x0);
                int start=c.px(y[j-1]+(y[j]-y[j-1])*a);
                for(int py=mx(0,start);py<b;py++){
                    int alpha=34*(b-py)/mx(1,b-start);
                    Ink& p=c.pixels[py*c.width+px];p=mix(p,line,alpha);
                }
            }
        }
        for(int j=1;j<n;j++)c.line(x[j-1],y[j-1],x[j],y[j],line,1.15f);
        c.circle(x[n-1],y[n-1],3.5f,0x484848);
        c.circle(x[n-1],y[n-1],1.95f,bright);
    }
    static void status(Canvas& c,bool ready){
        c.circle(16,17.5f,5.f,ready?0x454545:0x323232);
        if(ready)c.circle(16,17.5f,2.55f,bright);
        else c.circle(16,17.5f,2.95f,quiet,1.15f);
    }
    static void segment(Canvas& c,Box b,bool selected,bool hoverNow,bool pressedNow){
        if(selected){
            c.round(b.x,b.y,b.w,b.h,4,pressedNow?0x333333:hoverNow?0x4c4c4c:0x404040);
            c.round(b.x,b.y,b.w,b.h,4,0x565656,.75f);
            c.rule(b.x+4,b.y,b.w-8,0x686868);
        }else if(pressedNow||hoverNow)c.round(b.x,b.y,b.w,b.h,4,pressedNow?pressed:hover);
    }
}
