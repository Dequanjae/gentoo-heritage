#include <X11/Xutil.h>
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
static View menu;
static GString *query;
static int caret,anchor;
static Layout ui;
static gboolean all,armed;
static char *username,*error_text,*browser_name;
static GdkPixbuf *avatar;
static GList *apps;
static GPtrArray *results;
static int selected,first,hover,focus,pressed;


void dismiss_menu(void) {
    if(!menu.id) return;
    drop(&menu);
    g_string_free(query,TRUE);
    g_clear_pointer(&username,g_free);
    g_clear_pointer(&browser_name,g_free);
    g_clear_pointer(&error_text,g_free);
    g_clear_object(&avatar);
    g_clear_pointer(&results,g_ptr_array_unref);
    g_list_free_full(apps,g_object_unref);
    apps=NULL;
}
void menu_error(const char *text) {
    if(!menu.id) { message(text); return; }
    g_free(error_text);
    error_text=g_strdup(text);
    redraw(&menu);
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
static gboolean searching(void) { return *query->str!=0; }
static gboolean favorites_mode(void) { return !all && !searching(); }
static int count(void) { return favorites_mode()?(int)G_N_ELEMENTS(order):(int)results->len; }
static gint compare(gconstpointer a,gconstpointer b) {
    return g_utf8_collate(g_app_info_get_display_name((GAppInfo *)a),g_app_info_get_display_name((GAppInfo *)b));
}
static void populate(void) {
    if(!menu.id) return;
    g_clear_pointer(&error_text,g_free);
    selected=first=0;
    hover=focus=pressed=-1;
    armed=FALSE;
    g_ptr_array_set_size(results,0);
    if(!favorites_mode()) {
        if(!apps) apps=g_list_sort(g_app_info_get_all(),compare);
        g_autofree char *term=g_utf8_casefold(query->str,-1);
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
    redraw(&menu);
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
    if(places[i].command) { perform(places[i].command); return; }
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
        g_string_truncate(query,0); caret=anchor=0;
        populate();
        break;
    case ASK: perform("@Help"); break;
    case POWER: perform("@power"); break;
    case LOCK: run("i3lock -c 101010",NULL); break;
    case EXIT_SESSION:
        if(armed) run("xdotool sleep 0.2 key --clearmodifiers super+shift+e",NULL);
        else { armed=TRUE; menu_error("Save your work first"); }
        break;
    }
}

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
static void search_box(cairo_t *);
static void draw(View *w,cairo_t *c) {
    cairo_save(c);
    cairo_set_operator(c,CAIRO_OPERATOR_CLEAR);
    cairo_paint(c);
    cairo_set_operator(c,CAIRO_OPERATOR_OVER);
    backdrop(c);
    applications(c);
    search_box(c);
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
}
static void select_index(int next) {
    if(!count()) return;
    selected=CLAMP(next,0,count()-1);
    first=CLAMP(first,MAX(0,selected-ui.rows+1),selected);
    hover=focus=-1;
    redraw(&menu);
}
static gboolean key(KeySym sym,unsigned state) {
    static const int sequence[]={-1,SWITCH,PLACE_FIRST,PLACE_FIRST+1,PLACE_FIRST+2,PLACE_FIRST+3,
        PLACE_FIRST+4,PLACE_FIRST+5,PLACE_FIRST+6,PLACE_FIRST+7,PLACE_FIRST+8,PLACE_LAST,ASK,POWER,LOCK,EXIT_SESSION};
    switch(sym) {
    case XK_Escape: dismiss_menu(); break;
    case XK_Down: select_index(selected+1); break;
    case XK_Up: select_index(selected-1); break;
    case XK_Page_Up: select_index(selected-ui.rows); break;
    case XK_Page_Down: select_index(selected+ui.rows); break;
    case XK_Tab: case XK_ISO_Left_Tab: {
        int n=G_N_ELEMENTS(sequence),pos=0;
        for(int i=0;i<n;i++) if(sequence[i]==focus) pos=i;
        focus=sequence[(pos+((state&ShiftMask)?n-1:1))%n];
        hover=-1;
        redraw(&menu);
        break;
    }
    case XK_Return: case XK_KP_Enter:
        if(focus<0) launch(selected);
        else activate(focus);
        break;
    default: return FALSE;
    }
    return TRUE;
}
static int shift;
static void search_box(cairo_t *c) {
    Box b=ui.box[SEARCH];
    bevel(c,b,3,0xffffff,0xffffff,0x519bd1,1);
    type(c,(Box){b.x,b.y,24,b.h},"⌕",19,TRUE,TRUE,0x475968);
    b=offset(b,24);
    if(!query->len) type(c,b,"Search installed apps",11,FALSE,FALSE,0x7c848e);
    cairo_save(c);
    cairo_rectangle(c,b.x,b.y,b.w-4,b.h);
    cairo_clip(c);
    g_autoptr(PangoLayout) layout=pango_cairo_create_layout(c);
    PangoFontDescription *font=pango_font_description_from_string("DejaVu Sans 12px");
    pango_layout_set_font_description(layout,font);
    pango_font_description_free(font);
    pango_layout_set_single_paragraph_mode(layout,TRUE);
    pango_layout_set_text(layout,query->str,-1);
    PangoRectangle pos;
    pango_layout_get_cursor_pos(layout,caret,&pos,NULL);
    int cursor=PANGO_PIXELS(pos.x);
    shift=MAX(0,cursor-b.w+10);
    int x=b.x+1-shift;
    if(anchor!=caret) {
        PangoAttrList *attrs=pango_attr_list_new();
        PangoAttribute *bg=pango_attr_background_new(0x9999,0xcccc,0xeeee);
        bg->start_index=MIN(anchor,caret);
        bg->end_index=MAX(anchor,caret);
        pango_attr_list_insert(attrs,bg);
        pango_layout_set_attributes(layout,attrs);
        pango_attr_list_unref(attrs);
    }
    color(c,0x192637,1);
    cairo_move_to(c,x,b.y+(b.h-PANGO_PIXELS(pos.height))/2);
    pango_cairo_show_layout(c,layout);
    cairo_rectangle(c,x+cursor,b.y+5,1,b.h-10);
    cairo_fill(c);
    cairo_restore(c);
}
static void replace(const char *s) {
    if(!g_utf8_validate(s,-1,NULL) || strlen(s)>1024) return;
    int pos=MIN(caret,anchor);
    if(query->len-abs(caret-anchor)+strlen(s)>1024) return;
    g_string_erase(query,pos,abs(caret-anchor));
    g_string_insert(query,pos,s);
    anchor=caret=pos+strlen(s);
    populate();
}
static void edit(XKeyEvent *e) {
    KeySym sym=None;
    char buf[128];
    Status status=0;
    int len=menu.ic?Xutf8LookupString(menu.ic,e,buf,sizeof(buf)-1,&sym,&status):
        XLookupString(e,buf,sizeof(buf)-1,&sym,NULL);
    if(status==XBufferOverflow || len<0 || len>=(int)sizeof(buf)) return;
    buf[len]=0;
    if(key(sym,e->state)) return;
    if((e->state&ControlMask) && (sym==XK_v || sym==XK_V)) {
        XConvertSelection(display,XInternAtom(display,"CLIPBOARD",False),XInternAtom(display,"UTF8_STRING",False),
            XInternAtom(display,"HERITAGE_PASTE",False),menu.id,e->time);
        return;
    }
    int prev=caret?g_utf8_prev_char(query->str+caret)-query->str:0;
    int next=caret<(int)query->len?g_utf8_next_char(query->str+caret)-query->str:caret;
    if((e->state&ControlMask) && (sym==XK_a || sym==XK_A)) { anchor=0; caret=query->len; }
    else if(sym==XK_Delete || sym==XK_BackSpace) {
        if(caret==anchor) anchor=sym==XK_Delete?next:prev;
        replace("");
    } else if(sym==XK_Left || sym==XK_Right || sym==XK_End || sym==XK_Home) {
        caret=sym==XK_Left?prev:sym==XK_Right?next:sym==XK_Home?0:(int)query->len;
        if(!(e->state&ShiftMask)) anchor=caret;
    } else if(len && !(e->state&(ControlMask|Mod1Mask)) && (unsigned char)buf[0]>=32) replace(buf);
    redraw(&menu);
}
static void events(View *v,XEvent *e) {
    if(e->type==KeyPress) { edit(&e->xkey); return; }
    if(e->type==SelectionNotify && e->xselection.property==XInternAtom(display,"HERITAGE_PASTE",False)) {
        Atom actual; int fmt; unsigned long n,rest;
        unsigned char *p=NULL;
        if(XGetWindowProperty(display,v->id,e->xselection.property,0,256,True,XInternAtom(display,"UTF8_STRING",False),
           &actual,&fmt,&n,&rest,&p)==Success && p && fmt==8 && !rest) replace(g_strdelimit((char *)p,"\r\n\t",' '));
        if(p) XFree(p);
    }
    if(e->type==MotionNotify) {
        int id=launcher_hit(&ui,e->xmotion.x,e->xmotion.y);
        if(id!=hover) {
            hover=id;
            if(id>=APP_FIRST && first+id-APP_FIRST<count()) selected=first+id-APP_FIRST;
            redraw(v);
        }
    }
    if(e->type!=ButtonPress && e->type!=ButtonRelease) return;
    int id=launcher_hit(&ui,e->xbutton.x,e->xbutton.y);
    unsigned btn=e->xbutton.button;
    if((btn==4 || btn==5) && e->type==ButtonPress && count()>ui.rows) {
        first=CLAMP(first+(btn==4?-3:3),0,count()-ui.rows);
        selected=CLAMP(selected,first,first+ui.rows-1);
        redraw(v);
    }
    if(btn!=1) return;
    if(e->type==ButtonPress) pressed=id;
    else if(id==SEARCH) { focus=-1; anchor=0; caret=query->len; redraw(v); }
    else if(pressed==id && id>=0) { pressed=-1; activate(id); }
}
void show_menu(void) {
    if(menu.id) { dismiss_menu(); return; }
    Box m=area();
    if(!launcher_layout(&ui,MIN(450,m.w-18),MIN(478,m.h-86))) {
        message("Screen too small for the launcher"); return;
    }
    all=armed=FALSE;
    selected=first=caret=anchor=0;
    pressed=hover=focus=-1;
    query=g_string_new("");
    results=g_ptr_array_new();
    profile();
    menu=(View){.draw=draw,.event=events,.close=dismiss_menu};
    show(&menu,"Heritage Launcher","_NET_WM_WINDOW_TYPE_POPUP_MENU",
         (Box){m.x+9,m.y+m.h-ui.height-80,ui.width,ui.height});
    cairo_region_t *r=cairo_region_create();
    Box a=ui.box[FRAME],b=ui.box[PROFILE];
    glass_region(r,a.x,a.y,a.w,a.h,9);
    glass_region(r,b.x,b.y,b.w,b.h,8);
    shape(&menu,r);
    cairo_region_destroy(r);
    grab(&menu);
}
