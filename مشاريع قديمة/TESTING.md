# دليل الاختبار الفعلي

الملفات: `platform.h` (الإصدار 5) و `main.c` (revision 6).
المشروع جاهز لهذه المرحلة: كل ما يلي اختبارات تُجرى على أجهزة ومترجمات حقيقية.

## 0. قبل أي شيء (دقيقتان، أي جهاز فيه gcc)

```
cd tests
./run_macro_tests.sh      # يجب أن ينتهي بـ: 66 passed, 0 failed
./build_matrix.sh         # يجرّب كل المترجمات الموجودة عندك ويتخطى الباقي
```

النتيجة المتوقعة للأول: `66 passed, 0 failed`. أي فشل فيه يعني أن تعديلاً كسر منطق الاختيار.
الثاني لا يفشل بسبب غياب مترجم، فقط يتخطاه. ملاحظة: توقعات صفوفه غير الأصلية مستنتجة وليست
مرصودة، فالفشل قد يكون في `platform.h` أو في التوقع نفسه (اقرأ القيم المطبوعة وقرّر).

## 1. ما الذي يجب إرساله بعد كل اختبار

انسخ محتوى `platform_info.txt` (أو ما طُبع على الشاشة) مع: اسم الجهاز، والمترجم وإصداره،
وأمر الترجمة الذي استخدمته. وإن ظهرت أي رسالة تحذير أثناء الترجمة فانسخها كاملة.

## 2. قائمة الأهداف

كل صف: أمر الترجمة، ثم ما يجب أن تتحقق منه في التقرير.

### Windows 10/11 على x64
- **MinGW:** `gcc -std=c89 -Wall -Wextra -o platform_info.exe main.c`
- **MSVC (من Developer Command Prompt):** `cl /utf-8 /W4 main.c`
- تحقق من: `OS: Windows`، `Product` يطابق ما يعرضه `winver` (الاسم وإصدار الميزات مثل 22H2)،
  `Edition` يطابق Home أو Pro، `Machine: x86-64`، `Translation: No`، `Target tag` يحتوي mingw أو msvc.
- **هذا الفرع هو الأكثر تغييراً ولم يُترجم على ويندوز حقيقي أبداً. ابدأ به.**
- إن ظهر خطأ ربط يتعلق بـ `RegOpenKeyExA` فهذا لا يجب أن يحدث (تُحمَّل ديناميكياً)؛ أبلغ بنصه.

### Windows 11 على ARM64
- ترجمة أصلية (ARM64) ثم ترجمة x64 ثانية (تعمل بالمحاكاة) بنفس الملفات.
- تحقق من: في الأصلية `Machine: ARM64` و `Translation: No`.
  وفي x64 المحاكاة `Machine: ARM64` (وليس x86-64) و `Translation: Yes (x86-64 process on ARM64 host)`.
  هذا الاختبار هو سبب استخدام `IsWow64Process2`، فهو الأهم هناك.

### Windows 32 بت (على نظام 32 أو WOW64)
- `i686-w64-mingw32-gcc` أو `cl` بإعداد x86. تحقق من `Architecture: x86 (32-bit)`، `Pointer size: 32 bits`.
- على ويندوز x64: `Machine: x86-64` و `Translation: Yes (x86 process on x86-64 host)`.

### Linux (x86-64 و ARM64 و ARM32 و RISC-V وغيرها)
- `gcc -std=c89 -pedantic-errors -Wall -Wextra -o platform_info main.c`
- تحقق من: `Product` يطابق `cat /etc/os-release`، `C library` يطابق `ldd --version`.
- على Alpine (musl): `C library: Not glibc (musl or other)` و `Target tag` ينتهي بـ unknown.
- داخل Docker: `Environment: Container (Docker)`. داخل WSL: `Environment: WSL ...`.
- على Raspberry Pi (ARM32 hard-float): `ABI: AAPCS-VFP`.

### Android (Termux أو NDK)
- Termux: `clang -std=c89 -o platform_info main.c` ثم شغّله.
- NDK: ترجمه لـ arm64-v8a و armeabi-v7a و x86_64 وشغّله عبر `adb shell`.
- تحقق من: `OS: Android`، `Product: Android <النسخة>`، `Runtime API` رقم، `Form factor` (هاتف: غالباً default).
  `Target API` يظهر عند الترجمة إن عرّف المترجم `__ANDROID_API__`.

### macOS (Intel وApple silicon)
- `clang -std=c89 -o platform_info main.c`
- تحقق من: `Product: macOS 26.x (Tahoe)` أو `27.x (Golden Gate)`، و `Translation: No`.
- على Apple silicon: ترجم مرة لـ x86_64 (`-arch x86_64`) وشغّلها: يجب `Translation: Yes (Rosetta 2)`.
- لم يُترجم فرع أبل على أي Mac. إن فشلت الترجمة فانسخ الخطأ كاملاً.

### iOS / iPadOS / tvOS / watchOS / visionOS
- يلزم مشروع Xcode (ضع `main.c` و `platform.h` في هدف تطبيق أو أداة) وشغّله على المحاكي أو جهاز.
- تحقق من: `OS` الصحيح، و `Product: <النظام> <النسخة>`.

### BSD وSolaris وغيرها
- FreeBSD / OpenBSD / NetBSD: `cc -std=c89 -o platform_info main.c`. تحقق من `OS` و `Kernel`.
- باقي الأنظمة (HP-UX وAIX وz/OS...) إن توفرت: نفس الأسلوب؛ المتوقع OS صحيح و `Kernel` من uname.

### أجهزة الألعاب
- لا تُختبر دون حزمة التطوير الرسمية. المتوقع: `Device` باسم الجهاز، و `Kernel: Not queried (...)`.
  المهم أولاً أن يُترجم الملفان دون خطأ، ثم تحقق من أن الرموز التي افترضناها تُعرَّف فعلاً.

## 3. ما تفعله إذا اختلف تقرير عن الواقع

1. شغّل `gcc -dM -E - < /dev/null | sort` (أو ما يعادله لمترجمك) على ذلك الجهاز.
2. ابحث في الناتج عن الرمز الذي ظننّا أنه يُعرَّف. غيابه أو اختلافه هو السبب في الغالب.
3. أرسل ناتج الأمر مع التقرير، ونضيف حالة اختبار جديدة في `run_macro_tests.sh` تثبّت الإصلاح.
