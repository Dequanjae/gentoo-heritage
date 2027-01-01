/* Unit tests for the exact pixel generator compiled from the patch. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "amethyst_render.h"
static void check_premultiplied(uint32_t value)
{
    unsigned a=value>>24;
    assert(((value>>16)&255)<=a);
    assert(((value>>8)&255)<=a);
    assert((value&255)<=a);
}
static void check_size(int w,int h)
{
    for (int on=0;on<2;on++)
        for (int button=0;button<=TB_CLOSE;button++)
            for (int y=0;y<h;y++)
                for (int x=0;x<w;x++) {
                    uint32_t p=tb_pixel(x,y,w,h,on,button,button,0,1);
                    check_premultiplied(p);
                    if(x>=TB_F && x<w-TB_F && y>=TB_H && y<h-TB_F) assert(p==0);
                }
    for(int id=TB_MINIMIZE;id<=TB_CLOSE;id++){
        TbRect r=tb_rect(w,id);
        if (!r.w) continue;
        assert(r.x>=0 && r.x+r.w<=w);
        assert(tb_hit(w,r.x+r.w/2,r.y+r.h/2)==id);
    }
}
static uint32_t over(uint32_t p,uint32_t bg)
{
    unsigned a=p>>24;
    return (((p>>16)&255)+((bg>>16)&255)*(255-a)/255)<<16 |
           (((p>>8)&255)+((bg>>8)&255)*(255-a)/255)<<8 |
           ((p&255)+(bg&255)*(255-a)/255);
}
/* Render a small reference swatch from the actual code, not an X11 screenshot. */
static void preview(const char *path)
{
    FILE *f=fopen(path,"wb");assert(f);
    const int width=780,height=390,fw=340,fh=132;
    fprintf(f,"P6\n%d %d\n255\n",width,height);
    for(int y=0;y<height;y++) for(int x=0;x<width;x++){
        uint32_t bg=(uint32_t)tb_mix(0x161024,0x53417e,x*255/width);
        for(int k=0;k<4;k++){
            int ox=35+(k%2)*370,oy=43+(k/2)*170;
            int px=x-ox,py=y-oy;
            if(px<0||py<0||px>=fw||py>=fh)continue;
            if(px>=TB_F&&px<fw-TB_F&&py>=TB_H&&py<fh-TB_F)bg=0x20172e;
            else bg=over(tb_pixel(px,py,fw,fh,k!=0,k==2?TB_CLOSE:k==3?TB_MAXIMIZE:0,k==3?TB_MAXIMIZE:0,k==3,1),bg);
        }
        fputc((bg>>16)&255,f);fputc((bg>>8)&255,f);fputc(bg&255,f);
    }
    assert(!fclose(f));
}
int main(int argc,char **argv)
{
    int iw=0,ih=0;
    unsigned long icons[2+1+2+16*16]={1,1,0xff112233,16,16,0xffabcdef};
    assert(tb_best_icon(icons,261,&iw,&ih)==icons+5 && iw==16 && ih==16);
    assert(tb_best_icon(icons,260,&iw,&ih)==icons+2);
    icons[0]=~0UL;
    assert(!tb_best_icon(icons,261,&iw,&ih));
    assert(tb_over_icon(0x00ffffff,0x70404040)==0x70404040);
    assert(tb_over_icon(0xffcc7711,0x70404040)==0xffcc7711);
    assert(tb_over_icon(0x80ff0000,0xff000000)==0xff800000);
    int sizes[]={17,26,42,84,85,113,114,220,640};
    for(unsigned i=0;i<sizeof(sizes)/sizeof(sizes[0]);i++) check_size(sizes[i],80);
    assert(tb_title_end(640)>12);
    assert(tb_pixel(0,0,300,100,1,0,0,0,1)==0);
    assert(tb_pixel(18,17,300,100,1,0,0,0,1)!=tb_pixel(18,17,300,100,0,0,0,0,1));
    TbRect r=tb_rect(300,TB_CLOSE);
    int x=r.x+6,y=r.y+6;
    assert(tb_pixel(x,y,300,100,1,0,0,0,1)!=tb_pixel(x,y,300,100,1,TB_CLOSE,0,0,1));
    assert(tb_pixel(x,y,300,100,1,TB_CLOSE,0,0,1)!=tb_pixel(x,y,300,100,1,TB_CLOSE,TB_CLOSE,0,1));
    assert((tb_pixel(15,15,300,100,1,0,0,0,0)>>24)==255);
    if(argc>1)preview(argv[1]);
    puts("Amethyst renderer: all checks passed.");
    return 0;
}
