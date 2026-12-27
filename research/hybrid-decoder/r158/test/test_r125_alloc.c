/* Host-only failure injection for both paths. No console allocator required. */
#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#define AV_INPUT_BUFFER_PADDING_SIZE 64
static unsigned __ctru_heap_size=96u<<20;
static int planner,other,real_data,fail,calls;
static void *current;
static void *getThreadLocalStorage(void){return current;}
struct mallinfo { unsigned arena,fordblks,ordblks,keepcost; };
static struct mallinfo mallinfo(void){
    calls++;
    return (struct mallinfo){90000000,12000000,1300,1234};
}
#include "../src/r125_alloc.h"
void *__real_av_realloc(void *ptr,size_t bytes){
    assert(ptr==NULL && bytes==262208);
    return fail?NULL:&real_data;
}
void *__real_av_mallocz(size_t bytes){
    assert(bytes==24);
    return fail?NULL:&real_data;
}
int main(void){
    char line[512];
    r125_alloc.thread=&planner;
    current=&other;
    fail=1;
    assert(!__wrap_av_realloc(NULL,262208));
    assert(!r125_alloc.api && !calls);
    current=&planner;
    fail=0;
    assert(__wrap_av_realloc(NULL,262208)==&real_data);
    assert(__wrap_av_mallocz(24)==&real_data);
    assert(!r125_alloc.api && !calls);
    fail=1;
    assert(!__wrap_av_realloc(NULL,262208));
    assert(!__wrap_av_mallocz(24));
    assert(calls==1 && r125_alloc.request==262208);
    assert(!strcmp(r125_alloc.api,"av_realloc"));
    r125_alloc.rc=-12;
    r125_alloc.serial=123;
    r125_alloc.payload=262144;
    snprintf(line,sizeof line,R125_FORMAT,R125_ARGS);
    assert(strstr(line,"serial=123 rc=-12 payload=262144 padded=262208 api=av_realloc request=262208"));
    assert(strstr(line,"free_list=12000000 chunks=1300 top=1234"));
    memset(&r125_alloc,0,sizeof r125_alloc);
    assert(!__wrap_av_mallocz(24) && calls==1);
    r125_alloc.thread=&planner;
    assert(!__wrap_av_mallocz(24) && calls==2);
    assert(r125_alloc.request==24 && !strcmp(r125_alloc.api,"av_mallocz"));
    puts("r125 allocation recorder injection passed");
}
