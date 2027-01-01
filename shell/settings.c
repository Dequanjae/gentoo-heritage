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
void show_settings(gboolean power) {
    static const char *options[][3]={
        {"Wallpapers","preferences-desktop-wallpaper","wallpapers"},
        {"Display","video-display","arandr"},{"Network","network-wired","nm-connection-editor"},
        {"Sound","audio-volume-high","pavucontrol"},{"Notifications","dialog-information","@Show"},
        {"Power","system-shutdown","@power"},{"Appearance","preferences-desktop-theme","lxappearance"}};
    static const char *actions[][3]={
        {"Lock","system-lock-screen","i3lock -c 101010"},{"Suspend","system-suspend","!Suspend"},
        {"Restart","system-reboot","!Reboot"},{"Shut down","system-shutdown","!PowerOff"},
        {"Log out","system-log-out","!Logout"}};
    if(windows[power]) { gtk_window_present(GTK_WINDOW(windows[power])); return; }
    Widget *w=windows[power]=gtk_window_new(GTK_WINDOW_TOPLEVEL);
    ON(w,"destroy",gtk_widget_destroyed,&windows[power]);
    gtk_window_set_title(GTK_WINDOW(w),power?"Gentoo Heritage — Power":"Gentoo Heritage — System Settings");
    gtk_container_set_border_width(GTK_CONTAINER(w),14);
    gtk_window_set_default_size(GTK_WINDOW(w),430,270);
    Widget *box=V(9),*title=label(""),*grid=gtk_grid_new();
    ADD(w,box);
    gtk_label_set_markup(GTK_LABEL(title),power?"<b>Power options</b>":"<b>Desktop settings</b>");
    ADD(box,title);
    gtk_grid_set_column_spacing(GTK_GRID(grid),8);
    gtk_grid_set_row_spacing(GTK_GRID(grid),8);
    gtk_grid_set_column_homogeneous(GTK_GRID(grid),TRUE);
    ADD(box,grid);
    for(unsigned i=0;i<(power?G_N_ELEMENTS(actions):G_N_ELEMENTS(options));i++) {
        const char **entry=power?actions[i]:options[i];
        if(!strcmp(entry[2],"lxappearance") && !resolve(entry[2])) continue;
        Widget *b=gtk_button_new_with_label(entry[0]);
        gtk_button_set_image(GTK_BUTTON(b),gtk_image_new_from_icon_name(entry[1],GTK_ICON_SIZE_LARGE_TOOLBAR));
        gtk_button_set_always_show_image(GTK_BUTTON(b),TRUE);
        gtk_widget_set_size_request(b,183,46);
        ON(b,"clicked",choose,(gpointer)entry[2]);
        gtk_grid_attach(GTK_GRID(grid),b,i%2,i/2,1,1);
    }
    if(!power) {
        Widget *line=H(10),*spin=gtk_spin_button_new_with_range(1,120,1);
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(spin),seconds()/60.0);
        ON(spin,"value-changed",set_interval,NULL);
        ADD(line,label("Change wallpaper every (minutes)"));
        ADD(line,spin);
        ADD(box,line);
        Widget *toggle=gtk_check_button_new_with_label("Silence Larry pop-ups");
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(toggle),g_file_test(quiet,G_FILE_TEST_EXISTS));
        ON(toggle,"toggled",silence,NULL);
        ADD(box,toggle);
    }
    gtk_widget_show_all(w);
}
