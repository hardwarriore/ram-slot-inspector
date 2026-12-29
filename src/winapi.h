#ifndef WINAPI_H
#define WINAPI_H
#include <stdint.h>
#include <stddef.h>
typedef void *HANDLE;typedef HANDLE HWND;typedef HANDLE HINSTANCE;typedef HANDLE HDC;typedef HANDLE HGDIOBJ;typedef HANDLE HMENU;typedef HANDLE HFONT;typedef HANDLE HBRUSH;typedef HANDLE HBITMAP;typedef HANDLE HPEN;
typedef uint32_t DWORD;typedef uint32_t UINT;typedef int BOOL;typedef uint16_t WORD;
typedef uintptr_t WPARAM;typedef intptr_t LPARAM;typedef intptr_t LRESULT;typedef uint32_t COLORREF;
typedef LRESULT (*WNDPROC)(HWND,UINT,WPARAM,LPARAM);
typedef struct{int32_t x,y;}POINT;
typedef struct{int32_t left,top,right,bottom;}RECT;
typedef struct{unsigned cbSize,style;WNDPROC lpfnWndProc;int cbClsExtra,cbWndExtra;HINSTANCE hInstance;HANDLE hIcon,hCursor,hbrBackground;const wchar_t *lpszMenuName,*lpszClassName;HANDLE hIconSm;}WNDCLASSEXW;
typedef struct{HWND hwnd;UINT message;WPARAM wParam;LPARAM lParam;DWORD time;POINT pt;DWORD lPrivate;}MSG;
typedef struct{HDC hdc;BOOL fErase;RECT rcPaint;BOOL fRestore,fIncUpdate;uint8_t reserved[32];}PAINTSTRUCT;
typedef struct{DWORD dwLength,dwMemoryLoad;uint64_t ullTotalPhys,ullAvailPhys,ullTotalPageFile,ullAvailPageFile,ullTotalVirtual,ullAvailVirtual,ullAvailExtendedVirtual;}MEMORYSTATUSEX;
typedef struct{UINT CtlType,CtlID,itemID,itemAction,itemState;HWND hwndItem;HDC hDC;RECT rcItem;uintptr_t itemData;}DRAWITEMSTRUCT;
typedef struct{POINT ptReserved,ptMaxSize,ptMaxPosition,ptMinTrackSize,ptMaxTrackSize;}MINMAXINFO;
typedef struct{DWORD lStructSize;HWND hwndOwner;HINSTANCE hInstance;const wchar_t *lpstrFilter;wchar_t *lpstrCustomFilter;DWORD nMaxCustFilter,nFilterIndex;wchar_t *lpstrFile;DWORD nMaxFile;wchar_t *lpstrFileTitle;DWORD nMaxFileTitle;const wchar_t *lpstrInitialDir,*lpstrTitle;DWORD Flags;WORD nFileOffset,nFileExtension;const wchar_t *lpstrDefExt;LPARAM lCustData;void *lpfnHook;const wchar_t *lpTemplateName;void *pvReserved;DWORD dwReserved,FlagsEx;}OPENFILENAMEW;
extern void ExitProcess(UINT);
extern HINSTANCE GetModuleHandleW(const wchar_t *);
extern UINT GetSystemFirmwareTable(DWORD,DWORD,void *,DWORD);
extern BOOL GetPhysicallyInstalledSystemMemory(uint64_t *);
extern BOOL GlobalMemoryStatusEx(MEMORYSTATUSEX *);
extern HANDLE GlobalAlloc(UINT,size_t);
extern void *GlobalLock(HANDLE);
extern BOOL GlobalUnlock(HANDLE);
extern HANDLE GlobalFree(HANDLE);
extern WORD GetUserDefaultUILanguage(void);
extern int WideCharToMultiByte(UINT,DWORD,const wchar_t *,int,char *,int,const char *,BOOL *);
extern HANDLE CreateFileW(const wchar_t *,DWORD,DWORD,void *,DWORD,DWORD,HANDLE);
extern BOOL WriteFile(HANDLE,const void *,DWORD,DWORD *,void *);
extern BOOL CloseHandle(HANDLE);
extern BOOL ReadFile(HANDLE,void *,DWORD,DWORD *,void *);
extern BOOL GetFileSizeEx(HANDLE,int64_t *);
extern BOOL DeviceIoControl(HANDLE,DWORD,void *,DWORD,void *,DWORD,DWORD *,void *);
extern void *VirtualAlloc(void *,size_t,DWORD,DWORD);
extern BOOL VirtualFree(void *,size_t,DWORD);
extern HANDLE CreateThread(void *,size_t,DWORD (*)(void *),void *,DWORD,DWORD *);
extern BOOL QueryPerformanceCounter(int64_t *);
extern BOOL QueryPerformanceFrequency(int64_t *);
extern BOOL GetOpenFileNameW(OPENFILENAMEW *);

extern WORD RegisterClassExW(const WNDCLASSEXW *);
extern HWND CreateWindowExW(DWORD,const wchar_t *,const wchar_t *,DWORD,int,int,int,int,HWND,HANDLE,HINSTANCE,void *);
extern LRESULT DefWindowProcW(HWND,UINT,WPARAM,LPARAM);
extern int GetMessageW(MSG *,HWND,UINT,UINT);
extern BOOL TranslateMessage(const MSG *);
extern BOOL IsDialogMessageW(HWND,MSG *);
extern LRESULT DispatchMessageW(const MSG *);
extern BOOL ShowWindow(HWND,int);
extern BOOL UpdateWindow(HWND);
extern BOOL MoveWindow(HWND,int,int,int,int,BOOL);
extern LRESULT SendMessageW(HWND,UINT,WPARAM,LPARAM);
extern BOOL SetWindowTextW(HWND,const wchar_t *);
extern BOOL GetClientRect(HWND,RECT *);
extern void PostQuitMessage(int);
extern HANDLE LoadCursorW(HINSTANCE,const wchar_t *);
extern int MessageBoxW(HWND,const wchar_t *,const wchar_t *,UINT);
extern BOOL OpenClipboard(HWND);
extern BOOL EmptyClipboard(void);
extern HANDLE SetClipboardData(UINT,HANDLE);
extern BOOL CloseClipboard(void);
extern BOOL EnableWindow(HWND,BOOL);
extern BOOL InvalidateRect(HWND,const RECT *,BOOL);
extern HDC BeginPaint(HWND,PAINTSTRUCT *);
extern BOOL EndPaint(HWND,const PAINTSTRUCT *);
extern HDC GetDC(HWND);
extern int ReleaseDC(HWND,HDC);
extern int FillRect(HDC,const RECT *,HBRUSH);
extern int DrawTextW(HDC,const wchar_t *,int,RECT *,UINT);
extern BOOL SetProcessDPIAware(void);
extern uintptr_t SetTimer(HWND,uintptr_t,UINT,void *);
extern BOOL KillTimer(HWND,uintptr_t);
extern HMENU CreatePopupMenu(void);
extern BOOL AppendMenuW(HMENU,UINT,uintptr_t,const wchar_t *);
extern UINT TrackPopupMenu(HMENU,UINT,int,int,int,HWND,const RECT *);
extern BOOL DestroyMenu(HMENU);
extern BOOL GetWindowRect(HWND,RECT *);
extern BOOL DrawFocusRect(HDC,const RECT *);
extern intptr_t GetWindowLongPtrW(HWND,int);
extern intptr_t SetWindowLongPtrW(HWND,int,intptr_t);
extern HGDIOBJ GetStockObject(int);
extern HFONT CreateFontW(int,int,int,int,int,DWORD,DWORD,DWORD,DWORD,DWORD,DWORD,DWORD,DWORD,const wchar_t *);
extern BOOL DeleteObject(HGDIOBJ);
extern HBRUSH CreateSolidBrush(COLORREF);
extern HPEN CreatePen(int,int,COLORREF);
extern HGDIOBJ SelectObject(HDC,HGDIOBJ);
extern COLORREF SetTextColor(HDC,COLORREF);
extern COLORREF SetBkColor(HDC,COLORREF);
extern int SetBkMode(HDC,int);
extern BOOL RoundRect(HDC,int,int,int,int,int,int);
extern BOOL Rectangle(HDC,int,int,int,int);
extern BOOL MoveToEx(HDC,int,int,POINT *);
extern BOOL LineTo(HDC,int,int);
extern HDC CreateCompatibleDC(HDC);
extern HBITMAP CreateCompatibleBitmap(HDC,int,int);
extern BOOL DeleteDC(HDC);
extern BOOL BitBlt(HDC,int,int,int,int,HDC,int,int,DWORD);
extern int GetDeviceCaps(HDC,int);
extern BOOL GetSaveFileNameW(OPENFILENAMEW *);
#define RGB(r,g,b) ((COLORREF)((uint32_t)(r)|((uint32_t)(g)<<8)|((uint32_t)(b)<<16)))
#define WS_OVERLAPPEDWINDOW 0x00cf0000u
#define WS_VISIBLE 0x10000000u
#define WS_CHILD 0x40000000u
#define WS_TABSTOP 0x00010000u
#define WS_VSCROLL 0x00200000u
#define WS_CLIPCHILDREN 0x02000000u
#define WM_DESTROY 0x0002
#define WM_SIZE 0x0005
#define WM_PAINT 0x000f
#define WM_ERASEBKGND 0x0014
#define WM_GETMINMAXINFO 0x0024
#define WM_DRAWITEM 0x002b
#define WM_SETFONT 0x0030
#define WM_COMMAND 0x0111
#define WM_TIMER 0x0113
#define WM_CTLCOLORSTATIC 0x0138
#define WM_CTLCOLOREDIT 0x0133
#define WM_LBUTTONUP 0x0202
#define WM_MOUSEWHEEL 0x020a
#define WM_KEYDOWN 0x0100
#define DT_CENTER 0x1
#define DT_RIGHT 0x2
#define DT_VCENTER 0x4
#define DT_WORDBREAK 0x10
#define DT_SINGLELINE 0x20
#define DT_NOPREFIX 0x800
#define DT_END_ELLIPSIS 0x8000
#define DT_RTLREADING 0x20000
#endif
