// Compile the same harness against both revisions, with no production test hooks.
#define main heritage_main
#include "main.c"
#undef main
#include "x11.c"
#include <sys/resource.h>

static gint64 sample(View *v) {
    XSync(display,False);
    gint64 start=g_get_monotonic_time();
    for(int i=0;i<100;i++) {
        redraw(v);
        XSync(display,False);
    }
    return g_get_monotonic_time()-start;
}
static int compare_time(const void *a,const void *b) {
    gint64 x=*(const gint64 *)a,y=*(const gint64 *)b;
    return (x>y)-(x<y);
}
static void move_dock(int index) {
    Box b=dock.hit[index];
    XEvent e={.xmotion={.type=MotionNotify,.window=dock.id,.x=b.x+b.w/2,.y=b.y+b.h/2}};
    dispatch(&dock,&e);
}
static void hover_bench(const char *variant) {
    for(int i=0;i<4;i++) {
        move_dock(1+i%2);
        Canvas *c=&dock.canvas;
        XImage *partial=XGetImage(display,c->pixmap,0,0,c->width,c->height,AllPlanes,ZPixmap);
        redraw(&dock);
        XImage *full=XGetImage(display,c->pixmap,0,0,c->width,c->height,AllPlanes,ZPixmap);
        g_assert(partial && full);
        g_assert(!memcmp(partial->data,full->data,(size_t)full->bytes_per_line*full->height));
        XDestroyImage(partial); XDestroyImage(full);
    }
    gint64 times[5];
    for(int k=0;k<5;k++) {
        gint64 start=g_get_monotonic_time();
        for(int i=0;i<100;i++) { move_dock(1+i%2); XSync(display,False); }
        times[k]=g_get_monotonic_time()-start;
    }
    qsort(times,5,sizeof(times[0]),compare_time);
    printf("BENCH %s dock hover %.2f us/change\n",variant,times[2]/100.);
}
int main(int argc,char **argv) {
    if(argc!=3) return 64;
    init_display();
    base=g_strdup(argv[2]);
    prefs=g_strdup(HOME);
    start_dock();
    show_settings(FALSE);
    show_menu();
    int measured=0;
    for(unsigned i=0;i<G_N_ELEMENTS(views);i++) {
        View *v=views[i];
        if(!v) continue;
        char *name=NULL;
        if(!XFetchName(display,v->id,&name) || !name) return 1;
        if(strcmp(name,"Heritage Desktop")) {
            for(int j=0;j<10;j++) redraw(v);
            gint64 times[5];
            for(int j=0;j<5;j++) times[j]=sample(v);
            qsort(times,5,sizeof(times[0]),compare_time);
            printf("BENCH %s %s %.2f us/redraw\n",argv[1],name,times[2]/100.);
            measured++;
        }
        XFree(name);
    }
    hover_bench(argv[1]);
    struct rusage usage;
    getrusage(RUSAGE_SELF,&usage);
    printf("BENCH %s peak client RSS %ld KiB\n",argv[1],usage.ru_maxrss);
    return measured==3?0:1;
}
