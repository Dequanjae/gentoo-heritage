#include "heritage.h"
#include <math.h>
#include <X11/Xutil.h>
enum { FAVORITE_COUNT=G_N_ELEMENTS(favorites) };
View dock;
static View desktop,context;
static char *taskkey[64],*paths[6];
static Window taskid[64];
static int ntasks;
static char battery[20];
static const char *network;
static const char *titles[]={"Home","File System","Trash","Documents","Downloads","Pictures"};
static void art(Canvas *c,Box b,const char *key,const char *fallback) {
    static GHashTable *artwork;
    if(!artwork) artwork=g_hash_table_new_full(g_str_hash,g_str_equal,NULL,hi_free);
    HeritageImage *pic=g_hash_table_lookup(artwork,key);
    if(!artwork_current(pic)) {
        pic=pix(key,fallback,33);
        g_hash_table_insert(artwork,(gpointer)key,pic);
    }
    dock_art(c,b,pic,FALSE);
}
// The client list can change between the property read and XGetClassHint.
static XErrorHandler previous_handler;
static int disappeared(Display *d,XErrorEvent *e) {
    if(e->error_code==BadWindow) return 0;
    return previous_handler(d,e);
}
void refresh_tasks(void) {
    Atom type;
    int format;
    unsigned long count,rest;
    unsigned char *data=NULL;
    for(int i=0;i<ntasks;i++) g_free(taskkey[i]);
    ntasks=0;
    int slots=MIN(64,(dock.width-380-45*FAVORITE_COUNT)/43);
    if(XGetWindowProperty(display,root,XInternAtom(display,"_NET_CLIENT_LIST",False),
        0,4096,False,XA_WINDOW,&type,&format,&count,&rest,&data)==Success &&
        type==XA_WINDOW && format==32) {
        previous_handler=XSetErrorHandler(disappeared);
        for(unsigned long i=0;i<count && ntasks<slots;i++) {
            Window win=((Window *)data)[i];
            if(win==dock.id || win==desktop.id || win==context.id) continue;
            XClassHint hint={0};
            if(!XGetClassHint(display,win,&hint)) continue;
            char *key=g_ascii_strdown(hint.res_class?hint.res_class:"",-1);
            if(hint.res_name) XFree(hint.res_name);
            if(hint.res_class) XFree(hint.res_class);
            if(!strcmp(key,"heritage")) {g_free(key);continue;}
            if(!strcmp(key,"heritage-shell")) {g_free(key);key=g_strdup("gear");}
            if(!strcmp(key,"st-256color") || !strcmp(key,"stterm")) {g_free(key);key=g_strdup("st");}
            taskkey[ntasks]=key;
            taskid[ntasks++]=win;
        }
        XSync(display,False);
        XSetErrorHandler(previous_handler);
    }
    if(data) XFree(data);
    redraw(&dock);
}
static void wm_message(Window win,const char *name) {
    XEvent ev={0};
    ev.xclient.type=ClientMessage;
    ev.xclient.window=win;
    ev.xclient.message_type=XInternAtom(display,name,False);
    ev.xclient.format=32;
    ev.xclient.data.l[0]=2;
    ev.xclient.data.l[1]=CurrentTime;
    XSendEvent(display,root,False,SubstructureNotifyMask|SubstructureRedirectMask,&ev);
    XFlush(display);
}
void end_session(void) { wm_message(root,"_HERITAGE_LOGOUT"); }

static gboolean tick(gpointer data) {
    static gint64 minute=-1;
    gint64 current=g_get_real_time()/60000000;
    char lastbat[sizeof battery];
    g_strlcpy(lastbat,battery,sizeof lastbat);
    const char *old=network;
    const char *icon="network-offline";
    GDir *dir=g_dir_open("/sys/class/net",0,NULL);
    const char *name;
    while(dir && (name=g_dir_read_name(dir))) {
        g_autofree char *file=g_build_filename("/sys/class/net",name,"operstate",NULL),*state=NULL;
        if(!g_file_get_contents(file,&state,NULL,NULL) || strcmp(g_strstrip(state),"up")) continue;
        g_autofree char *wifi=g_build_filename("/sys/class/net",name,"wireless",NULL);
        if(g_file_test(wifi,G_FILE_TEST_EXISTS)) { icon="network-wireless"; break; }
        icon="network-wired";
    }
    if(dir) g_dir_close(dir);
    network=icon;
    dir=g_dir_open("/sys/class/power_supply",0,NULL);
    battery[0]=0;
    while(dir && (name=g_dir_read_name(dir))) {
        if(!g_str_has_prefix(name,"BAT")) continue;
        g_autofree char *file=g_build_filename("/sys/class/power_supply",name,"capacity",NULL),*value=NULL;
        if(!g_file_get_contents(file,&value,NULL,NULL)) continue;
        g_autofree char *percent=g_strconcat(g_strstrip(value),"%",NULL);
        g_strlcpy(battery,percent,sizeof battery);
        break;
    }
    if(dir) g_dir_close(dir);
    if(current!=minute || g_strcmp0(old,network) || strcmp(lastbat,battery)) redraw(&dock);
    minute=current;
    return G_SOURCE_CONTINUE;
}
static const char *commands[]={"@home","heritage-terminal","@Help","@settings","@power"};
static void context_click(View *v,int i) { drop(v); perform(commands[i]); }
static void context_draw(View *v,Canvas *c) {
    const char *labels[]={"Open Home","Terminal","Ask Larry","System Settings","Power"};
    Box cells[5];
    grid((Box){5,6,168,145},cells,1,5,1);
    bevel(c,(Box){0,0,178,157},9,0x303236,0x000000,0x939699,.94);
    for(int i=0;i<5;i++) {
        add_hit(v,cells[i],i);
        if(i==v->hover) bevel(c,cells[i],2,0xffffff,0xfefefe,0xeeeeee,1);
        type(c,offset(cells[i],10),labels[i],12,FALSE,FALSE,i==v->hover?0:0xffffff);
    }
}
static void right_click(View *v,XEvent *e) {
    if(e->type!=ButtonPress || e->xbutton.button!=3) return;
    Box m=area();
    context=(View){.draw=context_draw,.click=context_click};
    show(&context,"Heritage Actions","_NET_WM_WINDOW_TYPE_POPUP_MENU",
        (Box){MIN(m.x+m.w-180,e->xbutton.x_root),MIN(m.y+m.h-160,e->xbutton.y_root),178,157});
    grab(&context);
}
static void desk_draw(View *v,Canvas *c) {
    Box cells[6];
    grid((Box){0,0,88,v->height},cells,1,6,10);
    for(int i=0,j=0;i<6;i++) if(paths[i]) {
        Box b=cells[j++];
        add_hit(v,b,i);
        icon(c,(Box){0,b.y,88,38},i==0?"home":i==1?"root":i==2?"trash":titles[i],"folder",NULL,36);
        Box t={1,b.y+38,86,18};
        if(v->selected==i) bevel(c,t,1,0,0,0,1);
        type(c,t,titles[i],11,TRUE,TRUE,0xffffff);
    }
}
static void desk_click(View *v,int i) {
    static gint64 last;
    gint64 now=g_get_monotonic_time();
    if(v->selected==i && now-last<420000) {run("xdg-open",paths[i]);last=0;}
    else last=now;
    v->selected=i;
    redraw(v);
}
static void dock_click(View *v,int i) {
    if(!i) perform("@menu");
    else if(i>0 && i<=FAVORITE_COUNT) perform(favorites[i-1].command);
    else if(i==7) settings_page(3);
    else if(i==8) settings_page(4);
    else if(i==9) perform("@Show");
    else if(i==10) perform("@settings");
    else if(i>=11 && i<11+npins) open_pin(pin_ids[i-11]);
    else if(i>=16 && i<16+ntasks) wm_message(taskid[i-16],"_NET_ACTIVE_WINDOW");
}
static void dock_item(Canvas *c,int id,Box b) {
    if(id>=16) {
        int i=id-16;
        if(dock.hover==id) bevel(c,b,3,0xffffff,0x333333,0xffffff,.5);
        icon(c,b,taskkey[i],taskkey[i],NULL,25);
    } else {
        const App *app=&favorites[id-1];
        if(dock.hover==id) bevel(c,b,4,0xffffff,0x72a4cc,0xffffff,.44);
        art(c,b,app->key,app->fallback);
    }
}
void dock_hover(int previous) {
    Canvas *c=&dock.canvas;
    int ids[]={previous,dock.hover};
    for(unsigned i=0;i<G_N_ELEMENTS(ids);i++) {
        int id=ids[i];
        if(!((id>=1 && id<=FAVORITE_COUNT) || (id>=16 && id<16+ntasks))) continue;
        Box b=dock.hit[id];
        // Include the last reflection row below the button.
        int h=id<16?c->height-b.y:b.h;
        XCopyArea(display,c->background,c->pixmap,c->copy,b.x,b.y,b.w,h,b.x,b.y);
        dock_item(c,id,b);
        XCopyArea(display,c->pixmap,dock.id,c->copy,b.x,b.y,b.w,h,b.x,b.y);
    }
}
static void dock_draw(View *v,Canvas *c) {
    int w=v->width;
    Box a[FAVORITE_COUNT],orb={0,2,61,60};
    static HeritageImage *logo;
    if(!artwork_current(logo)) {
        hi_free(logo);
        logo=pix("gentoo","start-here",38);
        if(c->background) {
            XFreePixmap(display,c->background);
            c->background=None;
            XRenderColor clear={0};
            XRenderFillRectangle(display,PictOpSrc,c->dest,&clear,0,0,w,c->height);
        }
    }
    if(!c->background) {
        Gradient g={0};
        stop(&g,0,0xffffff,.95);stop(&g,.05,0x8f9daa,.55);stop(&g,.48,0x485360,.51);
        stop(&g,.51,0x070a0e,.67);stop(&g,.93,0x273039,.48);stop(&g,1,0xffffff,.63);
        linear(c,(Box){0,14,w,48},0,&g,0,14,0,62);
        dock_art(c,orb,logo,TRUE);
        c->background=XCreatePixmap(display,v->id,w,c->height,32);
        XCopyArea(display,c->pixmap,c->background,c->copy,0,0,w,c->height,0,0);
    }
    add_hit(v,orb,0);
    int right=w-202-(*battery?42:0)-npins*26;
    int appw=MIN(45*FAVORITE_COUNT,MAX(45,right-61));
    grid((Box){61,15,appw,46},a,FAVORITE_COUNT,1,0);
    for(int i=0;i<FAVORITE_COUNT;i++) {
        add_hit(v,a[i],i+1);
        dock_item(c,i+1,a[i]);
    }
    if(ntasks) {
        Box tasks[64];
        grid((Box){65+appw,17,ntasks*40,42},tasks,ntasks,1,1);
        for(int i=0;i<ntasks;i++) {
            add_hit(v,tasks[i],16+i);
            dock_item(c,16+i,tasks[i]);
        }
    }
    for(int i=0;i<npins;i++) {
        Box b={right+26*i,18,26,40};
        add_hit(v,b,11+i);
        icon(c,b,"notice","dialog-information",NULL,19);
    }
    Box tray[2];
    grid((Box){right+npins*26,16,60,44},tray,2,1,0);
    add_hit(v,tray[0],7); add_hit(v,tray[1],8);
    icon(c,tray[0],!g_strcmp0(network,"network-wireless")?"signal":!g_strcmp0(network,"network-wired")?"monitor":"network","network-offline",NULL,22);
    icon(c,tray[1],"speaker","audio-volume-high",NULL,22);
    if(*battery) type(c,(Box){w-184,14,42,48},battery,11,TRUE,TRUE,0xffffff);
    Box face={w-142,15,46,46},clock={w-96,14,96,48};
    add_hit(v,face,9); add_hit(v,clock,10);
    icon(c,face,"larry-face","dialog-information",NULL,36);
    if(unread) {
        char num[12];g_snprintf(num,sizeof num,"%d",unread);
        Box b={w-115,16,19,17};
        bevel(c,b,8,0xff4545,0x990000,0xffffff,1);
        type(c,b,num,10,TRUE,TRUE,0xffffff);
    }
    static char *time,*date;
    static gint64 displayed=-1;
    gint64 minute=g_get_real_time()/G_TIME_SPAN_MINUTE;
    if(displayed!=minute) {
        g_autoptr(GDateTime) now=g_date_time_new_now_local();
        g_free(time); g_free(date);
        time=g_date_time_format(now,"%I:%M %p");
        date=g_date_time_format(now,"%a, %b %d");
        displayed=minute;
    }
    type(c,(Box){clock.x,19,96,20},time,13,TRUE,TRUE,0xffffff);
    type(c,(Box){clock.x,38,96,18},date,11,FALSE,TRUE,0xffffff);
}
void start_dock(void) {
    Box m=area();
    dock=(View){.draw=dock_draw,.click=dock_click,.event=right_click,.selected=m.h};
    show(&dock,"Heritage Dock","_NET_WM_WINDOW_TYPE_DOCK",(Box){m.x,m.y+m.h-62,m.w,62});
    long strut[]={0,0,0,DisplayHeight(display,DefaultScreen(display))-m.y-m.h+52,0,0,0,0,0,0,m.x,m.x+m.w-1};
    XChangeProperty(display,dock.id,XInternAtom(display,"_NET_WM_STRUT_PARTIAL",False),XA_CARDINAL,32,PropModeReplace,(unsigned char *)strut,12);
    XChangeProperty(display,dock.id,XInternAtom(display,"_NET_WM_STRUT",False),XA_CARDINAL,32,PropModeReplace,(unsigned char *)strut,4);
    GArray *r=g_array_new(FALSE,FALSE,sizeof(XRectangle));
    glass_region(r,0,14,m.w,48,0);glass_region(r,0,2,61,60,30);
    shape(&dock,r);g_array_unref(r);
    for(int i=0;i<6;i++) {
        g_free(paths[i]);
        paths[i]=i<3?g_strdup(i==0?HOME:i==1?"/":"trash:///"):g_build_filename(HOME,titles[i],NULL);
        if(i>2 && !g_file_test(paths[i],G_FILE_TEST_IS_DIR)) g_clear_pointer(&paths[i],g_free);
    }
    desktop=(View){.draw=desk_draw,.click=desk_click,.event=right_click,.selected=-1};
    show(&desktop,"Heritage Desktop","_NET_WM_WINDOW_TYPE_DESKTOP",(Box){m.x+6,m.y+18,88,466});
    XLowerWindow(display,desktop.id);
    refresh_tasks();
    tick(NULL);
    static guint timer;
    if(!timer) timer=g_timeout_add_seconds(2,tick,NULL);
}

void reflow_dock(void) {
    drop(&context); drop(&desktop); drop(&dock);
    start_dock();
}
