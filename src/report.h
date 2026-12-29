#ifndef REPORT_H
#define REPORT_H
#include "model.h"
#include "i18n.h"
typedef struct {wchar_t *p;size_t cap,len;} WBuf;
void winit(WBuf *b,wchar_t *p,size_t cap);
void wcat(WBuf *b,const wchar_t *s);
void wchr(WBuf *b,wchar_t c);
void wnum(WBuf *b,uint64_t v);
void wsize(WBuf *b,uint64_t bytes,Language lang);
void wvalue(WBuf *b,uint64_t n,const wchar_t *suffix,Language lang);
void wstring(WBuf *b,const wchar_t *s,Language lang);
size_t wlen(const wchar_t *s);
const wchar_t *status_text(Language lang,unsigned status);
const wchar_t *ecc_text(Language lang,unsigned ecc);
void make_report(const RamModel *m,Language lang,int serials,wchar_t *out,size_t cap);
void make_json(const RamModel *m,int serials,wchar_t *out,size_t cap);
#endif
