#include <assert.h>
#include <stdio.h>
#include "audio_prebuffer.h"
int main(void){
 assert(r131e_local_hold(0,0,0,0.68,0,1,1,0));
 assert(!r131e_local_hold(0,0,0,8,8,1,1,0));
 assert(r131e_local_hold(0,0,0,8,7.99,1,1,0));
 assert(!r131e_local_hold(1,0,0,0,0,1,1,0));
 assert(!r131e_local_hold(0,1,0,0,0,1,1,0));
 assert(!r131e_local_hold(0,0,20000,0,0,1,1,0));
 assert(r131e_local_hold(0,0,11999,4,5,1,1,1));
 assert(!r131e_local_hold(0,0,12000,0,0,1,1,1));
 assert(!r131e_local_hold(0,0,0,0,8,0,1,0));
 assert(r131e_local_hold(0,0,0,NAN,8,1,1,0));
 puts("PASS bounded local startup and refill reserve");
}
