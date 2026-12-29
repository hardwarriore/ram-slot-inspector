#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
out="${1:-RAMSlotInspector.exe}"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
# Generate link-only import archives. The temporary dummy DLLs never ship.
# They are used to discover/export names to GNU ld's standard PE import libs.
make_import(){
  local dll="$1"; shift
  local f="$tmp/${dll}"
  printf 'LIBRARY %s.dll\nEXPORTS\n' "$dll" > "$f.def"
  printf '.text\n' > "$f.s"
  for symbol in "$@"; do
    printf ' %s\n' "$symbol" >> "$f.def"
    printf '.globl %s\n%s: ret\n' "$symbol" "$symbol" >> "$f.s"
  done
  as --64 -o "$f.o" "$f.s"
  objcopy -O pe-x86-64 "$f.o" "$f.obj"
  ld -mi386pep --dll -e 0 --out-implib "$f.a" -o "$f.dll" "$f.obj" "$f.def"
}
make_import KERNEL32 ExitProcess GetModuleHandleW GetSystemFirmwareTable GetPhysicallyInstalledSystemMemory GlobalMemoryStatusEx GlobalAlloc GlobalLock GlobalUnlock GlobalFree ReadFile GetFileSizeEx DeviceIoControl VirtualAlloc VirtualFree CreateThread QueryPerformanceCounter QueryPerformanceFrequency GetUserDefaultUILanguage WideCharToMultiByte CreateFileW WriteFile CloseHandle
make_import USER32 RegisterClassExW CreateWindowExW DefWindowProcW GetMessageW TranslateMessage DispatchMessageW IsDialogMessageW ShowWindow UpdateWindow MoveWindow SendMessageW SetWindowTextW GetClientRect PostQuitMessage LoadCursorW MessageBoxW OpenClipboard EmptyClipboard SetClipboardData CloseClipboard EnableWindow InvalidateRect BeginPaint EndPaint GetDC ReleaseDC FillRect DrawTextW SetProcessDPIAware SetTimer KillTimer CreatePopupMenu AppendMenuW TrackPopupMenu DestroyMenu GetWindowRect DrawFocusRect GetWindowLongPtrW SetWindowLongPtrW
make_import GDI32 GetStockObject CreateFontW DeleteObject CreateSolidBrush CreatePen SelectObject SetTextColor SetBkColor SetBkMode RoundRect Rectangle MoveToEx LineTo CreateCompatibleDC CreateCompatibleBitmap DeleteDC BitBlt GetDeviceCaps
make_import COMDLG32 GetSaveFileNameW GetOpenFileNameW
flags=(-Wall -Wextra -Werror -std=c11 -Os -mabi=ms -mno-red-zone -ffreestanding -fno-stack-protector -fno-asynchronous-unwind-tables -fno-unwind-tables -fpie -fno-ident -fshort-wchar)
for source in model i18n report spd hardware bench winmain; do
  gcc "${flags[@]}" -c "src/$source.c" -o "$tmp/$source.o"
done
ld -mi386pep -Map="$tmp/link.map" --subsystem windows:6.0 --entry=start --dynamicbase --nxcompat --high-entropy-va --no-insert-timestamp --strip-all \
  -o "$out" "$tmp/winmain.o" "$tmp/model.o" "$tmp/i18n.o" "$tmp/report.o" "$tmp/spd.o" "$tmp/hardware.o" "$tmp/bench.o" "$tmp/KERNEL32.a" "$tmp/USER32.a" "$tmp/GDI32.a" "$tmp/COMDLG32.a"

if [[ -n "${RAMSLOT_LINK_MAP:-}" ]]; then cp "$tmp/link.map" "$RAMSLOT_LINK_MAP"; fi
