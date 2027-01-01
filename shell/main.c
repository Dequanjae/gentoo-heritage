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
    if(!p && fallback && !strchr(fallback,'/')) {
        const char *themes[]={"hicolor","Adwaita"};
        const char *dirs[]={"apps","status","devices","actions","places","mimetypes"};
        const char *sizes[]={"32x32","48x48","24x24","scalable"};
        for(unsigned i=0;!p && i<G_N_ELEMENTS(themes);i++)
        for(unsigned j=0;!p && j<G_N_ELEMENTS(sizes);j++)
        for(unsigned k=0;!p && k<G_N_ELEMENTS(dirs);k++) {
            g_autofree char *path=g_strdup_printf("/usr/share/icons/%s/%s/%s/%s.%s",
                themes[i],sizes[j],dirs[k],fallback,j==3?"svg":"png");
            if(g_file_test(path,G_FILE_TEST_IS_REGULAR))
                p=gdk_pixbuf_new_from_file_at_scale(path,size,size,TRUE,NULL);
        }
    }
    if(!p) {
        p=gdk_pixbuf_new(GDK_COLORSPACE_RGB,TRUE,8,size,size);
        gdk_pixbuf_fill(p,0x8a9accff);
    }
    return p;
}
void message(const char *text) {
    g_printerr("%s\n",text);
    g_autoptr(GDBusConnection) bus=g_bus_get_sync(G_BUS_TYPE_SESSION,NULL,NULL);
    if(bus) g_dbus_connection_call(bus,"org.freedesktop.Notifications","/org/freedesktop/Notifications",
        "org.freedesktop.Notifications","Notify",
        g_variant_new("(susssasa{sv}i)","Heritage",0u,"dialog-information","Gentoo Heritage",text,NULL,NULL,6000),
        NULL,0,1500,NULL,NULL,NULL);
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
void perform(const char *cmd) {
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
int main(int argc,char **argv) {
    if(argc==2 && !strcmp(argv[1],"--check")) return 0;
    if(argc>=2 && !strcmp(argv[1],"browser")) {
        gboolean check=argc==3 && !strcmp(argv[2],"--check");
        if(browser(check)) return 0;
        if(!check) {
            message("No browser found. Choose a default or install a browser.");
            g_autoptr(GDBusConnection) bus=g_bus_get_sync(G_BUS_TYPE_SESSION,NULL,NULL);
            if(bus) g_dbus_connection_flush_sync(bus,NULL,NULL);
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
    init_display();
    base=g_build_filename(HOME,".local/share/heritage",NULL);
    prefs=g_build_filename(HOME,".config/heritage",NULL);
    g_mkdir_with_parents(prefs,0700);
    start_dock();
    start_inbox();
    start_wallpaper();
    g_main_loop_run(g_main_loop_new(NULL,FALSE));
    return 0;
}
