#ifndef RSI_HARDWARE_H
#define RSI_HARDWARE_H
#include "../hardware/protocol.h"
#include <stddef.h>
typedef struct {unsigned vendor,connected,slots,caps,validated;char cpu_vendor[13];} HardwareStatus;
void hardware_probe(HardwareStatus *s);
int hardware_read(unsigned vendor,unsigned slot,uint8_t *out,size_t cap,size_t *size);
int hardware_telemetry(unsigned vendor,unsigned slot,RsiHwTelemetry *out);
#endif
