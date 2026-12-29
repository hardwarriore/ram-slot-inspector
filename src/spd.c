#include "spd.h"
static void clear(void *p,size_t n){volatile uint8_t *d=p;while(n--)*d++=0;}
static unsigned le16(const uint8_t *p){return (unsigned)p[0]|((unsigned)p[1]<<8);}
static uint32_t positive(int v){return v>0?(uint32_t)v:0;}
static uint32_t mtb(unsigned coarse,uint8_t fine){return positive((int)coarse*125+(int)(int8_t)fine);}
static unsigned cl_for(uint64_t mask,unsigned first,unsigned step,unsigned wanted){
    if(!mask)return wanted;
    for(unsigned i=0;i<64;i++)if((mask>>i)&1){unsigned cl=first+i*step;if(cl>=wanted)return cl;}
    return 0;
}
uint16_t spd_crc16(const uint8_t *p,size_t n){uint16_t crc=0;while(n--){crc^=(uint16_t)((uint16_t)*p++<<8);for(unsigned i=0;i<8;i++)crc=(uint16_t)((crc<<1)^((crc&0x8000)?0x1021:0));}return crc;}
static unsigned crc_region(SpdInfo *o,const uint8_t *p,size_t n,unsigned off,unsigned size,unsigned count,unsigned kind){
    if(size<2||count>size-2||off+size>n||o->region_count>=SPD_REGIONS)return 0;
    SpdRegion *r=&o->regions[o->region_count++];r->offset=off;r->length=size;r->kind=kind;
    r->stored=le16(p+off+size-2);r->computed=spd_crc16(p+off,count);r->result=r->stored==r->computed?1:2;return r->result;
}
static unsigned nck(unsigned ps,unsigned tck,int ddr5){
    if(!ps||!tck)return 0;
    /* DDR5 permitted rounding correction 0.3%, DDR3/4 conservative ceiling. */
    uint64_t den=(uint64_t)tck*1000,num=(uint64_t)ps*(ddr5?997:1000);
    return (unsigned)((num+den-1)/den);
}
static void finalize(SpdProfile *p,uint64_t mask,unsigned first,unsigned step,int ddr5){
    if(p->tck_ps<100||p->tck_ps>10000){p->tck_ps=0;return;}
    p->rate=(2000000u+p->tck_ps/2)/p->tck_ps;
    /* SPD picosecond quantization can shift a standard nominal MT/s by a few units. */
    static const unsigned nominal[]={8000,7600,7200,6800,6400,6000,5600,5200,4800,4400,4266,4000,3733,3600,3466,3200,2933,2800,2666,2400,2133,1866,1600,1333,1066,800};
    for(unsigned k=0;k<sizeof(nominal)/sizeof(nominal[0]);k++){unsigned v=nominal[k];if((v>p->rate?v-p->rate:p->rate-v)<=8){p->rate=v;break;}}
    for(unsigned i=0;i<SPD_TIMINGS;i++)p->timing_ck[i]=nck(p->timing_ps[i],p->tck_ps,ddr5);
    p->cl=p->timing_ck[SPD_TAA]?cl_for(mask,first,step,p->timing_ck[SPD_TAA]):0;
    p->timing_ck[SPD_TAA]=p->cl;
}
static uint64_t bits(const uint8_t *p,unsigned n){uint64_t v=0;for(unsigned i=0;i<n;i++)v|=(uint64_t)p[i]<<(i*8);return v;}
static void ascii_field(char *out,unsigned cap,const uint8_t *p,unsigned n){
    unsigned i=0;for(;i<n&&i+1<cap;i++){unsigned c=p[i];if(!c||c==0xff)break;out[i]=(char)(c>=32&&c<=126?c:'?');}
    while(i&&out[i-1]==' ')i--;
    out[i]=0;
}
static void serial_field(char *out,const uint8_t *p){const char *hex="0123456789ABCDEF";for(unsigned i=0;i<4;i++){out[i*2]=hex[p[i]>>4];out[i*2+1]=hex[p[i]&15];}out[8]=0;}
static uint16_t mfg(const uint8_t *p){return (uint16_t)(((p[0]&127u)<<8)|(p[1]&127u));}
static unsigned width(unsigned code){return code<4?(4u<<code):0;}
static unsigned bus(unsigned code){return code<4?(8u<<code):0;}
static unsigned density4(unsigned code){if(code<=7)return 256u<<code;if(code==8)return 12288;if(code==9)return 24576;return 0;}
static unsigned density5(unsigned code){static const unsigned vals[]={0,4096,8192,12288,16384,24576,32768,49152,65536};return code<sizeof(vals)/sizeof(vals[0])?vals[code]:0;}
static void capacity(SpdInfo *o){
    if(o->density_mbit&&o->die_width&&o->bus_width&&o->rank&&o->channels&&o->bus_width%o->die_width==0)
        o->capacity_bytes=(uint64_t)o->density_mbit*131072*(o->bus_width/o->die_width)*o->rank*o->channels;
}
static SpdProfile *push(SpdInfo *o,unsigned kind,unsigned index,unsigned off,unsigned len){
    if(o->profile_count>=SPD_PROFILES)return 0;
    SpdProfile *p=&o->profiles[o->profile_count++];p->kind=kind;p->index=index;p->offset=off;p->length=len;return p;
}
static void jedec_bins(SpdInfo *o,SpdProfile base,unsigned min_tck,unsigned max_tck,unsigned cl_first,unsigned cl_step,int ddr5){
    if(!base.tck_ps)return;
    SpdProfile *row=push(o,SPD_JEDEC,0,0,0);if(!row)return;*row=base;row->kind=SPD_JEDEC;row->index=0;
    static const unsigned rates[]={8000,7600,7200,6800,6400,6000,5600,5200,4800,4400,4266,4000,3733,3600,3466,3200,2933,2800,2666,2400,2133,1866,1600,1333,1066,800};
    /* Derived standard-rate candidates, not stored per-speed vendor profiles. */
    if(!max_tck)max_tck=base.tck_ps;
    for(unsigned i=0;i<sizeof(rates)/sizeof(rates[0])&&o->profile_count<12;i++){
        unsigned rate=rates[i],tck=(2000000u+rate/2)/rate;
        if(tck+1<min_tck||tck>max_tck||rate==base.rate||(rate>base.rate&&rate-base.rate>20))continue;
        if((rate>base.rate?rate-base.rate:base.rate-rate)<20)continue;
        if(ddr5&&rate<3200)continue;
        SpdProfile candidate=base;candidate.tck_ps=tck;finalize(&candidate,o->cas_mask,cl_first,cl_step,ddr5);candidate.rate=rate;
        if(o->cas_mask&&!candidate.cl)continue;
        SpdProfile *p=push(o,SPD_JEDEC,o->profile_count,0,0);if(!p)break;*p=candidate;p->kind=SPD_JEDEC;p->index=(uint8_t)(o->profile_count-1);
    }
}
static void decode_3(SpdInfo *o,const uint8_t *b,size_t n){
    if(n<128)return;
    unsigned crc_len=(b[0]&128)?117:126;o->base_crc=crc_region(o,b,n,0,128,crc_len,SPD_JEDEC);
    unsigned mt=(b[11]?((unsigned)b[10]*1000/b[11]):0),ft=((b[9]&15)?((b[9]>>4)/(b[9]&15)):0);
    o->density_mbit=density4(b[4]&15);o->die_width=width(b[7]&7);o->rank=((b[7]>>3)&7)+1;o->bus_width=bus(b[8]&7);o->channels=1;
    if((b[33]&0x80)==0)capacity(o);
    o->cas_mask=bits(b+14,2)&0x7fff;
    o->module_mfg=mfg(b+117);serial_field(o->serial,b+122);
    if(n>=146)ascii_field(o->part,sizeof(o->part),b+128,18);
    if(n>=150)o->dram_mfg=mfg(b+148);
    SpdProfile p={0};p.crc=o->base_crc;p.length=128;p.vdd_mv=(b[6]&1)?0:1500;
    if(b[6]&2)p.vdd_mv=1350;
    if(b[6]&4)p.vdd_mv=1250;
    if(!mt)return;
    p.tck_ps=positive((int)b[12]*(int)mt+(int)(int8_t)b[34]*(int)ft);
    p.timing_ps[SPD_TAA]=positive((int)b[16]*(int)mt+(int)(int8_t)b[35]*(int)ft);
    p.timing_ps[SPD_TRCD]=positive((int)b[18]*(int)mt+(int)(int8_t)b[36]*(int)ft);
    p.timing_ps[SPD_TRP]=positive((int)b[20]*(int)mt+(int)(int8_t)b[37]*(int)ft);
    p.timing_ps[SPD_TRAS]=(((b[21]&15)<<8)|b[22])*mt;
    p.timing_ps[SPD_TRC]=positive((int)(((b[21]&240)<<4)|b[23])*(int)mt+(int)(int8_t)b[38]*(int)ft);
    p.timing_ps[SPD_TWR]=b[17]*mt;p.timing_ps[SPD_TRFC1]=le16(b+24)*mt;
    finalize(&p,o->cas_mask,4,1,0);jedec_bins(o,p,p.tck_ps,p.tck_ps,4,1,0);
}
static void decode_4(SpdInfo *o,const uint8_t *b,size_t n){
    if(n<128)return;
    o->base_crc=crc_region(o,b,n,0,128,126,SPD_JEDEC);
    if(n>=256)crc_region(o,b,n,128,128,126,SPD_JEDEC);
    o->density_mbit=density4(b[4]&15);o->die_width=width(b[12]&7);o->rank=((b[12]>>3)&7)+1;o->bus_width=bus(b[13]&7);o->channels=1;
    if(!(b[6]&128)&&!(b[12]&64))capacity(o);
    unsigned cl_first=(b[23]&128)?23:7;o->cas_mask=bits(b+20,4)&0x3fffffff;
    if(n>=349){o->module_mfg=mfg(b+320);serial_field(o->serial,b+325);ascii_field(o->part,sizeof(o->part),b+329,20);}
    if(n>=352)o->dram_mfg=mfg(b+350);
    if((b[17]&15)==0){
        SpdProfile p={0};p.crc=o->base_crc;p.length=128;p.vdd_mv=1200;p.tck_ps=mtb(b[18],b[125]);
        p.timing_ps[SPD_TAA]=mtb(b[24],b[123]);p.timing_ps[SPD_TRCD]=mtb(b[25],b[122]);p.timing_ps[SPD_TRP]=mtb(b[26],b[121]);
        p.timing_ps[SPD_TRAS]=(((b[27]&15)<<8)|b[28])*125;
        p.timing_ps[SPD_TRC]=mtb(((b[27]&240)<<4)|b[29],b[120]);
        p.timing_ps[SPD_TRFC1]=le16(b+30)*125;p.timing_ps[SPD_TRFC2]=le16(b+32)*125;p.timing_ps[SPD_TRFCSB]=le16(b+34)*125;
        finalize(&p,o->cas_mask,cl_first,1,0);jedec_bins(o,p,p.tck_ps,mtb(b[19],b[124]),cl_first,1,0);
    }
    if(n<393||b[384]!=0x0c||b[385]!=0x4a||b[387]!=0x20)return;
    o->xmp2=1;
    for(unsigned i=0;i<2;i++){
        unsigned off=393+47*i;if(!(b[386]&(1u<<i))||off+47>n)continue;
        const uint8_t *q=b+off;
        SpdProfile *p=push(o,SPD_XMP2,i+1,off,47);if(!p)break;
        p->vdd_mv=(uint16_t)(((q[0]&128)?1000:0)+(q[0]&127)*10);p->tck_ps=mtb(q[3],q[38]);
        p->timing_ps[SPD_TAA]=mtb(q[8],q[37]);p->timing_ps[SPD_TRCD]=mtb(q[9],q[36]);p->timing_ps[SPD_TRP]=mtb(q[10],q[35]);
        p->timing_ps[SPD_TRAS]=(((q[11]&15)<<8)|q[12])*125;p->timing_ps[SPD_TRC]=mtb(((q[11]&240)<<4)|q[13],q[34]);
        p->timing_ps[SPD_TRFC1]=le16(q+14)*125;p->timing_ps[SPD_TRFC2]=le16(q+16)*125;p->timing_ps[SPD_TRFCSB]=le16(q+18)*125;
        finalize(p,bits(q+4,3),7,1,0);
    }
}
static unsigned mv5(unsigned v){return ((v>>5)*1000)+(v&31)*50;}
static void decode_5(SpdInfo *o,const uint8_t *b,size_t n){
    if(n<128)return;
    o->base_crc=crc_region(o,b,n,0,512,510,SPD_JEDEC);
    o->density_mbit=density5(b[4]&31);o->die_width=width(b[6]>>5);o->cas_mask=bits(b+24,5);
    if(n>=236){
        o->rank=((b[234]>>3)&7)+1;o->bus_width=bus(b[235]&7);
        unsigned c=(b[235]>>5)&7;o->channels=c<3?(1u<<c):0;
        if(!(b[4]&0xe0)&&!(b[234]&0x40)&&!(b[8]&31))capacity(o);
        o->hub_mfg=mfg(b+194);o->pmic_mfg=mfg(b+198);
    }
    if(n>=551){o->module_mfg=mfg(b+512);serial_field(o->serial,b+517);ascii_field(o->part,sizeof(o->part),b+521,30);}
    if(n>=554)o->dram_mfg=mfg(b+552);
    SpdProfile base={0};base.crc=o->base_crc;base.length=512;base.tck_ps=le16(b+20);
    if(b[16]==0)base.vdd_mv=1100;
    if(b[17]==0)base.vddq_mv=1100;
    for(unsigned i=0;i<6;i++)base.timing_ps[i]=le16(b+30+i*2);
    for(unsigned i=0;i<3;i++)base.timing_ps[SPD_TRFC1+i]=le16(b+42+i*2)*1000u;
    finalize(&base,o->cas_mask,20,2,1);jedec_bins(o,base,base.tck_ps,le16(b+22),20,2,1);
    if(n>=704&&b[640]==0x0c&&b[641]==0x4a&&b[642]==0x30){
        o->xmp3=1;crc_region(o,b,n,640,64,62,SPD_XMP3);
        for(unsigned i=0;i<5;i++){
            unsigned off=704+64*i;if(off+64>n)break;
            const uint8_t *q=b+off;
            if(i<3&&!(b[643]&(1u<<i)))continue;
            if(i>=2&&i<=3&&n>=836&&b[832]=='E'&&b[833]=='X'&&b[834]=='P'&&b[835]=='O')continue;
            if(i>=3&&(le16(q+5)<100||le16(q+5)>10000||!le16(q+13)||spd_crc16(q,62)!=le16(q+62)))continue;
            SpdProfile *p=push(o,SPD_XMP3,i+1,off,64);if(!p)break;
            p->crc=crc_region(o,b,n,off,64,62,SPD_XMP3);p->vdd_mv=mv5(q[1]);p->vddq_mv=mv5(q[2]);p->tck_ps=le16(q+5);
            for(unsigned j=0;j<6;j++)p->timing_ps[j]=le16(q+13+j*2);
            for(unsigned j=0;j<3;j++)p->timing_ps[SPD_TRFC1+j]=le16(q+25+j*2)*1000u;
            if(i<3)ascii_field(p->name,sizeof(p->name),b+654+i*16,16);
            finalize(p,bits(q+7,5),20,2,1);
        }
    }
    if(n>=960&&b[832]=='E'&&b[833]=='X'&&b[834]=='P'&&b[835]=='O'){
        o->expo=1;unsigned crc=crc_region(o,b,n,832,128,126,SPD_EXPO);
        /* Observed EXPO v1.x format. Only the known common profile fields are decoded. */
        if((b[836]>>4)==1)for(unsigned i=0;i<2;i++){
            const uint8_t *q=b+842+40*i;
            if(!(b[837]&(1u<<i))||le16(q+4)<100||le16(q+4)>10000||!le16(q+6))continue;
            SpdProfile *p=push(o,SPD_EXPO,i+1,842+40*i,40);if(!p)break;
            p->crc=crc;p->vdd_mv=mv5(q[0]);p->vddq_mv=mv5(q[1]);p->tck_ps=le16(q+4);
            for(unsigned j=0;j<6;j++)p->timing_ps[j]=le16(q+6+j*2);
            for(unsigned j=0;j<3;j++)p->timing_ps[SPD_TRFC1+j]=le16(q+18+j*2)*1000u;
            finalize(p,0,20,2,1);
        }
    }
}
int spd_parse(SpdInfo *o,const uint8_t *b,size_t n){
    clear(o,sizeof(*o));if(!b||n<128||n>SPD_MAX)return 0;
    o->length=(uint16_t)n;o->type=b[2];o->revision=b[1];o->module_type=b[3]&15;
    if(b[2]==0x0b){o->expected_length=256;decode_3(o,b,n);}
    else if(b[2]==0x0c){o->expected_length=512;decode_4(o,b,n);}
    else if(b[2]==0x12){o->expected_length=1024;decode_5(o,b,n);}
    else return 0;
    /* Show encoded extension profiles immediately after base JEDEC, before derived candidates. */
    unsigned pos=1;for(unsigned i=1;i<o->profile_count;i++)if(o->profiles[i].kind!=SPD_JEDEC){
        SpdProfile p=o->profiles[i];for(unsigned j=i;j>pos;j--)o->profiles[j]=o->profiles[j-1];o->profiles[pos++]=p;
    }
    o->valid=1;o->partial=n<o->expected_length;return 1;
}
const wchar_t *spd_type_name(unsigned t){return t==11?L"DDR3":t==12?L"DDR4":t==18?L"DDR5":L"Unknown";}
const wchar_t *spd_form_name(unsigned t){switch(t){case 1:return L"RDIMM";case 2:return L"UDIMM";case 3:return L"SO-DIMM";case 4:return L"LRDIMM";default:return L"";}}
const wchar_t *spd_manufacturer(uint16_t id){
    switch(id){case 0x002c:return L"Micron";case 0x004e:return L"Samsung";case 0x002d:return L"SK hynix";case 0x0118:return L"Kingston";default:return L"";}
}
