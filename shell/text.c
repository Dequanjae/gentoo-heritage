#include "heritage.h"

// The shell uses a fixed range of pixel sizes. Keep fonts open for this X session.
static XftFont *font_for(int px,gboolean bold) {
    static XftFont *fonts[32][2];
    px=CLAMP(px,6,31);
    XftFont **slot=&fonts[px][!!bold];
    if(!*slot) {
        // FC_RGBA_NONE avoids subpixel color fringes on translucent surfaces.
        char pattern[96];
        g_snprintf(pattern,sizeof pattern,"DejaVu Sans:weight=%s:pixelsize=%d:rgba=5:antialias=true",bold?"bold":"regular",px);
        *slot=XftFontOpenName(display,DefaultScreen(display),pattern);
        if(!*slot) g_error("Unable to open %s",pattern);
    }
    return *slot;
}
static int width(XftFont *f,const char *s,int len) {
    if(len<=0) return 0;
    XGlyphInfo bounds;
    XftTextExtentsUtf8(display,f,(const FcChar8 *)s,len,&bounds);
    return bounds.xOff;
}
static void ink(Canvas *c,XftFont *f,const char *s,int x,int y,unsigned rgb) {
    XftColor k={.pixel=0xff000000u|rgb,.color={((rgb>>16)&255)*257,((rgb>>8)&255)*257,(rgb&255)*257,65535}};
    XftDrawStringUtf8(c->text,&k,f,x,y,(const FcChar8 *)s,strlen(s));
}
static void clip(Canvas *c,Box b) {
    XRectangle r={b.x,b.y,b.w,b.h};
    XftDrawSetClipRectangles(c->text,0,0,&r,1);
}
// Find the longest prefix that fits without splitting UTF-8 sequences.
static const char *fit(XftFont *f,const char *s,int max) {
    const char *end=s;
    int used=0;
    while(*end && *end!='\n') {
        const char *next=g_utf8_next_char(end);
        used+=width(f,end,next-end);
        if(used>max) break;
        end=next;
    }
    return end;
}
void type(Canvas *c,Box b,const char *text,int px,gboolean bold,gboolean center,unsigned rgb) {
    if(!text || !*text || b.w<1 || b.h<1) return;
    XftFont *f=font_for(px,bold);
    g_autofree char *shortened=NULL;
    int len=strlen(text);
    int w=len>1024?b.w+1:width(f,text,len);
    if(w>b.w || strchr(text,'\n')) {
        const char *end=fit(f,text,b.w-width(f,"…",3));
        shortened=g_strdup_printf("%.*s…",(int)(end-text),text);
        text=shortened;
        w=width(f,text,strlen(text));
    }
    int x=b.x+(center?(b.w-w)/2:0),y=b.y+(b.h-f->ascent-f->descent)/2+f->ascent;
    clip(c,b);
    if(rgb==0xffffff) ink(c,f,text,x,y+1,0);
    ink(c,f,text,x,y,rgb);
    XftDrawSetClip(c->text,NULL);
}
void lines(Canvas *c,Box b,const char *s,int size,unsigned rgb) {
    XftFont *f=font_for(size,FALSE);
    int h=f->ascent+f->descent;
    if(!s || b.w<1 || b.h<1) return;
    for(int y=0;*s && y<b.h;y+=h) {
        Box row={b.x,b.y+y,b.w,MIN(h,b.h-y)};
        if(y+2*h>b.h) { type(c,row,s,size,FALSE,FALSE,rgb); break; }
        const char *end=fit(f,s,b.w);
        if(*end && *end!='\n' && *end!=' ') {
            const char *space=g_strrstr_len(s,end-s," ");
            if(space && space>s) end=space;
        }
        if(end==s && *end!='\n') end=g_utf8_next_char(s);
        g_autofree char *line=g_strndup(s,end-s);
        type(c,row,line,size,FALSE,FALSE,rgb);
        s=end;
        if(*s=='\n') s++;
        while(*s==' ') s++;
    }
}
void entry_text(Canvas *c,Box b,const char *s,int caret,int anchor) {
    XftFont *f=font_for(12,FALSE);
    int cursor=width(f,s,caret),other=width(f,s,anchor);
    int x=b.x+1-MAX(0,cursor-b.w+10);
    b.w-=4;
    clip(c,b);
    if(other!=cursor) fill(c,(Box){x+MIN(cursor,other),b.y+5,abs(other-cursor),b.h-10},0x99ccee,1);
    ink(c,f,s,x,b.y+(b.h-f->ascent-f->descent)/2+f->ascent,0x192637);
    fill(c,(Box){x+cursor,b.y+5,1,b.h-10},0x192637,1);
    XftDrawSetClip(c->text,NULL);
}
