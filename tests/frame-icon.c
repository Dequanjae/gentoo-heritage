#define _POSIX_C_SOURCE 200809L
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static Window frame_for(Display *d, Window client)
{
    Window root=DefaultRootWindow(d), parent, ret, child, *list=NULL, result=None;
    unsigned n=0;
    int x,y;
    assert(XTranslateCoordinates(d,client,root,0,0,&x,&y,&child));
    assert(XQueryTree(d,root,&ret,&parent,&list,&n));
    for(unsigned i=0;i<n;i++) {
        XClassHint hint={0};
        if(!XGetClassHint(d,list[i],&hint)) continue;
        if(hint.res_class && !strcmp(hint.res_class,"AmethystFrame")) {
            XWindowAttributes a;
            if(XGetWindowAttributes(d,list[i],&a) && a.map_state==IsViewable &&
               abs(x-a.x-8)<6 && abs(y-a.y-32)<6) result=list[i];
        }
        XFree(hint.res_class);
        XFree(hint.res_name);
    }
    XFree(list);
    return result;
}
static unsigned long pixel(Display *d,Window w)
{
    XImage *im=XGetImage(d,w,20,16,1,1,AllPlanes,ZPixmap);
    assert(im);
    unsigned long p=XGetPixel(im,0,0)&0xffffff;
    XDestroyImage(im);
    return p;
}
static void wait_pixel(Display *d,Window w,unsigned long expected)
{
    for(int i=0;i<80;i++) {
        if(pixel(d,w)==expected) return;
        nanosleep(&(struct timespec){0,25000000},NULL);
    }
    fprintf(stderr,"Frame pixel expected %lx, got %lx\n",expected,pixel(d,w));
    exit(1);
}
int main(int argc,char **argv)
{
    assert(argc==2);
    Display *d=XOpenDisplay(NULL);
    assert(d);
    Window client=strtoul(argv[1],NULL,0), frame=frame_for(d,client);
    assert(frame);
    Atom icon=XInternAtom(d,"_NET_WM_ICON",False);
    unsigned long original=pixel(d,frame);
    unsigned long data[]={1,1,0xff00ff00,1,1,0xff0022aa};
    XChangeProperty(d,client,icon,XA_CARDINAL,32,PropModeReplace,(unsigned char*)data,6);
    wait_pixel(d,frame,0x00ff00);
    XChangeProperty(d,client,icon,XA_CARDINAL,32,PropModeReplace,(unsigned char*)(data+3),3);
    wait_pixel(d,frame,0x0022aa);
    XDeleteProperty(d,client,icon);
    wait_pixel(d,frame,original);
    XWindowAttributes a;
    assert(XGetWindowAttributes(d,frame,&a));
    int x=a.width-27,y=10;
    XImage *before=XGetImage(d,frame,x,y,1,1,AllPlanes,ZPixmap);
    assert(before);
    unsigned long cold=XGetPixel(before,0,0);
    XDestroyImage(before);
    for(int hot=1;hot>=0;hot--) {
        XEvent motion={.xmotion={.type=MotionNotify,.display=d,.window=frame,
            .root=DefaultRootWindow(d),.x=hot?x:20,.y=y,.same_screen=True}};
        assert(XSendEvent(d,frame,False,PointerMotionMask,&motion));
        int ok=0;
        for(int i=0;i<60 && !ok;i++) {
            XImage *sample=XGetImage(d,frame,x,y,1,1,AllPlanes,ZPixmap);
            assert(sample);
            ok=(XGetPixel(sample,0,0)!=cold)==hot;
            XDestroyImage(sample);
            if(!ok) nanosleep(&(struct timespec){0,25000000},NULL);
        }
        assert(ok && pixel(d,frame)==original);
    }
    puts("SXWM close hover and icon preservation passed");
    XCloseDisplay(d);
    puts("Live SXWM title icon update and fallback passed");
}
