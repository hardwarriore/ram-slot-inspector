# RAM Slot Inspector 3.0.0 — SPD Lab

Native portable Windows x64 memory inspector with an independent C SPD decoder, modern visualization and memory diagnostics.

[**Download Windows x64 ZIP**](dist/RAMSlotInspector-3.0.0-win-x64.zip) · [Standalone EXE](dist/RAMSlotInspector.exe) · [SHA-256](dist/SHA256SUMS.txt) · [Türkçe](README.tr.md) · [License](LICENSE)

Extract and launch. The executable is unsigned; you can rebuild from source.

| Feature | Status |
|---|---|
| Raw SPD laboratory: 16×16 HEX, offset, bits/ASCII | Implemented |
| Raw 128–1024-byte .bin import/export | Implemented |
| DDR3/DDR4/DDR5 common decoder and CRC16 | Implemented; synthetic fixture tests |
| JEDEC base and derived rates, DDR4 XMP 2.0, DDR5 XMP 3.0 and EXPO v1.x common fields | Implemented with scope limits |
| Profile comparison, timing/voltage detail | Implemented |
| Single-thread bandwidth and dependent-load latency | Implemented; not controller-only measurements |
| Five-pattern error test, 32–256 MiB, cancellation and progress | Implemented; allocated pages only |
| Linux registered SPD EEPROM and SPD5118 sensor export | Implemented, fixture-tested; no physical validation |
| Windows Intel/AMD typed read-only provider client | Implemented interface; no kernel provider shipped |
| Physical Windows SPD, hub temperature, live controller clock/timings/channel | **Unavailable without signed platform-validated provider** |

The images are synthetic previews from the actual drawing code, not physical Windows screenshots or real benchmark results.

![SPD profiles](docs/profiles.png)
![Raw HEX viewer](docs/hex.png)
![Performance with synthetic values](docs/performance.png)
![SPD decoded summary](docs/spd.png)
![Hardware status](docs/hardware.png)

## Data and limitations

- SMBIOS overview and module map, occupied/empty/uncertain devices, Windows physical memory usage, reports (TXT/JSON), schematic DIMM/SO-DIMM illustrations, seven languages (English, Türkçe, Español, Français, 简体中文, العربية, 日本語), dark/light themes. Arabic uses RTL text; the window is not mirrored.
- JEDEC ~ rows are derived standard-rate candidates calculated from timing and CAS constraints; not stored vendor profiles or active settings. Encoded extension profiles are shown first. Select a row for secondary timings. CRC failures stay visible.
- Raw exports preserve all bytes, including possible serial numbers; they do not honor the conventional report's serial masking. The program never writes SPD to hardware.
- Unsupported module organizations and unknown values stay unknown. JEP106 codes outside the small name table are shown as raw IDs. DDR5 SPD-described per-channel data width is not the active IMC channel mode.
- Benchmark uses QueryPerformanceCounter, sequential volatile read/write/copy, and randomized dependent pointer chase at 64-byte intervals. One thread, two buffers, cache/CPU/OS effects. Copy rate counts payload bytes. Memory test checks five patterns in allocated virtual pages only; passing is not proof of stable physical RAM.
- Firmware maximum capacity is not a compatibility guarantee. Slot diagrams are not PCB drawings.

## Hardware engine

See [architecture and support boundary](hardware/README.md). Windows user-mode client includes CPUID vendor routing, strict ABI/capability and payload checks, and distinct vendor request paths. It is not a generic port/physical-memory interface. No .sys driver is shipped and no signing/security bypass is used. Direct SMBus/DDR5 access and IMC register mapping are pending chipset-specific development and validation.

Linux collector (optional Python 3; existing kernel-bound SPD drivers required):

    python3 tools/collect_spd.py ./spd-dumps

It reads registered sysfs EEPROM files via ee1004/spd5118/at24/eeprom, identifies PCI controller vendor, and reads exposed SPD5118 hwmon temperature when available. No raw address probing, writes, driver binding, loading modules or privilege escalation. Import resulting binaries into Windows.

## Build and tests

    bash build-linux.sh
    python3 tests/test_model.py
    python3 tests/test_spd.py
    python3 tests/test_collector.py
    python3 tests/test_pe.py

The GNU x86-64 cross-build creates a Windows PE32+ executable. Temporary import archives and dummy DLLs are never distributed. Tests exercise firmware and SPD formats, CRC, malformed input, seven locales, collector fixture and actual linked PE via Microsoft x64 ABI. GitHub Windows smoke tests only process launch. Actual GUI controls, benchmark and hardware readings require physical host validation.

Synthetic samples: [examples](examples/README.md). Never program these into a module. Supported fields and references: [decoder scope](hardware/FORMAT.md). EXPO is observational, not certified comprehensive.

To regenerate synthetic previews:

    gcc -std=c11 -fshort-wchar -ffunction-sections -fdata-sections -Wl,--gc-sections -O2 tests/render_preview.c src/model.c src/report.c src/i18n.c src/spd.c -o preview
    ./preview 5 1 > docs/profiles.svg
    ./preview 5 2 > docs/hex.svg
    ./preview 6 > docs/performance.svg

## License

[PolyForm Noncommercial 1.0.0](LICENSE) and [NOTICE](NOTICE). Public source for noncommercial use, modifications and redistribution under license terms; commercial use requires separate permission. Source-available, not OSI-approved open source.
