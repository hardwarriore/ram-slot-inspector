#ifndef RSI_HW_PROTOCOL_H
#define RSI_HW_PROTOCOL_H
#include <stdint.h>
/* Stable, fixed-size, read-only protocol for a future signed/validated Windows provider.
 * No caller-controlled physical address, port, register, device address or write opcode. */
#define RSI_HW_ABI 0x00030000u
#define RSI_HW_MAX_SLOTS 8
#define RSI_HW_QUERY 0x80006000u
#define RSI_HW_GET_SPD 0x80006004u
#define RSI_HW_TELEMETRY 0x80006008u
#define RSI_VENDOR_INTEL 1u
#define RSI_VENDOR_AMD 2u
#define RSI_CAP_SPD 1u
#define RSI_CAP_TEMP 2u
#define RSI_CAP_IMC 4u
#define RSI_TEMPERATURE_VALID 1u
#define RSI_CLOCK_VALID 2u
#define RSI_TIMINGS_VALID 4u
#define RSI_CHANNEL_VALID 8u
typedef struct {uint32_t abi,provider,vendor,slots,caps,validated_platform;uint32_t reserved[2];} RsiHwQuery;
typedef struct {uint32_t abi,vendor,slot,reserved;} RsiHwRequest;
typedef struct {uint32_t abi,slot,length,status;uint8_t bytes[1024];} RsiHwSpd;
typedef struct {uint32_t abi,slot,valid,reserved;int32_t temperature_milli_c;uint32_t clock_khz,cl,trcd,trp,tras,channels;} RsiHwTelemetry;
#endif
