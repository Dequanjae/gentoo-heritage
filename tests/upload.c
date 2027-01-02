// Exercise the production upload code and compare resulting server pixels.
#include "../shell/paint.c"
Display *display;
Window root;
int main(int argc,char **argv) {
    display=XOpenDisplay(NULL);
    g_assert(display && argc==2);
    root=DefaultRootWindow(display);
    const int w=1280,h=800;
    HeritageImage src={.w=w,.h=h,.rgba=g_malloc(w*h*4)};
    for(int i=0;i<w*h*4;i++) src.rgba[i]=(i*13+i/131)%256;
    Pixmap pix=XCreatePixmap(display,root,w,h,32);
    Picture dest=XRenderCreatePicture(display,pix,XRenderFindStandardFormat(display,PictStandardARGB32),0,NULL);
    XImage *expected=NULL;
    for(int round=0;round<4;round++) {
        gboolean enable=round==1 || round==2;
        g_setenv("HERITAGE_SHM",enable?"1":"0",TRUE);
        gboolean shared=FALSE;
        gint64 start=0;
        for(int i=0;i<=12;i++) {
            if(i==1) start=g_get_monotonic_time();
            Picture pic=texture(&src,FALSE);
            Texture *t=src.texture;
            shared=t->shared && t->shared->pixmap;
            g_assert(shared==(enable && !strcmp(argv[1],"shared")));
            XRenderComposite(display,PictOpSrc,pic,None,dest,0,0,0,0,0,0,w,h);
            src.destroy(src.texture); src.texture=NULL;
            XSync(display,False);
        }
        printf("BENCH upload %s %.2f us/image\n",shared?"shared":"standard",(g_get_monotonic_time()-start)/12.);
        XImage *result=XGetImage(display,pix,0,0,w,h,AllPlanes,ZPixmap);
        g_assert(result);
        if(!expected) expected=result;
        else {
            g_assert(!memcmp(expected->data,result->data,(size_t)result->bytes_per_line*h));
            XDestroyImage(result);
        }
    }
    XDestroyImage(expected);
    g_free(src.rgba);
    XRenderFreePicture(display,dest);
    XFreePixmap(display,pix);
    XCloseDisplay(display);
    puts("Upload pixel parity passed");
}
