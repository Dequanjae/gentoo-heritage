#define _POSIX_C_SOURCE 200809L
#include "images.h"
#include <gio/gio.h>
#include <glib/gstdio.h>
#include <unistd.h>
#include <math.h>
#include <webp/decode.h>
#include <webp/encode.h>
#define NANOSVG_IMPLEMENTATION
#define NANOSVG_ALL_COLOR_KEYWORDS
#include "../vendor/nanosvg/nanosvg.h"
#define NANOSVGRAST_IMPLEMENTATION
#include "../vendor/nanosvg/nanosvgrast.h"

HeritageImage *hi_blank(int w,int h) {
    HeritageImage *im=g_new0(HeritageImage,1);
    im->w=w;
    im->h=h;
    im->rgba=g_malloc0_n((gsize)w*h,4);
    return im;
}

void hi_free(gpointer data) {
    HeritageImage *im=data;
    if(!im) return;
    if(im->destroy) im->destroy(im->texture);
    g_free(im->rgba);
    g_free(im->path);
    g_free(im);
}

static gint64 nanos(struct timespec t) {
    return (gint64)t.tv_sec*1000000000+t.tv_nsec;
}

gboolean hi_current(const HeritageImage *im) {
    GStatBuf st;
    return im && (!im->path || (!g_stat(im->path,&st) && im->inode==st.st_ino &&
        im->modified==nanos(st.st_mtim) && im->changed==nanos(st.st_ctim)));
}

static HeritageImage *fit(double w,double h,int size) {
    double scale=size/MAX(w,h);
    return hi_blank(MAX(1,(int)round(w*scale)),MAX(1,(int)round(h*scale)));
}

// X11 supplies straight ARGB in the low 32 bits of each unsigned long.
HeritageImage *hi_native(const unsigned long *pixels,int w,int h,int size) {
    WebPPicture pic;
    if(!WebPPictureInit(&pic)) return NULL;
    pic.width=w;
    pic.height=h;
    pic.use_argb=1;
    if(!WebPPictureAlloc(&pic)) return NULL;
    for(int y=0;y<h;y++)
        for(int x=0;x<w;x++) pic.argb[y*pic.argb_stride+x]=pixels[y*w+x];
    HeritageImage *im=fit(w,h,size);
    if(!WebPPictureRescale(&pic,im->w,im->h)) {
        g_clear_pointer(&im,hi_free);
    } else {
        guint8 *dst=im->rgba;
        for(int y=0;y<im->h;y++)
            for(int x=0;x<im->w;x++) {
                guint32 p=pic.argb[y*pic.argb_stride+x];
                *dst++=p>>16; *dst++=p>>8; *dst++=p; *dst++=p>>24;
            }
    }
    WebPPictureFree(&pic);
    return im;
}

static HeritageImage *decode(const guint8 *bytes,gsize len,int size) {
    WebPDecoderConfig cfg;
    if(!WebPInitDecoderConfig(&cfg) ||
       WebPGetFeatures(bytes,len,&cfg.input)!=VP8_STATUS_OK) return NULL;
    HeritageImage *im=fit(cfg.input.width,cfg.input.height,size);
    cfg.options.use_scaling=1;
    cfg.options.scaled_width=im->w;
    cfg.options.scaled_height=im->h;
    cfg.output.colorspace=MODE_RGBA;
    cfg.output.is_external_memory=1;
    cfg.output.u.RGBA.rgba=im->rgba;
    cfg.output.u.RGBA.stride=4*im->w;
    cfg.output.u.RGBA.size=(gsize)4*im->w*im->h;
    if(WebPDecode(bytes,len,&cfg)!=VP8_STATUS_OK) g_clear_pointer(&im,hi_free);
    WebPFreeDecBuffer(&cfg.output);
    return im;
}

static HeritageImage *vector_image(char *data,int size) {
    NSVGimage *svg=nsvgParse(data,"px",96);
    if(!svg) return NULL;
    HeritageImage *im=NULL;
    if(svg->shapes && isfinite(svg->width) && isfinite(svg->height) &&
       svg->width>0 && svg->height>0) {
        NSVGrasterizer *r=nsvgCreateRasterizer();
        if(r) {
            im=fit(svg->width,svg->height,size);
            nsvgRasterize(r,svg,0,0,size/MAX(svg->width,svg->height),
                          im->rgba,im->w,im->h,4*im->w);
            nsvgDeleteRasterizer(r);
        }
    }
    nsvgDelete(svg);
    return im;
}

static HeritageImage *read_cache(const char *path,int size) {
    g_autofree char *data=NULL;
    gsize len;
    if(!g_file_get_contents(path,&data,&len,NULL)) return NULL;
    return decode((guint8 *)data,len,size);
}

// Hash the actual source, including when an update preserves timestamps.
// Encode the same snapshot into a private temporary file before publishing.
static HeritageImage *png_icon(const char *data,gsize len,int size) {
    g_autofree char *dir=g_build_filename(g_get_home_dir(),".cache","shell",NULL);
    if(g_mkdir_with_parents(dir,0700)) return NULL;
    g_autofree char *key=g_compute_checksum_for_data(G_CHECKSUM_SHA256,(const guint8 *)data,len);
    g_autofree char *path=g_strdup_printf("%s/%s.webp",dir,key);
    HeritageImage *im=read_cache(path,size);
    if(im) return im;
    g_autofree char *tmp=g_build_filename(dir,".convert-XXXXXX",NULL);
    int fd=g_mkstemp(tmp);
    if(fd<0) return NULL;
    close(fd);
    g_autoptr(GError) error=NULL;
    g_autoptr(GBytes) input=g_bytes_new_static(data,len);
    g_autoptr(GSubprocess) proc=g_subprocess_new(G_SUBPROCESS_FLAGS_STDIN_PIPE,&error,
        "cwebp","-quiet","-lossless","-exact","-o",tmp,"--","-",NULL);
    if(proc && g_subprocess_communicate(proc,input,NULL,NULL,NULL,&error) &&
       g_subprocess_get_successful(proc)) {
        im=read_cache(tmp,size);
        if(im && g_rename(tmp,path)) g_warning("Cannot cache %s",path);
    }
    if(error) g_warning("PNG conversion failed: %s",error->message);
    g_unlink(tmp);
    return im;
}

HeritageImage *hi_load(const char *path,int size) {
    GStatBuf st;
    g_autofree char *data=NULL;
    gsize len;
    if(size<1 || size>8192 || g_stat(path,&st) || !S_ISREG(st.st_mode) ||
       st.st_size>64*1024*1024 || !g_file_get_contents(path,&data,&len,NULL)) return NULL;
    HeritageImage *im=NULL;
    if(len>=8 && !memcmp(data,"\211PNG\r\n\032\n",8))
        im=png_icon(data,len,size);
    else if(len>=12 && !memcmp(data,"RIFF",4) && !memcmp(data+8,"WEBP",4))
        im=decode((guint8 *)data,len,size);
    else if(strstr(data,"<svg")) im=vector_image(data,size);
    if(im) {
        im->path=g_strdup(path);
        im->inode=st.st_ino;
        im->modified=nanos(st.st_mtim);
        im->changed=nanos(st.st_ctim);
    }
    return im;
}

HeritageImage *hi_system_icon(const char *name,int size) {
    if(!name || !*name || strchr(name,'/')) return NULL;
    const char *themes[]={"hicolor","Adwaita"};
    const char *dirs[]={"apps","status","devices","actions","places","mimetypes"};
    const char *sizes[]={"scalable","32x32","48x48","24x24","16x16","64x64","128x128","256x256"};
    const char *ext[]={"webp","svg","png"};
    for(unsigned i=0;i<G_N_ELEMENTS(themes);i++)
    for(unsigned j=0;j<G_N_ELEMENTS(sizes);j++)
    for(unsigned k=0;k<G_N_ELEMENTS(dirs);k++) {
        g_autofree char *dir=g_build_filename("/usr/share/icons",themes[i],sizes[j],dirs[k],NULL);
        if(!g_file_test(dir,G_FILE_TEST_IS_DIR)) continue;
        for(unsigned e=0;e<G_N_ELEMENTS(ext);e++) {
            g_autofree char *path=g_strdup_printf("%s/%s.%s",dir,name,ext[e]);
            HeritageImage *im=hi_load(path,size);
            if(im) return im;
        }
    }
    for(unsigned e=0;e<G_N_ELEMENTS(ext);e++) {
        g_autofree char *path=g_strdup_printf("/usr/share/pixmaps/%s.%s",name,ext[e]);
        HeritageImage *im=hi_load(path,size);
        if(im) return im;
    }
    return NULL;
}
