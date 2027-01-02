#include "heritage.h"
#include <X11/cursorfont.h>
#include <X11/Xutil.h>
#include <X11/extensions/shape.h>
#include "monitors.h"

#include <glib-unix.h>
#include <locale.h>

Display *display;
Window root;
static Visual *visual;
static int depth;
static Colormap cmap;
static Atom wm_delete,clients;
static XIM im;
static View *views[16],*grabbed;
static Atom atom(const char *s) { return XInternAtom(display,s,False); }
static Box primary;
static int root_w,root_h;
static guint pending;
Box area(void) { return primary; }
static gboolean monitors_changed(gpointer initial) {
    pending=0;
    int n=0;
    XRRMonitorInfo *m=rr_list(display,root,&n);
    int w=DisplayWidth(display,DefaultScreen(display)),h=DisplayHeight(display,DefaultScreen(display));
    Box b=n?(Box){m->x,m->y,m->width,m->height}:(Box){0,0,w,h};
    if(m) XRRFreeMonitors(m);
    gboolean resized=w!=root_w || h!=root_h;
    gboolean moved=resized || b.x!=primary.x || b.y!=primary.y || b.w!=primary.w || b.h!=primary.h;
    primary=b; root_w=w; root_h=h;
    if(!initial) {
        if(moved) { dismiss_menu(); reflow_dock(); reflow_larry(); }
        settings_changed(resized);
    }
    return G_SOURCE_REMOVE;
}
void session_defaults(void) {
    const char *value=g_getenv("HERITAGE_LOCK_SECONDS");
    char *end=NULL;
    gint64 delay=value?g_ascii_strtoll(value,&end,10):600;
    if(delay<1 || delay>32767 || (end && *end)) {
        g_warning("Invalid HERITAGE_LOCK_SECONDS, using 600");
        delay=600;
    }
    int timeout,interval,blank,expose;
    XGetScreenSaver(display,&timeout,&interval,&blank,&expose);
    XSetScreenSaver(display,delay,delay,blank,expose);
    const char *theme=g_getenv("XCURSOR_THEME");
    if(!theme || !*theme || strpbrk(theme,"\r\n")) return;
    // Preserve other root resources verbatim, including comments and escapes.
    const char *db=XResourceManagerString(display);
    g_auto(GStrv) lines=g_strsplit(db?db:"","\n",-1);
    g_autoptr(GString) result=g_string_new(NULL);
    for(int i=0;lines[i];i++) {
        if(g_str_has_prefix(lines[i],"Xcursor.theme:") || g_str_has_prefix(lines[i],"Xcursor.size:")) continue;
        if(*lines[i] || lines[i+1]) g_string_append_printf(result,"%s\n",lines[i]);
    }
    g_string_append_printf(result,"Xcursor.theme: %s\nXcursor.size: 32\n",theme);
    if(result->len+32<4UL*XMaxRequestSize(display))
        XChangeProperty(display,RootWindow(display,0),XA_RESOURCE_MANAGER,XA_STRING,8,
                        PropModeReplace,(unsigned char *)result->str,result->len);
}
void shape(View *v,GArray *r) {
    XShapeCombineRectangles(display,v->id,ShapeBounding,0,0,(XRectangle *)r->data,r->len,ShapeSet,Unsorted);
}
static void release(Canvas *c) {
    if(!c->pixmap) return;
    XftDrawDestroy(c->text);
    XFreeGC(display,c->copy);
    if(c->background) XFreePixmap(display,c->background);
    XFreePixmap(display,c->pixmap);
    *c=(Canvas){0};
}
void title(View *v,const char *s) {
    XStoreName(display,v->id,s);
    XChangeProperty(display,v->id,atom("_NET_WM_NAME"),atom("UTF8_STRING"),8,PropModeReplace,(unsigned char *)s,strlen(s));
}
void drop(View *v) {
    if(!v->id) return;
    if(v==grabbed) {
        XUngrabKeyboard(display,CurrentTime);
        XUngrabPointer(display,CurrentTime);
        grabbed=NULL;
    }
    if(v->ic) XDestroyIC(v->ic);
    for(unsigned i=0;i<G_N_ELEMENTS(views);i++) if(views[i]==v) views[i]=NULL;
    release(&v->canvas);
    XDestroyWindow(display,v->id);
    v->ic=NULL;
    v->id=0;
    XFlush(display);
}
void grab(View *v) {
    if(grabbed && grabbed!=v) {
        if(grabbed->close) grabbed->close(); else drop(grabbed);
    }
    grabbed=v;
    XGrabPointer(display,v->id,False,ButtonPressMask|ButtonReleaseMask|PointerMotionMask,
        GrabModeAsync,GrabModeAsync,None,None,CurrentTime);
    XGrabKeyboard(display,v->id,False,GrabModeAsync,GrabModeAsync,CurrentTime);
    if(v->ic) XSetICFocus(v->ic);
}
void add_hit(View *v,Box b,int id) {
    if(id<0 || id>=128) return;
    v->hit[id]=b;
    v->count=MAX(v->count,id+1);
}
void button(View *v,Canvas *c,Box b,int id,const char *label) {
    add_hit(v,b,id);
    gboolean hot=v->hover==id;
    bevel(c,b,3,0xffffff,hot?0xa1d3fc:0xd5d9dc,hot?0x3d8fcf:0x909598,1);
    type(c,b,label,12,FALSE,TRUE,0x192732);
}
void redraw(View *v) {
    if(!v->id) return;
    Canvas *c=&v->canvas;
    if(c->width!=v->width || c->height!=v->height) {
        release(c);
        c->width=v->width; c->height=v->height;
        c->pixmap=XCreatePixmap(display,v->id,v->width,v->height,depth);
        c->text=XftDrawCreate(display,c->pixmap,visual,cmap);
        if(!c->text || !(c->dest=XftDrawPicture(c->text))) g_error("Xft cannot create an ARGB picture");
        XGCValues values={.graphics_exposures=False};
        c->copy=XCreateGC(display,v->id,GCGraphicsExposures,&values);
    }
    if(c->background) {
        XCopyArea(display,c->background,c->pixmap,c->copy,0,0,c->width,c->height,0,0);
    } else {
        XRenderColor clear={0};
        XRenderFillRectangle(display,PictOpSrc,c->dest,&clear,0,0,c->width,c->height);
    }
    memset(v->hit,0,sizeof v->hit);
    v->count=0;
    v->draw(v,c);
    XCopyArea(display,c->pixmap,v->id,c->copy,0,0,c->width,c->height,0,0);
    XFlush(display);
}
void show(View *v,const char *name,const char *kind,Box b) {
    if(v->id) { XMapRaised(display,v->id); XFlush(display); return; }
    unsigned i=0;
    while(i<G_N_ELEMENTS(views) && views[i]) i++;
    g_assert(i<G_N_ELEMENTS(views));
    views[i]=v;
    v->width=b.w; v->height=b.h; v->hover=v->pressed=-1;
    XSetWindowAttributes a={.override_redirect=kind!=NULL,.colormap=cmap,.background_pixel=0,.border_pixel=0,
        .event_mask=ExposureMask|ButtonPressMask|ButtonReleaseMask|PointerMotionMask|LeaveWindowMask|KeyPressMask|StructureNotifyMask};
    v->id=XCreateWindow(display,root,b.x,b.y,b.w,b.h,0,depth,InputOutput,visual,
        CWColormap|CWOverrideRedirect|CWBackPixel|CWBorderPixel|CWEventMask,&a);
    XClassHint hint={"heritage",!kind?"heritage-shell":!strcmp(kind,"_NET_WM_WINDOW_TYPE_DESKTOP")?"HeritageDesktop":"Heritage"};
    XSetClassHint(display,v->id,&hint);
    title(v,name);
    XSetWMProtocols(display,v->id,&wm_delete,1);
    if(kind) {
        Atom t=atom(kind);
        XChangeProperty(display,v->id,atom("_NET_WM_WINDOW_TYPE"),XA_ATOM,32,PropModeReplace,(unsigned char *)&t,1);
    } else {
        XSizeHints sizes={.flags=PMinSize|PPosition,.min_width=MIN(580,b.w),.min_height=MIN(395,b.h),.x=b.x,.y=b.y};
        XSetWMNormalHints(display,v->id,&sizes);
    }
    if(im && v->event) v->ic=XCreateIC(im,XNInputStyle,XIMPreeditNothing|XIMStatusNothing,XNClientWindow,v->id,XNFocusWindow,v->id,NULL);
    XMapWindow(display,v->id);
    redraw(v);
}
static int hit(View *v,int x,int y) {
    for(int i=v->count-1;i>=0;i--) {
        Box b=v->hit[i];
        if(x>=b.x && y>=b.y && x<b.x+b.w && y<b.y+b.h) return i;
    }
    return -1;
}
static void close_view(View *v) { if(v->close) v->close(); else drop(v); }
static void dispatch(View *v,XEvent *e) {
    if(e->type==Expose) {
        XExposeEvent *a=&e->xexpose;
        Canvas *c=&v->canvas;
        if(c->pixmap) XCopyArea(display,c->pixmap,v->id,c->copy,a->x,a->y,a->width,a->height,a->x,a->y);
        if(!a->count) XFlush(display);
        return;
    }
    if(e->type==ConfigureNotify) {
        if(v->width!=e->xconfigure.width || v->height!=e->xconfigure.height) {
            v->width=e->xconfigure.width; v->height=e->xconfigure.height;
            redraw(v);
        }
        return;
    }
    if(e->type==ClientMessage && e->xclient.message_type==atom("WM_PROTOCOLS") &&
       (Atom)e->xclient.data.l[0]==wm_delete) { close_view(v); return; }
    if(v==grabbed && e->type==ButtonPress && (e->xbutton.x<0 || e->xbutton.y<0 ||
        e->xbutton.x>=v->width || e->xbutton.y>=v->height)) { close_view(v); return; }
    if(e->type==KeyPress && XLookupKeysym(&e->xkey,0)==XK_Escape) { close_view(v); return; }
    if(v->event) v->event(v,e);
    if(!v->id || !v->click) return;
    if(e->type==ButtonPress || e->type==ButtonRelease) {
        if(e->xbutton.button!=1) return;
        int i=hit(v,e->xbutton.x,e->xbutton.y);
        if(e->type==ButtonPress) v->pressed=i;
        else {
            int prev=v->pressed;
            v->pressed=-1;
            if(i>=0 && prev==i) v->click(v,i);
        }
    } else if(e->type==MotionNotify || e->type==LeaveNotify) {
        int i=e->type==LeaveNotify?-1:hit(v,e->xmotion.x,e->xmotion.y);
        if(i!=v->hover) {
            int previous=v->hover;
            v->hover=i;
            if(v==&dock && v->canvas.background) dock_hover(previous);
            else redraw(v);
        }
    } else if(e->type==KeyPress) {
        KeySym k=XLookupKeysym(&e->xkey,0);
        if(k==XK_Return || k==XK_space) {
            if(v->hover>=0 && v->hit[v->hover].w>0) v->click(v,v->hover);
        } else if((k==XK_Tab || k==XK_Down || k==XK_Up) && v->count) {
            int d=k==XK_Up || (e->xkey.state&ShiftMask)?-1:1;
            for(int j=0;j<v->count;j++) {
                v->hover=(v->hover+v->count+d)%v->count;
                if(v->hit[v->hover].w) break;
            }
            redraw(v);
        }
    }
}
// Xlib may read ahead during synchronous queries inside a D-Bus callback.
static gboolean prepare(GSource *s,gint *timeout) { *timeout=-1; return XPending(display)>0; }
static gboolean ready(GSource *s) { return XPending(display)>0; }
static gboolean drain(GSource *s,GSourceFunc f,gpointer data) {
    gboolean tasks_changed=FALSE;
    for(int j=0;j<128 && XPending(display);j++) {
        XEvent e;
        XNextEvent(display,&e);
        if(rr_event(&e) || (e.type==ConfigureNotify && e.xconfigure.window==root)) {
            if(e.type==ConfigureNotify) XRRUpdateConfiguration(&e);
            if(!pending) pending=g_timeout_add(45,monitors_changed,NULL);
            continue;
        }
        if(e.type==PropertyNotify && e.xproperty.window==root && e.xproperty.atom==clients) {
            tasks_changed=TRUE; continue;
        }
        // Coalesce adjacent motion only, never cross clicks, keys or windows.
        while(e.type==MotionNotify && j<127 && XEventsQueued(display,QueuedAlready)) {
            XEvent next;
            XPeekEvent(display,&next);
            if(next.type!=MotionNotify || next.xmotion.window!=e.xmotion.window ||
               next.xmotion.state!=e.xmotion.state) break;
            XNextEvent(display,&e); j++;
        }
        if(XFilterEvent(&e,None)) continue;
        for(unsigned i=0;i<G_N_ELEMENTS(views);i++) if(views[i] && views[i]->id==e.xany.window) {
            dispatch(views[i],&e);
            break;
        }
    }
    if(tasks_changed) refresh_tasks();
    XFlush(display);
    return TRUE;
}
void init_display(void) {
    setlocale(LC_ALL,"");
    XSetLocaleModifiers("");
    display=XOpenDisplay(NULL);
    if(!display) g_error("Cannot open X display");
    root=DefaultRootWindow(display);
    Cursor arrow=XCreateFontCursor(display,XC_left_ptr);
    XDefineCursor(display,root,arrow);
    XFreeCursor(display,arrow);
    XSetWindowBackground(display,root,0x243443);
    XClearWindow(display,root);
    int screen=DefaultScreen(display);
    int major,minor;
    if(!XRenderQueryVersion(display,&major,&minor) || (major==0 && minor<10))
        g_error("Heritage requires XRender 0.10 or later");
    XVisualInfo info;
    if(!XMatchVisualInfo(display,screen,32,TrueColor,&info)) g_error("Heritage requires an ARGB X11 visual");
    depth=info.depth; visual=info.visual;
    cmap=XCreateColormap(display,root,visual,AllocNone);
    wm_delete=atom("WM_DELETE_WINDOW");
    clients=atom("_NET_CLIENT_LIST");
    XSelectInput(display,root,PropertyChangeMask|StructureNotifyMask);
    rr_watch(display,root);
    monitors_changed(GINT_TO_POINTER(1));
    im=XOpenIM(display,NULL,NULL,NULL);
    static GSourceFuncs funcs={.prepare=prepare,.check=ready,.dispatch=drain};
    GSource *s=g_source_new(&funcs,sizeof(GSource));
    g_source_add_unix_fd(s,ConnectionNumber(display),G_IO_IN);
    g_source_attach(s,NULL);
    g_source_unref(s);
}
