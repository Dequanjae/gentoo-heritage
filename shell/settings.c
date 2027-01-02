#include "heritage.h"

static char *interval,*quiet,*last,*personal,*bundled;
static guint wallpaper_source;
static View settings,power;
static int page,confirm;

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
        if(!g_ascii_strcasecmp(ext,".webp") || !g_ascii_strcasecmp(ext,".svg"))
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
        if(!paint_wallpaper(last)) g_warning("Cannot display %s",last);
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
static void set_interval(int delta) {
    g_autofree char *text=g_strdup_printf("%d",CLAMP(seconds()/60+delta,1,120)*60);
    g_autoptr(GError) error=NULL;
    if(!g_file_set_contents(interval,text,-1,&error)) { message(error->message); return; }
    g_source_remove(wallpaper_source);
    wallpaper_source=g_timeout_add_seconds(seconds(),wallpaper,NULL);
}
static void silence(void) {
    if(!g_file_test(quiet,G_FILE_TEST_EXISTS)) {
        if(!g_file_set_contents(quiet,"",0,NULL)) message("Could not save quiet mode");
    } else if(g_remove(quiet)) message("Could not disable quiet mode");
}
static void power_done(GObject *source,GAsyncResult *res,gpointer data) {
    g_autoptr(GError) error=NULL;
    g_autoptr(GVariant) reply=g_dbus_connection_call_finish(G_DBUS_CONNECTION(source),res,&error);
    if(!reply) message(error->message);
}
static void choose(const char *cmd) {
    if(!strcmp(cmd,"wallpapers")) {
        run("xdg-open",g_file_test(personal,G_FILE_TEST_IS_DIR)?personal:
            g_file_test(bundled,G_FILE_TEST_IS_DIR)?bundled:HOME);
        return;
    }
    if(*cmd!='!') { perform(cmd); return; }
    if(!strcmp(cmd,"!Logout")) { end_session(); return; }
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
    {"Display","monitor","video-display","Monitors, resolution and refresh rate",NULL,NULL},
    {"Network","globe","network-wired","Wi-Fi and wired connections","Edit with nmtui","st -e nmtui"},
    {"Sound","speaker","audio-volume-high","Default audio output","Toggle mute","wpctl set-mute @DEFAULT_AUDIO_SINK@ toggle"},
    {"Notifications & Larry","larry","dialog-information","Desktop notifications and helpful hints","View notifications","@Show"},
    {"System & Power","drive","system-shutdown","Session information and power preferences","Power options","@power"}
};
static void navigate(View *v,int id) {
    if(page==2 && id>=30) { display_action(v,id); redraw(v); return; }
    if(id<=6) {
        if(page==2) display_cancel();
        if(id==2) display_refresh();
        page=id;
        g_autofree char *s=g_strconcat("Gentoo System Settings — ",categories[id].title,NULL);
        title(v,id?s:"Gentoo System Settings");
    } else if(id==7 && page && page!=2) choose(categories[page].command);
    else if(id==13 || id==14) run(id==13?"wpctl set-volume @DEFAULT_AUDIO_SINK@ 5%-":"wpctl set-volume -l 1 @DEFAULT_AUDIO_SINK@ 5%+",NULL);
    else if(id==9 || id==10) set_interval(id==9?-1:1);
    else if(id==11) silence();
    else if(id==12) larry("Help");
    else if(id>=20) { navigate(v,id-20); return; }
    redraw(v);
}
static void centre(View *v,Canvas *c) {
    int w=v->width,h=v->height;
    const Category *current=&categories[page];
    // Cache only invariant chrome. Redraw labels, hit areas and controls live.
    if(!c->background) {
        fill(c,(Box){0,0,w,h},0xffffff,1);
        bevel(c,(Box){0,0,w,40},0,0xfdfdfd,0xb6b7b9,0x777777,1);
        bevel(c,(Box){41,7,w-50,25},1,0xffffff,0xfefefe,0x999999,1);
        bevel(c,(Box){0,40,190,h-67},0,0xe6f0fa,0xbdcad8,0x9ba5ac,1);
        bevel(c,(Box){0,h-27,w,27},0,0xf9f9f9,0xcccccc,0x999999,1);
        c->background=XCreatePixmap(display,v->id,w,h,32);
        XCopyArea(display,c->pixmap,c->background,c->copy,0,0,w,h,0,0);
    }
    button(v,c,(Box){8,7,26,25},0,"‹");
    g_autofree char *path=g_strconcat("System Settings    ›    ",current->title,NULL);
    type(c,(Box){49,6,w-60,26},path,11,FALSE,FALSE,0x354351);
    type(c,(Box){14,47,170,30},"Control centre",12,TRUE,FALSE,0x15304c);
    Box nav[7];
    grid((Box){8,82,174,234},nav,1,7,1);
    for(int i=0;i<7;i++) {
        Box b=nav[i];
        add_hit(v,b,i+20);
        if(page==i || v->hover==i+20) bevel(c,b,2,0xffffff,0xd9eaf9,0x719bc2,1);
        icon(c,(Box){b.x+4,b.y,21,b.h},categories[i].icon,categories[i].fallback,NULL,17);
        type(c,offset(b,30),categories[i].title,11,FALSE,FALSE,0x17334d);
    }
    type(c,(Box){210,54,w-224,36},page?current->title:current->description,19,FALSE,FALSE,0x445565);
    if(!page) {
        Box tiles[6];
        grid((Box){206,102,w-222,MIN(320,h-138)},tiles,2,3,8);
        for(int i=1;i<=6;i++) {
            Box b=tiles[i-1];
            const Category *a=&categories[i];
            add_hit(v,b,i);
            if(v->hover==i) bevel(c,b,3,0xf8fcff,0xe3effc,0x88b6de,1);
            icon(c,(Box){b.x,b.y,48,b.h},a->icon,a->fallback,NULL,38);
            type(c,(Box){b.x+53,b.y+10,b.w-55,23},a->title,12,TRUE,FALSE,0x151515);
            lines(c,(Box){b.x+53,b.y+38,b.w-55,b.h-40},a->description,11,0x52565c);
            fill(c,(Box){b.x,b.y+b.h-1,b.w,1},0xcccccc,1);
        }
    } else if(page==2) display_panel(v,c);
    else {
        type(c,(Box){210,95,w-225,28},current->description,12,FALSE,FALSE,0x445566);
        const char *tool=page==3?"nmtui":page==4?"wpctl":NULL;
        if(!tool || resolve(tool)) button(v,c,(Box){210,140,200,30},7,current->action);
        else {
            g_autofree char *note=g_strdup_printf("%s is unavailable on this system.",tool);
            type(c,(Box){210,140,w-225,30},note,12,FALSE,FALSE,0x445566);
        }
        if(page==3) type(c,(Box){210,180,w-225,30},
            g_network_monitor_get_network_available(g_network_monitor_get_default())?"Network available":"Offline",12,FALSE,FALSE,0x192632);
        if(page==4 && resolve("wpctl")) {
            button(v,c,(Box){210,180,90,30},13,"− 5%");
            button(v,c,(Box){310,180,90,30},14,"+ 5%");
        }
        if(page==1) {
            g_autofree char *t=g_strdup_printf("Change wallpaper every %d minutes",MAX(1,seconds()/60));
            type(c,(Box){210,227,256,28},t,12,FALSE,FALSE,0x192632);
            button(v,c,(Box){470,227,32,28},9,"−");
            button(v,c,(Box){506,227,32,28},10,"+");
        } else if(page==5) {
            button(v,c,(Box){210,180,200,30},11,g_file_test(quiet,G_FILE_TEST_EXISTS)?"Enable Larry pop-ups":"Silence Larry pop-ups");
            button(v,c,(Box){210,220,200,30},12,"Ask Larry");
        } else if(page==6) {
            g_autofree char *info=g_strdup_printf("%s on %s   •   SXWM / X11",g_get_user_name(),g_get_host_name());
            type(c,(Box){210,180,w-224,28},info,12,FALSE,FALSE,0x192632);
        }
    }
    type(c,(Box){10,h-27,200,27},"Gentoo Heritage",11,FALSE,FALSE,0x383838);
}
static const char *names[]={"Lock","Suspend","Restart","Shut down","Log out"};
static const char *cmds[]={"@lock","!Suspend","!Reboot","!PowerOff","!Logout"};
static void power_click(View *v,int id) {
    if(confirm && id==6) { int n=confirm; confirm=0; drop(v); choose(cmds[n]); return; }
    if(!confirm && id==0) { drop(v); choose(cmds[0]); return; }
    confirm=id>0 && id<5?id:0;
    v->hover=-1;
    redraw(v);
}
static void power_draw(View *v,Canvas *c) {
    bevel(c,(Box){0,0,v->width,v->height},0,0xffffff,0xd3e0ef,0x8596a8,1);
    type(c,(Box){18,14,390,28},confirm?"Save your work first":"Power options",16,TRUE,FALSE,0x15304c);
    Box b[6];
    grid((Box){18,60,394,186},b,2,3,9);
    if(confirm) {
        button(v,c,b[0],5,"Cancel");
        button(v,c,b[1],6,names[confirm]);
    } else for(int i=0;i<5;i++) button(v,c,b[i],i,!i && !resolve("slock")?"No locker installed":names[i]);
}
static gboolean position(gpointer data) {
    Box m=area();
    if(settings.id && m.w>=settings.width+534)
        XMoveWindow(display,settings.id,m.x+m.w-settings.width-52,m.y+(m.h-settings.height)/2-10);
    return G_SOURCE_REMOVE;
}
static void close_settings(void) { display_cancel(); drop(&settings); }
void settings_changed(gboolean resized) {
    if(resized && last) paint_wallpaper(last);
    if(settings.id && page==2) { display_refresh(); redraw(&settings); }
}
void show_settings(gboolean is_power) {
    Box m=area();
    if(is_power) {
        confirm=0;
        power.draw=power_draw; power.click=power_click;
        show(&power,"Gentoo Heritage — Power",NULL,(Box){m.x+(m.w-430)/2,m.y+(m.h-270)/2,430,270});
        redraw(&power);
    } else {
        int w=MIN(m.w-36,724),h=MIN(m.h-128,548);
        if(!settings.id) page=0;
        settings.close=close_settings; settings.draw=centre; settings.click=navigate;
        show(&settings,"Gentoo System Settings",NULL,(Box){m.x+(m.w-w)/2,m.y+(m.h-h)/2,w,h});
        g_timeout_add(120,position,NULL);
    }
}

void settings_page(int id) {
    show_settings(FALSE);
    navigate(&settings,id);
}
