#include "png_import.h"
#include <stdlib.h>

// Only the in-memory decoder and its built-in inflate implementation.
#define LODEPNG_NO_COMPILE_ENCODER
#define LODEPNG_NO_COMPILE_DISK
#define LODEPNG_NO_COMPILE_ANCILLARY_CHUNKS
#define LODEPNG_NO_COMPILE_ERROR_TEXT
#include "../vendor/lodepng/lodepng.c"

int png_to_webp(const unsigned char *data,size_t len,WebPMemoryWriter *out) {
    LodePNGState state;
    unsigned w=0,h=0;
    unsigned char *rgba=NULL;
    lodepng_state_init(&state);
    // Check dimensions before allocating or inflating untrusted app icons.
    int valid=!lodepng_inspect(&w,&h,&state,data,len) && w && h &&
        w<=WEBP_MAX_DIMENSION && h<=WEBP_MAX_DIMENSION && w*h<=4096u*4096u;
    if(valid) {
        state.decoder.zlibsettings.max_output_size=(size_t)w*h*8+7*h;
        valid=!lodepng_decode(&rgba,&w,&h,&state,data,len);
    }
    lodepng_state_cleanup(&state);

    WebPConfig config;
    WebPPicture pic;
    if(!valid || !WebPConfigInit(&config) || !WebPPictureInit(&pic)) {
        free(rgba);
        return 0;
    }
    config.lossless=1;
    config.exact=1; // Preserve RGB even where alpha is zero.
    pic.width=w;
    pic.height=h;
    pic.use_argb=1;
    pic.writer=WebPMemoryWrite;
    pic.custom_ptr=out;
    int ok=WebPPictureImportRGBA(&pic,rgba,4*w);
    free(rgba);
    if(ok) ok=WebPEncode(&config,&pic);
    WebPPictureFree(&pic);
    return ok;
}
