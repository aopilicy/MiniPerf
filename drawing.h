#pragma once
#include "common.h"

// 0xRRGGBB pixels in a top-down 32-bit DIB. The small vector helpers only
// touch the bounds of each shape. GDI handles font fallback and ClearType.
typedef unsigned int Ink;
static const Ink paper=0xfaf9f5, sheet=0xfffefa, white=0xffffff, ink=0x202823,
    textMid=0x48564e,muted=0x647069,quiet=0x737d75,hair=0xdadcd3,fine=0xe9ebe4,
    red=0xa93726,teal=0x1e706a,umber=0x95672f, green=0x41805e,
    activeFill=0xf8ebe5,hoverFill=0xf0f1eb;
static inline COLORREF gdiColor(Ink c){return RGB((c>>16)&255,(c>>8)&255,c&255);}
static inline Ink mix(Ink a,Ink b,int k) {
    const Ink x=0xff00ffu;
    return ((((a&x)*(256-k)+(b&x)*k)>>8)&x)|((((a&0xff00u)*(256-k)+(b&0xff00u)*k)>>8)&0xff00u);
}
struct Box {
    float x,y,w,h;
    bool has(float u,float v)const{return u>=x&&v>=y&&u<x+w&&v<y+h;}
    float right()const{return x+w;}
    float bottom()const{return y+h;}
};
static int iround(float x){return (int)floorf(x+.5f);}
enum Face { BODY, SONG, LATIN, DIGIT, ITALIC, TABULAR };
enum Align { LEFT, MID, RIGHT };
struct FontDesc { HFONT handle;int px,weight;Face face; };
struct FontCache {
    FontDesc entries[96]; int n;
    HFONT get(Face face,int px,int weight=400){
        for(int i=0;i<n;i++)if(entries[i].px==px&&entries[i].weight==weight&&entries[i].face==face)
            return entries[i].handle;
        if(n>=96)return entries[0].handle;
        const wchar_t* family= L"Microsoft YaHei UI";
        switch(face){
            case SONG:family=L"Noto Serif SC";break;
            case LATIN:family=L"Georgia";break;
            case DIGIT:family=L"Times New Roman";break;
            case ITALIC:family=L"Garamond";break;
            case TABULAR:family=L"Segoe UI";break;
            default:break;
        }
        auto h=CreateFontW(-px,0,0,0,weight,face==ITALIC,FALSE,FALSE,DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_NATURAL_QUALITY,DEFAULT_PITCH|FF_DONTCARE,family);
        if(h) entries[n++]={h,px,weight,face};
        return h;
    }
    void freeAll(){for(int i=0;i<n;i++)DeleteObject(entries[i].handle);n=0;}
};
struct Canvas {
    HDC dc; HBITMAP bitmap; HGDIOBJ old; Ink* pixels;
    int width,height;
    float scale,W,H;
    FontCache fonts;
    bool dirty;
    void release(){
        if(dc){
            GdiFlush();SelectObject(dc,old);DeleteObject(bitmap);DeleteDC(dc);
            dc=nullptr;bitmap=nullptr;old=nullptr;pixels=nullptr;
        }
        width=height=0;dirty=false;
    }
    bool resize(int x,int y,float zoom){
        if(x<=0||y<=0)return false;
        if(scale!=zoom){release();fonts.freeAll();}
        scale=zoom; W=x/zoom;H=y/zoom;
        if(x==width && y==height && pixels)return true;
        release();dc=CreateCompatibleDC(nullptr);
        if(!dc)return false;
        BITMAPINFO bi={};
        bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
        bi.bmiHeader.biWidth=x;bi.bmiHeader.biHeight=-y;bi.bmiHeader.biPlanes=1;
        bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;
        bitmap=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,(void**)&pixels,nullptr,0);
        if(!bitmap){DeleteDC(dc);dc=nullptr;return false;}
        old=SelectObject(dc,bitmap);width=x;height=y;
        SetBkMode(dc,TRANSPARENT);return true;
    }
    int px(float f)const{return iround(scale*f);}
    void flush(){if(dirty){GdiFlush();dirty=false;}}
    void fill(float x,float y,float w,float h,Ink c){
        int x0=mx(px(x),0),x1=mn(width,px(x+w)),y0=mx(px(y),0),y1=mn(height,px(y+h));
        if(x0>=x1||y0>=y1)return;
        RECT r={x0,y0,x1,y1};
        SetBkColor(dc,gdiColor(c));ExtTextOutW(dc,0,0,ETO_OPAQUE,&r,L"",0,nullptr);dirty=true;
    }
    void rule(float x,float y,float w,Ink c=hair){ fill(x,px(y)/scale,w,1/scale,c); }
    void vrule(float x,float y,float h,Ink c=hair){ fill(px(x)/scale,y,1/scale,h,c); }
    void pixel(int x,int y,Ink c,float alpha) {
        if(alpha<=0||x<0||x>=width||y<0||y>=height)return;
        Ink& d=pixels[y*width+x];d=alpha>=1?c:mix(d,c,(int)(256*alpha));
    }
    void line(float x,float y,float x2,float y2,Ink c,float stroke=1.3f){
        flush();
        x*=scale;y*=scale;x2*=scale;y2*=scale;
        float u=x2-x,v=y2-y,l=u*u+v*v,rad=stroke*scale*.5f;
        float inv=l>0?1.f/l:0;
        int minX=mx(0,(int)(mn(x,x2)-rad-1)),endX=mn(width,iround(mx(x,x2)+rad+1)),
            minY=mx(0,(int)(mn(y,y2)-rad-1)),endY=mn(height,iround(mx(y,y2)+rad+1));
        for(int b=minY;b<endY;b++)for(int a=minX;a<endX;a++){
            float rx=a+.5f-x,ry=b+.5f-y;
            float t=clip((rx*u+ry*v)*inv,0.f,1.f);
            float dx=rx-t*u,dy=ry-t*v;
            pixel(a,b,c,rad+.5f-sqrtf(dx*dx+dy*dy));
        }
    }
    void circle(float x,float y,float r,Ink c,float stroke=0){
        flush();x*=scale;y*=scale;r*=scale;stroke*=scale;
        for(int j=mx(0,(int)(y-r-1));j<mn(height,(int)(y+r+2));j++)
            for(int i=mx(0,(int)(x-r-1));i<mn(width,(int)(x+r+2));i++){
                float a=i+.5f-x,b=j+.5f-y,d=sqrtf(a*a+b*b);
                float k=r+.5f-d;
                if(stroke>0)k=mn(k,d-r+stroke+.5f);
                pixel(i,j,c,k);
            }
    }
    void round(float x,float y,float w,float h,float r,Ink c,float stroke=0){
        if(w<=0||h<=0)return;
        flush(); x*=scale;y*=scale;w*=scale;h*=scale;r=mn(r*scale,mn(w,h)*.5f);stroke*=scale;
        int x0=mx(0,(int)(x-1)),x1=mn(width,(int)(x+w+2)),y0=mx(0,(int)(y-1)),y1=mn(height,(int)(y+h+2));
        for(int j=y0;j<y1;j++)for(int i=x0;i<x1;i++){
            float ax=fabsf(i+.5f-x-w*.5f)-w*.5f+r,ay=fabsf(j+.5f-y-h*.5f)-h*.5f+r;
            float d=(ax<0||ay<0)?mx(ax,ay)-r:sqrtf(ax*ax+ay*ay)-r;
            float k=.5f-d;if(stroke>0)k=mn(k,.5f+d+stroke);
            pixel(i,j,c,k);
        }
    }
    void text(const wchar_t* s,float x,float y,float w,float h,float em,Ink color=ink,
              Face face=BODY,int weight=400,Align align=LEFT,bool elide=true){
        if(!s||!s[0]||w<1||h<1)return;
        HFONT f=fonts.get(face,px(em),weight);
        HGDIOBJ prev=SelectObject(dc,f); SetTextColor(dc,gdiColor(color));
        RECT r={px(x),px(y),px(x+w),px(y+h)};
        UINT fl=DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX| (elide?DT_END_ELLIPSIS:0);
        if(align==MID)fl|=DT_CENTER;
        if(align==RIGHT)fl|=DT_RIGHT;
        DrawTextW(dc,s,-1,&r,fl);SelectObject(dc,prev);dirty=true;
    }
    float measure(const wchar_t* s,float em,Face face=BODY,int weight=400){
        SIZE t={};
        auto prev=SelectObject(dc,fonts.get(face,px(em),weight));
        GetTextExtentPoint32W(dc,s,(int)wcslen(s),&t);SelectObject(dc,prev);
        return t.cx/scale;
    }
    void seal(float x,float y,float s){
        round(x,y,s,s,s*.226f,red);
        const float pts[]={9,33,17,33,23,16,32,44,39,26,43,33,51,33};
        float a=s/60.f;
        for(int i=0;i<12;i+=2)line(x+pts[i]*a,y+pts[i+1]*a,x+pts[i+2]*a,y+pts[i+3]*a,sheet,4.8f*a);
    }
    void chevron(float x,float y,Ink c,bool up=false,float half=3.6f){
        float dy=up?-1.65f:1.65f;
        line(x-half,y-dy,x,y+dy,c,1.3f);
        line(x,y+dy,x+half,y-dy,c,1.3f);
    }
    void cross(float x,float y,float r,Ink c){
        line(x-r,y-r,x+r,y+r,c,1.2f);line(x-r,y+r,x+r,y-r,c,1.2f);
    }
    void pin(float x,float y,Ink c){
        line(x-4,y-6,x+4,y-6,c);
        line(x-3,y-6,x-3,y-1,c);line(x+3,y-6,x+3,y-1,c);
        line(x-3,y-1,x-5,y+1.5f,c);line(x+3,y-1,x+5,y+1.5f,c);
        line(x-5,y+1.5f,x+5,y+1.5f,c);line(x,y+1.5f,x,y+6,c);
    }
    void smallIcon(float x,float y,Ink c,bool grow){
        round(x-8,y-6,16,12,1.7f,c,1.25f);
        if(!grow)round(x,y,6,4,1,c);
        else{
            line(x-4,y+2,x+3,y-2.5f,c);
            line(x+3,y-2.5f,x+3,y+.5f,c); line(x+3,y-2.5f,x-.5f,y-2.5f,c);
        }
    }
    void chip(int kind,float x,float y,Ink c){
        if(kind==0){
            round(x-6,y-6,12,12,1.6f,c,1.35f);round(x-3,y-3,6,6,.9f,c,1.2f);
            for(int k=-1;k<=1;k++){
                line(x+k*3.5f,y-8,x+k*3.5f,y-6,c);
                line(x+k*3.5f,y+6,x+k*3.5f,y+8,c);
                line(x-8,y+k*3.5f,x-6,y+k*3.5f,c);
                line(x+6,y+k*3.5f,x+8,y+k*3.5f,c);
            }
        }else if(kind==1){
            round(x-8,y-5.5f,16,10.5f,1.7f,c,1.3f);
            circle(x-2.5f,y-.25f,3,c,1.1f);
            line(x+2.5f,y-1.5f,x+4.7f,y-1.5f,c,1.1f);line(x+2.5f,y+1,x+4.7f,y+1,c,1.1f);
            line(x-5,y+6.3f,x+2.5f,y+6.3f,c);
            line(x-8,y-7,x-8,y+6,c,1.3f);
        }else{
            round(x-9,y-5,18,9.5f,1.5f,c,1.35f);
            for(int k=-1;k<=1;k++)round(x+k*4.5f-1.45f,y-2.3f,2.9f,4,.4f,c);
            for(int k=-2;k<=2;k++)line(x+k*3,y+4.5f,x+k*3,y+6.1f,c);
        }
    }
};
