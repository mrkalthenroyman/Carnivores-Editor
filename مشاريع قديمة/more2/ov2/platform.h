// platform.h
// الطبقة 1 من تقسيم Hunt.h: الأنواع الأساسية فقط، بدون أي واجهة نظام تشغيل.
// على ويندوز يبقى السلوك كما كان (windows.h). على غيره تُعرَّف الأنواع بعرض ثابت.
#ifndef CARNIVORES_PLATFORM_H
#define CARNIVORES_PLATFORM_H

#include <stdint.h>
#include <stddef.h>
#include <math.h>

#ifdef _WIN32
  #include <windows.h>
  #include <winuser.h>
#else
  typedef uint8_t   BYTE;
  typedef uint8_t   byte;      // ويندوز يعرّفه عبر rpcndr.h، والكود يستعمله بحروف صغيرة
  typedef uint16_t  WORD;
  typedef uint32_t  DWORD;     // 32 بت دائماً، كما على ويندوز
  typedef int32_t   BOOL;
  typedef char*     LPSTR;
  typedef void*     LPVOID;
  #ifndef TRUE
   #define TRUE  1
   #define FALSE 0
  #endif

  // مؤقت: أنواع تظهر في المتغيرات العامة (hunt_legacy.h) وتخص ويندوز.
  // ستُنقل مع تلك المتغيرات إلى طبقة المنصة في المرحلة التالية.
  typedef void* HANDLE;  typedef void* HWND;   typedef void* HDC;
  typedef void* HFONT;   typedef void* HBITMAP;  typedef void* HCURSOR;
  typedef void* LPDIRECTDRAW;  typedef void* LPDIRECTDRAW2;
  typedef void* LPDIRECTDRAWSURFACE;
#endif

// ملفات اللعبة تُقرأ بحجوم ثابتة، فهذه الافتراضات يجب ألا تتغير.
static_assert(sizeof(BYTE)  == 1, "BYTE must be 1 byte");
static_assert(sizeof(WORD)  == 2, "WORD must be 2 bytes");
static_assert(sizeof(DWORD) == 4, "DWORD must be 4 bytes");
static_assert(sizeof(BOOL)  == 4, "BOOL must be 4 bytes");
static_assert(sizeof(float) == 4, "float must be 4 bytes");

#endif // CARNIVORES_PLATFORM_H
