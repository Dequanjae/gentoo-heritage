// Clay owns geometry. Cairo and Pango paint the launcher; GTK hosts the X11
// popup and native search entry so composition, selection and paste still work.
#include "heritage.h"
#include "launcher_layout.h"
#include <math.h>

typedef struct {
    const char *name,*icon,*fallback,*command;
} Shortcut;
static const Shortcut places[]={
    {"Home","home","user-home",NULL},
    {"Documents","Documents","folder-documents",NULL},
    {"Downloads","Downloads","folder-download",NULL},
    {"Pictures","Pictures","folder-pictures",NULL},
    {"File system","root","drive-harddisk",NULL},
    {"Network","globe","network-wireless","nm-connection-editor"},
    {"Sound","speaker","audio-volume-high","pavucontrol"},
    {"Display","monitor","video-display","arandr"},
    {"Appearance","gear","preferences-desktop-theme","lxappearance"},
    {"System Settings","gear","preferences-system","@settings"}
};
static const int order[]={0,1,3,4,2,5,7,6,8};
static Widget *menu,*canvas,*search;
static Layout ui;
static GdkSeat *seat;
static gboolean grabbed,all,armed;
static char *username,*error_text,*browser_name;
static GdkPixbuf *avatar;
static GHashTable *icons;
static GList *apps;
static GPtrArray *results;
static int selected,first,hover,focus,pressed;
static double wheel;

void dismiss_menu(void) {
    if(!menu) return;
    if(grabbed) gdk_seat_ungrab(seat);
    grabbed=FALSE;
    g_clear_pointer(&menu,gtk_widget_destroy);
    g_clear_pointer(&username,g_free);
    g_clear_pointer(&browser_name,g_free);
    g_clear_pointer(&error_text,g_free);
    g_clear_object(&avatar);
    g_clear_pointer(&icons,g_hash_table_unref);
    g_clear_pointer(&results,g_ptr_array_unref);
    g_list_free_full(apps,g_object_unref);
    apps=NULL;
}
void menu_error(const char *text) {
    if(!menu) { message(text); return; }
    g_free(error_text);
    error_text=g_strdup(text);
    gtk_widget_set_tooltip_text(canvas,text);
    gtk_widget_queue_draw(canvas);
}
static void profile(void) {
    g_autoptr(GKeyFile) cfg=g_key_file_new();
    g_autofree char *file=g_build_filename(prefs,"profile.ini",NULL);
    g_key_file_load_from_file(cfg,file,G_KEY_FILE_NONE,NULL);
    g_autofree char *name=g_key_file_get_string(cfg,"Profile","name",NULL);
    g_autofree char *photo=g_key_file_get_string(cfg,"Profile","avatar",NULL);
    if(photo) g_strstrip(photo);
    g_autofree char *path=(!photo || !*photo)?g_build_filename(HOME,".face",NULL):
        g_str_has_prefix(photo,"~/")?g_build_filename(HOME,photo+2,NULL):g_strdup(photo);
    avatar=gdk_pixbuf_new_from_file_at_scale(path,54,54,TRUE,NULL);
    if(!avatar) avatar=pix("portrait","avatar-default",54);
    const char *account=g_get_real_name();
    if(!account || !strcmp(account,"Unknown") || !*account) account=g_get_user_name();
    username=g_strdup(name && *g_strstrip(name)?name:account);
    g_autoptr(GAppInfo) handler=g_app_info_get_default_for_uri_scheme("https");
    browser_name=g_strdup(handler?g_app_info_get_display_name(handler):
        (resolve("chromium") || resolve("chromium-browser"))?"Chromium":"Browser");
}
static gboolean searching(void) { return *gtk_entry_get_text(GTK_ENTRY(search))!=0; }
static gboolean favorites_mode(void) { return !all && !searching(); }
static int count(void) { return favorites_mode()?(int)G_N_ELEMENTS(order):(int)results->len; }
static gint compare(gconstpointer a,gconstpointer b) {
    return g_utf8_collate(g_app_info_get_display_name((GAppInfo *)a),g_app_info_get_display_name((GAppInfo *)b));
}
static void populate(Widget *entry,gpointer data) {
    if(!menu) return;
    g_clear_pointer(&error_text,g_free);
    gtk_widget_set_tooltip_text(canvas,NULL);
    selected=first=0;
    hover=focus=pressed=-1;
    armed=FALSE;
    g_ptr_array_set_size(results,0);
    if(!favorites_mode()) {
        if(!apps) apps=g_list_sort(g_app_info_get_all(),compare);
        g_autofree char *term=g_utf8_casefold(gtk_entry_get_text(GTK_ENTRY(search)),-1);
        g_auto(GStrv) words=g_strsplit_set(term," \t",-1);
        for(GList *p=apps;p;p=p->next) {
            GAppInfo *app=p->data;
            if(!g_app_info_should_show(app)) continue;
            const char *desc=g_app_info_get_description(app),*exe=g_app_info_get_executable(app);
            g_autofree char *text=g_strjoin(" ",g_app_info_get_display_name(app),desc?desc:"",exe?exe:"",NULL);
            g_autofree char *fold=g_utf8_casefold(text,-1);
            gboolean match=TRUE;
            for(int i=0;words[i];i++) if(!strstr(fold,words[i])) { match=FALSE; break; }
            if(match) g_ptr_array_add(results,app);
        }
    }
    gtk_widget_queue_draw(canvas);
}
static void launch(int index) {
    if(index<0 || index>=count()) return;
    if(favorites_mode()) {
        const char *cmd=favorites[order[index]].command;
        if(!resolve(cmd)) {
            g_autofree char *note=g_strdup_printf("%s is not installed",cmd);
            menu_error(note);
        } else run(cmd,NULL);
    } else {
        g_autoptr(GError) error=NULL;
        GAppInfo *app=g_ptr_array_index(results,index);
        if(g_app_info_launch(app,NULL,NULL,&error)) dismiss_menu();
        else menu_error(error?error->message:"Unable to launch application");
    }
}
static void open_place(int i) {
    if(places[i].command) { perform(NULL,(gpointer)places[i].command); return; }
    static const GUserDirectory dirs[]={G_USER_DIRECTORY_DOCUMENTS,G_USER_DIRECTORY_DOWNLOAD,G_USER_DIRECTORY_PICTURES};
    const char *path=i==0?HOME:i==4?"/":g_get_user_special_dir(dirs[i-1]);
    g_autofree char *fallback=g_build_filename(HOME,places[i].name,NULL);
    if(!path) path=fallback;
    if(g_file_test(path,G_FILE_TEST_IS_DIR)) run("xfe",path);
    else menu_error("Folder not found");
}
static void activate(int part) {
    if(part>=APP_FIRST && part<=APP_LAST) launch(first+part-APP_FIRST);
    else if(part>=PLACE_FIRST && part<=PLACE_LAST) open_place(part-PLACE_FIRST);
    else switch(part) {
    case SWITCH:
        all=!all;
        gtk_entry_set_text(GTK_ENTRY(search),"");
        populate(NULL,NULL);
        gtk_widget_grab_focus(search);
        break;
    case ASK: perform(NULL,"@Help"); break;
    case POWER: perform(NULL,"@power"); break;
    case LOCK: run("i3lock -c 101010",NULL); break;
    case EXIT_SESSION:
        if(armed) run("xdotool sleep 0.2 key --clearmodifiers super+shift+e",NULL);
        else { armed=TRUE; menu_error("Save your work first"); }
        break;
    }
}

// Skin primitives. All dimensions are in GTK logical pixels.
static Box inset(Box b,int n) {
    return (Box){b.x+n,b.y+n,b.w-2*n,b.h-2*n};
}
static void rounded(cairo_t *c,Box b,double r) {
    double x=b.x+.5,y=b.y+.5,w=b.w-1,h=b.h-1;
    cairo_new_sub_path(c);
    cairo_arc(c,x+w-r,y+r,r,-G_PI_2,0);
    cairo_arc(c,x+w-r,y+h-r,r,0,G_PI_2);
    cairo_arc(c,x+r,y+h-r,r,G_PI_2,G_PI);
    cairo_arc(c,x+r,y+r,r,G_PI,3*G_PI_2);
    cairo_close_path(c);
}
static void color(cairo_t *c,unsigned rgb,double alpha) {
    cairo_set_source_rgba(c,(rgb>>16)/255.,((rgb>>8)&255)/255.,(rgb&255)/255.,alpha);
}
static void stop(cairo_pattern_t *p,double at,unsigned rgb,double alpha) {
    cairo_pattern_add_color_stop_rgba(p,at,(rgb>>16)/255.,((rgb>>8)&255)/255.,(rgb&255)/255.,alpha);
}
static void bevel(cairo_t *c,Box b,int radius,unsigned top,unsigned bottom,unsigned edge,double alpha) {
    cairo_pattern_t *p=cairo_pattern_create_linear(0,b.y,0,b.y+b.h);
    stop(p,0,top,alpha);
    stop(p,1,bottom,alpha);
    rounded(c,b,radius);
    cairo_set_source(c,p);
    cairo_fill_preserve(c);
    color(c,edge,MIN(1.,alpha+.32));
    cairo_set_line_width(c,1);
    cairo_stroke(c);
    cairo_pattern_destroy(p);
}
static void type(cairo_t *c,Box b,const char *text,int px,gboolean bold,gboolean center,unsigned rgb) {
    if(!text || !*text) return;
    g_autoptr(PangoLayout) layout=pango_cairo_create_layout(c);
    PangoFontDescription *font=pango_font_description_from_string("DejaVu Sans");
    pango_font_description_set_absolute_size(font,px*PANGO_SCALE);
    if(bold) pango_font_description_set_weight(font,PANGO_WEIGHT_BOLD);
    pango_layout_set_font_description(layout,font);
    pango_font_description_free(font);
    pango_layout_set_single_paragraph_mode(layout,TRUE);
    pango_layout_set_ellipsize(layout,PANGO_ELLIPSIZE_END);
    pango_layout_set_width(layout,b.w*PANGO_SCALE);
    pango_layout_set_alignment(layout,center?PANGO_ALIGN_CENTER:PANGO_ALIGN_LEFT);
    pango_layout_set_text(layout,text,-1);
    int h;
    pango_layout_get_pixel_size(layout,NULL,&h);
    int y=b.y+(b.h-h)/2;
    if(rgb==0xffffff) {
        color(c,0,.95);
        cairo_move_to(c,b.x,y+1);
        pango_cairo_show_layout(c,layout);
    }
    color(c,rgb,1);
    cairo_move_to(c,b.x,y);
    pango_cairo_show_layout(c,layout);
}
static void paint_icon(cairo_t *c,Box b,GdkPixbuf *p) {
    int x=b.x+(b.w-gdk_pixbuf_get_width(p))/2,y=b.y+(b.h-gdk_pixbuf_get_height(p))/2;
    gdk_cairo_set_source_pixbuf(c,p,x,y);
    cairo_paint(c);
}
static void icon(cairo_t *c,Box b,const char *key,const char *fallback,GIcon *gio,int size) {
    g_autofree char *id=gio?g_strdup_printf("%d:%p",size,(void *)gio):g_strdup_printf("%d:%s",size,key?key:fallback);
    GdkPixbuf *p=g_hash_table_lookup(icons,id);
    if(!p) {
        if(gio) {
            g_autoptr(GtkIconInfo) info=gtk_icon_theme_lookup_by_gicon(gtk_icon_theme_get_default(),gio,size,GTK_ICON_LOOKUP_FORCE_SIZE);
            if(info) p=gtk_icon_info_load_icon(info,NULL);
        }
        if(!p) p=pix(key,fallback,size);
        g_hash_table_insert(icons,g_steal_pointer(&id),p);
    }
    paint_icon(c,b,p);
}
static Box offset(Box b,int x) { return (Box){b.x+x,b.y,b.w-x,b.h}; }
static gboolean hot(int id) { return hover==id || focus==id; }
static void backdrop(cairo_t *c) {
    Box b=ui.box[FRAME];
    cairo_save(c);
    rounded(c,b,9);
    cairo_clip(c);
    cairo_pattern_t *p=cairo_pattern_create_linear(0,b.y,0,b.y+b.h);
    stop(p,0,0xc7ced5,.57); stop(p,.025,0x555b62,.62); stop(p,.105,0x101418,.73);
    stop(p,.67,0x101417,.54); stop(p,.9,0x181b1f,.67); stop(p,1,0x080a0f,.81);
    cairo_set_source(c,p);
    cairo_paint(c);
    cairo_pattern_destroy(p);
    p=cairo_pattern_create_linear(0,0,b.w,b.h*.55);
    stop(p,0,0xffffff,.39); stop(p,.31,0xffffff,.04); stop(p,.315,0,0);
    stop(p,.70,0,.13); stop(p,.72,0xffffff,.04); stop(p,.98,0xffffff,0);
    cairo_set_source(c,p);
    cairo_paint(c);
    cairo_pattern_destroy(p);
    cairo_restore(c);
    rounded(c,b,9);
    color(c,0xffffff,.92);
    cairo_set_line_width(c,1);
    cairo_stroke(c);
    rounded(c,inset(b,1),8);
    color(c,0,.4);
    cairo_stroke(c);
    Box brand=ui.box[BRAND];
    type(c,brand,"Gentoo",18,TRUE,FALSE,0xffffff);
    type(c,offset(brand,82),"Heritage",11,FALSE,FALSE,0xffffff);
    Box photo=ui.box[PROFILE];
    bevel(c,photo,8,0xffffff,0x61656b,0xeeeeee,1);
    bevel(c,inset(photo,3),6,0x777b81,0xe5ebf0,0x393d42,1);
    paint_icon(c,photo,avatar);
    type(c,ui.box[ACCOUNT],username,14,TRUE,TRUE,0xffffff);
    type(c,ui.box[EDITION],"Gentoo Linux",11,FALSE,TRUE,0xffffff);
}
static void applications(cairo_t *c) {
    bevel(c,ui.box[PANEL],5,0xffffff,0xf7f7f7,0x697078,1);
    type(c,offset(ui.box[HEADING],3),searching()?"Search results":all?"All applications":"Favorites",11,TRUE,FALSE,0x505458);
    if(!count()) type(c,ui.box[APP_FIRST],"No matching apps",12,FALSE,TRUE,0x454545);
    for(int j=0;j<ui.rows && first+j<count();j++) {
        int id=APP_FIRST+j,index=first+j;
        Box b=ui.box[id];
        if(count()>ui.rows) b.w-=6;
        if(hot(id) || selected==index)
            bevel(c,b,3,0xfafafa,0xd5d8dc,0xa6aaad,1);
        const char *name,*key=NULL,*fallback="application-x-executable";
        GIcon *app_icon=NULL;
        if(favorites_mode()) {
            const App *a=&favorites[order[index]];
            name=order[index]==1?browser_name:a->title;
            key=a->key;
            fallback=a->fallback;
        } else {
            GAppInfo *app=g_ptr_array_index(results,index);
            name=g_app_info_get_display_name(app);
            app_icon=g_app_info_get_icon(app);
        }
        icon(c,(Box){b.x+4,b.y,25,b.h},key,fallback,app_icon,21);
        type(c,offset(b,35),name,12,FALSE,FALSE,0x171c20);
    }
    if(count()>ui.rows) {
        Box a=ui.box[APP_FIRST],z=ui.box[APP_FIRST+ui.rows-1];
        int h=z.y+z.h-a.y,thumb=MAX(14,h*ui.rows/count());
        Box bar={a.x+a.w-4,a.y+(h-thumb)*first/(count()-ui.rows),4,thumb};
        bevel(c,bar,1,0xadb6bf,0x7e8790,0x8f9aa5,1);
    }
    Box sw=ui.box[SWITCH];
    bevel(c,sw,3,0xfafafa,hot(SWITCH)?0xbcd9ed:0xdedede,0xbababa,1);
    type(c,offset(sw,7),all?"‹  Favorites":"All applications  ›",12,TRUE,FALSE,0x303437);
}
static void shortcuts(cairo_t *c) {
    for(int i=0;i<10;i++) {
        Box b=ui.box[PLACE_FIRST+i];
        gboolean settings=i==9;
        if(hot(PLACE_FIRST+i) || settings)
            bevel(c,b,3,0xe0edf9,0x29333f,0xf1f6fb,hot(PLACE_FIRST+i)?.53:.31);
        icon(c,(Box){b.x+6,b.y,20,b.h},places[i].icon,places[i].fallback,NULL,17);
        type(c,offset(b,32),places[i].name,12,settings,FALSE,0xffffff);
    }
    for(int id=DIVIDER;id<=RULE;id+=2) {
        Box b=ui.box[id];
        color(c,0,.42);
        cairo_rectangle(c,b.x,b.y+b.h/2,b.w,1);
        cairo_fill(c);
        color(c,0xffffff,.32);
        cairo_rectangle(c,b.x,b.y+b.h/2+1,b.w,1);
        cairo_fill(c);
    }
    type(c,offset(ui.box[QUICK],4),"Quick settings",10,TRUE,FALSE,0xffffff);
}
static gboolean draw(Widget *w,cairo_t *c,gpointer data) {
    cairo_save(c);
    cairo_set_operator(c,CAIRO_OPERATOR_CLEAR);
    cairo_paint(c);
    cairo_set_operator(c,CAIRO_OPERATOR_OVER);
    backdrop(c);
    applications(c);
    shortcuts(c);
    for(int id=ASK;id<=EXIT_SESSION;id++) {
        if(id==STATUS || (id==ASK && !hot(id))) continue;
        bevel(c,ui.box[id],4,hot(id)?0xc8def1:0x878b8e,0x292d32,0xb8bbbe,.91);
    }
    Box ask=ui.box[ASK];
    icon(c,(Box){ask.x+4,ask.y,22,ask.h},"larry-face","help-browser",NULL,19);
    type(c,offset(ask,30),"Ask Larry",11,FALSE,FALSE,0xffffff);
    type(c,ui.box[STATUS],error_text,10,FALSE,FALSE,0xffffff);
    icon(c,ui.box[POWER],"power","system-shutdown",NULL,16);
    type(c,ui.box[LOCK],"Lock",11,FALSE,TRUE,0xffffff);
    type(c,ui.box[EXIT_SESSION],armed?"Confirm logout":"End session",11,FALSE,TRUE,0xffffff);
    cairo_restore(c);
    return TRUE;
}
static void select_index(int next) {
    if(!count()) return;
    selected=CLAMP(next,0,count()-1);
    first=CLAMP(first,MAX(0,selected-ui.rows+1),selected);
    hover=focus=-1;
    gtk_widget_queue_draw(canvas);
}
static gboolean key(Widget *w,GdkEventKey *e,gpointer data) {
    static const int sequence[]={-1,SWITCH,PLACE_FIRST,PLACE_FIRST+1,PLACE_FIRST+2,PLACE_FIRST+3,
        PLACE_FIRST+4,PLACE_FIRST+5,PLACE_FIRST+6,PLACE_FIRST+7,PLACE_FIRST+8,PLACE_LAST,ASK,POWER,LOCK,EXIT_SESSION};
    switch(e->keyval) {
    case GDK_KEY_Escape: dismiss_menu(); break;
    case GDK_KEY_Down: select_index(selected+1); break;
    case GDK_KEY_Up: select_index(selected-1); break;
    case GDK_KEY_Page_Up: select_index(selected-ui.rows); break;
    case GDK_KEY_Page_Down: select_index(selected+ui.rows); break;
    case GDK_KEY_Tab: case GDK_KEY_ISO_Left_Tab: {
        int n=G_N_ELEMENTS(sequence),pos=0;
        for(int i=0;i<n;i++) if(sequence[i]==focus) pos=i;
        focus=sequence[(pos+((e->state&GDK_SHIFT_MASK)?n-1:1))%n];
        hover=-1;
        gtk_widget_queue_draw(canvas);
        break;
    }
    case GDK_KEY_Return: case GDK_KEY_KP_Enter:
        if(focus<0) launch(selected);
        else activate(focus);
        break;
    default: return FALSE;
    }
    return TRUE;
}
static gboolean scroll(Widget *w,GdkEventScroll *e,gpointer data) {
    if(e->direction==GDK_SCROLL_SMOOTH) wheel+=e->delta_y;
    else wheel+=e->direction==GDK_SCROLL_UP?-1:1;
    int delta=(int)wheel;
    wheel-=delta;
    if(delta && count()>ui.rows) {
        first=CLAMP(first+delta*3,0,count()-ui.rows);
        selected=CLAMP(selected,first,first+ui.rows-1);
        gtk_widget_queue_draw(canvas);
    }
    return TRUE;
}
static gboolean motion(Widget *w,GdkEventMotion *e,gpointer data) {
    int id=launcher_hit(&ui,e->x,e->y);
    if(id!=hover) {
        hover=id;
        if(id>=APP_FIRST && first+id-APP_FIRST<count()) selected=first+id-APP_FIRST;
        gtk_widget_queue_draw(canvas);
    }
    return TRUE;
}
static gboolean pointer(Widget *w,GdkEventButton *e,gpointer data) {
    int x,y;
    gtk_window_get_position(GTK_WINDOW(menu),&x,&y);
    double px=e->x_root-x,py=e->y_root-y;
    if(px<0 || py<0 || px>=ui.width || py>=ui.height) {
        if(e->type==GDK_BUTTON_PRESS) dismiss_menu();
        return TRUE;
    }
    int id=launcher_hit(&ui,px,py);
    if(id==SEARCH || e->button!=1) return FALSE;
    if(e->type==GDK_BUTTON_PRESS) pressed=id;
    if(e->type==GDK_BUTTON_RELEASE) {
        int initial=pressed;
        pressed=-1;
        if(initial==id && id>=0) activate(id);
    }
    return TRUE;
}
static void clip_glass(void) {
    cairo_region_t *shape=cairo_region_create();
    Box frame=ui.box[FRAME],photo=ui.box[PROFILE];
    glass_region(shape,frame.x,frame.y,frame.w,frame.h,9);
    glass_region(shape,photo.x,photo.y,photo.w,photo.h,8);
    gtk_widget_shape_combine_region(menu,shape);
    cairo_region_destroy(shape);
}
static void search_hint(Widget *entry,gpointer data) {
    gtk_widget_set_visible(data,!searching());
}
void show_menu(void) {
    if(menu) { dismiss_menu(); return; }
    GdkRectangle m=area();
    if(!launcher_layout(&ui,MIN(450,m.width-18),MIN(478,m.height-86))) {
        message("Cannot fit the Heritage launcher. Check the session log and display size.");
        return;
    }
    all=grabbed=FALSE;
    wheel=0;
    apps=NULL;
    results=g_ptr_array_new();
    icons=g_hash_table_new_full(g_str_hash,g_str_equal,g_free,g_object_unref);
    profile();
    menu=glass("heritage",GTK_WINDOW_POPUP);
    gtk_window_set_title(GTK_WINDOW(menu),"Heritage Launcher");
    gtk_widget_set_app_paintable(menu,TRUE);
    Widget *fixed=gtk_fixed_new();
    ADD(menu,fixed);
    canvas=gtk_drawing_area_new();
    gtk_widget_set_size_request(canvas,ui.width,ui.height);
    gtk_fixed_put(GTK_FIXED(fixed),canvas,0,0);
    Box b=ui.box[SEARCH];
    Widget *field=named(gtk_overlay_new(),"applications");
    search=gtk_search_entry_new();
    gtk_entry_set_width_chars(GTK_ENTRY(search),10);
    gtk_entry_set_input_hints(GTK_ENTRY(search),GTK_INPUT_HINT_NO_SPELLCHECK);
    gtk_widget_set_size_request(field,b.w,b.h);
    gtk_fixed_put(GTK_FIXED(fixed),field,b.x,b.y);
    ADD(field,search);
    Widget *hint=named(label("Search installed apps"),"search-hint");
    gtk_widget_set_margin_start(hint,32);
    gtk_overlay_add_overlay(GTK_OVERLAY(field),hint);
    gtk_overlay_set_overlay_pass_through(GTK_OVERLAY(field),hint,TRUE);
    ON(search,"changed",search_hint,hint);
    ON(search,"changed",populate,NULL);
    ON(canvas,"draw",draw,NULL);
    gtk_widget_add_events(canvas,GDK_POINTER_MOTION_MASK|GDK_SCROLL_MASK|GDK_SMOOTH_SCROLL_MASK);
    ON(canvas,"motion-notify-event",motion,NULL);
    ON(canvas,"scroll-event",scroll,NULL);
    ON(menu,"key-press-event",key,NULL);
    gtk_widget_add_events(menu,GDK_BUTTON_PRESS_MASK|GDK_BUTTON_RELEASE_MASK);
    ON(menu,"button-press-event",pointer,NULL);
    ON(menu,"button-release-event",pointer,NULL);
    populate(NULL,NULL);
    gtk_widget_show_all(menu);
    clip_glass();
    gtk_widget_grab_focus(search);
    gtk_window_move(GTK_WINDOW(menu),m.x+9,MAX(m.y+6,m.y+m.height-ui.height-80));
    seat=gdk_display_get_default_seat(gdk_display_get_default());
    grabbed=gdk_seat_grab(seat,gtk_widget_get_window(menu),GDK_SEAT_CAPABILITY_ALL,TRUE,NULL,NULL,NULL,NULL)==GDK_GRAB_SUCCESS;
    if(!grabbed) gdk_window_focus(gtk_widget_get_window(menu),GDK_CURRENT_TIME);
}
