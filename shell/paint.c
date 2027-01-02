#include "heritage.h"
#include <X11/Xutil.h>
#include <math.h>
#include "shared_pixmap.h"

Box inset(Box b,int n) { return (Box){b.x+n,b.y+n,b.w-2*n,b.h-2*n}; }
Box offset(Box b,int x) { return (Box){b.x+x,b.y,b.w-x,b.h}; }

static XRenderColor rgba(unsigned rgb,double a) {
    return (XRenderColor){((rgb>>16)&255)*257,((rgb>>8)&255)*257,(rgb&255)*257,65535*a+.5};
}
// RENDER expects premultiplied solids but interpolates straight gradient stops.
static XRenderColor solid(unsigned rgb,double a) {
    XRenderColor k=rgba(rgb,a);
    k.red*=a; k.green*=a; k.blue*=a;
    return k;
}
void fill(Canvas *c,Box b,unsigned rgb,double a) {
    if(b.w<1 || b.h<1) return;
    XRenderColor color=solid(rgb,a);
    XRenderFillRectangle(display,PictOpOver,c->dest,&color,b.x,b.y,b.w,b.h);
}
void stop(Gradient *g,double at,unsigned rgb,double alpha) {
    g_assert(g->count<8);
    g->positions[g->count]=XDoubleToFixed(at);
    g->colors[g->count++]=rgba(rgb,alpha);
}
static XImage *image_new(int w,int h,int depth,SharedPixmap *shared) {
    XImage *im=XCreateImage(display,DefaultVisual(display,DefaultScreen(display)),depth,ZPixmap,0,NULL,w,h,32,0);
    if(!im) g_error("Cannot create XRender upload buffer");
    if(shared && shared_buffer(shared,im)) return im;
    im->data=calloc(h,im->bytes_per_line);
    if(!im->data) g_error("Cannot allocate XRender upload buffer");
    return im;
}
static Picture upload(XImage *im) {
    Pixmap pix=XCreatePixmap(display,root,im->width,im->height,im->depth);
    GC gc=XCreateGC(display,pix,0,NULL);
    XPutImage(display,pix,gc,im,0,0,0,0,im->width,im->height);
    XFreeGC(display,gc);
    XRenderPictFormat *fmt=XRenderFindStandardFormat(display,im->depth==8?PictStandardA8:PictStandardARGB32);
    Picture pic=XRenderCreatePicture(display,pix,fmt,0,NULL);
    XDestroyImage(im);
    XFreePixmap(display,pix);
    return pic;
}
// Cache coverage masks for rounded rectangles, outlines and elliptical highlights.
typedef struct {int w,h,r; gboolean ring; Picture pic;} MaskEntry;
static double coverage(double x,double y,double w,double h,int r) {
    if(w<=0 || h<=0) return 0;
    double dx=fabs(x-w*.5),dy=fabs(y-h*.5);
    if(r<0) {
        double d=hypot(dx*2/w,dy*2/h);
        return CLAMP(.5+(1-d)*MIN(w,h)/2,0.,1.);
    }
    if(dx>w*.5 || dy>h*.5) return 0;
    if(!r) return 1;
    dx=MAX(0.,dx-w*.5+r); dy=MAX(0.,dy-h*.5+r);
    return CLAMP(r+.5-hypot(dx,dy),0.,1.);
}
static Picture mask_for(Box b,int r,gboolean ring) {
    static MaskEntry cache[64];
    static unsigned next;
    if(!r && !ring) return None;
    r=MIN(r,MIN(b.w,b.h)/2);
    for(unsigned i=0;i<G_N_ELEMENTS(cache);i++) {
        MaskEntry *e=cache+i;
        if(e->w==b.w && e->h==b.h && e->r==r && e->ring==ring) return e->pic;
    }
    MaskEntry *e=cache+(next++%G_N_ELEMENTS(cache));
    if(e->pic) XRenderFreePicture(display,e->pic);
    XImage *im=image_new(b.w,b.h,8,NULL);
    for(int y=0;y<b.h;y++) for(int x=0;x<b.w;x++) {
        double a=coverage(x+.5,y+.5,b.w,b.h,r);
        if(ring) a-=coverage(x-.5,y-.5,b.w-2,b.h-2,MAX(0,r-1));
        XPutPixel(im,x,y,(unsigned long)(CLAMP(a,0.,1.)*255+.5));
    }
    *e=(MaskEntry){b.w,b.h,r,ring,upload(im)};
    return e->pic;
}
static void layer(Canvas *c,Box b,int r,gboolean ring,Picture source) {
    if(b.w>0 && b.h>0)
        XRenderComposite(display,PictOpOver,source,mask_for(b,r,ring),c->dest,0,0,0,0,b.x,b.y,b.w,b.h);
}
static void tint(Canvas *c,Box b,int r,gboolean ring,unsigned rgb,double a) {
    XRenderColor k=solid(rgb,a);
    Picture src=XRenderCreateSolidFill(display,&k);
    layer(c,b,r,ring,src);
    XRenderFreePicture(display,src);
}
void border(Canvas *c,Box b,int r,unsigned rgb,double a) {
    tint(c,b,r,TRUE,rgb,a);
}
void linear(Canvas *c,Box b,int r,Gradient *g,int x1,int y1,int x2,int y2) {
    if(b.w<=0 || b.h<=0) return;
    XLinearGradient path={{XDoubleToFixed(x1-b.x),XDoubleToFixed(y1-b.y)},
                          {XDoubleToFixed(x2-b.x),XDoubleToFixed(y2-b.y)}};
    Picture src=XRenderCreateLinearGradient(display,&path,g->positions,g->colors,g->count);
    XRenderPictureAttributes opts={.repeat=RepeatPad};
    XRenderChangePicture(display,src,CPRepeat,&opts);
    layer(c,b,r,FALSE,src);
    XRenderFreePicture(display,src);
}
void bevel(Canvas *c,Box b,int radius,unsigned top,unsigned bottom,unsigned edge,double a) {
    Gradient g={0};
    stop(&g,0,top,a); stop(&g,1,bottom,a);
    linear(c,b,radius,&g,b.x,b.y,b.x,b.y+b.h);
    border(c,b,radius,edge,MIN(1.,a+.32));
}
typedef struct { Picture image,reflection; SharedPixmap *shared; } Texture;
static void free_texture(gpointer ptr) {
    Texture *t=ptr;
    XRenderFreePicture(display,t->image);
    if(t->reflection) XRenderFreePicture(display,t->reflection);
    if(t->shared) { shared_release(t->shared); g_free(t->shared); }
    g_free(t);
}
// Icons and their reflections live as long as the cached decoded image.
static Picture texture(HeritageImage *p,gboolean reflect) {
    Texture *t=p->texture;
    if(!t) {
        t=g_new0(Texture,1);
        p->texture=t; p->destroy=free_texture;
    }
    Picture *result=reflect?&t->reflection:&t->image;
    if(*result) return *result;
    int w=p->w,h=p->h;
    int height=reflect?MIN(h,8):h;
    if(!reflect && (gsize)w*height>=262144) t->shared=g_new0(SharedPixmap,1);
    XImage *im=image_new(w,height,32,reflect?NULL:t->shared);
    gboolean native=im->bits_per_pixel==32 &&
        im->byte_order==(G_BYTE_ORDER==G_LITTLE_ENDIAN?LSBFirst:MSBFirst);
    for(int j=0;j<height;j++) {
        const guint8 *src=p->rgba+(reflect?h-1-j:j)*(4*w);
        for(int i=0;i<w;i++,src+=4) {
            guint a=src[3];
            if(reflect) a=a*.42*(height-j)/height;
            guint32 pixel=a<<24 | (src[0]*a/255)<<16 | (src[1]*a/255)<<8 | src[2]*a/255;
            if(native) ((guint32 *)(im->data+(gsize)j*im->bytes_per_line))[i]=pixel;
            else XPutPixel(im,i,j,pixel);
        }
    }
    if(!reflect && t->shared && t->shared->pixmap) {
        *result=XRenderCreatePicture(display,t->shared->pixmap,
            XRenderFindStandardFormat(display,PictStandardARGB32),0,NULL);
        im->data=NULL;
        XDestroyImage(im);
    } else *result=upload(im);
    return *result;
}
void paint_icon(Canvas *c,Box b,HeritageImage *p) {
    int w=p->w,h=p->h;
    layer(c,(Box){b.x+(b.w-w)/2,b.y+(b.h-h)/2,w,h},0,FALSE,texture(p,FALSE));
}
void dock_art(Canvas *c,Box b,HeritageImage *p,gboolean orb) {
    int w=p->w,h=p->h;
    int mid=b.x+b.w/2,x=b.x+(b.w-w+1)/2,y=b.y+(orb?(b.h-h+1)/2:4);
    if(orb) {
        tint(c,(Box){mid-29,b.y+1,58,58},-1,FALSE,0,.56);
        tint(c,(Box){mid-28,b.y+2,56,56},-1,FALSE,0xf2e6ff,.94);
        Gradient g={0};
        stop(&g,0,0xe8a2ff,1); stop(&g,.39,0x9166ed,1); stop(&g,.74,0x47329c,1);
        stop(&g,.93,0x2e2063,1); stop(&g,1,0xb07bff,1);
        XRadialGradient path={{19<<16,10<<16,2<<16},{27<<16,27<<16,27<<16}};
        Picture src=XRenderCreateRadialGradient(display,&path,g.positions,g.colors,g.count);
        XRenderPictureAttributes opts={.repeat=RepeatPad};
        XRenderChangePicture(display,src,CPRepeat,&opts);
        layer(c,(Box){mid-27,b.y+3,54,54},-1,FALSE,src);
        XRenderFreePicture(display,src);
    }
    XRenderColor shade=solid(0,.78);
    Picture shadow=XRenderCreateSolidFill(display,&shade);
    Picture pic=texture(p,FALSE);
    XRenderComposite(display,PictOpOver,shadow,pic,c->dest,0,0,0,0,x+1,y+2,w,h);
    XRenderFreePicture(display,shadow);
    layer(c,(Box){x,y,w,h},0,FALSE,pic);
    if(orb) tint(c,(Box){mid-21,b.y+6,42,20},-1,FALSE,0xffffff,.24);
    else layer(c,(Box){x,y+h+2,w,MIN(h,8)},0,FALSE,texture(p,TRUE));
}
// Keep synchronous filesystem lookups out of bursts of pointer events.
gboolean artwork_current(HeritageImage *p) {
    if(!p) return FALSE;
    gint64 now=g_get_monotonic_time();
    if(now<p->check_after) return TRUE;
    if(!hi_current(p)) return FALSE;
    p->check_after=now+G_TIME_SPAN_SECOND;
    return TRUE;
}
void icon(Canvas *c,Box b,const char *key,const char *fallback,GIcon *gio,int size) {
    static GHashTable *cache;
    if(!cache) cache=g_hash_table_new_full(g_str_hash,g_str_equal,g_free,hi_free);
    if(g_hash_table_size(cache)>384) g_hash_table_remove_all(cache);
    g_autofree char *spec=gio?g_icon_to_string(gio):NULL;
    const char *name=key?key:"",*source=spec?spec:fallback?fallback:"";
    char small[192];
    g_autofree char *long_id=NULL;
    int length=g_snprintf(small,sizeof small,"%d:%s:%s",size,name,source);
    if(length<0 || (size_t)length>=sizeof small)
        long_id=g_strdup_printf("%d:%s:%s",size,name,source);
    const char *id=long_id?long_id:small;
    HeritageImage *p=g_hash_table_lookup(cache,id);
    if(!artwork_current(p)) {
        p=NULL;
        if(gio && G_IS_FILE_ICON(gio)) {
            g_autofree char *path=g_file_get_path(g_file_icon_get_file(G_FILE_ICON(gio)));
            if(path) p=hi_load(path,size);
        } else if(gio && G_IS_THEMED_ICON(gio)) {
            fallback=g_themed_icon_get_names(G_THEMED_ICON(gio))[0];
        }
        if(!p) p=pix(key,fallback,size);
        g_hash_table_insert(cache,g_strdup(id),p);
    }
    paint_icon(c,b,p);
}

// Keep the advertised root pixmap alive for Picom until its replacement is ready.
gboolean paint_wallpaper(const char *path) {
    static Pixmap previous;
    int screen=DefaultScreen(display);
    int w=DisplayWidth(display,screen),h=DisplayHeight(display,screen);
    HeritageImage *im=hi_load(path,MIN(8192,MAX(w,h)));
    if(!im) return FALSE;
    Picture src=texture(im,FALSE);
    double scale=MIN((double)im->w/w,(double)im->h/h);
    XTransform cover={{{XDoubleToFixed(scale),0,XDoubleToFixed((im->w-w*scale)/2)},
                       {0,XDoubleToFixed(scale),XDoubleToFixed((im->h-h*scale)/2)},
                       {0,0,XDoubleToFixed(1)}}};
    XRenderSetPictureTransform(display,src,&cover);
    XRenderSetPictureFilter(display,src,FilterBilinear,NULL,0);
    Pixmap next=XCreatePixmap(display,root,w,h,DefaultDepth(display,screen));
    Picture dest=XRenderCreatePicture(display,next,
        XRenderFindVisualFormat(display,DefaultVisual(display,screen)),0,NULL);
    XRenderComposite(display,PictOpSrc,src,None,dest,0,0,0,0,0,0,w,h);
    XRenderFreePicture(display,dest);
    hi_free(im);
    XSetWindowBackgroundPixmap(display,root,next);
    XChangeProperty(display,root,XInternAtom(display,"_XROOTPMAP_ID",False),
        XA_PIXMAP,32,PropModeReplace,(unsigned char *)&next,1);
    XClearWindow(display,root);
    if(previous) XFreePixmap(display,previous);
    previous=next;
    XFlush(display);
    return TRUE;
}
