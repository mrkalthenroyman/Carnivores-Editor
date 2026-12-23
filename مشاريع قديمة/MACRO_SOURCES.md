# سجل مصادر الرموز (ماكرو المعالج المسبق)

آخر تحديث: 15 نوفمبر 2026. الغرض: تمييز ما راجعته في مصدر عام عمّا بقي من الذاكرة.
لا شيء هنا مجرَّب على مترجم الجهاز الحقيقي إلا لينكس x86-64 بـ GCC.

## ما راجعته في مصدر عام [V]

### المعماريات (قائمة predef للمعماريات)
- **x86-64:** `__x86_64__` `__x86_64` `__amd64__` `__amd64` `_M_X64` `_M_AMD64`
- **x86 32 بت:** `__i386__` `__i386` `_M_IX86` `__X86__` `_X86_` `__386__` `_M_I386`.
  والملاحظة في المصدر: Watcom يعرّف `_M_IX86` للـ 16 و32 بت معاً، فيُستعمل `_M_I86` للاستثناء، وهذا ما فعلناه.
- **ARM 32:** `__arm__` `__thumb__` `_M_ARM` `_M_ARMT` `__arm` `__TARGET_ARCH_ARM`
- **ARM64:** `__aarch64__`
- **IA-64:** `__ia64__` `__ia64` `_IA64` `__IA64__` `_M_IA64` `__itanium__`
- **Alpha:** `__alpha__` `__alpha` `_M_ALPHA`
- **PA-RISC:** `__hppa__` `__hppa` `__HPPA__` `_PA_RISC2_0`. والنسخة 64 بت تعرّف `__LP64__` (شيفرة GCC ووثائق HP aC++).
- **E2K:** `__e2k__` (Boost.Predef وقائمة predef وويكي ALT Linux: 64 بت Little-endian)
- **MIPS:** `__mips__` `__mips`. قيمة `__mips` تدل على مستوى ISA، لكن أن 64 تعني MIPS64 تفسير مني [M].
- **LoongArch:** `__loongarch__`
- **m68k:** `__m68k__` `__mc68000__` `__MC68K__`
- **NEC VE:** `__ve__` `__NEC__`
- **PowerPC:** `__powerpc__` `__powerpc64__` `__ppc__` `__ppc64__` `__PPC__` `__PPC64__` `__POWERPC__` `_ARCH_PPC` `_ARCH_PPC64` `_M_PPC`
- **RISC-V:** `__riscv` و `__riscv_xlen`
- **SPARC:** `__sparc__` `__sparc` `__sparc_v9__` `__sparcv9` (الأخيران رموز إصدار وليسا دليل 64 بت)
- **SuperH:** `__sh__`
- **IBM Z:** `__s390__` (System/390) و `__s390x__` (z/Architecture)
- **SW64 (Sunway):** `__sw_64__` من مصدر واحد فقط (ناتج GCC في طلب دمج لمشروع Bazel).

### أنظمة التشغيل (قائمة predef لأنظمة التشغيل)
`__linux__` `__FreeBSD__` `__NetBSD__` `__OpenBSD__` `__DragonFly__` `__QNX__` `__QNXNTO__` `__sun`
`_AIX` `__hpux` `__OS400__` `__INTEGRITY` `__sgi` `__osf__` `__VMS` `__vxworks` `__VXWORKS__`
`__GNU__` (GNU Hurd) `_WIN32` `_WIN64` `__ANDROID_API__`. وكذلك `__APPLE__` مع `__MACH__`.

### رموز تحققتُ منها من مصادر أخرى
- `__OHOS__` (ويكي SDL لـ HarmonyOS)
- `__ZEPHYR__` (ترويسة zephyr.h تعرّفه إن لم يكن معرَّفاً؛ ليس من المترجم)
- `__NuttX__` (مراجعة LLVM؛ في بيئة المحاكاة يعرّفه البناء)
- `__rtems__` و `__vxworks` (شيفرة GCC/GNAT)

### مترجمات
`__MCST__` / `__LCC__` مع `__e2k__` (MCST lcc)، و `__NEC__`، و `__HP_aCC`.

### حقائق وقت التشغيل
- **`GetNativeSystemInfo`:** تُرجع AMD64 للبرامج المحاكاة على ويندوز ARM64، و`IsWow64Process2` هي الجواب الصحيح (وثائق Microsoft ومقال Raymond Chen).
- **كشف Rosetta:** `sysctlbyname("sysctl.proc_translated")` يعيد 1 للمحاكى، والاسم غائب (ENOENT) حين لا محاكاة. الكود مطابق لمثال Apple.
- **أرقام بناء Windows Server:** 14393 (2016) و17763 (2019) و20348 (2022) و25398 (23H2) و26100 (2025)، من جداول Microsoft وعدة مصادر مستقلة.
  وبعضها يتقاسمه إصدار العميل (17763 هي أيضاً Windows 10 1809)، فيُفرَّق بينهما بنوع المنتج.
- **أسماء macOS:** 13 Ventura، 14 Sonoma، 15 Sequoia، 26 Tahoe، 27 Golden Gate (صدر 14 سبتمبر 2026).
  و11 Big Sur و12 Monterey من الذاكرة.

## ما بقي من الذاكرة [M] ويحتاج تحققاً

- **معماريات:** `__arm64__` (Apple) و `_M_ARM64` و `_M_ARM64EC` (MSVC) و `__wasm__` `__wasm64__`
  و `__loongarch64` و `__mips64` و `__sparc64__` و `__arch64__` و `__XTENSA__` و `__TURBOC__` و `__SH4__`
  و `__arm64e__` و `__CHERI__` وحجم المؤشر 16 بايت لنموذج CHERI.
- **ABI:** `_CALL_ELF` (PowerPC) و `_MIPS_SIM` مع `_ABIO32` `_ABIN32` `_ABI64` و `__riscv_float_abi_*`
  و `__ARM_PCS_VFP` و `__ARM_EABI__`.
- **أنظمة:** `__MVS__` (z/OS) و `__redox__` و `__serenity__` و `__HAIKU__` و `__Fuchsia__` و `__CYGWIN__`
  و `__EMSCRIPTEN__` و `__wasi__` و `__MSDOS__` و `__DOS__` و `__illumos__`.
- **أجهزة الألعاب:** `__PROSPERO__` و `__ORBIS__` و `__SWITCH__` و `NN_BUILD_TARGET_PLATFORM_NX` و `_GAMING_XBOX*`
  و `__CELLOS_LV2__` و `__vita__` و `__PSP__` و `__WIIU__` و `__wii__` و `__gamecube__` و `__3DS__` و `__NDS__`.
  لا أملك حزم تطويرها، ومصادري ماكرو منشورة في مشاريع مفتوحة فقط.
- **مترجمات:** `__NVCOMPILER` و `__ibmxl__` و `__xlC__` و `__SUNPRO_C` و `_CRAYC` و `__clang__` و `_MSC_VER`
  و `__GNUC__` و `__INTEL_COMPILER` وغيرها (معروفة جداً لكن لم أعد التحقق منها في هذا المشروع).
- **وقت التشغيل:** السجل `EditionID` و`InstallationType` (ويندوز)، و`ro.build.characteristics` (أندرويد)،
  وكشف WSL بنص `osrelease`، وملفا الحاويات `/.dockerenv` و`/run/.containerenv`.
