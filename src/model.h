#ifndef RAM_MODEL_H
#define RAM_MODEL_H
#include <stdint.h>
#include <stddef.h>
#define MAX_MODULES 256
#define MAX_ARRAYS 64
#define TEXT_CAP 128
typedef struct {
    uint16_t handle, array_handle, data_width, total_width, min_mv,max_mv,configured_mv;
    uint8_t status, form, type, rank, tech;
    uint32_t speed, configured;
    uint64_t bytes;
    wchar_t locator[TEXT_CAP], bank[TEXT_CAP], manufacturer[TEXT_CAP], part[TEXT_CAP], serial[TEXT_CAP];
} RamModule;
typedef struct {uint16_t handle,devices;uint8_t ecc;uint64_t max_bytes;} RamArray;
typedef struct {
    uint64_t installed_bytes, visible_bytes, available_bytes, module_bytes,max_bytes;
    uint32_t count,used,empty,unknown,array_count,declared,load;
    uint8_t smbios_major,smbios_minor,valid,partial,max_known,declared_known;
    wchar_t system_maker[TEXT_CAP],system_model[TEXT_CAP],board_maker[TEXT_CAP],board_model[TEXT_CAP];
    RamArray arrays[MAX_ARRAYS];
    RamModule modules[MAX_MODULES];
} RamModel;
/* Capacity statuses: 0 = firmware says no device, 1 = known installed size, 2 = uncertain. */
int model_parse(RamModel *m,const uint8_t *raw,size_t len);
unsigned standard_pins(const RamModule *m);
const wchar_t *memory_type(unsigned t);
const wchar_t *form_type(unsigned t);
#endif
