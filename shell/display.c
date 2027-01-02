#include "heritage.h"
#include <X11/extensions/Xrandr.h>

/* All round trips are on discovery or explicit actions. Painting reads a snapshot. */
typedef struct {
    RROutput id;
    RRCrtc crtc;
    char label[128];
    int x,y;
    Rotation rotation,supported;
    GArray *modes;
    int current;
    gboolean shared,primary;
} Output;
typedef struct { RRMode id; int w,h; double hz; } Mode;
typedef struct {
    RROutput id;
    RRCrtc crtc;
    RRMode mode;
    Rotation rotation;
    int w,h,mmw,mmh;
} Config;
static GArray *outputs;
static int index_out,choice;
static Rotation angle;
static Config previous,trial;
static View *panel;
static guint timer;
static char feedback[128];

static Output *selected(void) {
    return outputs && outputs->len ? &g_array_index(outputs,Output,index_out) : NULL;
}
static void reset_choices(void) {
    Output *o=selected();
    if(o) { choice=o->current; angle=o->rotation; }
}
void display_refresh(void) {
    RROutput keep=selected()?selected()->id:None;
    if(!outputs) outputs=g_array_new(FALSE,FALSE,sizeof(Output));
    for(unsigned i=0;i<outputs->len;i++) g_array_unref(g_array_index(outputs,Output,i).modes);
    g_array_set_size(outputs,0);
    index_out=0;
    int major=1,minor=5;
    if(!XRRQueryVersion(display,&major,&minor) || (major==1 && minor<3)) return;
    XRRScreenResources *r=XRRGetScreenResourcesCurrent(display,root);
    if(!r) return;
    RROutput primary=XRRGetOutputPrimary(display,root);
    for(int i=0;i<r->noutput;i++) {
        RROutput id=r->outputs[i];
        XRROutputInfo *out=XRRGetOutputInfo(display,r,id);
        if(!out) continue;
        XRRCrtcInfo *c=out->crtc?XRRGetCrtcInfo(display,r,out->crtc):NULL;
        if(c && c->mode) {
            Output o={.id=id,.crtc=out->crtc,.rotation=c->rotation,.supported=c->rotations,
                      .x=c->x,.y=c->y,.shared=c->noutput!=1,.primary=id==primary,.current=-1,
                      .modes=g_array_new(FALSE,FALSE,sizeof(Mode))};
            g_snprintf(o.label,sizeof o.label,"%.*s    %d, %d%s",out->nameLen,out->name,c->x,c->y,
                       o.primary?"    Primary":"");
            for(int j=0;j<out->nmode;j++) for(int k=0;k<r->nmode;k++) {
                XRRModeInfo m=r->modes[k];
                if(m.id!=out->modes[j]) continue;
                double hz=m.hTotal && m.vTotal?(double)m.dotClock/m.hTotal/m.vTotal:0;
                if(m.modeFlags&RR_Interlace) hz*=2;
                if(m.modeFlags&RR_DoubleScan) hz/=2;
                Mode mode={m.id,m.width,m.height,hz};
                if(m.id==c->mode) o.current=o.modes->len;
                g_array_append_val(o.modes,mode);
                break;
            }
            if(o.current>=0) {
                if(id==keep || (!keep && o.primary)) index_out=outputs->len;
                g_array_append_val(outputs,o);
            } else g_array_unref(o.modes);
        }
        if(c) XRRFreeCrtcInfo(c);
        XRRFreeOutputInfo(out);
    }
    XRRFreeScreenResources(r);
    reset_choices();
}
static int xerror;
static int failed(Display *d,XErrorEvent *e) { xerror=e->error_code; return 0; }
static gboolean resize_screen(Config cfg) {
    XRRSetScreenSize(display,root,cfg.w,cfg.h,cfg.mmw,cfg.mmh);
    XSync(display,False);
    return !xerror;
}
/* Never disable an output or reconfigure another monitor. Grow before changing
 * the CRTC, shrink afterwards. Reject stale previews after hotplug. */
static gboolean apply(Config from,Config to) {
    XSync(display,False);
    XErrorHandler old=XSetErrorHandler(failed);
    xerror=0;
    gboolean ok=FALSE;
    XRRScreenResources *r=XRRGetScreenResourcesCurrent(display,root);
    if(!r) goto done;
    int active=0;
    for(int i=0;i<r->ncrtc;i++) {
        XRRCrtcInfo *c=XRRGetCrtcInfo(display,r,r->crtcs[i]);
        if(!c) goto done;
        if(c->mode) {
            gboolean valid=r->crtcs[i]==from.crtc && c->mode==from.mode &&
                c->rotation==from.rotation && c->noutput==1 && c->outputs[0]==from.id &&
                c->x==0 && c->y==0;
            XRRFreeCrtcInfo(c);
            if(!valid) goto done;
            active++;
        } else XRRFreeCrtcInfo(c);
    }
    int minw,minh,maxw,maxh;
    if(active!=1 || !XRRGetScreenSizeRange(display,root,&minw,&minh,&maxw,&maxh) ||
       to.w<minw || to.h<minh || to.w>maxw || to.h>maxh || xerror) goto done;
    Config stage=to;
    stage.w=MAX(from.w,to.w); stage.h=MAX(from.h,to.h);
    gboolean grew=stage.w!=from.w || stage.h!=from.h;
    if(grew && !resize_screen(stage)) goto done;
    if(XRRSetCrtcConfig(display,r,to.crtc,CurrentTime,0,0,to.mode,to.rotation,&to.id,1)!=Success || xerror) {
        if(grew) resize_screen(from);
        goto done;
    }
    ok=TRUE;
    if((stage.w!=to.w || stage.h!=to.h) && !resize_screen(to)) {
        g_warning("Framebuffer could not shrink. Check display geometry.");
    }
done:
    if(r) XRRFreeScreenResources(r);
    XSync(display,False);
    XSetErrorHandler(old);
    return ok;
}
void display_cancel(void) {
    if(!timer) return;
    g_source_remove(timer);
    timer=0;
    if(!apply(trial,previous)) message("Could not restore the previous mode. Check the connected displays.");
    display_refresh();
    if(panel) redraw(panel);
}
static gboolean expire_mode(gpointer data) {
    display_cancel();
    return G_SOURCE_REMOVE;
}
void display_action(View *v,int id) {
    feedback[0]=0;
    if(timer) {
        if(id==38) { g_source_remove(timer); timer=0; display_refresh(); }
        else display_cancel();
        return;
    }
    Output *o=selected();
    if(!o) return;
    if(id==30 || id==31) {
        index_out=(index_out+(int)outputs->len+(id==30?-1:1))%outputs->len;
        reset_choices();
    } else if(id==36) {
        XRRSetOutputPrimary(display,root,o->id);
        display_refresh();
    } else if(outputs->len==1 && !o->shared && !o->x && !o->y) {
        int n=o->modes->len;
        if(id==32 || id==33) choice=(choice+n+(id==32?-1:1))%n;
        if(id==34) {
            Rotation r=angle&15;
            for(int i=0;i<4;i++) {
                r=r==RR_Rotate_270?RR_Rotate_0:r<<1;
                if(o->supported&r) break;
            }
            angle=(angle&~15)|r;
        }
        if(id!=35 || (choice==o->current && angle==o->rotation)) return;
        int s=DefaultScreen(display);
        Mode m=g_array_index(o->modes,Mode,choice);
        previous=(Config){o->id,o->crtc,g_array_index(o->modes,Mode,o->current).id,o->rotation,
            DisplayWidth(display,s),DisplayHeight(display,s),MAX(1,DisplayWidthMM(display,s)),MAX(1,DisplayHeightMM(display,s))};
        gboolean swap=angle&(RR_Rotate_90|RR_Rotate_270);
        int w=swap?m.h:m.w,h=swap?m.w:m.h;
        trial=(Config){o->id,o->crtc,m.id,angle,w,h,MAX(1,w*previous.mmw/previous.w),MAX(1,h*previous.mmh/previous.h)};
        if(w<640 || h<480 || !apply(previous,trial)) {
            g_strlcpy(feedback,"Mode unavailable or smaller than 640 × 480.",sizeof feedback);
            display_refresh();
        } else {
            panel=v;
            timer=g_timeout_add(15000,expire_mode,NULL);
        }
    }
}
void display_panel(View *v,Canvas *c) {
    int w=v->width-227;
    if(timer) {
        type(c,(Box){210,110,w,30},"Keep this mode? Reverts after 15 seconds.",12,TRUE,FALSE,0x192632);
        button(v,c,(Box){210,155,110,30},38,"Keep");
        button(v,c,(Box){330,155,110,30},39,"Revert");
        return;
    }
    Output *o=selected();
    if(!o) {
        type(c,(Box){210,110,w,30},"No active RandR outputs detected",12,FALSE,FALSE,0x192632);
        return;
    }
    Box nav[2];
    grid((Box){210,101,70,29},nav,2,1,4);
    button(v,c,nav[0],30,"‹"); button(v,c,nav[1],31,"›");
    type(c,(Box){290,101,w-80,29},o->label,12,TRUE,FALSE,0x192632);
    Mode m=g_array_index(o->modes,Mode,choice);
    char label[96];
    g_snprintf(label,sizeof label,"%d × %d",m.w,m.h);
    if(m.hz>0) g_snprintf(label,sizeof label,"%d × %d    %.2f Hz",m.w,m.h,m.hz);
    gboolean simple=outputs->len==1 && !o->shared && !o->x && !o->y;
    if(simple) {
        button(v,c,(Box){210,147,33,29},32,"‹");
        button(v,c,(Box){247,147,33,29},33,"›");
    }
    type(c,(Box){290,147,w-80,29},label,12,FALSE,FALSE,0x192632);
    if(!o->primary) button(v,c,(Box){210,196,146,30},36,"Set as primary");
    if(simple) {
        int rot=angle&15;
        g_snprintf(label,sizeof label,"Rotate   %d°",rot==1?0:rot==2?90:rot==4?180:270);
        button(v,c,(Box){369,196,138,30},34,label);
        button(v,c,(Box){210,248,146,30},35,"Preview mode");
    }
    type(c,(Box){210,292,w,30},simple?feedback:"Use one active display to preview modes.",11,FALSE,FALSE,0x445566);
}
