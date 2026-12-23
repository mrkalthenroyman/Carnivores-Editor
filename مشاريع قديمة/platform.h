/*
 * platform.h  (الإصدار 5، بصيغة C89)
 * ----------------------------------
 * مهمة هذا الملف: اكتشاف المنصة "عند الترجمة" فقط، بدون أي دالة
 * وبدون أي كلفة وقت تشغيل.
 *
 * قواعد C89 المتبعة هنا (لتعمل على مترجمات الأجهزة الصغيرة القديمة):
 *   - تعليقات من النوع القديم فقط، بدون الشرطتين المائلتين.
 *   - لا نضمّن stdint.h إلا عند توفر دليل معقول على وجوده.
 *   - لا نكتب ثوابت أكبر من 32 بت داخل #if إلا حيث يُضمن دعمها.
 *   - نفضّل Unknown على تخمين ABI أو حجم مؤشر غير مضمون.
 *
 * الرموز التي يصدّرها الملف (الأسماء القديمة محفوظة كما هي):
 *   PLAT_OS, PLAT_OS_NAME          نظام التشغيل أو المنصة
 *   PLAT_DEVICE_NAME               الجهاز المحدد إن عُرف (مثل PlayStation 5)
 *   PLAT_IS_MACCATALYST             هل الهدف Mac Catalyst؟
 *   PLAT_ARCH, PLAT_ARCH_NAME      المعمارية (مع تمييز ARM64EC)
 *   PLAT_WORD_BITS                 عرض الكلمة الطبيعي للمعالج بالبت
 *   PLAT_POINTER_BITS              حجم المؤشر بالبت
 *   PLAT_DATA_MODEL                نموذج البيانات
 *   PLAT_ENDIAN_NAME               ترتيب البايتات (قد لا يُعرَّف)
 *   PLAT_TIER, PLAT_TIER_NAME      الطبقة (Tier0 .. Tier4, Custom)
 *   PLAT_COMPILER_NAME             اسم المترجم
 *   PLAT_TARGET_API                رقم الإصدار الأدنى المستهدف (0 إن لم يُعرف)
 *   PLAT_IS_CONSOLE / PLAT_IS_MOBILE / PLAT_IS_POSIX / PLAT_IS_APPLE
 *   PLAT_HAS_FILE_IO               هل نتوقع fopen/fclose؟ (يمكن فرضه بـ -D)
 *   PLAT_IS_64BIT                  1 إذا كان المؤشر وعرض الكلمة كلاهما 64 بت
 *   PLAT_ARCH_TAG, PLAT_OS_TAG,
 *   PLAT_ABI_TAG, PLAT_TARGET_TAG  وسوم نصية قصيرة تربط المعمارية والنظام
 *                                  والبيئة (مثل x86_64-linux-gnu)
 *   PLAT_ABI_NAME                  اسم ABI التفصيلي إن عُرف (مثل n32 أو ELFv2)
 *   PLAT_IS_ARM64E                 هل الهدف arm64e (مصادقة المؤشرات في أبل)؟
 *   PLAT_STATIC_ASSERT(name, cond) فحص وقت الترجمة صالح لـ C89
 *
 * التخصيص من سطر أوامر المترجم (يتغلب على الاكتشاف التلقائي):
 *   -DPLAT_CUSTOM_ARCH_NAME=\"Balanced-Ternary\"   معمارية خاصة (Tier Custom)
 *   -DPLAT_WORD_BITS=12                            لمعمارية لا نعرفها (مثل 12 بت)
 *   -DPLAT_POINTER_BITS=16                         لفرض حجم المؤشر
 *   -DPLAT_HAS_FILE_IO=0                           لتعطيل إخراج الملفات
 *   -DPLAT_CUSTOM_DEVICE_NAME=\"MyBoard\"          لتسمية لوحة/جهاز خاص
 *   -DPLAT_CUSTOM_OS_NAME=\"FreeRTOS\"             لنظام لا يعرّف المترجم له رمزاً
 *                                                  (FreeRTOS و ThreadX وأمثالهما)
 *
 * تنبيه: ما يخص أجهزة الألعاب مبني على ماكرو منشورة علناً أو مستعملة
 * في مشاريع مفتوحة. حزم التطوير الرسمية خاضعة لاتفاقيات سرية، فتحقق
 * من هذه الرموز في وثائق الحزمة الرسمية حين تحصل عليها.
 *
 * وسوم المصدر في تعليقات الإصدار 4 (للرموز المضافة فيه فقط):
 *   [V] رمز راجعته في مصدر عام (وثائق مترجم أو مشروع مفتوح) أثناء التطوير
 *   [M] رمز من الذاكرة، لم أجد له مصدراً أثناء التطوير: تحقق منه بمترجم حقيقي
 * سجل التحقق الكامل لكل رمز (ما راجعته في مصدر عام وما بقي من الذاكرة) في
 * الملف المرافق MACRO_SOURCES.md. ما لا وسم له هنا فمكانه في ذلك السجل.
 * لم يُجرَّب أي رمز هنا على مترجم الجهاز الحقيقي إلا لينكس x86-64 بـ GCC.
 */

/* حارس التضمين */
#ifndef PLATFORM_H
#define PLATFORM_H

/* limits.h موجود في C89 دائماً، ونحتاجه لنموذج البيانات */
#include <limits.h>


/* ====================================================================
 * الجزء 0: هل يتوفر stdint.h؟
 * لا توجد طريقة C89 قياسية لاختبار وجود ترويسة اختيارية قبل تضمينها.
 * نستعمل __has_include إن وفره المترجم، ثم دلائل إصدار معروفة.
 * ==================================================================== */
#if defined(__has_include)
    #if __has_include(<stdint.h>)
        #define PLAT_HAS_STDINT 1
    #else
        #define PLAT_HAS_STDINT 0
    #endif
#elif defined(__STDC_VERSION__) && __STDC_VERSION__ >= 199901L
    #define PLAT_HAS_STDINT 1
#elif defined(__cplusplus) && __cplusplus >= 201103L
    #define PLAT_HAS_STDINT 1
#elif defined(_MSC_VER) && _MSC_VER >= 1600
    #define PLAT_HAS_STDINT 1
#elif defined(__GNUC__) && \
      ((__GNUC__ > 4) || (__GNUC__ == 4 && __GNUC_MINOR__ >= 5))
    #define PLAT_HAS_STDINT 1
#else
    #define PLAT_HAS_STDINT 0
#endif

#if PLAT_HAS_STDINT
    #include <stdint.h>
#endif

/* ====================================================================
 * الجزء 1: معرّفات الأنظمة والمنصات
 * ==================================================================== */
#define PLAT_ID_UNKNOWN          0
#define PLAT_ID_WINDOWS          1
#define PLAT_ID_LINUX            2
#define PLAT_ID_ANDROID          3
#define PLAT_ID_MACOS            4
#define PLAT_ID_IOS              5
#define PLAT_ID_TVOS             6
#define PLAT_ID_WATCHOS          7
#define PLAT_ID_VISIONOS         8
#define PLAT_ID_FREEBSD          9
#define PLAT_ID_OPENBSD          10
#define PLAT_ID_NETBSD           11
#define PLAT_ID_DRAGONFLY        12
#define PLAT_ID_SOLARIS          13
#define PLAT_ID_AIX              14
#define PLAT_ID_HAIKU            15
#define PLAT_ID_QNX              16
#define PLAT_ID_FUCHSIA          17
#define PLAT_ID_CYGWIN           18
#define PLAT_ID_EMSCRIPTEN       19
#define PLAT_ID_WASI             20
#define PLAT_ID_BAREMETAL        21
#define PLAT_ID_MSDOS            22
#define PLAT_ID_OHOS             23
#define PLAT_ID_HPUX             24
#define PLAT_ID_ZOS              25
#define PLAT_ID_IBMI             26
#define PLAT_ID_IRIX             27
#define PLAT_ID_TRU64            28
#define PLAT_ID_OPENVMS          29
/* أجهزة الألعاب */
#define PLAT_ID_XBOX             30
#define PLAT_ID_PLAYSTATION      31
#define PLAT_ID_NINTENDO_SWITCH  32
#define PLAT_ID_NINTENDO_LEGACY  33
/* أنظمة أخرى */
#define PLAT_ID_REDOX            34
#define PLAT_ID_SERENITY         35
#define PLAT_ID_HURD             36
#define PLAT_ID_INTEGRITY        37
/* أنظمة الوقت الحقيقي (RTOS) */
#define PLAT_ID_ZEPHYR           40
#define PLAT_ID_VXWORKS          41
#define PLAT_ID_RTEMS            42
#define PLAT_ID_NUTTX            43
/* نظام يحدده المستخدم بـ -DPLAT_CUSTOM_OS_NAME */
#define PLAT_ID_CUSTOM           99


/* ====================================================================
 * الجزء 2: اكتشاف نظام التشغيل أو المنصة
 * الترتيب مهم جداً:
 *   - الأجهزة أولاً: Xbox يعرّف _WIN32 أيضاً، وPlayStation مبني على
 *     FreeBSD، فلو فحصنا ويندوز أو BSD أولاً لأخطأنا.
 *   - أندرويد قبل لينكس لأنه يعرّف __linux__ أيضاً.
 * ==================================================================== */

/* نظام يحدده المستخدم صراحةً: يتغلب على الاكتشاف التلقائي.
   مفيد لأنظمة لا يعرّف مترجمها رمزاً (مثل FreeRTOS) */
#if defined(PLAT_CUSTOM_OS_NAME)
    #define PLAT_OS      PLAT_ID_CUSTOM
    #define PLAT_OS_NAME PLAT_CUSTOM_OS_NAME

/* Xbox (حزمة GDK): _GAMING_XBOX ، والرموز القديمة _XBOX_ONE و _DURANGO */
#elif defined(_GAMING_XBOX) || defined(_XBOX_ONE) || defined(_DURANGO)
    #define PLAT_OS      PLAT_ID_XBOX
    #define PLAT_OS_NAME "Xbox"
    #if defined(_GAMING_XBOX_SCARLETT)
        #define PLAT_DEVICE_NAME "Xbox Series X|S"
    #elif defined(_GAMING_XBOX_XBOXONE) || defined(_XBOX_ONE) || defined(_DURANGO)
        #define PLAT_DEVICE_NAME "Xbox One"
    #else
        #define PLAT_DEVICE_NAME "Xbox"
    #endif

/* PlayStation 5: __PROSPERO__ (يجب فحصه قبل PS4) */
#elif defined(__PROSPERO__)
    #define PLAT_OS          PLAT_ID_PLAYSTATION
    #define PLAT_OS_NAME     "PlayStation"
    #define PLAT_DEVICE_NAME "PlayStation 5"

/* PlayStation 4: __ORBIS__ */
#elif defined(__ORBIS__)
    #define PLAT_OS          PLAT_ID_PLAYSTATION
    #define PLAT_OS_NAME     "PlayStation"
    #define PLAT_DEVICE_NAME "PlayStation 4"

/* Nintendo Switch: __SWITCH__ (devkitPro/libnx) أو رمز حزمة نينتندو الرسمية.
   لا أعرف رموز Nintendo Switch 2 بعد، فأضفها حين تتحقق منها */
#elif defined(__SWITCH__) || defined(NN_BUILD_TARGET_PLATFORM_NX)
    #define PLAT_OS          PLAT_ID_NINTENDO_SWITCH
    #define PLAT_OS_NAME     "Nintendo Switch"
    #define PLAT_DEVICE_NAME "Nintendo Switch"

/* ---- أجهزة ألعاب أقدم (رموزها من مشاريع مفتوحة، تحقق منها) ---- */

/* PlayStation 3: رمز حزمة سوني القديمة المعروف في مكتبات كثيرة */
#elif defined(__CELLOS_LV2__)
    #define PLAT_OS          PLAT_ID_PLAYSTATION
    #define PLAT_OS_NAME     "PlayStation"
    #define PLAT_DEVICE_NAME "PlayStation 3"

/* PlayStation Vita (vitasdk) */
#elif defined(__vita__) || defined(__psp2__)
    #define PLAT_OS          PLAT_ID_PLAYSTATION
    #define PLAT_OS_NAME     "PlayStation"
    #define PLAT_DEVICE_NAME "PlayStation Vita"

/* PSP (pspsdk) */
#elif defined(__PSP__)
    #define PLAT_OS          PLAT_ID_PLAYSTATION
    #define PLAT_OS_NAME     "PlayStation"
    #define PLAT_DEVICE_NAME "PSP"

/* أجهزة نينتندو القديمة عبر devkitPro. نفحص Wii U قبل Wii */
#elif defined(__WIIU__)
    #define PLAT_OS          PLAT_ID_NINTENDO_LEGACY
    #define PLAT_OS_NAME     "Nintendo"
    #define PLAT_DEVICE_NAME "Wii U"
#elif defined(__wii__) || defined(HW_RVL)
    #define PLAT_OS          PLAT_ID_NINTENDO_LEGACY
    #define PLAT_OS_NAME     "Nintendo"
    #define PLAT_DEVICE_NAME "Wii"
#elif defined(__gamecube__) || defined(HW_DOL)
    #define PLAT_OS          PLAT_ID_NINTENDO_LEGACY
    #define PLAT_OS_NAME     "Nintendo"
    #define PLAT_DEVICE_NAME "GameCube"
#elif defined(__3DS__)
    #define PLAT_OS          PLAT_ID_NINTENDO_LEGACY
    #define PLAT_OS_NAME     "Nintendo"
    #define PLAT_DEVICE_NAME "Nintendo 3DS"
#elif defined(__NDS__)
    #define PLAT_OS          PLAT_ID_NINTENDO_LEGACY
    #define PLAT_OS_NAME     "Nintendo"
    #define PLAT_DEVICE_NAME "Nintendo DS"

/* ---- أنظمة الوقت الحقيقي (RTOS) ----
   نفحصها قبل ويندوز ولينكس: NuttX في وضع المحاكاة يُبنى بمترجم النظام
   المضيف، فقد تظهر معه رموز لينكس أو macOS، والذي يهمنا هو NuttX. */

/* Zephyr [V]: __ZEPHYR__ تعرّفه ترويسات Zephyr وأوامر بنائه، وليس المترجم */
#elif defined(__ZEPHYR__)
    #define PLAT_OS      PLAT_ID_ZEPHYR
    #define PLAT_OS_NAME "Zephyr"

/* NuttX [V]: __NuttX__ يعرّفه مترجم NuttX المرافق، وفي المحاكاة يعرّفه البناء */
#elif defined(__NuttX__)
    #define PLAT_OS      PLAT_ID_NUTTX
    #define PLAT_OS_NAME "NuttX"

/* VxWorks [V]: __vxworks يظهر في شيفرة GCC نفسها. __VXWORKS__ [M] */
#elif defined(__vxworks) || defined(__VXWORKS__)
    #define PLAT_OS      PLAT_ID_VXWORKS
    #define PLAT_OS_NAME "VxWorks"

/* RTEMS [V]: __rtems__ */
#elif defined(__rtems__)
    #define PLAT_OS      PLAT_ID_RTEMS
    #define PLAT_OS_NAME "RTEMS"

/* Cygwin: نتحقق منه قبل _WIN32 حتى لا يختلط ببيئة Win32 الأصلية.
   غالباً لا يعرّف Cygwin _WIN32، لكن بعض خيارات البناء قد تضيفه. */
#elif defined(__CYGWIN__)
    #define PLAT_OS      PLAT_ID_CYGWIN
    #define PLAT_OS_NAME "Cygwin"

/* ويندوز: _WIN32 على ويندوز 32 و 64 بت معاً */
#elif defined(_WIN32)
    #define PLAT_OS      PLAT_ID_WINDOWS
    #define PLAT_OS_NAME "Windows"

/* WebAssembly عبر Emscripten (متصفح أو Node) */
#elif defined(__EMSCRIPTEN__)
    #define PLAT_OS      PLAT_ID_EMSCRIPTEN
    #define PLAT_OS_NAME "Emscripten"

/* WebAssembly عبر WASI (خارج المتصفح) */
#elif defined(__wasi__)
    #define PLAT_OS      PLAT_ID_WASI
    #define PLAT_OS_NAME "WASI"

/* OpenHarmony و HarmonyOS NEXT [V]: __OHOS__ . يستعمل musl ويتصرف كأندرويد
   في أدوات البناء. يُرجَّح أن مترجمه يعرّف __linux__ أيضاً (استنتاج من اسم
   الهدف linux-ohos)، لذلك نفحصه قبل لينكس وقبل أندرويد */
#elif defined(__OHOS__)
    #define PLAT_OS      PLAT_ID_OHOS
    #define PLAT_OS_NAME "OpenHarmony"

/* أندرويد (قبل لينكس) */
#elif defined(__ANDROID__)
    #define PLAT_OS      PLAT_ID_ANDROID
    #define PLAT_OS_NAME "Android"

/* لينكس */
#elif defined(__linux__) || defined(__linux)
    #define PLAT_OS      PLAT_ID_LINUX
    #define PLAT_OS_NAME "Linux"

/* أنظمة أبل: Darwin */
#elif defined(__APPLE__) && defined(__MACH__)
    #include <TargetConditionals.h>
    #include <Availability.h>

    /* visionOS و tvOS و watchOS قد تعرّف TARGET_OS_IPHONE أيضاً،
       لذلك نفحصها قبله. والحماية بـ defined لأن SDK قديماً قد لا يعرفها */
    #if defined(TARGET_OS_VISION) && TARGET_OS_VISION
        #define PLAT_OS      PLAT_ID_VISIONOS
        #define PLAT_OS_NAME "visionOS"
    #elif defined(TARGET_OS_TV) && TARGET_OS_TV
        #define PLAT_OS      PLAT_ID_TVOS
        #define PLAT_OS_NAME "tvOS"
    #elif defined(TARGET_OS_WATCH) && TARGET_OS_WATCH
        #define PLAT_OS      PLAT_ID_WATCHOS
        #define PLAT_OS_NAME "watchOS"
    /* Mac Catalyst: تطبيق iPad يعمل على macOS، فنعدّه macOS */
    #elif defined(TARGET_OS_MACCATALYST) && TARGET_OS_MACCATALYST
        #define PLAT_OS      PLAT_ID_MACOS
        #define PLAT_OS_NAME "macOS"
        #define PLAT_IS_MACCATALYST 1
    #elif TARGET_OS_IPHONE
        #define PLAT_OS      PLAT_ID_IOS
        #define PLAT_OS_NAME "iOS/iPadOS"
    #else
        #define PLAT_OS      PLAT_ID_MACOS
        #define PLAT_OS_NAME "macOS"
    #endif

/* عائلة BSD */
#elif defined(__FreeBSD__)
    #define PLAT_OS      PLAT_ID_FREEBSD
    #define PLAT_OS_NAME "FreeBSD"
#elif defined(__OpenBSD__)
    #define PLAT_OS      PLAT_ID_OPENBSD
    #define PLAT_OS_NAME "OpenBSD"
#elif defined(__NetBSD__)
    #define PLAT_OS      PLAT_ID_NETBSD
    #define PLAT_OS_NAME "NetBSD"
#elif defined(__DragonFly__)
    #define PLAT_OS      PLAT_ID_DRAGONFLY
    #define PLAT_OS_NAME "DragonFly BSD"

/* أنظمة يونكس التجارية وغيرها */

/* HP-UX [V]: __hpux (يعرّفه مترجم aC++) */
#elif defined(__hpux)
    #define PLAT_OS      PLAT_ID_HPUX
    #define PLAT_OS_NAME "HP-UX"

/* IBM z/OS [M]: __MVS__ */
#elif defined(__MVS__)
    #define PLAT_OS      PLAT_ID_ZOS
    #define PLAT_OS_NAME "z/OS"

/* IBM i [M]: __OS400__ */
#elif defined(__OS400__)
    #define PLAT_OS      PLAT_ID_IBMI
    #define PLAT_OS_NAME "IBM i"

/* IRIX [M]: __sgi */
#elif defined(__sgi)
    #define PLAT_OS      PLAT_ID_IRIX
    #define PLAT_OS_NAME "IRIX"

/* Tru64 UNIX [M]: __osf__ */
#elif defined(__osf__)
    #define PLAT_OS      PLAT_ID_TRU64
    #define PLAT_OS_NAME "Tru64 UNIX"

/* OpenVMS [M]: __VMS */
#elif defined(__VMS)
    #define PLAT_OS      PLAT_ID_OPENVMS
    #define PLAT_OS_NAME "OpenVMS"

/* Redox [M]: __redox__ و SerenityOS [M]: __serenity__ */
#elif defined(__redox__)
    #define PLAT_OS      PLAT_ID_REDOX
    #define PLAT_OS_NAME "Redox"
#elif defined(__serenity__)
    #define PLAT_OS      PLAT_ID_SERENITY
    #define PLAT_OS_NAME "SerenityOS"

/* GNU Hurd [V]: __GNU__ (قائمة predef لأنظمة التشغيل) */
#elif defined(__GNU__)
    #define PLAT_OS      PLAT_ID_HURD
    #define PLAT_OS_NAME "GNU Hurd"

/* INTEGRITY [V]: __INTEGRITY (قائمة predef لأنظمة التشغيل) */
#elif defined(__INTEGRITY)
    #define PLAT_OS      PLAT_ID_INTEGRITY
    #define PLAT_OS_NAME "INTEGRITY"

#elif defined(__sun)
    #define PLAT_OS      PLAT_ID_SOLARIS
    /* illumos [M]: __illumos__ ، وهو فرع من Solaris يشترك معه في __sun */
    #if defined(__illumos__)
        #define PLAT_OS_NAME "illumos"
    #else
        #define PLAT_OS_NAME "Solaris"
    #endif
#elif defined(_AIX)
    #define PLAT_OS      PLAT_ID_AIX
    #define PLAT_OS_NAME "AIX"
#elif defined(__HAIKU__)
    #define PLAT_OS      PLAT_ID_HAIKU
    #define PLAT_OS_NAME "Haiku"
#elif defined(__QNXNTO__) || defined(__QNX__)
    #define PLAT_OS      PLAT_ID_QNX
    #define PLAT_OS_NAME "QNX"
#elif defined(__Fuchsia__)
    #define PLAT_OS      PLAT_ID_FUCHSIA
    #define PLAT_OS_NAME "Fuchsia"
/* MS-DOS: Turbo C و DJGPP (__MSDOS__) و Watcom (__DOS__) */
#elif defined(__MSDOS__) || defined(__DOS__)
    #define PLAT_OS      PLAT_ID_MSDOS
    #define PLAT_OS_NAME "MS-DOS"

/* لا نظام تشغيل: مترجمات المتحكمات الدقيقة والأجهزة الصغيرة (Tier0).
   ملاحظة: cc65 يستهدف أحياناً حواسيب منزلية لها نظام في الذاكرة الثابتة،
   لكننا نعدّها هنا بلا نظام لأن لا واجهة نظام قياسية يُعتمد عليها */
#elif defined(__AVR__) || defined(__ICCAVR__) || defined(__MSP430__) || \
      defined(__SDCC) || defined(__C51__) || defined(__CC65__)
    #define PLAT_OS      PLAT_ID_BAREMETAL
    #define PLAT_OS_NAME "None (bare metal)"

/* أي نظام آخر لا نعرفه بعد */
#else
    #define PLAT_OS      PLAT_ID_UNKNOWN
    #define PLAT_OS_NAME "Unknown"
#endif

/* اسم الجهاز الافتراضي إن لم يحدده أحد الفروع أعلاه */
#ifndef PLAT_DEVICE_NAME
    #define PLAT_DEVICE_NAME "Generic"
#endif

/* يسمح للمستخدم بتجاوز الاسم المكتشف، خصوصاً للوحات والأجهزة الخاصة. */
#if defined(PLAT_CUSTOM_DEVICE_NAME)
    #undef PLAT_DEVICE_NAME
    #define PLAT_DEVICE_NAME PLAT_CUSTOM_DEVICE_NAME
#endif

/* Mac Catalyst هو هدف macOS بواجهة ABI مشتقة من iOS. */
#ifndef PLAT_IS_MACCATALYST
    #define PLAT_IS_MACCATALYST 0
#endif


/* ====================================================================
 * الجزء 3: اكتشاف المترجم
 * clang يعرّف __GNUC__ أيضاً، فنفحصه قبل GCC
 * ==================================================================== */
#if defined(__INTEL_LLVM_COMPILER) || defined(__INTEL_COMPILER)
    #define PLAT_COMPILER_NAME "Intel"
/* مترجمات لا تُلتقط بدقة إن تُركت للفروع العامة (بعضها يعرّف __GNUC__
   أو __clang__ أيضاً، لذلك تُفحص قبلهما) */
/* MCST lcc لمعمارية Elbrus [V]: __MCST__ ، أو __LCC__ مع __e2k__
   (__LCC__ وحده يلتبس بمترجم "Little C Compiler" فلا نعتمد عليه) */
#elif defined(__MCST__) || (defined(__LCC__) && defined(__e2k__))
    #define PLAT_COMPILER_NAME "MCST lcc"
/* NEC C/C++ لمعالج SX-Aurora [V]: __NEC__ (ومنفذ Clang لهم يعرّفه أيضاً) */
#elif defined(__NEC__)
    #define PLAT_COMPILER_NAME "NEC"
/* HP aC++ على HP-UX [V]: __HP_aCC */
#elif defined(__HP_aCC)
    #define PLAT_COMPILER_NAME "HP aC++"
/* NVIDIA HPC [M]: __NVCOMPILER */
#elif defined(__NVCOMPILER)
    #define PLAT_COMPILER_NAME "NVIDIA HPC"
/* IBM XL [M]: __ibmxl__ أو __xlC__ */
#elif defined(__ibmxl__) || defined(__xlC__)
    #define PLAT_COMPILER_NAME "IBM XL"
/* Oracle Developer Studio [M]: __SUNPRO_C */
#elif defined(__SUNPRO_C)
    #define PLAT_COMPILER_NAME "Oracle Developer Studio"
/* Cray [M]: _CRAYC */
#elif defined(_CRAYC)
    #define PLAT_COMPILER_NAME "Cray"
#elif defined(__ARMCC_VERSION) && defined(__clang__)
    #define PLAT_COMPILER_NAME "Arm Clang"
#elif defined(__ARMCC_VERSION)
    #define PLAT_COMPILER_NAME "Arm Compiler"
#elif defined(__clang__) && defined(_MSC_VER)
    #define PLAT_COMPILER_NAME "Clang-cl"
#elif defined(__clang__)
    #define PLAT_COMPILER_NAME "Clang"
#elif defined(_MSC_VER)
    #define PLAT_COMPILER_NAME "MSVC"
#elif defined(__WATCOMC__)
    #define PLAT_COMPILER_NAME "Open Watcom"
#elif defined(__BORLANDC__) || defined(__TURBOC__)
    #define PLAT_COMPILER_NAME "Borland/Turbo C"
#elif defined(__TI_COMPILER_VERSION__)
    #define PLAT_COMPILER_NAME "Texas Instruments"
#elif defined(__SDCC)
    #define PLAT_COMPILER_NAME "SDCC"
#elif defined(__CC65__)
    #define PLAT_COMPILER_NAME "cc65"
#elif defined(__C51__)
    #define PLAT_COMPILER_NAME "Keil C51"
#elif defined(__ICCARM__) || defined(__IAR_SYSTEMS_ICC__)
    #define PLAT_COMPILER_NAME "IAR"
#elif defined(__TINYC__)
    #define PLAT_COMPILER_NAME "TinyCC"
#elif defined(__GNUC__)
    #define PLAT_COMPILER_NAME "GCC"
#else
    #define PLAT_COMPILER_NAME "Unknown"
#endif


/* ====================================================================
 * الجزء 4: اكتشاف المعمارية
 * هذه معمارية "البرنامج المترجَم" وليست بالضرورة معمارية العتاد
 * (مثلاً برنامج x86-64 تحت Rosetta على Apple Silicon).
 *
 * PLAT_ARCH_WORD_BITS هو عرض الكلمة الطبيعي للمعالج، وهو ما نبني عليه
 * الطبقات. وهو غير حجم المؤشر: المعالج 8 بت غالباً بمؤشر 16 بت.
 * ==================================================================== */
#define PLAT_ARCH_ID_UNKNOWN     0
#define PLAT_ARCH_ID_X86_64      1
#define PLAT_ARCH_ID_ARM64       2
#define PLAT_ARCH_ID_X86         3
#define PLAT_ARCH_ID_ARM32       4
#define PLAT_ARCH_ID_RISCV32     5
#define PLAT_ARCH_ID_RISCV64     6
#define PLAT_ARCH_ID_PPC32       7
#define PLAT_ARCH_ID_PPC64       8
#define PLAT_ARCH_ID_MIPS32      9
#define PLAT_ARCH_ID_MIPS64      10
#define PLAT_ARCH_ID_S390X       11
#define PLAT_ARCH_ID_LOONGARCH64 12
#define PLAT_ARCH_ID_WASM32      13
#define PLAT_ARCH_ID_WASM64      14
#define PLAT_ARCH_ID_M68K        15
#define PLAT_ARCH_ID_SPARC32     16
#define PLAT_ARCH_ID_SPARC64     17
#define PLAT_ARCH_ID_IA64        18
#define PLAT_ARCH_ID_ALPHA       19
#define PLAT_ARCH_ID_AVR         20
#define PLAT_ARCH_ID_MSP430      21
#define PLAT_ARCH_ID_Z80         22
#define PLAT_ARCH_ID_MCS51       23
#define PLAT_ARCH_ID_STM8        24
#define PLAT_ARCH_ID_MOS6502     25
#define PLAT_ARCH_ID_XTENSA      26
#define PLAT_ARCH_ID_SUPERH      27
#define PLAT_ARCH_ID_X86_16      28
#define PLAT_ARCH_ID_ARM64EC     29
#define PLAT_ARCH_ID_RISCV       30
#define PLAT_ARCH_ID_LOONGARCH32 31
#define PLAT_ARCH_ID_LOONGARCH   32
#define PLAT_ARCH_ID_E2K         33
#define PLAT_ARCH_ID_SW64        34
#define PLAT_ARCH_ID_PARISC32    35
#define PLAT_ARCH_ID_PARISC64    36
#define PLAT_ARCH_ID_NEC_VE      37
#define PLAT_ARCH_ID_S390        38
#define PLAT_ARCH_ID_CUSTOM      99

/* معمارية خاصة يحددها المستخدم من سطر الأوامر (مثل الثلاثية المتوازنة) */
#if defined(PLAT_CUSTOM_ARCH_NAME)
    #define PLAT_ARCH            PLAT_ARCH_ID_CUSTOM
    #define PLAT_ARCH_NAME       PLAT_CUSTOM_ARCH_NAME
    #define PLAT_ARCH_WORD_BITS  0

/* ARM64EC: يجب فحصه قبل x86-64 لأن MSVC يعرّف _M_X64 و _M_AMD64 أيضاً. */
#elif defined(_M_ARM64EC) || defined(__arm64ec__)
    #define PLAT_ARCH            PLAT_ARCH_ID_ARM64EC
    #define PLAT_ARCH_NAME       "ARM64EC"
    #define PLAT_ARCH_WORD_BITS  64

/* E2K (Elbrus) [V]: __e2k__ تعرّفه مترجمات MCST lcc و Clang، و __iset__ يعطي
   إصدار مجموعة التعليمات. المعمارية 64 بت Little-endian. نفحصها قبل x86-64
   احتياطاً: المترجم يوفر دوال x86 الداخلية (intrinsics) فقد تظهر معه رموز x86 */
#elif defined(__e2k__)
    #define PLAT_ARCH            PLAT_ARCH_ID_E2K
    #define PLAT_ARCH_NAME       "E2K (Elbrus)"
    #define PLAT_ARCH_WORD_BITS  64

/* x86-64: GCC و Clang و MSVC */
#elif defined(__x86_64__) || defined(__x86_64) || defined(_M_X64) || defined(_M_AMD64) || \
      defined(__amd64__) || defined(__amd64)
    #define PLAT_ARCH            PLAT_ARCH_ID_X86_64
    #define PLAT_ARCH_NAME       "x86-64"
    #define PLAT_ARCH_WORD_BITS  64

/* ARM64: __aarch64__ (لينكس وأندرويد) و __arm64__ (أبل) و _M_ARM64 (MSVC) */
#elif defined(__aarch64__) || defined(__arm64__) || defined(_M_ARM64)
    #define PLAT_ARCH            PLAT_ARCH_ID_ARM64
    #define PLAT_ARCH_NAME       "ARM64"
    #define PLAT_ARCH_WORD_BITS  64

/* x86 بـ 32 بت */
/* _M_IX86 يعرّفه Watcom أيضاً للـ 16 بت، لذلك نستثني الحالات التي يُعرَّف
   فيها _M_I86 (16 بت فقط) [V] */
#elif defined(__i386__) || defined(__i386) || (defined(_M_IX86) && !defined(_M_I86)) || \
      defined(__X86__) || defined(_X86_) || defined(__386__) || defined(_M_I386)
    #define PLAT_ARCH            PLAT_ARCH_ID_X86
    #define PLAT_ARCH_NAME       "x86 (32-bit)"
    #define PLAT_ARCH_WORD_BITS  32

/* ARM بـ 32 بت (يشمل Thumb) */
#elif defined(__arm__) || defined(_M_ARM) || defined(__thumb__) || \
      defined(__arm) || defined(_M_ARMT) || defined(__TARGET_ARCH_ARM)
    #define PLAT_ARCH            PLAT_ARCH_ID_ARM32
    #define PLAT_ARCH_NAME       "ARM (32-bit)"
    #define PLAT_ARCH_WORD_BITS  32

/* RISC-V: لا نستنتج عرض ISA من ABI؛ نستخدم __riscv_xlen إن توفر. */
#elif defined(__riscv) || defined(__riscv__)
    #if defined(__riscv_xlen) && __riscv_xlen == 64
        #define PLAT_ARCH            PLAT_ARCH_ID_RISCV64
        #define PLAT_ARCH_NAME       "RISC-V 64"
        #define PLAT_ARCH_WORD_BITS  64
    #elif defined(__riscv_xlen) && __riscv_xlen == 32
        #define PLAT_ARCH            PLAT_ARCH_ID_RISCV32
        #define PLAT_ARCH_NAME       "RISC-V 32"
        #define PLAT_ARCH_WORD_BITS  32
    #else
        #define PLAT_ARCH            PLAT_ARCH_ID_RISCV
        #define PLAT_ARCH_NAME       "RISC-V (width unknown)"
        #define PLAT_ARCH_WORD_BITS  0
    #endif

/* PowerPC: نفحص 64 قبل 32 لأن 64 يعرّف رموزاً مشتركة مع 32 */
#elif defined(__powerpc64__) || defined(__ppc64__) || defined(__PPC64__) || \
      defined(_ARCH_PPC64)
    #define PLAT_ARCH            PLAT_ARCH_ID_PPC64
    #define PLAT_ARCH_NAME       "PowerPC 64"
    #define PLAT_ARCH_WORD_BITS  64
#elif defined(__powerpc__) || defined(__powerpc) || defined(__ppc__) || \
      defined(__PPC__) || defined(__POWERPC__) || defined(_ARCH_PPC) || defined(_M_PPC)
    #define PLAT_ARCH            PLAT_ARCH_ID_PPC32
    #define PLAT_ARCH_NAME       "PowerPC 32"
    #define PLAT_ARCH_WORD_BITS  32

/* MIPS */
/* __mips تحمل قيمتها مستوى ISA [V]، والقيمة 64 تعني MIPS64 [M]. نبقي
   __mips64 احتياطاً، ولا يعني أي منهما أن المؤشر 64 بت (انظر ABI n32) */
#elif defined(__mips64) || defined(__mips64__) || (defined(__mips) && __mips == 64)
    #define PLAT_ARCH            PLAT_ARCH_ID_MIPS64
    #define PLAT_ARCH_NAME       "MIPS 64"
    #define PLAT_ARCH_WORD_BITS  64
#elif defined(__mips__) || defined(__mips)
    #define PLAT_ARCH            PLAT_ARCH_ID_MIPS32
    #define PLAT_ARCH_NAME       "MIPS 32"
    #define PLAT_ARCH_WORD_BITS  32

/* IBM Z [V]: __s390x__ هو z/Architecture بـ 64 بت، و __s390__ وحده هو
   System/390 بعنونة 31 بت */
#elif defined(__s390x__)
    #define PLAT_ARCH            PLAT_ARCH_ID_S390X
    #define PLAT_ARCH_NAME       "s390x"
    #define PLAT_ARCH_WORD_BITS  64
#elif defined(__s390__)
    #define PLAT_ARCH            PLAT_ARCH_ID_S390
    #define PLAT_ARCH_NAME       "s390 (31-bit)"
    #define PLAT_ARCH_WORD_BITS  32

/* LoongArch: __loongarch__ هو التعريف العام، و __loongarch_grlen يحدد العرض.
   __loongarch64 اسم قديم مكافئ لـ __loongarch_grlen == 64. */
#elif defined(__loongarch__) || defined(__loongarch64)
    #if (defined(__loongarch_grlen) && __loongarch_grlen == 64) || \
        defined(__loongarch64)
        #define PLAT_ARCH            PLAT_ARCH_ID_LOONGARCH64
        #define PLAT_ARCH_NAME       "LoongArch64"
        #define PLAT_ARCH_WORD_BITS  64
    #elif defined(__loongarch_grlen) && __loongarch_grlen == 32
        #define PLAT_ARCH            PLAT_ARCH_ID_LOONGARCH32
        #define PLAT_ARCH_NAME       "LoongArch32"
        #define PLAT_ARCH_WORD_BITS  32
    #else
        #define PLAT_ARCH            PLAT_ARCH_ID_LOONGARCH
        #define PLAT_ARCH_NAME       "LoongArch (width unknown)"
        #define PLAT_ARCH_WORD_BITS  0
    #endif

/* WebAssembly */
#elif defined(__wasm64__) || defined(__wasm64)
    #define PLAT_ARCH            PLAT_ARCH_ID_WASM64
    #define PLAT_ARCH_NAME       "WebAssembly 64"
    #define PLAT_ARCH_WORD_BITS  64
#elif defined(__wasm__)
    #define PLAT_ARCH            PLAT_ARCH_ID_WASM32
    #define PLAT_ARCH_NAME       "WebAssembly 32"
    #define PLAT_ARCH_WORD_BITS  32

/* Motorola 68000 */
#elif defined(__m68k__) || defined(__mc68000__) || defined(__MC68K__)
    #define PLAT_ARCH            PLAT_ARCH_ID_M68K
    #define PLAT_ARCH_NAME       "Motorola 68k"
    #define PLAT_ARCH_WORD_BITS  32

/* SPARC: لا نفحص __arch64__ وحده حتى لا نلتقط معمارية أخرى بلا SPARC. */
#elif defined(__sparc64__) || \
      ((defined(__sparc__) || defined(__sparc)) && \
       (defined(__arch64__) || defined(__sparcv9) || defined(__sparcv9__)))
    #define PLAT_ARCH            PLAT_ARCH_ID_SPARC64
    #define PLAT_ARCH_NAME       "SPARC 64"
    #define PLAT_ARCH_WORD_BITS  64
#elif defined(__sparc__) || defined(__sparc)
    #define PLAT_ARCH            PLAT_ARCH_ID_SPARC32
    #define PLAT_ARCH_NAME       "SPARC 32"
    #define PLAT_ARCH_WORD_BITS  32

/* Itanium */
#elif defined(__ia64__) || defined(__ia64) || defined(_M_IA64) || \
      defined(_IA64) || defined(__IA64__) || defined(__itanium__)
    #define PLAT_ARCH            PLAT_ARCH_ID_IA64
    #define PLAT_ARCH_NAME       "IA-64"
    #define PLAT_ARCH_WORD_BITS  64

/* DEC Alpha */
#elif defined(__alpha__) || defined(__alpha) || defined(_M_ALPHA)
    #define PLAT_ARCH            PLAT_ARCH_ID_ALPHA
    #define PLAT_ARCH_NAME       "Alpha"
    #define PLAT_ARCH_WORD_BITS  64

/* SW64 (Sunway) [V]: __sw_64__ يعرّفه GCC، والترتيب Little-endian.
   مصدر واحد فقط (ناتج gcc -dM في طلب دمج لمشروع Bazel) */
#elif defined(__sw_64__)
    #define PLAT_ARCH            PLAT_ARCH_ID_SW64
    #define PLAT_ARCH_NAME       "SW64 (Sunway)"
    #define PLAT_ARCH_WORD_BITS  64

/* PA-RISC [V]: GCC يعرّف __hppa و __hppa__ ، والنسخة 64 بت تعرّف __LP64__
   (و _PA_RISC2_0 للنسخة 2.0 بنوعيها 32 و64، فلا نعتمدها للتفريق).
   المعمارية Big-endian */
#elif defined(__hppa__) || defined(__hppa) || defined(__HPPA__)
    #if defined(__LP64__) || defined(_LP64)
        #define PLAT_ARCH            PLAT_ARCH_ID_PARISC64
        #define PLAT_ARCH_NAME       "PA-RISC 64"
        #define PLAT_ARCH_WORD_BITS  64
    #else
        #define PLAT_ARCH            PLAT_ARCH_ID_PARISC32
        #define PLAT_ARCH_NAME       "PA-RISC 32"
        #define PLAT_ARCH_WORD_BITS  32
    #endif

/* NEC SX-Aurora (Vector Engine) [V]: __ve__ يعرّفه مترجم NEC و Clang. 64 بت.
   الترتيب Little-endian [M] */
#elif defined(__ve__)
    #define PLAT_ARCH            PLAT_ARCH_ID_NEC_VE
    #define PLAT_ARCH_NAME       "NEC VE"
    #define PLAT_ARCH_WORD_BITS  64

/* Xtensa (مثل ESP32 و ESP8266): 32 بت */
#elif defined(__XTENSA__)
    #define PLAT_ARCH            PLAT_ARCH_ID_XTENSA
    #define PLAT_ARCH_NAME       "Xtensa"
    #define PLAT_ARCH_WORD_BITS  32

/* SuperH (مثل Dreamcast): 32 بت */
#elif defined(__sh__) || defined(__SH4__) || defined(__sh)
    #define PLAT_ARCH            PLAT_ARCH_ID_SUPERH
    #define PLAT_ARCH_NAME       "SuperH"
    #define PLAT_ARCH_WORD_BITS  32

/* ---- معماريات Tier0 و Tier1 (المتحكمات والأجهزة الصغيرة) ---- */

/* x86 بـ 16 بت (8086 و 80286) */
#elif defined(__I86__) || defined(_M_I86) || defined(__TURBOC__)
    #define PLAT_ARCH            PLAT_ARCH_ID_X86_16
    #define PLAT_ARCH_NAME       "x86 (16-bit)"
    #define PLAT_ARCH_WORD_BITS  16

/* AVR (أردوينو وغيره): 8 بت */
#elif defined(__AVR__) || defined(__ICCAVR__)
    #define PLAT_ARCH            PLAT_ARCH_ID_AVR
    #define PLAT_ARCH_NAME       "AVR"
    #define PLAT_ARCH_WORD_BITS  8

/* MSP430: 16 بت */
#elif defined(__MSP430__) || defined(__ICC430__)
    #define PLAT_ARCH            PLAT_ARCH_ID_MSP430
    #define PLAT_ARCH_NAME       "MSP430"
    #define PLAT_ARCH_WORD_BITS  16

/* Z80 وأقاربه: 8 بت (SDCC و z88dk) */
#elif defined(__SDCC_z80) || defined(__SDCC_z180) || defined(__SDCC_gbz80) || \
      defined(__Z80)
    #define PLAT_ARCH            PLAT_ARCH_ID_Z80
    #define PLAT_ARCH_NAME       "Z80"
    #define PLAT_ARCH_WORD_BITS  8

/* 8051: 8 بت (SDCC و Keil C51) */
#elif defined(__SDCC_mcs51) || defined(__C51__)
    #define PLAT_ARCH            PLAT_ARCH_ID_MCS51
    #define PLAT_ARCH_NAME       "8051"
    #define PLAT_ARCH_WORD_BITS  8

/* STM8: 8 بت */
#elif defined(__SDCC_stm8)
    #define PLAT_ARCH            PLAT_ARCH_ID_STM8
    #define PLAT_ARCH_NAME       "STM8"
    #define PLAT_ARCH_WORD_BITS  8

/* 6502 عبر cc65: 8 بت */
#elif defined(__CC65__)
    #define PLAT_ARCH            PLAT_ARCH_ID_MOS6502
    #define PLAT_ARCH_NAME       "6502"
    #define PLAT_ARCH_WORD_BITS  8

/* معمارية لم ندعمها بعد */
#else
    #define PLAT_ARCH            PLAT_ARCH_ID_UNKNOWN
    #define PLAT_ARCH_NAME       "Unknown"
    #define PLAT_ARCH_WORD_BITS  0
#endif

/* ====================================================================
 * الجزء 5: حجم المؤشر
 * نجرّب الطرق من الأدق إلى الأقل دقة. لا نكتب ثابتاً بـ 64 بت في #if
 * إلا بعد التأكد من أن المترجم يدعم C99، لأن مترجمات C89 قد ترفضه.
 * ==================================================================== */

/* 1) إن فرضه المستخدم من سطر الأوامر فلا نغيّره */
#if defined(PLAT_POINTER_BITS)
    /* لا شيء: القيمة معطاة */

/* 2) GCC و Clang وبعض المترجمات الأخرى يعرّفون حجم المؤشر بوحدات char. */
#elif defined(__SIZEOF_POINTER__)
    #define PLAT_POINTER_BITS (__SIZEOF_POINTER__ * CHAR_BIT)

/* 3) MSVC: _WIN64 معرّف على Windows 64-bit، و _WIN32 على 32-bit. */
#elif defined(_WIN64)
    #define PLAT_POINTER_BITS 64
#elif defined(_WIN32)
    #define PLAT_POINTER_BITS 32

/* 4) ABI معرّف صراحةً بأنه ILP32 أو LP64. */
#elif defined(__ILP32__) || defined(_ILP32)
    #define PLAT_POINTER_BITS 32
#elif defined(__LP64__) || defined(_LP64)
    #define PLAT_POINTER_BITS 64

/* 5) UINTPTR_MAX: نستنتج الأحجام التقليدية فقط عندما تكون القيمة دقيقة. */
#elif PLAT_HAS_STDINT && defined(UINTPTR_MAX) && CHAR_BIT == 8
    #if UINTPTR_MAX == 0xFFu
        #define PLAT_POINTER_BITS 8
    #elif UINTPTR_MAX == 0xFFFFu
        #define PLAT_POINTER_BITS 16
    #elif UINTPTR_MAX == 0xFFFFFFFFu
        #define PLAT_POINTER_BITS 32
    #else
        #define PLAT_POINTER_BITS 0
    #endif

/* 6) لا نستنتج حجم المؤشر من ISA؛ بعض ABIs تستعمل مؤشرات أصغر من السجلات. */
#else
    #define PLAT_POINTER_BITS 0
#endif

/* ====================================================================
 * الجزء 6: عرض الكلمة الطبيعي
 * لا نستنتج عرض الكلمة من حجم المؤشر؛ قد يختلفان في ABI واحد.
 * إذا لم نعرف المعمارية نعيد صفراً (Unknown) بدلاً من التخمين.
 * ==================================================================== */
#if defined(PLAT_WORD_BITS)
    /* فرضه المستخدم (مثل 12 بت لمعمارية لا نعرفها) */
#elif defined(PLAT_CUSTOM_ARCH_NAME)
    /* معمارية خاصة (مثل الثلاثية): لا معنى لعرض كلمة ثنائي هنا،
       ولا نأخذه من حجم مؤشر الجهاز المضيف */
    #define PLAT_WORD_BITS 0
#elif PLAT_ARCH_WORD_BITS > 0
    #define PLAT_WORD_BITS PLAT_ARCH_WORD_BITS
#else
    #define PLAT_WORD_BITS 0
#endif


/* ====================================================================
 * الجزء 7: نموذج البيانات (Data Model)
 * نستعمل ثوابت UL بحد أقصى 32 بت فقط، فهي آمنة في C89
 *   LP64  : long والمؤشر 64 بت        (لينكس، macOS، أندرويد، iOS)
 *   LLP64 : long 32 بت والمؤشر 64     (ويندوز 64 بت، وأجهزة Xbox)
 *   ILP64 : int أيضاً 64 بت           (نادر)
 *   ILP32 : int و long والمؤشر 32 بت
 *   LP32  : int 16 بت و long والمؤشر 32 بت
 *   IP16  : int والمؤشر 16 بت و long 32 بت (الأجهزة الصغيرة)
 * ==================================================================== */
#if PLAT_POINTER_BITS == 64
    /* ILP64 نعرفه بدقة من أحجام الأنواع التي يوفرها المترجم، إن توفرت. */
    #if defined(__SIZEOF_INT__) && defined(__SIZEOF_LONG__) && \
        __SIZEOF_INT__ == 8 && __SIZEOF_LONG__ == 8 && CHAR_BIT == 8
        #define PLAT_DATA_MODEL "ILP64"
    /* LLP64: int و long كلاهما 32 بت، مع مؤشر 64 بت. */
    #elif UINT_MAX == 0xFFFFFFFFUL && ULONG_MAX == 0xFFFFFFFFUL
        #define PLAT_DATA_MODEL "LLP64"
    /* LP64: لا نعتمده إلا مع علامة ABI صريحة أو أحجام مترجم مؤكدة. */
    #elif UINT_MAX == 0xFFFFFFFFUL && \
          ((defined(__LP64__) || defined(_LP64)) || \
           (defined(__SIZEOF_LONG__) && __SIZEOF_LONG__ == 8 && CHAR_BIT == 8))
        #define PLAT_DATA_MODEL "LP64"
    #else
        #define PLAT_DATA_MODEL "Unknown"
    #endif
#elif PLAT_POINTER_BITS == 32
    #if UINT_MAX == 0xFFFFFFFFUL && ULONG_MAX == 0xFFFFFFFFUL
        #define PLAT_DATA_MODEL "ILP32"
    #elif UINT_MAX == 0xFFFFU && ULONG_MAX == 0xFFFFFFFFUL
        #define PLAT_DATA_MODEL "LP32"
    #else
        #define PLAT_DATA_MODEL "Unknown"
    #endif
#elif PLAT_POINTER_BITS == 16
    #if UINT_MAX == 0xFFFFU && ULONG_MAX == 0xFFFFFFFFUL
        #define PLAT_DATA_MODEL "IP16"
    #else
        #define PLAT_DATA_MODEL "Unknown"
    #endif
/* مؤشرات 128 بت (مثل CHERI/Morello في الوضع purecap) [M]: long يبقى 64 بت.
   "L64P128" وسم محلي لهذا المشروع وليس اسماً قياسياً. */
#elif PLAT_POINTER_BITS == 128
    #if defined(__SIZEOF_LONG__) && __SIZEOF_LONG__ == 8 && CHAR_BIT == 8
        #define PLAT_DATA_MODEL "L64P128"
    #else
        #define PLAT_DATA_MODEL "Unknown"
    #endif
#else
    #define PLAT_DATA_MODEL "Unknown"
#endif

/* ====================================================================
 * الجزء 8: ترتيب البايتات (Endianness)
 * إن لم نستطع معرفته عند الترجمة فلن نعرّف PLAT_ENDIAN_NAME أبداً،
 * وسيقيسه main.c عند التشغيل كحل بديل.
 * ==================================================================== */

/* GCC و Clang الحديثان */
#if defined(__BYTE_ORDER__) && defined(__ORDER_LITTLE_ENDIAN__) && \
    defined(__ORDER_BIG_ENDIAN__)
    #if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
        #define PLAT_ENDIAN_NAME "Little"
    #elif __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
        #define PLAT_ENDIAN_NAME "Big"
    #elif defined(__ORDER_PDP_ENDIAN__) && __BYTE_ORDER__ == __ORDER_PDP_ENDIAN__
        #define PLAT_ENDIAN_NAME "PDP (mixed)"
    #endif

/* بعض المترجمات القديمة توفر __BYTE_ORDER مع ثوابت endian التقليدية. */
#elif defined(__BYTE_ORDER) && defined(__LITTLE_ENDIAN) && defined(__BIG_ENDIAN)
    #if __BYTE_ORDER == __LITTLE_ENDIAN
        #define PLAT_ENDIAN_NAME "Little"
    #elif __BYTE_ORDER == __BIG_ENDIAN
        #define PLAT_ENDIAN_NAME "Big"
    #elif defined(__PDP_ENDIAN) && __BYTE_ORDER == __PDP_ENDIAN
        #define PLAT_ENDIAN_NAME "PDP (mixed)"
    #endif

/* رموز صريحة خاصة بالهدف، وليست مجرد ثوابت endian عامة. */
#elif defined(__ARMEL__) || defined(__AARCH64EL__) || \
      defined(__MIPSEL__) || defined(__MIPSEL) || defined(_MIPSEL) || \
      defined(__THUMBEL__)
    #define PLAT_ENDIAN_NAME "Little"
#elif defined(__ARMEB__) || defined(__AARCH64EB__) || \
      defined(__MIPSEB__) || defined(__MIPSEB) || defined(_MIPSEB) || \
      defined(__THUMBEB__)
    #define PLAT_ENDIAN_NAME "Big"

/* معماريات ذات ترتيب واحد موثوق في الأهداف الشائعة لهذه المترجمات.
   لا نفترض ترتيب Alpha أو SPARC أو PowerPC أو MIPS أو ARM أو RISC-V. */
#elif PLAT_ARCH == PLAT_ARCH_ID_X86_64 || PLAT_ARCH == PLAT_ARCH_ID_X86 || \
      PLAT_ARCH == PLAT_ARCH_ID_X86_16 || PLAT_ARCH == PLAT_ARCH_ID_ARM64EC || \
      PLAT_ARCH == PLAT_ARCH_ID_AVR || PLAT_ARCH == PLAT_ARCH_ID_MSP430 || \
      PLAT_ARCH == PLAT_ARCH_ID_Z80 || PLAT_ARCH == PLAT_ARCH_ID_MOS6502 || \
      PLAT_ARCH == PLAT_ARCH_ID_WASM32 || PLAT_ARCH == PLAT_ARCH_ID_WASM64 || \
      PLAT_ARCH == PLAT_ARCH_ID_E2K || PLAT_ARCH == PLAT_ARCH_ID_SW64 || \
      PLAT_ARCH == PLAT_ARCH_ID_NEC_VE
    #define PLAT_ENDIAN_NAME "Little"
#elif PLAT_ARCH == PLAT_ARCH_ID_S390X || PLAT_ARCH == PLAT_ARCH_ID_M68K || \
      PLAT_ARCH == PLAT_ARCH_ID_PARISC32 || PLAT_ARCH == PLAT_ARCH_ID_PARISC64 || \
      PLAT_ARCH == PLAT_ARCH_ID_S390
    #define PLAT_ENDIAN_NAME "Big"

/* Windows targets المدعومة من MSVC وMinGW هي Little-endian. */
#elif defined(_WIN32)
    #define PLAT_ENDIAN_NAME "Little"
#endif
/* إذا لم تتوفر معلومة موثوقة، يقيس main.c الترتيب وقت التشغيل. */

/* ====================================================================
 * الجزء 9: الإصدار الأدنى المستهدف (اختياري ومحدود)
 * هذا ليس إصدار النظام الذي يعمل عليه البرنامج الآن، بل أدنى إصدار
 * اختاره المبرمج عند الترجمة. الإصدار الفعلي يُسأل عنه وقت التشغيل
 * (كما يفعل main.c). القيمة 0 تعني "غير معروف".
 *   Android : مستوى API مثل 30
 *   macOS   : __MAC_OS_X_VERSION_MIN_REQUIRED
 *   iOS     : __IPHONE_OS_VERSION_MIN_REQUIRED
 *   tvOS    : __TV_OS_VERSION_MIN_REQUIRED
 *   watchOS : __WATCH_OS_VERSION_MIN_REQUIRED
 *   visionOS: __VISION_OS_VERSION_MIN_REQUIRED
 *   Catalyst: يستخدم حد iOS الأدنى عند اكتشاف Mac Catalyst
 *   Windows : _WIN32_WINNT مثل 0x0A00 (ويندوز 10). يُعرَّف عادةً
 *             بخيار -D، وقد يكون 0 إن لم يحدده البناء.
 * ==================================================================== */
#if PLAT_OS == PLAT_ID_ANDROID && defined(__ANDROID_API__)
    #define PLAT_TARGET_API __ANDROID_API__
#elif PLAT_IS_MACCATALYST && defined(__IPHONE_OS_VERSION_MIN_REQUIRED)
    #define PLAT_TARGET_API __IPHONE_OS_VERSION_MIN_REQUIRED
#elif PLAT_OS == PLAT_ID_MACOS && defined(__MAC_OS_X_VERSION_MIN_REQUIRED)
    #define PLAT_TARGET_API __MAC_OS_X_VERSION_MIN_REQUIRED
#elif PLAT_OS == PLAT_ID_IOS && defined(__IPHONE_OS_VERSION_MIN_REQUIRED)
    #define PLAT_TARGET_API __IPHONE_OS_VERSION_MIN_REQUIRED
#elif PLAT_OS == PLAT_ID_TVOS && defined(__TV_OS_VERSION_MIN_REQUIRED)
    #define PLAT_TARGET_API __TV_OS_VERSION_MIN_REQUIRED
#elif PLAT_OS == PLAT_ID_WATCHOS && defined(__WATCH_OS_VERSION_MIN_REQUIRED)
    #define PLAT_TARGET_API __WATCH_OS_VERSION_MIN_REQUIRED
#elif PLAT_OS == PLAT_ID_VISIONOS && defined(__VISION_OS_VERSION_MIN_REQUIRED)
    #define PLAT_TARGET_API __VISION_OS_VERSION_MIN_REQUIRED
#elif PLAT_OS == PLAT_ID_WINDOWS && defined(_WIN32_WINNT)
    #define PLAT_TARGET_API _WIN32_WINNT
#else
    #define PLAT_TARGET_API 0
#endif


/* ====================================================================
 * الجزء 10: الطبقات (Tiers)
 * مبنية على عرض الكلمة الطبيعي PLAT_WORD_BITS:
 *   Tier0 : حتى 8 بت       Tier1 : فوق 8 وحتى 16 بت (يشمل 12 بت)
 *   Tier2 : فوق 16 وحتى 32 Tier3 : فوق 32 وحتى 64
 *   Tier4 : فوق 64 بت      Custom: معمارية خاصة (مثل الثلاثية)
 * تذكير: الطبقة تقدير أولي، والذاكرة المتاحة عامل لا يعرفه المعالج.
 * ==================================================================== */
#define PLAT_TIER_0        0
#define PLAT_TIER_1        1
#define PLAT_TIER_2        2
#define PLAT_TIER_3        3
#define PLAT_TIER_4        4
#define PLAT_TIER_UNKNOWN  98
#define PLAT_TIER_CUSTOM   99

#if defined(PLAT_CUSTOM_ARCH_NAME)
    #define PLAT_TIER      PLAT_TIER_CUSTOM
    #define PLAT_TIER_NAME "TierCustom"
#elif PLAT_WORD_BITS <= 0
    #define PLAT_TIER      PLAT_TIER_UNKNOWN
    #define PLAT_TIER_NAME "TierUnknown"
#elif PLAT_WORD_BITS <= 8
    #define PLAT_TIER      PLAT_TIER_0
    #define PLAT_TIER_NAME "Tier0"
#elif PLAT_WORD_BITS <= 16
    #define PLAT_TIER      PLAT_TIER_1
    #define PLAT_TIER_NAME "Tier1"
#elif PLAT_WORD_BITS <= 32
    #define PLAT_TIER      PLAT_TIER_2
    #define PLAT_TIER_NAME "Tier2"
#elif PLAT_WORD_BITS <= 64
    #define PLAT_TIER      PLAT_TIER_3
    #define PLAT_TIER_NAME "Tier3"
#else
    #define PLAT_TIER      PLAT_TIER_4
    #define PLAT_TIER_NAME "Tier4"
#endif


/* ====================================================================
 * الجزء 11: رموز مساعدة لتسهيل الشروط في بقية الكود
 * ==================================================================== */

/* أجهزة الألعاب: لا تفترض فيها وجود ملفات عادية أو uname */
#if PLAT_OS == PLAT_ID_XBOX || PLAT_OS == PLAT_ID_PLAYSTATION || \
    PLAT_OS == PLAT_ID_NINTENDO_SWITCH || PLAT_OS == PLAT_ID_NINTENDO_LEGACY
    #define PLAT_IS_CONSOLE 1
#else
    #define PLAT_IS_CONSOLE 0
#endif

/* الهواتف والأجهزة اللوحية */
#if PLAT_OS == PLAT_ID_ANDROID || PLAT_OS == PLAT_ID_IOS || PLAT_OS == PLAT_ID_OHOS
    #define PLAT_IS_MOBILE 1
#else
    #define PLAT_IS_MOBILE 0
#endif

/* أنظمة نعرف أنها توفر واجهات uname/sysconf المستعملة في main.c عادةً.
   هذا تصنيف عملي لهذه الواجهات وليس شهادة امتثال POSIX كاملة. */
#if PLAT_OS == PLAT_ID_LINUX    || PLAT_OS == PLAT_ID_ANDROID   || \
    PLAT_OS == PLAT_ID_MACOS    || PLAT_OS == PLAT_ID_IOS       || \
    PLAT_OS == PLAT_ID_TVOS     || PLAT_OS == PLAT_ID_WATCHOS   || \
    PLAT_OS == PLAT_ID_VISIONOS || PLAT_OS == PLAT_ID_FREEBSD   || \
    PLAT_OS == PLAT_ID_OPENBSD  || PLAT_OS == PLAT_ID_NETBSD    || \
    PLAT_OS == PLAT_ID_DRAGONFLY|| PLAT_OS == PLAT_ID_SOLARIS   || \
    PLAT_OS == PLAT_ID_AIX      || PLAT_OS == PLAT_ID_HAIKU     || \
    PLAT_OS == PLAT_ID_QNX      || PLAT_OS == PLAT_ID_CYGWIN    || \
    PLAT_OS == PLAT_ID_OHOS     || PLAT_OS == PLAT_ID_HPUX      || \
    PLAT_OS == PLAT_ID_ZOS      || PLAT_OS == PLAT_ID_IRIX      || \
    PLAT_OS == PLAT_ID_TRU64    || PLAT_OS == PLAT_ID_HURD
    #define PLAT_IS_POSIX 1
#else
    #define PLAT_IS_POSIX 0
#endif

/* أنظمة أبل (كلها تدعم sysctlbyname("kern.osproductversion")) */
#if PLAT_OS == PLAT_ID_MACOS    || PLAT_OS == PLAT_ID_IOS     || \
    PLAT_OS == PLAT_ID_TVOS     || PLAT_OS == PLAT_ID_WATCHOS || \
    PLAT_OS == PLAT_ID_VISIONOS
    #define PLAT_IS_APPLE 1
#else
    #define PLAT_IS_APPLE 0
#endif

/* هل نتوقع وجود fopen/fclose وملفات عادية؟
   على WASI/Emscripten قد تعتمد إمكانية الوصول إلى الملفات على إعدادات
   بيئة التشغيل أو المجلدات المصرح بها. يمكن فرض 0 أو 1 من سطر الأوامر. */
#if defined(PLAT_HAS_FILE_IO)
    /* القيمة معطاة من المستخدم */
#elif PLAT_IS_POSIX || PLAT_OS == PLAT_ID_WINDOWS || PLAT_OS == PLAT_ID_MSDOS || \
      PLAT_OS == PLAT_ID_EMSCRIPTEN || PLAT_OS == PLAT_ID_WASI
    #define PLAT_HAS_FILE_IO 1
#else
    #define PLAT_HAS_FILE_IO 0
#endif


/* ====================================================================
 * الجزء 12: ما أضافه الإصدار 4
 * ==================================================================== */

/* arm64e (أبل): ARM64 مع مصادقة المؤشرات [M]: __arm64e__ */
#if defined(__arm64e__)
    #define PLAT_IS_ARM64E 1
#else
    #define PLAT_IS_ARM64E 0
#endif

/* 64 بت حقيقي: المؤشر والكلمة كلاهما 64. (x32 و ILP32 على معالج 64 بت
   لا يُعدّان 64 بت هنا لأن مؤشرهما 32، وكذلك مؤشرات CHERI ذات 128 بت) */
#if PLAT_POINTER_BITS == 64 && PLAT_WORD_BITS == 64
    #define PLAT_IS_64BIT 1
#else
    #define PLAT_IS_64BIT 0
#endif

/* فحص وقت الترجمة صالح لـ C89: يفشل الترجمة إذا كان الشرط خاطئاً، لأن حجم
   المصفوفة يصبح سالباً. الاسم يظهر في رسالة الخطأ فيدل على الفحص الفاشل. */
#define PLAT_STATIC_ASSERT(name, condition) \
    typedef char plat_static_assert_##name[(condition) ? 1 : -1]

/* ---- وسم المعمارية (أسماء قريبة من أسماء أدوات البناء الشائعة) ---- */
#if PLAT_ARCH == PLAT_ARCH_ID_X86_64
    #define PLAT_ARCH_TAG "x86_64"
#elif PLAT_ARCH == PLAT_ARCH_ID_ARM64
    #define PLAT_ARCH_TAG "aarch64"
#elif PLAT_ARCH == PLAT_ARCH_ID_ARM64EC
    #define PLAT_ARCH_TAG "arm64ec"
#elif PLAT_ARCH == PLAT_ARCH_ID_X86
    #define PLAT_ARCH_TAG "i386"
#elif PLAT_ARCH == PLAT_ARCH_ID_ARM32
    #define PLAT_ARCH_TAG "arm"
#elif PLAT_ARCH == PLAT_ARCH_ID_RISCV32
    #define PLAT_ARCH_TAG "riscv32"
#elif PLAT_ARCH == PLAT_ARCH_ID_RISCV64
    #define PLAT_ARCH_TAG "riscv64"
#elif PLAT_ARCH == PLAT_ARCH_ID_PPC32
    #define PLAT_ARCH_TAG "powerpc"
#elif PLAT_ARCH == PLAT_ARCH_ID_PPC64
    #define PLAT_ARCH_TAG "powerpc64"
#elif PLAT_ARCH == PLAT_ARCH_ID_MIPS32
    #define PLAT_ARCH_TAG "mips"
#elif PLAT_ARCH == PLAT_ARCH_ID_MIPS64
    #define PLAT_ARCH_TAG "mips64"
#elif PLAT_ARCH == PLAT_ARCH_ID_S390X
    #define PLAT_ARCH_TAG "s390x"
#elif PLAT_ARCH == PLAT_ARCH_ID_S390
    #define PLAT_ARCH_TAG "s390"
#elif PLAT_ARCH == PLAT_ARCH_ID_LOONGARCH64
    #define PLAT_ARCH_TAG "loongarch64"
#elif PLAT_ARCH == PLAT_ARCH_ID_WASM32
    #define PLAT_ARCH_TAG "wasm32"
#elif PLAT_ARCH == PLAT_ARCH_ID_WASM64
    #define PLAT_ARCH_TAG "wasm64"
#elif PLAT_ARCH == PLAT_ARCH_ID_M68K
    #define PLAT_ARCH_TAG "m68k"
#elif PLAT_ARCH == PLAT_ARCH_ID_SPARC32
    #define PLAT_ARCH_TAG "sparc"
#elif PLAT_ARCH == PLAT_ARCH_ID_SPARC64
    #define PLAT_ARCH_TAG "sparc64"
#elif PLAT_ARCH == PLAT_ARCH_ID_IA64
    #define PLAT_ARCH_TAG "ia64"
#elif PLAT_ARCH == PLAT_ARCH_ID_ALPHA
    #define PLAT_ARCH_TAG "alpha"
#elif PLAT_ARCH == PLAT_ARCH_ID_AVR
    #define PLAT_ARCH_TAG "avr"
#elif PLAT_ARCH == PLAT_ARCH_ID_MSP430
    #define PLAT_ARCH_TAG "msp430"
#elif PLAT_ARCH == PLAT_ARCH_ID_Z80
    #define PLAT_ARCH_TAG "z80"
#elif PLAT_ARCH == PLAT_ARCH_ID_MCS51
    #define PLAT_ARCH_TAG "mcs51"
#elif PLAT_ARCH == PLAT_ARCH_ID_STM8
    #define PLAT_ARCH_TAG "stm8"
#elif PLAT_ARCH == PLAT_ARCH_ID_MOS6502
    #define PLAT_ARCH_TAG "mos6502"
#elif PLAT_ARCH == PLAT_ARCH_ID_XTENSA
    #define PLAT_ARCH_TAG "xtensa"
#elif PLAT_ARCH == PLAT_ARCH_ID_SUPERH
    #define PLAT_ARCH_TAG "sh"
#elif PLAT_ARCH == PLAT_ARCH_ID_X86_16
    #define PLAT_ARCH_TAG "i86"
#elif PLAT_ARCH == PLAT_ARCH_ID_E2K
    #define PLAT_ARCH_TAG "e2k"
#elif PLAT_ARCH == PLAT_ARCH_ID_SW64
    #define PLAT_ARCH_TAG "sw_64"
#elif PLAT_ARCH == PLAT_ARCH_ID_PARISC32
    #define PLAT_ARCH_TAG "hppa"
#elif PLAT_ARCH == PLAT_ARCH_ID_PARISC64
    #define PLAT_ARCH_TAG "hppa64"
#elif PLAT_ARCH == PLAT_ARCH_ID_NEC_VE
    #define PLAT_ARCH_TAG "ve"
#elif PLAT_ARCH == PLAT_ARCH_ID_CUSTOM
    #define PLAT_ARCH_TAG "custom"
#else
    #define PLAT_ARCH_TAG "unknown"
#endif

/* ---- وسم النظام ---- */
#if PLAT_OS == PLAT_ID_WINDOWS
    #define PLAT_OS_TAG "windows"
#elif PLAT_OS == PLAT_ID_LINUX
    #define PLAT_OS_TAG "linux"
#elif PLAT_OS == PLAT_ID_ANDROID
    #define PLAT_OS_TAG "android"
#elif PLAT_OS == PLAT_ID_MACOS
    #define PLAT_OS_TAG "macos"
#elif PLAT_OS == PLAT_ID_IOS
    #define PLAT_OS_TAG "ios"
#elif PLAT_OS == PLAT_ID_TVOS
    #define PLAT_OS_TAG "tvos"
#elif PLAT_OS == PLAT_ID_WATCHOS
    #define PLAT_OS_TAG "watchos"
#elif PLAT_OS == PLAT_ID_VISIONOS
    #define PLAT_OS_TAG "visionos"
#elif PLAT_OS == PLAT_ID_FREEBSD
    #define PLAT_OS_TAG "freebsd"
#elif PLAT_OS == PLAT_ID_OPENBSD
    #define PLAT_OS_TAG "openbsd"
#elif PLAT_OS == PLAT_ID_NETBSD
    #define PLAT_OS_TAG "netbsd"
#elif PLAT_OS == PLAT_ID_DRAGONFLY
    #define PLAT_OS_TAG "dragonfly"
#elif PLAT_OS == PLAT_ID_SOLARIS
    #define PLAT_OS_TAG "solaris"
#elif PLAT_OS == PLAT_ID_AIX
    #define PLAT_OS_TAG "aix"
#elif PLAT_OS == PLAT_ID_HAIKU
    #define PLAT_OS_TAG "haiku"
#elif PLAT_OS == PLAT_ID_QNX
    #define PLAT_OS_TAG "qnx"
#elif PLAT_OS == PLAT_ID_FUCHSIA
    #define PLAT_OS_TAG "fuchsia"
#elif PLAT_OS == PLAT_ID_CYGWIN
    #define PLAT_OS_TAG "cygwin"
#elif PLAT_OS == PLAT_ID_EMSCRIPTEN
    #define PLAT_OS_TAG "emscripten"
#elif PLAT_OS == PLAT_ID_WASI
    #define PLAT_OS_TAG "wasi"
#elif PLAT_OS == PLAT_ID_BAREMETAL
    #define PLAT_OS_TAG "none"
#elif PLAT_OS == PLAT_ID_MSDOS
    #define PLAT_OS_TAG "msdos"
#elif PLAT_OS == PLAT_ID_OHOS
    #define PLAT_OS_TAG "ohos"
#elif PLAT_OS == PLAT_ID_HPUX
    #define PLAT_OS_TAG "hpux"
#elif PLAT_OS == PLAT_ID_ZOS
    #define PLAT_OS_TAG "zos"
#elif PLAT_OS == PLAT_ID_IBMI
    #define PLAT_OS_TAG "os400"
#elif PLAT_OS == PLAT_ID_IRIX
    #define PLAT_OS_TAG "irix"
#elif PLAT_OS == PLAT_ID_TRU64
    #define PLAT_OS_TAG "osf1"
#elif PLAT_OS == PLAT_ID_OPENVMS
    #define PLAT_OS_TAG "vms"
#elif PLAT_OS == PLAT_ID_REDOX
    #define PLAT_OS_TAG "redox"
#elif PLAT_OS == PLAT_ID_SERENITY
    #define PLAT_OS_TAG "serenity"
#elif PLAT_OS == PLAT_ID_HURD
    #define PLAT_OS_TAG "hurd"
#elif PLAT_OS == PLAT_ID_INTEGRITY
    #define PLAT_OS_TAG "integrity"
#elif PLAT_OS == PLAT_ID_ZEPHYR
    #define PLAT_OS_TAG "zephyr"
#elif PLAT_OS == PLAT_ID_VXWORKS
    #define PLAT_OS_TAG "vxworks"
#elif PLAT_OS == PLAT_ID_RTEMS
    #define PLAT_OS_TAG "rtems"
#elif PLAT_OS == PLAT_ID_NUTTX
    #define PLAT_OS_TAG "nuttx"
#elif PLAT_OS == PLAT_ID_XBOX
    #define PLAT_OS_TAG "xbox"
#elif PLAT_OS == PLAT_ID_PLAYSTATION
    #define PLAT_OS_TAG "playstation"
#elif PLAT_OS == PLAT_ID_NINTENDO_SWITCH
    #define PLAT_OS_TAG "switch"
#elif PLAT_OS == PLAT_ID_NINTENDO_LEGACY
    #define PLAT_OS_TAG "nintendo"
#elif PLAT_OS == PLAT_ID_CUSTOM
    #define PLAT_OS_TAG "custom"
#else
    #define PLAT_OS_TAG "unknown"
#endif

/* ---- وسم البيئة (مكتبة C أو ABI نظام التشغيل) ----
   musl لا يعرّف أي رمز عمداً، فلا يمكن اكتشافه بالمعالج المسبق، ويظهر
   لينكس معه "unknown". بعض الرموز تظهر فقط بعد تضمين ترويسة مكتبة C
   (مثل __GLIBC__ التي يعرّفها limits.h في glibc). */
#if PLAT_OS == PLAT_ID_WINDOWS || PLAT_OS == PLAT_ID_XBOX
    #if defined(_MSC_VER)
        #define PLAT_ABI_TAG "msvc"
    #elif defined(__MINGW32__)
        #define PLAT_ABI_TAG "mingw"
    #else
        #define PLAT_ABI_TAG "unknown"
    #endif
#elif PLAT_OS == PLAT_ID_LINUX
    #if defined(__GLIBC__)
        #define PLAT_ABI_TAG "gnu"
    #elif defined(__UCLIBC__)
        #define PLAT_ABI_TAG "uclibc"
    #else
        #define PLAT_ABI_TAG "unknown"
    #endif
#elif PLAT_OS == PLAT_ID_ANDROID
    #define PLAT_ABI_TAG "bionic"
#elif PLAT_OS == PLAT_ID_OHOS
    #define PLAT_ABI_TAG "musl"
#elif PLAT_IS_APPLE
    #define PLAT_ABI_TAG "macho"
#else
    #define PLAT_ABI_TAG "unknown"
#endif

/* الوسم المركب. ليس "triple" بصيغة LLVM بالضبط، بل وسم قصير لهذا المشروع
   بالترتيب: معمارية-نظام-بيئة، مثل x86_64-linux-gnu و aarch64-ohos-musl */
#define PLAT_TARGET_TAG PLAT_ARCH_TAG "-" PLAT_OS_TAG "-" PLAT_ABI_TAG

/* ---- اسم ABI التفصيلي، حيث يوجد ما يميّز بين ABIs للمعمارية نفسها ---- */
#if PLAT_ARCH == PLAT_ARCH_ID_X86_64
    #if defined(__ILP32__)
        #define PLAT_ABI_NAME "x32"
    #elif PLAT_OS == PLAT_ID_WINDOWS || PLAT_OS == PLAT_ID_XBOX
        #define PLAT_ABI_NAME "Win64"
    #else
        #define PLAT_ABI_NAME "SysV"
    #endif
#elif PLAT_ARCH == PLAT_ARCH_ID_ARM64
    #if PLAT_IS_ARM64E
        #define PLAT_ABI_NAME "arm64e"
    #elif defined(__ILP32__)
        #define PLAT_ABI_NAME "ilp32"
    #else
        #define PLAT_ABI_NAME "AAPCS64"
    #endif
#elif PLAT_ARCH == PLAT_ARCH_ID_ARM64EC
    #define PLAT_ABI_NAME "ARM64EC"
/* ARM 32 بت [M]: __ARM_PCS_VFP يعني نسخة الفاصلة العائمة العتادية (armhf)،
   و __ARM_EABI__ يعني EABI (بما فيه النسخ ذات الفاصلة البرمجية) */
#elif PLAT_ARCH == PLAT_ARCH_ID_ARM32
    #if defined(__ARM_PCS_VFP)
        #define PLAT_ABI_NAME "AAPCS-VFP"
    #elif defined(__ARM_EABI__)
        #define PLAT_ABI_NAME "AAPCS"
    #else
        #define PLAT_ABI_NAME "Unknown"
    #endif
/* MIPS [M]: _MIPS_SIM مع الثوابت _ABIO32 و _ABIN32 و _ABI64 */
#elif PLAT_ARCH == PLAT_ARCH_ID_MIPS32 || PLAT_ARCH == PLAT_ARCH_ID_MIPS64
    #if defined(_MIPS_SIM) && defined(_ABIN32) && _MIPS_SIM == _ABIN32
        #define PLAT_ABI_NAME "n32"
    #elif defined(_MIPS_SIM) && defined(_ABI64) && _MIPS_SIM == _ABI64
        #define PLAT_ABI_NAME "n64"
    #elif defined(_MIPS_SIM) && defined(_ABIO32) && _MIPS_SIM == _ABIO32
        #define PLAT_ABI_NAME "o32"
    #else
        #define PLAT_ABI_NAME "Unknown"
    #endif
/* PowerPC 64 [M]: _CALL_ELF = 1 أو 2 */
#elif PLAT_ARCH == PLAT_ARCH_ID_PPC64
    #if defined(_CALL_ELF) && _CALL_ELF == 2
        #define PLAT_ABI_NAME "ELFv2"
    #elif defined(_CALL_ELF) && _CALL_ELF == 1
        #define PLAT_ABI_NAME "ELFv1"
    #else
        #define PLAT_ABI_NAME "Unknown"
    #endif
/* RISC-V [M]: __riscv_float_abi_soft/single/double */
#elif PLAT_ARCH == PLAT_ARCH_ID_RISCV64
    #if defined(__riscv_float_abi_double)
        #define PLAT_ABI_NAME "lp64d"
    #elif defined(__riscv_float_abi_single)
        #define PLAT_ABI_NAME "lp64f"
    #elif defined(__riscv_float_abi_soft)
        #define PLAT_ABI_NAME "lp64"
    #else
        #define PLAT_ABI_NAME "Unknown"
    #endif
#elif PLAT_ARCH == PLAT_ARCH_ID_RISCV32
    #if defined(__riscv_float_abi_double)
        #define PLAT_ABI_NAME "ilp32d"
    #elif defined(__riscv_float_abi_single)
        #define PLAT_ABI_NAME "ilp32f"
    #elif defined(__riscv_float_abi_soft)
        #define PLAT_ABI_NAME "ilp32"
    #else
        #define PLAT_ABI_NAME "Unknown"
    #endif
#else
    #define PLAT_ABI_NAME "Unknown"
#endif

/* نهاية حارس التضمين */
#endif
