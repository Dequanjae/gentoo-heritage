#include "heritage.h"
#include <math.h>
#include <gdk/gdkx.h>
#include <X11/Xatom.h>

Widget *dock,*badge,*pins;
static Widget *tasks,*clock_text,*battery,*network,*desktop;
static char *previous;

static void circle(cairo_t *c,double x,double radius) {
    cairo_arc(c,x,30,radius,0,2*G_PI);
    cairo_fill(c);
}
static gboolean draw(Widget *w,cairo_t *c,gpointer data) {
    GdkPixbuf *pic=data;
    gboolean orb=gtk_widget_get_allocated_width(w)>50;
    double mid=gtk_widget_get_allocated_width(w)/2.0;
    int height=gdk_pixbuf_get_height(pic);
    if(orb) {
        cairo_translate(c,0,gtk_widget_get_allocated_height(w)/2.0-30);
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
    gdk_cairo_set_source_pixbuf(c,pic,x+1,y+2);
    cairo_pattern_t *mask=cairo_pattern_reference(cairo_get_source(c));
    cairo_set_source_rgba(c,0,0,0,.78);
    cairo_mask(c,mask);
    cairo_pattern_destroy(mask);
    gdk_cairo_set_source_pixbuf(c,pic,x,y);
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
        gdk_cairo_set_source_pixbuf(c,pic,x,y);
        cairo_pattern_t *fade=cairo_pattern_create_linear(0,y+height,0,y+height-8);
        cairo_pattern_add_color_stop_rgba(fade,0,1,1,1,.42);
        cairo_pattern_add_color_stop_rgba(fade,1,1,1,1,0);
        cairo_mask(c,fade);
        cairo_pattern_destroy(fade);
    }
    return TRUE;
}
static Widget *art(const char *key,const char *fallback,gboolean orb) {
    Widget *w=gtk_drawing_area_new();
    gtk_widget_set_size_request(w,orb?61:37,orb?60:46);
    GdkPixbuf *p=pix(key,fallback,orb?38:33);
    g_object_set_data_full(G_OBJECT(w),"art",p,g_object_unref);
    ON(w,"draw",draw,p);
    return w;
}
static void close_context(Widget *w,gpointer data) { gtk_widget_destroy(w); }
static gboolean context(Widget *w,GdkEventButton *event,gpointer data) {
    if(event->button!=3) return FALSE;
    const char *items[][2]={{"Open XFE","xfe"},{"Terminal","heritage-terminal"},
        {"Ask Larry","@Help"},{"System Settings","@settings"},{"Power","@power"}};
    Widget *menu=gtk_menu_new();
    for(unsigned i=0;i<G_N_ELEMENTS(items);i++) {
        Widget *item=gtk_menu_item_new_with_label(items[i][0]);
        ON(item,"activate",perform,(gpointer)items[i][1]);
        gtk_menu_shell_append(GTK_MENU_SHELL(menu),item);
    }
    ON(menu,"selection-done",close_context,NULL);
    gtk_widget_show_all(menu);
    gtk_menu_popup_at_pointer(GTK_MENU(menu),(GdkEvent *)event);
    return TRUE;
}
static gboolean activate(Widget *w,GdkEventButton *e,gpointer path) {
    if(e->button!=1) return context(w,e,NULL);
    g_autoptr(GList) children=gtk_container_get_children(GTK_CONTAINER(gtk_widget_get_parent(w)));
    for(GList *i=children;i;i=i->next) gtk_toggle_button_set_active(i->data,i->data==w);
    if(e->type==GDK_2BUTTON_PRESS) {
        if(!strcmp(path,"trash:///")) run("xdg-open",path);
        else run("xfe",path);
    }
    return TRUE;
}
static void shortcuts(GdkScreen *s,gpointer data) {
    if(desktop) gtk_widget_destroy(desktop);
    desktop=NULL;
    GdkScreen *screen=gdk_screen_get_default();
    if(!gdk_screen_is_composited(screen) || !gdk_screen_get_rgba_visual(screen)) return;
    desktop=named(gtk_window_new(GTK_WINDOW_POPUP),"desktop-icons");
    gtk_window_set_type_hint(GTK_WINDOW(desktop),GDK_WINDOW_TYPE_HINT_DESKTOP);
    gtk_widget_set_visual(desktop,gdk_screen_get_rgba_visual(screen));
    gtk_window_set_accept_focus(GTK_WINDOW(desktop),FALSE);
    gtk_window_set_keep_below(GTK_WINDOW(desktop),TRUE);
    Widget *column=V(19);
    ADD(desktop,column);
    const char *titles[]={"Home","File System","Trash","Documents","Downloads","Pictures"};
    for(int i=0;i<6;i++) {
        g_autofree char *path=i==0 ? g_strdup(HOME) : i==1 ? g_strdup("/") : i==2 ? g_strdup("trash:///") : g_build_filename(HOME,titles[i],NULL);
        if(i!=2 && !g_file_test(path,G_FILE_TEST_IS_DIR)) continue;
        Widget *b=gtk_toggle_button_new(),*inner=V(2);
        ADD(inner,image(i==0?"home":i==1?"root":i==2?"trash":titles[i],i?"folder":"user-home",36));
        ADD(inner,gtk_label_new(titles[i]));
        ADD(b,inner);
        ON(b,"button-press-event",activate,path);
        g_object_set_data_full(G_OBJECT(b),"path",g_steal_pointer(&path),g_free);
        ADD(column,b);
    }
    GdkRectangle m=area();
    gtk_window_move(GTK_WINDOW(desktop),m.x+12,m.y+18);
    gtk_widget_show_all(desktop);
    gdk_window_lower(gtk_widget_get_window(desktop));
}
static void place(GdkScreen *s,gpointer data) {
    GdkRectangle m=area();
    gtk_widget_set_size_request(dock,m.width,62);
    gtk_window_move(GTK_WINDOW(dock),m.x,m.y+m.height-62);
    gtk_widget_realize(dock);
    Display *d=GDK_DISPLAY_XDISPLAY(gdk_display_get_default());
    Window id=GDK_WINDOW_XID(gtk_widget_get_window(dock));
    long values[]={0,0,0,gdk_screen_get_height(gdk_screen_get_default())-m.y-m.height+52,0,0,0,0,0,0,m.x,m.x+m.width-1};
    XChangeProperty(d,id,XInternAtom(d,"_NET_WM_STRUT_PARTIAL",False),XA_CARDINAL,32,PropModeReplace,(unsigned char *)values,12);
    XChangeProperty(d,id,XInternAtom(d,"_NET_WM_STRUT",False),XA_CARDINAL,32,PropModeReplace,(unsigned char *)values,4);
    g_clear_pointer(&previous,g_free);
    shortcuts(NULL,NULL);
}
static void focus_task(Widget *w,gpointer id) { run("wmctrl -ia",id); }
static gboolean polling;
static void task_result(GObject *source,GAsyncResult *result,gpointer data) {
    g_autofree char *text=NULL;
    polling=FALSE;
    if(!g_subprocess_communicate_utf8_finish(G_SUBPROCESS(source),result,&text,NULL,NULL) ||
       !text || !g_strcmp0(text,previous)) return;
    g_free(previous);
    previous=g_strdup(text);
    clear_box(tasks);
    int slots=(area().width-650)/43;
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
        g_autofree char *title=g_strjoinv(" ",fields+j);
        char *id=g_strdup(parts[0]);
        if(!g_ascii_strcasecmp(key,"heritage-shell")) { g_free(key); key=g_strdup("gear"); }
        if(!strcmp(key,"st-256color") || !strcmp(key,"stterm")) { g_free(key); key=g_strdup("st"); }
        Widget *b=button(image(key,key,24),title,G_CALLBACK(focus_task),id);
        g_object_set_data_full(G_OBJECT(b),"id",id,g_free);
        ADD(tasks,b);
        slots--;
    }
    gtk_widget_show_all(tasks);
}
static gboolean tick(gpointer data) {
    g_autoptr(GDateTime) now=g_date_time_new_now_local();
    g_autofree char *stamp=g_date_time_format(now,"<b>%I:%M %p</b>\n<small>%a, %b %d</small>");
    gtk_label_set_markup(GTK_LABEL(clock_text),stamp);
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
    g_autoptr(GdkPixbuf) net=pix(!strcmp(icon,"network-wired")?"monitor":!strcmp(icon,"network-wireless")?"signal":NULL,icon,22);
    gtk_image_set_from_pixbuf(GTK_IMAGE(network),net);
    dir=g_dir_open("/sys/class/power_supply",0,NULL);
    gtk_label_set_text(GTK_LABEL(battery),"");
    while(dir && (name=g_dir_read_name(dir))) {
        if(!g_str_has_prefix(name,"BAT")) continue;
        g_autofree char *file=g_build_filename("/sys/class/power_supply",name,"capacity",NULL),*value=NULL;
        if(!g_file_get_contents(file,&value,NULL,NULL)) continue;
        g_autofree char *percent=g_strconcat(g_strstrip(value),"%",NULL);
        gtk_label_set_text(GTK_LABEL(battery),percent);
        break;
    }
    if(dir) g_dir_close(dir);
    if(!polling) {
        g_autoptr(GSubprocess) p=g_subprocess_new(G_SUBPROCESS_FLAGS_STDOUT_PIPE,NULL,"wmctrl","-lx",NULL);
        if(p) {
            polling=TRUE;
            g_subprocess_communicate_utf8_async(p,NULL,NULL,task_result,NULL);
        }
    }
    return G_SOURCE_CONTINUE;
}
static void stop(Widget *w,gpointer data) { gtk_main_quit(); }
static void clip_dock(Widget *w,GtkAllocation *a,gpointer orb) {
    int x,y;
    if(!gtk_widget_get_realized(w) || !gtk_widget_translate_coordinates(orb,w,0,0,&x,&y)) return;
    cairo_region_t *shape=cairo_region_create();
    glass_region(shape,0,14,a->width,a->height-14,0);
    glass_region(shape,x,y,gtk_widget_get_allocated_width(orb),gtk_widget_get_allocated_height(orb),30);
    gtk_widget_shape_combine_region(w,shape);
    cairo_region_destroy(shape);
}
void start_dock(void) {
    dock=glass("dock",GTK_WINDOW_TOPLEVEL);
    gtk_window_set_type_hint(GTK_WINDOW(dock),GDK_WINDOW_TYPE_HINT_DOCK);
    gtk_window_set_accept_focus(GTK_WINDOW(dock),FALSE);
    gtk_window_stick(GTK_WINDOW(dock));
    Widget *overlay=gtk_overlay_new(),*slab=named(H(0),"slab");
    ADD(dock,overlay);
    gtk_widget_set_margin_top(slab,14);
    ADD(overlay,slab);
    Widget *orb=named(button(art("gentoo","start-here",TRUE),"Gentoo Heritage",G_CALLBACK(perform),"@menu"),"orb");
    gtk_widget_set_halign(orb,GTK_ALIGN_START);
    gtk_widget_set_valign(orb,GTK_ALIGN_END);
    gtk_overlay_add_overlay(GTK_OVERLAY(overlay),orb);
    PACK(slab,label(" "),FALSE,28);
    for(int i=0;i<6;i++) {
        const App *a=&favorites[i];
        PACK(slab,button(art(a->key,a->fallback,FALSE),i==3?"st":a->title,G_CALLBACK(perform),(gpointer)a->command),FALSE,0);
    }
    tasks=H(2);
    PACK(slab,tasks,TRUE,6);
    pins=H(0);
    PACK(slab,pins,FALSE,0);
    network=gtk_image_new();
    PACK(slab,button(network,"Network",G_CALLBACK(perform),"nm-connection-editor"),FALSE,0);
    PACK(slab,button(image("speaker","audio-volume-high",22),"Sound",G_CALLBACK(perform),"pavucontrol"),FALSE,0);
    battery=label("");
    PACK(slab,battery,FALSE,2);
    Widget *face=gtk_overlay_new();
    ADD(face,image("larry-face","dialog-information",36));
    badge=named(label(""),"counter");
    gtk_widget_set_halign(badge,GTK_ALIGN_END);
    gtk_widget_set_valign(badge,GTK_ALIGN_START);
    gtk_overlay_add_overlay(GTK_OVERLAY(face),badge);
    PACK(slab,button(face,"Larry notifications",G_CALLBACK(perform),"@Show"),FALSE,3);
    clock_text=named(gtk_label_new(NULL),"clock");
    gtk_label_set_justify(GTK_LABEL(clock_text),GTK_JUSTIFY_CENTER);
    PACK(slab,button(clock_text,"System settings",G_CALLBACK(perform),"@settings"),FALSE,0);
    gtk_widget_add_events(dock,GDK_BUTTON_PRESS_MASK);
    ON(dock,"button-press-event",context,NULL);
    ON(dock,"destroy",stop,NULL);
    ON(gdk_screen_get_default(),"monitors-changed",place,NULL);
    ON(gdk_screen_get_default(),"composited-changed",shortcuts,NULL);
    g_signal_connect_after(dock,"size-allocate",G_CALLBACK(clip_dock),orb);
    place(NULL,NULL);
    gtk_widget_show_all(dock);
    gtk_widget_hide(badge);
    tick(NULL);
    g_timeout_add_seconds(2,tick,NULL);
}
