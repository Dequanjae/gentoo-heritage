#pragma once
#include <glib.h>

typedef struct {
    int w,h;
    guint8 *rgba;
    gpointer texture;
    GDestroyNotify destroy;
    char *path;
    gint64 modified,changed,check_after;
    guint64 inode;
} HeritageImage;

HeritageImage *hi_blank(int w,int h);
HeritageImage *hi_load(const char *path,int size);
HeritageImage *hi_native(const unsigned long *pixels,int w,int h,int size);
gboolean hi_current(const HeritageImage *image);
void hi_free(gpointer data);
HeritageImage *hi_system_icon(const char *name,int size);
