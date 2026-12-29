#include "bench.h"
#include "winapi.h"
static volatile uint32_t state,progress,cancel,mode_value,mib_value,error_count;
static volatile uint64_t read_rate,write_rate,copy_rate,latency,checked;
static volatile uint64_t sink;
static uint32_t load32(volatile uint32_t *p){return __atomic_load_n(p,__ATOMIC_ACQUIRE);}
static uint64_t load64(volatile uint64_t *p){return __atomic_load_n(p,__ATOMIC_ACQUIRE);}
static void set32(volatile uint32_t *p,uint32_t v){__atomic_store_n(p,v,__ATOMIC_RELEASE);}
static void set64(volatile uint64_t *p,uint64_t v){__atomic_store_n(p,v,__ATOMIC_RELEASE);}
static int halted(void){return load32(&cancel)!=0;}
static uint64_t qpc(void){int64_t t=0;QueryPerformanceCounter(&t);return t>0?(uint64_t)t:0;}
static uint64_t throughput(uint64_t bytes,uint64_t freq,uint64_t elapsed){
    if(!elapsed||!freq)return 0;
    return (uint64_t)(((double)bytes*(double)freq)/((double)elapsed*1048576.0)+0.5);
}
static uint32_t rng(uint32_t *s){uint32_t x=*s;x^=x<<13;x^=x>>17;x^=x<<5;*s=x;return x;}
static uint64_t pattern(unsigned pass,uint64_t i){switch(pass){case 0:return 0;case 1:return UINT64_MAX;case 2:return 0xaaaaaaaaaaaaaaaaull;case 3:return 0x5555555555555555ull;default:return (i*0x9e3779b97f4a7c15ull)^0xd1b54a32d192ed03ull;}}
static DWORD worker(void *ctx){
    (void)ctx;unsigned mib=load32(&mib_value),mode=load32(&mode_value);
    size_t bytes=(size_t)mib*1048576u,n=bytes/8;int64_t freq=0;DWORD result=2;
    volatile uint64_t *a=VirtualAlloc(0,bytes,0x3000,4),*b=0;
    if(mode==1)b=VirtualAlloc(0,bytes,0x3000,4);
    if(!a||(mode==1&&!b)){result=4;goto end;}
    if(mode==1){
        if(!QueryPerformanceFrequency(&freq)||freq<=0){result=4;goto end;}
        /* Prefault pages before measurement; single-thread user buffer. */
        for(size_t i=0;i<n;i++){a[i]=(uint64_t)i;b[i]=0;}
        set32(&progress,10);if(halted()){result=3;goto end;}
        uint64_t t=qpc(),sum=0;for(unsigned k=0;k<3;k++)for(size_t i=0;i<n;i++)sum+=a[i];
        uint64_t t2=qpc();sink=sum;set64(&read_rate,throughput(bytes*3u,(uint64_t)freq,t2-t));set32(&progress,30);
        if(halted()){result=3;goto end;}
        t=qpc();for(unsigned k=0;k<3;k++)for(size_t i=0;i<n;i++)a[i]=(uint64_t)i+k;
        t2=qpc();set64(&write_rate,throughput(bytes*3u,(uint64_t)freq,t2-t));set32(&progress,50);
        if(halted()){result=3;goto end;}
        t=qpc();for(unsigned k=0;k<3;k++)for(size_t i=0;i<n;i++)b[i]=a[i];
        t2=qpc();sink=b[n-1];set64(&copy_rate,throughput(bytes*3u,(uint64_t)freq,t2-t));set32(&progress,65);
        if(halted()){result=3;goto end;}
        /* One independent node per 64-byte line, randomly linked in a single cycle. */
        unsigned nodes=(unsigned)(bytes/64u);volatile uint32_t *links=(volatile uint32_t *)a,*perm=(volatile uint32_t *)b;
        for(unsigned i=0;i<nodes;i++)perm[i]=i;
        uint32_t seed=0x8b1d5a3u;for(unsigned i=nodes-1;i>0;i--){unsigned j=rng(&seed)%(i+1);uint32_t v=perm[i];perm[i]=perm[j];perm[j]=v;}
        for(unsigned i=0;i<nodes;i++)links[(size_t)perm[i]*16]=perm[(i+1)%nodes];
        unsigned idx=perm[0];if(halted()){result=3;goto end;}
        t=qpc();for(unsigned i=0;i<nodes;i++)idx=links[(size_t)idx*16];
        t2=qpc();sink=idx;
        if(t2>t)set64(&latency,(uint64_t)(((double)(t2-t)*1e12)/((double)freq*nodes)+0.5));
    }else{
        uint32_t errors=0;uint64_t bytes_checked=0;
        for(unsigned pass=0;pass<5;pass++){
            for(size_t i=0;i<n;i++){
                a[i]=pattern(pass,i);
                if((i&0x3ffffu)==0&&halted()){result=3;goto end;}
            }
            for(size_t i=0;i<n;i++){
                if(a[i]!=pattern(pass,i)&&errors<UINT32_MAX)errors++;
                if((i&0x3ffffu)==0&&halted()){set32(&error_count,errors);set64(&checked,bytes_checked+i*8);result=3;goto end;}
            }
            bytes_checked+=bytes;set64(&checked,bytes_checked);set32(&error_count,errors);set32(&progress,(pass+1)*20);
        }
        if(errors)result=5;
    }
    set32(&progress,100);
end:
    if(a)VirtualFree((void *)a,0,0x8000);
    if(b)VirtualFree((void *)b,0,0x8000);
    set32(&state,result);
    return 0;
}
int bench_start(unsigned mode,unsigned mib,uint64_t available_bytes){
    if(mode!=1&&mode!=2)return 0;
    if(mib!=32&&mib!=64&&mib!=128&&mib!=256)return 0;
    uint64_t needed=(uint64_t)mib*1048576*(mode==1?2:1)+268435456ull;
    if(available_bytes<needed)return 0;
    uint32_t old=load32(&state);if(old==1)return 0;if(!__atomic_compare_exchange_n(&state,&old,1,0,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE))return 0;
    set32(&mode_value,mode);set32(&mib_value,mib);set32(&progress,0);set32(&cancel,0);set32(&error_count,0);
    set64(&read_rate,0);set64(&write_rate,0);set64(&copy_rate,0);set64(&latency,0);set64(&checked,0);
    HANDLE th=CreateThread(0,0,worker,0,0,0);if(!th){set32(&state,4);return 0;}CloseHandle(th);return 1;
}
void bench_cancel(void){set32(&cancel,1);}
void bench_snapshot(BenchResult *o){
    o->state=load32(&state);o->percent=load32(&progress);o->mode=load32(&mode_value);o->mib=load32(&mib_value);o->errors=load32(&error_count);
    o->read_mibs=load64(&read_rate);o->write_mibs=load64(&write_rate);o->copy_mibs=load64(&copy_rate);o->latency_ps=load64(&latency);o->checked_bytes=load64(&checked);
}
