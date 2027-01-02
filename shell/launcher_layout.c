#include "launcher_layout.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>

#define CLAY_IMPLEMENTATION
#include "../vendor/clay/clay.h"

static bool failed;
static void on_error(Clay_ErrorData e) {
    failed=true;
    fprintf(stderr,"Clay: %.*s\n",e.errorText.length,e.errorText.chars);
}

// Each custom command is one Heritage control, painted in menu.c.
#define PART(id) .custom = { .customData = (void *)(uintptr_t)((id)+1) }
#define FIX(n) CLAY_SIZING_FIXED(n)
#define FILL CLAY_SIZING_GROW(0)
#define ROW(id,h) CLAY({PART(id),.layout={.sizing={FILL,FIX(h)}}}) {}
#define CELL(id,w) CLAY({PART(id),.layout={.sizing={FIX(w),FILL}}}) {}

static bool begin(int width,int height) {
    Clay_Dimensions size={(float)width,(float)height};
    failed=false;
    if(!Clay_GetCurrentContext()) {
        Clay_SetMaxElementCount(256);
        Clay_SetMaxMeasureTextCacheWordCount(512);
        size_t bytes=Clay_MinMemorySize();
        void *memory=calloc(1,bytes);
        if(!memory) return false;
        Clay_Arena arena=Clay_CreateArenaWithCapacityAndMemory(bytes,memory);
        Clay_Initialize(arena,size,(Clay_ErrorHandler){.errorHandlerFunction=on_error});
    }
    Clay_SetLayoutDimensions(size);
    return !failed;
}

bool launcher_layout(Layout *out,int width,int height) {
    if(width<380 || height<420 || !begin(width,height)) return false;
    *out=(Layout){.width=width,.height=height,.rows=height>=475?9:height>=446?8:7};
    Clay_BeginLayout();
    CLAY({.layout={.sizing={FILL,FILL},.padding={.top=35}}}) {
        CLAY({PART(FRAME),.layout={.sizing={FILL,FILL},.layoutDirection=CLAY_TOP_TO_BOTTOM,
                .padding={9,9,5,8},.childGap=6}}) {
            ROW(BRAND,24)
            CLAY({.layout={.sizing={FILL,FILL},.childGap=9}}) {
                CLAY({PART(PANEL),.layout={.sizing={FILL,FILL},.layoutDirection=CLAY_TOP_TO_BOTTOM,
                        .padding=CLAY_PADDING_ALL(7),.childGap=3}}) {
                    ROW(HEADING,17)
                    for(int i=0;i<out->rows;i++) {
                        CLAY({PART(APP_FIRST+i),.layout={.sizing={FILL,FILL}}}) {}
                    }
                    ROW(SWITCH,27)
                    ROW(SEARCH,29)
                }
                CLAY({.id=CLAY_ID("places"),.layout={.sizing={FIX(width<420?158:179),FILL},
                        .layoutDirection=CLAY_TOP_TO_BOTTOM}}) {
                    CLAY({.layout={.sizing={FILL,FIX(10)}}}) {}
                    ROW(ACCOUNT,19)
                    ROW(EDITION,20)
                    for(int i=0;i<10;i++) {
                        if(i==5) { ROW(DIVIDER,6) ROW(QUICK,18) }
                        if(i==9) { ROW(RULE,7) }
                        CLAY({PART(PLACE_FIRST+i),.layout={.sizing={FILL,FILL}}}) {}
                    }
                    CLAY({PART(PROFILE),.layout={.sizing={FIX(68),FIX(68)}},
                        .floating={.attachTo=CLAY_ATTACH_TO_PARENT,.zIndex=2,
                            .attachPoints={.element=CLAY_ATTACH_POINT_CENTER_TOP,.parent=CLAY_ATTACH_POINT_CENTER_TOP},
                            .offset={0,-65}}}) {}
                }
            }
            CLAY({.layout={.sizing={FILL,FIX(28)},.childGap=6}}) {
                CELL(ASK,92)
                CLAY({PART(STATUS),.layout={.sizing={FILL,FILL}}}) {}
                CELL(POWER,34)
                CELL(LOCK,49)
                CELL(EXIT_SESSION,94)
            }
        }
    }
    Clay_RenderCommandArray commands=Clay_EndLayout();
    for(int i=0;i<commands.length;i++) {
        Clay_RenderCommand *cmd=Clay_RenderCommandArray_Get(&commands,i);
        if(cmd->commandType!=CLAY_RENDER_COMMAND_TYPE_CUSTOM) continue;
        unsigned id=(uintptr_t)cmd->renderData.custom.customData-1;
        if(id>=PARTS) return false;
        Clay_BoundingBox b=cmd->boundingBox;
        int x=lroundf(b.x),y=lroundf(b.y);
        out->box[id]=(Box){x,y,lroundf(b.x+b.width)-x,lroundf(b.y+b.height)-y};
    }
    for(int i=0;i<APP_FIRST+out->rows;i++) {
        Box b=out->box[i];
        if(b.w<=0 || b.h<=0 || b.x<0 || b.y<0 || b.x+b.w>width || b.y+b.h>height) return false;
    }
    return !failed;
}

int launcher_hit(const Layout *layout,int x,int y) {
    for(int i=PARTS-1;i>=0;i--) {
        Box b=layout->box[i];
        if(x>=b.x && x<b.x+b.w && y>=b.y && y<b.y+b.h) return i;
    }
    return -1;
}

// Shared Clay grid for the panel, desktop shortcuts, dialogs and action groups.
// Copy coordinates immediately, before another surface reuses the arena.
void grid(Box b,Box *cells,int cols,int rows,int gap) {
    // Clay owns the arena. Cache only finished boxes, never command pointers.
    typedef struct { Box b; int cols,rows,gap; Box cells[100]; } Grid;
    static Grid cache[12];
    static unsigned next;
    if(cols<1 || rows<1 || cols>100/rows || b.w<=0 || b.h<=0) abort();
    for(unsigned i=0;i<12;i++) {
        Grid *g=&cache[i];
        if(g->cols==cols && g->rows==rows && g->gap==gap && g->b.w==b.w && g->b.h==b.h) {
            for(int k=0;k<rows*cols;k++) {
                cells[k]=g->cells[k];
                cells[k].x+=b.x-g->b.x; cells[k].y+=b.y-g->b.y;
            }
            return;
        }
    }
    if(!begin(b.w,b.h)) abort();
    Clay_BeginLayout();
    CLAY({.layout={.layoutDirection=CLAY_TOP_TO_BOTTOM,.sizing={FILL,FILL},.childGap=gap}}) {
        for(int r=0;r<rows;r++) {
            CLAY({.layout={.sizing={FILL,FILL},.childGap=gap}}) {
                for(int j=0;j<cols;j++) {
                    CLAY({PART(r*cols+j),.layout={.sizing={FILL,FILL}}}) {}
                }
            }
        }
    }
    Clay_RenderCommandArray cmds=Clay_EndLayout();
    int n=0;
    for(int i=0;i<cmds.length;i++) {
        Clay_RenderCommand *cmd=Clay_RenderCommandArray_Get(&cmds,i);
        if(cmd->commandType!=CLAY_RENDER_COMMAND_TYPE_CUSTOM) continue;
        unsigned id=(uintptr_t)cmd->renderData.custom.customData-1;
        if(id>=(unsigned)(cols*rows)) abort();
        Clay_BoundingBox a=cmd->boundingBox;
        int x=lroundf(a.x),y=lroundf(a.y);
        cells[id]=(Box){b.x+x,b.y+y,lroundf(a.x+a.width)-x,lroundf(a.y+a.height)-y};
        n++;
    }
    if(failed || n!=cols*rows) abort();
    Grid *g=&cache[next++%12];
    g->b=b; g->cols=cols; g->rows=rows; g->gap=gap;
    for(int k=0;k<n;k++) g->cells[k]=cells[k];
}
