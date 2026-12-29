#include "model.h"
typedef struct {const uint8_t *p,*s,*end;unsigned n;} E;
static void clear(void *p,size_t n){volatile uint8_t *b=p;while(n--)*b++=0;}
static unsigned b8(E e,unsigned o){return o<e.n?e.p[o]:0;}
static unsigned b16(E e,unsigned o){return o+2<=e.n?(unsigned)e.p[o]|((unsigned)e.p[o+1]<<8):0;}
static uint32_t b32(E e,unsigned o){return o+4<=e.n?(uint32_t)b16(e,o)|((uint32_t)b16(e,o+2)<<16):0;}
static uint64_t b64(E e,unsigned o){return o+8<=e.n?(uint64_t)b32(e,o)|((uint64_t)b32(e,o+4)<<32):0;}
static int next(const uint8_t **pos,const uint8_t *end,E *e){
    const uint8_t *p=*pos;if(end-p<4||p[1]<4||(size_t)(end-p)<p[1])return 0;
    e->p=p;e->n=p[1];e->s=p+e->n;const uint8_t *s=e->s;
    while(end-s>=2&&(s[0]||s[1]))++s;
    if(end-s<2)return 0;
    e->end=s+1;*pos=s+2;return 1;
}
/* SMBIOS text is normally ASCII or UTF-8. Invalid/control bytes become replacement characters. */
static void field(wchar_t *out,E e,unsigned off){
    out[0]=0;unsigned idx=b8(e,off);const uint8_t *p=e.s;
    if(!idx)return;
    while(idx>1&&p<e.end&&*p){while(p<e.end&&*p)++p;++p;--idx;}
    if(idx!=1||p>=e.end||!*p)return;
    unsigned n=0;while(p<e.end&&*p&&n<TEXT_CAP-1){
        uint32_t c=*p++;unsigned extra=0;uint32_t min=0;
        if(c>=0xc2&&c<=0xdf){extra=1;c&=31;min=0x80;}
        else if(c>=0xe0&&c<=0xef){extra=2;c&=15;min=0x800;}
        else if(c>=0xf0&&c<=0xf4){extra=3;c&=7;min=0x10000;}
        else if(c<32||c==127||c>=128)c=0xfffd;
        if(extra){unsigned j=0;while(j<extra&&p<e.end&&(*p&0xc0)==0x80){c=(c<<6)|(*p++&63);++j;}
            if(j!=extra||c<min||c>0x10ffff||(c>=0xd800&&c<=0xdfff))c=0xfffd;
        }
        if(c>0xffff){if(n+2>=TEXT_CAP)break;c-=0x10000;out[n++]=(wchar_t)(0xd800+(c>>10));out[n++]=(wchar_t)(0xdc00+(c&1023));}
        else out[n++]=(wchar_t)c;
    }
    while(n&&out[n-1]==L' ')--n;
    out[n]=0;
}
static uint64_t size_bytes(E e){
    unsigned v=b16(e,12);if(!v||v==0xffff)return 0;
    if(v==0x7fff)return (uint64_t)(b32(e,28)&0x7fffffff)*1048576ull;
    if(v&0x8000)return (uint64_t)(v&0x7fff)*1024ull;
    return (uint64_t)v*1048576ull;
}
static uint32_t speed(E e,unsigned off,unsigned ext){unsigned v=b16(e,off);return v==0xffff?(b32(e,ext)&0x7fffffffu):v;}
static uint64_t array_max(E e){
    uint32_t v=b32(e,7);if(v==0xffffffffu||!v)return 0;
    return v==0x80000000u?b64(e,15):(uint64_t)v*1024;
}
int model_parse(RamModel *m,const uint8_t *raw,size_t raw_len){
    clear(m,sizeof(*m));
    if(!raw||raw_len<8)return 0;
    uint32_t len=(uint32_t)raw[4]|((uint32_t)raw[5]<<8)|((uint32_t)raw[6]<<16)|((uint32_t)raw[7]<<24);
    if(len>raw_len-8||len<6)return 0;
    m->smbios_major=raw[1];m->smbios_minor=raw[2];m->valid=1;
    const uint8_t *start=raw+8,*end=start+len,*p=start;E e;
    unsigned systems=0,known_other[MAX_ARRAYS],other_n=0,system_handles[MAX_ARRAYS],sys_n=0;
    while(p<end){
        if(!next(&p,end,&e)){m->partial=1;break;}
        unsigned k=e.p[0];if(k==127)break;
        if(k==16&&e.n>=15){
            unsigned use=b8(e,5),handle=b16(e,2);
            if(use==3){systems++;if(sys_n<MAX_ARRAYS)system_handles[sys_n++]=handle;else m->partial=1;}
            else if(use>=4){if(other_n<MAX_ARRAYS)known_other[other_n++]=handle;else m->partial=1;}
        }
    }
    p=start;unsigned max_missing=0,declared_missing=0;
    while(p<end){
        if(!next(&p,end,&e)){m->partial=1;break;}
        unsigned k=e.p[0];if(k==127)break;
        if(k==1){field(m->system_maker,e,4);field(m->system_model,e,5);}
        if(k==2){field(m->board_maker,e,4);field(m->board_model,e,5);}
        if(k==16&&e.n>=15&&(b8(e,5)==3||(!systems&&b8(e,5)<3))){
            if(m->array_count>=MAX_ARRAYS){m->partial=1;continue;}
            RamArray *a=&m->arrays[m->array_count++];a->handle=b16(e,2);a->devices=b16(e,13);a->ecc=b8(e,6);a->max_bytes=array_max(e);
            if(!a->devices)declared_missing=1;
            m->declared+=a->devices;
            if(!a->max_bytes||UINT64_MAX-m->max_bytes<a->max_bytes)max_missing=1;else m->max_bytes+=a->max_bytes;
        }
        if(k==17){
            if(e.n<14){m->partial=1;continue;}
            unsigned ah=b16(e,4);int skip=0,match=0;
            for(unsigned i=0;i<sys_n;i++)if(ah==system_handles[i])match=1;
            for(unsigned i=0;i<other_n;i++)if(ah==known_other[i])skip=1;
            if(skip)continue;
            if(sys_n&&!match){m->partial=1;continue;}
            if(m->count>=MAX_MODULES){m->partial=1;continue;}
            RamModule *r=&m->modules[m->count++];r->handle=b16(e,2);r->array_handle=ah;
            unsigned v=b16(e,12);r->bytes=size_bytes(e);
            if(!v){r->status=0;m->empty++;}
            else if(!r->bytes){r->status=2;m->unknown++;}
            else{r->status=1;m->used++;m->module_bytes+=r->bytes;}
            r->form=b8(e,14);r->type=b8(e,18);r->rank=b8(e,27)&15u;r->tech=b8(e,40);
            r->speed=speed(e,21,84);r->configured=speed(e,32,88);
            r->data_width=b16(e,10);r->total_width=b16(e,8);
            if(r->data_width==0xffff)r->data_width=0;
            if(r->total_width==0xffff)r->total_width=0;
            r->min_mv=b16(e,34);r->max_mv=b16(e,36);r->configured_mv=b16(e,38);
            field(r->locator,e,16);field(r->bank,e,17);field(r->manufacturer,e,23);field(r->part,e,26);field(r->serial,e,24);
        }
    }
    m->max_known=(uint8_t)(m->array_count&&!max_missing&&!m->partial);
    m->declared_known=(uint8_t)(m->array_count&&!declared_missing&&!m->partial);
    return 1;
}
const wchar_t *memory_type(unsigned t){
    switch(t){case 3:return L"DRAM";case 15:return L"SDRAM";case 18:return L"DDR";case 19:return L"DDR2";case 20:return L"DDR2 FB-DIMM";case 24:return L"DDR3";case 25:return L"FBD2";case 26:return L"DDR4";case 27:return L"LPDDR";case 28:return L"LPDDR2";case 29:return L"LPDDR3";case 30:return L"LPDDR4";case 31:return L"NVDIMM";case 32:return L"HBM";case 33:return L"HBM2";case 34:return L"DDR5";case 35:return L"LPDDR5";case 36:return L"HBM3";default:return L"";}
}
const wchar_t *form_type(unsigned t){
    switch(t){case 3:return L"SIMM";case 4:return L"SIP";case 5:return L"Chip";case 6:return L"DIP";case 7:return L"ZIP";case 8:return L"DIMM";case 9:return L"TSOP";case 10:return L"Row of chips";case 11:return L"RIMM";case 12:return L"SO-DIMM";case 13:return L"SRIMM";case 14:return L"SMD";case 15:return L"FB-DIMM";case 16:return L"Die";case 17:return L"CAMM";default:return L"";}
}
unsigned standard_pins(const RamModule *r){
    if(r->form==8){switch(r->type){case 18:return 184;case 19:case 24:return 240;case 26:case 34:return 288;default:return 0;}}
    if(r->form==12){switch(r->type){case 18:case 19:return 200;case 24:return 204;case 26:return 260;case 34:return 262;default:return 0;}}
    return 0;
}
