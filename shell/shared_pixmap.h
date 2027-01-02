#pragma once
#include <X11/extensions/XShm.h>
#include <sys/ipc.h>
#include <sys/shm.h>

/* A shared upload is immutable while the server can sample it. Keep the
 * attachment until the dependent Render picture has been released. */
typedef struct {
    XShmSegmentInfo segment;
    Pixmap pixmap;
} SharedPixmap;

static int shm_error;
static int shm_failed(Display *d,XErrorEvent *event) {
    shm_error=event->error_code;
    return 0;
}
static void shared_release(SharedPixmap *s) {
    if(!s->pixmap) return;
    XFreePixmap(display,s->pixmap);
    XShmDetach(display,&s->segment);
    shmdt(s->segment.shmaddr);
    s->pixmap=None;
}
static gboolean shared_buffer(SharedPixmap *s,XImage *im) {
    static int supported=-1;
    const char *flag=g_getenv("HERITAGE_SHM");
    if((flag && !strcmp(flag,"0")) || im->depth!=32 || im->bits_per_pixel!=32 ||
       im->bytes_per_line!=4*im->width || (gsize)im->width*im->height<262144) return FALSE;
    if(supported<0) {
        Bool pixmaps=False;
        int major,minor;
        supported=XShmQueryExtension(display) &&
                  XShmQueryVersion(display,&major,&minor,&pixmaps) &&
                  pixmaps && XShmPixmapFormat(display)==ZPixmap;
    }
    if(!supported) return FALSE;
    XShmSegmentInfo *seg=&s->segment;
    seg->shmid=shmget(IPC_PRIVATE,(size_t)im->height*im->bytes_per_line,IPC_CREAT|0600);
    if(seg->shmid<0) return FALSE;
    seg->shmaddr=shmat(seg->shmid,NULL,0);
    if(seg->shmaddr==(char *)-1) {
        shmctl(seg->shmid,IPC_RMID,NULL);
        return FALSE;
    }
    seg->readOnly=False;
    // Extension advertisement does not guarantee attachment (nested X, IPC namespaces).
    XSync(display,False);
    XErrorHandler old=XSetErrorHandler(shm_failed);
    shm_error=0;
    Bool attached=XShmAttach(display,seg);
    XSync(display,False);
    attached=attached && !shm_error;
    shmctl(seg->shmid,IPC_RMID,NULL);
    if(attached) {
        s->pixmap=XShmCreatePixmap(display,root,seg->shmaddr,seg,im->width,im->height,32);
        XSync(display,False);
        if(shm_error || !s->pixmap) {
            XShmDetach(display,seg);
            s->pixmap=None;
        }
    }
    XSetErrorHandler(old);
    if(!s->pixmap) {
        shmdt(seg->shmaddr);
        supported=0;
        return FALSE;
    }
    im->data=seg->shmaddr;
    return TRUE;
}
