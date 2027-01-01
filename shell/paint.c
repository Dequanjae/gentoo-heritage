#include "heritage.h"
// Skin primitives. All dimensions are in X11 pixels.
Box inset(Box b,int n) {
    return (Box){b.x+n,b.y+n,b.w-2*n,b.h-2*n};
}
void rounded(cairo_t *c,Box b,double r) {
    double x=b.x+.5,y=b.y+.5,w=b.w-1,h=b.h-1;
    cairo_new_sub_path(c);
    cairo_arc(c,x+w-r,y+r,r,-G_PI_2,0);
    cairo_arc(c,x+w-r,y+h-r,r,0,G_PI_2);
    cairo_arc(c,x+r,y+h-r,r,G_PI_2,G_PI);
    cairo_arc(c,x+r,y+r,r,G_PI,3*G_PI_2);
    cairo_close_path(c);
}
void color(cairo_t *c,unsigned rgb,double alpha) {
    cairo_set_source_rgba(c,(rgb>>16)/255.,((rgb>>8)&255)/255.,(rgb&255)/255.,alpha);
}
void stop(cairo_pattern_t *p,double at,unsigned rgb,double alpha) {
    cairo_pattern_add_color_stop_rgba(p,at,(rgb>>16)/255.,((rgb>>8)&255)/255.,(rgb&255)/255.,alpha);
}
void bevel(cairo_t *c,Box b,int radius,unsigned top,unsigned bottom,unsigned edge,double alpha) {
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
void type(cairo_t *c,Box b,const char *text,int px,gboolean bold,gboolean center,unsigned rgb) {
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
void paint_icon(cairo_t *c,Box b,GdkPixbuf *p) {
    int x=b.x+(b.w-gdk_pixbuf_get_width(p))/2,y=b.y+(b.h-gdk_pixbuf_get_height(p))/2;
    source_pixbuf(c,p,x,y);
    cairo_paint(c);
}
void icon(cairo_t *c,Box b,const char *key,const char *fallback,GIcon *gio,int size) {
    static GHashTable *cache;
    if(!cache) cache=g_hash_table_new_full(g_str_hash,g_str_equal,g_free,g_object_unref);
    if(g_hash_table_size(cache)>384) g_hash_table_remove_all(cache);
    g_autofree char *spec=gio?g_icon_to_string(gio):NULL;
    g_autofree char *id=g_strdup_printf("%d:%s:%s",size,key?key:"",spec?spec:fallback?fallback:"");
    GdkPixbuf *p=g_hash_table_lookup(cache,id);
    if(!p) {
        if(gio && G_IS_FILE_ICON(gio)) {
            g_autofree char *path=g_file_get_path(g_file_icon_get_file(G_FILE_ICON(gio)));
            if(path) p=gdk_pixbuf_new_from_file_at_scale(path,size,size,TRUE,NULL);
        } else if(gio && G_IS_THEMED_ICON(gio)) {
            fallback=g_themed_icon_get_names(G_THEMED_ICON(gio))[0];
        }
        if(!p) p=pix(key,fallback,size);
        g_hash_table_insert(cache,g_steal_pointer(&id),p);
    }
    paint_icon(c,b,p);
}
Box offset(Box b,int x) { return (Box){b.x+x,b.y,b.w-x,b.h}; }
void source_pixbuf(cairo_t *c,GdkPixbuf *p,int x,int y) {
    int w=gdk_pixbuf_get_width(p),h=gdk_pixbuf_get_height(p),n=gdk_pixbuf_get_n_channels(p);
    cairo_surface_t *s=cairo_image_surface_create(CAIRO_FORMAT_ARGB32,w,h);
    for(int j=0;j<h;j++) {
        const guint8 *src=gdk_pixbuf_read_pixels(p)+j*gdk_pixbuf_get_rowstride(p);
        guint32 *dst=(guint32 *)(cairo_image_surface_get_data(s)+j*cairo_image_surface_get_stride(s));
        for(int i=0;i<w;i++,src+=n) {
            guint a=n==4?src[3]:255;
            dst[i]=a<<24 | (src[0]*a/255)<<16 | (src[1]*a/255)<<8 | src[2]*a/255;
        }
    }
    cairo_surface_mark_dirty(s);
    cairo_set_source_surface(c,s,x,y);
    cairo_surface_destroy(s);
}
void lines(cairo_t *c,Box b,const char *text,int size,unsigned rgb) {
    g_autoptr(PangoLayout) p=pango_cairo_create_layout(c);
    PangoFontDescription *f=pango_font_description_from_string("DejaVu Sans");
    pango_font_description_set_absolute_size(f,size*PANGO_SCALE);
    pango_layout_set_font_description(p,f);
    pango_font_description_free(f);
    pango_layout_set_width(p,b.w*PANGO_SCALE);
    pango_layout_set_height(p,b.h*PANGO_SCALE);
    pango_layout_set_wrap(p,PANGO_WRAP_WORD_CHAR);
    pango_layout_set_ellipsize(p,PANGO_ELLIPSIZE_END);
    pango_layout_set_text(p,text,-1);
    color(c,rgb,1);
    cairo_move_to(c,b.x,b.y);
    pango_cairo_show_layout(c,p);
}
