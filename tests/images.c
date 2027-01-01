#include "images.h"
#include <glib/gstdio.h>

int main(void) {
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
    HeritageImage *scaled=hi_load(path,16);
    g_assert(scaled && scaled->w==16 && scaled->h==8);
    hi_free(scaled);
    g_assert(g_rename(path,"before.png")==0 && g_rename("blue.png",path)==0);
    g_assert(!hi_current(im));
    hi_free(im);
    im=hi_load(path,4);
    g_assert(im && im->rgba[2]==255 && im->rgba[3]==128);
    hi_free(im);
    return 0;
}
