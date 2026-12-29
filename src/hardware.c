#include "hardware.h"
#include "winapi.h"
static HANDLE open_provider(void){return CreateFileW(L"\\\\.\\RSISPD",0x80000000u,3,0,3,0,0);}
static int valid_handle(HANDLE f){return f!=(HANDLE)(intptr_t)-1&&f!=0;}
static unsigned cpu_vendor(char out[13]){
    uint32_t a,b,c,d;
    __asm__ volatile("cpuid":"=a"(a),"=b"(b),"=c"(c),"=d"(d):"a"(0u),"c"(0u));
    for(unsigned i=0;i<4;i++){out[i]=(char)(b>>(i*8));out[4+i]=(char)(d>>(i*8));out[8+i]=(char)(c>>(i*8));}out[12]=0;
    if(b==0x756e6547&&d==0x49656e69&&c==0x6c65746e)return RSI_VENDOR_INTEL;
    if(b==0x68747541&&d==0x69746e65&&c==0x444d4163)return RSI_VENDOR_AMD;
    return 0;
}
static int query(HANDLE f,unsigned vendor,RsiHwQuery *q){
    DWORD got=0;
    if(!DeviceIoControl(f,RSI_HW_QUERY,0,0,q,sizeof(*q),&got,0)||got!=sizeof(*q))return 0;
    return q->abi==RSI_HW_ABI&&q->vendor==vendor&&vendor&&q->slots<=RSI_HW_MAX_SLOTS&&q->validated_platform;
}
void hardware_probe(HardwareStatus *s){
    s->vendor=cpu_vendor(s->cpu_vendor);s->connected=s->slots=s->caps=s->validated=0;
    HANDLE f=open_provider();if(!valid_handle(f))return;
    RsiHwQuery q={0};if(query(f,s->vendor,&q)){s->connected=1;s->slots=q.slots;s->caps=q.caps;s->validated=q.validated_platform;}
    CloseHandle(f);
}
static int request_spd(unsigned vendor,unsigned slot,uint8_t *out,size_t cap,size_t *size){
    if(!vendor||slot>=RSI_HW_MAX_SLOTS||cap<128)return 0;
    HANDLE f=open_provider();if(!valid_handle(f))return 0;
    RsiHwQuery q={0};RsiHwSpd r={0};RsiHwRequest req={RSI_HW_ABI,vendor,slot,0};DWORD got=0;int ok=0;
    if(query(f,vendor,&q)&&(q.caps&RSI_CAP_SPD)&&slot<q.slots&&DeviceIoControl(f,RSI_HW_GET_SPD,&req,sizeof(req),&r,sizeof(r),&got,0)&&got==sizeof(r)&&r.abi==RSI_HW_ABI&&r.slot==slot&&r.status==0&&r.length>=128&&r.length<=1024&&r.length<=cap){
        for(unsigned i=0;i<r.length;i++)out[i]=r.bytes[i];
        *size=r.length;ok=1;
    }
    CloseHandle(f);return ok;
}
/* Each vendor has its own request namespace; provider must independently validate controller ownership. */
static int intel_read(unsigned slot,uint8_t *out,size_t cap,size_t *size){return request_spd(RSI_VENDOR_INTEL,slot,out,cap,size);}
static int amd_read(unsigned slot,uint8_t *out,size_t cap,size_t *size){return request_spd(RSI_VENDOR_AMD,slot,out,cap,size);}
int hardware_read(unsigned vendor,unsigned slot,uint8_t *out,size_t cap,size_t *size){
    *size=0;if(vendor==RSI_VENDOR_INTEL)return intel_read(slot,out,cap,size);if(vendor==RSI_VENDOR_AMD)return amd_read(slot,out,cap,size);return 0;
}
int hardware_telemetry(unsigned vendor,unsigned slot,RsiHwTelemetry *out){
    if(!vendor||slot>=RSI_HW_MAX_SLOTS)return 0;
    HANDLE f=open_provider();if(!valid_handle(f))return 0;
    RsiHwQuery q={0};RsiHwRequest r={RSI_HW_ABI,vendor,slot,0};DWORD got=0;int ok=0;
    if(query(f,vendor,&q)&&(q.caps&(RSI_CAP_TEMP|RSI_CAP_IMC))&&slot<q.slots&&DeviceIoControl(f,RSI_HW_TELEMETRY,&r,sizeof(r),out,sizeof(*out),&got,0)&&got==sizeof(*out)&&out->abi==RSI_HW_ABI&&out->slot==slot){
        out->valid&=(RSI_TEMPERATURE_VALID|RSI_CLOCK_VALID|RSI_TIMINGS_VALID|RSI_CHANNEL_VALID);
        if(!(q.caps&RSI_CAP_TEMP)||out->temperature_milli_c< -40000||out->temperature_milli_c>150000)out->valid&=~RSI_TEMPERATURE_VALID;
        if(!(q.caps&RSI_CAP_IMC))out->valid&=RSI_TEMPERATURE_VALID;
        if(out->clock_khz<100000||out->clock_khz>10000000)out->valid&=~RSI_CLOCK_VALID;
        if(!out->cl||!out->trcd||!out->trp||!out->tras||out->cl>512||out->trcd>512||out->trp>512||out->tras>2048)out->valid&=~RSI_TIMINGS_VALID;
        if(!out->channels||out->channels>16)out->valid&=~RSI_CHANNEL_VALID;
        ok=out->valid!=0;
    }
    CloseHandle(f);return ok;
}
