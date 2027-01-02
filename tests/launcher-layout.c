#include "../shell/launcher_layout.h"
#include <assert.h>
#include <stdio.h>

int main(void) {
    Layout l;
    assert(!launcher_layout(&l,320,400));
    for(int i=0;i<500;i++) {
        int width=380+i%71,height=420+i%59;
        assert(launcher_layout(&l,width,height));
        Box panel=l.box[PANEL],avatar=l.box[PROFILE];
        assert(avatar.x>panel.x+panel.w);
        assert(avatar.y+avatar.h<=l.box[ACCOUNT].y);
        assert(l.box[APP_FIRST+l.rows-1].y+l.box[APP_FIRST+l.rows-1].h<=l.box[SWITCH].y);
        assert(l.box[SEARCH].y+l.box[SEARCH].h<=panel.y+panel.h);
        for(int p=0;p<APP_FIRST+l.rows;p++) {
            Box b=l.box[p];
            if(p==FRAME || p==PANEL) continue;
            assert(launcher_hit(&l,b.x+b.w/2,b.y+b.h/2)==p);
        }
        Box cells[6];
        grid((Box){10,11,width,height},cells,2,3,4);
        assert(cells[0].x==10 && cells[0].y==11);
        assert(cells[5].x+cells[5].w==10+width && cells[5].y+cells[5].h==11+height);
        Box shifted[6];
        grid((Box){31,19,width,height},shifted,2,3,4);
        for(int k=0;k<6;k++) {
            assert(shifted[k].x==cells[k].x+21 && shifted[k].y==cells[k].y+8);
            assert(shifted[k].w==cells[k].w && shifted[k].h==cells[k].h);
        }
        assert(launcher_hit(&l,-1,-1)==-1);
    }
    assert(launcher_layout(&l,450,478) && l.rows==9);
    puts("Clay layout, hit testing and repeated resize checks passed.");
}
