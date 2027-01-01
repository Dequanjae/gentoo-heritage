#include "heritage.h"

static char *interval,*quiet,*last,*personal,*bundled;
static guint wallpaper_source;
static Widget *windows[2];

static int seconds(void) {
    g_autofree char *text=NULL;
    if(!g_file_get_contents(interval,&text,NULL,NULL)) return 600;
    gint64 n=g_ascii_strtoll(text,NULL,10);
    return n>0 && n<=99999 ? (int)n : 600;
}
static void collect(GPtrArray *pics,const char *folder) {
    GDir *d=g_dir_open(folder,0,NULL);
    if(!d) return;
    const char *name;
    while((name=g_dir_read_name(d))) {
        const char *ext=strrchr(name,'.');
        if(!ext || name[0]=='.') continue;
        if(!g_ascii_strcasecmp(ext,".webp") || !g_ascii_strcasecmp(ext,".jpg") ||
           !g_ascii_strcasecmp(ext,".jpeg") || !g_ascii_strcasecmp(ext,".png"))
            g_ptr_array_add(pics,g_build_filename(folder,name,NULL));
    }
    g_dir_close(d);
}
static gboolean wallpaper(gpointer data) {
    g_autoptr(GPtrArray) pics=g_ptr_array_new_with_free_func(g_free);
    collect(pics,bundled);
    collect(pics,personal);
    if(pics->len) {
        guint i=g_random_int_range(0,pics->len);
        if(!last) {
            for(guint j=0;j<pics->len;j++)
                if(g_str_has_suffix(pics->pdata[j],"/Geese0.webp")) { i=j; break; }
        }
        if(!g_strcmp0(last,pics->pdata[i])) i=(i+1)%pics->len;
        g_free(last);
        last=g_strdup(pics->pdata[i]);
        g_autoptr(GError) error=NULL;
        g_autoptr(GSubprocess) process=g_subprocess_new(G_SUBPROCESS_FLAGS_NONE,&error,
            "feh","--no-fehbg","--bg-fill",last,NULL);
        if(!process) g_warning("%s",error->message);
    }
    wallpaper_source=g_timeout_add_seconds(seconds(),wallpaper,NULL);
    return G_SOURCE_REMOVE;
}
void start_wallpaper(void) {
    interval=g_build_filename(prefs,"wallpaper-interval",NULL);
    quiet=g_build_filename(prefs,"quiet",NULL);
    personal=g_build_filename(HOME,"Pictures/Wallpapers",NULL);
    bundled=g_build_filename(base,"Wallpaper",NULL);
    wallpaper(NULL);
}
static void set_interval(GtkSpinButton *b,gpointer data) {
    g_autofree char *text=g_strdup_printf("%d",gtk_spin_button_get_value_as_int(b)*60);
    g_autoptr(GError) error=NULL;
    if(!g_file_set_contents(interval,text,-1,&error)) { message(error->message); return; }
    g_source_remove(wallpaper_source);
    wallpaper_source=g_timeout_add_seconds(seconds(),wallpaper,NULL);
}
static void silence(GtkToggleButton *b,gpointer data) {
    if(gtk_toggle_button_get_active(b)) {
        if(!g_file_set_contents(quiet,"",0,NULL)) message("Could not save quiet mode");
    } else if(g_remove(quiet)) message("Could not disable quiet mode");
}
static void power_done(GObject *source,GAsyncResult *res,gpointer data) {
    g_autoptr(GError) error=NULL;
    g_autoptr(GVariant) reply=g_dbus_connection_call_finish(G_DBUS_CONNECTION(source),res,&error);
    if(!reply) message(error->message);
}
static void choose(GtkButton *b,gpointer data) {
    const char *cmd=data;
    if(!strcmp(cmd,"wallpapers")) {
        run("xfe",g_file_test(personal,G_FILE_TEST_IS_DIR)?personal:
            g_file_test(bundled,G_FILE_TEST_IS_DIR)?bundled:HOME);
        return;
    }
    if(*cmd!='!') { perform(GTK_WIDGET(b),data); return; }
    Widget *d=gtk_message_dialog_new(GTK_WINDOW(windows[1]),GTK_DIALOG_MODAL,GTK_MESSAGE_QUESTION,
        GTK_BUTTONS_OK_CANCEL,"%s? Save your work first.",gtk_button_get_label(b));
    int result=gtk_dialog_run(GTK_DIALOG(d));
    gtk_widget_destroy(d);
    if(result!=GTK_RESPONSE_OK) return;
    if(!strcmp(cmd,"!Logout")) { run("xdotool key --clearmodifiers super+shift+e",NULL); return; }
    g_autoptr(GError) error=NULL;
    g_autoptr(GDBusConnection) bus=g_bus_get_sync(G_BUS_TYPE_SYSTEM,NULL,&error);
    if(!bus) { message(error->message); return; }
    g_dbus_connection_call(bus,"org.freedesktop.login1","/org/freedesktop/login1",
        "org.freedesktop.login1.Manager",cmd+1,g_variant_new("(b)",TRUE),NULL,
        G_DBUS_CALL_FLAGS_ALLOW_INTERACTIVE_AUTHORIZATION,45000,NULL,power_done,NULL);
}
typedef struct {
    const char *title,*icon,*fallback,*description,*action,*command;
} Category;

static const Category categories[]={
    {"Overview","gear","preferences-system","Adjust your computer",NULL,NULL},
    {"Appearance","gear","preferences-desktop-theme","Glass, wallpaper and desktop effects","Open wallpapers","wallpapers"},
    {"Display","monitor","video-display","Screen resolution and brightness","Open display settings","arandr"},
    {"Network","globe","network-wired","Wi-Fi and wired connections","Edit connections","nm-connection-editor"},
    {"Sound","speaker","audio-volume-high","Volume and output device","Open volume control","pavucontrol"},
    {"Notifications & Larry","larry","dialog-information","Desktop notifications and helpful hints","View notifications","@Show"},
    {"System & Power","drive","system-shutdown","Session information and power preferences","Power options","@power"}
};
static Widget *nav[G_N_ELEMENTS(categories)],*content,*crumb,*back;

static void control(Widget *box,const char *title,const char *cmd) {
    Widget *b=gtk_button_new_with_label(title);
    gtk_widget_set_halign(b,GTK_ALIGN_START);
    ON(b,"clicked",choose,(gpointer)cmd);
    PACK(box,b,FALSE,2);
}
static void navigate(Widget *sender,gpointer index);
static void overview(void) {
    Widget *grid=gtk_grid_new();
    gtk_grid_set_column_homogeneous(GTK_GRID(grid),TRUE);
    gtk_grid_set_column_spacing(GTK_GRID(grid),14);
    for(unsigned i=1;i<G_N_ELEMENTS(categories);i++) {
        const Category *c=&categories[i];
        Widget *row=H(12),*desc=V(10);
        PACK(row,image(c->icon,c->fallback,40),FALSE,0);
        PACK(desc,named(label(c->title),"category"),FALSE,0);
        Widget *hint=named(label(c->description),"description");
        gtk_label_set_line_wrap(GTK_LABEL(hint),TRUE);
        gtk_label_set_max_width_chars(GTK_LABEL(hint),23);
        PACK(desc,hint,FALSE,0);
        gtk_widget_set_valign(desc,GTK_ALIGN_CENTER);
        PACK(row,desc,TRUE,0);
        Widget *b=named(button(row,NULL,G_CALLBACK(navigate),GUINT_TO_POINTER(i)),"category-link");
        gtk_grid_attach(GTK_GRID(grid),b,(i-1)%2,(i-1)/2,1,1);
    }
    PACK(content,grid,FALSE,0);
}
static void navigate(Widget *sender,gpointer index) {
    unsigned id=GPOINTER_TO_UINT(index);
    const Category *c=&categories[id];
    for(unsigned i=0;i<G_N_ELEMENTS(nav);i++)
        named(nav[i],i==id?"selected-page":"page");
    gtk_widget_set_sensitive(back,id!=0);
    g_autofree char *path=g_strconcat("System Settings   ›   ",c->title,NULL);
    g_autofree char *title=g_strconcat("Gentoo System Settings — ",c->title,NULL);
    gtk_window_set_title(GTK_WINDOW(windows[0]),id?title:"Gentoo System Settings");
    gtk_label_set_text(GTK_LABEL(crumb),path);
    clear_box(content);
    PACK(content,named(label(id?c->title:c->description),"page-title"),FALSE,0);
    if(!id) overview();
    else {
        PACK(content,named(label(c->description),"description"),FALSE,4);
        control(content,c->action,c->command);
    }
    if(id==1) {
        if(resolve("lxappearance")) control(content,"Themes and fonts","lxappearance");
        Widget *line=H(10),*spin=gtk_spin_button_new_with_range(1,120,1);
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(spin),seconds()/60.0);
        ON(spin,"value-changed",set_interval,NULL);
        ADD(line,label("Change wallpaper every (minutes)"));
        ADD(line,spin);
        PACK(content,line,FALSE,4);
    } else if(id==5) {
        Widget *toggle=gtk_check_button_new_with_label("Silence Larry pop-ups");
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(toggle),g_file_test(quiet,G_FILE_TEST_EXISTS));
        ON(toggle,"toggled",silence,NULL);
        PACK(content,toggle,FALSE,4);
        control(content,"Ask Larry","@Help");
    } else if(id==6) {
        g_autofree char *info=g_strdup_printf("%s on %s   •   SXWM / X11",g_get_user_name(),g_get_host_name());
        PACK(content,label(info),FALSE,6);
    }
    gtk_widget_show_all(content);
}
static void settings(Widget *w) {
    named(w,"control-center");
    GdkRectangle m=area();
    gtk_window_set_default_size(GTK_WINDOW(w),MIN(m.width-36,724),MIN(m.height-128,548));
    Widget *box=V(0),*bar=named(H(8),"address"),*body=H(0);
    ADD(w,box);
    back=button(label("‹"),"Back to overview",G_CALLBACK(navigate),NULL);
    crumb=named(label(""),"breadcrumb");
    PACK(bar,back,FALSE,0);
    PACK(bar,crumb,TRUE,0);
    PACK(box,bar,FALSE,0);
    PACK(box,body,TRUE,0);
    Widget *sidebar=named(V(1),"sidebar");
    gtk_widget_set_size_request(sidebar,190,-1);
    PACK(sidebar,named(label("Control centre"),"side-title"),FALSE,0);
    for(unsigned i=0;i<G_N_ELEMENTS(categories);i++) {
        const Category *c=&categories[i];
        Widget *row=H(8);
        PACK(row,image(c->icon,c->fallback,17),FALSE,0);
        PACK(row,label(c->title),TRUE,0);
        nav[i]=button(row,NULL,G_CALLBACK(navigate),GUINT_TO_POINTER(i));
        PACK(sidebar,nav[i],FALSE,0);
    }
    PACK(body,sidebar,FALSE,0);
    content=named(V(7),"content");
    PACK(body,content,TRUE,0);
    PACK(box,named(label("Gentoo Heritage"),"statusbar"),FALSE,0);
    navigate(NULL,NULL);
}
// Let SXWM finish framing the window before reserving room beside the launcher.
static gboolean position_center(gpointer data) {
    if(windows[0]!=data) return G_SOURCE_REMOVE;
    int width,height;
    GdkRectangle m=area();
    gtk_window_get_size(GTK_WINDOW(data),&width,&height);
    if(m.width>=width+534 && m.height>=height+140)
        gtk_window_move(GTK_WINDOW(data),m.x+m.width-width-52,m.y+(m.height-height)/2-10);
    return G_SOURCE_REMOVE;
}
void show_settings(gboolean power) {
    static const char *actions[][3]={
        {"Lock","system-lock-screen","i3lock -c 101010"},{"Suspend","system-suspend","!Suspend"},
        {"Restart","system-reboot","!Reboot"},{"Shut down","system-shutdown","!PowerOff"},
        {"Log out","system-log-out","!Logout"}};
    if(windows[power]) { gtk_window_present(GTK_WINDOW(windows[power])); return; }
    Widget *w=windows[power]=gtk_window_new(GTK_WINDOW_TOPLEVEL);
    ON(w,"destroy",gtk_widget_destroyed,&windows[power]);
    gtk_window_set_title(GTK_WINDOW(w),power?"Gentoo Heritage — Power":"Gentoo System Settings");
    if(!power) {
        settings(w);
        gtk_widget_show_all(w);
        g_timeout_add_full(G_PRIORITY_DEFAULT,100,position_center,g_object_ref(w),g_object_unref);
        return;
    }
    gtk_container_set_border_width(GTK_CONTAINER(w),14);
    gtk_window_set_default_size(GTK_WINDOW(w),430,270);
    Widget *box=V(9),*title=label(""),*grid=gtk_grid_new();
    ADD(w,box);
    gtk_label_set_markup(GTK_LABEL(title),"<b>Power options</b>");
    ADD(box,title);
    gtk_grid_set_column_spacing(GTK_GRID(grid),8);
    gtk_grid_set_row_spacing(GTK_GRID(grid),8);
    gtk_grid_set_column_homogeneous(GTK_GRID(grid),TRUE);
    ADD(box,grid);
    for(unsigned i=0;i<G_N_ELEMENTS(actions);i++) {
        Widget *b=gtk_button_new_with_label(actions[i][0]);
        gtk_button_set_image(GTK_BUTTON(b),gtk_image_new_from_icon_name(actions[i][1],GTK_ICON_SIZE_LARGE_TOOLBAR));
        gtk_button_set_always_show_image(GTK_BUTTON(b),TRUE);
        gtk_widget_set_size_request(b,183,46);
        ON(b,"clicked",choose,(gpointer)actions[i][2]);
        gtk_grid_attach(GTK_GRID(grid),b,i%2,i/2,1,1);
    }
    gtk_widget_show_all(w);
}
