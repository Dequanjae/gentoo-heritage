#pragma once
#include <gio/gio.h>
#include <glib/gstdio.h>
#include "images.h"
#include <X11/Xft/Xft.h>
#include <X11/extensions/Xrender.h>
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/keysym.h>
#include <string.h>
#include "launcher_layout.h"

typedef struct {
    Pixmap pixmap,background;
    XftDraw *text;
    Picture dest;
    GC copy;
    int width,height;
} Canvas;
typedef struct {
    XFixed positions[8];
    XRenderColor colors[8];
    int count;
} Gradient;
typedef struct View View;
struct View {
    Window id;
    Canvas canvas;
    XIC ic;
    int width,height,hover,pressed,selected;
    Box hit[128];
    int count;
    void (*draw)(View *,Canvas *);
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
void shape(View *,GArray *);
void grab(View *);
void add_hit(View *,Box,int);
void button(View *,Canvas *,Box,int,const char *);
void grid(Box,Box *,int,int,int);
void icon(Canvas *,Box,const char *,const char *,GIcon *,int);
void paint_icon(Canvas *,Box,HeritageImage *);
void dock_art(Canvas *,Box,HeritageImage *,gboolean);
Box inset(Box,int);
Box offset(Box,int);
void fill(Canvas *,Box,unsigned,double);
void stop(Gradient *,double,unsigned,double);
void linear(Canvas *,Box,int,Gradient *,int,int,int,int);
void border(Canvas *,Box,int,unsigned,double);
void entry_text(Canvas *,Box,const char *,int,int);
void bevel(Canvas *,Box,int,unsigned,unsigned,unsigned,double);
void type(Canvas *,Box,const char *,int,gboolean,gboolean,unsigned);
void lines(Canvas *,Box,const char *,int,unsigned);
void perform(const char *);
#define HOME (g_get_home_dir())
typedef struct { const char *title, *key, *fallback, *command; } App;
extern const App favorites[2];
extern char *base, *prefs;
void glass_region(GArray *,int,int,int,int,int);
HeritageImage *pix(const char *,const char *,int);
void message(const char *);
gboolean run(const char *,const char *);
const char *resolve(const char *);
gboolean artwork_current(HeritageImage *);
void dock_hover(int previous);
void start_dock(void);
void start_inbox(void);
void start_wallpaper(void);
void show_menu(void);
void dismiss_menu(void);
void show_settings(gboolean);
void settings_page(int);
void end_session(void);
void larry(const char *);
void menu_error(const char *);
gboolean browser(gboolean);
void refresh_tasks(void);
gboolean paint_wallpaper(const char *path);

void session_defaults(void);
void reflow_dock(void);
void reflow_larry(void);
void settings_changed(gboolean resized);
void display_panel(View *,Canvas *);
void display_action(View *,int);
void display_refresh(void);
void display_cancel(void);
