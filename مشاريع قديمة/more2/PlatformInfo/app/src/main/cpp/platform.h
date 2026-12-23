/*
 * platform.h
 * ----------
 * مهمة هذا الملف: اكتشاف المنصة "عند الترجمة" (compile time).
 * أي أن المترجم هو من يخبرنا أين يُبنى البرنامج، عبر رموز (macros)
 * يعرّفها هو تلقائياً مثل _WIN32 و __linux__ و __aarch64__.
 *
 * الملف لا يحتوي أي دالة، فقط تعريفات (macros)، لذلك يمكن تضمينه
 * في أي ملف C آخر بدون أي كلفة وقت تشغيل.
 */

/* حارس التضمين: يمنع تضمين الملف مرتين في نفس وحدة الترجمة */
#ifndef PLATFORM_H
#define PLATFORM_H

/* نحتاج stdint.h للحصول على UINTPTR_MAX (أكبر قيمة يتسع لها مؤشر) */
#include <stdint.h>

/* نحتاج limits.h للحصول على ULONG_MAX (أكبر قيمة يتسع لها النوع long) */
#include <limits.h>


/* ====================================================================
 * الجزء 1: معرّفات الأنظمة
 * نعطي كل نظام رقماً ثابتاً لنقارن به لاحقاً داخل #if
 * ==================================================================== */

/* نظام غير معروف (القيمة الافتراضية) */
#define PLAT_ID_UNKNOWN 0

/* نظام ويندوز */
#define PLAT_ID_WINDOWS 1

/* نظام لينكس (توزيعات سطح المكتب والخوادم) */
#define PLAT_ID_LINUX   2

/* نظام أندرويد */
#define PLAT_ID_ANDROID 3

/* نظام macOS */
#define PLAT_ID_MACOS   4

/* نظام iOS و iPadOS (لا يمكن التفريق بينهما عند الترجمة) */
#define PLAT_ID_IOS     5


/* ====================================================================
 * الجزء 2: اكتشاف نظام التشغيل
 * الترتيب مهم: أندرويد يعرّف __linux__ أيضاً، لذلك نفحصه قبل لينكس
 * ==================================================================== */

/* ويندوز: المترجم يعرّف _WIN32 على ويندوز 32 و 64 بت معاً */
#if defined(_WIN32)
    /* نسجّل رقم النظام لنقارن به لاحقاً */
    #define PLAT_OS      PLAT_ID_WINDOWS
    /* نسجّل اسم النظام كنص لنطبعه في التقرير */
    #define PLAT_OS_NAME "Windows"

/* أندرويد: يعرّف مترجم NDK الرمز __ANDROID__ (يجب فحصه قبل لينكس) */
#elif defined(__ANDROID__)
    #define PLAT_OS      PLAT_ID_ANDROID
    #define PLAT_OS_NAME "Android"

/* لينكس: يعرّف GCC و Clang الرمز __linux__ */
#elif defined(__linux__)
    #define PLAT_OS      PLAT_ID_LINUX
    #define PLAT_OS_NAME "Linux"

/* أنظمة أبل: __APPLE__ و __MACH__ معاً يدلان على نواة Darwin */
#elif defined(__APPLE__) && defined(__MACH__)
    /* هذا الملف من أبل يعرّف TARGET_OS_IPHONE وأخواتها */
    #include <TargetConditionals.h>

    /* TARGET_OS_IPHONE تساوي 1 على iOS و iPadOS (وعلى محاكيهما أيضاً) */
    #if TARGET_OS_IPHONE
        #define PLAT_OS      PLAT_ID_IOS
        #define PLAT_OS_NAME "iOS/iPadOS"
    /* غير ذلك فهو macOS */
    #else
        #define PLAT_OS      PLAT_ID_MACOS
        #define PLAT_OS_NAME "macOS"
    #endif

/* أي نظام آخر لا نعرفه بعد (مثل BSD) */
#else
    #define PLAT_OS      PLAT_ID_UNKNOWN
    #define PLAT_OS_NAME "Unknown"
#endif


/* ====================================================================
 * الجزء 3: اكتشاف المعمارية
 * ملاحظة مهمة: هذه معمارية "البرنامج المترجَم" وليست بالضرورة معمارية
 * الجهاز. مثلاً برنامج x86-64 يعمل على Mac من نوع Apple Silicon عبر
 * Rosetta سيقول x86-64 مع أن العتاد ARM64.
 * ==================================================================== */

/* معرّفات المعماريات */
#define PLAT_ARCH_ID_UNKNOWN 0
#define PLAT_ARCH_ID_X86_64  1
#define PLAT_ARCH_ID_ARM64   2

/* x86-64: GCC و Clang يعرّفان __x86_64__ ، و MSVC يعرّف _M_X64 */
#if defined(__x86_64__) || defined(_M_X64) || defined(_M_AMD64)
    #define PLAT_ARCH      PLAT_ARCH_ID_X86_64
    #define PLAT_ARCH_NAME "x86-64"

/* ARM64: GCC و Clang يعرّفان __aarch64__ (أو __arm64__ على أبل) ، و MSVC يعرّف _M_ARM64 */
#elif defined(__aarch64__) || defined(__arm64__) || defined(_M_ARM64)
    #define PLAT_ARCH      PLAT_ARCH_ID_ARM64
    #define PLAT_ARCH_NAME "ARM64"

/* معمارية لم ندعمها بعد */
#else
    #define PLAT_ARCH      PLAT_ARCH_ID_UNKNOWN
    #define PLAT_ARCH_NAME "Unknown"
#endif


/* ====================================================================
 * الجزء 4: حجم المؤشر
 * نقيسه من UINTPTR_MAX: وهي أكبر قيمة يتسع لها مؤشر على هذه المنصة.
 * هذه الطريقة أدق من افتراض حجم معين لأنها تعتمد على المترجم نفسه.
 * ==================================================================== */

/* إذا كانت القيمة العظمى 64 بتاً كلها فالمؤشر 64 بت */
#if UINTPTR_MAX == 0xFFFFFFFFFFFFFFFFu
    #define PLAT_POINTER_BITS 64
/* إذا كانت 32 بتاً فالمؤشر 32 بت */
#elif UINTPTR_MAX == 0xFFFFFFFFu
    #define PLAT_POINTER_BITS 32
/* إذا كانت 16 بتاً فالمؤشر 16 بت */
#elif UINTPTR_MAX == 0xFFFFu
    #define PLAT_POINTER_BITS 16
/* غير ذلك نضع صفراً بمعنى "غير معروف" */
#else
    #define PLAT_POINTER_BITS 0
#endif


/* ====================================================================
 * الجزء 5: نموذج البيانات (Data Model)
 * يحدد حجم int و long والمؤشر. الفرق الأشهر في أنظمة 64 بت:
 *   LP64  : long = 64 بت  (لينكس، macOS، أندرويد، iOS)
 *   LLP64 : long = 32 بت  (ويندوز 64 بت)
 *   ILP32 : int و long والمؤشر كلها 32 بت (الأنظمة 32 بت)
 * ==================================================================== */

/* أنظمة المؤشر 64 بت */
#if PLAT_POINTER_BITS == 64
    /* إذا كان long بحجم 32 بت فهذا LLP64 (ويندوز) */
    #if ULONG_MAX == 0xFFFFFFFFu
        #define PLAT_DATA_MODEL "LLP64"
    /* وإلا فـ long بحجم 64 بت وهذا LP64 (يونكس) */
    #else
        #define PLAT_DATA_MODEL "LP64"
    #endif

/* أنظمة المؤشر 32 بت */
#elif PLAT_POINTER_BITS == 32
    #define PLAT_DATA_MODEL "ILP32"

/* حالات أخرى لم ندرسها بعد */
#else
    #define PLAT_DATA_MODEL "Unknown"
#endif


/* ====================================================================
 * الجزء 6: ترتيب البايتات (Endianness)
 * Little: البايت الأقل أهمية يُخزَّن أولاً (x86 و معظم ARM)
 * Big   : البايت الأكثر أهمية يُخزَّن أولاً (s390x وبعض PowerPC)
 * إن لم يمكن معرفته عند الترجمة فلن نعرّف PLAT_ENDIAN_NAME أبداً،
 * وسيقيسه main.c عند التشغيل كحل بديل.
 * ==================================================================== */

/* GCC و Clang يوفران هذه الرموز الثلاثة */
#if defined(__BYTE_ORDER__) && defined(__ORDER_LITTLE_ENDIAN__) && defined(__ORDER_BIG_ENDIAN__)
    /* إذا تساوى ترتيب المنصة مع ترتيب Little */
    #if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
        #define PLAT_ENDIAN_NAME "Little"
    /* وإذا تساوى مع ترتيب Big */
    #elif __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
        #define PLAT_ENDIAN_NAME "Big"
    #endif

/* مترجم MSVC لا يوفر الرموز أعلاه، لكن ويندوز دائماً Little-endian */
#elif defined(_WIN32)
    #define PLAT_ENDIAN_NAME "Little"
#endif

/* نهاية حارس التضمين */
#endif
