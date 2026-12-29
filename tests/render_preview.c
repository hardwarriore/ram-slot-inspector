/* SVG previews from the actual layout functions, with synthetic hardware.
 * This is not a screenshot or Windows/GDI compatibility test. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/winmain.c"
typedef struct {int kind,size,weight;COLORREF color;} Obj;
static Obj base_brush={1,0,0,0},base_pen={2,1,0,0},base_font={3,14,400,0};
static Obj *db=&base_brush,*dp=&base_pen,*df=&base_font;
static COLORREF tc;static int lastx,lasty;
static unsigned clip_id;
static void color(COLORREF v){printf("#%02x%02x%02x",v&255,(v>>8)&255,(v>>16)&255);}
static Obj *obj(int kind,int size,int weight,COLORREF col){Obj *o=malloc(sizeof(*o));*o=(Obj){kind,size,weight,col};return o;}
HBRUSH CreateSolidBrush(COLORREF col){return obj(1,0,0,col);}
HPEN CreatePen(int style,int size,COLORREF col){(void)style;return obj(2,size,0,col);}
HFONT CreateFontW(int h,int a,int b,int cc,int weight,DWORD d,DWORD e,DWORD f,DWORD g,DWORD i,DWORD j,DWORD k,DWORD l,const wchar_t *n){(void)a;(void)b;(void)cc;(void)d;(void)e;(void)f;(void)g;(void)i;(void)j;(void)k;(void)l;(void)n;return obj(3,-h,weight,0);}
BOOL DeleteObject(HGDIOBJ o){if(o&&o!=&base_brush&&o!=&base_pen&&o!=&base_font)free(o);return 1;}
HGDIOBJ SelectObject(HDC d,HGDIOBJ o){(void)d;if(!o)return 0;Obj *p=o,*old=0;if(p->kind==1){old=db;db=p;}if(p->kind==2){old=dp;dp=p;}if(p->kind==3){old=df;df=p;}return old;}
int FillRect(HDC d,const RECT *r,HBRUSH brush){(void)d;printf("<rect x='%d' y='%d' width='%d' height='%d' fill='",r->left,r->top,r->right-r->left,r->bottom-r->top);color(((Obj*)brush)->color);puts("'/>");return 1;}
BOOL RoundRect(HDC d,int l,int t0,int r,int b,int rx,int ry){(void)d;(void)ry;printf("<rect x='%d' y='%d' width='%d' height='%d' rx='%d' fill='",l,t0,r-l,b-t0,rx/2);color(db->color);printf("' stroke='");color(dp->color);printf("' stroke-width='%d'/>\n",dp->size);return 1;}
BOOL MoveToEx(HDC d,int x,int y,POINT *p){(void)d;(void)p;lastx=x;lasty=y;return 1;}
BOOL LineTo(HDC d,int x,int y){(void)d;printf("<line x1='%d' y1='%d' x2='%d' y2='%d' stroke='",lastx,lasty,x,y);color(dp->color);printf("' stroke-width='%d'/>\n",dp->size);lastx=x;lasty=y;return 1;}
COLORREF SetTextColor(HDC d,COLORREF col){(void)d;COLORREF o=tc;tc=col;return o;}
int SetBkMode(HDC d,int a){(void)d;return a;}
BOOL DrawFocusRect(HDC d,const RECT *r){(void)d;(void)r;return 1;}
static void esc(const wchar_t *s,int n){for(int i=0;i<n;i++){unsigned v=s[i];if(v=='&')fputs("&amp;",stdout);else if(v=='<')fputs("&lt;",stdout);else if(v=='>')fputs("&gt;",stdout);else if(v<128)putchar((char)v);else printf("&#%u;",v);}}
int DrawTextW(HDC d,const wchar_t *s,int len,RECT *r,UINT flags){
    (void)d;if(len<0)len=(int)wlen(s);
    int h=r->bottom-r->top, w=r->right-r->left, fs=df->size,chars=max(1,(w*100)/(fs*57));
    int maxlines=(flags&DT_SINGLELINE)?1:max(1,h/(fs+3));int line=0,pos=0;unsigned id=++clip_id;
    printf("<defs><clipPath id='t%u'><rect x='%d' y='%d' width='%d' height='%d'/></clipPath></defs>\n",id,r->left,r->top,w,h);
    while(pos<len&&line<maxlines){
        int n=min(chars,len-pos);int ellipsis=0;
        if(n<len-pos&&line==maxlines-1){n=max(0,n-1);ellipsis=1;}
        else if(n<len-pos&&!(flags&DT_SINGLELINE)){while(n>1&&s[pos+n]!=L' ')n--;if(n<chars/2)n=chars;}
        int x=(flags&DT_CENTER)?r->left+w/2:(flags&DT_RIGHT)?r->right:r->left;
        int y=(flags&DT_VCENTER)?r->top+(h-fs)/2+fs-2:r->top+fs+(fs+3)*line;
        printf("<text x='%d' y='%d' clip-path='url(#t%u)' font-family='Segoe UI, DejaVu Sans, sans-serif' font-size='%d' font-weight='%d' text-anchor='%s' fill='",x,y,id,fs,df->weight,(flags&DT_CENTER)?"middle":(flags&DT_RIGHT)?"end":"start");color(tc);printf("'>");esc(s+pos,n);if(ellipsis)printf("…");puts("</text>");
        pos+=n;while(pos<len&&s[pos]==L' ')pos++;line++;
    }
    return 1;
}
static void mock_button(unsigned id,int x,int y,int w,int h){
    printf("<g transform='translate(%d %d)'>\n",x,y);DRAWITEMSTRUCT s={0};s.CtlType=4;s.CtlID=id;s.rcItem=rect(0,0,w,h);paint_button(&s);puts("</g>");
}
void bench_snapshot(BenchResult *o){*o=(BenchResult){.state=1,.mode=1,.percent=65,.mib=128,.read_mibs=27400,.write_mibs=28000,.copy_mibs=18900,.latency_ps=0};}
int main(int argc,char **argv){
    panel=argc>1?atoi(argv[1]):0;
    ww=1160;hh=800;dpi=96;lang=EN;theme=1;apply_palette();new_fonts();
    model.valid=1;model.max_known=1;model.declared_known=1;model.smbios_major=3;model.smbios_minor=7;
    model.count=2;model.declared=2;model.used=1;model.empty=1;model.installed_bytes=48ull<<30;model.module_bytes=48ull<<30;model.max_bytes=96ull<<30;model.visible_bytes=47ull<<30;model.available_bytes=28ull<<30;model.load=40;
    copy_w(model.system_maker,TEXT_CAP,L"Example manufacturer");copy_w(model.system_model,TEXT_CAP,L"Synthetic notebook");
    RamModule *r=&model.modules[0];r->status=1;r->form=12;r->type=34;r->bytes=48ull<<30;r->speed=5600;r->configured=5200;r->rank=2;r->data_width=r->total_width=64;r->configured_mv=r->min_mv=r->max_mv=1100;r->handle=0x110;r->array_handle=0x100;
    copy_w(r->locator,TEXT_CAP,L"DIMM 0");copy_w(r->bank,TEXT_CAP,L"BANK 0");copy_w(r->manufacturer,TEXT_CAP,L"Example RAM");copy_w(r->part,TEXT_CAP,L"DEMO-48GB-5600");
    model.modules[1].form=12;model.modules[1].type=34;model.modules[1].status=0;copy_w(model.modules[1].locator,TEXT_CAP,L"DIMM 1");
    model.array_count=1;model.arrays[0].handle=0x100;model.arrays[0].ecc=3;model.arrays[0].devices=2;model.arrays[0].max_bytes=96ull<<30;
    hist_count=60;hist_pos=0;for(unsigned i=0;i<60;i++)history[i]=32+i/4+(i%5);
    if(panel==SPD_PANEL){FILE *fp=fopen("examples/synthetic-ddr5.bin","rb");if(!fp)return 1;spd_len=fread(spd_bytes,1,SPD_MAX,fp);fclose(fp);spd_parse(&spd_info,spd_bytes,spd_len);spd_source=1;spd_tab=argc>2?atoi(argv[2]):0;hex_selected=43;}
    if(panel==HW_PANEL){strcpy(hw.cpu_vendor,"GenuineIntel");hw.vendor=RSI_VENDOR_INTEL;}
    puts("<svg xmlns='http://www.w3.org/2000/svg' width='1160' height='800' viewBox='0 0 1160 800'>");draw_ui(0);
    for(int i=0;i<8;i++)mock_button(NAV_BASE+i,12,104+i*49,172,42);
    mock_button(BTN_REFRESH,ww-348,17,104,38);mock_button(BTN_LANG,ww-234,17,116,38);mock_button(BTN_THEME,ww-108,17,88,38);
    if(panel==FIRST_PANEL||panel==MODULE_PANEL){mock_button(BTN_PREV,ww-228,hh-48,98,34);mock_button(BTN_NEXT,ww-122,hh-48,102,34);}
    if(panel==MODULE_PANEL)mock_button(BTN_SERIAL,216,hh-48,204,34);
    if(panel==SPD_PANEL){int ew=(ww-236-20)/3;for(int i=0;i<6;i++)mock_button(EXTRA_BASE+i,216+(i%3)*(ew+10),100+(i/3)*42,ew,36);if(spd_tab){mock_button(EXTRA_BASE+6,ww-228,hh-46,98,34);mock_button(EXTRA_BASE+7,ww-122,hh-46,102,34);}}
    if(panel==PERF_PANEL){int pw=(ww-236-30)/4;for(int i=8;i<12;i++)mock_button(EXTRA_BASE+i,216+(i-8)*(pw+10),100,pw,38);}
    if(panel==HW_PANEL)mock_button(EXTRA_BASE+12,216,100,240,38);
    puts("</svg>");return 0;
}
