# جرد وتحليل ملفات التصيير في Carnivores Ice Age

مرجع المصدر: `carnivores-cpe/carnivores_original`, commit `022cc1761ddd294df8aa0b8035edceecb84ecafb`, مجلد `Carnivores Ice Age`.

هذا التقرير يفصل بين ملفات التصيير المصدرية `.cpp` والبرامج التنفيذية الرسومية `.ren`. تم فحص المصدر والبيانات التنفيذية ساكناً؛ لم يتم تشغيل أي ملف تنفيذي.

## الخلاصة المعمارية

المشروع يملك ثلاثة إعدادات Release منفصلة للتصيير:

- `_soft` ينتج `v_soft.ren`.
- `_3dfx` ينتج `v_3dfx.ren`.
- `_d3d` ينتج `v_d3d.ren`.

لكن ملفات REN ليست DLLs رسومية صغيرة ولا مجرد مكونات تصيير. يبيّن ملف `v_d3d.ilk` أمر الربط وقائمة وحدات الكائنات التي دخلت في إنتاج `v_d3d.ren`: `Audio_DLL.obj`, `Characters.obj`, `Game.obj`, `Hunt2.obj`, `Interface.obj`, `mathematics.obj`, `Render3DFX.obj`, `renderd3d.obj`, `RenderSoft.obj`, `Resources.obj`, و`resource.res`. وبذلك تتضمن هذه العملية التنفيذية وحدات المحاكاة والشخصيات والموارد مع مسار التصيير المختار.

## 1. RenderSoft.cpp

- الحجم: 67,094 بايت؛ 2,537 سطراً.
- يبدأ بحارس ترجمة `#ifdef _soft`.
- يضم مسار التصيير البرمجي CPU software renderer.
- يتضمن حساب مواقع الشخصيات بالنسبة للكاميرا، قوائم الظهور والتصيير، قص المضلعات، مستويات المياه، الأرض، الأجسام، الظلال، السماء، الخريطة، واجهة اللعب، الرادار، ومعلومات الجائزة.
- `RenderCharacter()` يستدعي `CreateChMorphedModel(cptr)`، ثم يختار `RenderModelClip`, `RenderModelClipWater`, أو `RenderModel` وفق القرب ووجود قص مائي. يستخدم نموذج الشخصية عبر `cptr->pinfo->mptr`.
- عند السطر 829 يضمّن `RenderASM.cpp` مباشرةً.

لا توجد في هذا الملف دالة تحديث AI من نوع `AnimateCharacters` أو `AnimateBear` أو `MoveCharacter`. تظهر بيانات `Characters[]` و`DinoInfo[]` لأغراض الإظهار والقص وعرض الإحصاءات والرادار.

## 2. renderasm.cpp

- الحجم: 84,657 بايت؛ 4,446 سطراً.
- لا يبدو أنه وحدة بناء مستقلة؛ يستدعيه `RenderSoft.cpp` بواسطة `#include "RenderASM.cpp"`.
- يحتوي تعليمات x86 inline assembly داخل دوال C++.
- دواله تشمل:
  - `HLineTDGlass50`, `HLineTDGlass25`, `HLineTDGlass75`, `HLineTBGlass25`.
  - `HLineTxGOURAUD`, `HLineTxB`, `HLineTxC`.
  - `HLineTxModel`, `HLineTxModel2`, `HLineTxModel3`, `HLineTxModelBMP`, `HLineTxModel25`, `HLineTxModel50`, `HLineTxModel75`.
  - `DrawTexturedFace`, `DrawModelFace`, `DrawModelFaces`.
  - `RenderSkyLine`, `RenderSkyLineLo`, `RenderSkyLineFadeLo`, `RenderSkyLineFade`, `DrawCorrectedTexturedFace`.

هذه هي النواة المنخفضة المستوى لرسم خطوط المسح/البكسلات، وإسقاط الإحداثيات texture coordinates، والتظليل/الشفافية. تستخدم سجلات x86 مثل EAX وEBX وECX وEDX وEDI وEBP، وتتعامل مباشرة مع مخزن الفيديو والذاكرة النسيجية. إنها خاصة بمسار Soft؛ لا ينبغي الخلط بينها وبين منطق AI أو حركة المخلوقات.

ملاحظة حالة الأحرف: اسم الملف في المستودع `renderasm.cpp`، بينما include مكتوب `RenderASM.cpp`. هذا يعمل في بيئة Windows ذات نظام ملفات غير حساس لحالة الأحرف، وقد يتطلب معالجة إذا نقل المصدر حرفياً إلى نظام حساس للحالة.

## 3. Render3DFX.cpp

- الحجم: 114,182 بايت؛ 4,051 سطراً.
- يبدأ بحارس `#ifdef _3dfx`.
- يستخدم Glide من 3dfx عبر `glide.h` و`sst1vid.h`.
- `Init3DHardware()` يستدعي `grGlideInit()` و`grSstQueryHardware()` ويميز بين Voodoo وVoodoo2 وVoodoo Rush، ويقرأ عدد TMU.
- `Activate3DHardware()` يختار دقة العرض، يفتح نافذة Glide، يضبط Z-buffer وtexture combine وalpha blending وdithering وtexture filtering وfog.
- يحتوي إدارة ذاكرة textures الخاصة ببطاقات 3dfx، وقوائم الأسطح، والقص، والضباب، والأرض والماء والنماذج والسماء والظلال.
- `RenderCharacterPost()` ينشئ نموذج الشخصية المحوّر عبر `CreateChMorphedModel(cptr)`، ويرسم `cptr->pinfo->mptr`، ويحسب عتامة ظل الشخصية الميتة من `Animation[cptr->Phase].AniTime` و`FTime`.

هذا backend رسومي لبطاقات Voodoo، وليس مكان اتخاذ قرارات AI.

## 4. renderd3d.cpp

- الحجم: 158,377 بايت؛ 5,334 سطراً.
- يبدأ بحارس `#ifdef _d3d`.
- يستخدم DirectDraw وDirect3D Immediate Mode، بما في ذلك:
  - `IDirect3D`, `IDirect3DDEVICE`, `IDirect3DVIEWPORT`.
  - Direct3D execute buffers والتعليمات والمثلثات.
  - back buffer وZ-buffer وtexture surfaces.
- الدوال الأساسية تشمل `CreateDirect3D`, `CreateDevice`, `CreateScene`, `FillExecuteBuffer_State`, `d3dFlushBuffer`, `d3dSetTexture`, `RenderModel`, `RenderModelClip`, و`RenderCharacterPost`.
- ينشئ Direct3D عبر `QueryInterface(IID_IDirect3D)`، ينشئ سطح العرض وعمق Z، ثم الجهاز والـviewport وexecute buffers.
- `RenderCharacterPost()` مثل مساري Soft و3DFX يستدعي `CreateChMorphedModel(cptr)` ويرسم النموذج الحالي، ويستخدم طور الأنيميشن ووقت الإطار في حساب ظل الموت.

## 5. ما علاقة ملفات التصيير بالذكاء الاصطناعي؟

المصدر يوضح الفصل التالي:

- `Characters.cpp` يحتوي `AnimateCharacters()`, `AnimateBear()`, `MoveCharacter()`, `CheckAfraid()`, و`PlaceCharacters()`: هذه هي منطقة تحديث السلوك والحركة.
- ملفات Render تحوّل حالة الشخصية الحالية إلى نموذج مرئي على الشاشة. تستخدم `CType`, `AI`, `Health`, `Phase`, `FTime`, و`pinfo`، لكنها لا تنفذ منطق الحركة/اختيار AI.
- في بعض ملفات Render يظهر `AI` لتصفية نقاط الرادار أو تمييز اللاعب عن المخلوقات، وليس لتعيين روتين التحريك.
- `CreateChMorphedModel()` هو الحد الفاصل المهم: يستقبل حالة الشخصية وطورها الحالي ليجعل النموذج المرئي يعكس الإطار الحالي؛ لا يعني ذلك أن دالة التصيير هي التي تختار طور الأنيميشن.

## 6. ملفات REN الموجودة في مجلد المصدر

المستودع يحتوي على الملفات التنفيذية التالية:

| الملف | الحجم | PE TimeDateStamp (UTC) | Import رسومي بارز |
|---|---:|---|---|
| `v_soft.ren` | 407,040 | 2000-04-24 11:03:32 | DDRAW.dll |
| `v_3dfx.ren` | 411,136 | 2000-04-24 11:00:29 | glide2x.dll |
| `v_d3d.ren` | 380,928 | 2001-03-16 09:37:17 | DDRAW.dll |

الملفات الثلاثة PE32 / Win32 GUI لمعمارية x86. وتحتوي نصوصها على علامة `Build v2.04. Sep.24 1999.` وعلى هوية Ice Age ومسارات HUNTDAT. لكن تواريخ PE مختلفة؛ لا نفترض أنها مجموعة خرجت كلها من جلسة بناء واحدة أو أنها مطابقة للنسخة المثبتة التي رفع المستخدم مشغلها.

## 7. دلالة v_d3d.ilk

- الحجم 465,624 بايت.
- يبدأ بسلسلة `Microsoft Linker Database`.
- يحتوي على مسار PDB المطلوب `REL_D3D/v_d3d.pdb`.
- يحتفظ بسلسلة أمر الربط التي تنتج `v_d3d.ren`، وبقائمة وحدات OBJ المستخدمة.
- يحتوي أسماء C++ mangled symbols، منها `AnimateCharacters`, `AnimateBear`, `AnimateWolf`, `AnimateMamm`, `CheckAfraid`, `MoveCharacter`, `PlaceCharacters`, `CreateChMorphedModel`, `RenderCharacterPost`, `RenderModel`, `LoadResources`, `ProcessGame` وغيرها.
- لا يظهر ملف `.pdb` نفسه في شجرة المستودع؛ الموجود هو `.ilk` فقط. لذا فهو مصدر غني لأسماء الرموز ووحدات الربط، لكنه لا يُعامل على أنه PDB كامل أو مصدر أصلي.

## 8. مقارنة المشغل الذي رفعه المستخدم

ملف المستودع `C2IceAge.exe` حجمه 81,920 بايت، مثل الملف الذي رفعه المستخدم باسم `IceAge.exe`، لكنه **ليس مطابقاً بايتاً ببايت**:

- Git blob SHA للمستودع: `a31597997ecf858c3ea299ea27e6a678e0099e1e`.
- Git blob SHA المحسوب من الملف المرفوع: `f83a019cf73256681c1f1762ee930b5bb8f5af38`.
- TimeDateStamp لنسخة المستودع: 2000-03-27 15:50:04 UTC.
- TimeDateStamp لنسخة المستخدم: 2000-11-09 16:39:47 UTC.

إذن لدينا نسختان مختلفتان من المشغل، رغم تساوي الحجم. وهذا سبب إضافي لعدم مطابقة ملفات REN في المستودع تلقائياً مع ملفات التثبيت التي استخدمها المستخدم.

## 9. المسار التالي للتحقيق في AI=19

1. تحليل `v_d3d.ren` بالاستعانة بأسماء الرموز المستخرجة من `v_d3d.ilk` ومحاولة تحديد عناوين الدوال بدقة.
2. مقارنة جسم `AnimateCharacters` في الباينري مع مصدر `Characters.cpp` المنشور.
3. فحص جدول dispatch الخاص بـAI بعد تحديد عنوان الدالة.
4. إجراء المقارنة نفسها على `v_soft.ren` و`v_3dfx.ren` لمعرفة هل منطق AI مشترك أم تختلف البنايات.
5. عدم اعتبار نتائج هذه الملفات حكماً على نسخة 9 نوفمبر 2000 إلا بعد مقارنة بصمات ملفات REN المناظرة من تثبيت المستخدم.

## المراجع المصدرية

- `Carnivores Ice Age/RenderSoft.cpp`
- `Carnivores Ice Age/renderasm.cpp`
- `Carnivores Ice Age/Render3DFX.cpp`
- `Carnivores Ice Age/renderd3d.cpp`
- `Carnivores Ice Age/C2_Ice.dsp`
- `Carnivores Ice Age/C2_Ice.MAK`
- `Carnivores Ice Age/v_d3d.ilk`
- `Carnivores Ice Age/v_soft.ren`, `v_3dfx.ren`, `v_d3d.ren`
