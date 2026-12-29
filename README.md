# RAM Slot Inspector

A lightweight, portable **Windows x64** memory hardware inspector, written in native C. It reads the system's SMBIOS firmware tables through the Windows API and visualizes reported memory devices without requiring a third-party driver, administrator privileges, or an internet connection.

**Version 2.0.0** · [Türkçe README](README.tr.md) · [License](LICENSE)

## Download

- **[Portable Windows x64 ZIP](dist/RAMSlotInspector-2.0.0-win-x64.zip)** — extract and run `RAMSlotInspector.exe`.
- [Executable](dist/RAMSlotInspector.exe) · [SHA-256 checksums](dist/SHA256SUMS.txt)

There is no installer. The executable is unsigned; Windows may display a SmartScreen warning. You can inspect the source and rebuild the application yourself.

## Interface

The illustrations below are **synthetic previews rendered from the application's drawing functions**, not screenshots from a physical Windows computer. The example notebook data is fictional.

![Overview preview](docs/overview.png)

![Module detail preview](docs/modules.png)

![Live memory preview](docs/live.png)

## Features

- **Overview:** installed physical memory, Windows-visible physical memory, reported devices (occupied / empty / uncertain), firmware capacity limit, system and motherboard information.
- **Interactive memory map:** each reported slot can be selected to view its details. DIMM and SO-DIMM are drawn with different proportions; other form factors are represented schematically. Standard contact counts are derived only for supported DDR/form-factor combinations.
- **Module details:** capacity, locator, bank, manufacturer, part and serial numbers, DDR generation, form factor, rated and configured transfer rates, rank, widths, voltage and array ECC.
- **Live memory:** Windows physical memory usage and a rolling 60-second history, updated each second.
- **Reports:** localized Unicode text, copy to clipboard, UTF-8 TXT and JSON exports. JSON keys are stable English identifiers.
- **Privacy:** serial numbers are hidden by default in the app and exports; explicit toggle reveals them. No network activity, analytics, driver, DLL installation, administrator privilege or firmware changes.
- **Localization:** English, Türkçe, Español, Français, 简体中文, العربية, 日本語. Follows supported Windows UI language at startup, can be changed immediately. Arabic supports RTL text direction; the overall window is not mirrored. Light/dark theme.
- **Navigation:** sidebar sections, click a slot, previous/next navigation, F5 refresh. Language and theme settings are session-only.

## Data integrity and limitations

The source is Microsoft's `GetSystemFirmwareTable` with provider `RSMB` plus Windows physical-memory APIs. SMBIOS Type 16 and Type 17 are parsed with bounds checks. Known non-system memory arrays, such as video memory, are excluded. Missing records and unknown capacity are not treated as empty slots.

- This is **not a direct SPD reader**. It cannot retrieve CAS/tRCD/tRP/tRAS, XMP/EXPO, exact PCB layout, instantaneous DDR clock or actual channel mode.
- DIMM/SO-DIMM illustrations differ in proportions and display known standard contacts; chip arrangement and key notches are not measured. They are not PCB drawings or physical motherboard layouts.
- Firmware's stated maximum is **not guaranteed upgrade compatibility**. Empty firmware records may not correspond to accessible physical sockets. Vendor firmware can be incomplete or inaccurate.
- Installed memory and the Windows-visible total are distinct. The live page displays Windows physical memory only.
- An unusually malformed or truncated firmware table is marked partial, and incomplete array totals are not asserted.

## Build from source

The Linux toolchain cross-build uses GCC, GNU assembler, objcopy and GNU ld with the `i386pep` PE emulation (e.g. Debian x86-64). No downloaded vendor libraries are needed.

```bash
bash build-linux.sh
```

This creates a native Windows PE32+ executable. Temporary import archives are generated at build time; the dummy DLLs used to create those archives are **never distributed**. The runtime imports only KERNEL32, USER32, GDI32 and COMDLG32.

A MinGW-w64 x64 toolchain can also build from source (alternative command, not tested here):

```sh
x86_64-w64-mingw32-gcc -std=c11 -Os -ffreestanding -fno-stack-protector -nostdlib -mwindows -Wl,-e,start -o RAMSlotInspector.exe src/model.c src/i18n.c src/report.c src/winmain.c -lkernel32 -luser32 -lgdi32 -lcomdlg32
```

## Tests and preview generation

```bash
python3 tests/test_model.py
python3 tests/test_pe.py
```

Eleven core tests exercise 32/96 GiB, extended size and transfer rates, empty vs uncertain records, array mismatch, video memory exclusion, Unicode, all seven languages, JSON escaping and serial-number privacy, malformed records and randomized input. The PE test maps the exact linked binary and runs the core functions with Microsoft x64 calling convention and relocation, including all seven UTF-16 localization tables.

Preview SVGs can be generated by compiling a mock GDI backend:

```bash
gcc -std=c11 -fshort-wchar -ffunction-sections -fdata-sections -Wl,--gc-sections -O2 tests/render_preview.c src/model.c src/report.c src/i18n.c -o preview
./preview 0 > docs/overview.svg
./preview 1 > docs/modules.svg
./preview 2 > docs/live.svg
```

These are not Windows screenshots. The application GUI, actual firmware read and save dialogs have not yet been verified on a real Windows PC. Please report observations with redacted hardware reports.

## License

[PolyForm Noncommercial License 1.0.0](LICENSE). Source is available for noncommercial use under those terms, including permitted modifications and redistribution. Commercial use requires separate permission. This is a source-available license, not an OSI-approved open-source license.

See [NOTICE](NOTICE) for required notices.
