// Hunt.h  (ملف جامع للتوافق)
// الملفات القديمة تضم هذا الملف كما كانت. محتواه موزَّع على:
//   platform.h        -> الأنواع الأساسية
//   types.h           -> الثوابت وهياكل البيانات
//   defs.h            -> ماكرو _EXTORNOT وأعلام وثوابت المحرك
//   globals.h         -> المتغيرات العامة المستقلة عن النظام
//   platform_win32.h  -> متغيرات ودوال مرتبطة بويندوز وDirectDraw
//   functions.h       -> تصريحات الدوال
#ifndef CARNIVORES_HUNT_H
#define CARNIVORES_HUNT_H

#include "platform.h"

#ifdef _WIN32
  #include "resource.h"
  #include "ddraw.h"
  #ifdef _d3d
    #include <d3d.h>
  #endif
#endif

#include "types.h"
#include "defs.h"
#include "globals.h"
#include "platform_win32.h"
#include "functions.h"

#endif // CARNIVORES_HUNT_H
