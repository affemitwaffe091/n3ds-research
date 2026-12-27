#include <assert.h>
#include <stdio.h>
#include "r131_packet.h"
#include "r131_heap.h"
int main(void){
    uint8_t a[80]={0,0,0,2,0x65,0xaa,0,0,0,3,0x41,0xbb,0xcc};
    size_t n=0;
    assert(r131_annex_size(a,13,4,0,11,&n)&&n==11);
    assert(r131_annex_size(a,13,4,7,18,&n)&&n==18);
    assert(!r131_annex_size(a,13,4,7,17,&n));
    assert(!r131_annex_size(a,12,4,0,20,&n));
    assert(r131_annex_size(a,13,0,6,19,&n)&&n==19);
    assert(!r131_annex_size(a,13,0,6,18,&n));
    assert(r131_padded_range(a,sizeof a,a,13,64));
    assert(!r131_padded_range(a,76,a,13,64));
    assert(r131_padded_range(a,sizeof a,a+4,9,64));
    a[77]=1;assert(r131_padded_range(a,sizeof a,a,13,64));
    a[76]=1;assert(!r131_padded_range(a,sizeof a,a,13,64));
    assert(!r131_padded_range(a+1,sizeof a-1,a,13,64));
    uint8_t b[]={1,0x65,2,0x41,0x11};
    assert(r131_annex_size(b,sizeof b,1,0,9,&n)&&n==9);
    assert(!r131_annex_size(b,sizeof b,1,0,8,&n));
    assert(r131_past_limit(7420u*1024,0)==0);
    assert(r131_past_limit(7420u*1024,2048)==2048u*1024);
    assert(r131_past_limit(7420u*1024,16384)==7420u*1024);
    puts("r131 packet sizing, padding and past-cache cap passed");
}
