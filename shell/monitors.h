#pragma once
#include <X11/Xlib.h>
#include <X11/extensions/Xrandr.h>

/* Same logical monitor order for SXWM and the shell. Keep primary first. */
static int rr_base = -1;
static Bool rr_monitors;
static void rr_watch(Display *d, Window w)
{
    int error, major=1, minor=5;
    if (!XRRQueryExtension(d,&rr_base,&error) || !XRRQueryVersion(d,&major,&minor) ||
        (major==1 && minor<3)) { rr_base=-1; return; }
    rr_monitors=major>1 || minor>=5;
    XRRSelectInput(d,w,RRScreenChangeNotifyMask|RRCrtcChangeNotifyMask|
                       RROutputChangeNotifyMask|RROutputPropertyNotifyMask);
}
static Bool rr_event(XEvent *e)
{
    if (rr_base<0) return False;
    if (e->type==rr_base+RRScreenChangeNotify) {
        XRRUpdateConfiguration(e);
        return True;
    }
    return e->type==rr_base+RRNotify &&
           ((XRRNotifyEvent *)e)->subtype!=RRNotify_OutputProperty;
}
static XRRMonitorInfo *rr_list(Display *d, Window w, int *count)
{
    *count=0;
    if (!rr_monitors) return NULL;
    XRRMonitorInfo *list=XRRGetMonitors(d,w,True,count);
    if (!list) { *count=0; return NULL; }
    for (int i=1;i<*count;i++) if (list[i].primary) {
        XRRMonitorInfo tmp=list[0]; list[0]=list[i]; list[i]=tmp;
        break;
    }
    return list;
}
