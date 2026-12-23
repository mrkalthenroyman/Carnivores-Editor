/*
 * main.c
 * ------
 * يجمع معلومات المنصة ويكتبها في ملف نصي اسمه platform_info.txt
 * ويطبعها أيضاً على الشاشة.
 *
 * يعتمد على نوعين من المعلومات:
 *   1) ما قرره platform.h عند الترجمة (اسم النظام، المعمارية، حجم المؤشر...)
 *   2) ما نسأل عنه النظام مباشرة أثناء التشغيل (الإصدار، التوزيعة)
 *
 * طريقة الترجمة على لينكس / macOS:
 *     gcc -Wall -Wextra -o platform_info main.c
 *
 * طريقة الترجمة على ويندوز (MinGW):
 *     gcc -Wall -Wextra -o platform_info.exe main.c
 *
 * طريقة الترجمة على ويندوز (MSVC): أضف الخيار /utf-8 لأن التعليقات عربية
 *     cl /utf-8 main.c
 */

/* ملفات المكتبة القياسية: printf و fopen و snprintf ... */
#include <stdio.h>

/* دوال النصوص: strlen و strncmp و strcspn و memcpy و memset */
#include <string.h>

/* ملفنا الذي يكتشف المنصة عند الترجمة */
#include "platform.h"


/* ====================================================================
 * ملفات خاصة بكل نظام: لا نضمّن إلا ما يحتاجه النظام الحالي
 * ==================================================================== */

/* على ويندوز */
#if PLAT_OS == PLAT_ID_WINDOWS
    /* واجهة ويندوز البرمجية (Win32 API) */
    #include <windows.h>

/* على كل الأنظمة الأخرى (لينكس، أندرويد، macOS، iOS، وBSD وغيرها) */
#else
    /* يوفر دالة uname() وبنية utsname لسؤال النواة */
    #include <sys/utsname.h>

    /* على أنظمة أبل نحتاج sysctlbyname لمعرفة رقم النسخة */
    #if PLAT_OS == PLAT_ID_MACOS || PLAT_OS == PLAT_ID_IOS
        #include <sys/types.h>
        #include <sys/sysctl.h>
    #endif

    /* على أندرويد نحتاج خصائص النظام لمعرفة رقم النسخة */
    #if PLAT_OS == PLAT_ID_ANDROID
        #include <sys/system_properties.h>
    #endif
#endif


/* اسم الملف الذي سنكتب فيه التقرير */
#define OUTPUT_FILE_NAME "platform_info.txt"


/* ====================================================================
 * بنية تحمل المعلومات التي نسأل عنها النظام أثناء التشغيل
 * ==================================================================== */
typedef struct
{
    /* الاسم الكامل للنظام ونسخته، مثل: Ubuntu 22.04 أو Windows 11 */
    char product[160];

    /* اسم النواة وإصدارها، مثل: Linux 6.5.0 أو Darwin 23.2.0 */
    char kernel[160];
} SystemInfo;


/* ====================================================================
 * دالة مساعدة: تنسخ نصاً إلى مصفوفة بأمان
 * snprintf لا تتجاوز حجم المصفوفة أبداً وتضع نهاية النص '\0' دائماً
 * ==================================================================== */
static void set_text(char *destination, size_t size, const char *text)
{
    /* نكتب النص داخل الوجهة بحيث لا نتجاوز حجمها */
    snprintf(destination, size, "%s", text);
}


/* ====================================================================
 * ويندوز: نسأل النواة عبر RtlGetVersion
 * لماذا لا نستخدم GetVersionEx؟ لأنها تكذب على البرامج التي لا تحمل
 * "manifest" خاصاً وتقول إن النظام Windows 8 دائماً. أما RtlGetVersion
 * فتعطي الحقيقة. لكنها غير معلنة في windows.h فنحمّلها يدوياً من ntdll.dll
 * ==================================================================== */
#if PLAT_OS == PLAT_ID_WINDOWS

/* نعرّف شكل الدالة: تستقبل مؤشراً لبنية الإصدار وتعيد رمز حالة */
typedef LONG (WINAPI *RtlGetVersionFn)(PRTL_OSVERSIONINFOW);

static void collect_windows(SystemInfo *info)
{
    /* مقبض مكتبة ntdll.dll التي تحتوي الدالة */
    HMODULE ntdll;

    /* مؤشر إلى الدالة بعد تحميلها */
    RtlGetVersionFn rtl_get_version;

    /* البنية التي ستملؤها النواة بمعلومات الإصدار */
    RTL_OSVERSIONINFOEXW version;

    /* نحصل على مقبض ntdll.dll (محمّلة دائماً في كل برنامج ويندوز) */
    ntdll = GetModuleHandleA("ntdll.dll");

    /* إن فشلنا نترك القيم الافتراضية "Unknown" ونخرج */
    if (ntdll == NULL)
    {
        return;
    }

    /* نبحث عن عنوان الدالة داخل المكتبة بالاسم */
    rtl_get_version = (RtlGetVersionFn)(void *)GetProcAddress(ntdll, "RtlGetVersion");

    /* إن لم نجدها نخرج */
    if (rtl_get_version == NULL)
    {
        return;
    }

    /* نصفّر البنية بالكامل قبل الاستخدام */
    memset(&version, 0, sizeof(version));

    /* ويندوز تشترط أن نخبرها بحجم البنية قبل الاستدعاء */
    version.dwOSVersionInfoSize = sizeof(version);

    /* نستدعي الدالة، والقيمة 0 تعني النجاح (STATUS_SUCCESS) */
    if (rtl_get_version((PRTL_OSVERSIONINFOW)&version) != 0)
    {
        return;
    }

    /* نكتب رقم إصدار النواة: الرئيسي.الفرعي.رقم البناء */
    snprintf(info->kernel, sizeof(info->kernel), "NT %lu.%lu.%lu",
             (unsigned long)version.dwMajorVersion,
             (unsigned long)version.dwMinorVersion,
             (unsigned long)version.dwBuildNumber);

    /* ويندوز Server له نوع منتج مختلف عن نسخة سطح المكتب */
    if (version.wProductType != VER_NT_WORKSTATION)
    {
        snprintf(info->product, sizeof(info->product), "Windows Server (build %lu)",
                 (unsigned long)version.dwBuildNumber);
    }
    /* الإصدار 10.0 مع رقم بناء 22000 فأكثر هو Windows 11 */
    else if (version.dwMajorVersion == 10 && version.dwBuildNumber >= 22000)
    {
        set_text(info->product, sizeof(info->product), "Windows 11");
    }
    /* الإصدار 10.0 مع بناء أقل هو Windows 10 */
    else if (version.dwMajorVersion == 10)
    {
        set_text(info->product, sizeof(info->product), "Windows 10");
    }
    /* أي إصدار أقدم نعرضه كرقم فقط */
    else
    {
        snprintf(info->product, sizeof(info->product), "Windows NT %lu.%lu",
                 (unsigned long)version.dwMajorVersion,
                 (unsigned long)version.dwMinorVersion);
    }
}

#else


/* ====================================================================
 * الأنظمة الشبيهة بيونكس: نسأل النواة مباشرة عبر uname()
 * uname() استدعاء نظام: النواة نفسها تملأ البنية بمعلوماتها الداخلية
 * ==================================================================== */
static void collect_kernel_unix(SystemInfo *info)
{
    /* البنية التي ستملؤها النواة */
    struct utsname name;

    /* نستدعي uname، والقيمة 0 تعني النجاح */
    if (uname(&name) == 0)
    {
        /* sysname مثل Linux أو Darwin، و release هو إصدار النواة.
           الدقة %.64s تحدد أقصى طول لكل جزء كي لا يتجاوز المصفوفة */
        snprintf(info->kernel, sizeof(info->kernel), "%.64s %.64s",
                 name.sysname, name.release);
    }
}

#endif


/* ====================================================================
 * لينكس: اسم التوزيعة ونسختها ليسا من النواة، بل من ملف نصي قياسي
 * اسمه os-release تضعه كل التوزيعات الحديثة، وشكله:
 *     NAME="Ubuntu"
 *     VERSION_ID="22.04"
 * ==================================================================== */
#if PLAT_OS == PLAT_ID_LINUX

/* دالة تزيل علامات الاقتباس المحيطة بالقيمة إن وُجدت */
static void unquote_value(const char *raw, char *output, size_t size)
{
    /* طول القيمة الخام */
    size_t length = strlen(raw);

    /* إذا بدأت وانتهت بنفس علامة الاقتباس (مفردة أو مزدوجة) */
    if (length >= 2 && (raw[0] == '"' || raw[0] == '\'') && raw[length - 1] == raw[0])
    {
        /* نتجاوز علامة الاقتباس الأولى */
        raw++;

        /* ننقص العلامتين من الطول */
        length -= 2;
    }

    /* نتأكد ألا نتجاوز حجم مصفوفة الوجهة (نترك مكاناً للنهاية '\0') */
    if (length >= size)
    {
        length = size - 1;
    }

    /* ننسخ القيمة بعد إزالة الاقتباس */
    memcpy(output, raw, length);

    /* نضع نهاية النص */
    output[length] = '\0';
}

/* دالة تقرأ ملف os-release واحداً وتستخرج NAME و VERSION_ID
   وتعيد 1 إن فُتح الملف، و 0 إن لم يوجد */
static int read_os_release_file(const char *path,
                                char *name, size_t name_size,
                                char *version, size_t version_size)
{
    /* مقبض الملف */
    FILE *file;

    /* مخزن لقراءة سطر واحد في كل مرة */
    char line[512];

    /* نفتح الملف للقراءة فقط */
    file = fopen(path, "r");

    /* إن لم يوجد الملف نعيد 0 */
    if (file == NULL)
    {
        return 0;
    }

    /* نقرأ الملف سطراً بسطر حتى نهايته */
    while (fgets(line, sizeof(line), file) != NULL)
    {
        /* نحذف رمز نهاية السطر من آخر النص */
        line[strcspn(line, "\r\n")] = '\0';

        /* إن بدأ السطر بـ NAME= فهذا اسم التوزيعة (5 أحرف طول "NAME=") */
        if (strncmp(line, "NAME=", 5) == 0)
        {
            unquote_value(line + 5, name, name_size);
        }
        /* وإن بدأ بـ VERSION_ID= فهذا رقم النسخة (11 حرفاً) */
        else if (strncmp(line, "VERSION_ID=", 11) == 0)
        {
            unquote_value(line + 11, version, version_size);
        }
    }

    /* نغلق الملف */
    fclose(file);

    /* نعيد 1 دلالة على النجاح */
    return 1;
}

static void collect_linux_distribution(SystemInfo *info)
{
    /* مصفوفتان نبدأهما فارغتين (أول حرف '\0') */
    char name[64] = "";
    char version[64] = "";

    /* نجرب المسار الأساسي أولاً، وإن لم يوجد نجرب المسار البديل */
    if (!read_os_release_file("/etc/os-release", name, sizeof(name), version, sizeof(version)))
    {
        read_os_release_file("/usr/lib/os-release", name, sizeof(name), version, sizeof(version));
    }

    /* إن لم نجد اسماً فلا نغيّر شيئاً ونخرج */
    if (name[0] == '\0')
    {
        return;
    }

    /* بعض التوزيعات (مثل Arch) لا تحمل رقم نسخة لأنها متجددة (rolling) */
    if (version[0] == '\0')
    {
        set_text(info->product, sizeof(info->product), name);
    }
    /* وإلا ندمج الاسم والنسخة */
    else
    {
        snprintf(info->product, sizeof(info->product), "%s %s", name, version);
    }
}

#endif


/* ====================================================================
 * أندرويد: نسخة النظام تأتي من "خصائص النظام" (system properties)
 * ==================================================================== */
#if PLAT_OS == PLAT_ID_ANDROID

static void collect_android(SystemInfo *info)
{
    /* PROP_VALUE_MAX هو أقصى طول لقيمة خاصية في أندرويد */
    char release[PROP_VALUE_MAX];

    /* نسأل عن نسخة أندرويد، مثل 14. والدالة تعيد طول القيمة (أكبر من 0 عند النجاح) */
    if (__system_property_get("ro.build.version.release", release) > 0)
    {
        snprintf(info->product, sizeof(info->product), "Android %s", release);
    }
}

#endif


/* ====================================================================
 * أنظمة أبل: نسخة النظام عبر sysctlbyname("kern.osproductversion")
 * وهذا يعطي النسخة التي يعرفها المستخدم (مثل 14.2) وليس نسخة Darwin
 * ==================================================================== */
#if PLAT_OS == PLAT_ID_MACOS || PLAT_OS == PLAT_ID_IOS

static void collect_apple(SystemInfo *info)
{
    /* مخزن للنسخة */
    char version[64];

    /* حجم المخزن، وستعدّله الدالة إلى الطول الفعلي */
    size_t length = sizeof(version);

    /* نسأل النواة عن رقم النسخة، والقيمة 0 تعني النجاح */
    if (sysctlbyname("kern.osproductversion", version, &length, NULL, 0) == 0)
    {
        snprintf(info->product, sizeof(info->product), "%s %.64s", PLAT_OS_NAME, version);
    }
}

#endif


/* ====================================================================
 * الدالة الموزِّعة: تختار طريقة السؤال المناسبة للنظام الحالي
 * ==================================================================== */
static void collect_system_info(SystemInfo *info)
{
    /* نبدأ بقيمة افتراضية لكل حقل، كي لا يبقى فارغاً إن فشل السؤال */
    set_text(info->product, sizeof(info->product), "Unknown");
    set_text(info->kernel, sizeof(info->kernel), "Unknown");

#if PLAT_OS == PLAT_ID_WINDOWS
    /* ويندوز: نسأل عبر RtlGetVersion */
    collect_windows(info);
#else
    /* كل الأنظمة الأخرى: نسأل النواة أولاً عبر uname */
    collect_kernel_unix(info);

    #if PLAT_OS == PLAT_ID_LINUX
        /* لينكس: نقرأ ملف os-release لمعرفة التوزيعة */
        collect_linux_distribution(info);
    #elif PLAT_OS == PLAT_ID_ANDROID
        /* أندرويد: نقرأ خصائص النظام */
        collect_android(info);
    #elif PLAT_OS == PLAT_ID_MACOS || PLAT_OS == PLAT_ID_IOS
        /* أبل: نسأل sysctl */
        collect_apple(info);
    #endif
#endif
}


/* ====================================================================
 * ترتيب البايتات: نستخدم ما عرفه platform.h عند الترجمة إن وُجد،
 * وإلا نقيسه عند التشغيل
 * ==================================================================== */
static const char *get_endianness(void)
{
#if defined(PLAT_ENDIAN_NAME)
    /* عرفناه عند الترجمة فنعيده مباشرة */
    return PLAT_ENDIAN_NAME;
#else
    /* نخزّن العدد 1 في متغير بحجم 16 بت */
    uint16_t probe = 1;

    /* ننظر إلى أول بايت في الذاكرة لهذا المتغير */
    const unsigned char *first_byte = (const unsigned char *)&probe;

    /* إن كان أول بايت هو 1 فالبايت الأقل أهمية يأتي أولاً (Little) */
    return (*first_byte == 1) ? "Little" : "Big";
#endif
}


/* ====================================================================
 * كتابة التقرير في أي وجهة (ملف أو شاشة)
 * نفس الدالة تخدم الاثنين لأن FILE* يمثل كليهما (stdout هو FILE* أيضاً)
 * ==================================================================== */
static void write_report(FILE *out, const SystemInfo *info)
{
    /* اسم النظام (من الترجمة) */
    fprintf(out, "OS            : %s\n", PLAT_OS_NAME);

    /* الاسم الكامل ونسخته (من السؤال أثناء التشغيل) */
    fprintf(out, "Product       : %s\n", info->product);

    /* اسم النواة وإصدارها (من السؤال أثناء التشغيل) */
    fprintf(out, "Kernel        : %s\n", info->kernel);

    /* المعمارية (من الترجمة) */
    fprintf(out, "Architecture  : %s\n", PLAT_ARCH_NAME);

    /* حجم المؤشر بالبت (من الترجمة) */
    fprintf(out, "Pointer size  : %d bits\n", PLAT_POINTER_BITS);

    /* نموذج البيانات (من الترجمة) */
    fprintf(out, "Data model    : %s\n", PLAT_DATA_MODEL);

    /* ترتيب البايتات */
    fprintf(out, "Endianness    : %s\n", get_endianness());
}


/* ====================================================================
 * نقطة البداية
 * ==================================================================== */
int main(void)
{
    /* بنية تحمل المعلومات */
    SystemInfo info;

    /* مقبض ملف التقرير */
    FILE *file;

    /* نجمع المعلومات من النظام */
    collect_system_info(&info);

    /* ننشئ ملف التقرير (الوضع "w" ينشئه أو يمسح محتواه إن وُجد) */
    file = fopen(OUTPUT_FILE_NAME, "w");

    /* إن فشل الإنشاء (مثلاً لا صلاحية كتابة) نعرض خطأ ونخرج برمز 1 */
    if (file == NULL)
    {
        fprintf(stderr, "Error: cannot create %s\n", OUTPUT_FILE_NAME);
        return 1;
    }

    /* نكتب التقرير في الملف */
    write_report(file, &info);

    /* نغلق الملف ليُحفظ كل ما كُتب فيه */
    fclose(file);

    /* نعرض التقرير نفسه على الشاشة أيضاً */
    write_report(stdout, &info);

    /* نخبر المستخدم بمكان الملف */
    printf("\nSaved to: %s\n", OUTPUT_FILE_NAME);

    /* رمز 0 يعني نجاح البرنامج */
    return 0;
}
