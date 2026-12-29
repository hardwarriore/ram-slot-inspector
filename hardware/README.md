# RSI hardware engine — v3 ABI

The Windows client in src/hardware.c uses CPUID to select the Intel or AMD request path. It opens the conventionally named device only for read access, negotiates ABI, platform validation, vendor, slots and capability flags, and validates bounded SPD and telemetry structures. Lack of a valid provider is normal. No Windows kernel provider is bundled.

## Required driver implementation (not implemented)

- Authenticated access control and typed, fixed-size read-only IOCTL dispatch; reject unsupported CPU/chipset IDs and all invalid input. No arbitrary port I/O, MSR, MMIO, PCI config writes, physical memory or firmware writes.
- Establish actual SMBus/I2C/I3C controller ownership, safe arbitration and firmware coexistence. Separate Intel PCH and AMD FCH/platform implementations; no speculative register access.
- SPD read transactions and DDR5 SPD5118 paging/sensor read on validated chipsets. Distinguish provider indices from SMBIOS locators.
- Live IMC telemetry per documented CPU family/model. Never infer current channel count or clock from SPD or SMBIOS.
- Complete WDK build, signing, verifier, physical test matrix and distribution review before releasing a driver. No disabling Secure Boot or other protective features.

## Linux

tools/collect_spd.py reads registered sysfs EEPROM files, not raw bus commands. PCI vendor ancestry identifies Intel/AMD if exposed; unknown remains unknown. SPD5118 temperature is read from its bound hwmon driver if present. Output is raw file plus JSON on stdout. Fixture tests exercise both vendor paths and temperature. No physical host validation or IMC collector.

[ABI declarations](protocol.h).
