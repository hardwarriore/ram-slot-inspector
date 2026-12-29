/* Exercise original worker with POSIX stand-ins for Windows APIs.
 * Not a physical Windows benchmark verification. */
#define _POSIX_C_SOURCE 200809L
#include <stdlib.h>
#include <stdio.h>
#include <pthread.h>
#include <time.h>
#include "../src/winapi.h"
#include "../src/bench.h"
typedef struct {DWORD (*fn)(void *);void *data;} ThreadArgs;
static void *run(void *p){ThreadArgs a=*(ThreadArgs *)p;free(p);a.fn(a.data);return 0;}
HANDLE CreateThread(void *sa,size_t size,DWORD (*fn)(void *),void *data,DWORD flags,DWORD *id){
    (void)sa;(void)size;(void)flags;(void)id;pthread_t tid;ThreadArgs *a=malloc(sizeof(*a));if(!a)return NULL;*a=(ThreadArgs){fn,data};if(pthread_create(&tid,NULL,run,a)){free(a);return NULL;}pthread_detach(tid);return (HANDLE)1;
}
BOOL CloseHandle(HANDLE h){return h!=0;}
void *VirtualAlloc(void *p,size_t n,DWORD a,DWORD b){(void)p;(void)a;(void)b;return malloc(n);}
BOOL VirtualFree(void *p,size_t n,DWORD a){(void)n;(void)a;free(p);return 1;}
BOOL QueryPerformanceCounter(int64_t *t){struct timespec ts;if(clock_gettime(CLOCK_MONOTONIC,&ts))return 0;*t=(int64_t)ts.tv_sec*1000000000+ts.tv_nsec;return 1;}
BOOL QueryPerformanceFrequency(int64_t *t){*t=1000000000;return 1;}
static BenchResult wait_for(void){BenchResult b;struct timespec ts={0,20000000};for(int i=0;i<750;i++){bench_snapshot(&b);if(b.state!=1)return b;nanosleep(&ts,NULL);}return b;}
int main(void){
    if(bench_start(2,32,0)||bench_start(1,1,1ull<<30))return 1;
    if(!bench_start(2,32,1ull<<30))return 2;
    BenchResult b=wait_for();if(b.state!=2||b.percent!=100||b.errors||b.checked_bytes!=5ull*32*1048576)return 3;
    if(!bench_start(1,32,1ull<<30))return 4;
    b=wait_for();if(b.state!=2||!b.read_mibs||!b.write_mibs||!b.copy_mibs||!b.latency_ps)return 5;
    if(!bench_start(2,128,1ull<<30))return 6;
    bench_cancel();b=wait_for();if(b.state!=3)return 7;
    puts("PASS: memory patterns, throughput/latency, allocation guard and cancellation (mock WinAPI)");return 0;
}
