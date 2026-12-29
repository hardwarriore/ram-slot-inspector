#include "report.h"
size_t wlen(const wchar_t *s){size_t n=0;while(s[n])++n;return n;}
void winit(WBuf *b,wchar_t *p,size_t cap){b->p=p;b->cap=cap;b->len=0;if(cap)p[0]=0;}
void wchr(WBuf *b,wchar_t c){if(b->len+1<b->cap){b->p[b->len++]=c;b->p[b->len]=0;}}
void wcat(WBuf *b,const wchar_t *s){while(*s)wchr(b,*s++);}
void wnum(WBuf *b,uint64_t v){wchar_t d[24];unsigned n=0;do{d[n++]=(wchar_t)(L'0'+v%10);v/=10;}while(v);while(n)wchr(b,d[--n]);}
void wsize(WBuf *b,uint64_t bytes,Language lang){
    if(!bytes){wcat(b,tr(lang,K_UNKNOWN));return;}
    uint64_t div=1073741824ull;const wchar_t *unit=L" GiB";
    if(bytes<div){div=1048576ull;unit=L" MiB";}
    if(bytes<div){div=1024ull;unit=L" KiB";}
    if(bytes<div){div=1;unit=L" B";}
    wnum(b,bytes/div);unsigned frac=(unsigned)((bytes%div)*100/div);
    if(frac){wchr(b,L'.');wchr(b,(wchar_t)(L'0'+frac/10));wchr(b,(wchar_t)(L'0'+frac%10));}
    wcat(b,unit);
}
void wvalue(WBuf *b,uint64_t n,const wchar_t *suffix,Language lang){if(n){wnum(b,n);wcat(b,suffix);}else wcat(b,tr(lang,K_UNKNOWN));}
void wstring(WBuf *b,const wchar_t *s,Language lang){wcat(b,*s?s:tr(lang,K_UNKNOWN));}
const wchar_t *status_text(Language l,unsigned s){return tr(l,s==0?K_EMPTY:s==1?K_OCCUPIED:K_UNCERTAIN);}
const wchar_t *ecc_text(Language l,unsigned v){switch(v){case 3:return tr(l,K_NO_ECC);case 4:return L"Parity";case 5:return L"Single-bit ECC";case 6:return L"Multi-bit ECC";case 7:return L"CRC";default:return tr(l,K_UNKNOWN);}}
static void line(WBuf *b,const wchar_t *s){wcat(b,s);wcat(b,L"\r\n");}
static void label(WBuf *b,Language l,Key k){wcat(b,tr(l,k));wcat(b,L": ");}
static void field(WBuf *b,Language l,Key k,const wchar_t *s){label(b,l,k);wstring(b,s,l);line(b,L"");}
static void count(WBuf *b,Language l,Key k,uint64_t n){label(b,l,k);wnum(b,n);line(b,L"");}
static void val(WBuf *b,Language l,Key k,uint64_t n,const wchar_t *suffix){label(b,l,k);wvalue(b,n,suffix,l);line(b,L"");}
static void siz(WBuf *b,Language l,Key k,uint64_t n){label(b,l,k);wsize(b,n,l);line(b,L"");}
void make_report(const RamModel *m,Language l,int serials,wchar_t *out,size_t cap){
    WBuf b;winit(&b,out,cap);line(&b,L"RAM Slot Inspector 2.0.0");line(&b,tr(l,K_SOURCE));line(&b,L"");
    siz(&b,l,K_INSTALLED,m->installed_bytes);siz(&b,l,K_VISIBLE,m->visible_bytes);
    siz(&b,l,K_TOTAL_MODULES,m->count?m->module_bytes:0);siz(&b,l,K_MAXIMUM,m->max_known?m->max_bytes:0);
    field(&b,l,K_SYSTEM_MAKER,m->system_maker);field(&b,l,K_MODEL,m->system_model);field(&b,l,K_BOARD_MAKER,m->board_maker);field(&b,l,K_BOARD,m->board_model);
    label(&b,l,K_SMBIOS);if(m->valid){wnum(&b,m->smbios_major);wchr(&b,L'.');wnum(&b,m->smbios_minor);}else wcat(&b,tr(l,K_UNKNOWN));line(&b,L"");
    if(m->declared_known)count(&b,l,K_DECLARED,m->declared);else field(&b,l,K_DECLARED,L"");
    count(&b,l,K_RECORDED,m->count);count(&b,l,K_OCCUPIED,m->used);count(&b,l,K_EMPTY,m->empty);count(&b,l,K_UNCERTAIN,m->unknown);
    if(!m->valid)line(&b,tr(l,K_NO_FIRMWARE));
    if(m->partial)line(&b,tr(l,K_PARTIAL));
    if(m->declared_known&&m->declared!=m->count)line(&b,tr(l,K_MISMATCH));
    if(m->installed_bytes&&m->module_bytes&&m->installed_bytes!=m->module_bytes)line(&b,tr(l,K_SIZE_DISAGREES));
    for(unsigned i=0;i<m->array_count;i++){
        const RamArray *a=&m->arrays[i];
        line(&b,L"");wcat(&b,tr(l,K_ARRAY));wcat(&b,L" ");wnum(&b,i+1);line(&b,L"");
        count(&b,l,K_HANDLE,a->handle);val(&b,l,K_DECLARED,a->devices,L"");siz(&b,l,K_MAXIMUM,a->max_bytes);
        field(&b,l,K_ECC,ecc_text(l,a->ecc));
    }
    for(unsigned i=0;i<m->count;i++){
        const RamModule *r=&m->modules[i];line(&b,L"");line(&b,L"----------------------------------------");
        wcat(&b,tr(l,K_SLOT));wchr(&b,L' ');wnum(&b,i+1);line(&b,L"");
        field(&b,l,K_LOCATOR,r->locator);field(&b,l,K_BANK,r->bank);field(&b,l,K_STATUS,status_text(l,r->status));
        field(&b,l,K_FORM,form_type(r->form));field(&b,l,K_TYPE,memory_type(r->type));
        count(&b,l,K_HANDLE,r->handle);
        if(!r->status)continue;
        siz(&b,l,K_CAPACITY,r->bytes);field(&b,l,K_MANUFACTURER,r->manufacturer);field(&b,l,K_PART,r->part);
        field(&b,l,K_SERIAL,serials?r->serial:tr(l,K_SERIAL_HIDDEN));val(&b,l,K_SPEED,r->speed,L" MT/s");val(&b,l,K_CONFIGURED,r->configured,L" MT/s");
        val(&b,l,K_RANK,r->rank,L"");val(&b,l,K_DATA_WIDTH,r->data_width,L" bit");val(&b,l,K_TOTAL_WIDTH,r->total_width,L" bit");
        val(&b,l,K_MIN_VOLT,r->min_mv,L" mV");val(&b,l,K_MAX_VOLT,r->max_mv,L" mV");val(&b,l,K_VOLTAGE,r->configured_mv,L" mV");
        val(&b,l,K_PINS,standard_pins(r),L"");
    }
    line(&b,L"");line(&b,tr(l,K_LIMITS));line(&b,tr(l,K_LIMIT_1));line(&b,tr(l,K_LIMIT_2));line(&b,tr(l,K_LIMIT_3));line(&b,tr(l,K_LIMIT_4));line(&b,tr(l,K_FIRMWARE_NOTE));line(&b,tr(l,K_PRIVACY));line(&b,tr(l,K_LICENSE));
}
static void jq(WBuf *b,const wchar_t *s){
    wchr(b,L'"');
    while(*s){wchar_t c=*s++;if(c==L'"'||c==L'\\'){wchr(b,L'\\');wchr(b,c);}
        else if(c<32){wcat(b,L"\\u00");const wchar_t *hex=L"0123456789abcdef";wchr(b,hex[(c>>4)&15]);wchr(b,hex[c&15]);}
        else wchr(b,c);}
    wchr(b,L'"');
}
static void jk(WBuf *b,const wchar_t *k){jq(b,k);wcat(b,L": ");}
static void jn(WBuf *b,const wchar_t *k,uint64_t v,int known,int comma){jk(b,k);if(known)wnum(b,v);else wcat(b,L"null");if(comma)wcat(b,L", "); }
static void js(WBuf *b,const wchar_t *k,const wchar_t *s,int comma){jk(b,k);if(*s)jq(b,s);else wcat(b,L"null");if(comma)wcat(b,L", ");}
static void jb(WBuf *b,const wchar_t *k,int v,int comma){jk(b,k);wcat(b,v?L"true":L"false");if(comma)wcat(b,L", ");}
void make_json(const RamModel *m,int serials,wchar_t *out,size_t cap){
    WBuf b;winit(&b,out,cap);wcat(&b,L"{\n  ");js(&b,L"app",L"RAM Slot Inspector",1);js(&b,L"version",L"2.0.0",1);js(&b,L"source",L"SMBIOS + Windows",0);
    wcat(&b,L",\n  ");jb(&b,L"smbios_valid",m->valid,1);jb(&b,L"smbios_partial",m->partial,1);jb(&b,L"serials_included",serials,0);
    wcat(&b,L",\n  ");jn(&b,L"installed_bytes",m->installed_bytes,m->installed_bytes!=0,1);jn(&b,L"windows_visible_bytes",m->visible_bytes,m->visible_bytes!=0,1);jn(&b,L"available_bytes",m->available_bytes,m->visible_bytes!=0,1);jn(&b,L"firmware_limit_bytes",m->max_bytes,m->max_known,0);
    wcat(&b,L",\n  ");jn(&b,L"declared_device_count",m->declared,m->declared_known,1);jn(&b,L"recorded_device_count",m->count,1,1);jn(&b,L"occupied_count",m->used,1,1);jn(&b,L"empty_count",m->empty,1,1);jn(&b,L"uncertain_count",m->unknown,1,0);
    wcat(&b,L",\n  ");js(&b,L"system_manufacturer",m->system_maker,1);js(&b,L"system_model",m->system_model,1);js(&b,L"board_manufacturer",m->board_maker,1);js(&b,L"board_model",m->board_model,0);
    wcat(&b,L",\n  \"arrays\": [");
    for(unsigned i=0;i<m->array_count;i++){const RamArray *a=&m->arrays[i];if(i)wchr(&b,L',');wcat(&b,L"\n    {");jn(&b,L"handle",a->handle,1,1);jn(&b,L"device_count",a->devices,a->devices!=0,1);jn(&b,L"maximum_bytes",a->max_bytes,a->max_bytes!=0,1);jn(&b,L"ecc_code",a->ecc,a->ecc>2,0);wchr(&b,L'}');}
    wcat(&b,L"\n  ],\n  \"modules\": [");
    for(unsigned i=0;i<m->count;i++){const RamModule *r=&m->modules[i];if(i)wchr(&b,L',');wcat(&b,L"\n    {");
        jn(&b,L"index",i+1,1,1);jn(&b,L"handle",r->handle,1,1);jn(&b,L"array_handle",r->array_handle,1,1);
        js(&b,L"status",r->status==0?L"empty":r->status==1?L"occupied":L"uncertain",1);
        js(&b,L"locator",r->locator,1);js(&b,L"bank",r->bank,1);js(&b,L"form_factor",form_type(r->form),1);js(&b,L"memory_type",memory_type(r->type),1);
        jn(&b,L"size_bytes",r->bytes,r->status!=2,1);js(&b,L"manufacturer",r->status?r->manufacturer:L"",1);js(&b,L"part_number",r->status?r->part:L"",1);js(&b,L"serial_number",(serials&&r->status)?r->serial:L"",1);
        jn(&b,L"rated_mt_s",r->speed,r->status&&r->speed,1);jn(&b,L"configured_mt_s",r->configured,r->status&&r->configured,1);jn(&b,L"ranks",r->rank,r->status&&r->rank,1);
        jn(&b,L"data_width_bits",r->data_width,r->status&&r->data_width,1);jn(&b,L"total_width_bits",r->total_width,r->status&&r->total_width,1);
        jn(&b,L"min_mv",r->min_mv,r->status&&r->min_mv,1);jn(&b,L"max_mv",r->max_mv,r->status&&r->max_mv,1);jn(&b,L"configured_mv",r->configured_mv,r->status&&r->configured_mv,1);jn(&b,L"standard_contacts",standard_pins(r),standard_pins(r)!=0,0);wchr(&b,L'}');
    }
    wcat(&b,L"\n  ]\n}\n");
}
