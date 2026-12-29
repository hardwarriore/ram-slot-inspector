#ifndef RSI_BENCH_H
#define RSI_BENCH_H
#include <stdint.h>
typedef struct {uint32_t state,percent,mode,mib,errors;uint64_t read_mibs,write_mibs,copy_mibs,latency_ps,checked_bytes;} BenchResult;
/* state 0 idle, 1 running, 2 passed/done, 3 cancelled, 4 allocation/error, 5 compare errors */
int bench_start(unsigned mode,unsigned mib,uint64_t available_bytes);
void bench_cancel(void);
void bench_snapshot(BenchResult *out);
#endif
