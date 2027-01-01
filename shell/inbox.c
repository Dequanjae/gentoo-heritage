#include "heritage.h"
#include "interfaces.h"

#define NOTICES "org.freedesktop.Notifications"
typedef struct {
    guint id;
    char *summary,*body,*icon;
    gboolean pinned,unread;
    gint timeout;
} Notice;
static GDBusConnection *bus;
static GList *items; // newest first
static guint serial,timer,visible;
static Widget *popup;

static Notice *lookup(guint id) {
    for(GList *p=items;p;p=p->next) {
        Notice *n=p->data;
        if(n->id==id) return n;
    }
    return NULL;
}
static void hide(void) {
    if(timer) g_source_remove(timer);
    timer=visible=0;
    g_clear_pointer(&popup,gtk_widget_destroy);
}
static void close_popup(Widget *w,gpointer data) { hide(); }
static gboolean expire(gpointer unused) {
    timer=0;
    hide();
    return G_SOURCE_REMOVE;
}
static void panel(Notice *,gboolean,gboolean);
static void open_pin(Widget *w,gpointer data) { panel(lookup(GPOINTER_TO_UINT(data)),FALSE,FALSE); }
static void refresh(void) {
    int count=0,shown=0;
    clear_box(pins);
    for(GList *p=items;p;p=p->next) {
        Notice *n=p->data;
        if(n->unread) count++;
        if(n->pinned && shown++<3)
            ADD(pins,button(image("notice",n->icon,18),n->summary,G_CALLBACK(open_pin),GUINT_TO_POINTER(n->id)));
    }
    gtk_widget_show_all(pins);
    g_autofree char *num=g_strdup_printf("%d",count);
    gtk_label_set_text(GTK_LABEL(badge),num);
    gtk_widget_set_visible(badge,count>0);
}
static void remove_notice(Notice *n,guint reason) {
    if(!n) return;
    if(visible==n->id) hide();
    items=g_list_remove(items,n);
    if(reason) g_dbus_connection_emit_signal(bus,NULL,"/org/freedesktop/Notifications",
        NOTICES,"NotificationClosed",g_variant_new("(uu)",n->id,reason),NULL);
    g_free(n->summary);
    g_free(n->body);
    g_free(n->icon);
    g_free(n);
}
static void action(Widget *w,gpointer data) {
    Notice *n=lookup(visible);
    if(!n) return;
    switch(GPOINTER_TO_INT(data)) {
    case 1: n->pinned=!n->pinned; break;
    case 2: remove_notice(n,2); n=NULL; break;
    case 3: {
        GList *link=g_list_find(items,n);
        n=link->next ? link->next->data : items->data;
        break;
    }
    }
    panel(n,FALSE,FALSE);
}
static void line(Widget *box,const char *text,int limit) {
    g_autofree char *shortened=g_utf8_substring(text,0,MIN(limit,g_utf8_strlen(text,-1)));
    Widget *l=label(shortened);
    gtk_label_set_line_wrap(GTK_LABEL(l),TRUE);
    gtk_label_set_line_wrap_mode(GTK_LABEL(l),PANGO_WRAP_WORD_CHAR);
    gtk_label_set_max_width_chars(GTK_LABEL(l),32);
    ADD(box,l);
}
static void panel(Notice *n,gboolean automatic,gboolean help) {
    hide();
    popup=glass("popup",GTK_WINDOW_POPUP);
    Widget *row=H(4),*box=named(V(5),"bubble");
    ADD(popup,row);
    if(automatic) named(box,"toast");
    if(!automatic) PACK(row,image("larry","dialog-information",72),FALSE,0);
    ADD(row,box);
    if(!n && items) n=items->data;
    if(help) {
        line(box,"Ask Larry",65);
        line(box,"Super + E opens XFE. Super + Enter starts st. Right-click the panel for settings and power.",185);
    } else if(n) {
        visible=n->id;
        if(!automatic) n->unread=FALSE;
        if(automatic) {
            Widget *toast=H(9),*text=V(3);
            const char *icon=!strcmp(n->icon,"network-wired")?"monitor":
                !strcmp(n->icon,"network-wireless")?"signal":NULL;
            PACK(toast,image(icon,n->icon,26),FALSE,0);
            line(text,n->summary,48);
            line(text,n->body,95);
            PACK(toast,text,TRUE,0);
            ADD(box,button(toast,"Open notifications",G_CALLBACK(perform),"@Show"));
        } else {
            line(box,n->summary,65);
            line(box,n->body,185);
            Widget *bar=H(4);
            const char *actions[]={n->pinned?"Unpin":"Pin","Dismiss","Next"};
            for(int i=0;i<3;i++) ADD(bar,button(label(actions[i]),NULL,G_CALLBACK(action),GINT_TO_POINTER(i+1)));
            ADD(box,bar);
        }
        if(automatic && n->timeout)
            timer=g_timeout_add(n->timeout<0?5500:MAX(n->timeout,1000),expire,NULL);
    } else line(box,"No notifications",65);
    if(!automatic) {
        Widget *bar=H(4);
        ADD(bar,button(label("Ask Larry"),NULL,G_CALLBACK(perform),"@Help"));
        ADD(bar,button(label("Close"),NULL,G_CALLBACK(close_popup),NULL));
        ADD(box,bar);
    }
    refresh();
    gtk_widget_show_all(popup);
    int width,height;
    gtk_window_get_size(GTK_WINDOW(popup),&width,&height);
    GdkRectangle m=area();
    gtk_window_move(GTK_WINDOW(popup),m.x+m.width-width-12,m.y+m.height-height-68);
}
void larry(const char *mode) {
    if(!strcmp(mode,"Show"))
        for(GList *p=items;p;p=p->next) ((Notice *)p->data)->unread=FALSE;
    panel(NULL,FALSE,!strcmp(mode,"Help"));
}
static guint receive(GVariant *args) {
    const char *app,*summary,*body,*icon;
    guint replaces;
    gint timeout;
    g_autoptr(GVariant) actions=NULL,hints=NULL;
    g_variant_get(args,"(&su&s&s&s@as@a{sv}i)",&app,&replaces,&icon,&summary,&body,&actions,&hints,&timeout);
    Notice *old=lookup(replaces),*n=g_new0(Notice,1);
    if(old) {
        n->id=old->id;
        n->pinned=old->pinned;
        remove_notice(old,0);
    } else {
        do { serial++; } while(!serial || lookup(serial));
        n->id=serial;
    }
    if(g_list_length(items)>=80) {
        GList *victim=g_list_last(items);
        while(victim && ((Notice *)victim->data)->pinned) victim=victim->prev;
        remove_notice(victim?victim->data:g_list_last(items)->data,1);
    }
    if(!*summary) summary=app;
    n->summary=g_utf8_substring(summary,0,MIN(120,g_utf8_strlen(summary,-1)));
    n->body=g_utf8_substring(body,0,MIN(700,g_utf8_strlen(body,-1)));
    n->icon=g_strdup(*icon && !strchr(icon,'/') && strlen(icon)<256?icon:"dialog-information");
    n->unread=TRUE;
    n->timeout=timeout;
    items=g_list_prepend(items,n);
    g_autofree char *quiet=g_build_filename(prefs,"quiet",NULL);
    if(g_file_test(quiet,G_FILE_TEST_EXISTS)) refresh();
    else panel(n,TRUE,FALSE);
    return n->id;
}
static void handle(GDBusConnection *c,const char *sender,const char *path,const char *iface,
                   const char *method,GVariant *args,GDBusMethodInvocation *call,gpointer data) {
    GVariant *reply=NULL;
    if(!strcmp(method,"Notify")) reply=g_variant_new("(u)",receive(args));
    else if(!strcmp(method,"GetServerInformation")) reply=g_variant_new("(ssss)","Larry","Gentoo Heritage","1.0","1.2");
    else if(!strcmp(method,"GetCapabilities")) reply=g_variant_new("(^as)",(const char *[]){"body",NULL});
    else if(!strcmp(method,"CloseNotification")) {
        guint id;
        g_variant_get(args,"(u)",&id);
        remove_notice(lookup(id),3);
        refresh();
    } else if(!strcmp(method,"Menu")) show_menu();
    else if(!strcmp(method,"Settings") || !strcmp(method,"Power")) {
        dismiss_menu();
        show_settings(!strcmp(method,"Power"));
    } else larry(method);
    g_dbus_method_invocation_return_value(call,reply);
}
static void lost(GDBusConnection *c,const char *name,gpointer data) {
    g_warning("Session service unavailable: %s",name);
}
void start_inbox(void) {
    static const GDBusInterfaceVTable vtable={.method_call=handle};
    g_autoptr(GError) err=NULL;
    bus=g_bus_get_sync(G_BUS_TYPE_SESSION,NULL,&err);
    if(!bus) g_error("%s",err->message);
    GDBusNodeInfo *node=g_dbus_node_info_new_for_xml(interfaces,&err);
    if(!node) g_error("%s",err->message);
    for(int i=0;node->interfaces[i];i++) {
        GDBusInterfaceInfo *info=node->interfaces[i];
        const char *path=!strcmp(info->name,NOTICES)?"/org/freedesktop/Notifications":"/org/gentoo/Heritage";
        if(!g_dbus_connection_register_object(bus,path,info,&vtable,NULL,NULL,&err)) g_error("%s",err->message);
        g_bus_own_name_on_connection(bus,info->name,G_BUS_NAME_OWNER_FLAGS_DO_NOT_QUEUE,NULL,lost,NULL,NULL);
    }
    g_dbus_node_info_unref(node);
}
