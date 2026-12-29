#include "winapi.h"
#include "report.h"
#include "spd.h"
#include "hardware.h"
#include "bench.h"
_Static_assert(sizeof(wchar_t)==2,"UTF-16 required");
_Static_assert(sizeof(WNDCLASSEXW)==80,"WNDCLASSEXW ABI");
_Static_assert(sizeof(MSG)==48,"MSG ABI");
_Static_assert(sizeof(DRAWITEMSTRUCT)==64,"DRAWITEMSTRUCT ABI");
_Static_assert(sizeof(OPENFILENAMEW)==152,"OPENFILENAMEW ABI");
_Static_assert(sizeof(MEMORYSTATUSEX)==64,"MEMORYSTATUSEX ABI");
#define RAW_LIMIT (4u*1024*1024)
#define REPORT_CAP (512u*1024)
#define NAV_BASE 100
#define BTN_REFRESH 110
#define BTN_LANG 111
#define BTN_THEME 112
#define BTN_PREV 113
#define BTN_NEXT 114
#define BTN_SERIAL 115
#define BTN_COPY 116
#define BTN_TXT 117
#define BTN_JSON 118
#define LANG_BASE 200
#define FIRST_PANEL 0
#define MODULE_PANEL 1
#define LIVE_PANEL 2
#define REPORT_PANEL 3
#define ABOUT_PANEL 4
#define SPD_PANEL 5
#define PERF_PANEL 6
#define HW_PANEL 7
#define EXTRA_BASE 120
#define EXTRA_COUNT 13
static uint8_t raw[RAW_LIMIT];
static wchar_t report[REPORT_CAP];
static char utf8[REPORT_CAP*3u];
static RamModel model;
static HWND main_window,edit,nav[8],refresh_btn,lang_btn,theme_btn,prev_btn,next_btn,serial_btn,copy_btn,txt_btn,json_btn;
static HINSTANCE instance;
static HWND extra[EXTRA_COUNT];
static const Key extra_keys[EXTRA_COUNT]={K_IMPORT,K_EXPORT,K_READ_SPD,K_SPD_SUMMARY,K_PROFILES,K_HEX,K_PREVIOUS,K_NEXT,K_START_BENCH,K_START_MEM,K_CANCEL,K_BUFFER,K_HW_REFRESH};
static uint8_t spd_bytes[SPD_MAX];static size_t spd_len;static SpdInfo spd_info;
static int spd_source,spd_tab,hex_page,hex_selected=-1,profile_page,profile_rows=1,profile_selected,profile_y;
static int hex_cell_x,hex_cell_y,hex_cell_w,hex_cell_h;
static unsigned hw_slot,bench_mib=128,anim_tick;
static HardwareStatus hw;static RsiHwTelemetry telemetry;
static int panel=0,theme=1,serials=0,selected=0,first_slot=0,slot_page=4;
static int ww=1180,hh=800,dpi=96;
static unsigned history[60],hist_count,hist_pos;
static Language lang=EN;
static HFONT small,font,bold,title,hero;
static HBRUSH edit_bg;
static RECT hit_slots[16];static unsigned hit_count;
static int hit_index[16];
typedef struct{COLORREF bg,side,card,card_alt,text,muted,border,accent,onaccent,green,amber,track;}Palette;
static Palette c;
static const Key navkeys[8]={K_OVERVIEW,K_MODULES,K_LIVE,K_REPORT,K_ABOUT,K_SPD_LAB,K_PERF,K_HARDWARE};
static void layout(void);
static int px(int n){return (n*dpi+48)/96;}
static int max(int a,int b){return a>b?a:b;}
static int min(int a,int b){return a<b?a:b;}
static void copy_w(wchar_t *out,size_t cap,const wchar_t *s){WBuf b;winit(&b,out,cap);wcat(&b,s);}
static const wchar_t *t(Key k){return tr(lang,k);}
static void apply_palette(void){
    if(theme)c=(Palette){RGB(15,23,37),RGB(20,31,49),RGB(26,40,60),RGB(33,48,70),RGB(235,243,252),RGB(153,173,194),RGB(52,72,94),RGB(74,207,185),RGB(10,38,40),RGB(70,209,150),RGB(247,189,94),RGB(48,65,84)};
    else c=(Palette){RGB(243,247,251),RGB(229,237,246),RGB(255,255,255),RGB(238,244,249),RGB(24,41,60),RGB(75,95,117),RGB(205,218,231),RGB(0,111,105),RGB(255,255,255),RGB(13,129,87),RGB(168,106,18),RGB(212,223,235)};
    if(edit_bg)DeleteObject(edit_bg);
    edit_bg=CreateSolidBrush(c.card);
}
static void get_memory(void){
    MEMORYSTATUSEX ms={0};ms.dwLength=sizeof(ms);
    if(GlobalMemoryStatusEx(&ms)){model.visible_bytes=ms.ullTotalPhys;model.available_bytes=ms.ullAvailPhys;model.load=min(ms.dwMemoryLoad,100);}
    else{model.visible_bytes=0;model.available_bytes=0;model.load=0;}
    uint64_t k=0;if(GetPhysicallyInstalledSystemMemory(&k))model.installed_bytes=k*1024ull;
}
static void collect(void){
    UINT n=GetSystemFirmwareTable(0x52534d42,0,0,0),got=0;
    if(n>=8&&n<=RAW_LIMIT)got=GetSystemFirmwareTable(0x52534d42,0,raw,n);
    model_parse(&model,(got==n&&n>=8)?raw:0,got==n?got:0);
    get_memory();
    if(selected>=(int)model.count)selected=0;
    if(first_slot>=(int)model.count)first_slot=0;
}
static void update_report(void){if(edit){make_report(&model,lang,serials,report,REPORT_CAP);SetWindowTextW(edit,report);}}
static HFONT make_font(int h,int weight){return CreateFontW(-px(h),0,0,0,weight,0,0,0,1,0,0,5,0x22,L"Segoe UI");}
static void new_fonts(void){
    if(small)DeleteObject(small);
    if(font)DeleteObject(font);
    if(bold)DeleteObject(bold);
    if(title)DeleteObject(title);
    if(hero)DeleteObject(hero);
    small=make_font(12,400);font=make_font(14,400);bold=make_font(14,600);title=make_font(23,650);hero=make_font(26,650);
}
static RECT rect(int x,int y,int w,int h){RECT r={px(x),px(y),px(x+w),px(y+h)};return r;}
static void block(HDC dc,int x,int y,int w,int h,COLORREF fill){if(w<=0||h<=0)return;RECT r=rect(x,y,w,h);HBRUSH b=CreateSolidBrush(fill);FillRect(dc,&r,b);DeleteObject(b);}
static void rounded(HDC dc,int x,int y,int w,int h,int radius,COLORREF fill,COLORREF border){
    if(w<=0||h<=0)return;
    HBRUSH brush=CreateSolidBrush(fill);HPEN pen=CreatePen(0,px(1),border);
    HGDIOBJ ob=SelectObject(dc,brush),op=SelectObject(dc,pen);
    RoundRect(dc,px(x),px(y),px(x+w),px(y+h),px(radius),px(radius));
    SelectObject(dc,op);SelectObject(dc,ob);DeleteObject(pen);DeleteObject(brush);
}
static void draw(HDC dc,const wchar_t *s,int x,int y,int w,int h,HFONT f,COLORREF color,UINT flags){
    if(w<=0||h<=0)return;
    RECT r=rect(x,y,w,h);HGDIOBJ old=SelectObject(dc,f);SetTextColor(dc,color);SetBkMode(dc,1);
    if(lang==AR&&!(flags&DT_CENTER))flags|=DT_RTLREADING|DT_RIGHT;
    DrawTextW(dc,s,-1,&r,flags|DT_NOPREFIX);
    SelectObject(dc,old);
}
static void text(HDC d,const wchar_t *s,int x,int y,int w,int h,HFONT f,COLORREF color){draw(d,s,x,y,w,h,f,color,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS);}
static void note(HDC d,const wchar_t *s,int x,int y,int w,int h,COLORREF color){draw(d,s,x,y,w,h,small,color,DT_WORDBREAK|DT_END_ELLIPSIS);}
static void center(HDC d,const wchar_t *s,int x,int y,int w,int h,HFONT f,COLORREF color){draw(d,s,x,y,w,h,f,color,DT_CENTER|DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS);}
static void stroke(HDC d,int x,int y,int x2,int y2,COLORREF color,int weight){HPEN p=CreatePen(0,px(weight),color);HGDIOBJ old=SelectObject(d,p);MoveToEx(d,px(x),px(y),0);LineTo(d,px(x2),px(y2));SelectObject(d,old);DeleteObject(p);}
static void value_size(wchar_t *out,size_t cap,uint64_t bytes){WBuf b;winit(&b,out,cap);wsize(&b,bytes,lang);}
static void value_num(wchar_t *out,size_t cap,uint64_t n,const wchar_t *suffix){WBuf b;winit(&b,out,cap);wvalue(&b,n,suffix,lang);}
static void value_count(wchar_t *out,size_t cap,uint64_t n){WBuf b;winit(&b,out,cap);wnum(&b,n);}
static void value_mix(wchar_t *out,size_t cap,const wchar_t *a,const wchar_t *b){WBuf w;winit(&w,out,cap);wstring(&w,a,lang);wcat(&w,L"  •  ");wstring(&w,b,lang);}
static void card(HDC d,int x,int y,int w,int h,const wchar_t *label,const wchar_t *value,const wchar_t *caption){
    rounded(d,x,y,w,h,15,c.card,c.border);text(d,label,x+14,y+10,w-28,20,small,c.muted);
    text(d,value,x+14,y+32,w-28,36,hero,c.text);
    if(caption&&*caption)text(d,caption,x+14,y+h-28,w-28,20,small,c.muted);
}
static COLORREF status_color(unsigned s){return s==0?c.muted:s==1?c.green:c.amber;}
/* Draw a scale-aware generic silhouette, not a measured chip count or key position. */
static void module_diagram(HDC d,const RamModule *r,int x,int y,int w,int h){
    unsigned f=r->form;
    int socket=f==8||f==12;
    int ratio=f==8?425:f==12?232:f==17?200:155;
    int bw=min(w-12,(h-10)*ratio/100),bh=bw*100/ratio;if(bh>h-10)bh=h-10;
    if(bw<32||bh<12)return;
    int bx=x+(w-bw)/2,by=y+(h-bh)/2;
    if(r->status==0){
        if(socket){int rail=max(10,bh/3),ry=y+(h-rail)/2;
            rounded(d,bx,ry,bw,rail,6,c.track,c.border);rounded(d,bx+7,ry+3,bw-14,max(2,rail-6),3,c.bg,c.border);
            block(d,bx-5,ry+1,5,rail-2,c.muted);block(d,bx+bw,ry+1,5,rail-2,c.muted);
        }else rounded(d,bx,by,bw,bh,8,c.track,c.border);
        return;
    }
    if(r->status==2){rounded(d,bx,by,bw,bh,8,c.track,c.amber);center(d,L"?",bx,by,bw,bh,title,c.amber);return;}
    if(socket){
        COLORREF pcb=theme?RGB(24,101,84):RGB(28,112,93);
        rounded(d,bx,by,bw,bh,5,pcb,RGB(35,153,122));
        int ch=max(4,bh/2),cw=max(4,(bw-18)-(f==12?3:7)*3);unsigned chips=f==12?4:8;cw/=chips;
        int cy=by+max(3,bh/8),gap=3;
        int total=(int)chips*cw+((int)chips-1)*gap;
        int sx=bx+(bw-total)/2;
        for(unsigned i=0;i<chips;i++)rounded(d,sx+(int)i*(cw+gap),cy,cw,ch,3,RGB(16,31,38),RGB(43,61,64));
        int contact=max(3,bh/8),bottom=by+bh-contact-1;
        /* Continuous comb intentionally does not imply a measured notch or exact pitch. */
        for(int j=bx+5;j<bx+bw-4;j+=4)block(d,j,bottom,2,contact,RGB(224,183,77));
        block(d,bx+2,by+bh-2,bw-4,1,RGB(82,166,124));
    }else if(f==17){
        rounded(d,bx,by,bw,bh,7,RGB(24,101,84),RGB(35,153,122));
        rounded(d,bx+bw/4,by+bh/5,bw/2,bh*3/5,4,RGB(25,42,52),RGB(93,116,123));
        center(d,L"CAMM",bx,by,bw,bh,small,RGB(222,240,231));
    }else{
        rounded(d,bx,by,bw,bh,8,c.card_alt,c.border);
        center(d,*memory_type(r->type)?memory_type(r->type):L"RAM",bx,by,bw,bh,bold,c.text);
    }
}
static void slot_title(wchar_t *out,size_t cap,const RamModule *r,unsigned i){WBuf b;winit(&b,out,cap);wcat(&b,t(K_SLOT));wchr(&b,L' ');wnum(&b,i+1);if(*r->locator){wcat(&b,L"  •  ");wcat(&b,r->locator);}}
static void overview(HDC d,int x,int y,int w,int h){
    wchar_t a[256],b[256],v[256];
    int gap=12,cw=(w-gap*3)/4;
    value_size(a,256,model.installed_bytes);value_size(b,256,model.visible_bytes);
    card(d,x,y,cw,104,t(K_INSTALLED),a,L"");card(d,x+cw+gap,y,cw,104,t(K_VISIBLE),b,L"");
    value_size(a,256,model.max_known?model.max_bytes:0);card(d,x+(cw+gap)*2,y,cw,104,t(K_MAXIMUM),a,L"SMBIOS Type 16");
    WBuf z;winit(&z,a,256);wnum(&z,model.used);wcat(&z,L" / ");wnum(&z,model.count);
    winit(&z,b,256);wnum(&z,model.empty);wchr(&z,L' ');wcat(&z,t(K_EMPTY));wcat(&z,L"  •  ");wnum(&z,model.unknown);wchr(&z,L' ');wcat(&z,t(K_UNCERTAIN));
    card(d,x+(cw+gap)*3,y,w-(cw+gap)*3,104,t(K_DEVICES),a,b);
    text(d,t(K_SLOTS),x,y+120,w,28,bold,c.text);note(d,t(K_SCHEMATIC),x,y+150,w,32,c.muted);
    int rows=max(1,(h-300)/154),cols=(w>=660?2:1);slot_page=min(rows*cols,16);
    if(first_slot>=(int)model.count)first_slot=0;
    int sw=(w-gap*(cols-1))/cols,gridy=y+191;
    hit_count=0;
    if(!model.count){rounded(d,x,gridy,w,120,14,c.card,c.border);center(d,t(K_NO_MODULES),x+10,gridy+10,w-20,100,bold,c.muted);}
    for(int i=0;i<slot_page&&first_slot+i<(int)model.count;i++){
        unsigned index=(unsigned)(first_slot+i);const RamModule *r=&model.modules[index];
        int sx=x+(i%cols)*(sw+gap),sy=gridy+(i/cols)*154;
        rounded(d,sx,sy,sw,144,14,c.card,c.border);
        slot_title(a,256,r,index);text(d,a,sx+14,sy+10,sw-28,22,bold,c.text);
        module_diagram(d,r,sx+14,sy+38,sw/2-20,65);
        int dx=sx+sw/2, dw=sw/2-12;
        if(r->status==1)value_size(a,256,r->bytes);else copy_w(a,256,status_text(lang,r->status));
        text(d,a,dx,sy+39,dw,32,title,status_color(r->status));
        value_mix(a,256,form_type(r->form),memory_type(r->type));text(d,a,dx,sy+71,dw,20,small,c.muted);
        if(r->status==1){value_num(v,256,r->configured,L" MT/s");text(d,v,dx,sy+93,dw,20,font,c.text);}
        if(r->status&&*r->manufacturer)text(d,r->manufacturer,sx+14,sy+118,sw-28,18,small,c.muted);
        if(hit_count<16){hit_slots[hit_count]=rect(sx,sy,sw,144);hit_index[hit_count++]=(int)index;}
    }
    int foot=y+h-76;
    int shown=min(slot_page,max(0,(int)model.count-first_slot));
    int used_rows=max(1,(shown+cols-1)/cols);
    int info_y=gridy+used_rows*154+8,info_h=foot-info_y-12;
    if(info_h>=138){
        int iw=(w-12)/2;
        rounded(d,x,info_y,iw,info_h,15,c.card,c.border);
        text(d,t(K_MODEL),x+16,info_y+12,iw-32,20,small,c.muted);
        value_mix(a,256,model.system_maker,model.system_model);
        text(d,a,x+16,info_y+33,iw-32,26,bold,c.text);
        text(d,t(K_BOARD),x+16,info_y+65,iw-32,18,small,c.muted);
        value_mix(a,256,model.board_maker,model.board_model);
        text(d,a,x+16,info_y+85,iw-32,26,font,c.text);
        WBuf vbuf;winit(&vbuf,a,256);wcat(&vbuf,t(K_SMBIOS));wcat(&vbuf,L": ");
        if(model.valid){wnum(&vbuf,model.smbios_major);wchr(&vbuf,L'.');wnum(&vbuf,model.smbios_minor);}else wcat(&vbuf,t(K_UNKNOWN));
        text(d,a,x+16,info_y+info_h-26,iw-32,18,small,c.muted);
        int rx=x+iw+12,rw=w-iw-12;
        rounded(d,rx,info_y,rw,info_h,15,c.card,c.border);
        text(d,t(K_MAXIMUM),rx+16,info_y+12,rw-32,20,small,c.muted);
        winit(&vbuf,a,256);wsize(&vbuf,model.installed_bytes,lang);wcat(&vbuf,L" / ");wsize(&vbuf,model.max_known?model.max_bytes:0,lang);
        text(d,a,rx+16,info_y+32,rw-32,32,title,c.text);
        if(model.max_known&&model.max_bytes&&model.installed_bytes){
            int bar=rw-32;uint64_t percent=model.installed_bytes>=model.max_bytes?100:(model.installed_bytes/(model.max_bytes/100+1));
            rounded(d,rx+16,info_y+72,bar,13,8,c.track,c.track);
            if(percent)rounded(d,rx+16,info_y+72,bar*(int)percent/100,13,8,c.accent,c.accent);
        }
        note(d,t(K_LIMIT_2),rx+16,info_y+info_h-40,rw-32,35,c.muted);
    }
    if(model.partial)note(d,t(K_PARTIAL),x,foot,w,34,c.amber);
    else if(!model.valid)note(d,t(K_NO_FIRMWARE),x,foot,w,34,c.amber);
    else if(model.declared_known&&model.declared!=model.count)note(d,t(K_MISMATCH),x,foot,w,34,c.amber);
    else if(model.installed_bytes&&model.module_bytes&&model.installed_bytes!=model.module_bytes)note(d,t(K_SIZE_DISAGREES),x,foot,w,34,c.amber);
    else if(info_h<138){value_mix(a,256,model.system_maker,model.system_model);text(d,a,x,foot,w,20,small,c.muted);}
    WBuf p;winit(&p,a,256);if(model.count){wnum(&p,first_slot+1);wcat(&p,L"–");wnum(&p,min(first_slot+slot_page,(int)model.count));}else wnum(&p,0);wcat(&p,L" / ");wnum(&p,model.count);
    text(d,a,x,foot+36,w-240,24,font,c.muted);
}
static void kv(HDC d,int x,int y,int w,Key k,const wchar_t *v){
    text(d,t(k),x,y,w,18,small,c.muted);text(d,*v?v:t(K_UNKNOWN),x,y+19,w,25,font,c.text);
}
static void modules(HDC d,int x,int y,int w,int h){
    (void)h;wchar_t a[256],b[256];hit_count=0;
    if(!model.count){rounded(d,x,y,w,160,15,c.card,c.border);center(d,t(K_NO_MODULES),x+10,y+10,w-20,140,title,c.muted);return;}
    RamModule *r=&model.modules[selected];int top=176;
    rounded(d,x,y,w,top,15,c.card,c.border);
    slot_title(a,256,r,selected);text(d,a,x+18,y+9,w-36,28,title,c.text);
    int picture_w=max(150,w/2-24);module_diagram(d,r,x+12,y+42,picture_w,92);
    note(d,t(K_GENERIC_DIAGRAM),x+18,y+139,picture_w-12,30,c.muted);
    int dx=x+w/2, dw=w/2-16;
    if(r->status==1)value_size(a,256,r->bytes);else copy_w(a,256,status_text(lang,r->status));
    text(d,a,dx,y+47,dw,42,hero,status_color(r->status));
    value_mix(b,256,form_type(r->form),memory_type(r->type));text(d,b,dx,y+92,dw,24,bold,c.text);
    if(standard_pins(r)){WBuf p;winit(&p,b,256);wnum(&p,standard_pins(r));wcat(&p,L"  ");wcat(&p,t(K_PINS));text(d,b,dx,y+120,dw,22,small,c.muted);}
    int by=y+top+12,mh=h-top-58;
    rounded(d,x,by,w,mh,15,c.card,c.border);
    int col=(w-48)/3,x1=x+15,x2=x1+col+8,x3=x2+col+8;
    int yy=by+12,dy=min(78,max(48,(mh-52)/5));
    kv(d,x1,yy,col,K_MANUFACTURER,r->status?r->manufacturer:L"");kv(d,x2,yy,col,K_PART,r->status?r->part:L"");kv(d,x3,yy,col,K_SERIAL,r->status?(serials?r->serial:t(K_SERIAL_HIDDEN)):L"");
    yy+=dy;kv(d,x1,yy,col,K_LOCATOR,r->locator);kv(d,x2,yy,col,K_BANK,r->bank);value_count(a,256,r->handle);kv(d,x3,yy,col,K_HANDLE,a);
    yy+=dy;value_num(a,256,r->status?r->speed:0,L" MT/s");kv(d,x1,yy,col,K_SPEED,a);value_num(a,256,r->status?r->configured:0,L" MT/s");kv(d,x2,yy,col,K_CONFIGURED,a);value_num(a,256,r->status?r->rank:0,L"");kv(d,x3,yy,col,K_RANK,a);
    yy+=dy;value_num(a,256,r->status?r->data_width:0,L" bit");kv(d,x1,yy,col,K_DATA_WIDTH,a);value_num(a,256,r->status?r->total_width:0,L" bit");kv(d,x2,yy,col,K_TOTAL_WIDTH,a);
    const wchar_t *ec=t(K_UNKNOWN);for(unsigned i=0;i<model.array_count;i++)if(model.arrays[i].handle==r->array_handle)ec=ecc_text(lang,model.arrays[i].ecc);kv(d,x3,yy,col,K_ECC,ec);
    yy+=dy;value_num(a,256,r->status?r->min_mv:0,L" mV");kv(d,x1,yy,col,K_MIN_VOLT,a);value_num(a,256,r->status?r->max_mv:0,L" mV");kv(d,x2,yy,col,K_MAX_VOLT,a);value_num(a,256,r->status?r->configured_mv:0,L" mV");kv(d,x3,yy,col,K_VOLTAGE,a);
    if(mh>300)note(d,t(K_FIRMWARE_NOTE),x+15,by+mh-38,w-30,32,c.muted);
    
}
static void live(HDC d,int x,int y,int w,int h){
    wchar_t a[256];int cw=(w-24)/3;
    uint64_t used=model.visible_bytes>=model.available_bytes?model.visible_bytes-model.available_bytes:0;
    value_size(a,256,used);if(model.visible_bytes&&!used)copy_w(a,256,L"0 B");card(d,x,y,cw,104,t(K_USED),a,L"");
    value_size(a,256,model.available_bytes);if(model.visible_bytes&&!model.available_bytes)copy_w(a,256,L"0 B");card(d,x+cw+12,y,cw,104,t(K_AVAILABLE),a,L"");
    if(model.visible_bytes){WBuf z;winit(&z,a,256);wnum(&z,model.load);wchr(&z,L'%');}else copy_w(a,256,t(K_UNKNOWN));
    card(d,x+(cw+12)*2,y,w-(cw+12)*2,104,t(K_LOAD),a,L"");
    int by=y+122,bh=132;
    rounded(d,x,by,w,bh,15,c.card,c.border);text(d,t(K_VISIBLE),x+18,by+12,w-36,25,bold,c.text);
    value_size(a,256,model.visible_bytes);text(d,a,x+18,by+40,w-36,36,hero,c.text);
    rounded(d,x+18,by+87,w-36,16,9,c.track,c.track);if(model.visible_bytes&&model.load)rounded(d,x+18,by+87,(w-36)*(int)model.load/100,16,9,c.accent,c.accent);
    int gy=by+bh+12,gh=max(130,h-(gy-y)-42);
    rounded(d,x,gy,w,gh,15,c.card,c.border);text(d,t(K_HISTORY),x+18,gy+10,w-36,26,bold,c.text);
    int gx=x+44,gy0=gy+48,gw=w-64,plot_h=gh-68;
    for(int i=0;i<=4;i++){int p=gy0+plot_h*i/4;stroke(d,gx,p,gx+gw,p,c.border,1);WBuf z;winit(&z,a,256);wnum(&z,100-i*25);wchr(&z,L'%');text(d,a,x+9,p-9,34,18,small,c.muted);}
    if(hist_count>0){
        int ox=-1,oy=-1;for(unsigned i=0;i<hist_count;i++){unsigned j=(hist_pos+60-hist_count+i)%60;int pi=gx+gw*(60-hist_count+i)/59,py=gy0+plot_h-(plot_h*(int)history[j]/100);if(ox>=0)stroke(d,ox,oy,pi,py,c.accent,2);else block(d,pi,py,3,3,c.accent);ox=pi;oy=py;}
    }
    note(d,t(K_LIVE_SOURCE),x,y+h-32,w,25,c.muted);
}
static void about(HDC d,int x,int y,int w,int h){
    (void)h;rounded(d,x,y,w,138,15,c.card,c.border);
    text(d,L"RAM Slot Inspector 3.0.0",x+20,y+16,w-40,35,title,c.text);
    note(d,t(K_SOURCE),x+20,y+58,w-40,28,c.muted);note(d,t(K_PRIVACY),x+20,y+88,w-40,38,c.muted);
    int by=y+152;rounded(d,x,by,w,264,15,c.card,c.border);text(d,t(K_LIMITS),x+20,by+14,w-40,30,bold,c.text);
    const Key ks[5]={K_LIMIT_1,K_LIMIT_2,K_LIMIT_3,K_LIMIT_4,K_FIRMWARE_NOTE};
    for(int i=0;i<5;i++)note(d,t(ks[i]),x+20,by+52+i*38,w-40,36,c.muted);
    note(d,t(K_LICENSE),x,by+280,w,44,c.muted);
}
static void ascii_w(wchar_t *o,size_t cap,const char *s){size_t i=0;while(i+1<cap&&s[i]){o[i]=(unsigned char)s[i];i++;}o[i]=0;}
static void hex_w(wchar_t *o,unsigned n,unsigned digits){static const wchar_t hex[]=L"0123456789ABCDEF";for(unsigned i=0;i<digits;i++)o[i]=hex[(n>>(4*(digits-i-1)))&15];o[digits]=0;}
static void fmt_decimal(wchar_t *o,size_t cap,uint64_t val,unsigned divisor,const wchar_t *suffix){WBuf b;winit(&b,o,cap);if(!val){wcat(&b,L"—");return;}wnum(&b,val/divisor);wchr(&b,L'.');wnum(&b,((val%divisor)*10u)/divisor);wcat(&b,suffix);}
static void manufacturer_text(wchar_t *a,size_t n,unsigned id){const wchar_t *name=spd_manufacturer((uint16_t)id);if(*name){copy_w(a,n,name);return;}if(!id||id==0x7f7f){copy_w(a,n,t(K_UNKNOWN));return;}wchar_t h[5];hex_w(h,id,4);WBuf b;winit(&b,a,n);wcat(&b,L"JEP106 0x");wcat(&b,h);}
static void field(HDC d,int x,int y,int w,const wchar_t *label,const wchar_t *val){text(d,label,x,y,w/2,24,small,c.muted);text(d,val,x+w/2,y,w-w/2,24,bold,c.text);}
static const wchar_t *crc_text(unsigned r){return t(r==1?K_CRC_OK:r==2?K_CRC_FAIL:K_CRC_NONE);}
static const wchar_t *kind_name(unsigned k){switch(k){case SPD_JEDEC:return L"JEDEC";case SPD_XMP2:return L"XMP 2.0";case SPD_XMP3:return L"XMP 3.0";case SPD_EXPO:return L"EXPO";default:return L"SPD";}}
static void spd_page(HDC d,int x,int y,int w,int h){
    wchar_t a[128],b[128],z[128];WBuf wb;int yy=y+98;
    if(!spd_len){rounded(d,x,yy,w,230,16,c.card,c.border);center(d,L"SPD",x,yy+24,w,55,hero,c.accent);note(d,t(K_SPD_EMPTY),x+30,yy+100,w-60,85,c.muted);return;}
    int headw=(w-24)/3;
    value_count(a,128,spd_len);card(d,x,yy,headw,88,t(K_TYPE),spd_info.valid?spd_type_name(spd_info.type):L"SPD",t(spd_source==1?K_SPD_FILE:K_SPD_DEVICE));
    card(d,x+headw+12,yy,headw,88,L"CRC",crc_text(spd_info.base_crc),L"CRC-16");
    card(d,x+(headw+12)*2,yy,w-(headw+12)*2,88,L"SPD • B",a,spd_info.partial?t(K_PARTIAL):L"");
    yy+=100;
    if(spd_tab==0){
        rounded(d,x,yy,w,h-204,14,c.card,c.border);
        if(!spd_info.valid){note(d,t(K_SPD_UNSUPPORTED),x+16,yy+16,w-32,60,c.amber);return;}
        int cw=(w-42)/2,lx=x+15,rx=lx+cw+12;
        hex_w(a,spd_info.revision,2);field(d,lx,yy+12,cw,t(K_REVISION),a);
        field(d,rx,yy+12,cw,t(K_FORM),spd_form_name(spd_info.module_type));
        value_size(a,128,spd_info.capacity_bytes);field(d,lx,yy+39,cw,t(K_CAPACITY),a);
        value_num(a,128,spd_info.rank,L"");field(d,rx,yy+39,cw,t(K_RANK),a);
        ascii_w(a,128,spd_info.part);field(d,lx,yy+66,cw,t(K_PART),*a?a:L"—");
        manufacturer_text(a,128,spd_info.module_mfg);field(d,rx,yy+66,cw,t(K_MANUFACTURER),a);
        manufacturer_text(a,128,spd_info.dram_mfg);field(d,lx,yy+93,cw,t(K_DRAM_MFG),a);
        manufacturer_text(a,128,spd_info.hub_mfg);field(d,rx,yy+93,cw,t(K_HUB_MFG),a);
        manufacturer_text(a,128,spd_info.pmic_mfg);field(d,lx,yy+120,cw,t(K_PMIC_MFG),a);
        value_num(a,128,spd_info.bus_width,L"bit");field(d,rx,yy+120,cw,spd_info.type==18?L"SPD / CH (bit)":t(K_DATA_WIDTH),a);
        text(d,t(K_CRC_REGIONS),lx,yy+154,w-30,24,bold,c.text);
        /* Byte coverage strip: actual integrity regions, not module topology. */
        int mw=w-32;rounded(d,lx,yy+182,mw,17,7,c.track,c.border);
        for(unsigned i=0;i<spd_info.region_count;i++){const SpdRegion *r=&spd_info.regions[i];int at=(int)((uint64_t)mw*r->offset/spd_len),len=max(2,(int)((uint64_t)mw*r->length/spd_len));block(d,lx+at,yy+185,min(len,mw-at),11,r->result==1?c.green:c.amber);}
        text(d,L"0x0000",lx,yy+202,mw/2,19,small,c.muted);hex_w(a,(unsigned)spd_len-1,4);center(d,a,lx+mw-65,yy+202,65,19,small,c.muted);
        int rh=23,limit=max(1,(h-430)/rh);
        for(unsigned i=0;i<spd_info.region_count&&i<(unsigned)limit;i++){
            const SpdRegion *r=&spd_info.regions[i];int ry=yy+226+(int)i*rh;
            hex_w(a,r->offset,4);hex_w(b,r->offset+r->length-1,4);winit(&wb,z,128);wcat(&wb,a);wcat(&wb,L" – ");wcat(&wb,b);
            text(d,z,lx,ry,150,22,font,c.text);
            text(d,crc_text(r->result),lx+160,ry,w-193,22,small,r->result==1?c.green:r->result==2?c.amber:c.muted);
        }
    }else if(spd_tab==1){
        note(d,t(K_SPD_PROFILE_NOTE),x,yy,w,36,c.muted);yy+=38;
        rounded(d,x,yy,w,h-246,14,c.card,c.border);
        int rows=max(1,(h-360)/30),col=w/12;profile_y=yy+34;const wchar_t *heads[]={t(K_PROFILES),L"MT/s",L"CL",L"tRCD",L"tRP",L"tRAS",L"tRC",L"VDD",L"VDDQ",L"CRC"};
        for(int i=0;i<10;i++)center(d,heads[i],x+(i?col*3+(i-1)*col:0),yy+4,i?col:col*3,27,small,c.muted);
        if(!spd_info.profile_count)note(d,t(K_NO_PROFILES),x+16,yy+40,w-32,55,c.muted);
        for(int j=0;j<rows&&(unsigned)(profile_page+j)<spd_info.profile_count;j++){
            const SpdProfile *p=&spd_info.profiles[profile_page+j];int ry=yy+34+j*30;
            if(profile_page+j==profile_selected)rounded(d,x+3,ry,w-6,29,6,c.track,c.accent);else if(j%2==0)block(d,x+3,ry,w-6,29,c.card_alt);
            winit(&wb,a,128);wcat(&wb,kind_name(p->kind));wchr(&wb,L' ');if(p->kind==SPD_JEDEC&&p->index)wchr(&wb,L'~');wnum(&wb,p->index);
            if(p->name[0]){ascii_w(b,128,p->name);wcat(&wb,L" · ");wcat(&wb,b);}
            text(d,a,x+8,ry,col*3-12,28,small,c.accent);
            unsigned vals[]={p->rate,p->cl,p->timing_ck[SPD_TRCD],p->timing_ck[SPD_TRP],p->timing_ck[SPD_TRAS],p->timing_ck[SPD_TRC],p->vdd_mv,p->vddq_mv};
            for(int i=0;i<8;i++){if(i>=6)value_num(a,128,vals[i],L" mV");else value_num(a,128,vals[i],L"");center(d,a,x+col*3+i*col,ry,col,28,small,c.text);}
            center(d,p->crc==1?L"✓":p->crc==2?L"×":L"—",x+col*11,ry,col,28,bold,p->crc==1?c.green:p->crc==2?c.amber:c.muted);
        }
        profile_rows=rows;
        if((unsigned)profile_selected<spd_info.profile_count){
            const SpdProfile *p=&spd_info.profiles[profile_selected];int ry=yy+35+rows*30+5;winit(&wb,a,128);wcat(&wb,L"tCK ");wnum(&wb,p->tck_ps);wcat(&wb,L" ps  •  tWR ");if(p->timing_ps[SPD_TWR])wnum(&wb,p->timing_ps[SPD_TWR]);else wcat(&wb,L"—");wcat(&wb,L" ps  •  tRFC1 ");if(p->timing_ps[SPD_TRFC1])wnum(&wb,p->timing_ps[SPD_TRFC1]);else wcat(&wb,L"—");wcat(&wb,L" ps");text(d,a,x+10,ry,w-20,25,small,c.accent);
            winit(&wb,a,128);wcat(&wb,L"tRFC2 ");if(p->timing_ps[SPD_TRFC2])wnum(&wb,p->timing_ps[SPD_TRFC2]);else wcat(&wb,L"—");wcat(&wb,L" ps  •  tRFC4 / tRFCsb ");if(p->timing_ps[SPD_TRFCSB])wnum(&wb,p->timing_ps[SPD_TRFCSB]);else wcat(&wb,L"—");wcat(&wb,L" ps");text(d,a,x+10,ry+22,w-20,22,small,c.muted);
        }
    }else{
        int cellw=max(23,(w-108)/16),cellh=min(23,max(17,(h-274)/16));int sx=x+64,sy=yy+30;hex_cell_x=sx;hex_cell_y=sy;hex_cell_w=cellw;hex_cell_h=cellh;
        rounded(d,x,yy,w,h-203,14,c.card,c.border);
        for(int i=0;i<16;i++){hex_w(a,i,1);center(d,a,sx+i*cellw,yy+4,cellw,23,small,c.muted);}
        for(int r=0;r<16;r++){unsigned off=(unsigned)hex_page*256+r*16;hex_w(a,off,4);text(d,a,x+12,sy+r*cellh,48,cellh,small,c.muted);
            for(int j=0;j<16;j++){unsigned at=off+j;if(at>=spd_len)continue;int xx=sx+j*cellw, ry=sy+r*cellh;unsigned v=spd_bytes[at];COLORREF fill=at==(unsigned)hex_selected?c.accent:(v==0||v==255?c.card:c.card_alt);block(d,xx+1,ry+1,cellw-2,cellh-2,fill);hex_w(a,v,2);center(d,a,xx,ry,cellw,cellh,small,at==(unsigned)hex_selected?c.onaccent:c.text);}
        }
        int sy2=sy+16*cellh+5;
        if(hex_selected>=0&&(unsigned)hex_selected<spd_len){unsigned v=spd_bytes[hex_selected];hex_w(a,(unsigned)hex_selected,4);hex_w(b,v,2);winit(&wb,z,128);wcat(&wb,L"0x");wcat(&wb,a);wcat(&wb,L"   ·   0x");wcat(&wb,b);wcat(&wb,L"   ·   ");for(int i=7;i>=0;i--)wchr(&wb,(v&(1u<<i))?L'1':L'0');wcat(&wb,L"   ·   ");wchr(&wb,v>=32&&v<=126?(wchar_t)v:L'.');text(d,z,x+14,sy2,w-28,26,bold,c.accent);}
        else text(d,t(K_SPD_SELECT_BYTE),x+14,sy2,w-28,26,small,c.muted);
    }
}
static void perf_page(HDC d,int x,int y,int w,int h){
    BenchResult b;bench_snapshot(&b);wchar_t a[128];int cw=(w-36)/4;
    const Key names[]={K_READ,K_WRITE,K_COPY_SPEED,K_LATENCY};uint64_t vals[]={b.read_mibs,b.write_mibs,b.copy_mibs,b.latency_ps};
    for(int i=0;i<4;i++){if(i==3)fmt_decimal(a,128,vals[i],1000,L" ns");else value_num(a,128,vals[i],L" MiB/s");card(d,x+i*(cw+12),y+70,i==3?w-3*(cw+12):cw,100,t(names[i]),a,L"");}
    int yy=y+186;rounded(d,x,yy,w,158,14,c.card,c.border);Key states[]={K_IDLE,K_RUNNING,K_DONE,K_CANCELLED,K_FAILED,K_MEM_ERRORS};
    text(d,t(states[b.state<=5?b.state:4]),x+16,yy+12,w-32,28,title,c.text);
    value_num(a,128,b.percent,L"%");text(d,a,x+w-100,yy+15,80,25,bold,c.accent);
    rounded(d,x+16,yy+54,w-32,15,8,c.track,c.track);if(b.percent)rounded(d,x+16,yy+54,(w-32)*(int)b.percent/100,15,8,c.accent,c.accent);
    if(b.state==1){int xx=x+16+(int)(anim_tick%((unsigned)max(1,w-45)));block(d,xx,yy+54,4,15,c.green);}
    value_count(a,128,b.errors);field(d,x+16,yy+84,(w-44)/2,t(K_ERRORS),a);
    if(b.checked_bytes)value_size(a,128,b.checked_bytes);else copy_w(a,128,L"0 B");field(d,x+w/2+6,yy+84,w/2-22,t(K_CHECKED),a);
    int by=yy+171;
    if(h>525){rounded(d,x,by,w,140,14,c.card,c.border);uint64_t peak=1;for(int i=0;i<3;i++)if(vals[i]>peak)peak=vals[i];
        for(int i=0;i<3;i++){int ry=by+13+i*38;text(d,t(names[i]),x+15,ry,100,26,small,c.muted);int len=w-220;rounded(d,x+115,ry+6,len,14,7,c.track,c.track);if(vals[i])rounded(d,x+115,ry+6,max(2,(int)(vals[i]*len/peak)),14,7,i==0?c.accent:i==1?c.green:c.amber,i==0?c.accent:i==1?c.green:c.amber);if(vals[i])value_num(a,128,vals[i],L" MiB/s");else copy_w(a,128,L"—");text(d,a,x+w-98,ry,90,26,small,c.text);}
        by+=154;
    }
    note(d,t(K_BENCH_NOTE),x+4,by,w-8,max(30,h-by+y),c.muted);
}
static void hardware_page(HDC d,int x,int y,int w,int h){
    wchar_t a[128];WBuf b;ascii_w(a,128,hw.cpu_vendor);int cw=(w-12)/2;
    card(d,x,y+56,cw,97,L"CPU",*a?a:L"—",hw.vendor==RSI_VENDOR_INTEL?L"Intel":hw.vendor==RSI_VENDOR_AMD?L"AMD":L"—");
    card(d,x+cw+12,y+56,w-cw-12,97,t(K_PROVIDER),t(hw.connected?K_CONNECTED:K_DISCONNECTED),L"RSI / 3.0");
    int yy=y+165;rounded(d,x,yy,w,198,14,c.card,c.border);
    if(telemetry.valid&RSI_TEMPERATURE_VALID){int v=telemetry.temperature_milli_c;winit(&b,a,128);if(v<0){wchr(&b,L'-');v=-v;}wnum(&b,(unsigned)v/1000);wchr(&b,L'.');wnum(&b,((unsigned)v%1000)/100);wcat(&b,L" °C");}else copy_w(a,128,L"—");
    field(d,x+16,yy+15,w-32,t(K_TEMP),a);
    if(telemetry.valid&RSI_CLOCK_VALID)fmt_decimal(a,128,telemetry.clock_khz,1000,L" MHz");else copy_w(a,128,L"—");
    field(d,x+16,yy+50,w-32,t(K_CLOCK),a);
    winit(&b,a,128);if(telemetry.valid&RSI_TIMINGS_VALID){wnum(&b,telemetry.cl);wchr(&b,L'-');wnum(&b,telemetry.trcd);wchr(&b,L'-');wnum(&b,telemetry.trp);wchr(&b,L'-');wnum(&b,telemetry.tras);}else wcat(&b,L"—");
    field(d,x+16,yy+85,w-32,t(K_ACTIVE_TIMINGS),a);
    value_num(a,128,(telemetry.valid&RSI_CHANNEL_VALID)?telemetry.channels:0,L"");field(d,x+16,yy+120,w-32,t(K_CHANNELS),a);
    value_count(a,128,hw_slot);field(d,x+16,yy+155,w-32,t(K_DEVICE_INDEX),a);
    note(d,t(K_HW_NOTE),x,yy+214,w,max(48,h-yy+y-215),c.muted);
}

static void draw_ui(HDC d){
    block(d,0,0,ww,hh,c.bg);block(d,0,0,196,hh,c.side);block(d,195,0,1,hh,c.border);
    rounded(d,16,18,34,34,10,c.accent,c.accent);
    for(int i=0;i<3;i++)block(d,23+i*7,27,4,15,c.onaccent);
    text(d,L"RAM Slot",60,15,130,23,bold,c.text);text(d,L"Inspector",60,38,130,20,font,c.muted);
    text(d,L"v3.0.0",16,hh-55,164,22,small,c.muted);

    int x=216,w=ww-236,y=100,h=hh-116;
    text(d,t(navkeys[panel]),x,18,ww-x-370,34,title,c.text);
    note(d,t(panel==SPD_PANEL?K_SPD_SOURCE:panel==HW_PANEL?K_HW_NOTE:panel==PERF_PANEL?K_LIVE_SOURCE:K_SOURCE),x,59,w,36,c.muted);
    hit_count=0;
    if(panel==FIRST_PANEL)overview(d,x,y,w,h);
    else if(panel==MODULE_PANEL)modules(d,x,y,w,h);
    else if(panel==LIVE_PANEL)live(d,x,y,w,h);
    else if(panel==REPORT_PANEL){note(d,t(K_REPORT_PRIVACY),x,y,w,34,c.muted);}
    else if(panel==SPD_PANEL)spd_page(d,x,y,w,h);
    else if(panel==PERF_PANEL)perf_page(d,x,y,w,h);
    else if(panel==HW_PANEL)hardware_page(d,x,y,w,h);
    else about(d,x,y,w,h);
}
static void place(HWND b,int x,int y,int w,int h,int visible){
    if(!b)return;
    MoveWindow(b,px(x),px(y),px(w),px(h),1);ShowWindow(b,visible?5:0);
}
static void button_texts(void){
    for(int i=0;i<8;i++)SetWindowTextW(nav[i],t(navkeys[i]));
    SetWindowTextW(refresh_btn,t(K_REFRESH));SetWindowTextW(lang_btn,language_name(lang));
    SetWindowTextW(theme_btn,theme?t(K_LIGHT):t(K_DARK));
    SetWindowTextW(prev_btn,t(K_PREVIOUS));SetWindowTextW(next_btn,t(K_NEXT));
    SetWindowTextW(serial_btn,serials?t(K_HIDE_SERIALS):t(K_SHOW_SERIALS));
    for(int i=0;i<EXTRA_COUNT;i++)if(extra[i])SetWindowTextW(extra[i],t(extra_keys[i]));
    SetWindowTextW(copy_btn,t(K_COPY));SetWindowTextW(txt_btn,t(K_SAVE_TEXT));SetWindowTextW(json_btn,t(K_SAVE_JSON));
}
static void layout(void){
    if(!main_window||!edit)return;
    RECT cr;if(!GetClientRect(main_window,&cr))return;
    ww=cr.right*96/dpi;hh=cr.bottom*96/dpi;
    for(int i=0;i<8;i++){place(nav[i],12,104+i*49,172,42,1);InvalidateRect(nav[i],0,1);}
    place(refresh_btn,ww-348,17,104,38,1);
    place(lang_btn,ww-234,17,116,38,1);
    place(theme_btn,ww-108,17,88,38,1);
    int pwidth=ww-236,h=hh-116;
    int cols=pwidth>=660?2:1;slot_page=min(max(1,(h-300)/154)*cols,16);
    if(first_slot<0)first_slot=0;
    if(first_slot>=(int)model.count)first_slot=0;
    int list=panel==FIRST_PANEL,detail=panel==MODULE_PANEL,rp=panel==REPORT_PANEL;
    place(prev_btn,ww-228,hh-48,98,34,list||detail);
    place(next_btn,ww-122,hh-48,102,34,list||detail);
    EnableWindow(prev_btn,list?first_slot>0:detail&&selected>0);
    EnableWindow(next_btn,list?first_slot+slot_page<(int)model.count:detail&&selected+1<(int)model.count);
    place(serial_btn,216,hh-48,204,34,rp||detail);
    place(copy_btn,432,hh-48,170,34,rp);
    place(txt_btn,ww-252,hh-48,112,34,rp);place(json_btn,ww-130,hh-48,110,34,rp);
    place(edit,216,139,ww-236,hh-208,rp);
    int sp=panel==SPD_PANEL,pe=panel==PERF_PANEL,hp=panel==HW_PANEL;
    profile_rows=max(1,(h-360)/30);
    int ew=(pwidth-20)/3;
    for(int i=0;i<6;i++)place(extra[i],216+(i%3)*(ew+10),100+(i/3)*42,ew,36,sp);
    place(extra[6],ww-228,hh-46,98,34,(sp&&spd_tab>0)||hp);
    place(extra[7],ww-122,hh-46,102,34,(sp&&spd_tab>0)||hp);
    int et=sp?(spd_tab==1?profile_page>0:hex_page>0):hw_slot>0;
    int en=sp?(spd_tab==1?(unsigned)(profile_page+profile_rows)<spd_info.profile_count:(unsigned)((hex_page+1)*256)<spd_len):hw_slot+1<hw.slots;
    EnableWindow(extra[6],et);EnableWindow(extra[7],en);EnableWindow(extra[1],spd_len>0);
    EnableWindow(extra[2],hw.connected&&(hw.caps&RSI_CAP_SPD)&&hw_slot<hw.slots);
    int pw=(pwidth-30)/4;
    for(int i=8;i<12;i++)place(extra[i],216+(i-8)*(pw+10),100,pw,38,pe);
    place(extra[12],216,100,min(240,pwidth),38,hp);
    for(int i=0;i<EXTRA_COUNT;i++)InvalidateRect(extra[i],0,1);
    InvalidateRect(main_window,0,0);
    HWND bs[]={refresh_btn,lang_btn,theme_btn,prev_btn,next_btn,serial_btn,copy_btn,txt_btn,json_btn};
    for(unsigned i=0;i<sizeof(bs)/sizeof(bs[0]);i++)InvalidateRect(bs[i],0,1);
}
static void show_panel(int p){
    if(p<0||p>7)return;
    panel=p;if(p==REPORT_PANEL)update_report();
    layout();
}
static void set_language(Language l){
    lang=l;
    intptr_t style=GetWindowLongPtrW(edit,-20);
    if(lang==AR)style|=0x2000;else style&=~(intptr_t)0x2000; /* WS_EX_RTLREADING */
    SetWindowLongPtrW(edit,-20,style);
    button_texts();update_report();layout();
}
static void menu_language(HWND w){
    HMENU m=CreatePopupMenu();if(!m)return;
    for(unsigned i=0;i<LANG_COUNT;i++)AppendMenuW(m,i==(unsigned)lang?8u:0u,LANG_BASE+i,language_name((Language)i));
    RECT r;GetWindowRect(lang_btn,&r);
    UINT id=TrackPopupMenu(m,0x0100|0x0002,r.left,r.bottom,0,w,0);
    DestroyMenu(m);
    if(id>=LANG_BASE&&id<LANG_BASE+LANG_COUNT)set_language((Language)(id-LANG_BASE));
}
static void copy_report(HWND w){
    update_report();size_t n=(wlen(report)+1)*sizeof(wchar_t);HANDLE mem=GlobalAlloc(2,n);
    if(!mem){MessageBoxW(w,t(K_ERROR),L"RAM Slot Inspector",0x10);return;}
    wchar_t *dst=GlobalLock(mem);if(!dst){GlobalFree(mem);MessageBoxW(w,t(K_ERROR),L"RAM Slot Inspector",0x10);return;}
    for(size_t i=0;i<n/2;i++)dst[i]=report[i];
    GlobalUnlock(mem);
    if(!OpenClipboard(w)){GlobalFree(mem);MessageBoxW(w,t(K_ERROR),L"RAM Slot Inspector",0x10);return;}
    if(!EmptyClipboard()||!SetClipboardData(13,mem)){GlobalFree(mem);CloseClipboard();MessageBoxW(w,t(K_ERROR),L"RAM Slot Inspector",0x10);return;}
    CloseClipboard();MessageBoxW(w,t(K_COPIED),L"RAM Slot Inspector",0x40);
}
static void save_report(HWND w,int json){
    wchar_t name[1024]={0};copy_w(name,1024,json?L"ram-slot-report.json":L"ram-slot-report.txt");
    OPENFILENAMEW of={0};of.lStructSize=sizeof(of);of.hwndOwner=w;of.lpstrFile=name;of.nMaxFile=1024;
    of.lpstrFilter=json?L"JSON (*.json)\0*.json\0\0":L"UTF-8 TXT (*.txt)\0*.txt\0\0";of.nFilterIndex=1;
    of.lpstrDefExt=json?L"json":L"txt";of.Flags=0x00000002|0x00000800|0x00080000; /* overwrite prompt, path exists, explorer */
    if(!GetSaveFileNameW(&of))return;
    if(json)make_json(&model,serials,report,REPORT_CAP);else make_report(&model,lang,serials,report,REPORT_CAP);
    int n=WideCharToMultiByte(65001,0,report,(int)wlen(report),utf8,sizeof(utf8),0,0);
    int ok=0;if(n>0){
        HANDLE f=CreateFileW(name,0x40000000u,0,0,2,0x80,0);
        if(f!=(HANDLE)(intptr_t)-1){DWORD written=0;ok=WriteFile(f,utf8,(DWORD)n,&written,0)&&written==(DWORD)n;CloseHandle(f);}
    }
    if(panel==REPORT_PANEL)update_report();
    MessageBoxW(w,ok?t(K_SAVED):t(K_ERROR),L"RAM Slot Inspector",ok?0x40:0x10);
}
static const wchar_t *label_for(unsigned id){
    if(id>=NAV_BASE&&id<NAV_BASE+8)return t(navkeys[id-NAV_BASE]);
    if(id>=EXTRA_BASE&&id<EXTRA_BASE+EXTRA_COUNT){
        if(id==EXTRA_BASE+11){static wchar_t buf[64];WBuf b;winit(&b,buf,64);wcat(&b,t(K_BUFFER));wcat(&b,L": ");wnum(&b,bench_mib);wcat(&b,L" MiB");return buf;}
        return t(extra_keys[id-EXTRA_BASE]);
    }
    switch(id){case BTN_REFRESH:return t(K_REFRESH);case BTN_LANG:return language_name(lang);case BTN_THEME:return theme?t(K_LIGHT):t(K_DARK);case BTN_PREV:return t(K_PREVIOUS);case BTN_NEXT:return t(K_NEXT);case BTN_SERIAL:return serials?t(K_HIDE_SERIALS):t(K_SHOW_SERIALS);case BTN_COPY:return t(K_COPY);case BTN_TXT:return t(K_SAVE_TEXT);case BTN_JSON:return t(K_SAVE_JSON);default:return L"";}
}
static int paint_button(DRAWITEMSTRUCT *s){
    if(!s||s->CtlType!=4)return 0;
    unsigned id=s->CtlID;
    RECT r=s->rcItem;int w=r.right*96/dpi,h=r.bottom*96/dpi;HDC d=s->hDC;
    int isnav=id>=NAV_BASE&&id<NAV_BASE+8,active=(isnav&&(int)(id-NAV_BASE)==panel)||(panel==SPD_PANEL&&id==EXTRA_BASE+3+(unsigned)spd_tab);
    COLORREF bg=isnav?c.side:c.bg;COLORREF fill=active?c.accent:(isnav?c.side:c.card_alt);
    COLORREF fg=active?c.onaccent:c.text;
    if(s->itemState&1)fill=c.track;
    if(s->itemState&4)fg=c.muted;
    block(d,0,0,w,h,bg);rounded(d,1,1,w-2,h-2,12,fill,isnav&&!active?c.side:c.border);
    if(isnav){int k=(int)(id-NAV_BASE),ix=lang==AR?w-28:13,iy=h/2-8;
        rounded(d,ix,iy,16,16,4,fill,fg);
        if(k==0||k==1){for(int j=0;j<3;j++)block(d,ix+3+j*4,iy+4,2,8,fg);}
        else if(k==2||k==6){stroke(d,ix+2,iy+11,ix+6,iy+6,fg,1);stroke(d,ix+6,iy+6,ix+10,iy+10,fg,1);stroke(d,ix+10,iy+10,ix+14,iy+3,fg,1);}
        else if(k==5){for(int j=0;j<3;j++)stroke(d,ix+3,iy+4+j*4,ix+13,iy+4+j*4,fg,1);}
        else {stroke(d,ix+4,iy+5,ix+12,iy+5,fg,1);stroke(d,ix+4,iy+10,ix+12,iy+10,fg,1);}
        text(d,label_for(id),lang==AR?5:33,2,w-37,h-4,small,fg);
    }else center(d,label_for(id),5,2,w-10,h-4,font,fg);
    if(s->itemState&0x10){RECT q=r;q.left+=3;q.top+=3;q.right-=3;q.bottom-=3;DrawFocusRect(d,&q);}
    return 1;
}
static void repaint(HWND w){
    PAINTSTRUCT ps;HDC dc=BeginPaint(w,&ps);
    RECT r;GetClientRect(w,&r);int cx=r.right,cy=r.bottom;
    if(cx>0&&cy>0){
        HDC m=CreateCompatibleDC(dc);HBITMAP bmp=m?CreateCompatibleBitmap(dc,cx,cy):0;
        if(m&&bmp){HGDIOBJ old=SelectObject(m,bmp);draw_ui(m);BitBlt(dc,0,0,cx,cy,m,0,0,0x00cc0020);SelectObject(m,old);DeleteObject(bmp);DeleteDC(m);}
        else{if(m)DeleteDC(m);draw_ui(dc);}
    }
    EndPaint(w,&ps);
}
static void probe_hw(void){
    hardware_probe(&hw);if(hw_slot>=hw.slots)hw_slot=0;
    RsiHwTelemetry v={0};if(hw.connected&&hardware_telemetry(hw.vendor,hw_slot,&v))telemetry=v;else telemetry=(RsiHwTelemetry){0};
}
static void load_spd(const uint8_t *bytes,size_t n,int source){
    if(n<128||n>SPD_MAX)return;
    for(size_t i=0;i<n;i++)spd_bytes[i]=bytes[i];
    spd_len=n;spd_source=source;spd_parse(&spd_info,spd_bytes,n);hex_page=profile_page=profile_selected=0;hex_selected=-1;spd_tab=0;layout();
}
static void spd_file(HWND w,int exporting){
    wchar_t fname[1024]={0};if(exporting)copy_w(fname,1024,L"memory-spd.bin");
    OPENFILENAMEW of={0};of.lStructSize=sizeof(of);of.hwndOwner=w;of.lpstrFile=fname;of.nMaxFile=1024;of.lpstrFilter=L"SPD (*.bin)\0*.bin\0\0";of.nFilterIndex=1;of.lpstrDefExt=L"bin";
    of.Flags=0x80000u|0x800u|(exporting?2u:0x1000u);
    if(!(exporting?GetSaveFileNameW(&of):GetOpenFileNameW(&of)))return;
    HANDLE f=CreateFileW(fname,exporting?0x40000000u:0x80000000u,exporting?0u:1u,0,exporting?2u:3u,0x80,0);int ok=0;
    if(f!=(HANDLE)(intptr_t)-1){
        DWORD got=0;if(exporting)ok=WriteFile(f,spd_bytes,(DWORD)spd_len,&got,0)&&got==spd_len;
        else {uint8_t tmp[SPD_MAX];int64_t n=0;if(GetFileSizeEx(f,&n)&&n>=128&&n<=SPD_MAX&&ReadFile(f,tmp,(DWORD)n,&got,0)&&got==(DWORD)n){load_spd(tmp,got,1);ok=1;}}
        CloseHandle(f);
    }
    if(!ok||exporting)MessageBoxW(w,t(ok?K_SAVED:K_SPD_BAD),L"RAM Slot Inspector",ok?0x40:0x10);
}
static void extra_action(HWND w,unsigned i){
    if(i==0||i==1){if(i==0||spd_len)spd_file(w,i==1);return;}
    if(i==2){uint8_t tmp[SPD_MAX];size_t n=0;if(hardware_read(hw.vendor,hw_slot,tmp,sizeof(tmp),&n))load_spd(tmp,n,2);else MessageBoxW(w,t(K_SPD_BAD),L"RAM Slot Inspector",0x10);}
    else if(i>=3&&i<=5)spd_tab=(int)i-3;
    else if(i==6||i==7){int delta=i==6?-1:1;if(panel==HW_PANEL){if((delta<0&&hw_slot>0)||(delta>0&&hw_slot+1<hw.slots)){hw_slot=(unsigned)((int)hw_slot+delta);probe_hw();}}else if(spd_tab==1){profile_page=max(0,profile_page+delta*profile_rows);if((unsigned)profile_page>=spd_info.profile_count)profile_page=0;profile_selected=profile_page;}else if(spd_tab==2){hex_page=max(0,hex_page+delta);if((unsigned)(hex_page*256)>=spd_len)hex_page=0;hex_selected=-1;}}
    else if(i==8||i==9){get_memory();if(!bench_start(i==8?1:2,bench_mib,model.available_bytes))MessageBoxW(w,t(K_FAILED),L"RAM Slot Inspector",0x30);}
    else if(i==10)bench_cancel();
    else if(i==11){bench_mib=bench_mib==256?32:bench_mib*2;SetWindowTextW(extra[11],label_for(EXTRA_BASE+11));}
    else if(i==12)probe_hw();
    layout();
}

static LRESULT window_proc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
    switch(msg){
        case WM_GETMINMAXINFO:{MINMAXINFO *m=(MINMAXINFO *)lp;m->ptMinTrackSize.x=px(990);m->ptMinTrackSize.y=px(800);return 0;}
        case WM_SIZE:layout();return 0;
        case WM_PAINT:repaint(w);return 0;
        case WM_ERASEBKGND:return 1;
        case WM_DRAWITEM:return paint_button((DRAWITEMSTRUCT *)lp);
        case WM_CTLCOLORSTATIC:case WM_CTLCOLOREDIT:
            if((HWND)lp==edit){SetTextColor((HDC)wp,c.text);SetBkColor((HDC)wp,c.card);return (LRESULT)edit_bg;}break;
        case WM_LBUTTONUP:
            if(panel==SPD_PANEL&&spd_tab==1){int y=(int16_t)((lp>>16)&0xffff)*96/dpi;int x=(int16_t)(lp&0xffff)*96/dpi;if(x>=216&&x<ww-20&&y>=profile_y&&y<profile_y+profile_rows*30){int i=profile_page+(y-profile_y)/30;if((unsigned)i<spd_info.profile_count){profile_selected=i;InvalidateRect(w,0,0);return 0;}}}
            if(panel==SPD_PANEL&&spd_tab==2&&hex_cell_w>0&&hex_cell_h>0){int x=(int16_t)(lp&0xffff)*96/dpi,y=(int16_t)((lp>>16)&0xffff)*96/dpi;if(x>=hex_cell_x&&y>=hex_cell_y&&x<hex_cell_x+hex_cell_w*16&&y<hex_cell_y+hex_cell_h*16){int v=hex_page*256+(y-hex_cell_y)/hex_cell_h*16+(x-hex_cell_x)/hex_cell_w;if((unsigned)v<spd_len){hex_selected=v;InvalidateRect(w,0,0);return 0;}}}
            if(panel==FIRST_PANEL){
                int x=(int16_t)(lp&0xffff),y=(int16_t)((lp>>16)&0xffff);
                for(unsigned i=0;i<hit_count;i++)if(x>=hit_slots[i].left&&x<hit_slots[i].right&&y>=hit_slots[i].top&&y<hit_slots[i].bottom){selected=hit_index[i];show_panel(MODULE_PANEL);return 0;}
            }break;
        case WM_MOUSEWHEEL:
            if(panel==FIRST_PANEL){int delta=(int16_t)(wp>>16);if(delta<0&&first_slot+slot_page<(int)model.count)first_slot+=slot_page;else if(delta>0)first_slot=max(0,first_slot-slot_page);layout();return 0;}break;
        case WM_TIMER:
            if(wp==2){anim_tick+=4;if(panel==PERF_PANEL){BenchResult b;bench_snapshot(&b);EnableWindow(extra[8],b.state!=1);EnableWindow(extra[9],b.state!=1);EnableWindow(extra[10],b.state==1);EnableWindow(extra[11],b.state!=1);InvalidateRect(w,0,0);}return 0;}
            if(wp==1){get_memory();if(model.visible_bytes){history[hist_pos]=model.load;hist_pos=(hist_pos+1)%60;if(hist_count<60)hist_count++;}
                if(panel==LIVE_PANEL)InvalidateRect(w,0,0);
                if(panel==HW_PANEL&&hw.connected){probe_hw();InvalidateRect(w,0,0);}
                return 0;}break;
        case WM_COMMAND:{
            unsigned id=(unsigned)(wp&0xffff);
            if(id>=NAV_BASE&&id<NAV_BASE+8){show_panel((int)(id-NAV_BASE));return 0;}
            if(id>=EXTRA_BASE&&id<EXTRA_BASE+EXTRA_COUNT){extra_action(w,id-EXTRA_BASE);return 0;}
            if(id==BTN_REFRESH){collect();probe_hw();update_report();layout();return 0;}
            if(id==BTN_LANG){menu_language(w);return 0;}
            if(id==BTN_THEME){theme=!theme;apply_palette();button_texts();InvalidateRect(edit,0,1);layout();return 0;}
            if(id==BTN_SERIAL){serials=!serials;button_texts();update_report();layout();return 0;}
            if(id==BTN_PREV){if(panel==FIRST_PANEL)first_slot=max(0,first_slot-slot_page);else if(selected>0)selected--;layout();return 0;}
            if(id==BTN_NEXT){if(panel==FIRST_PANEL&&first_slot+slot_page<(int)model.count)first_slot+=slot_page;else if(panel==MODULE_PANEL&&selected+1<(int)model.count)selected++;layout();return 0;}
            if(id==BTN_COPY){copy_report(w);return 0;}
            if(id==BTN_TXT||id==BTN_JSON){save_report(w,id==BTN_JSON);return 0;}
            break;}
        case WM_DESTROY:
            bench_cancel();KillTimer(w,2);KillTimer(w,1);if(edit_bg)DeleteObject(edit_bg);if(small)DeleteObject(small);if(font)DeleteObject(font);if(bold)DeleteObject(bold);if(title)DeleteObject(title);if(hero)DeleteObject(hero);
            PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(w,msg,wp,lp);
}
static WNDPROC volatile callback=window_proc;
static HWND make_button(unsigned id){
    return CreateWindowExW(0,L"BUTTON",label_for(id),WS_CHILD|WS_VISIBLE|WS_TABSTOP|0x000bu,0,0,0,0,main_window,(HANDLE)(uintptr_t)id,instance,0);
}
static void detect_lang(void){
    unsigned p=GetUserDefaultUILanguage()&0x3ffu;
    switch(p){case 0x01:lang=AR;break;case 0x04:lang=ZH;break;case 0x0a:lang=ES;break;case 0x0c:lang=FR;break;case 0x11:lang=JA;break;case 0x1f:lang=TR;break;default:lang=EN;}
}
void start(void){
    SetProcessDPIAware();HDC sd=GetDC(0);if(sd){dpi=GetDeviceCaps(sd,88);ReleaseDC(0,sd);if(dpi<96||dpi>480)dpi=96;}
    detect_lang();apply_palette();new_fonts();instance=GetModuleHandleW(0);
    WNDCLASSEXW cls={0};cls.cbSize=sizeof(cls);cls.lpfnWndProc=callback;cls.hInstance=instance;
    cls.hCursor=LoadCursorW(0,(const wchar_t *)(uintptr_t)32512);cls.lpszClassName=L"RAMSlotInspector3Window";
    if(!RegisterClassExW(&cls)){MessageBoxW(0,t(K_ERROR),L"RAM Slot Inspector",0x10);ExitProcess(1);}
    main_window=CreateWindowExW(0,cls.lpszClassName,L"RAM Slot Inspector 3.0",WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,
        (int)0x80000000u,(int)0x80000000u,px(1180),px(840),0,0,instance,0);
    if(!main_window){MessageBoxW(0,t(K_ERROR),L"RAM Slot Inspector",0x10);ExitProcess(1);}
    for(unsigned i=0;i<8;i++)nav[i]=make_button(NAV_BASE+i);
    for(unsigned i=0;i<EXTRA_COUNT;i++)extra[i]=make_button(EXTRA_BASE+i);
    refresh_btn=make_button(BTN_REFRESH);lang_btn=make_button(BTN_LANG);theme_btn=make_button(BTN_THEME);
    prev_btn=make_button(BTN_PREV);next_btn=make_button(BTN_NEXT);serial_btn=make_button(BTN_SERIAL);copy_btn=make_button(BTN_COPY);txt_btn=make_button(BTN_TXT);json_btn=make_button(BTN_JSON);
    edit=CreateWindowExW(0x200u|(lang==AR?0x2000u:0),L"EDIT",L"",WS_CHILD|WS_TABSTOP|WS_VSCROLL|0x0004|0x0040|0x0800|0x0100,0,0,0,0,main_window,0,instance,0);
    for(int i=0;i<EXTRA_COUNT;i++)if(!extra[i])ExitProcess(1);
    if(!edit||!nav[0]||!nav[1]||!nav[2]||!nav[3]||!nav[4]||!refresh_btn||!lang_btn||!theme_btn||!prev_btn||!next_btn||!serial_btn||!copy_btn||!txt_btn||!json_btn){MessageBoxW(0,t(K_ERROR),L"RAM Slot Inspector",0x10);ExitProcess(1);}
    SendMessageW(edit,WM_SETFONT,(WPARAM)font,1);SendMessageW(edit,0x00c5,REPORT_CAP-1,0);
    hardware_probe(&hw);collect();update_report();layout();SetTimer(main_window,1,1000,0);SetTimer(main_window,2,80,0);
    ShowWindow(main_window,5);UpdateWindow(main_window);
    MSG m;int r;while((r=GetMessageW(&m,0,0,0))>0){if(m.message==WM_KEYDOWN&&m.wParam==0x74){collect();update_report();layout();continue;}if(!IsDialogMessageW(main_window,&m)){TranslateMessage(&m);DispatchMessageW(&m);}}
    ExitProcess(r<0?1:0);
}
