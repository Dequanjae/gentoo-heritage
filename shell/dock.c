#include "heritage.h"
#include <math.h>
View dock;
static View desktop,context;
static char *previous,*taskkey[64],*taskid[64],*paths[6];
static int ntasks;
static char battery[20];
static const char *network;
static const char *titles[]={"Home","File System","Trash","Documents","Downloads","Pictures"};
static void circle(cairo_t *c,double x,double radius) {
    cairo_arc(c,x,30,radius,0,2*G_PI);
    cairo_fill(c);
}
static void art(cairo_t *c,Box b,const char *key,const char *fallback,gboolean orb) {
    cairo_save(c);
    cairo_translate(c,b.x,b.y);
    static GHashTable *artwork;
    if(!artwork) artwork=g_hash_table_new_full(g_str_hash,g_str_equal,NULL,g_object_unref);
    GdkPixbuf *pic=g_hash_table_lookup(artwork,key);
    if(!pic) {
        pic=pix(key,fallback,orb?38:33);
        g_hash_table_insert(artwork,(gpointer)key,pic);
    }
    double mid=b.w/2.;
    int height=gdk_pixbuf_get_height(pic);
    if(orb) {
        cairo_translate(c,0,b.h/2.0-30);
        cairo_set_source_rgba(c,0,0,0,.56);
        circle(c,mid,29);
        cairo_set_source_rgba(c,.95,.9,1,.94);
        circle(c,mid,27.6);
        cairo_pattern_t *shine=cairo_pattern_create_radial(mid-8,13,2,mid,30,27);
        const double stops[][3]={{0,.91,1},{.39,.57,.93},{.74,.28,.61},{.93,.18,.39},{1,.69,1}};
        for(int i=0;i<5;i++)
            cairo_pattern_add_color_stop_rgb(shine,stops[i][0],stops[i][1],stops[i][1]*.70,stops[i][2]);
        cairo_set_source(c,shine);
        circle(c,mid,26.7);
        cairo_pattern_destroy(shine);
    }
    double x=round(mid-gdk_pixbuf_get_width(pic)/2.0), y=orb ? round((60-height)/2.0) : 4;
    source_pixbuf(c,pic,x+1,y+2);
    cairo_pattern_t *mask=cairo_pattern_reference(cairo_get_source(c));
    cairo_set_source_rgba(c,0,0,0,.78);
    cairo_mask(c,mask);
    cairo_pattern_destroy(mask);
    source_pixbuf(c,pic,x,y);
    cairo_paint(c);
    if(orb) {
        cairo_translate(c,mid,16);
        cairo_scale(c,21,10);
        cairo_arc(c,0,0,1,0,2*G_PI);
        cairo_set_source_rgba(c,1,1,1,.24);
        cairo_fill(c);
    } else {
        cairo_translate(c,0,2*(y+height)+2);
        cairo_scale(c,1,-1);
        source_pixbuf(c,pic,x,y);
        cairo_pattern_t *fade=cairo_pattern_create_linear(0,y+height,0,y+height-8);
        cairo_pattern_add_color_stop_rgba(fade,0,1,1,1,.42);
        cairo_pattern_add_color_stop_rgba(fade,1,1,1,1,0);
        cairo_mask(c,fade);
        cairo_pattern_destroy(fade);
    }
    cairo_restore(c);
}
static gboolean polling,dirty;
static void task_result(GObject *source,GAsyncResult *result,gpointer data) {
    g_autofree char *text=NULL;
    polling=FALSE;
    if(dirty) refresh_tasks();
    if(!g_subprocess_communicate_utf8_finish(G_SUBPROCESS(source),result,&text,NULL,NULL) ||
       !text || !g_strcmp0(text,previous)) return;
    g_free(previous);
    previous=g_strdup(text);
    for(int i=0;i<ntasks;i++) {g_free(taskkey[i]); g_free(taskid[i]);}
    ntasks=0;
    int slots=MIN(64,(dock.width-650)/43);
    g_auto(GStrv) lines=g_strsplit(text,"\n",-1);
    for(int i=0;lines[i] && slots>0;i++) {
        g_auto(GStrv) fields=g_strsplit_set(lines[i]," \t",-1);
        const char *parts[4];
        int n=0,j=0;
        for(;fields[j] && n<4;j++) if(*fields[j]) parts[n++]=fields[j];
        if(n!=4 || !fields[j] || !strcmp(parts[1],"-1") ||
           !g_ascii_strcasecmp(parts[2],"heritage.heritage")) continue;
        const char *dot=strrchr(parts[2],'.');
        g_autofree char *key=g_ascii_strdown(dot?dot+1:parts[2],-1);
        char *id=g_strdup(parts[0]);
        if(!g_ascii_strcasecmp(key,"heritage-shell")) { g_free(key); key=g_strdup("gear"); }
        if(!strcmp(key,"st-256color") || !strcmp(key,"stterm")) { g_free(key); key=g_strdup("st"); }
        taskkey[ntasks]=g_steal_pointer(&key);
        taskid[ntasks++]=id;
        slots--;
    }
    redraw(&dock);
}
void refresh_tasks(void) {
    dirty=polling;
    if(!polling) {
        g_autoptr(GSubprocess) p=g_subprocess_new(G_SUBPROCESS_FLAGS_STDOUT_PIPE,NULL,"wmctrl","-lx",NULL);
        if(p) {
            polling=TRUE;
            g_subprocess_communicate_utf8_async(p,NULL,NULL,task_result,NULL);
        }
    }
}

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
    Box m=area();
    if(m.w!=dock.width || m.h!=dock.selected) {
        drop(&dock); drop(&desktop);
        g_clear_pointer(&previous,g_free);
        start_dock();
        return G_SOURCE_REMOVE;
    }
    if(current!=minute || g_strcmp0(old,network) || strcmp(lastbat,battery)) redraw(&dock);
    minute=current;
    return G_SOURCE_CONTINUE;
}
static const char *commands[]={"xfe","heritage-terminal","@Help","@settings","@power"};
static void context_click(View *v,int i) { drop(v); perform(commands[i]); }
static void context_draw(View *v,cairo_t *c) {
    const char *labels[]={"Open XFE","Terminal","Ask Larry","System Settings","Power"};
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
static void desk_draw(View *v,cairo_t *c) {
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
    if(v->selected==i && now-last<420000) {run(i==2?"xdg-open":"xfe",paths[i]);last=0;}
    else last=now;
    v->selected=i;
    redraw(v);
}
static void dock_click(View *v,int i) {
    if(!i) perform("@menu");
    else if(i<=6) perform(favorites[i-1].command);
    else if(i==7) perform("nm-connection-editor");
    else if(i==8) perform("pavucontrol");
    else if(i==9) perform("@Show");
    else if(i==10) perform("@settings");
    else if(i>=11 && i<11+npins) open_pin(pin_ids[i-11]);
    else if(i>=16 && i<16+ntasks) run("wmctrl -ia",taskid[i-16]);
}
static void dock_draw(View *v,cairo_t *c) {
    int w=v->width;
    cairo_pattern_t *p=cairo_pattern_create_linear(0,14,0,62);
    stop(p,0,0xffffff,.95);stop(p,.05,0x8f9daa,.55);stop(p,.48,0x485360,.51);
    stop(p,.51,0x070a0e,.67);stop(p,.93,0x273039,.48);stop(p,1,0xffffff,.63);
    cairo_set_source(c,p);cairo_rectangle(c,0,14,w,48);cairo_fill(c);cairo_pattern_destroy(p);
    Box a[6],orb={0,2,61,60};
    add_hit(v,orb,0);
    art(c,orb,"gentoo","start-here",TRUE);
    int right=w-202-(*battery?42:0)-npins*26;
    int appw=MIN(270,MAX(90,right-61));
    grid((Box){61,15,appw,46},a,6,1,0);
    for(int i=0;i<6;i++) {
        add_hit(v,a[i],i+1);
        if(v->hover==i+1) bevel(c,a[i],4,0xffffff,0x72a4cc,0xffffff,.44);
        art(c,a[i],favorites[i].key,favorites[i].fallback,FALSE);
    }
    if(ntasks) {
        Box tasks[64];
        grid((Box){65+appw,17,ntasks*40,42},tasks,ntasks,1,1);
        for(int i=0;i<ntasks;i++) {
            add_hit(v,tasks[i],16+i);
            if(v->hover==16+i) bevel(c,tasks[i],3,0xffffff,0x333333,0xffffff,.5);
            icon(c,tasks[i],taskkey[i],taskkey[i],NULL,25);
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
    g_autoptr(GDateTime) now=g_date_time_new_now_local();
    g_autofree char *time=g_date_time_format(now,"%I:%M %p"),*date=g_date_time_format(now,"%a, %b %d");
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
    cairo_region_t *r=cairo_region_create();
    glass_region(r,0,14,m.w,48,0);glass_region(r,0,2,61,60,30);
    shape(&dock,r);cairo_region_destroy(r);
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
    g_timeout_add_seconds(2,tick,NULL);
}
