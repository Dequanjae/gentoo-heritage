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
static View popup;
int unread,npins;
guint pin_ids[3];
static gboolean toast,helping;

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
    drop(&popup);
}
static gboolean expire(gpointer unused) {
    timer=0;
    hide();
    return G_SOURCE_REMOVE;
}
static void panel(Notice *,gboolean,gboolean);
void open_pin(guint id) { panel(lookup(id),FALSE,FALSE); }
static void refresh(void) {
    unread=npins=0;
    for(GList *p=items;p;p=p->next) {
        Notice *n=p->data;
        if(n->unread) unread++;
        if(n->pinned && npins<3) pin_ids[npins++]=n->id;
    }
    redraw(&dock);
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
static void action(View *v,int id) {
    if(id==0) {larry("Show");return;}
    if(id==4) {larry("Help");return;}
    if(id==5) {hide();return;}
    Notice *n=lookup(visible);
    if(!n) return;
    switch(id) {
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
static void draw_panel(View *v,Canvas *c) {
    Notice *n=lookup(visible);
    Box body={0,0,v->width,v->height};
    if(toast && n) {
        bevel(c,body,4,0x54595e,0x080a0c,0xffffff,.9);
        Box cells[2];
        grid((Box){47,6,v->width-56,52},cells,1,2,0);
        icon(c,(Box){6,0,38,v->height},!strcmp(n->icon,"network-wired")?"monitor":
            !strcmp(n->icon,"network-wireless")?"signal":NULL,n->icon,NULL,26);
        type(c,cells[0],n->summary,12,TRUE,FALSE,0xffffff);
        lines(c,cells[1],n->body,10,0xffffff);
        add_hit(v,body,0);
        return;
    }
    icon(c,(Box){0,0,78,v->height},"larry","dialog-information",NULL,72);
    bevel(c,offset(body,78),9,0xffffff,0xe5eaf1,0x536272,1);
    type(c,(Box){90,6,v->width-100,24},helping?"Ask Larry":n?n->summary:"No notifications",13,TRUE,FALSE,0x171e27);
    lines(c,(Box){90,32,v->width-100,80},helping?
        "Super + E opens Home. Super + Enter starts st. Right-click the panel for settings and power.":n?n->body:"",12,0x263342);
    Box bar[3];
    if(n && !helping) {
        grid((Box){88,117,v->width-99,25},bar,3,1,4);
        button(v,c,bar[0],1,n->pinned?"Unpin":"Pin");
        button(v,c,bar[1],2,"Dismiss");
        button(v,c,bar[2],3,"Next");
    }
    grid((Box){88,v->height-33,v->width-99,25},bar,2,1,4);
    button(v,c,bar[0],4,"Ask Larry");
    button(v,c,bar[1],5,"Close");
}
static void panel(Notice *n,gboolean automatic,gboolean help) {
    hide();
    if(!n && items && !help) n=items->data;
    toast=automatic; helping=help;
    if(n) {
        visible=n->id;
        if(!automatic) n->unread=FALSE;
        if(automatic && n->timeout)
            timer=g_timeout_add(n->timeout<0?5500:MAX(n->timeout,1000),expire,NULL);
    }
    refresh();
    Box m=area();
    int w=automatic?244:360,h=automatic?66:n?182:148;
    popup=(View){.draw=draw_panel,.click=action,.close=hide};
    show(&popup,"Larry","_NET_WM_WINDOW_TYPE_NOTIFICATION",(Box){m.x+m.w-w-12,m.y+m.h-h-68,w,h});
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

void reflow_larry(void) {
    if(!popup.id) return;
    Box m=area();
    XMoveWindow(display,popup.id,m.x+m.w-popup.width-12,m.y+m.h-popup.height-68);
}
