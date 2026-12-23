// platform_win32.h
// كل ما يرتبط بنظام التشغيل أو بـ DirectDraw: النوافذ والذاكرة والخطوط والسطوح (منقول من Hunt.h دون تغيير).
// هذه هي الواجهة التي ستحل محلها طبقة المنصة الجديدة (SDL أو غيره) لاحقاً.
// على غير ويندوز تُعرَّف الأنواع كمؤشرات معتمة في platform.h فقط لتُترجم التصريحات.
#ifndef CARNIVORES_PLATFORM_WIN32_H
#define CARNIVORES_PLATFORM_WIN32_H

#include "platform.h"
#include "types.h"
#include "defs.h"

int GetTextW(HDC, LPSTR);
LPVOID _HeapAlloc(HANDLE hHeap, DWORD dwFlags, DWORD dwBytes);
BOOL _HeapFree(HANDLE hHeap, DWORD  dwFlags, LPVOID lpMem);
//========== common ==================//
_EXTORNOT   HWND    hwndMain;
_EXTORNOT   HANDLE  hInst;
_EXTORNOT   HANDLE  Heap;
_EXTORNOT   HDC     hdcMain, hdcCMain;
_EXTORNOT HFONT fnt_BIG, fnt_Small, fnt_Midd;
//========== Render ==================//
_EXTORNOT   LPDIRECTDRAW lpDD;
_EXTORNOT   LPDIRECTDRAW2 lpDD2;
_EXTORNOT   LPDIRECTDRAWSURFACE lpddsPrimary;
_EXTORNOT   HBITMAP hbmpVideoBuf, hbmpMenuBuf, hbmpMenuBuf2;
_EXTORNOT   HCURSOR hcArrow;
void InitAudioSystem(HWND);

#endif // CARNIVORES_PLATFORM_WIN32_H
