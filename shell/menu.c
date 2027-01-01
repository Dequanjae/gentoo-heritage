#include "heritage.h"

static Widget *menu,*status,*heading,*list,*search,*hint,*tile;
static gboolean all,grabbed;
static GList *apps;
static GdkSeat *seat;

void dismiss_menu(void) {
    if(!menu) return;
    if(grabbed) gdk_seat_ungrab(seat);
    grabbed=FALSE;
    g_clear_pointer(&menu,gtk_widget_destroy);
    g_list_free_full(apps,g_object_unref);
    apps=NULL;
}
void menu_error(const char *text) {
    if(menu) gtk_label_set_text(GTK_LABEL(status),text);
    else message(text);
}
static gboolean key(Widget *w,GdkEventKey *e,gpointer data) {
    if(e->keyval!=GDK_KEY_Escape) return FALSE;
    dismiss_menu();
    return TRUE;
}
static gboolean browse(Widget *w,GdkEventKey *event,gpointer data) {
    if(event->keyval!=GDK_KEY_Up && event->keyval!=GDK_KEY_Down) return FALSE;
    GtkListBox *box=GTK_LIST_BOX(list);
    GtkListBoxRow *current=gtk_list_box_get_selected_row(box);
    int index=current ? gtk_list_box_row_get_index(current) : -1;
    GtkListBoxRow *next=gtk_list_box_get_row_at_index(box,index+(event->keyval==GDK_KEY_Down?1:-1));
    if(next) {
        gtk_list_box_select_row(box,next);
        GtkAllocation pos;
        gtk_widget_get_allocation(GTK_WIDGET(next),&pos);
        GtkAdjustment *scroll=gtk_list_box_get_adjustment(box);
        if(scroll) gtk_adjustment_clamp_page(scroll,pos.y,pos.y+pos.height);
    }
    return TRUE;
}
static gboolean outside(Widget *w,GdkEventButton *e,gpointer data) {
    int x,y,width,height;
    gtk_window_get_position(GTK_WINDOW(w),&x,&y);
    gtk_window_get_size(GTK_WINDOW(w),&width,&height);
    if(e->x_root>=x && e->y_root>=y && e->x_root<x+width && e->y_root<y+height) return FALSE;
    dismiss_menu();
    return TRUE;
}
static void activate(GtkListBox *box,GtkListBoxRow *row,gpointer data) {
    if(!row) return;
    GAppInfo *app=g_object_get_data(G_OBJECT(row),"app");
    const char *command=g_object_get_data(G_OBJECT(row),"cmd");
    if(command) {
        if(!resolve(command)) {
            g_autofree char *note=g_strdup_printf("%s is not installed",command);
            menu_error(note);
        } else run(command,NULL);
    }
    else if(app) {
        g_autoptr(GError) error=NULL;
        if(g_app_info_launch(app,NULL,NULL,&error)) dismiss_menu();
        else menu_error(error?error->message:"Unable to launch application");
    }
}
static void enter(Widget *entry,gpointer data) {
    activate(GTK_LIST_BOX(list),gtk_list_box_get_selected_row(GTK_LIST_BOX(list)),NULL);
}
static void add_row(const char *name,Widget *icon,GAppInfo *app,const char *cmd) {
    Widget *row=gtk_list_box_row_new(),*line=H(10),*title=label(name);
    gtk_label_set_ellipsize(GTK_LABEL(title),PANGO_ELLIPSIZE_END);
    PACK(line,icon,FALSE,0);
    PACK(line,title,TRUE,0);
    ADD(row,line);
    g_object_set_data(G_OBJECT(row),"app",app);
    g_object_set_data(G_OBJECT(row),"cmd",(gpointer)cmd);
    ADD(list,row);
}
static gint compare(gconstpointer a,gconstpointer b) {
    return g_utf8_collate(g_app_info_get_display_name((GAppInfo *)a),g_app_info_get_display_name((GAppInfo *)b));
}
static void populate(Widget *entry,gpointer data) {
    clear_box(list);
    g_autofree char *term=g_utf8_casefold(gtk_entry_get_text(GTK_ENTRY(search)),-1);
    gtk_widget_set_visible(hint,!*term);
    gtk_label_set_text(GTK_LABEL(status),"");
    g_strstrip(term);
    gtk_label_set_text(GTK_LABEL(heading),*term?"Search results":all?"All applications":"Favorites");
    if(!all && !*term) {
        static const int order[]={0,1,3,4,2,5,7,6,8};
        for(unsigned j=0;j<G_N_ELEMENTS(order);j++) {
            int i=order[j];
            const App *a=&favorites[i];
            const char *title=a->title;
            if(i==1) {
                g_autoptr(GAppInfo) handler=g_app_info_get_default_for_uri_scheme("https");
                if(handler) {
                    add_row(g_app_info_get_display_name(handler),image(a->key,a->fallback,21),NULL,a->command);
                    continue;
                }
                if(resolve("chromium") || resolve("chromium-browser")) title="Chromium";
            }
            add_row(title,image(a->key,a->fallback,21),NULL,a->command);
        }
    } else {
        g_auto(GStrv) words=g_strsplit_set(term," \t",-1);
        for(GList *p=apps;p;p=p->next) {
            GAppInfo *app=p->data;
            if(!g_app_info_should_show(app)) continue;
            const char *name=g_app_info_get_display_name(app);
            const char *desc=g_app_info_get_description(app),*exe=g_app_info_get_executable(app);
            g_autofree char *text=g_strjoin(" ",name,desc?desc:"",exe?exe:"",NULL);
            g_autofree char *fold=g_utf8_casefold(text,-1);
            gboolean match=TRUE;
            for(int i=0;words[i];i++) if(!strstr(fold,words[i])) match=FALSE;
            if(!match) continue;
            GIcon *icon=g_app_info_get_icon(app);
            add_row(name,icon?gtk_image_new_from_gicon(icon,GTK_ICON_SIZE_LARGE_TOOLBAR):
                image(NULL,"application-x-executable",26),app,NULL);
        }
    }
    GtkListBoxRow *first=gtk_list_box_get_row_at_index(GTK_LIST_BOX(list),0);
    if(first) gtk_list_box_select_row(GTK_LIST_BOX(list),first);
    else ADD(list,label("No matching apps"));
    gtk_widget_show_all(list);
}
static void toggle(GtkButton *b,gpointer data) {
    all=!all;
    gtk_entry_set_text(GTK_ENTRY(search),"");
    gtk_button_set_label(b,all?"‹  Favorites":"All applications  ›");
    populate(NULL,NULL);
    gtk_widget_grab_focus(search);
}
static void folder(Widget *w,gpointer path) {
    if(g_file_test(path,G_FILE_TEST_IS_DIR)) run("xfe",path);
    else menu_error("Folder not found");
}
static void shortcut(Widget *box,const char *title,const char *key,const char *fallback,const char *cmd,const char *path) {
    Widget *line=H(8);
    PACK(line,image(key,fallback,17),FALSE,0);
    PACK(line,label(title),TRUE,0);
    Widget *b=named(button(line,NULL,NULL,NULL),"shortcut");
    if(cmd && !strcmp(cmd,"@settings")) named(b,"system-link");
    if(path) {
        char *copy=g_strdup(path);
        g_object_set_data_full(G_OBJECT(b),"path",copy,g_free);
        ON(b,"clicked",folder,copy);
    } else ON(b,"clicked",perform,(gpointer)cmd);
    PACK(box,b,FALSE,0);
}
static void profile(Widget *overlay,Widget *right) {
    g_autoptr(GKeyFile) cfg=g_key_file_new();
    g_autofree char *file=g_build_filename(prefs,"profile.ini",NULL);
    g_key_file_load_from_file(cfg,file,G_KEY_FILE_NONE,NULL);
    g_autofree char *name=g_key_file_get_string(cfg,"Profile","name",NULL);
    g_autofree char *avatar=g_key_file_get_string(cfg,"Profile","avatar",NULL);
    if(avatar) g_strstrip(avatar);
    g_autofree char *path=(!avatar || !*avatar)?g_build_filename(HOME,".face",NULL):
        g_str_has_prefix(avatar,"~/")?g_build_filename(HOME,avatar+2,NULL):g_strdup(avatar);
    g_autoptr(GdkPixbuf) photo=gdk_pixbuf_new_from_file_at_scale(path,54,54,TRUE,NULL);
    tile=named(H(0),"profile");
    Widget *img=photo?gtk_image_new_from_pixbuf(photo):image("portrait","avatar-default",54);
    gtk_widget_set_size_request(img,54,54);
    ADD(tile,img);
    gtk_widget_set_halign(tile,GTK_ALIGN_END);
    gtk_widget_set_valign(tile,GTK_ALIGN_START);
    gtk_widget_set_margin_end(tile,64);
    gtk_widget_set_margin_top(tile,5);
    gtk_overlay_add_overlay(GTK_OVERLAY(overlay),tile);
    const char *account=g_get_real_name();
    if(!account || !strcmp(account,"Unknown") || !*account) account=g_get_user_name();
    Widget *user=named(gtk_label_new(name && *g_strstrip(name)?name:account),"username");
    gtk_label_set_max_width_chars(GTK_LABEL(user),17);
    gtk_label_set_ellipsize(GTK_LABEL(user),PANGO_ELLIPSIZE_END);
    gtk_widget_set_margin_top(user,10);
    PACK(right,user,FALSE,0);
    PACK(right,named(gtk_label_new("Gentoo Linux"),"edition"),FALSE,0);
}
static void logout(GtkButton *b,gpointer data) {
    if(!g_object_get_data(G_OBJECT(b),"armed")) {
        g_object_set_data(G_OBJECT(b),"armed",GINT_TO_POINTER(1));
        gtk_button_set_label(b,"Confirm logout");
        menu_error("Ends this sxwm session. Save open work first.");
    } else run("xdotool sleep 0.2 key --clearmodifiers super+shift+e",NULL);
}
// Keep the invisible strip beside the raised portrait out of Picom's blur mask.
static void clip_glass(Widget *w,GtkAllocation *a,gpointer data) {
    if(!gtk_widget_get_realized(w)) return;
    int left=0,top=0;
    if(!gtk_widget_translate_coordinates(tile,w,0,0,&left,&top)) return;
    cairo_rectangle_int_t frame={0,35,a->width,a->height-35};
    cairo_rectangle_int_t photo={left-2,MAX(0,top-2),gtk_widget_get_allocated_width(tile)+4,36};
    cairo_region_t *shape=cairo_region_create_rectangle(&frame);
    cairo_region_union_rectangle(shape,&photo);
    gtk_widget_shape_combine_region(w,shape);
    cairo_region_destroy(shape);
}
void show_menu(void) {
    if(menu) { dismiss_menu(); return; }
    all=FALSE;
    apps=g_list_sort(g_app_info_get_all(),compare);
    menu=glass("heritage",GTK_WINDOW_POPUP);
    gtk_window_set_title(GTK_WINDOW(menu),"Heritage Launcher");
    gtk_window_set_default_size(GTK_WINDOW(menu),450,478);
    gtk_widget_set_app_paintable(menu,TRUE);
    Widget *overlay=gtk_overlay_new(),*outer=named(V(6),"shell"),*body=H(8);
    ADD(menu,overlay);
    gtk_widget_set_margin_top(outer,35);
    ADD(overlay,outer);
    Widget *brand=H(5);
    PACK(brand,named(label("Gentoo"),"brand"),FALSE,0);
    PACK(brand,named(label("Heritage"),"heritage-name"),FALSE,0);
    PACK(outer,brand,FALSE,0);
    PACK(outer,body,TRUE,0);
    Widget *left=named(V(4),"applications"),*right=named(V(1),"places");
    gtk_widget_set_size_request(left,242,-1);
    gtk_widget_set_size_request(right,180,-1);
    PACK(body,left,TRUE,0);
    PACK(body,right,FALSE,0);
    heading=named(label("Favorites"),"section");
    PACK(left,heading,FALSE,0);
    Widget *scroll=gtk_scrolled_window_new(NULL,NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll),GTK_POLICY_NEVER,GTK_POLICY_AUTOMATIC);
    gtk_widget_set_size_request(scroll,-1,244);
    list=gtk_list_box_new();
    ADD(scroll,list);
    PACK(left,scroll,TRUE,0);
    Widget *switcher=named(gtk_button_new_with_label("All applications  ›"),"allapps");
    gtk_label_set_xalign(GTK_LABEL(gtk_bin_get_child(GTK_BIN(switcher))),0);
    PACK(left,switcher,FALSE,0);
    search=gtk_search_entry_new();
    Widget *field=gtk_overlay_new();
    ADD(field,search);
    hint=named(label("Search installed apps"),"search-hint");
    gtk_widget_set_margin_start(hint,32);
    gtk_overlay_add_overlay(GTK_OVERLAY(field),hint);
    gtk_overlay_set_overlay_pass_through(GTK_OVERLAY(field),hint,TRUE);
    gtk_entry_set_input_hints(GTK_ENTRY(search),GTK_INPUT_HINT_NO_SPELLCHECK);
    PACK(left,field,FALSE,0);
    profile(overlay,right);
    shortcut(right,"Home","home","user-home",NULL,HOME);
    const char *dirs[]={"Documents","Downloads","Pictures"};
    const char *icons[]={"folder-documents","folder-download","folder-pictures"};
    GUserDirectory kinds[]={G_USER_DIRECTORY_DOCUMENTS,G_USER_DIRECTORY_DOWNLOAD,G_USER_DIRECTORY_PICTURES};
    for(int i=0;i<3;i++) {
        const char *path=g_get_user_special_dir(kinds[i]);
        g_autofree char *fallback=g_build_filename(HOME,dirs[i],NULL);
        shortcut(right,dirs[i],dirs[i],icons[i],NULL,path?path:fallback);
    }
    shortcut(right,"File system","root","drive-harddisk",NULL,"/");
    PACK(right,gtk_separator_new(GTK_ORIENTATION_HORIZONTAL),FALSE,2);
    PACK(right,named(label("Quick settings"),"quick"),FALSE,0);
    shortcut(right,"Network","globe","network-wireless","nm-connection-editor",NULL);
    shortcut(right,"Sound","speaker","audio-volume-high","pavucontrol",NULL);
    shortcut(right,"Display","monitor","video-display","arandr",NULL);
    shortcut(right,"Appearance","gear","preferences-desktop-theme","lxappearance",NULL);
    PACK(right,gtk_separator_new(GTK_ORIENTATION_HORIZONTAL),FALSE,3);
    shortcut(right,"System Settings","gear","preferences-system","@settings",NULL);


    Widget *footer=named(H(7),"footer");
    status=named(label(""),"status");
    gtk_label_set_line_wrap(GTK_LABEL(status),TRUE);
    gtk_label_set_max_width_chars(GTK_LABEL(status),23);
    Widget *ask=H(5);
    ADD(ask,image("larry-face","help-browser",19));
    ADD(ask,label("Ask Larry"));
    PACK(footer,named(button(ask,"Ask Larry",G_CALLBACK(perform),"@Help"),"ask"),FALSE,0);
    PACK(footer,status,TRUE,0);
    PACK(footer,button(image("power","system-shutdown",16),"Power",G_CALLBACK(perform),"@power"),FALSE,0);
    PACK(footer,button(label("Lock"),NULL,G_CALLBACK(perform),"i3lock -c 101010"),FALSE,0);
    PACK(footer,button(label("End session"),NULL,G_CALLBACK(logout),NULL),FALSE,0);
    PACK(outer,footer,FALSE,0);
    ON(list,"row-activated",activate,NULL);
    ON(search,"changed",populate,NULL);
    ON(search,"key-press-event",browse,NULL);
    ON(search,"activate",enter,NULL);
    ON(switcher,"clicked",toggle,NULL);
    ON(menu,"key-press-event",key,NULL);
    gtk_widget_add_events(menu,GDK_BUTTON_PRESS_MASK);
    ON(menu,"button-press-event",outside,NULL);
    populate(NULL,NULL);
    gtk_widget_show_all(menu);
    GtkAllocation allocation;
    gtk_widget_get_allocation(menu,&allocation);
    clip_glass(menu,&allocation,NULL);
    g_signal_connect_after(menu,"size-allocate",G_CALLBACK(clip_glass),NULL);
    gtk_widget_grab_focus(search);
    GdkRectangle m=area();
    int width,height;
    gtk_window_get_size(GTK_WINDOW(menu),&width,&height);
    gtk_window_move(GTK_WINDOW(menu),m.x+9,MAX(m.y+6,m.y+m.height-height-80));
    seat=gdk_display_get_default_seat(gdk_display_get_default());
    grabbed=gdk_seat_grab(seat,gtk_widget_get_window(menu),GDK_SEAT_CAPABILITY_ALL,TRUE,NULL,NULL,NULL,NULL)==GDK_GRAB_SUCCESS;
    if(!grabbed) gdk_window_focus(gtk_widget_get_window(menu),GDK_CURRENT_TIME);
}
