#ifndef RSI_SPD_H
#define RSI_SPD_H
#include <stdint.h>
#include <stddef.h>
#define SPD_MAX 1024
#define SPD_PROFILES 24
#define SPD_REGIONS 10
#define SPD_TIMINGS 9
enum {SPD_JEDEC=1,SPD_XMP2,SPD_XMP3,SPD_EXPO};
enum {SPD_TAA,SPD_TRCD,SPD_TRP,SPD_TRAS,SPD_TRC,SPD_TWR,SPD_TRFC1,SPD_TRFC2,SPD_TRFCSB};
typedef struct {
    uint8_t kind,index,crc; /* crc: 0 unavailable, 1 pass, 2 fail */
    uint16_t offset,length,vdd_mv,vddq_mv,cmd_rate;
    uint32_t tck_ps,rate,cl,timing_ps[SPD_TIMINGS],timing_ck[SPD_TIMINGS];
    char name[24];
} SpdProfile;
typedef struct {uint16_t offset,length,stored,computed;uint8_t result,kind;} SpdRegion;
typedef struct {
    uint8_t valid,type,revision,module_type,partial,rank,die_width,bus_width,channels,base_crc,xmp2,xmp3,expo;
    uint16_t length,expected_length,module_mfg,dram_mfg,hub_mfg,pmic_mfg;
    uint32_t density_mbit,profile_count,region_count;
    uint64_t capacity_bytes,cas_mask;
    char part[32],serial[9];
    SpdProfile profiles[SPD_PROFILES];
    SpdRegion regions[SPD_REGIONS];
} SpdInfo;
uint16_t spd_crc16(const uint8_t *bytes,size_t n);
int spd_parse(SpdInfo *out,const uint8_t *bytes,size_t n);
const wchar_t *spd_type_name(unsigned type);
const wchar_t *spd_form_name(unsigned type);
const wchar_t *spd_manufacturer(uint16_t id);
#endif
