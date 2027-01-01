#include "heritage.h"
#include <math.h>

char *base, *prefs;
const App favorites[] = {
    {"XFE File Manager","xfe","system-file-manager","xfe"},
    {"Browser","chromium","chromium","heritage-browser"},
    {"GIMP Image Editor","gimp","gimp","gimp"},
    {"st Terminal","st","utilities-terminal","heritage-terminal"},
    {"Ark Archive Manager","ark","ark","ark"},
    {"Steam","steam","steam","steam"},
    {"X File Image (xfi)","xfi","image-x-generic","xfi"},
    {"X File Write (xfw)","xfw","accessories-text-editor","xfw"},
    {"X File Package (xfp)","xfp","package-x-generic","xfp"}
};

Widget *named(Widget *w,const char *id) {
    gtk_widget_set_name(w,id);
    return w;
}
Widget *label(const char *text) {
    Widget *w=gtk_label_new(text);
    gtk_label_set_xalign(GTK_LABEL(w),0);
    return w;
}
Widget *button(Widget *child,const char *title,GCallback cb,gpointer data) {
    Widget *b=gtk_button_new();
    ADD(b,child);
    if(title) gtk_widget_set_tooltip_text(b,title);
    if(cb) g_signal_connect(b,"clicked",cb,data);
    return b;
}
static void destroy_child(Widget *child,gpointer data) { gtk_widget_destroy(child); }
void clear_box(Widget *w) {
    gtk_container_foreach(GTK_CONTAINER(w),destroy_child,NULL);
}
GdkRectangle area(void) {
    GdkDisplay *d=gdk_display_get_default();
    GdkMonitor *m=gdk_display_get_primary_monitor(d);
    GdkRectangle r;
    gdk_monitor_get_geometry(m ? m : gdk_display_get_monitor(d,0),&r);
    return r;
}
// Add a rounded panel to the X11 shape, avoiding a blurred transparent rectangle.
void glass_region(cairo_region_t *shape,int x,int y,int width,int height,int radius) {
    if(width<1 || height<1) return;
    radius=MIN(radius,MIN(width,height)/2);
    cairo_rectangle_int_t center={x,y+radius,width,height-2*radius};
    if(center.height>0) cairo_region_union_rectangle(shape,&center);
    for(int row=0;row<radius;row++) {
        double dy=radius-row-.5;
        int inset=(int)floor(radius-sqrt(radius*radius-dy*dy));
        cairo_rectangle_int_t span={x+inset,y+row,width-2*inset,1};
        cairo_region_union_rectangle(shape,&span);
        span.y=y+height-1-row;
        cairo_region_union_rectangle(shape,&span);
    }
}
Widget *glass(const char *name,GtkWindowType type) {
    Widget *w=named(gtk_window_new(type),name);
    GtkWindow *win=GTK_WINDOW(w);
    GdkVisual *vis=gdk_screen_get_rgba_visual(gtk_widget_get_screen(w));
    if(vis) gtk_widget_set_visual(w,vis);
    gtk_window_set_wmclass(win,"heritage","Heritage");
    gtk_window_set_decorated(win,FALSE);
    gtk_window_set_keep_above(win,TRUE);
    gtk_window_set_skip_taskbar_hint(win,TRUE);
    gtk_window_set_resizable(win,FALSE);
    return w;
}
GdkPixbuf *pix(const char *key,const char *fallback,int size) {
    GdkPixbuf *p=NULL;
    if(key && !strchr(key,'/')) {
        g_autofree char *file=g_strdup_printf("%s/icons/%s.png",base,key);
        p=gdk_pixbuf_new_from_file_at_scale(file,size,size,TRUE,NULL);
    }
    if(!p && key && !strchr(key,'/')) {
        g_autofree char *file=g_strdup_printf("%s/icons/%s.svg",base,key);
        p=gdk_pixbuf_new_from_file_at_scale(file,size,size,TRUE,NULL);
    }
    const char *icons[]={fallback,"application-x-executable","image-missing"};
    for(unsigned i=0;!p && i<G_N_ELEMENTS(icons);i++)
        if(icons[i]) p=gtk_icon_theme_load_icon(gtk_icon_theme_get_default(),icons[i],size,GTK_ICON_LOOKUP_FORCE_SIZE,NULL);
    if(!p) {
        p=gdk_pixbuf_new(GDK_COLORSPACE_RGB,TRUE,8,size,size);
        gdk_pixbuf_fill(p,0x8a9accff);
    }
    return p;
}
Widget *image(const char *key,const char *fallback,int size) {
    g_autoptr(GdkPixbuf) p=pix(key,fallback,size);
    return gtk_image_new_from_pixbuf(p);
}
void message(const char *text) {
    if(!gdk_display_get_default()) { g_printerr("%s\n",text); return; }
    Widget *d=gtk_message_dialog_new(NULL,0,GTK_MESSAGE_ERROR,GTK_BUTTONS_CLOSE,"%s",text);
    g_signal_connect_swapped(d,"response",G_CALLBACK(gtk_widget_destroy),d);
    gtk_widget_show(d);
}
static gboolean available(const char *name) {
    g_autofree char *path=g_find_program_in_path(name);
    return path!=NULL;
}
const char *resolve(const char *name) {
    static const char *choices[][4]={
        {"xfi","xfimage"}, {"xfw","xfwrite"}, {"arandr","lxrandr"},
        {"pavucontrol","pavucontrol-qt","alsamixergui"},
        {"nm-connection-editor","connman-gtk"}
    };
    if(available(name)) return name;
    for(unsigned i=0;i<G_N_ELEMENTS(choices);i++)
        if(!strcmp(name,choices[i][0]))
            for(int j=1;choices[i][j];j++)
                if(available(choices[i][j])) return choices[i][j];
    return NULL;
}
// Commands are internal constants. File paths are always passed as a separate argument.
gboolean run(const char *cmd,const char *arg) {
    g_autoptr(GError) error=NULL;
    g_auto(GStrv) argv=NULL;
    if(!g_shell_parse_argv(cmd,NULL,&argv,&error)) {
        menu_error(error->message);
        return FALSE;
    }
    const char *exe=resolve(argv[0]);
    if(exe && exe!=argv[0]) {
        g_free(argv[0]);
        argv[0]=g_strdup(exe);
    }
    if(arg) {
        unsigned n=g_strv_length(argv);
        argv=g_renew(char *,argv,n+2);
        argv[n]=g_strdup(arg);
        argv[n+1]=NULL;
    }
    if(!g_spawn_async(NULL,argv,NULL,G_SPAWN_SEARCH_PATH,NULL,NULL,NULL,&error)) {
        menu_error(error->message);
        return FALSE;
    }
    dismiss_menu();
    return TRUE;
}
void perform(Widget *w,gpointer data) {
    const char *cmd=data;
    if(*cmd!='@') { run(cmd,NULL); return; }
    if(!strcmp(cmd,"@menu")) { show_menu(); return; }
    dismiss_menu();
    if(!strcmp(cmd,"@settings") || !strcmp(cmd,"@power")) show_settings(!strcmp(cmd,"@power"));
    else larry(cmd+1);
}
gboolean browser(gboolean check) {
    g_autoptr(GAppInfo) app=g_app_info_get_default_for_uri_scheme("https");
    if(app) {
        const char *exe=g_app_info_get_executable(app);
        g_autofree char *name=exe ? g_path_get_basename(exe) : NULL;
        if(name && strcmp(name,"heritage-browser") && strcmp(name,"xdg-open") &&
           strcmp(name,"heritage-shell") && available(exe) &&
           (check || g_app_info_launch(app,NULL,NULL,NULL))) return TRUE;
    }
    const char *list[]={"firefox","firefox-bin","google-chrome-stable","google-chrome",
        "vivaldi-stable","vivaldi","chromium","chromium-browser",NULL};
    for(int i=0;list[i];i++) if(available(list[i])) return check || run(list[i],NULL);
    int status;
    if(available("flatpak") && g_spawn_command_line_sync("flatpak info org.chromium.Chromium",
       NULL,NULL,&status,NULL) && status==0) return check || run("flatpak run org.chromium.Chromium",NULL);
    return FALSE;
}
static void css(const char *file,int priority) {
    g_autofree char *path=g_build_filename(base,"shell",file,NULL);
    g_autoptr(GtkCssProvider) provider=gtk_css_provider_new();
    g_autoptr(GError) error=NULL;
    if(!gtk_css_provider_load_from_path(provider,path,&error)) g_warning("%s",error->message);
    gtk_style_context_add_provider_for_screen(gdk_screen_get_default(),GTK_STYLE_PROVIDER(provider),priority);
}
int main(int argc,char **argv) {
    if(argc==2 && !strcmp(argv[1],"--check")) return 0;
    if(argc>=2 && !strcmp(argv[1],"browser")) {
        gboolean check=argc==3 && !strcmp(argv[2],"--check");
        if(browser(check)) return 0;
        if(!check && gtk_init_check(&argc,&argv)) {
            Widget *d=gtk_message_dialog_new(NULL,0,GTK_MESSAGE_INFO,GTK_BUTTONS_CLOSE,"No browser found. Choose a default or install a browser.");
            gtk_dialog_run(GTK_DIALOG(d));
        }
        return 1;
    }
    if(argc==2) {
        const char *methods[]={"Menu","Settings","Power","Show","Help",NULL};
        for(int i=0;methods[i];i++) if(!g_ascii_strcasecmp(argv[1],methods[i])) {
            g_autoptr(GError) error=NULL;
            g_autoptr(GDBusConnection) bus=g_bus_get_sync(G_BUS_TYPE_SESSION,NULL,&error);
            g_autoptr(GVariant) reply=bus ? g_dbus_connection_call_sync(bus,"org.gentoo.Heritage",
                "/org/gentoo/Heritage","org.gentoo.Heritage",methods[i],NULL,NULL,0,3000,NULL,&error) : NULL;
            if(error) g_printerr("%s\n",error->message);
            return reply ? 0 : 1;
        }
        return 64;
    }
    gtk_init(&argc,&argv);
    base=g_build_filename(HOME,".local/share/heritage",NULL);
    prefs=g_build_filename(HOME,".config/heritage",NULL);
    g_mkdir_with_parents(prefs,0700);
    css("dock.css",700);
    css("menu.css",600);
    css("settings.css",650);
    start_dock();
    start_inbox();
    start_wallpaper();
    gtk_main();
    return 0;
}
