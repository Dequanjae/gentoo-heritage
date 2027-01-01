#pragma once
#include <gio/gio.h>
#include <glib/gstdio.h>
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <pango/pangocairo.h>
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/keysym.h>
#include <string.h>
#include "launcher_layout.h"

typedef struct View View;
struct View {
    Window id;
    XIC ic;
    int width,height,hover,pressed,selected;
    Box hit[128];
    int count;
    void (*draw)(View *,cairo_t *);
    void (*click)(View *,int);
    void (*event)(View *,XEvent *);
    void (*close)(void);
};
extern Display *display;
extern Window root;
extern View dock;
extern int unread,npins;
extern guint pin_ids[3];
void open_pin(guint);
void init_display(void);
Box area(void);
void show(View *,const char *,const char *,Box);
void title(View *,const char *);
void drop(View *);
void redraw(View *);
void shape(View *,cairo_region_t *);
void grab(View *);
void add_hit(View *,Box,int);
void button(View *,cairo_t *,Box,int,const char *);
void grid(Box,Box *,int,int,int);
void icon(cairo_t *,Box,const char *,const char *,GIcon *,int);
void paint_icon(cairo_t *,Box,GdkPixbuf *);
void source_pixbuf(cairo_t *,GdkPixbuf *,int,int);
Box inset(Box,int);
Box offset(Box,int);
void color(cairo_t *,unsigned,double);
void stop(cairo_pattern_t *,double,unsigned,double);
void rounded(cairo_t *,Box,double);
void bevel(cairo_t *,Box,int,unsigned,unsigned,unsigned,double);
void type(cairo_t *,Box,const char *,int,gboolean,gboolean,unsigned);
void lines(cairo_t *,Box,const char *,int,unsigned);
void perform(const char *);
#define HOME (g_get_home_dir())
typedef struct { const char *title, *key, *fallback, *command; } App;
extern const App favorites[9];
extern char *base, *prefs;
void glass_region(cairo_region_t *,int,int,int,int,int);
GdkPixbuf *pix(const char *,const char *,int);
void message(const char *);
gboolean run(const char *,const char *);
const char *resolve(const char *);
void start_dock(void);
void start_inbox(void);
void start_wallpaper(void);
void show_menu(void);
void dismiss_menu(void);
void show_settings(gboolean);
void larry(const char *);
void menu_error(const char *);
gboolean browser(gboolean);
void refresh_tasks(void);
