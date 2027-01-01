#pragma once
#include <gtk/gtk.h>
#include <glib/gstdio.h>
#include <string.h>

typedef GtkWidget Widget;
typedef struct { const char *title, *key, *fallback, *command; } App;
extern const App favorites[9];
extern char *base, *prefs;
extern Widget *dock, *badge, *pins;
#define ADD(p,c) gtk_container_add(GTK_CONTAINER(p),c)
#define PACK(p,c,e,pad) gtk_box_pack_start(GTK_BOX(p),c,e,e,pad)
#define ON(w,s,f,d) g_signal_connect(w,s,G_CALLBACK(f),d)
#define V(n) gtk_box_new(GTK_ORIENTATION_VERTICAL,n)
#define H(n) gtk_box_new(GTK_ORIENTATION_HORIZONTAL,n)
#define HOME (g_get_home_dir())

Widget *named(Widget *,const char *);
Widget *label(const char *);
Widget *button(Widget *,const char *,GCallback,gpointer);
Widget *image(const char *,const char *,int);
void glass_region(cairo_region_t *,int,int,int,int,int);
Widget *glass(const char *,GtkWindowType);
GdkPixbuf *pix(const char *,const char *,int);
GdkRectangle area(void);
void clear_box(Widget *);
void message(const char *);
gboolean run(const char *,const char *);
void perform(Widget *,gpointer);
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
