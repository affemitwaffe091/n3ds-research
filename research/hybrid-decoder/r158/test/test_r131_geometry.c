#include <assert.h>
#include <stdio.h>
#include "r131_geometry.h"
#include "r80_groups.h"
static r75_rect rect[R75_MAXRECT];
static r80_groups groups;
int main(void){
    assert(r131c_predicate(8190,8160,0,8190)==0);
    assert(r131c_predicate(8191,8000,160,8190)==R131C_GEOM_LIMIT);
    assert(r131c_predicate(8191,8000,159,8190)==(R131C_GEOM_LIMIT|R131C_GEOM_MB));
    assert(r131c_predicate(0,8160,0,8190)==R131C_GEOM_EMPTY);
    assert(r131c_predicate(32769,8160,0,8190)==(R131C_GEOM_RANGE|R131C_GEOM_LIMIT));
    assert(r131c_ticket_live(1903,1903,1909));
    assert(r131c_ticket_live(1908,1903,1909));
    assert(!r131c_ticket_live(1902,1903,1909));
    assert(!r131c_ticket_live(~0u,0,0));
    assert(!r131c_ticket_live(1909,1903,1909));
    assert(r131c_ticket_live(~0u,~0u-2,2));
    unsigned has[180]={0};has[1]=has[2]=1;
    for(unsigned i=0;i<R75_MAXRECT;i++){
        rect[i].k.a=1;rect[i].k.b=2;rect[i].k.w=i%2?32:64;
        rect[i].y=i%4==0?270:0;rect[i].w=rect[i].h=1;
    }
    r131c_draw_count d=r131c_draws(rect,R75_MAXRECT);
    assert(d.opaque==24576&&d.blend==16384&&d.objects==40960);
    assert(R131C_OBJECTS*4<=65536);
    assert(R131C_VIDEO_OBJECTS+1==R131C_OBJECTS);
    unsigned opaque=0,blend=0;
    for(unsigned base=0;base<R75_MAXRECT;base+=R80_LIMIT){
        unsigned n=R75_MAXRECT-base<R80_LIMIT?R75_MAXRECT-base:R80_LIMIT;
        assert(r80_group(&groups,rect+base,n,has));
        opaque+=groups.count[0];blend+=groups.count[1];
    }
    assert(opaque==32768&&blend==16384);
    puts("r131c geometry predicate, grouping, object budget and ticket lifetime passed");
}
