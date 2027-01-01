#pragma once
#include <stdbool.h>

// Logical pixels. The same Clay boxes drive XRender, pointer input and the search field.
enum Part {
    FRAME, BRAND, PANEL, HEADING, SWITCH, SEARCH, PROFILE, ACCOUNT, EDITION,
    DIVIDER, QUICK, RULE, ASK, STATUS, POWER, LOCK, EXIT_SESSION,
    PLACE_FIRST, PLACE_LAST=PLACE_FIRST+9,
    APP_FIRST, APP_LAST=APP_FIRST+8, PARTS
};
typedef struct { int x,y,w,h; } Box;
typedef struct { Box box[PARTS]; int width,height,rows; } Layout;
bool launcher_layout(Layout *out,int width,int height);
int launcher_hit(const Layout *layout,int x,int y);
void grid(Box,Box *,int,int,int);
