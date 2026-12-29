# SPD decoder scope

DDR3 (0x0b), DDR4 (0x0c), DDR5 (0x12), including partial dumps when required bytes are present. Unsupported types remain inspectable. CRC-16 polynomial 0x1021 initial zero: DDR3 coverage selected by byte 0, DDR4 base/second region, DDR5 base and recognized extension regions.

DDR3/4 timebase and signed fine offsets, DDR5 picoseconds, refresh timing converted from ns to ps. Primary cycles derived from minimum timing, cycle length and CAS mask. JEDEC candidate rows are derived. DDR4 XMP 2.0 common enabled profiles; DDR5 XMP 3.0 common factory and valid user profile blocks; EXPO v1.x observed common fields. Not all vendor variations, command-rate encoding, subtimings, stacked/asymmetric organizations, LPDDR, DDR2 or special forms are supported.

Reference layout material:
- JEDEC JESD21-C and JESD400-5: https://www.jedec.org/standards-documents
- Intel XMP: https://www.intel.com/content/www/us/en/gaming/extreme-memory-profile-xmp.html
- AMD EXPO: https://www.amd.com/en/products/processors/technologies/expo.html
- Linux SPD5118 driver: https://docs.kernel.org/hwmon/spd5118.html
- Observed field layouts cross-checked against https://github.com/integralfx/DDR4XMPEditor and https://github.com/edlf/DDRXMPEditor; independent implementation, no copied source code.

Synthetic fixture tests are not a curated corpus of physical vendor dumps.
