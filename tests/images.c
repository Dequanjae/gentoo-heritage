#include "images.h"
#include <glib/gstdio.h>

int main(void) {
    HeritageImage *exported=hi_system_icon("org.example.HeritageTest",24);
    g_assert(exported && exported->w==24 && exported->h==12);
    hi_free(exported);
    const char *path="app icon.png";
    HeritageImage *im=hi_load("test.svg",32);
    g_assert(im && im->w==32 && im->h==16 && im->rgba[0]==255);
    hi_free(im);
    unsigned long argb[]={0x80123456};
    im=hi_native(argb,1,1,1);
    g_assert(im && im->rgba[0]==0x12 && im->rgba[2]==0x56 && im->rgba[3]==128);
    hi_free(im);
    im=hi_load(path,4);
    g_assert(hi_current(im) && im->rgba[0]==255 && im->rgba[3]==128);


    g_autofree char *dir=g_build_filename(g_get_home_dir(),".cache","shell",NULL);
    g_autoptr(GDir) cache=g_dir_open(dir,0,NULL);
    g_assert(cache);
    const char *entry=g_dir_read_name(cache);
    g_assert(entry && g_str_has_suffix(entry,".webp"));
    g_autofree char *file=g_build_filename(dir,entry,NULL);
    g_assert(!g_dir_read_name(cache));
    GStatBuf before,after;
    g_assert(!g_stat(file,&before));
    HeritageImage *scaled=hi_load(path,16);
    g_assert(scaled && scaled->w==16 && scaled->h==8);
    hi_free(scaled);
    g_assert(!g_stat(file,&after) && before.st_ino==after.st_ino);
    HeritageImage *direct=hi_load(file,4);
    g_assert(direct && !memcmp(im->rgba,direct->rgba,4*4*2));
    hi_free(direct);
    g_assert(g_file_set_contents(file,"RIFFxxxxWEBP",-1,NULL));
    g_assert(!hi_load(file,4));
    HeritageImage *recovered=hi_load(path,4);
    g_assert(recovered && !memcmp(im->rgba,recovered->rgba,4*4*2));
    hi_free(recovered);
    g_assert(g_rename(path,"before.png")==0 && g_rename("blue.png",path)==0);
    g_assert(!hi_current(im));
    hi_free(im);
    im=hi_load(path,4);
    g_assert(im && im->rgba[2]==255 && im->rgba[3]==128);
    hi_free(im);
    g_assert(g_file_set_contents("broken.png","\211PNG\r\n\032\n",8,NULL));
    g_assert(!hi_load("broken.png",16));
    return 0;
}
