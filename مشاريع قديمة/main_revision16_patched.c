/*
 * main.c (revision 16 - expanded platform diagnostics, C89-compatible)
 * -------------------------------------------
 * Collects compile-time platform information and runtime system details.
 * It prints a report to stdout and writes the same report to a file when
 * ordinary file I/O is enabled for the selected platform.
 *
 * Platform-specific runtime queries:
 *   Windows : RtlGetVersion, edition, feature release, build and UBR from
 *             the registry, native machine via IsWow64Process2, translation
 *   Linux   : uname, detailed os-release metadata, DMI/device-tree/CPU hints,
 *             C library, virtualization and container environment
 *   Android : build/API/security-patch/device/process-ABI/device-ABI properties
 *   Apple   : uname, product version, OS build, macOS marketing label, Rosetta
 *   AIX / HP-UX / z/OS / QNX / BSD / Solaris: native system APIs plus uname
 *   OpenHarmony: uname and optional syspara integration when explicitly enabled
 *   IBM i / Redox / SerenityOS: uname-based runtime identity where available
 *   Emscripten : WebAssembly runtime, logical cores and threading support
 *   WASI       : sandbox identity; host OS is intentionally not inferred
 *   Consoles / bare-metal / custom targets: compile-time data plus optional
 *             user-supplied SDK collector (PLAT_MAIN_CUSTOM_RUNTIME_HEADER)
 *
 * The source follows C89 declaration and syntax rules. It still requires a
 * C library implementation that provides stdio. On embedded targets, the
 * application must connect stdout/stderr to a usable output device.
 *
 * Example builds:
 *   gcc -std=c89 -Wall -Wextra -pedantic -o platform_info main.c
 *   cl /TC /W4 /utf-8 main.c
 */

/* OpenVMS RTL/system-service interfaces. */
#if defined(__VMS) || defined(VMS)
    #include <descrip.h>
    #ifndef lib$getsyi
        #define lib$getsyi LIB$GETSYI
    #endif
    #include <lib$routines.h>
    #include <syidef.h>
#endif

/* IBM XL C feature-test macros must precede all system headers. */
#if defined(__MVS__) && !defined(_POSIX_SOURCE)
    #define _POSIX_SOURCE 1
#endif
#if defined(__OS400__) && !defined(_OPEN_SYS)
    #define _OPEN_SYS 1
#endif

/* Must precede the Microsoft CRT headers. */
#if defined(_MSC_VER) && !defined(_CRT_SECURE_NO_WARNINGS)
    #define _CRT_SECURE_NO_WARNINGS
#endif

#include <stdio.h>
#include <string.h>
#include <limits.h>
#include <errno.h>
#include <stddef.h>

#include "platform.h"

#if PLAT_OS == PLAT_ID_IBMI && defined(PLAT_MAIN_USE_IBMI_QWCRSVAL)
/*
 * Optional IBM i native system-value API.  Enable only on an ILE C build
 * with the QSYS/QWCRSVAL API available and its program object resolvable.
 * The fixed portion of Qus_EC_t is the documented 16-byte error-code format.
 */
typedef struct
{
    int bytes_provided;
    int bytes_available;
    char exception_id[7];
    char reserved;
} PlatIbmiErrorCode;

#pragma linkage(QWCRSVAL, OS)
extern void QWCRSVAL(void *, int, int, void *, PlatIbmiErrorCode *);
#endif


/* ====================================================================
 * Platform-specific headers
 * ==================================================================== */

#if PLAT_OS == PLAT_ID_WINDOWS
    #include <windows.h>
#elif PLAT_OS == PLAT_ID_HAIKU
    #include <OS.h>
    #include <sys/utsname.h>
    #include <unistd.h>
#elif PLAT_IS_POSIX
    #include <sys/utsname.h>
    #include <unistd.h>

    #if PLAT_IS_APPLE
        #include <sys/types.h>
        #include <sys/sysctl.h>
    #endif

    #if PLAT_OS == PLAT_ID_SOLARIS
        #include <sys/systeminfo.h>
    #endif

    #if PLAT_OS == PLAT_ID_FREEBSD || PLAT_OS == PLAT_ID_OPENBSD || \
        PLAT_OS == PLAT_ID_NETBSD || PLAT_OS == PLAT_ID_DRAGONFLY
        #include <sys/types.h>
        #include <sys/sysctl.h>
        #define PLAT_MAIN_HAS_BSD_SYSCTL 1
    #else
        #define PLAT_MAIN_HAS_BSD_SYSCTL 0
    #endif

    #if PLAT_OS == PLAT_ID_AIX
        #include <sys/systemcfg.h>
    #elif PLAT_OS == PLAT_ID_HPUX
        #include <sys/pstat.h>
    #elif PLAT_OS == PLAT_ID_QNX
        #include <sys/syspage.h>
    #endif

    #if PLAT_OS == PLAT_ID_ANDROID
        #include <sys/system_properties.h>
        #include <sys/auxv.h> /* getauxval is available from Android API 18. */
        #define PLAT_MAIN_HAS_GETAUXVAL 1
    #elif PLAT_OS == PLAT_ID_LINUX && defined(__GLIBC__)
        #if __GLIBC_PREREQ(2, 16)
            #include <sys/auxv.h>
            #define PLAT_MAIN_HAS_GETAUXVAL 1
        #else
            #define PLAT_MAIN_HAS_GETAUXVAL 0
        #endif
    #else
        #define PLAT_MAIN_HAS_GETAUXVAL 0
    #endif

    /* gnu_get_libc_version() exists only in glibc. __GLIBC__ is defined by
       the C library headers already included above. */
    #if PLAT_OS == PLAT_ID_LINUX && defined(__GLIBC__)
        #include <gnu/libc-version.h>
    #endif
#else
    #define PLAT_MAIN_HAS_BSD_SYSCTL 0
    #define PLAT_MAIN_HAS_GETAUXVAL 0
#endif

#if PLAT_OS == PLAT_ID_EMSCRIPTEN
    #include <emscripten/emscripten.h>
    #include <emscripten/threading.h>
#endif

/* These POSIX-like targets are intentionally not grouped as PLAT_IS_POSIX
   by platform.h, but their C environments provide the uname interface. */
#if PLAT_OS == PLAT_ID_IBMI || PLAT_OS == PLAT_ID_REDOX || \
    PLAT_OS == PLAT_ID_SERENITY
    #include <sys/utsname.h>
    #include <unistd.h>
    #define PLAT_MAIN_HAS_EXTRA_UNAME 1
#else
    #define PLAT_MAIN_HAS_EXTRA_UNAME 0
#endif

#if PLAT_OS == PLAT_ID_OHOS && defined(PLAT_MAIN_USE_OHOS_SYSPARA)
    /* Optional OpenHarmony inner-kits dependency. Enable only when the SDK
       exposes syspara/parameter.h and the application links libsystemparam. */
    #include <syspara/parameter.h>
#endif

#if PLAT_OS == PLAT_ID_FUCHSIA
    #include <zircon/syscalls.h>
    #include <zircon/features.h>
#elif PLAT_OS == PLAT_ID_ZEPHYR
    #include <zephyr/kernel.h>
    #include <zephyr/kernel_version.h>
#elif PLAT_OS == PLAT_ID_RTEMS
    #include <rtems.h>
#elif PLAT_OS == PLAT_ID_NUTTX
    #include <nuttx/version.h>
#elif PLAT_OS == PLAT_ID_VXWORKS
    #include <vxWorks.h>
    #include <sysLib.h>
#endif

#if PLAT_IS_POSIX || PLAT_MAIN_HAS_EXTRA_UNAME
    #define PLAT_MAIN_HAS_UNAME 1
#else
    #define PLAT_MAIN_HAS_UNAME 0
#endif

#ifndef PLAT_MAIN_HAS_BSD_SYSCTL
    #define PLAT_MAIN_HAS_BSD_SYSCTL 0
#endif

#ifndef PLAT_MAIN_HAS_GETAUXVAL
    #define PLAT_MAIN_HAS_GETAUXVAL 0
#endif

#if PLAT_MAIN_HAS_GETAUXVAL
    #ifndef AT_HWCAP
        #define AT_HWCAP 16
    #endif
    #ifndef AT_HWCAP2
        #define AT_HWCAP2 26
    #endif
#endif


/* The output path and os-release paths may be overridden at compile time. */
#ifndef OUTPUT_FILE_NAME
    #define OUTPUT_FILE_NAME "platform_info.txt"
#endif

#ifndef PLAT_OS_RELEASE_ETC_PATH
    #define PLAT_OS_RELEASE_ETC_PATH "/etc/os-release"
#endif

#ifndef PLAT_OS_RELEASE_USR_PATH
    #define PLAT_OS_RELEASE_USR_PATH "/usr/lib/os-release"
#endif

#ifndef PLAT_CPUINFO_PATH
    #define PLAT_CPUINFO_PATH "/proc/cpuinfo"
#endif


/*
 * Compile-time self check: the pointer size platform.h detected must match
 * what the compiler actually uses. If this fails to compile, a platform
 * macro is wrong for this target (fix platform.h or pass -DPLAT_POINTER_BITS).
 * It is skipped for pointers narrower than 32 bits, where memory models
 * (near/far) make the question ambiguous. Disable with -DPLAT_NO_SELF_CHECK.
 */
#if PLAT_POINTER_BITS >= 32 && !defined(PLAT_NO_SELF_CHECK)
PLAT_STATIC_ASSERT(pointer_bits_match_sizeof,
                   (sizeof(void *) * CHAR_BIT) == (unsigned long)PLAT_POINTER_BITS);
#endif


typedef struct
{
    /* Operating-system identity and release metadata. */
    char os_family[64];
    char product[160];
    char edition[96];
    char composition_edition[96];
    char product_sku[96];
    char product_type_code[32];
    char variant[96];
    char os_variant_id[64];
    char os_version[64];
    char os_release[96];
    char os_build[64];
    char os_revision[32];
    char os_codename[64];
    char os_id[64];
    char os_id_like[128];
    char os_cpe[160];
    char os_image_id[64];
    char os_image_version[96];
    char os_release_type[64];
    char os_release_type_id[64];
    char os_metadata_status[160];
    char installation_type[64];
    char registry_product_name[128];
    char service_pack[64];
    char build_lab[128];

    /* Kernel and machine information. */
    char kernel_name[64];
    char kernel_version[128];
    char kernel_build[160];
    char machine[128];
    char available_instruction_sets[192];
    char architecture_32_name[96];
    char architecture_64_name[96];
    char native_platform_name[128];

    /* Hardware identity; values are optional and may be firmware-provided. */
    char manufacturer[96];
    char brand[96];
    char model[128];
    char system_family[96];
    char board_manufacturer[96];
    char device[96];
    char device_product[96];
    char hardware[96];
    char board[96];
    char board_revision[64];
    char cpu_vendor[96];
    char cpu_identifier[128];
    char cpu_feature_code[32];
    char hardware_model_code[32];
    char soc_manufacturer[96];
    char cpu_source[96];
    char cpu_model[160];
    char cpu_family[64];
    char cpu_model_number[32];
    char cpu_stepping[32];
    char cpu_implementer[32];
    char cpu_part[32];
    char cpu_architecture[32];
    char cpu_variant[32];
    char cpu_revision[32];
    char cpu_features[1536];
    char cpu_features_source[128];
    char cpu_feature_masks[160];
    char cpu_feature_masks_source[128];
    char cpu_feature_status[160];
    char logical_cpu_count[32];
    char configured_cpu_count[32];
    char processor_count_source[96];
    char device_tree_model[128];
    char device_tree_compatible[192];
    char firmware_vendor[96];
    char firmware_version[96];
    char firmware_date[32];

    /* Android device ABIs are distinct from the ABI of this process. */
    char process_abi[64];
    char device_abi_list[160];
    char device_abi32_list[128];
    char device_abi64_list[128];
    char build_type[48];
    char build_flavor[96];
    char build_tags[96];
    char build_fingerprint[192];
    char android_preview_api[32];
    char android_build_incremental[96];
    char android_soc[96];
    char android_board_platform[96];
    char vendor_api_level[32];
    char bootloader[96];
    char device_characteristics[128];
    char security_patch[32];
    char build_display[128];

    /* Runtime and diagnostic information. */
    char runtime_api[32];
    char translation[128];
    char virtualization[96];
    char virtualization_source[96];
    char libc[96];
    char environment[256];
    char environment_source[256];
    char hardware_source[96];
    char hardware_status[160];
    char cpu_metadata_status[160];
    char product_source[96];
    char version_source[96];
    char release_source[96];
    char build_source[96];
    char revision_source[96];
    char edition_source[96];
    char variant_source[96];
    char machine_source[96];
    char runtime_status[160];
    char virtual_address_bits[48];
    char physical_address_bits[48];
    char address_width_source[96];
    unsigned long page_size;
} SystemInfo;

/* This executable is single-threaded. Count bounded-copy truncations so the
   report never silently presents a shortened field as a complete value. */
static unsigned long g_text_truncation_count = 0UL;

static void note_text_truncation(void)
{
    if (g_text_truncation_count < ULONG_MAX)
    {
        g_text_truncation_count++;
    }
}


/* ====================================================================
 * Safe bounded text helpers
 * ==================================================================== */

/*
 * Copies a NUL-terminated string. Returns:
 *   0  complete copy
 *   1  destination was too small and the text was truncated
 *  -1  invalid argument
 */
static int set_text(char *destination, size_t size, const char *text)
{
    size_t i;

    if (destination == NULL || text == NULL || size == 0)
    {
        return -1;
    }

    i = 0;
    while (i < size - 1 && text[i] != '\0')
    {
        destination[i] = text[i];
        i++;
    }
    destination[i] = '\0';

    if (text[i] != '\0')
    {
        note_text_truncation();
        return 1;
    }
    return 0;
}

/*
 * Optional SDK integration point for proprietary consoles, custom RTOSes,
 * and platforms whose runtime APIs are supplied by a vendor SDK. This header
 * is included after SystemInfo and set_text() are defined. It may provide a
 * static collector accepting SystemInfo * and define
 * PLAT_MAIN_CUSTOM_RUNTIME_COLLECTOR(info) to call it. Built-in collectors
 * run first; the custom collector may fill Unknown fields or refine them.
 */
#if defined(PLAT_MAIN_CUSTOM_RUNTIME_HEADER)
    #include PLAT_MAIN_CUSTOM_RUNTIME_HEADER
#endif

#if PLAT_OS == PLAT_ID_QNX || PLAT_OS == PLAT_ID_FUCHSIA || \
    (PLAT_OS == PLAT_ID_IBMI && defined(PLAT_MAIN_USE_IBMI_QWCRSVAL))
/* Copies a byte span that is not required to be NUL-terminated. */
static int set_text_span(char *destination, size_t size,
                         const char *source, size_t source_length)
{
    size_t copy_length;

    if (destination == NULL || source == NULL || size == 0)
    {
        return -1;
    }

    copy_length = source_length;
    if (copy_length >= size)
    {
        copy_length = size - 1;
    }

    if (copy_length > 0)
    {
        memcpy(destination, source, copy_length);
    }
    destination[copy_length] = '\0';

    if (copy_length < source_length)
    {
        note_text_truncation();
        return 1;
    }
    return 0;
}
#endif


#if PLAT_OS == PLAT_ID_WINDOWS || PLAT_IS_APPLE || PLAT_MAIN_HAS_BSD_SYSCTL || \
    PLAT_OS == PLAT_ID_HAIKU || PLAT_OS == PLAT_ID_FUCHSIA || PLAT_OS == PLAT_ID_AIX || \
    PLAT_OS == PLAT_ID_HPUX || PLAT_OS == PLAT_ID_QNX || \
    PLAT_OS == PLAT_ID_ZOS || PLAT_OS == PLAT_ID_OPENVMS || \
    PLAT_OS == PLAT_ID_EMSCRIPTEN
static void set_unsigned_long_text(char *destination, size_t size,
                                   unsigned long value)
{
    char buffer[32];

    if (destination == NULL || size == 0)
    {
        return;
    }
    sprintf(buffer, "%lu", value);
    set_text(destination, size, buffer);
}
#endif


#if PLAT_OS == PLAT_ID_WINDOWS || PLAT_OS == PLAT_ID_LINUX
/* Replaces the destination only when source contains a non-empty value. */
static void set_text_if_present(char *destination, size_t size,
                                const char *source)
{
    if (destination != NULL && source != NULL && source[0] != '\0')
    {
        set_text(destination, size, source);
    }
}
#endif


#if PLAT_OS == PLAT_ID_LINUX || PLAT_MAIN_HAS_BSD_SYSCTL || PLAT_OS == PLAT_ID_HAIKU
/*
 * Joins two strings with one separating space when both are non-empty.
 * Returns 1 if truncated, 0 if complete, and -1 for invalid arguments.
 * The source strings must not overlap the destination buffer.
 */
static int join_text(char *destination, size_t size,
                     const char *first, const char *second)
{
    size_t i;
    size_t j;

    if (destination == NULL || size == 0)
    {
        return -1;
    }

    if (first == NULL)
    {
        first = "";
    }
    if (second == NULL)
    {
        second = "";
    }

    i = 0;
    while (i < size - 1 && first[i] != '\0')
    {
        destination[i] = first[i];
        i++;
    }
    destination[i] = '\0';

    if (first[i] != '\0')
    {
        note_text_truncation();
        return 1;
    }

    if (i > 0 && second[0] != '\0')
    {
        if (i >= size - 1)
        {
            note_text_truncation();
            return 1;
        }
        destination[i] = ' ';
        i++;
        destination[i] = '\0';
    }

    j = 0;
    while (i < size - 1 && second[j] != '\0')
    {
        destination[i] = second[j];
        i++;
        j++;
    }
    destination[i] = '\0';

    if (second[j] != '\0')
    {
        note_text_truncation();
        return 1;
    }
    return 0;
}
#endif


/* ====================================================================
 * Runtime page size
 * ==================================================================== */

static void collect_page_size(SystemInfo *info)
{
    if (info == NULL)
    {
        return;
    }

#if PLAT_OS == PLAT_ID_WINDOWS
    {
        SYSTEM_INFO system_info;

        GetSystemInfo(&system_info);
        if (system_info.dwPageSize != 0)
        {
            info->page_size = (unsigned long)system_info.dwPageSize;
        }
    }
#elif PLAT_IS_POSIX || PLAT_MAIN_HAS_EXTRA_UNAME
    {
        long value;

#if defined(_SC_PAGESIZE)
        value = sysconf(_SC_PAGESIZE);
#elif defined(_SC_PAGE_SIZE)
        value = sysconf(_SC_PAGE_SIZE);
#else
        value = -1L;
#endif
        if (value > 0L)
        {
            info->page_size = (unsigned long)value;
        }
    }
#else
    /* No portable runtime page-size query is available for this target. */
#endif
}


#if PLAT_OS == PLAT_ID_WINDOWS
typedef DWORD (WINAPI *GetActiveProcessorCountFn)(WORD);
#endif


/* Reports online/configured logical processors without assuming a CPU ISA.
   These are OS-visible logical CPUs, not a physical-core count. */
static void collect_processor_counts(SystemInfo *info)
{
    if (info == NULL)
    {
        return;
    }

#if PLAT_OS == PLAT_ID_WINDOWS
    {
        SYSTEM_INFO system_info;
        HMODULE kernel32;
        GetActiveProcessorCountFn get_active_processor_count;
        DWORD active_count;

        get_active_processor_count = NULL;
        kernel32 = GetModuleHandleA("kernel32.dll");
        if (kernel32 != NULL)
        {
            get_active_processor_count = (GetActiveProcessorCountFn)(void (*)(void))
                GetProcAddress(kernel32, "GetActiveProcessorCount");
        }

        active_count = 0;
        if (get_active_processor_count != NULL)
        {
            /* ALL_PROCESSOR_GROUPS is 0xFFFF in the Windows SDK. */
            active_count = get_active_processor_count((WORD)0xFFFFU);
        }

        if (active_count != 0)
        {
            set_unsigned_long_text(info->logical_cpu_count,
                                   sizeof(info->logical_cpu_count),
                                   (unsigned long)active_count);
            set_text(info->processor_count_source,
                     sizeof(info->processor_count_source),
                     "GetActiveProcessorCount(ALL_PROCESSOR_GROUPS)");
        }
        else
        {
            GetSystemInfo(&system_info);
            if (system_info.dwNumberOfProcessors != 0)
            {
                set_unsigned_long_text(info->logical_cpu_count,
                                       sizeof(info->logical_cpu_count),
                                       (unsigned long)system_info.dwNumberOfProcessors);
                set_text(info->processor_count_source,
                         sizeof(info->processor_count_source),
                         "GetSystemInfo (processor-group fallback)");
            }
        }
        set_text(info->configured_cpu_count,
                 sizeof(info->configured_cpu_count),
                 "Unknown (maximum processor capacity not queried)");
    }
#elif PLAT_IS_POSIX || PLAT_MAIN_HAS_EXTRA_UNAME
    {
        long online_count;
        long configured_count;

#ifdef _SC_NPROCESSORS_ONLN
        online_count = sysconf(_SC_NPROCESSORS_ONLN);
#else
        online_count = -1L;
#endif
#ifdef _SC_NPROCESSORS_CONF
        configured_count = sysconf(_SC_NPROCESSORS_CONF);
#else
        configured_count = -1L;
#endif
        if (online_count > 0L)
        {
            char buffer[32];
            sprintf(buffer, "%ld", online_count);
            set_text(info->logical_cpu_count, sizeof(info->logical_cpu_count), buffer);
            set_text(info->processor_count_source,
                     sizeof(info->processor_count_source), "sysconf(_SC_NPROCESSORS_ONLN)");
        }
        if (configured_count > 0L)
        {
            char buffer[32];
            sprintf(buffer, "%ld", configured_count);
            set_text(info->configured_cpu_count,
                     sizeof(info->configured_cpu_count), buffer);
        }
    }
#else
    /* A board/RTOS SDK is needed for a portable processor-count query. */
#endif
}


/* ====================================================================
 * Windows
 * ==================================================================== */

#if PLAT_OS == PLAT_ID_WINDOWS

typedef LONG (WINAPI *RtlGetVersionFn)(PRTL_OSVERSIONINFOW);
typedef BOOL (WINAPI *IsWow64Process2Fn)(HANDLE, USHORT *, USHORT *);
typedef void (WINAPI *GetNativeSystemInfoFn)(LPSYSTEM_INFO);
typedef BOOL (WINAPI *GetProductInfoFn)(DWORD, DWORD, DWORD, DWORD, PDWORD);
/* Registry APIs are stdcall on 32-bit Windows; WINAPI is mandatory here. */
typedef LONG (WINAPI *RegOpenKeyExWFn)(HKEY, LPCWSTR, DWORD, REGSAM, PHKEY);
typedef LONG (WINAPI *RegQueryValueExWFn)(HKEY, LPCWSTR, LPDWORD, LPDWORD,
                                          LPBYTE, LPDWORD);
typedef LONG (WINAPI *RegCloseKeyFn)(HKEY);

/* Machine numbers from the PE format. Defined here so that old SDK headers
   are not required. */
#define PLAT_PE_MACHINE_I386  0x014CU
#define PLAT_PE_MACHINE_ARMNT 0x01C4U
#define PLAT_PE_MACHINE_IA64  0x0200U
#define PLAT_PE_MACHINE_AMD64 0x8664U
#define PLAT_PE_MACHINE_ARM64 0xAA64U
#define PLAT_PE_MACHINE_ARM64EC 0xA641U

#ifndef VER_NT_WORKSTATION
    #define VER_NT_WORKSTATION 0x00000001
#endif
#ifndef VER_NT_DOMAIN_CONTROLLER
    #define VER_NT_DOMAIN_CONTROLLER 0x00000002
#endif
#ifndef VER_NT_SERVER
    #define VER_NT_SERVER 0x00000003
#endif

/* Read the 64-bit registry view even from a 32-bit process. */
#ifndef KEY_WOW64_64KEY
    #define KEY_WOW64_64KEY 0x0100
#endif


static const char *pe_machine_name(unsigned int machine)
{
    if (machine == PLAT_PE_MACHINE_AMD64)
    {
        return "x86-64";
    }
    if (machine == PLAT_PE_MACHINE_ARM64)
    {
        return "ARM64";
    }
    if (machine == PLAT_PE_MACHINE_ARM64EC)
    {
        return "ARM64EC";
    }
    if (machine == PLAT_PE_MACHINE_I386)
    {
        return "x86";
    }
    if (machine == PLAT_PE_MACHINE_ARMNT)
    {
        return "ARM";
    }
    if (machine == PLAT_PE_MACHINE_IA64)
    {
        return "IA-64";
    }
    return NULL;
}


static const char *system_info_machine_name(WORD architecture)
{
#if defined(PROCESSOR_ARCHITECTURE_AMD64)
    if (architecture == PROCESSOR_ARCHITECTURE_AMD64)
    {
        return "x86-64";
    }
#endif
#if defined(PROCESSOR_ARCHITECTURE_INTEL)
    if (architecture == PROCESSOR_ARCHITECTURE_INTEL)
    {
        return "x86";
    }
#endif
#if defined(PROCESSOR_ARCHITECTURE_ARM)
    if (architecture == PROCESSOR_ARCHITECTURE_ARM)
    {
        return "ARM";
    }
#endif
#if defined(PROCESSOR_ARCHITECTURE_ARM64)
    if (architecture == PROCESSOR_ARCHITECTURE_ARM64)
    {
        return "ARM64";
    }
#endif
#if defined(PROCESSOR_ARCHITECTURE_IA64)
    if (architecture == PROCESSOR_ARCHITECTURE_IA64)
    {
        return "IA-64";
    }
#endif
    return NULL;
}


/*
 * Native machine and emulation detection.
 *
 * GetNativeSystemInfo is NOT reliable on Windows on Arm: when it is called
 * from an emulated x86/x64 or ARM64EC process it reports AMD64 instead of
 * ARM64 (Microsoft documents IsWow64Process2 as the way to get the real
 * answer). So IsWow64Process2 is tried first. Every function is resolved
 * with GetProcAddress, so this code needs neither a recent SDK nor a
 * particular _WIN32_WINNT value, and still starts on old Windows versions.
 */
static void collect_windows_machine(SystemInfo *info)
{
    HMODULE kernel32;
    IsWow64Process2Fn is_wow64_process_2;
    GetNativeSystemInfoFn get_native_system_info;
    SYSTEM_INFO system_info;
    USHORT process_machine;
    USHORT native_machine;
    const char *native_name;
    const char *process_name;
    char text[96];

    if (info == NULL)
    {
        return;
    }

    is_wow64_process_2 = NULL;
    get_native_system_info = NULL;

    kernel32 = GetModuleHandleA("kernel32.dll");
    if (kernel32 != NULL)
    {
        is_wow64_process_2 = (IsWow64Process2Fn)(void (*)(void))
            GetProcAddress(kernel32, "IsWow64Process2");
        get_native_system_info = (GetNativeSystemInfoFn)(void (*)(void))
            GetProcAddress(kernel32, "GetNativeSystemInfo");
    }

    /* 1) IsWow64Process2: reports the real native machine and whether this
          process is running under WOW64 or emulation. */
    if (is_wow64_process_2 != NULL)
    {
        process_machine = 0;
        native_machine = 0;

        if (is_wow64_process_2(GetCurrentProcess(),
                               &process_machine, &native_machine) &&
            native_machine != 0)
        {
            native_name = pe_machine_name((unsigned int)native_machine);
            if (native_name != NULL)
            {
                set_text(info->machine, sizeof(info->machine), native_name);
            }
            else
            {
                sprintf(text, "Unknown (0x%04X)", (unsigned int)native_machine);
                set_text(info->machine, sizeof(info->machine), text);
            }
            set_text(info->machine_source, sizeof(info->machine_source),
                     "IsWow64Process2 native machine");

            if (process_machine != 0)
            {
                process_name = pe_machine_name((unsigned int)process_machine);
                if (process_name == NULL)
                {
                    process_name = "unknown";
                }
                if (native_name == NULL)
                {
                    native_name = "unknown";
                }
                sprintf(text, "Yes (%s process on %s host)",
                        process_name, native_name);
                set_text(info->translation, sizeof(info->translation), text);
            }
            else
            {
                set_text(info->translation, sizeof(info->translation), "No");
            }
            return;
        }
    }

    /* 2) Fallback for Windows older than 10 version 1709: GetNativeSystemInfo,
          then GetSystemInfo. These cannot tell emulation apart. */
    memset(&system_info, 0, sizeof(system_info));
    if (get_native_system_info != NULL)
    {
        get_native_system_info(&system_info);
    }
    else
    {
        GetSystemInfo(&system_info);
    }

    native_name = system_info_machine_name(system_info.wProcessorArchitecture);
    if (native_name != NULL)
    {
        set_text(info->machine, sizeof(info->machine), native_name);
    }
    else
    {
        set_text(info->machine, sizeof(info->machine), "Unknown");
    }
    set_text(info->translation, sizeof(info->translation),
             "Unknown (IsWow64Process2 unavailable)");
    set_text(info->machine_source, sizeof(info->machine_source),
             "GetNativeSystemInfo/GetSystemInfo fallback");
}


/* Registry access is resolved dynamically so MinGW/MSVC builds do not need
   extra declarations from newer Windows SDKs. We try both registry views,
   then the process default view for 32-bit Windows and older systems. */
#ifndef KEY_WOW64_32KEY
    #define KEY_WOW64_32KEY 0x0200
#endif

typedef struct
{
    HMODULE module;
    RegOpenKeyExWFn open_key;
    RegQueryValueExWFn query_value;
    RegCloseKeyFn close_key;
    HKEY key;
} WindowsRegistry;


static int open_windows_registry_path(WindowsRegistry *registry,
                                      const WCHAR *subkey)
{
    REGSAM views[3];
    int i;

    if (registry == NULL || subkey == NULL)
    {
        return 0;
    }

    memset(registry, 0, sizeof(*registry));
    registry->module = LoadLibraryA("advapi32.dll");
    if (registry->module == NULL)
    {
        return 0;
    }

    registry->open_key = (RegOpenKeyExWFn)(void (*)(void))
        GetProcAddress(registry->module, "RegOpenKeyExW");
    registry->query_value = (RegQueryValueExWFn)(void (*)(void))
        GetProcAddress(registry->module, "RegQueryValueExW");
    registry->close_key = (RegCloseKeyFn)(void (*)(void))
        GetProcAddress(registry->module, "RegCloseKey");

    if (registry->open_key == NULL || registry->query_value == NULL ||
        registry->close_key == NULL)
    {
        FreeLibrary(registry->module);
        registry->module = NULL;
        return 0;
    }

    views[0] = (REGSAM)KEY_WOW64_64KEY;
    views[1] = (REGSAM)KEY_WOW64_32KEY;
    views[2] = (REGSAM)0;

    for (i = 0; i < 3; i++)
    {
        registry->key = NULL;
        if (registry->open_key(HKEY_LOCAL_MACHINE, subkey,
                0, KEY_READ | views[i], &registry->key) == ERROR_SUCCESS)
        {
            return 1;
        }
    }

    FreeLibrary(registry->module);
    registry->module = NULL;
    registry->key = NULL;
    return 0;
}


static int open_windows_registry(WindowsRegistry *registry)
{
    return open_windows_registry_path(registry,
        L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion");
}


static void close_windows_registry(WindowsRegistry *registry)
{
    if (registry == NULL)
    {
        return;
    }

    if (registry->key != NULL && registry->close_key != NULL)
    {
        registry->close_key(registry->key);
        registry->key = NULL;
    }
    if (registry->module != NULL)
    {
        FreeLibrary(registry->module);
        registry->module = NULL;
    }
}


/* Reads a registry string as UTF-16 and converts it to UTF-8 for the report. */
static int windows_registry_string(WindowsRegistry *registry,
                                   const WCHAR *value_name,
                                   char *output, size_t output_size)
{
    WCHAR wide_value[512];
    DWORD type;
    DWORD byte_count;
    DWORD wide_count;
    int converted;

    if (registry == NULL || registry->key == NULL || value_name == NULL ||
        output == NULL || output_size < 2 || output_size > (size_t)INT_MAX)
    {
        return 0;
    }

    output[0] = '\0';
    memset(wide_value, 0, sizeof(wide_value));
    type = 0;
    byte_count = (DWORD)sizeof(wide_value);

    if (registry->query_value(registry->key, value_name, NULL, &type,
                              (LPBYTE)wide_value, &byte_count) != ERROR_SUCCESS ||
        type != REG_SZ || byte_count < (DWORD)sizeof(WCHAR) ||
        byte_count > (DWORD)sizeof(wide_value) ||
        (byte_count % (DWORD)sizeof(WCHAR)) != 0)
    {
        return 0;
    }

    wide_count = byte_count / (DWORD)sizeof(WCHAR);
    if (wide_count == 0)
    {
        return 0;
    }
    if (wide_value[wide_count - 1] != L'\0')
    {
        if (wide_count >= (DWORD)(sizeof(wide_value) / sizeof(wide_value[0])))
        {
            return 0;
        }
        wide_value[wide_count] = L'\0';
    }
    converted = WideCharToMultiByte(CP_UTF8, 0, wide_value, -1,
                                    output, (int)output_size, NULL, NULL);
    if (converted <= 0)
    {
        output[0] = '\0';
        return 0;
    }
    return output[0] != '\0';
}


static int windows_registry_dword(WindowsRegistry *registry,
                                  const WCHAR *value_name, DWORD *output)
{
    DWORD type;
    DWORD size;

    if (registry == NULL || registry->key == NULL || value_name == NULL ||
        output == NULL)
    {
        return 0;
    }

    type = 0;
    size = (DWORD)sizeof(*output);
    if (registry->query_value(registry->key, value_name, NULL, &type,
                              (LPBYTE)output, &size) != ERROR_SUCCESS ||
        type != REG_DWORD || size != (DWORD)sizeof(*output))
    {
        return 0;
    }
    return 1;
}

/* Marketing names. RtlGetVersion reports the real version numbers, so
   Windows 8.1 and later are identified correctly. Returns NULL when the
   number combination is not a known client release. */
static const char *windows_client_name(unsigned long major, unsigned long minor,
                                       unsigned long build)
{
    if (major == 10UL && minor == 0UL)
    {
        if (build >= 22000UL)
        {
            return "Windows 11";
        }
        return "Windows 10";
    }
    if (major == 6UL && minor == 3UL)
    {
        return "Windows 8.1";
    }
    if (major == 6UL && minor == 2UL)
    {
        return "Windows 8";
    }
    if (major == 6UL && minor == 1UL)
    {
        return "Windows 7";
    }
    if (major == 6UL && minor == 0UL)
    {
        return "Windows Vista";
    }
    if (major == 5UL && minor == 1UL)
    {
        return "Windows XP";
    }
    return NULL;
}


/* Server names are a fallback only. Registry ProductName takes precedence;
   unknown builds remain explicitly identified by their build number. */
static const char *windows_server_name(unsigned long major, unsigned long minor,
                                       unsigned long build)
{
    if (major == 10UL && minor == 0UL)
    {
        if (build == 14393UL)
        {
            return "Windows Server 2016";
        }
        if (build == 17763UL)
        {
            return "Windows Server 2019";
        }
        if (build == 20348UL)
        {
            return "Windows Server 2022";
        }
        if (build == 26100UL)
        {
            return "Windows Server 2025";
        }
        return NULL;
    }
    if (major == 6UL && minor == 3UL)
    {
        return "Windows Server 2012 R2";
    }
    if (major == 6UL && minor == 2UL)
    {
        return "Windows Server 2012";
    }
    if (major == 6UL && minor == 1UL)
    {
        return "Windows Server 2008 R2";
    }
    if (major == 6UL && minor == 0UL)
    {
        return "Windows Server 2008";
    }
    return NULL;
}


static void collect_windows(SystemInfo *info)
{
    HMODULE ntdll;
    RtlGetVersionFn rtl_get_version;
    RTL_OSVERSIONINFOEXW version;
    WindowsRegistry registry;
    DWORD ubr;
    char text[128];
    char product_name[128];
    char edition[96];
    char display_version[64];
    char release_id[64];
    char installation_type[64];
    char build_lab[128];
    char composition_edition[96];
    const char *name;
    int is_server;
    int registry_open;
    HMODULE kernel32;
    GetProductInfoFn get_product_info;
    DWORD product_info;

    if (info == NULL)
    {
        return;
    }

    set_text(info->os_family, sizeof(info->os_family), "Windows");
    set_text(info->kernel_name, sizeof(info->kernel_name), "Windows NT");
    set_text(info->runtime_status, sizeof(info->runtime_status),
             "Windows runtime version query started");

    ntdll = GetModuleHandleA("ntdll.dll");
    if (ntdll == NULL)
    {
        set_text(info->runtime_status, sizeof(info->runtime_status),
                 "RtlGetVersion module handle unavailable");
        return;
    }

    rtl_get_version = (RtlGetVersionFn)(void (*)(void))
        GetProcAddress(ntdll, "RtlGetVersion");
    if (rtl_get_version == NULL)
    {
        set_text(info->runtime_status, sizeof(info->runtime_status),
                 "RtlGetVersion entry point unavailable");
        return;
    }

    memset(&version, 0, sizeof(version));
    version.dwOSVersionInfoSize = (DWORD)sizeof(version);

    /* RtlGetVersion returns STATUS_SUCCESS (zero) on success. */
    if (rtl_get_version((PRTL_OSVERSIONINFOW)&version) != 0)
    {
        set_text(info->runtime_status, sizeof(info->runtime_status),
                 "RtlGetVersion query failed");
        return;
    }
    set_text(info->runtime_status, sizeof(info->runtime_status),
             "RtlGetVersion succeeded; registry and product data are best-effort");

    sprintf(text, "%lu.%lu",
            (unsigned long)version.dwMajorVersion,
            (unsigned long)version.dwMinorVersion);
    set_text(info->os_version, sizeof(info->os_version), text);
    set_text(info->version_source, sizeof(info->version_source), "RtlGetVersion");

    sprintf(text, "%lu", (unsigned long)version.dwBuildNumber);
    set_text(info->os_build, sizeof(info->os_build), text);
    set_text(info->build_source, sizeof(info->build_source), "RtlGetVersion");

    sprintf(text, "%lu.%lu.%lu",
            (unsigned long)version.dwMajorVersion,
            (unsigned long)version.dwMinorVersion,
            (unsigned long)version.dwBuildNumber);
    set_text(info->kernel_version, sizeof(info->kernel_version), text);
    set_text(info->kernel_build, sizeof(info->kernel_build), info->os_build);

    is_server = (version.wProductType == VER_NT_SERVER ||
                 version.wProductType == VER_NT_DOMAIN_CONTROLLER);
    if (version.wProductType == VER_NT_DOMAIN_CONTROLLER)
    {
        set_text(info->installation_type, sizeof(info->installation_type),
                 "Domain Controller");
    }
    else if (version.wProductType == VER_NT_SERVER)
    {
        set_text(info->installation_type, sizeof(info->installation_type), "Server");
    }
    else if (version.wProductType == VER_NT_WORKSTATION)
    {
        set_text(info->installation_type, sizeof(info->installation_type), "Client");
    }
    else
    {
        set_text(info->installation_type, sizeof(info->installation_type),
                 "Unknown Windows product type");
    }

    product_name[0] = '\0';
    edition[0] = '\0';
    display_version[0] = '\0';
    release_id[0] = '\0';
    installation_type[0] = '\0';
    build_lab[0] = '\0';
    composition_edition[0] = '\0';
    ubr = 0;
    product_info = 0;

    registry_open = open_windows_registry(&registry);
    if (registry_open)
    {
        windows_registry_string(&registry, L"ProductName",
                                product_name, sizeof(product_name));
        set_text_if_present(info->registry_product_name,
                            sizeof(info->registry_product_name), product_name);
        windows_registry_string(&registry, L"EditionID",
                                edition, sizeof(edition));
        windows_registry_string(&registry, L"CompositionEditionID",
                                composition_edition, sizeof(composition_edition));
        windows_registry_string(&registry, L"DisplayVersion",
                                display_version, sizeof(display_version));
        windows_registry_string(&registry, L"ReleaseId",
                                release_id, sizeof(release_id));
        windows_registry_string(&registry, L"InstallationType",
                                installation_type, sizeof(installation_type));
        windows_registry_string(&registry, L"BuildLabEx",
                                build_lab, sizeof(build_lab));

        if (windows_registry_dword(&registry, L"UBR", &ubr))
        {
            sprintf(text, "%lu", (unsigned long)ubr);
            set_text(info->os_revision, sizeof(info->os_revision), text);
            set_text(info->revision_source, sizeof(info->revision_source),
                     "Windows registry UBR");
        }
        close_windows_registry(&registry);
    }

    set_text_if_present(info->build_lab, sizeof(info->build_lab), build_lab);
    set_text_if_present(info->composition_edition,
                        sizeof(info->composition_edition), composition_edition);

    kernel32 = GetModuleHandleA("kernel32.dll");
    get_product_info = NULL;
    if (kernel32 != NULL)
    {
        get_product_info = (GetProductInfoFn)(void (*)(void))
            GetProcAddress(kernel32, "GetProductInfo");
    }
    if (get_product_info != NULL &&
        get_product_info(version.dwMajorVersion, version.dwMinorVersion,
                         version.wServicePackMajor, version.wServicePackMinor,
                         &product_info))
    {
        sprintf(text, "0x%08lX", (unsigned long)product_info);
        set_text(info->product_type_code, sizeof(info->product_type_code), text);
    }

    if (version.wServicePackMajor != 0 || version.wServicePackMinor != 0)
    {
        sprintf(text, "Service Pack %u.%u",
                (unsigned int)version.wServicePackMajor,
                (unsigned int)version.wServicePackMinor);
        set_text(info->service_pack, sizeof(info->service_pack), text);
    }

    if (is_server)
    {
        if (product_name[0] != '\0')
        {
            set_text(info->product, sizeof(info->product), product_name);
            set_text(info->product_source, sizeof(info->product_source),
                     "Windows registry ProductName");
        }
        else
        {
            name = windows_server_name((unsigned long)version.dwMajorVersion,
                                       (unsigned long)version.dwMinorVersion,
                                       (unsigned long)version.dwBuildNumber);
            if (name != NULL)
            {
                set_text(info->product, sizeof(info->product), name);
            }
            else
            {
                sprintf(text, "Windows Server (build %lu)",
                        (unsigned long)version.dwBuildNumber);
                set_text(info->product, sizeof(info->product), text);
            }
            set_text(info->product_source, sizeof(info->product_source),
                     "RtlGetVersion product type and build mapping");
        }
    }
    else
    {
        name = windows_client_name((unsigned long)version.dwMajorVersion,
                                   (unsigned long)version.dwMinorVersion,
                                   (unsigned long)version.dwBuildNumber);
        if (name != NULL)
        {
            set_text(info->product, sizeof(info->product), name);
        }
        else if (product_name[0] != '\0')
        {
            set_text(info->product, sizeof(info->product), product_name);
        }
        else
        {
            sprintf(text, "Windows NT %lu.%lu",
                    (unsigned long)version.dwMajorVersion,
                    (unsigned long)version.dwMinorVersion);
            set_text(info->product, sizeof(info->product), text);
        }
        set_text(info->product_source, sizeof(info->product_source),
                 "RtlGetVersion and client build mapping");
    }

    if (edition[0] != '\0')
    {
        set_text(info->edition, sizeof(info->edition), edition);
        set_text(info->edition_source, sizeof(info->edition_source),
                 "Windows registry EditionID");
    }

    if (display_version[0] != '\0')
    {
        set_text(info->os_release, sizeof(info->os_release), display_version);
        set_text(info->release_source, sizeof(info->release_source),
                 "Windows registry DisplayVersion");
    }
    else if (release_id[0] != '\0')
    {
        set_text(info->os_release, sizeof(info->os_release), release_id);
        set_text(info->release_source, sizeof(info->release_source),
                 "Windows registry ReleaseId");
    }

    if (installation_type[0] != '\0')
    {
        set_text(info->installation_type, sizeof(info->installation_type),
                 installation_type);
    }
}


/* Hardware/firmware identity from the Windows BIOS registry projection.
   These values are firmware supplied and can be missing or virtualized. */
static void collect_windows_hardware(SystemInfo *info)
{
    WindowsRegistry registry;
    char value[160];

    if (info == NULL)
    {
        return;
    }

    if (!open_windows_registry_path(&registry,
            L"HARDWARE\\DESCRIPTION\\System\\BIOS"))
    {
        return;
    }

    if (windows_registry_string(&registry, L"SystemManufacturer",
                                value, sizeof(value)))
        set_text(info->manufacturer, sizeof(info->manufacturer), value);
    if (windows_registry_string(&registry, L"SystemProductName",
                                value, sizeof(value)))
        set_text(info->model, sizeof(info->model), value);
    if (windows_registry_string(&registry, L"SystemFamily",
                                value, sizeof(value)))
        set_text(info->system_family, sizeof(info->system_family), value);
    if (windows_registry_string(&registry, L"BaseBoardManufacturer",
                                value, sizeof(value)))
        set_text(info->board_manufacturer, sizeof(info->board_manufacturer), value);
    if (windows_registry_string(&registry, L"BaseBoardProduct",
                                value, sizeof(value)))
        set_text(info->board, sizeof(info->board), value);
    if (windows_registry_string(&registry, L"BaseBoardVersion",
                                value, sizeof(value)))
        set_text(info->board_revision, sizeof(info->board_revision), value);
    if (windows_registry_string(&registry, L"BIOSVendor",
                                value, sizeof(value)))
        set_text(info->firmware_vendor, sizeof(info->firmware_vendor), value);
    if (windows_registry_string(&registry, L"BIOSVersion",
                                value, sizeof(value)))
        set_text(info->firmware_version, sizeof(info->firmware_version), value);
    if (windows_registry_string(&registry, L"BIOSReleaseDate",
                                value, sizeof(value)))
        set_text(info->firmware_date, sizeof(info->firmware_date), value);
    if (windows_registry_string(&registry, L"SystemSKU",
                                value, sizeof(value)))
        set_text(info->product_sku, sizeof(info->product_sku), value);

    close_windows_registry(&registry);

    if (strcmp(info->manufacturer, "Unknown") != 0 ||
        strcmp(info->model, "Unknown") != 0 ||
        strcmp(info->system_family, "Unknown") != 0 ||
        strcmp(info->board_manufacturer, "Unknown") != 0 ||
        strcmp(info->board, "Unknown") != 0 ||
        strcmp(info->product_sku, "Unknown") != 0 ||
        strcmp(info->firmware_vendor, "Unknown") != 0 ||
        strcmp(info->firmware_version, "Unknown") != 0 ||
        strcmp(info->firmware_date, "Unknown") != 0)
    {
        set_text(info->hardware_source, sizeof(info->hardware_source),
                 "Windows BIOS registry projection");
        set_text(info->hardware_status, sizeof(info->hardware_status),
                 "Windows BIOS registry values read where available");
    }

    /* Heuristic only: firmware strings can be spoofed or hidden. */
    if (strstr(info->manufacturer, "VMware") != NULL ||
        strstr(info->model, "VMware") != NULL)
    {
        set_text(info->virtualization, sizeof(info->virtualization), "VMware (firmware hint)");
    }
    else if (strstr(info->manufacturer, "VirtualBox") != NULL ||
             strstr(info->model, "VirtualBox") != NULL)
    {
        set_text(info->virtualization, sizeof(info->virtualization), "VirtualBox (firmware hint)");
    }
    else if (strstr(info->manufacturer, "QEMU") != NULL ||
             strstr(info->model, "QEMU") != NULL)
    {
        set_text(info->virtualization, sizeof(info->virtualization), "QEMU (firmware hint)");
    }
    else if (strstr(info->model, "Virtual Machine") != NULL)
    {
        set_text(info->virtualization, sizeof(info->virtualization), "Hyper-V or compatible VM (firmware hint)");
    }
    else if (strstr(info->manufacturer, "Xen") != NULL ||
             strstr(info->model, "Xen") != NULL)
    {
        set_text(info->virtualization, sizeof(info->virtualization), "Xen (firmware hint)");
    }
    else if (strstr(info->manufacturer, "Parallels") != NULL ||
             strstr(info->model, "Parallels") != NULL)
    {
        set_text(info->virtualization, sizeof(info->virtualization), "Parallels (firmware hint)");
    }

    if (strcmp(info->virtualization, "Undetected") != 0)
    {
        set_text(info->virtualization_source, sizeof(info->virtualization_source),
                 "Windows BIOS registry strings (heuristic)");
    }
}


/* CPU strings from the Windows processor registry key. These are descriptive
   firmware/OS-provided labels, not a complete CPU feature enumeration. */
static void collect_windows_cpu(SystemInfo *info)
{
    WindowsRegistry registry;
    char value[160];
    if (info == NULL)
    {
        return;
    }

    if (!open_windows_registry_path(&registry,
            L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0"))
    {
        return;
    }

    if (windows_registry_string(&registry, L"ProcessorNameString",
                                value, sizeof(value)))
        set_text(info->cpu_model, sizeof(info->cpu_model), value);
    if (windows_registry_string(&registry, L"VendorIdentifier",
                                value, sizeof(value)))
        set_text(info->cpu_vendor, sizeof(info->cpu_vendor), value);
    if (windows_registry_string(&registry, L"Identifier",
                                value, sizeof(value)))
        set_text(info->cpu_identifier, sizeof(info->cpu_identifier), value);
    close_windows_registry(&registry);

    if (strcmp(info->cpu_model, "Unknown") != 0 ||
        strcmp(info->cpu_vendor, "Unknown") != 0 ||
        strcmp(info->cpu_identifier, "Unknown") != 0)
    {
        set_text(info->cpu_source, sizeof(info->cpu_source),
                 "Windows CentralProcessor registry key");
        set_text(info->cpu_metadata_status, sizeof(info->cpu_metadata_status),
                 "Windows CPU registry values read where available");
    }
    else
    {
        set_text(info->cpu_metadata_status, sizeof(info->cpu_metadata_status),
                 "Windows CPU registry values unavailable");
    }
}


/* Windows reports positive processor-feature checks through the HAL. A zero
   result can mean unsupported OR not detected by that Windows version, so
   the list below is deliberately positive-only and non-exhaustive. */
static void append_windows_feature(char *list, size_t list_size,
                                   DWORD feature_id, const char *feature_name)
{
    size_t used;

    if (list == NULL || feature_name == NULL || list_size == 0 ||
        !IsProcessorFeaturePresent(feature_id))
    {
        return;
    }

    used = strlen(list);
    if (used >= list_size - 1)
    {
        note_text_truncation();
        return;
    }
    if (used != 0)
    {
        if (list_size - used <= 2)
        {
            note_text_truncation();
            return;
        }
        list[used++] = ' ';
        list[used] = '\0';
    }
    set_text(list + used, list_size - used, feature_name);
}


static void collect_windows_cpu_features(SystemInfo *info)
{
    char features[1536];

    if (info == NULL)
    {
        return;
    }
    features[0] = '\0';

    append_windows_feature(features, sizeof(features), 3UL, "MMX");
    append_windows_feature(features, sizeof(features), 6UL, "SSE");
    append_windows_feature(features, sizeof(features), 10UL, "SSE2");
    append_windows_feature(features, sizeof(features), 13UL, "SSE3");
    append_windows_feature(features, sizeof(features), 36UL, "SSSE3");
    append_windows_feature(features, sizeof(features), 37UL, "SSE4.1");
    append_windows_feature(features, sizeof(features), 38UL, "SSE4.2");
    append_windows_feature(features, sizeof(features), 39UL, "AVX");
    append_windows_feature(features, sizeof(features), 40UL, "AVX2");
    append_windows_feature(features, sizeof(features), 41UL, "AVX512F");
    append_windows_feature(features, sizeof(features), 29UL, "ARMv8");
    append_windows_feature(features, sizeof(features), 30UL, "ARMv8-crypto");
    append_windows_feature(features, sizeof(features), 31UL, "ARMv8-CRC32");
    append_windows_feature(features, sizeof(features), 34UL, "ARMv8.1-atomics");
    append_windows_feature(features, sizeof(features), 43UL, "ARMv8.2-DP");
    append_windows_feature(features, sizeof(features), 44UL, "ARMv8.3-JSCVT");
    append_windows_feature(features, sizeof(features), 45UL, "ARMv8.3-LRCPC");
    append_windows_feature(features, sizeof(features), 46UL, "SVE");
    append_windows_feature(features, sizeof(features), 47UL, "SVE2");
    append_windows_feature(features, sizeof(features), 48UL, "SVE2.1");
    append_windows_feature(features, sizeof(features), 49UL, "SVE-AES");
    append_windows_feature(features, sizeof(features), 50UL, "SVE-PMULL128");
    append_windows_feature(features, sizeof(features), 51UL, "SVE-BitPerm");
    append_windows_feature(features, sizeof(features), 52UL, "SVE-BF16");
    append_windows_feature(features, sizeof(features), 53UL, "SVE-EBF16");
    append_windows_feature(features, sizeof(features), 54UL, "SVE-B16B16");
    append_windows_feature(features, sizeof(features), 55UL, "SVE-SHA3");
    append_windows_feature(features, sizeof(features), 56UL, "SVE-SM4");
    append_windows_feature(features, sizeof(features), 57UL, "SVE-I8MM");
    append_windows_feature(features, sizeof(features), 58UL, "SVE-F32MM");
    append_windows_feature(features, sizeof(features), 59UL, "SVE-F64MM");
    append_windows_feature(features, sizeof(features), 60UL, "BMI2");
    append_windows_feature(features, sizeof(features), 61UL, "MOVDIR64B");
    append_windows_feature(features, sizeof(features), 62UL, "ARM-LSE2");
    append_windows_feature(features, sizeof(features), 64UL, "ARM-SHA3");
    append_windows_feature(features, sizeof(features), 65UL, "ARM-SHA512");
    append_windows_feature(features, sizeof(features), 66UL, "ARM-I8MM");
    append_windows_feature(features, sizeof(features), 67UL, "ARM-FP16");
    append_windows_feature(features, sizeof(features), 68UL, "ARM-BF16");
    append_windows_feature(features, sizeof(features), 69UL, "ARM-EBF16");
    append_windows_feature(features, sizeof(features), 70UL, "SME");
    append_windows_feature(features, sizeof(features), 71UL, "SME2");
    append_windows_feature(features, sizeof(features), 72UL, "SME2.1");
    append_windows_feature(features, sizeof(features), 73UL, "SME2.2");
    append_windows_feature(features, sizeof(features), 74UL, "SME-AES");
    append_windows_feature(features, sizeof(features), 75UL, "SME-BitPerm");
    append_windows_feature(features, sizeof(features), 76UL, "SME-F8F16MM");
    append_windows_feature(features, sizeof(features), 77UL, "SME-F8F32MM");
    append_windows_feature(features, sizeof(features), 78UL, "SME-FP8DOT2");
    append_windows_feature(features, sizeof(features), 79UL, "SME-FP8DOT4");
    append_windows_feature(features, sizeof(features), 80UL, "SME-FP8FMA");
    append_windows_feature(features, sizeof(features), 81UL, "SME-F8F32");
    append_windows_feature(features, sizeof(features), 82UL, "SME-F8F16");
    append_windows_feature(features, sizeof(features), 83UL, "SME-F16F16");
    append_windows_feature(features, sizeof(features), 84UL, "SME-B16B16");
    append_windows_feature(features, sizeof(features), 85UL, "SME-F64F64");
    append_windows_feature(features, sizeof(features), 86UL, "SME-I16I64");
    append_windows_feature(features, sizeof(features), 87UL, "SME-LUTv2");
    append_windows_feature(features, sizeof(features), 88UL, "SME-FA64");
    append_windows_feature(features, sizeof(features), 89UL, "UMONITOR");

    if (features[0] != '\0')
    {
        set_text(info->cpu_features, sizeof(info->cpu_features), features);
        set_text(info->cpu_features_source, sizeof(info->cpu_features_source),
                 "IsProcessorFeaturePresent positive results");
        set_text(info->cpu_feature_status, sizeof(info->cpu_feature_status),
                 "Positive Windows HAL feature checks only; not exhaustive");
    }
    else
    {
        set_text(info->cpu_feature_status, sizeof(info->cpu_feature_status),
                 "No listed CPU features positively reported by Windows HAL");
    }
}

#endif


/* ====================================================================
 * POSIX: kernel release and machine name
 * ==================================================================== */

#if PLAT_MAIN_HAS_UNAME
static void collect_kernel_unix(SystemInfo *info)
{
    struct utsname name;

    if (info == NULL)
    {
        return;
    }

    if (uname(&name) == 0)
    {
        set_text(info->kernel_name, sizeof(info->kernel_name), name.sysname);
        set_text(info->kernel_version, sizeof(info->kernel_version), name.release);
        set_text(info->kernel_build, sizeof(info->kernel_build), name.version);
        set_text(info->machine, sizeof(info->machine), name.machine);
        set_text(info->machine_source, sizeof(info->machine_source), "uname machine");

        /* This describes the kernel-reported machine string. It is not a
           guarantee of the physical CPU model or the process ABI. */
        if (info->os_family[0] == '\0')
        {
            set_text(info->os_family, sizeof(info->os_family), name.sysname);
        }

#if PLAT_OS != PLAT_ID_LINUX && PLAT_OS != PLAT_ID_ANDROID && \
    PLAT_OS != PLAT_ID_OHOS && !PLAT_IS_APPLE
        set_text(info->product, sizeof(info->product), name.sysname);
        set_text(info->os_version, sizeof(info->os_version), name.release);
        set_text(info->version_source, sizeof(info->version_source), "uname release");
        set_text(info->product_source, sizeof(info->product_source), "uname sysname");
#endif
    }
}
#endif


#if PLAT_MAIN_HAS_BSD_SYSCTL
/* BSD sysctlbyname helpers. String values must arrive NUL-terminated and fit
   completely; a partial value is rejected instead of being reported as valid. */
static int read_bsd_sysctl_string(const char *name, char *output, size_t size)
{
    size_t length;

    if (name == NULL || output == NULL || size < 2)
    {
        return 0;
    }

    output[0] = '\0';
    length = size;
    if (sysctlbyname(name, output, &length, NULL, 0) != 0 ||
        length == 0 || length > size || output[length - 1] != '\0')
    {
        output[0] = '\0';
        return 0;
    }
    return output[0] != '\0';
}


static int read_bsd_sysctl_int(const char *name, int *value)
{
    size_t length;

    if (name == NULL || value == NULL)
    {
        return 0;
    }

    length = sizeof(*value);
    if (sysctlbyname(name, value, &length, NULL, 0) != 0 ||
        length != sizeof(*value))
    {
        return 0;
    }
    return 1;
}


static void collect_bsd_runtime_info(SystemInfo *info)
{
    char value[256];
    int number;
    int hardware_found;

    if (info == NULL)
    {
        return;
    }

    hardware_found = 0;
    if (read_bsd_sysctl_string("kern.ostype", value, sizeof(value)))
    {
        set_text(info->os_family, sizeof(info->os_family), value);
    }
    if (read_bsd_sysctl_string("kern.osrelease", value, sizeof(value)))
    {
        set_text(info->os_version, sizeof(info->os_version), value);
        set_text(info->os_release, sizeof(info->os_release), value);
        set_text(info->version_source, sizeof(info->version_source),
                 "sysctl kern.osrelease");
        set_text(info->release_source, sizeof(info->release_source),
                 "sysctl kern.osrelease");
        join_text(info->product, sizeof(info->product),
                  info->os_family, value);
        set_text(info->product_source, sizeof(info->product_source),
                 "sysctl kern.ostype + kern.osrelease");
    }
#if PLAT_OS == PLAT_ID_FREEBSD || PLAT_OS == PLAT_ID_DRAGONFLY
    if (read_bsd_sysctl_int("kern.osreldate", &number) && number > 0)
    {
        set_unsigned_long_text(info->os_revision, sizeof(info->os_revision),
                               (unsigned long)number);
        set_text(info->revision_source, sizeof(info->revision_source),
                 "sysctl kern.osreldate");
    }
#else
    if (read_bsd_sysctl_int("kern.osrevision", &number) && number > 0)
    {
        set_unsigned_long_text(info->os_revision, sizeof(info->os_revision),
                               (unsigned long)number);
        set_text(info->revision_source, sizeof(info->revision_source),
                 "sysctl kern.osrevision");
    }
#endif
    if (read_bsd_sysctl_string("kern.version", value, sizeof(value)))
    {
        set_text(info->kernel_build, sizeof(info->kernel_build), value);
        set_text(info->build_source, sizeof(info->build_source),
                 "sysctl kern.version");
    }
    if (read_bsd_sysctl_string("hw.machine", value, sizeof(value)))
    {
        set_text(info->machine, sizeof(info->machine), value);
        set_text(info->machine_source, sizeof(info->machine_source),
                 "sysctl hw.machine");
    }
#if PLAT_OS == PLAT_ID_NETBSD
    if (read_bsd_sysctl_string("hw.machine_arch", value, sizeof(value)))
    {
        set_text(info->native_platform_name, sizeof(info->native_platform_name), value);
    }
#endif
    if (read_bsd_sysctl_string("hw.model", value, sizeof(value)))
    {
        set_text(info->model, sizeof(info->model), value);
        set_text(info->cpu_model, sizeof(info->cpu_model), value);
        set_text(info->cpu_source, sizeof(info->cpu_source), "sysctl hw.model");
        hardware_found = 1;
    }
    if (read_bsd_sysctl_string("hw.vendor", value, sizeof(value)))
    {
        set_text(info->manufacturer, sizeof(info->manufacturer), value);
        hardware_found = 1;
    }
    if (read_bsd_sysctl_string("hw.product", value, sizeof(value)))
    {
        set_text(info->device_product, sizeof(info->device_product), value);
        hardware_found = 1;
    }
    if (read_bsd_sysctl_string("hw.version", value, sizeof(value)))
    {
        set_text(info->board_revision, sizeof(info->board_revision), value);
        hardware_found = 1;
    }

    if (read_bsd_sysctl_int("hw.ncpuonline", &number) && number > 0)
    {
        set_unsigned_long_text(info->logical_cpu_count,
                               sizeof(info->logical_cpu_count),
                               (unsigned long)number);
        set_text(info->processor_count_source,
                 sizeof(info->processor_count_source), "sysctl hw.ncpuonline");
    }
    if (read_bsd_sysctl_int("hw.ncpu", &number) && number > 0)
    {
        set_unsigned_long_text(info->configured_cpu_count,
                               sizeof(info->configured_cpu_count),
                               (unsigned long)number);
        if (strcmp(info->processor_count_source, "Unknown") == 0)
        {
            set_text(info->processor_count_source,
                     sizeof(info->processor_count_source), "sysctl hw.ncpu");
        }
    }
    if (read_bsd_sysctl_int("hw.pagesize", &number) && number > 0)
    {
        info->page_size = (unsigned long)number;
    }

    if (hardware_found)
    {
        set_text(info->hardware_source, sizeof(info->hardware_source),
                 "BSD sysctl hardware properties");
        set_text(info->hardware_status, sizeof(info->hardware_status),
                 "Available BSD sysctl hardware properties read");
    }
    else
    {
        set_text(info->hardware_status, sizeof(info->hardware_status),
                 "No BSD sysctl hardware identity fields available");
    }
    set_text(info->runtime_status, sizeof(info->runtime_status),
             "uname, BSD sysctl, sysconf and page-size queries attempted");
}
#endif



#if PLAT_OS == PLAT_ID_AIX
/* AIX exposes a read-only system configuration record. Its width is the
   hardware's maximum data-word width, not the current process pointer size. */
static void collect_aix_runtime_info(SystemInfo *info)
{
    char text[128];

    if (info == NULL)
    {
        return;
    }

    set_text(info->os_family, sizeof(info->os_family), "AIX");
    set_text(info->product, sizeof(info->product), "IBM AIX");
    set_text(info->product_source, sizeof(info->product_source),
             "AIX uname/system configuration");

    if (_system_configuration.width == 32 ||
        _system_configuration.width == 64)
    {
        sprintf(text, "%d-bit hardware data-word capability",
                _system_configuration.width);
        set_text(info->native_platform_name,
                 sizeof(info->native_platform_name), text);
    }

    if (_system_configuration.ncpus > 0)
    {
        set_unsigned_long_text(info->logical_cpu_count,
                               sizeof(info->logical_cpu_count),
                               (unsigned long)_system_configuration.ncpus);
        set_text(info->processor_count_source,
                 sizeof(info->processor_count_source),
                 "AIX _system_configuration.ncpus");
    }

    sprintf(text, "architecture=%d implementation=%d version=%d width=%d",
            _system_configuration.architecture,
            _system_configuration.implementation,
            _system_configuration.version,
            _system_configuration.width);
    set_text(info->cpu_identifier, sizeof(info->cpu_identifier), text);
    set_text(info->cpu_source, sizeof(info->cpu_source),
             "AIX sys/systemcfg.h _system_configuration");
    set_text(info->cpu_vendor, sizeof(info->cpu_vendor), "IBM");
    set_text(info->cpu_family, sizeof(info->cpu_family), "POWER family");
    set_text(info->cpu_metadata_status, sizeof(info->cpu_metadata_status),
             "AIX system configuration fields queried; model code is numeric");
    set_text(info->runtime_status, sizeof(info->runtime_status),
             "AIX uname, sysconf and system configuration queried");
}
#endif


#if PLAT_OS == PLAT_ID_HPUX
/* HP-UX pstat provides the kernel page size and CPU/system metadata that are
   not present in the portable utsname structure. */
static void collect_hpux_runtime_info(SystemInfo *info)
{
    struct pst_static static_info;
    char text[96];

    if (info == NULL)
    {
        return;
    }

    set_text(info->os_family, sizeof(info->os_family), "HP-UX");
    set_text(info->product, sizeof(info->product), "Hewlett-Packard HP-UX");
    set_text(info->product_source, sizeof(info->product_source),
             "HP-UX uname and pstat");

    if (pstat_getstatic(&static_info, sizeof(static_info), (size_t)1, 0) == 1)
    {
        if (static_info.page_size > 0)
        {
            info->page_size = (unsigned long)static_info.page_size;
        }
        sprintf(text, "%ld pages of physical memory",
                (long)static_info.physical_memory);
        set_text(info->hardware_status, sizeof(info->hardware_status), text);
    }

#ifdef _SC_CPU_VERSION
    {
        long cpu_version;
        cpu_version = sysconf(_SC_CPU_VERSION);
        if (cpu_version >= 0L)
        {
        sprintf(text, "HP-UX CPU architecture code %ld", cpu_version);
        set_text(info->cpu_identifier, sizeof(info->cpu_identifier), text);
        set_text(info->cpu_vendor, sizeof(info->cpu_vendor),
                 "Hewlett-Packard");
        set_text(info->cpu_source, sizeof(info->cpu_source),
                 "sysconf(_SC_CPU_VERSION)");
        }
    }
#endif

#if defined(_SC_HW_32_64_CAPABLE) && \
    defined(_SYSTEM_SUPPORTS_ILP32OS) && defined(_SYSTEM_SUPPORTS_LP64OS)
    {
        long hardware_modes;
        hardware_modes = sysconf(_SC_HW_32_64_CAPABLE);
        if (hardware_modes >= 0L)
        {
            set_text(info->architecture_32_name,
                     sizeof(info->architecture_32_name),
                     _SYSTEM_SUPPORTS_ILP32OS(hardware_modes) ?
                     "Supported by hardware/kernel" : "Not reported as supported");
            set_text(info->architecture_64_name,
                     sizeof(info->architecture_64_name),
                     _SYSTEM_SUPPORTS_LP64OS(hardware_modes) ?
                     "Supported by hardware/kernel" : "Not reported as supported");
        }
    }
#endif

    set_text(info->runtime_status, sizeof(info->runtime_status),
             "HP-UX uname, pstat and available sysconf processor queries attempted");
}
#endif


#if PLAT_OS == PLAT_ID_QNX
/* QNX's system page contains the BSP-provided CPU inventory. The cpuinfo
   name is an offset into the system-page strings table, not a standalone
   pointer; validate the offset against total_size before using it. */
static void collect_qnx_runtime_info(SystemInfo *info)
{
    const struct cpuinfo_entry *cpu_entries;
    const char *strings;
    const char *name_text;
    const char *name_end;
    size_t strings_size;
    size_t name_offset;
    size_t name_length;
    char text[64];

    if (info == NULL)
    {
        return;
    }

    set_text(info->os_family, sizeof(info->os_family), "QNX");
    set_text(info->product, sizeof(info->product), "QNX Neutrino");
    set_text(info->product_source, sizeof(info->product_source),
             "QNX system identity and system page");
    set_text(info->kernel_name, sizeof(info->kernel_name), "QNX Neutrino procnto");

    if (_syspage_ptr != NULL && _syspage_ptr->num_cpu > 0)
    {
        set_unsigned_long_text(info->logical_cpu_count,
                               sizeof(info->logical_cpu_count),
                               (unsigned long)_syspage_ptr->num_cpu);
        set_text(info->processor_count_source,
                 sizeof(info->processor_count_source),
                 "QNX syspage_entry.num_cpu");

        cpu_entries = SYSPAGE_ENTRY(cpuinfo);
        strings = SYSPAGE_ENTRY(strings);
        if (cpu_entries != NULL)
        {
            sprintf(text, "QNX CPU type code %lu flags 0x%lX",
                    (unsigned long)cpu_entries[0].cpu,
                    (unsigned long)cpu_entries[0].flags);
            set_text(info->cpu_identifier, sizeof(info->cpu_identifier), text);
            set_text(info->cpu_source, sizeof(info->cpu_source),
                     "QNX sys/syspage.h cpuinfo entry");
            set_text(info->cpu_feature_masks, sizeof(info->cpu_feature_masks),
                     text);
            set_text(info->cpu_feature_masks_source,
                     sizeof(info->cpu_feature_masks_source),
                     "QNX cpuinfo flags (architecture-specific bit definitions)");
            if (strings != NULL)
            {
                /* The cpuinfo name is an offset into the strings section.
                   Bound the search by that section's own size, not merely
                   by total_size (which also includes unrelated syspage data). */
                name_offset = (size_t)cpu_entries[0].name;
                strings_size = (size_t)_syspage_ptr->strings.entry_size;
                if (name_offset < strings_size)
                {
                    name_text = strings + name_offset;
                    name_length = strings_size - name_offset;
                    name_end = (const char *)memchr(name_text, '\0',
                                                    name_length);
                    if (name_end != NULL)
                    {
                        name_length = (size_t)(name_end - name_text);
                        set_text_span(info->cpu_model,
                                      sizeof(info->cpu_model),
                                      name_text, name_length);
                        set_text_span(info->model, sizeof(info->model),
                                      name_text, name_length);
                    }
                }
            }
        }
    }
    set_text(info->runtime_status, sizeof(info->runtime_status),
             "QNX uname and system-page CPU inventory queried");
}
#endif


#if PLAT_OS == PLAT_ID_ZOS
/* uname() retains compatibility naming on some z/OS levels. __osname()
   returns the true operating-system identity and release information. */
static void collect_zos_runtime_info(SystemInfo *info)
{
    struct utsname true_name;

    if (info == NULL)
    {
        return;
    }

    /* IBM documents a non-negative return value on success and -1 on failure. */
    if (__osname(&true_name) >= 0)
    {
        set_text(info->os_family, sizeof(info->os_family), true_name.sysname);
        set_text(info->product, sizeof(info->product), true_name.sysname);
        set_text(info->os_release, sizeof(info->os_release), true_name.release);
        set_text(info->os_version, sizeof(info->os_version), true_name.release);
        set_text(info->os_build, sizeof(info->os_build), true_name.version);
        set_text(info->machine, sizeof(info->machine), true_name.machine);
        set_text(info->product_source, sizeof(info->product_source),
                 "IBM z/OS __osname()");
        set_text(info->version_source, sizeof(info->version_source),
                 "IBM z/OS __osname().release");
        set_text(info->build_source, sizeof(info->build_source),
                 "IBM z/OS __osname().version");
        set_text(info->machine_source, sizeof(info->machine_source),
                 "IBM z/OS __osname().machine");
        set_text(info->runtime_status, sizeof(info->runtime_status),
                 "z/OS true system identity obtained with __osname()");
    }
    else
    {
        set_text(info->runtime_status, sizeof(info->runtime_status),
                 "z/OS __osname() failed; generic uname data retained");
    }
}
#endif


#if PLAT_OS == PLAT_ID_IBMI
#if defined(PLAT_MAIN_USE_IBMI_QWCRSVAL)
/*
 * QWCRSVAL returns a count, an array of offsets, then variable-length value
 * records.  Parse only after validating every offset and length against the
 * receiver buffer.  QMODEL identifies the system model; QPRCFEAT identifies
 * the processor feature code.  We intentionally do not request QSRLNBR or
 * other unique device identifiers.
 */
static void collect_ibmi_system_values(SystemInfo *info)
{
    unsigned char receiver[96];
    char names[20];
    PlatIbmiErrorCode error_code;
    int value_count;
    int offsets[2];
    int table_offset;
    int data_length;
    int i;
    char *table;
    char value_name[11];
    size_t value_length;
    int found_model;
    int found_processor;

    if (info == NULL || sizeof(int) != 4U)
    {
        return;
    }

    memset(receiver, 0, sizeof(receiver));
    memset(&error_code, 0, sizeof(error_code));
    error_code.bytes_provided = (int)sizeof(error_code);
    memset(names, ' ', sizeof(names));
    memcpy(names, "QMODEL", 6U);
    memcpy(names + 10, "QPRCFEAT", 8U);

    QWCRSVAL(receiver, (int)sizeof(receiver), 2, names, &error_code);
    if (error_code.bytes_available != 0)
    {
        set_text(info->runtime_status, sizeof(info->runtime_status),
                 "IBM i QWCRSVAL returned an API error; uname data retained");
        return;
    }

    memcpy(&value_count, receiver, sizeof(value_count));
    if (value_count < 0 || value_count > 2)
    {
        set_text(info->runtime_status, sizeof(info->runtime_status),
                 "IBM i QWCRSVAL returned an invalid record count");
        return;
    }

    found_model = 0;
    found_processor = 0;
    for (i = 0; i < value_count; i++)
    {
        memcpy(&offsets[i], receiver + 4 + (size_t)i * sizeof(int),
               sizeof(int));
        table_offset = offsets[i];
        if (table_offset < 0 ||
            (size_t)table_offset > sizeof(receiver) - 16U)
        {
            note_text_truncation();
            continue;
        }

        table = (char *)receiver + (size_t)table_offset;
        memcpy(value_name, table, 10U);
        value_name[10] = '\0';
        if (table[10] != 'C' || table[11] != ' ')
        {
            continue;
        }

        memcpy(&data_length, table + 12, sizeof(data_length));
        if (data_length < 0 ||
            (size_t)data_length > sizeof(receiver) -
                                   ((size_t)table_offset + 16U))
        {
            note_text_truncation();
            continue;
        }

        value_length = (size_t)data_length;
        while (value_length > 0U && table[16U + value_length - 1U] == ' ')
        {
            value_length--;
        }

        if (strncmp(value_name, "QMODEL", 6U) == 0)
        {
            set_text_span(info->model, sizeof(info->model),
                          table + 16, value_length);
            set_text_span(info->device, sizeof(info->device),
                          table + 16, value_length);
            set_text(info->hardware_source, sizeof(info->hardware_source),
                     "IBM i QWCRSVAL(QMODEL)");
            found_model = 1;
        }
        else if (strncmp(value_name, "QPRCFEAT", 8U) == 0)
        {
            set_text_span(info->cpu_feature_code, sizeof(info->cpu_feature_code),
                          table + 16, value_length);
            set_text(info->cpu_source, sizeof(info->cpu_source),
                     "IBM i QWCRSVAL(QPRCFEAT)");
            found_processor = 1;
        }
    }

    if (found_model || found_processor)
    {
        set_text(info->runtime_status, sizeof(info->runtime_status),
                 "IBM i uname and QWCRSVAL hardware identity queries completed");
    }
    else
    {
        set_text(info->runtime_status, sizeof(info->runtime_status),
                 "IBM i QWCRSVAL completed but returned no requested values");
    }
}
#endif

/* IBM i's POSIX uname identifies the OS release and build.  Optional
   QWCRSVAL enriches the system model and processor feature identification. */
static void collect_ibmi_runtime_info(SystemInfo *info)
{
    if (info == NULL)
    {
        return;
    }
    set_text(info->os_family, sizeof(info->os_family), "IBM i");
    set_text(info->product, sizeof(info->product), "IBM i");
    set_text(info->product_source, sizeof(info->product_source),
             "IBM i uname");
    if (info->kernel_version[0] != '\0' &&
        strcmp(info->kernel_version, "Unknown") != 0)
    {
        set_text(info->os_release, sizeof(info->os_release), info->kernel_version);
        set_text(info->os_version, sizeof(info->os_version), info->kernel_version);
        set_text(info->version_source, sizeof(info->version_source),
                 "IBM i uname release");
    }
    if (info->kernel_build[0] != '\0' &&
        strcmp(info->kernel_build, "Unknown") != 0)
    {
        set_text(info->os_build, sizeof(info->os_build), info->kernel_build);
        set_text(info->build_source, sizeof(info->build_source),
                 "IBM i uname version");
    }
#if defined(PLAT_MAIN_USE_IBMI_QWCRSVAL)
    collect_ibmi_system_values(info);
#else
    set_text(info->runtime_status, sizeof(info->runtime_status),
             "IBM i uname identity queried; define PLAT_MAIN_USE_IBMI_QWCRSVAL and link QWCRSVAL for model/processor feature details");
#endif
}
#endif


#if PLAT_OS == PLAT_ID_OHOS && defined(PLAT_MAIN_USE_OHOS_SYSPARA)
static int read_ohos_parameter(const char *key, char *output, size_t size)
{
    int result;

    if (key == NULL || output == NULL || size == 0 || size > 0xFFFFFFFFUL)
    {
        return 0;
    }
    output[0] = '\0';
    result = GetParameter(key, "", output, (unsigned int)size);
    if (result <= 0)
    {
        output[0] = '\0';
        return 0;
    }
    output[size - 1] = '\0';
    return output[0] != '\0';
}

static void collect_ohos_runtime_info(SystemInfo *info)
{
    char value[192];

    if (info == NULL)
    {
        return;
    }

    if (read_ohos_parameter("const.ohos.fullname", value, sizeof(value)))
    {
        set_text(info->product, sizeof(info->product), value);
        set_text(info->os_version, sizeof(info->os_version), value);
        set_text(info->product_source, sizeof(info->product_source),
                 "OpenHarmony syspara const.ohos.fullname");
        set_text(info->version_source, sizeof(info->version_source),
                 "OpenHarmony syspara const.ohos.fullname");
    }
    if (read_ohos_parameter("const.product.model", value, sizeof(value)))
    {
        set_text(info->model, sizeof(info->model), value);
    }
    if (read_ohos_parameter("const.product.brand", value, sizeof(value)))
    {
        set_text(info->brand, sizeof(info->brand), value);
    }
    if (read_ohos_parameter("const.product.manufacturer", value, sizeof(value)))
    {
        set_text(info->manufacturer, sizeof(info->manufacturer), value);
    }
    set_text(info->runtime_status, sizeof(info->runtime_status),
             "OpenHarmony syspara queries attempted (optional inner-kits build)");
}
#endif

#if PLAT_OS == PLAT_ID_HAIKU
/* Haiku's public get_system_info() API supplies kernel identity, CPU count,
   and system memory-page metadata independently of uname(). */
static void collect_haiku_runtime_info(SystemInfo *info)
{
    system_info haiku_info;
    char text[96];

    if (info == NULL)
    {
        return;
    }

    if (get_system_info(&haiku_info) != B_OK)
    {
        set_text(info->runtime_status, sizeof(info->runtime_status),
                 "Haiku get_system_info() failed; uname data retained");
        return;
    }

    set_text(info->os_family, sizeof(info->os_family), "Haiku");
    set_text(info->product, sizeof(info->product), "Haiku");
    set_text(info->product_source, sizeof(info->product_source),
             "Haiku get_system_info()");
    if (haiku_info.kernel_name[0] != '\0')
    {
        set_text(info->kernel_name, sizeof(info->kernel_name),
                 haiku_info.kernel_name);
    }
    if (haiku_info.kernel_build_date[0] != '\0' ||
        haiku_info.kernel_build_time[0] != '\0')
    {
        join_text(text, sizeof(text), haiku_info.kernel_build_date,
                  haiku_info.kernel_build_time);
        set_text(info->kernel_build, sizeof(info->kernel_build), text);
        set_text(info->build_source, sizeof(info->build_source),
                 "Haiku get_system_info() kernel build date/time");
    }
    if (haiku_info.cpu_count > 0U)
    {
        set_unsigned_long_text(info->logical_cpu_count,
                               sizeof(info->logical_cpu_count),
                               (unsigned long)haiku_info.cpu_count);
        set_text(info->processor_count_source,
                 sizeof(info->processor_count_source),
                 "Haiku get_system_info().cpu_count");
    }
    if (B_PAGE_SIZE > 0)
    {
        info->page_size = (unsigned long)B_PAGE_SIZE;
    }

    sprintf(text, "Haiku ABI %lu", (unsigned long)haiku_info.abi);
    set_text(info->runtime_api, sizeof(info->runtime_api), text);
    set_text(info->version_source, sizeof(info->version_source),
             "Haiku get_system_info() kernel metadata");
    set_text(info->runtime_status, sizeof(info->runtime_status),
             "Haiku get_system_info() succeeded; kernel and CPU metadata queried");
}
#endif


#if PLAT_OS == PLAT_ID_OPENVMS
/* LIB$GETSYI is the RTL's synchronous, single-item wrapper around $GETSYI.
   It avoids hand-building the 32-bit/64-bit item-list layouts. */
static int read_openvms_string_item(int item_code,
                                    char *output, size_t output_size)
{
    struct dsc$descriptor_s descriptor;
    unsigned short returned_length;
    unsigned int status;
    size_t length;

    if (output == NULL || output_size < 2 || output_size > 65535UL)
    {
        return 0;
    }

    output[0] = '\0';
    returned_length = 0;
    descriptor.dsc$w_length = (unsigned short)(output_size - 1);
    descriptor.dsc$b_dtype = DSC$K_DTYPE_T;
    descriptor.dsc$b_class = DSC$K_CLASS_S;
    descriptor.dsc$a_pointer = output;

    status = lib$getsyi(&item_code, 0, &descriptor,
                        &returned_length, 0, 0);
    if ((status & 1U) == 0U)
    {
        output[0] = '\0';
        return 0;
    }

    length = (size_t)returned_length;
    if (length >= output_size)
    {
        length = output_size - 1;
        note_text_truncation();
    }
    while (length > 0 && output[length - 1] == ' ')
    {
        length--;
    }
    output[length] = '\0';
    return length > 0;
}


static int read_openvms_long_item(int item_code, unsigned long *output)
{
    unsigned int value;
    unsigned int status;

    if (output == NULL)
    {
        return 0;
    }

    value = 0U;
    status = lib$getsyi(&item_code, &value, 0, 0, 0, 0);
    if ((status & 1U) == 0U)
    {
        return 0;
    }

    *output = (unsigned long)value;
    return 1;
}


static void collect_openvms_runtime_info(SystemInfo *info)
{
    char value[128];
    unsigned long cpu_count;
    unsigned long hardware_model;
    unsigned int successful_queries;

    if (info == NULL)
    {
        return;
    }

    set_text(info->os_family, sizeof(info->os_family), "OpenVMS");
    set_text(info->product, sizeof(info->product), "OpenVMS");
    set_text(info->kernel_name, sizeof(info->kernel_name), "OpenVMS executive");
    set_text(info->product_source, sizeof(info->product_source),
             "OpenVMS LIB$GETSYI / $GETSYI");
    successful_queries = 0U;

#ifdef SYI$_VERSION
    if (read_openvms_string_item(SYI$_VERSION, value, sizeof(value)))
    {
        set_text(info->os_version, sizeof(info->os_version), value);
        set_text(info->os_release, sizeof(info->os_release), value);
        set_text(info->kernel_version, sizeof(info->kernel_version), value);
        set_text(info->version_source, sizeof(info->version_source),
                 "LIB$GETSYI(SYI$_VERSION)");
        successful_queries++;
    }
#endif

#ifdef SYI$_ARCH_NAME
    if (read_openvms_string_item(SYI$_ARCH_NAME, value, sizeof(value)))
    {
        set_text(info->machine, sizeof(info->machine), value);
        set_text(info->machine_source, sizeof(info->machine_source),
                 "LIB$GETSYI(SYI$_ARCH_NAME)");
        successful_queries++;
    }
#endif

#ifdef SYI$_HW_NAME
    if (read_openvms_string_item(SYI$_HW_NAME, value, sizeof(value)))
    {
        set_text(info->model, sizeof(info->model), value);
        set_text(info->device, sizeof(info->device), value);
        set_text(info->hardware_source, sizeof(info->hardware_source),
                 "LIB$GETSYI(SYI$_HW_NAME)");
        successful_queries++;
    }
#endif

#ifdef SYI$_ACTIVECPU_CNT
    if (read_openvms_long_item(SYI$_ACTIVECPU_CNT, &cpu_count) &&
        cpu_count > 0UL)
    {
        set_unsigned_long_text(info->logical_cpu_count,
                               sizeof(info->logical_cpu_count), cpu_count);
        set_text(info->processor_count_source,
                 sizeof(info->processor_count_source),
                 "LIB$GETSYI(SYI$_ACTIVECPU_CNT)");
        successful_queries++;
    }
#else
    cpu_count = 0UL;
#endif

#ifdef SYI$_HW_MODEL
    if (read_openvms_long_item(SYI$_HW_MODEL, &hardware_model))
    {
        set_unsigned_long_text(info->hardware_model_code,
                               sizeof(info->hardware_model_code), hardware_model);
        set_text(info->hardware_source, sizeof(info->hardware_source),
                 "LIB$GETSYI(SYI$_HW_MODEL)");
        successful_queries++;
    }
#else
    hardware_model = 0UL;
#endif

    if (successful_queries > 0U)
    {
        set_text(info->runtime_status, sizeof(info->runtime_status),
                 "OpenVMS LIB$GETSYI returned one or more system identity values");
    }
    else
    {
        set_text(info->runtime_status, sizeof(info->runtime_status),
                 "OpenVMS LIB$GETSYI was available but no requested identity values were returned");
    }
}
#endif


#if PLAT_OS == PLAT_ID_SOLARIS
/* Solaris sysinfo(2) exposes the executable ISA list and the 32/64-bit
   instruction-set names independently of the architecture of this process. */
static int collect_solaris_sysinfo_value(int command, char *output, size_t size)
{
    long result;

    if (output == NULL || size < 2 || size > (size_t)LONG_MAX)
    {
        return 0;
    }

    output[0] = '\0';
    result = sysinfo(command, output, (long)size);
    if (result < 0)
    {
        output[0] = '\0';
        return 0;
    }
    output[size - 1] = '\0';
    return output[0] != '\0';
}


static void collect_solaris_runtime_info(SystemInfo *info)
{
    char value[192];

    if (info == NULL)
    {
        return;
    }

#ifdef SI_ISALIST
    if (collect_solaris_sysinfo_value(SI_ISALIST, value, sizeof(value)))
    {
        set_text(info->available_instruction_sets,
                 sizeof(info->available_instruction_sets), value);
    }
#endif
#ifdef SI_ARCHITECTURE_32
    if (collect_solaris_sysinfo_value(SI_ARCHITECTURE_32, value, sizeof(value)))
    {
        set_text(info->architecture_32_name,
                 sizeof(info->architecture_32_name), value);
    }
#endif
#ifdef SI_ARCHITECTURE_64
    if (collect_solaris_sysinfo_value(SI_ARCHITECTURE_64, value, sizeof(value)))
    {
        set_text(info->architecture_64_name,
                 sizeof(info->architecture_64_name), value);
    }
#endif
#ifdef SI_PLATFORM
    if (collect_solaris_sysinfo_value(SI_PLATFORM, value, sizeof(value)))
    {
        set_text(info->native_platform_name,
                 sizeof(info->native_platform_name), value);
    }
#endif
}
#endif


/* ====================================================================
 * Linux: parse os-release without executing or sourcing the file
 * ==================================================================== */

#if PLAT_OS == PLAT_ID_LINUX

#define OS_RELEASE_NOT_FOUND 0
#define OS_RELEASE_OK        1
#define OS_RELEASE_ERROR    -1
#define OS_RELEASE_LINE_OK   1
#define OS_RELEASE_LINE_EOF  0
#define OS_RELEASE_LINE_ERR -1
#define OS_RELEASE_LINE_LONG 2
#define OS_RELEASE_LINE_MALFORMED 3


/* Reads one complete line, discarding a line that exceeds the buffer. */
static int read_text_line(FILE *file, char *buffer, size_t size)
{
    size_t used;
    int ch;
    int got_character;
    int too_long;
    int malformed;

    if (file == NULL || buffer == NULL || size == 0)
    {
        return OS_RELEASE_LINE_ERR;
    }

    used = 0;
    got_character = 0;
    too_long = 0;
    malformed = 0;

    for (;;)
    {
        ch = fgetc(file);
        if (ch == EOF)
        {
            if (ferror(file))
            {
                buffer[0] = '\0';
                return OS_RELEASE_LINE_ERR;
            }
            if (!got_character)
            {
                buffer[0] = '\0';
                return OS_RELEASE_LINE_EOF;
            }
            break;
        }

        got_character = 1;
        if (ch == '\0')
        {
            malformed = 1;
            continue;
        }
        if (ch == '\n')
        {
            break;
        }

        if (used < size - 1)
        {
            buffer[used] = (char)ch;
            used++;
        }
        else
        {
            too_long = 1;
        }
    }

    if (used > 0 && buffer[used - 1] == '\r')
    {
        used--;
    }
    buffer[used] = '\0';

    if (malformed)
    {
        return OS_RELEASE_LINE_MALFORMED;
    }
    if (too_long)
    {
        return OS_RELEASE_LINE_LONG;
    }
    return OS_RELEASE_LINE_OK;
}


/*
 * Decodes one os-release assignment value using a bounded subset of
 * shell-style quoting. No shell is invoked and no variable, command, or
 * arithmetic expansion is ever performed.
 * Returns 0 on a complete value, 1 when the destination is too small,
 * and -1 on malformed input/arguments. A truncated value is discarded.
 */
static int decode_os_release_value(const char *raw, char *output, size_t size)
{
    const char *p;
    char quote;
    size_t used;
    int closed_quote;
    int truncated;

    if (raw == NULL || output == NULL || size == 0)
    {
        return -1;
    }

    output[0] = '\0';
    p = raw;
    used = 0;
    truncated = 0;

    while (*p == ' ' || *p == '\t')
    {
        p++;
    }

    if (*p == '\'' || *p == '"')
    {
        quote = *p;
        p++;
        closed_quote = 0;

        while (*p != '\0')
        {
            if (*p == quote)
            {
                closed_quote = 1;
                p++;
                break;
            }

            /* In double quotes, shell-style escaping removes the backslash
               only before $, ", backtick, or another backslash. In single
               quotes a backslash remains a literal character. */
            if (quote == '"' && *p == '\\' && p[1] != '\0' &&
                (p[1] == '$' || p[1] == '"' || p[1] == '\\' || p[1] == '`'))
            {
                p++;
            }

            if (used < size - 1)
            {
                output[used] = *p;
                used++;
            }
            else
            {
                truncated = 1;
            }
            p++;
        }

        if (!closed_quote)
        {
            output[0] = '\0';
            return -1;
        }

        if (*p != '\0')
        {
            /* A comment after a quoted value must be separated by whitespace.
               Adjacent text would be shell-style token concatenation, which
               os-release explicitly does not support. */
            if (*p != ' ' && *p != '\t')
            {
                output[0] = '\0';
                return -1;
            }
            while (*p == ' ' || *p == '\t')
            {
                p++;
            }
            if (*p != '\0' && *p != '#')
            {
                output[0] = '\0';
                return -1;
            }
        }
    }
    else
    {
        while (*p != '\0')
        {
            if (*p == '\\' && p[1] != '\0')
            {
                p++;
                if (used < size - 1)
                {
                    output[used] = *p;
                    used++;
                }
                else
                {
                    truncated = 1;
                }
                p++;
                continue;
            }

            if (*p == ' ' || *p == '\t')
            {
                while (*p == ' ' || *p == '\t')
                {
                    p++;
                }
                if (*p != '\0' && *p != '#')
                {
                    output[0] = '\0';
                    return -1;
                }
                break;
            }

            if (used < size - 1)
            {
                output[used] = *p;
                used++;
            }
            else
            {
                truncated = 1;
            }
            p++;
        }
    }

    if (truncated)
    {
        output[0] = '\0';
        return 1;
    }

    output[used] = '\0';
    return 0;
}


typedef struct
{
    char pretty_name[160];
    char name[96];
    char id[64];
    char id_like[128];
    char version[96];
    char version_id[64];
    char version_codename[64];
    char ubuntu_codename[64];
    char variant[96];
    char variant_id[64];
    char build_id[64];
    char image_id[64];
    char image_version[96];
    char release_type[64];
    char release_type_id[64];
    char cpe_name[160];
    int truncated_value;
    int malformed_value;
} OsReleaseInfo;


static void store_os_release_value(const char *raw, char *output,
                                   size_t output_size, int *truncated,
                                   int *malformed)
{
    char temporary[256];
    int result;

    if (raw == NULL || output == NULL || output_size == 0)
    {
        return;
    }

    /* Decode into a temporary buffer first. A malformed or oversized later
       duplicate assignment must not erase an earlier valid value. */
    result = decode_os_release_value(raw, temporary, sizeof(temporary));
    if (result == 0)
    {
        if (strlen(temporary) >= output_size)
        {
            if (truncated != NULL)
            {
                *truncated = 1;
            }
            return;
        }
        set_text(output, output_size, temporary);
    }
    else if (result == 1 && truncated != NULL)
    {
        *truncated = 1;
    }
    else if (result < 0 && malformed != NULL)
    {
        *malformed = 1;
    }
}


/* A long line is a metadata truncation only when it starts with a key this
   collector actually consumes. Long comments and unknown assignments are
   ignored without falsely claiming that a relevant OS value was lost. */
static int is_os_release_key_of_interest(const char *line)
{
    char key[40];
    size_t used;
    const char *p;

    if (line == NULL)
    {
        return 0;
    }

    p = line;
    while (*p == ' ' || *p == '\t')
    {
        p++;
    }
    if (*p == '\0' || *p == '#')
    {
        return 0;
    }

    used = 0;
    while (*p != '\0' && *p != '=' && used < sizeof(key) - 1)
    {
        key[used++] = *p++;
    }
    key[used] = '\0';
    if (*p != '=')
    {
        return 0;
    }

    return strcmp(key, "PRETTY_NAME") == 0 || strcmp(key, "NAME") == 0 ||
           strcmp(key, "ID") == 0 || strcmp(key, "ID_LIKE") == 0 ||
           strcmp(key, "VERSION") == 0 || strcmp(key, "VERSION_ID") == 0 ||
           strcmp(key, "VERSION_CODENAME") == 0 ||
           strcmp(key, "UBUNTU_CODENAME") == 0 ||
           strcmp(key, "VARIANT") == 0 || strcmp(key, "VARIANT_ID") == 0 ||
           strcmp(key, "BUILD_ID") == 0 || strcmp(key, "IMAGE_ID") == 0 ||
           strcmp(key, "IMAGE_VERSION") == 0 ||
           strcmp(key, "RELEASE_TYPE") == 0 ||
           strcmp(key, "RELEASE_TYPE_ID") == 0 || strcmp(key, "CPE_NAME") == 0;
}


/*
 * Return values:
 *   OS_RELEASE_OK          file was read successfully
 *   OS_RELEASE_NOT_FOUND   path does not exist (fallback may be attempted)
 *   OS_RELEASE_ERROR       another open/read/close error occurred
 */
static int read_os_release_file(const char *path, OsReleaseInfo *data)
{
    FILE *file;
    char line[1024] = "";
    char *key;
    char *value;
    int line_status;
    int read_ok;

    if (path == NULL || data == NULL)
    {
        return OS_RELEASE_ERROR;
    }

    memset(data, 0, sizeof(*data));
    errno = 0;
    file = fopen(path, "r");
    if (file == NULL)
    {
        if (errno == ENOENT || errno == ENOTDIR)
        {
            return OS_RELEASE_NOT_FOUND;
        }
        return OS_RELEASE_ERROR;
    }

    read_ok = 1;
    for (;;)
    {
        line_status = read_text_line(file, line, sizeof(line));
        if (line_status == OS_RELEASE_LINE_EOF)
        {
            break;
        }
        if (line_status == OS_RELEASE_LINE_ERR)
        {
            read_ok = 0;
            break;
        }
        if (line_status == OS_RELEASE_LINE_LONG ||
            line_status == OS_RELEASE_LINE_MALFORMED)
        {
            if (is_os_release_key_of_interest(line))
            {
                if (line_status == OS_RELEASE_LINE_LONG)
                {
                    data->truncated_value = 1;
                }
                else
                {
                    data->malformed_value = 1;
                }
            }
            continue;
        }

        key = line;
        while (*key == ' ' || *key == '\t')
        {
            key++;
        }
        if (*key == '\0' || *key == '#')
        {
            continue;
        }

        value = strchr(key, '=');
        if (value == NULL)
        {
            continue;
        }
        *value = '\0';
        value++;

        if (strcmp(key, "PRETTY_NAME") == 0)
        {
            store_os_release_value(value, data->pretty_name,
                                   sizeof(data->pretty_name), &data->truncated_value, &data->malformed_value);
        }
        else if (strcmp(key, "NAME") == 0)
        {
            store_os_release_value(value, data->name,
                                   sizeof(data->name), &data->truncated_value, &data->malformed_value);
        }
        else if (strcmp(key, "ID") == 0)
        {
            store_os_release_value(value, data->id,
                                   sizeof(data->id), &data->truncated_value, &data->malformed_value);
        }
        else if (strcmp(key, "ID_LIKE") == 0)
        {
            store_os_release_value(value, data->id_like,
                                   sizeof(data->id_like), &data->truncated_value, &data->malformed_value);
        }
        else if (strcmp(key, "VERSION") == 0)
        {
            store_os_release_value(value, data->version,
                                   sizeof(data->version), &data->truncated_value, &data->malformed_value);
        }
        else if (strcmp(key, "VERSION_ID") == 0)
        {
            store_os_release_value(value, data->version_id,
                                   sizeof(data->version_id), &data->truncated_value, &data->malformed_value);
        }
        else if (strcmp(key, "VERSION_CODENAME") == 0)
        {
            store_os_release_value(value, data->version_codename,
                                   sizeof(data->version_codename), &data->truncated_value, &data->malformed_value);
        }
        else if (strcmp(key, "UBUNTU_CODENAME") == 0)
        {
            store_os_release_value(value, data->ubuntu_codename,
                                   sizeof(data->ubuntu_codename), &data->truncated_value, &data->malformed_value);
        }
        else if (strcmp(key, "VARIANT") == 0)
        {
            store_os_release_value(value, data->variant,
                                   sizeof(data->variant), &data->truncated_value, &data->malformed_value);
        }
        else if (strcmp(key, "VARIANT_ID") == 0)
        {
            store_os_release_value(value, data->variant_id,
                                   sizeof(data->variant_id), &data->truncated_value, &data->malformed_value);
        }
        else if (strcmp(key, "BUILD_ID") == 0)
        {
            store_os_release_value(value, data->build_id,
                                   sizeof(data->build_id), &data->truncated_value, &data->malformed_value);
        }
        else if (strcmp(key, "IMAGE_ID") == 0)
        {
            store_os_release_value(value, data->image_id,
                                   sizeof(data->image_id), &data->truncated_value, &data->malformed_value);
        }
        else if (strcmp(key, "IMAGE_VERSION") == 0)
        {
            store_os_release_value(value, data->image_version,
                                   sizeof(data->image_version), &data->truncated_value, &data->malformed_value);
        }
        else if (strcmp(key, "RELEASE_TYPE") == 0)
        {
            store_os_release_value(value, data->release_type,
                                   sizeof(data->release_type), &data->truncated_value, &data->malformed_value);
        }
        else if (strcmp(key, "RELEASE_TYPE_ID") == 0)
        {
            store_os_release_value(value, data->release_type_id,
                                   sizeof(data->release_type_id), &data->truncated_value, &data->malformed_value);
        }
        else if (strcmp(key, "CPE_NAME") == 0)
        {
            store_os_release_value(value, data->cpe_name,
                                   sizeof(data->cpe_name), &data->truncated_value, &data->malformed_value);
        }
    }

    if (ferror(file))
    {
        read_ok = 0;
    }
    if (fclose(file) == EOF)
    {
        read_ok = 0;
    }

    if (!read_ok)
    {
        memset(data, 0, sizeof(*data));
        return OS_RELEASE_ERROR;
    }

    return OS_RELEASE_OK;
}


static void collect_linux_distribution(SystemInfo *info)
{
    OsReleaseInfo release;
    int result;

    if (info == NULL)
    {
        return;
    }

    set_text(info->os_family, sizeof(info->os_family), "Linux");
    set_text(info->runtime_status, sizeof(info->runtime_status),
             "Linux uname, os-release, procfs/sysfs queried where available");
    result = read_os_release_file(PLAT_OS_RELEASE_ETC_PATH, &release);

    /* The /usr/lib file is consulted only when /etc/os-release is absent. */
    if (result == OS_RELEASE_NOT_FOUND)
    {
        result = read_os_release_file(PLAT_OS_RELEASE_USR_PATH, &release);
    }

    if (result != OS_RELEASE_OK)
    {
        set_text(info->os_metadata_status, sizeof(info->os_metadata_status),
                 result == OS_RELEASE_NOT_FOUND ? "os-release file not found" :
                 "os-release could not be read");
        return;
    }

    set_text_if_present(info->os_id, sizeof(info->os_id), release.id);
    set_text_if_present(info->os_id_like, sizeof(info->os_id_like), release.id_like);
    set_text_if_present(info->os_version, sizeof(info->os_version), release.version_id);
    set_text_if_present(info->os_release, sizeof(info->os_release), release.version);
    set_text_if_present(info->os_codename, sizeof(info->os_codename),
                        release.version_codename[0] != '\0' ?
                        release.version_codename : release.ubuntu_codename);
    set_text_if_present(info->variant, sizeof(info->variant), release.variant);
    set_text_if_present(info->os_variant_id, sizeof(info->os_variant_id),
                        release.variant_id);
    set_text_if_present(info->os_build, sizeof(info->os_build), release.build_id);
    set_text_if_present(info->os_image_id, sizeof(info->os_image_id), release.image_id);
    set_text_if_present(info->os_image_version, sizeof(info->os_image_version),
                        release.image_version);
    set_text_if_present(info->os_release_type, sizeof(info->os_release_type),
                        release.release_type);
    set_text_if_present(info->os_release_type_id, sizeof(info->os_release_type_id),
                        release.release_type_id);
    set_text_if_present(info->os_cpe, sizeof(info->os_cpe), release.cpe_name);
    if (release.truncated_value && release.malformed_value)
    {
        set_text(info->os_metadata_status, sizeof(info->os_metadata_status),
                 "Malformed and oversized os-release values ignored");
    }
    else if (release.truncated_value)
    {
        set_text(info->os_metadata_status, sizeof(info->os_metadata_status),
                 "Oversized os-release values ignored");
    }
    else if (release.malformed_value)
    {
        set_text(info->os_metadata_status, sizeof(info->os_metadata_status),
                 "Malformed os-release values ignored");
    }
    else
    {
        set_text(info->os_metadata_status, sizeof(info->os_metadata_status),
                 "os-release parsed; no malformed/oversized values detected");
    }
    if (release.variant[0] != '\0')
    {
        set_text(info->variant_source, sizeof(info->variant_source),
                 "os-release VARIANT");
    }
    if (release.version[0] != '\0')
    {
        set_text(info->release_source, sizeof(info->release_source),
                 "os-release VERSION");
    }

    if (release.pretty_name[0] != '\0')
    {
        set_text(info->product, sizeof(info->product), release.pretty_name);
        set_text(info->product_source, sizeof(info->product_source),
                 "os-release PRETTY_NAME");
    }
    else if (release.name[0] != '\0' && release.version_id[0] != '\0')
    {
        join_text(info->product, sizeof(info->product),
                  release.name, release.version_id);
        set_text(info->product_source, sizeof(info->product_source),
                 "os-release NAME + VERSION_ID");
    }
    else if (release.name[0] != '\0')
    {
        set_text(info->product, sizeof(info->product), release.name);
        set_text(info->product_source, sizeof(info->product_source),
                 "os-release NAME");
    }

    if (release.version_id[0] != '\0')
    {
        set_text(info->version_source, sizeof(info->version_source),
                 "os-release VERSION_ID");
    }
    if (release.build_id[0] != '\0')
    {
        set_text(info->build_source, sizeof(info->build_source),
                 "os-release BUILD_ID");
    }
}


/* Marker files such as /.dockerenv are often intentionally empty. */
static int linux_path_exists(const char *path)
{
    FILE *file;

    if (path == NULL)
    {
        return 0;
    }
    file = fopen(path, "r");
    if (file == NULL)
    {
        return 0;
    }
    return fclose(file) == EOF ? 0 : 1;
}


/*
 * Reads one line from procfs/sysfs. Returns 1 on a complete non-empty value,
 * 0 when unavailable/empty/read-close failed, and -1 when the value is too
 * large or contains an unexpected embedded NUL. A truncated value is never
 * returned as if it were complete.
 */
static int read_linux_text_file(const char *path, char *output, size_t output_size)
{
    FILE *file;
    size_t used;
    int ch;
    int status;
    int saw_character;

    if (path == NULL || output == NULL || output_size < 2)
    {
        return 0;
    }

    output[0] = '\0';
    file = fopen(path, "r");
    if (file == NULL)
    {
        return 0;
    }

    used = 0;
    status = 1;
    saw_character = 0;
    for (;;)
    {
        ch = fgetc(file);
        if (ch == EOF || ch == '\n')
        {
            break;
        }
        saw_character = 1;
        if (ch == '\0')
        {
            status = -1;
            break;
        }
        if (used < output_size - 1)
        {
            output[used++] = (char)ch;
        }
        else
        {
            status = -1;
            /* Drain the remainder of this line before closing. */
            while (ch != EOF && ch != '\n')
            {
                ch = fgetc(file);
            }
            break;
        }
    }

    if (ferror(file))
    {
        status = 0;
    }
    if (fclose(file) == EOF)
    {
        status = 0;
    }

    if (status != 1 || !saw_character)
    {
        output[0] = '\0';
        return status == 1 ? 0 : status;
    }

    while (used > 0 && output[used - 1] == '\r')
    {
        used--;
    }
    output[used] = '\0';
    return output[0] != '\0' ? 1 : 0;
}


/* Reads the first NUL-terminated string from a Device Tree binary property. */
static int read_linux_nul_file(const char *path, char *output, size_t output_size)
{
    FILE *file;
    size_t used;
    int ch;
    int status;
    int terminated;

    if (path == NULL || output == NULL || output_size < 2)
    {
        return 0;
    }

    output[0] = '\0';
    file = fopen(path, "rb");
    if (file == NULL)
    {
        return 0;
    }

    used = 0;
    status = 1;
    terminated = 0;
    for (;;)
    {
        ch = fgetc(file);
        if (ch == EOF)
        {
            break;
        }
        if (ch == '\0')
        {
            terminated = 1;
            break;
        }
        if (used < output_size - 1)
        {
            output[used++] = (char)ch;
        }
        else
        {
            status = -1;
            while (ch != EOF && ch != '\0')
            {
                ch = fgetc(file);
            }
            break;
        }
    }

    if (ferror(file))
    {
        status = 0;
    }
    if (fclose(file) == EOF)
    {
        status = 0;
    }

    if (status != 1 || !terminated || used == 0)
    {
        output[0] = '\0';
        return status == 1 ? -1 : status;
    }
    output[used] = '\0';
    return 1;
}


/* Retrieves the first matching key from /proc/cpuinfo without executing tools. */
static int read_linux_cpuinfo_value(const char *wanted_key,
                                    char *output, size_t output_size,
                                    int *metadata_issue)
{
    FILE *file;
    char line[4096];
    char *colon;
    char *key;
    char *value;
    size_t length;
    int found;
    int read_error;
    int line_status;

    if (wanted_key == NULL || output == NULL || output_size < 2)
    {
        return 0;
    }

    file = fopen(PLAT_CPUINFO_PATH, "r");
    if (file == NULL)
    {
        return 0;
    }

    found = 0;
    read_error = 0;
    for (;;)
    {
        line_status = read_text_line(file, line, sizeof(line));
        if (line_status == OS_RELEASE_LINE_EOF)
        {
            break;
        }
        if (line_status == OS_RELEASE_LINE_ERR)
        {
            read_error = 1;
            break;
        }
        if (line_status == OS_RELEASE_LINE_LONG ||
            line_status == OS_RELEASE_LINE_MALFORMED)
        {
            colon = strchr(line, ':');
            if (colon != NULL)
            {
                *colon = '\0';
                key = line;
                while (*key == ' ' || *key == '\t') key++;
                length = strlen(key);
                while (length > 0 &&
                       (key[length - 1] == ' ' || key[length - 1] == '\t'))
                {
                    key[--length] = '\0';
                }
                if (strcmp(key, wanted_key) == 0 && metadata_issue != NULL)
                {
                    *metadata_issue = 1;
                }
            }
            continue;
        }

        colon = strchr(line, ':');
        if (colon == NULL)
        {
            continue;
        }
        *colon = '\0';
        key = line;
        while (*key == ' ' || *key == '\t') key++;
        length = strlen(key);
        while (length > 0 && (key[length - 1] == ' ' || key[length - 1] == '\t'))
        {
            key[--length] = '\0';
        }
        if (strcmp(key, wanted_key) != 0)
        {
            continue;
        }

        value = colon + 1;
        while (*value == ' ' || *value == '\t') value++;
        length = strlen(value);
        while (length > 0 && (value[length - 1] == '\r' ||
                              value[length - 1] == ' ' ||
                              value[length - 1] == '\t'))
        {
            value[--length] = '\0';
        }
        if (length > 0 && length < output_size)
        {
            set_text(output, output_size, value);
            found = 1;
            break;
        }
        if (length >= output_size && metadata_issue != NULL)
        {
            *metadata_issue = 1;
        }
    }

    if (ferror(file))
    {
        read_error = 1;
    }
    if (fclose(file) == EOF)
    {
        read_error = 1;
    }
    if (read_error)
    {
        if (metadata_issue != NULL)
        {
            *metadata_issue = 1;
        }
        return 0;
    }
    return found;
}


/* Extracts the decimal integer immediately preceding a phrase such as
   "bits physical" or "bits virtual" from the Linux x86 cpuinfo field. */
static int extract_number_before_phrase(const char *text, const char *phrase,
                                        char *output, size_t output_size)
{
    const char *match;
    const char *end;
    const char *begin;
    size_t length;

    if (text == NULL || phrase == NULL || output == NULL || output_size < 2)
    {
        return 0;
    }

    output[0] = '\0';
    match = strstr(text, phrase);
    if (match == NULL)
    {
        return 0;
    }

    end = match;
    while (end > text && (end[-1] == ' ' || end[-1] == '\t'))
    {
        end--;
    }
    begin = end;
    while (begin > text && begin[-1] >= '0' && begin[-1] <= '9')
    {
        begin--;
    }

    length = (size_t)(end - begin);
    if (length == 0 || length >= output_size)
    {
        return 0;
    }
    memcpy(output, begin, length);
    output[length] = '\0';
    return 1;
}


static void collect_linux_cpu_runtime_details(SystemInfo *info, int *cpu_issue)
{
    char value[4096];
    char feature_value[1536];
    int found;

    if (info == NULL)
    {
        return;
    }

    value[0] = '\0';
    found = read_linux_cpuinfo_value("address sizes", value,
                                     sizeof(value), cpu_issue);
    if (found == 1)
    {
        if (extract_number_before_phrase(value, "bits physical",
                info->physical_address_bits, sizeof(info->physical_address_bits)) &&
            extract_number_before_phrase(value, "bits virtual",
                info->virtual_address_bits, sizeof(info->virtual_address_bits)))
        {
            set_text(info->address_width_source, sizeof(info->address_width_source),
                     PLAT_CPUINFO_PATH " address sizes field");
        }
        else
        {
            set_text(info->physical_address_bits, sizeof(info->physical_address_bits),
                     "Unknown (kernel address-size field not understood)");
            set_text(info->virtual_address_bits, sizeof(info->virtual_address_bits),
                     "Unknown (kernel address-size field not understood)");
        }
    }

    /* Architecture-specific feature names are intentionally preserved as
       kernel-reported text. They are not treated as a portable feature ABI. */
    feature_value[0] = '\0';
    found = read_linux_cpuinfo_value("flags", feature_value,
                                     sizeof(feature_value), cpu_issue);
    if (found == 0)
    {
        found = read_linux_cpuinfo_value("Features", feature_value,
                                         sizeof(feature_value), cpu_issue);
    }
    if (found == 1)
    {
        set_text(info->cpu_features, sizeof(info->cpu_features), feature_value);
        set_text(info->cpu_features_source, sizeof(info->cpu_features_source),
                 PLAT_CPUINFO_PATH " first matching processor entry");
        set_text(info->cpu_feature_status, sizeof(info->cpu_feature_status),
                 "Kernel-reported feature list; per-CPU differences may exist");
    }
    else
    {
        set_text(info->cpu_feature_status, sizeof(info->cpu_feature_status),
                 "CPU feature list unavailable from /proc/cpuinfo");
    }

    read_linux_cpuinfo_value("CPU architecture", info->cpu_architecture,
                             sizeof(info->cpu_architecture), cpu_issue);
    read_linux_cpuinfo_value("CPU variant", info->cpu_variant,
                             sizeof(info->cpu_variant), cpu_issue);
    read_linux_cpuinfo_value("CPU revision", info->cpu_revision,
                             sizeof(info->cpu_revision), cpu_issue);
}


static void append_component(char *destination, size_t size, const char *component)
{
    size_t used;
    size_t i;

    if (destination == NULL || component == NULL || size == 0 || component[0] == '\0')
    {
        return;
    }

    used = strlen(destination);
    if (used >= size - 1)
    {
        note_text_truncation();
        return;
    }

    if (used > 0)
    {
        if (used + 3 >= size)
        {
            note_text_truncation();
            return;
        }
        destination[used++] = ' ';
        destination[used++] = '+';
        destination[used++] = ' ';
        destination[used] = '\0';
    }

    i = 0;
    while (used < size - 1 && component[i] != '\0')
    {
        destination[used++] = component[i++];
    }
    destination[used] = '\0';
    if (component[i] != '\0')
    {
        note_text_truncation();
    }
}


/*
 * Returns 1 when the whitespace-separated list contains exactly the word.
 * Used for CPU flag lists, where a plain strstr would also match longer
 * words that merely contain it.
 */
static int list_contains_word(const char *list, const char *word)
{
    size_t word_length;
    const char *found;

    if (list == NULL || word == NULL || word[0] == '\0')
    {
        return 0;
    }

    word_length = strlen(word);
    found = list;
    while ((found = strstr(found, word)) != NULL)
    {
        int starts_word = (found == list || found[-1] == ' ' || found[-1] == '\t');
        int ends_word = (found[word_length] == '\0' || found[word_length] == ' ' ||
                         found[word_length] == '\t');
        if (starts_word && ends_word)
        {
            return 1;
        }
        found += word_length;
    }
    return 0;
}


/*
 * C library and environment detection.
 * WSL/container classification uses recognizable markers, not a security
 * attestation. Several markers may be reported together (for example WSL
 * hosting a Docker container).
 */
static void collect_linux_extras(SystemInfo *info)
{
    char line[512];
    char systemd_container[96];
    char environment[256];
    char sources[256];
    char candidate[192];
    FILE *file;
    int is_wsl;
    int is_docker;
    int is_podman;
    int is_kubernetes;
    int is_lxc;
    int is_containerd;
    int close_error;
    int hardware_issue;
    int cpu_issue;
    int cpu_result;

    if (info == NULL)
    {
        return;
    }

    hardware_issue = 0;
    cpu_issue = 0;

#if defined(__GLIBC__)
    join_text(info->libc, sizeof(info->libc), "glibc", gnu_get_libc_version());
#elif defined(__UCLIBC__)
    set_text(info->libc, sizeof(info->libc), "uClibc");
#elif defined(__MUSL__)
    set_text(info->libc, sizeof(info->libc), "musl (compiler macro)");
#else
    /* musl normally does not publish a universal compiler macro. Inspect
       the process memory map when available; otherwise do not guess. */
    file = fopen("/proc/self/maps", "r");
    if (file != NULL)
    {
        int found_musl;
        found_musl = 0;
        while (fgets(line, sizeof(line), file) != NULL)
        {
            if (strstr(line, "ld-musl") != NULL ||
                strstr(line, "libc.musl") != NULL)
            {
                found_musl = 1;
                break;
            }
        }
        if (ferror(file)) found_musl = 0;
        if (fclose(file) == EOF) found_musl = 0;
        if (found_musl)
        {
            set_text(info->libc, sizeof(info->libc), "musl (process maps)");
        }
        else
        {
            set_text(info->libc, sizeof(info->libc), "Unknown (non-glibc/uClibc/musl or static)");
        }
    }
    else
    {
        set_text(info->libc, sizeof(info->libc), "Unknown (C library not identified)");
    }
#endif

    /* DMI is x86/server-oriented and may be absent on ARM/embedded hardware. */
#define READ_LINUX_HARDWARE_TEXT(path, field) \
    do { \
        int read_status; \
        read_status = read_linux_text_file((path), line, sizeof(line)); \
        if (read_status == 1) { \
            if (set_text((field), sizeof(field), line) != 0) hardware_issue = 1; \
        } else if (read_status < 0) hardware_issue = 1; \
    } while (0)

    READ_LINUX_HARDWARE_TEXT("/sys/class/dmi/id/sys_vendor", info->manufacturer);
    READ_LINUX_HARDWARE_TEXT("/sys/class/dmi/id/product_name", info->model);
    READ_LINUX_HARDWARE_TEXT("/sys/class/dmi/id/product_version", info->device_product);
    READ_LINUX_HARDWARE_TEXT("/sys/class/dmi/id/product_sku", info->product_sku);
    READ_LINUX_HARDWARE_TEXT("/sys/class/dmi/id/board_name", info->board);
    READ_LINUX_HARDWARE_TEXT("/sys/class/dmi/id/board_vendor", info->board_manufacturer);
    READ_LINUX_HARDWARE_TEXT("/sys/class/dmi/id/bios_vendor", info->firmware_vendor);
    READ_LINUX_HARDWARE_TEXT("/sys/class/dmi/id/bios_version", info->firmware_version);
    READ_LINUX_HARDWARE_TEXT("/sys/class/dmi/id/bios_date", info->firmware_date);
    if (strcmp(info->manufacturer, "Unknown") != 0 ||
        strcmp(info->model, "Unknown") != 0 ||
        strcmp(info->device_product, "Unknown") != 0 ||
        strcmp(info->product_sku, "Unknown") != 0 ||
        strcmp(info->board_manufacturer, "Unknown") != 0 ||
        strcmp(info->board, "Unknown") != 0 ||
        strcmp(info->firmware_vendor, "Unknown") != 0 ||
        strcmp(info->firmware_version, "Unknown") != 0 ||
        strcmp(info->firmware_date, "Unknown") != 0)
    {
        set_text(info->hardware_source, sizeof(info->hardware_source),
                 "Linux DMI sysfs");
    }

    /* Device Tree is commonly the better source on ARM SoCs and boards. */
    {
        int dt_status;
        dt_status = read_linux_nul_file("/sys/firmware/devicetree/base/model",
                                        info->device_tree_model,
                                        sizeof(info->device_tree_model));
        if (dt_status < 0)
        {
            hardware_issue = 1;
            set_text(info->device_tree_model, sizeof(info->device_tree_model), "Unknown");
        }
        else if (dt_status == 0)
        {
            set_text(info->device_tree_model, sizeof(info->device_tree_model), "Unknown");
        }
        if (dt_status == 1 && strcmp(info->model, "Unknown") == 0)
        {
            set_text(info->model, sizeof(info->model), info->device_tree_model);
            set_text(info->hardware_source, sizeof(info->hardware_source),
                     "Linux Device Tree model");
        }
    }
    {
        int dt_status;
        dt_status = read_linux_nul_file("/sys/firmware/devicetree/base/compatible",
                                        info->device_tree_compatible,
                                        sizeof(info->device_tree_compatible));
        if (dt_status < 0)
        {
            hardware_issue = 1;
            set_text(info->device_tree_compatible,
                     sizeof(info->device_tree_compatible), "Unknown");
        }
        else if (dt_status == 0)
        {
            set_text(info->device_tree_compatible,
                     sizeof(info->device_tree_compatible), "Unknown");
        }
        if (dt_status == 1)
        {
            /* Keep the first NUL-separated compatible identifier. */
            if (strcmp(info->hardware_source, "Unknown") == 0)
            {
                set_text(info->hardware_source, sizeof(info->hardware_source),
                         "Linux Device Tree compatible");
            }
        }
    }
    if (hardware_issue)
    {
        set_text(info->hardware_status, sizeof(info->hardware_status),
                 "Some oversized/malformed DMI or Device Tree values were ignored");
    }
    else if (strcmp(info->hardware_source, "Unknown") != 0)
    {
        set_text(info->hardware_status, sizeof(info->hardware_status),
                 "Available DMI/Device Tree values read successfully");
    }
    else
    {
        set_text(info->hardware_status, sizeof(info->hardware_status),
                 "DMI/Device Tree information unavailable on this system");
    }
#undef READ_LINUX_HARDWARE_TEXT

    /* /proc/cpuinfo has architecture-specific keys; query known alternatives. */
    cpu_result = read_linux_cpuinfo_value("model name", info->cpu_model,
                                           sizeof(info->cpu_model), &cpu_issue);
    if (cpu_result == 0)
    {
        cpu_result = read_linux_cpuinfo_value("Hardware", info->cpu_model,
                                               sizeof(info->cpu_model), &cpu_issue);
    }
    if (cpu_result == 0)
    {
        read_linux_cpuinfo_value("Processor", info->cpu_model,
                                 sizeof(info->cpu_model), &cpu_issue);
    }
    read_linux_cpuinfo_value("vendor_id", info->cpu_vendor, sizeof(info->cpu_vendor), &cpu_issue);
    read_linux_cpuinfo_value("cpu family", info->cpu_family, sizeof(info->cpu_family), &cpu_issue);
    read_linux_cpuinfo_value("model", info->cpu_model_number, sizeof(info->cpu_model_number), &cpu_issue);
    read_linux_cpuinfo_value("stepping", info->cpu_stepping, sizeof(info->cpu_stepping), &cpu_issue);
    read_linux_cpuinfo_value("CPU implementer", info->cpu_implementer,
                             sizeof(info->cpu_implementer), &cpu_issue);
    read_linux_cpuinfo_value("CPU part", info->cpu_part, sizeof(info->cpu_part), &cpu_issue);
    collect_linux_cpu_runtime_details(info, &cpu_issue);
    if (cpu_issue)
    {
        set_text(info->cpu_metadata_status, sizeof(info->cpu_metadata_status),
                 "Some /proc/cpuinfo values were oversized, malformed, or unreadable");
    }
    else
    {
        set_text(info->cpu_metadata_status, sizeof(info->cpu_metadata_status),
                 "CPU information read where exposed by the kernel");
    }
    if (strcmp(info->cpu_model, "Unknown") != 0 ||
        strcmp(info->cpu_vendor, "Unknown") != 0 ||
        strcmp(info->cpu_family, "Unknown") != 0 ||
        strcmp(info->cpu_model_number, "Unknown") != 0 ||
        strcmp(info->cpu_stepping, "Unknown") != 0 ||
        strcmp(info->cpu_implementer, "Unknown") != 0 ||
        strcmp(info->cpu_part, "Unknown") != 0)
    {
        set_text(info->cpu_source, sizeof(info->cpu_source), "/proc/cpuinfo");
    }

    /* Virtualization detection is heuristic, never a security assertion. */
    if (read_linux_text_file("/sys/hypervisor/type", candidate, sizeof(candidate)) == 1)
    {
        set_text(info->virtualization, sizeof(info->virtualization), candidate);
        set_text(info->virtualization_source, sizeof(info->virtualization_source),
                 "/sys/hypervisor/type");
    }
    else if (strstr(info->manufacturer, "VMware") != NULL ||
             strstr(info->model, "VMware") != NULL)
    {
        set_text(info->virtualization, sizeof(info->virtualization), "VMware (DMI hint)");
        set_text(info->virtualization_source, sizeof(info->virtualization_source), "DMI strings");
    }
    else if (strstr(info->manufacturer, "QEMU") != NULL ||
             strstr(info->model, "QEMU") != NULL ||
             strstr(info->model, "KVM") != NULL)
    {
        set_text(info->virtualization, sizeof(info->virtualization), "QEMU/KVM (DMI hint)");
        set_text(info->virtualization_source, sizeof(info->virtualization_source), "DMI strings");
    }
    else if (strstr(info->manufacturer, "VirtualBox") != NULL ||
             strstr(info->model, "VirtualBox") != NULL)
    {
        set_text(info->virtualization, sizeof(info->virtualization), "VirtualBox (DMI hint)");
        set_text(info->virtualization_source, sizeof(info->virtualization_source), "DMI strings");
    }
    else if (strstr(info->manufacturer, "Xen") != NULL ||
             strstr(info->model, "Xen") != NULL)
    {
        set_text(info->virtualization, sizeof(info->virtualization), "Xen (DMI hint)");
        set_text(info->virtualization_source, sizeof(info->virtualization_source), "DMI strings");
    }
    else if (strstr(info->manufacturer, "Parallels") != NULL ||
             strstr(info->model, "Parallels") != NULL)
    {
        set_text(info->virtualization, sizeof(info->virtualization), "Parallels (DMI hint)");
        set_text(info->virtualization_source, sizeof(info->virtualization_source), "DMI strings");
    }
    else if (strstr(info->manufacturer, "Amazon EC2") != NULL ||
             strstr(info->model, "Amazon EC2") != NULL)
    {
        set_text(info->virtualization, sizeof(info->virtualization), "Amazon EC2 (DMI hint)");
        set_text(info->virtualization_source, sizeof(info->virtualization_source), "DMI strings");
    }
    else if (strstr(info->manufacturer, "Google") != NULL ||
             strstr(info->model, "Google") != NULL)
    {
        set_text(info->virtualization, sizeof(info->virtualization), "Google Cloud (DMI hint)");
        set_text(info->virtualization_source, sizeof(info->virtualization_source), "DMI strings");
    }
    else if (strstr(info->manufacturer, "Microsoft Corporation") != NULL &&
             strstr(info->model, "Virtual Machine") != NULL)
    {
        set_text(info->virtualization, sizeof(info->virtualization), "Hyper-V (DMI hint)");
        set_text(info->virtualization_source, sizeof(info->virtualization_source), "DMI strings");
    }
    /* Last resort: many guests (for example KVM or Firecracker microVMs) expose
       no DMI data at all, but x86 CPUs report a "hypervisor" flag that the
       kernel copies into /proc/cpuinfo. It says a hypervisor is present, not
       which one. */
    else if (list_contains_word(info->cpu_features, "hypervisor"))
    {
        set_text(info->virtualization, sizeof(info->virtualization),
                 "Hypervisor present (CPU flag; vendor not identified)");
        set_text(info->virtualization_source, sizeof(info->virtualization_source),
                 "/proc/cpuinfo flags: hypervisor");
    }

    is_wsl = 0;
    file = fopen("/proc/sys/kernel/osrelease", "r");
    if (file != NULL)
    {
        if (fgets(line, sizeof(line), file) != NULL &&
            (strstr(line, "icrosoft") != NULL || strstr(line, "WSL") != NULL))
        {
            is_wsl = 1;
        }
        if (ferror(file))
        {
            is_wsl = 0;
        }
        if (fclose(file) == EOF)
        {
            is_wsl = 0;
        }
    }

    is_docker = 0;
    is_podman = 0;
    is_kubernetes = 0;
    is_lxc = 0;
    is_containerd = 0;
    systemd_container[0] = '\0';

    if (linux_path_exists("/.dockerenv"))
    {
        is_docker = 1;
    }
    if (linux_path_exists("/run/.containerenv"))
    {
        is_podman = 1;
    }
    if (read_linux_text_file("/run/systemd/container",
                             systemd_container, sizeof(systemd_container)) == 1)
    {
        if (strstr(systemd_container, "docker") != NULL) is_docker = 1;
        if (strstr(systemd_container, "podman") != NULL) is_podman = 1;
        if (strstr(systemd_container, "lxc") != NULL) is_lxc = 1;
    }

    file = fopen("/proc/1/cgroup", "r");
    if (file != NULL)
    {
        while (fgets(line, sizeof(line), file) != NULL)
        {
            if (strstr(line, "docker") != NULL) is_docker = 1;
            if (strstr(line, "libpod") != NULL) is_podman = 1;
            if (strstr(line, "kubepods") != NULL) is_kubernetes = 1;
            if (strstr(line, "lxc") != NULL) is_lxc = 1;
            if (strstr(line, "containerd") != NULL) is_containerd = 1;
        }
        close_error = ferror(file) ? 1 : 0;
        if (fclose(file) == EOF)
        {
            close_error = 1;
        }
        if (close_error)
        {
            is_docker = 0;
            is_podman = 0;
            is_kubernetes = 0;
            is_lxc = 0;
            is_containerd = 0;
        }
    }

    environment[0] = '\0';
    sources[0] = '\0';
    if (is_wsl)
    {
        append_component(environment, sizeof(environment), "WSL");
        append_component(sources, sizeof(sources), "/proc/sys/kernel/osrelease");
    }
    if (is_docker)
    {
        append_component(environment, sizeof(environment), "Docker container");
        append_component(sources, sizeof(sources), "Docker marker/cgroup");
    }
    if (is_podman)
    {
        append_component(environment, sizeof(environment), "Podman container");
        append_component(sources, sizeof(sources), "containerenv/libpod");
    }
    if (is_kubernetes)
    {
        append_component(environment, sizeof(environment), "Kubernetes pod");
        append_component(sources, sizeof(sources), "kubepods cgroup");
    }
    if (is_lxc)
    {
        append_component(environment, sizeof(environment), "LXC container");
        append_component(sources, sizeof(sources), "LXC marker/cgroup");
    }
    if (is_containerd && !is_docker && !is_podman && !is_kubernetes)
    {
        append_component(environment, sizeof(environment), "containerd container");
        append_component(sources, sizeof(sources), "containerd cgroup");
    }
    if (environment[0] == '\0' && systemd_container[0] != '\0')
    {
        set_text(environment, sizeof(environment), systemd_container);
        set_text(sources, sizeof(sources), "/run/systemd/container");
    }
    if (environment[0] == '\0')
    {
        set_text(info->environment, sizeof(info->environment), "Undetected");
        set_text(info->environment_source, sizeof(info->environment_source),
                 "No recognized WSL/container marker");
    }
    else
    {
        set_text(info->environment, sizeof(info->environment), environment);
        set_text(info->environment_source, sizeof(info->environment_source), sources);
    }
}

#endif


#if PLAT_MAIN_HAS_GETAUXVAL
/* The auxiliary vector supplies ABI-specific capability masks selected by
   the kernel for this process. Values are intentionally reported raw: their
   bit meanings differ by ISA and must be decoded with that ISA's ABI headers. */
static void collect_auxv_cpu_masks(SystemInfo *info, const char *source_prefix)
{
    unsigned long hwcap;
    unsigned long hwcap2;
    char value[160];
    int have_hwcap;
    int have_hwcap2;
    size_t used;

    if (info == NULL)
    {
        return;
    }

    errno = 0;
    hwcap = getauxval(AT_HWCAP);
    have_hwcap = (errno == 0);
    errno = 0;
    hwcap2 = getauxval(AT_HWCAP2);
    have_hwcap2 = (errno == 0);

    if (!have_hwcap && !have_hwcap2)
    {
        set_text(info->cpu_feature_masks_source,
                 sizeof(info->cpu_feature_masks_source),
                 "getauxval: HWCAP entries unavailable");
        return;
    }

    value[0] = '\0';
    if (have_hwcap)
    {
        sprintf(value, "HWCAP=0x%lX", hwcap);
    }
    if (have_hwcap2)
    {
        used = strlen(value);
        if (used < sizeof(value) - 1)
        {
            sprintf(value + used, "%sHWCAP2=0x%lX",
                    used != 0 ? "; " : "", hwcap2);
        }
    }

    set_text(info->cpu_feature_masks, sizeof(info->cpu_feature_masks), value);
    if (source_prefix != NULL)
    {
        set_text(info->cpu_feature_masks_source,
                 sizeof(info->cpu_feature_masks_source), source_prefix);
    }
    set_text(info->cpu_feature_status, sizeof(info->cpu_feature_status),
             "Kernel-provided process capability masks; decode by target ABI");
}
#endif


/* ====================================================================
 * Android: release and API level from system properties
 * ==================================================================== */

#if PLAT_OS == PLAT_ID_ANDROID
/* Returns the compile-time ABI of this Android process, not the device ABI set. */
static const char *android_process_abi(void)
{
#if defined(__aarch64__)
    return "arm64-v8a";
#elif defined(__arm__) && \
      ((defined(__ARM_ARCH) && (__ARM_ARCH >= 7)) || \
       defined(__ARM_ARCH_7A__) || defined(__ARM_ARCH_7R__) || \
       defined(__ARM_ARCH_7M__) || defined(__ARM_ARCH_7EM__))
    return "armeabi-v7a";
#elif defined(__x86_64__)
    return "x86_64";
#elif defined(__i386__)
    return "x86";
#else
    return "Unknown (compiler target not mapped to a public Android ABI)";
#endif
}


/* Returns 1 on success, 0 when absent, and -1 when the report field truncates. */
static int get_android_property(const char *property_name,
                                char *output, size_t output_size)
{
    char value[PROP_VALUE_MAX];
    int length;
    int copy_status;

    if (property_name == NULL || output == NULL || output_size == 0)
    {
        return 0;
    }

    output[0] = '\0';
    value[0] = '\0';
    /* Keep the API-21-compatible property getter. A newer callback API must
       not become a direct unresolved symbol for apps running on older Android. */
    length = __system_property_get(property_name, value);

    if (length <= 0)
    {
        return 0;
    }

    value[sizeof(value) - 1] = '\0';
    copy_status = set_text(output, output_size, value);
    if (copy_status == 1)
    {
        output[0] = '\0';
        return -1;
    }
    return copy_status == 0 && output[0] != '\0' ? 1 : 0;
}


/* Tries product/system/vendor/odm properties in order without guessing. */
static void get_android_property_fallback(char *output, size_t output_size,
                                          const char *const *names, size_t count,
                                          int *was_truncated)
{
    char value[PROP_VALUE_MAX];
    size_t i;
    int result;

    if (output == NULL || output_size == 0 || names == NULL)
    {
        return;
    }

    for (i = 0; i < count; i++)
    {
        result = get_android_property(names[i], value, sizeof(value));
        if (result == 1)
        {
            if (set_text(output, output_size, value) != 0 &&
                was_truncated != NULL)
            {
                *was_truncated = 1;
            }
            return;
        }
        if (result < 0 && was_truncated != NULL)
        {
            *was_truncated = 1;
        }
    }
}


static void collect_android(SystemInfo *info)
{
    char value[PROP_VALUE_MAX];
    char value2[PROP_VALUE_MAX];
    const char *manufacturer_properties[] = {
        "ro.product.vendor.manufacturer", "ro.product.system.manufacturer",
        "ro.product.product.manufacturer", "ro.product.odm.manufacturer"
    };
    const char *brand_properties[] = {
        "ro.product.vendor.brand", "ro.product.system.brand",
        "ro.product.product.brand", "ro.product.odm.brand"
    };
    const char *model_properties[] = {
        "ro.product.vendor.model", "ro.product.system.model",
        "ro.product.product.model", "ro.product.odm.model"
    };
    const char *device_properties[] = {
        "ro.product.vendor.device", "ro.product.system.device",
        "ro.product.product.device", "ro.product.odm.device"
    };
    const char *name_properties[] = {
        "ro.product.vendor.name", "ro.product.system.name",
        "ro.product.product.name", "ro.product.odm.name"
    };
    int property_status;
    int property_truncated;

    if (info == NULL)
    {
        return;
    }

    set_text(info->os_family, sizeof(info->os_family), "Android");
    set_text(info->product, sizeof(info->product), "Android");
    set_text(info->product_source, sizeof(info->product_source),
             "Android system properties");
    set_text(info->process_abi, sizeof(info->process_abi), android_process_abi());
    property_truncated = 0;
#if PLAT_MAIN_HAS_GETAUXVAL
    collect_auxv_cpu_masks(info, "Android getauxval(AT_HWCAP/AT_HWCAP2)");
#endif

#define READ_ANDROID_PROPERTY(property, field) \
    do { \
        property_status = get_android_property((property), value, sizeof(value)); \
        if (property_status == 1) { \
            if (set_text((field), sizeof(field), value) != 0) property_truncated = 1; \
        } else if (property_status < 0) property_truncated = 1; \
    } while (0)

    READ_ANDROID_PROPERTY("ro.build.version.release", info->os_version);
    if (strcmp(info->os_version, "Unknown") != 0)
        set_text(info->version_source, sizeof(info->version_source),
                 "ro.build.version.release");

    READ_ANDROID_PROPERTY("ro.build.version.sdk", info->runtime_api);
    READ_ANDROID_PROPERTY("ro.build.version.codename", info->os_codename);
    READ_ANDROID_PROPERTY("ro.build.version.preview_sdk", info->android_preview_api);
    READ_ANDROID_PROPERTY("ro.build.id", info->os_build);
    if (strcmp(info->os_build, "Unknown") != 0)
        set_text(info->build_source, sizeof(info->build_source), "ro.build.id");
    READ_ANDROID_PROPERTY("ro.build.display.id", info->build_display);
    READ_ANDROID_PROPERTY("ro.build.version.incremental", info->android_build_incremental);
    if (strcmp(info->android_build_incremental, "Unknown") != 0)
    {
        set_text(info->os_revision, sizeof(info->os_revision),
                 info->android_build_incremental);
        set_text(info->revision_source, sizeof(info->revision_source),
                 "ro.build.version.incremental");
    }
    READ_ANDROID_PROPERTY("ro.build.version.security_patch", info->security_patch);
    READ_ANDROID_PROPERTY("ro.build.fingerprint", info->build_fingerprint);
    READ_ANDROID_PROPERTY("ro.build.type", info->build_type);
    READ_ANDROID_PROPERTY("ro.build.flavor", info->build_flavor);
    READ_ANDROID_PROPERTY("ro.build.tags", info->build_tags);

    READ_ANDROID_PROPERTY("ro.product.manufacturer", info->manufacturer);
    if (strcmp(info->manufacturer, "Unknown") == 0)
        get_android_property_fallback(info->manufacturer, sizeof(info->manufacturer),
            manufacturer_properties, sizeof(manufacturer_properties) / sizeof(manufacturer_properties[0]),
            &property_truncated);
    READ_ANDROID_PROPERTY("ro.product.brand", info->brand);
    if (strcmp(info->brand, "Unknown") == 0)
        get_android_property_fallback(info->brand, sizeof(info->brand),
            brand_properties, sizeof(brand_properties) / sizeof(brand_properties[0]),
            &property_truncated);
    READ_ANDROID_PROPERTY("ro.product.model", info->model);
    if (strcmp(info->model, "Unknown") == 0)
        get_android_property_fallback(info->model, sizeof(info->model),
            model_properties, sizeof(model_properties) / sizeof(model_properties[0]),
            &property_truncated);
    READ_ANDROID_PROPERTY("ro.product.device", info->device);
    if (strcmp(info->device, "Unknown") == 0)
        get_android_property_fallback(info->device, sizeof(info->device),
            device_properties, sizeof(device_properties) / sizeof(device_properties[0]),
            &property_truncated);
    READ_ANDROID_PROPERTY("ro.product.name", info->device_product);
    if (strcmp(info->device_product, "Unknown") == 0)
        get_android_property_fallback(info->device_product, sizeof(info->device_product),
            name_properties, sizeof(name_properties) / sizeof(name_properties[0]),
            &property_truncated);
    READ_ANDROID_PROPERTY("ro.product.board", info->board);
    READ_ANDROID_PROPERTY("ro.hardware", info->hardware);
    READ_ANDROID_PROPERTY("ro.board.platform", info->android_board_platform);
    READ_ANDROID_PROPERTY("ro.soc.manufacturer", info->soc_manufacturer);
    READ_ANDROID_PROPERTY("ro.soc.model", info->android_soc);
    READ_ANDROID_PROPERTY("ro.vendor.api_level", info->vendor_api_level);
    READ_ANDROID_PROPERTY("ro.build.characteristics", info->device_characteristics);
    READ_ANDROID_PROPERTY("ro.boot.bootloader", info->bootloader);
    if (strcmp(info->bootloader, "Unknown") == 0)
        READ_ANDROID_PROPERTY("ro.bootloader", info->bootloader);
    READ_ANDROID_PROPERTY("ro.boot.product.hardware.sku", info->product_sku);
    if (strcmp(info->product_sku, "Unknown") == 0)
        READ_ANDROID_PROPERTY("ro.boot.hardware.sku", info->product_sku);

    /* These are device-supported ABI lists, not the ABI of this process. */
    READ_ANDROID_PROPERTY("ro.product.cpu.abilist", info->device_abi_list);
    READ_ANDROID_PROPERTY("ro.product.cpu.abilist32", info->device_abi32_list);
    READ_ANDROID_PROPERTY("ro.product.cpu.abilist64", info->device_abi64_list);

#undef READ_ANDROID_PROPERTY

    /* Legacy device ABI properties are a fallback on older Android builds. */
    if (strcmp(info->device_abi_list, "Unknown") == 0)
    {
        property_status = get_android_property("ro.product.cpu.abi", value, sizeof(value));
        if (property_status == 1)
        {
            set_text(info->device_abi_list, sizeof(info->device_abi_list), value);
            property_status = get_android_property("ro.product.cpu.abi2",
                                                   value2, sizeof(value2));
            if (property_status == 1)
            {
                size_t used;
                size_t i;
                used = strlen(info->device_abi_list);
                if (used + 2 < sizeof(info->device_abi_list))
                {
                    info->device_abi_list[used++] = ',';
                    info->device_abi_list[used++] = ' ';
                    i = 0;
                    while (used < sizeof(info->device_abi_list) - 1 &&
                           value2[i] != '\0')
                    {
                        info->device_abi_list[used++] = value2[i++];
                    }
                    info->device_abi_list[used] = '\0';
                    if (value2[i] != '\0')
                    {
                        property_truncated = 1;
                    }
                }
                else
                {
                    property_truncated = 1;
                }
            }
            else if (property_status < 0)
            {
                property_truncated = 1;
            }
        }
        else if (property_status < 0)
        {
            property_truncated = 1;
        }
    }

    set_text(info->libc, sizeof(info->libc), "Bionic");
    if (property_truncated)
    {
        set_text(info->runtime_status, sizeof(info->runtime_status),
                 "One or more Android properties exceeded destination limits");
    }
    else
    {
        set_text(info->runtime_status, sizeof(info->runtime_status),
                 "Android properties queried; unavailable properties remain Unknown");
    }
    if (strcmp(info->manufacturer, "Unknown") != 0 ||
        strcmp(info->model, "Unknown") != 0 ||
        strcmp(info->hardware, "Unknown") != 0)
    {
        set_text(info->hardware_source, sizeof(info->hardware_source),
                 "Android system properties");
    }
    if (strcmp(info->soc_manufacturer, "Unknown") != 0 ||
        strcmp(info->android_soc, "Unknown") != 0 ||
        strcmp(info->android_board_platform, "Unknown") != 0)
    {
        set_text(info->cpu_source, sizeof(info->cpu_source),
                 "Android SoC/device system properties");
        set_text(info->cpu_metadata_status, sizeof(info->cpu_metadata_status),
                 "Android SoC properties read where exposed");
    }
}
#endif


/* ====================================================================
 * Apple: user-visible OS version through sysctlbyname
 * ==================================================================== */

#if PLAT_IS_APPLE

#if PLAT_ARCH == PLAT_ARCH_ID_ARM64
/* Apple exposes runtime CPU capabilities through documented hw.optional
   sysctl keys. A missing key is unknown, not proof that a feature is absent.
   Older macOS releases used some pre-FEAT_* key names. */
static int append_apple_text(char *destination, size_t size,
                             const char *suffix)
{
    size_t used;
    size_t i;

    if (destination == NULL || suffix == NULL || size == 0)
    {
        return -1;
    }

    used = strlen(destination);
    if (used >= size)
    {
        return -1;
    }

    i = 0;
    while (used + i < size - 1 && suffix[i] != '\0')
    {
        destination[used + i] = suffix[i];
        i++;
    }
    destination[used + i] = '\0';
    if (suffix[i] != '\0')
    {
        note_text_truncation();
        return 1;
    }
    return 0;
}


static int query_apple_cpu_feature(const char *primary_key,
                                   const char *legacy_key, int *enabled)
{
    int value;
    size_t length;

    if (primary_key == NULL || enabled == NULL)
    {
        return 0;
    }

    value = 0;
    length = sizeof(value);
    if (sysctlbyname(primary_key, &value, &length, NULL, 0) == 0 &&
        length == sizeof(value))
    {
        *enabled = (value != 0);
        return 1;
    }

    if (legacy_key != NULL)
    {
        value = 0;
        length = sizeof(value);
        if (sysctlbyname(legacy_key, &value, &length, NULL, 0) == 0 &&
            length == sizeof(value))
        {
            *enabled = (value != 0);
            return 1;
        }
    }

    return 0;
}


static void append_apple_cpu_feature(SystemInfo *info, size_t *queried,
                                     const char *primary_key,
                                     const char *legacy_key,
                                     const char *feature_name)
{
    int enabled;

    if (info == NULL || queried == NULL || feature_name == NULL)
    {
        return;
    }

    enabled = 0;
    if (query_apple_cpu_feature(primary_key, legacy_key, &enabled))
    {
        (*queried)++;
        if (enabled)
        {
            if (info->cpu_features[0] != '\0')
            {
                append_apple_text(info->cpu_features, sizeof(info->cpu_features), " ");
            }
            append_apple_text(info->cpu_features, sizeof(info->cpu_features), feature_name);
        }
    }
}


static void collect_apple_arm_cpu_features(SystemInfo *info)
{
    size_t queried;

    if (info == NULL)
    {
        return;
    }

    info->cpu_features[0] = '\0';
    queried = 0;

    append_apple_cpu_feature(info, &queried, "hw.optional.arm.FEAT_AES",
                             NULL, "AES");
    append_apple_cpu_feature(info, &queried, "hw.optional.arm.FEAT_PMULL",
                             NULL, "PMULL");
    append_apple_cpu_feature(info, &queried, "hw.optional.arm.FEAT_SHA1",
                             NULL, "SHA1");
    append_apple_cpu_feature(info, &queried, "hw.optional.arm.FEAT_SHA256",
                             NULL, "SHA256");
    append_apple_cpu_feature(info, &queried, "hw.optional.arm.FEAT_SHA512",
                             "hw.optional.armv8_2_sha512", "SHA512");
    append_apple_cpu_feature(info, &queried, "hw.optional.arm.FEAT_SHA3",
                             "hw.optional.armv8_2_sha3", "SHA3");
    append_apple_cpu_feature(info, &queried, "hw.optional.arm.FEAT_LSE",
                             "hw.optional.armv8_1_atomics", "LSE");
    append_apple_cpu_feature(info, &queried, "hw.optional.arm.FEAT_LSE2",
                             NULL, "LSE2");
    append_apple_cpu_feature(info, &queried, "hw.optional.arm.FEAT_LRCPC",
                             NULL, "LRCPC");
    append_apple_cpu_feature(info, &queried, "hw.optional.arm.FEAT_BTI",
                             NULL, "BTI");
    append_apple_cpu_feature(info, &queried, "hw.optional.arm.FEAT_PAuth",
                             NULL, "PointerAuth");
    append_apple_cpu_feature(info, &queried, "hw.optional.arm.FEAT_FP16",
                             "hw.optional.neon_fp16", "FP16");
    append_apple_cpu_feature(info, &queried, "hw.optional.AdvSIMD",
                             "hw.optional.neon", "AdvSIMD");

    if (info->cpu_features[0] != '\0')
    {
        set_text(info->cpu_features_source, sizeof(info->cpu_features_source),
                 "Apple hw.optional.* sysctl feature queries");
        set_text(info->cpu_feature_status, sizeof(info->cpu_feature_status),
                 "Positive Apple CPU feature sysctls only; missing keys remain unknown");
    }
    else if (queried > 0U)
    {
        set_text(info->cpu_features, sizeof(info->cpu_features),
                 "No queried feature reported enabled");
        set_text(info->cpu_features_source, sizeof(info->cpu_features_source),
                 "Apple hw.optional.* sysctl feature queries");
        set_text(info->cpu_feature_status, sizeof(info->cpu_feature_status),
                 "Feature keys queried; no positive result among queried keys");
    }
    else
    {
        set_text(info->cpu_feature_status, sizeof(info->cpu_feature_status),
                 "Apple ARM feature sysctl keys unavailable; features unknown");
    }
}
#endif


#if PLAT_OS == PLAT_ID_MACOS
/* Parses the leading decimal digits of a version string (the major number). */
static unsigned long parse_major_version(const char *version)
{
    unsigned long value;

    value = 0UL;
    while (*version >= '0' && *version <= '9')
    {
        unsigned long digit;
        digit = (unsigned long)(*version - '0');
        if (value > (ULONG_MAX - digit) / 10UL)
        {
            return 0UL;
        }
        value = value * 10UL + digit;
        version++;
    }
    return value;
}


/* macOS marketing names by major version (from memory; unknown versions
   simply get no name). */
static const char *macos_marketing_name(unsigned long major)
{
    switch (major)
    {
        case 11UL: return "Big Sur";
        case 12UL: return "Monterey";
        case 13UL: return "Ventura";
        case 14UL: return "Sonoma";
        case 15UL: return "Sequoia";
        case 26UL: return "Tahoe";
        default:   return NULL;
    }
}
#endif


static void collect_apple(SystemInfo *info)
{
    char version[64];
    char build[64];
    size_t length;
    size_t build_length;
#if PLAT_OS == PLAT_ID_MACOS
    const char *marketing_name;
    int translated;
    size_t translated_size;
#endif

    if (info == NULL)
    {
        return;
    }

    set_text(info->os_family, sizeof(info->os_family), PLAT_OS_NAME);
    set_text(info->product, sizeof(info->product), PLAT_OS_NAME);
    set_text(info->product_source, sizeof(info->product_source),
             "platform identity macro");
    set_text(info->libc, sizeof(info->libc), "Apple libSystem");
    set_text(info->runtime_status, sizeof(info->runtime_status),
             "Apple sysctl queries attempted; unavailable keys remain Unknown");

    version[0] = '\0';
    length = sizeof(version);
    if (sysctlbyname("kern.osproductversion", version, &length, NULL, 0) == 0)
    {
        version[sizeof(version) - 1] = '\0';
        if (version[0] != '\0')
        {
            set_text(info->os_version, sizeof(info->os_version), version);
            set_text(info->version_source, sizeof(info->version_source),
                     "sysctl kern.osproductversion");
#if PLAT_OS == PLAT_ID_MACOS
            marketing_name = macos_marketing_name(parse_major_version(version));
            if (marketing_name != NULL)
            {
                set_text(info->variant, sizeof(info->variant), marketing_name);
                set_text(info->variant_source, sizeof(info->variant_source),
                         "macOS major-version name mapping");
            }
#endif
        }
    }

    /* hw.model is commonly available on macOS; on other Apple platforms it
       may be absent, in which case the report keeps Unknown. */
    version[0] = '\0';
    length = sizeof(version);
    if (sysctlbyname("hw.model", version, &length, NULL, 0) == 0)
    {
        version[sizeof(version) - 1] = '\0';
        if (version[0] != '\0')
        {
            set_text(info->model, sizeof(info->model), version);
            set_text(info->hardware_source, sizeof(info->hardware_source),
                     "sysctl hw.model");
        }
    }

#if PLAT_OS == PLAT_ID_MACOS
    version[0] = '\0';
    length = sizeof(version);
    if (sysctlbyname("machdep.cpu.brand_string", version, &length, NULL, 0) == 0)
    {
        version[sizeof(version) - 1] = '\0';
        if (version[0] != '\0')
        {
            set_text(info->cpu_model, sizeof(info->cpu_model), version);
            set_text(info->cpu_source, sizeof(info->cpu_source),
                     "sysctl machdep.cpu.brand_string");
            set_text(info->cpu_metadata_status, sizeof(info->cpu_metadata_status),
                     "Apple CPU model string queried successfully");
        }
    }
#endif

    build[0] = '\0';
    build_length = sizeof(build);
    if (sysctlbyname("kern.osversion", build, &build_length, NULL, 0) == 0)
    {
        build[sizeof(build) - 1] = '\0';
        if (build[0] != '\0')
        {
            set_text(info->os_build, sizeof(info->os_build), build);
            set_text(info->build_source, sizeof(info->build_source),
                     "sysctl kern.osversion");
        }
    }

    /* Optional processor topology and feature names. Keys vary by Apple
       architecture/OS release; absence is not treated as a negative feature. */
    {
        int cpu_count;
        size_t cpu_count_size;

        cpu_count = 0;
        cpu_count_size = sizeof(cpu_count);
        if (sysctlbyname("hw.logicalcpu", &cpu_count, &cpu_count_size,
                         NULL, 0) == 0 && cpu_count > 0)
        {
            set_unsigned_long_text(info->logical_cpu_count,
                                   sizeof(info->logical_cpu_count),
                                   (unsigned long)cpu_count);
            set_text(info->processor_count_source,
                     sizeof(info->processor_count_source), "sysctl hw.logicalcpu");
        }
        cpu_count = 0;
        cpu_count_size = sizeof(cpu_count);
        if (sysctlbyname("hw.ncpu", &cpu_count, &cpu_count_size,
                         NULL, 0) == 0 && cpu_count > 0)
        {
            set_unsigned_long_text(info->configured_cpu_count,
                                   sizeof(info->configured_cpu_count),
                                   (unsigned long)cpu_count);
        }
    }

#if PLAT_OS == PLAT_ID_MACOS && PLAT_ARCH != PLAT_ARCH_ID_ARM64
    version[0] = '\0';
    length = sizeof(version);
    if (sysctlbyname("machdep.cpu.features", version, &length, NULL, 0) == 0 &&
        version[0] != '\0')
    {
        set_text(info->cpu_features, sizeof(info->cpu_features), version);
        set_text(info->cpu_features_source, sizeof(info->cpu_features_source),
                 "sysctl machdep.cpu.features");
        set_text(info->cpu_feature_status, sizeof(info->cpu_feature_status),
                 "Architecture-specific kernel feature string");
    }
#endif

#if PLAT_ARCH == PLAT_ARCH_ID_ARM64
    collect_apple_arm_cpu_features(info);
#endif

#if PLAT_OS == PLAT_ID_MACOS
    /* sysctl.proc_translated is an Apple-documented Rosetta process hint.
       Failure other than ENOENT is reported as Unknown, not as No. */
    translated = 0;
    translated_size = sizeof(translated);
    errno = 0;
    if (sysctlbyname("sysctl.proc_translated", &translated, &translated_size,
                     NULL, 0) == 0)
    {
        set_text(info->translation, sizeof(info->translation),
                 translated ? "Yes (Rosetta 2)" : "No");
    }
    else if (errno == ENOENT)
    {
        set_text(info->translation, sizeof(info->translation), "No");
    }
    else
    {
        set_text(info->translation, sizeof(info->translation), "Unknown");
    }
#endif
}

#endif


/* Runtime collectors are defined after the common dispatcher to keep the
   OS-specific APIs grouped. Their prototypes are provided here for C89. */
#if PLAT_OS == PLAT_ID_EMSCRIPTEN
static void collect_emscripten_runtime_info(SystemInfo *info);
#elif PLAT_OS == PLAT_ID_WASI
static void collect_wasi_runtime_info(SystemInfo *info);
#elif PLAT_OS == PLAT_ID_FUCHSIA
static void collect_fuchsia_runtime_info(SystemInfo *info);
#elif PLAT_OS == PLAT_ID_ZEPHYR
static void collect_zephyr_runtime_info(SystemInfo *info);
#elif PLAT_OS == PLAT_ID_RTEMS
static void collect_rtems_runtime_info(SystemInfo *info);
#elif PLAT_OS == PLAT_ID_NUTTX
static void collect_nuttx_runtime_info(SystemInfo *info);
#elif PLAT_OS == PLAT_ID_VXWORKS
static void collect_vxworks_runtime_info(SystemInfo *info);
#endif


/* ====================================================================
 * Main platform information dispatcher
 * ==================================================================== */

static void collect_system_info(SystemInfo *info)
{
    if (info == NULL)
    {
        return;
    }

    memset(info, 0, sizeof(*info));
    g_text_truncation_count = 0UL;
    set_text(info->os_family, sizeof(info->os_family), PLAT_OS_NAME);
    set_text(info->product, sizeof(info->product), "Unknown");
    set_text(info->edition, sizeof(info->edition), "Unknown");
    set_text(info->variant, sizeof(info->variant), "Unknown");
    set_text(info->os_variant_id, sizeof(info->os_variant_id), "Unknown");
    set_text(info->os_version, sizeof(info->os_version), "Unknown");
    set_text(info->os_release, sizeof(info->os_release), "Unknown");
    set_text(info->os_build, sizeof(info->os_build), "Unknown");
    set_text(info->os_revision, sizeof(info->os_revision), "Unknown");
    set_text(info->os_codename, sizeof(info->os_codename), "Unknown");
    set_text(info->os_id, sizeof(info->os_id), "Unknown");
    set_text(info->os_id_like, sizeof(info->os_id_like), "Unknown");
    set_text(info->os_cpe, sizeof(info->os_cpe), "Unknown");
    set_text(info->os_metadata_status, sizeof(info->os_metadata_status), "Not applicable");
    set_text(info->installation_type, sizeof(info->installation_type), "Unknown");
    set_text(info->registry_product_name, sizeof(info->registry_product_name), "Unknown");
    set_text(info->service_pack, sizeof(info->service_pack), "Unknown");
    set_text(info->build_lab, sizeof(info->build_lab), "Unknown");
    set_text(info->kernel_name, sizeof(info->kernel_name), "Unknown");
    set_text(info->kernel_version, sizeof(info->kernel_version), "Unknown");
    set_text(info->kernel_build, sizeof(info->kernel_build), "Unknown");
    set_text(info->machine, sizeof(info->machine), "Unknown");
    set_text(info->available_instruction_sets, sizeof(info->available_instruction_sets), "Unknown");
    set_text(info->architecture_32_name, sizeof(info->architecture_32_name), "Unknown");
    set_text(info->architecture_64_name, sizeof(info->architecture_64_name), "Unknown");
    set_text(info->native_platform_name, sizeof(info->native_platform_name), "Unknown");
    set_text(info->manufacturer, sizeof(info->manufacturer), "Unknown");
    set_text(info->brand, sizeof(info->brand), "Unknown");
    set_text(info->model, sizeof(info->model), "Unknown");
    set_text(info->system_family, sizeof(info->system_family), "Unknown");
    set_text(info->board_manufacturer, sizeof(info->board_manufacturer), "Unknown");
    set_text(info->device, sizeof(info->device), "Unknown");
    set_text(info->device_product, sizeof(info->device_product), "Unknown");
    set_text(info->process_abi, sizeof(info->process_abi), PLAT_ABI_NAME);
    set_text(info->device_abi_list, sizeof(info->device_abi_list), "Unknown");
    set_text(info->device_abi32_list, sizeof(info->device_abi32_list), "Unknown");
    set_text(info->device_abi64_list, sizeof(info->device_abi64_list), "Unknown");
    set_text(info->build_type, sizeof(info->build_type), "Unknown");
    set_text(info->build_flavor, sizeof(info->build_flavor), "Unknown");
    set_text(info->build_tags, sizeof(info->build_tags), "Unknown");
    set_text(info->build_fingerprint, sizeof(info->build_fingerprint), "Unknown");
    set_text(info->android_preview_api, sizeof(info->android_preview_api), "Unknown");
    set_text(info->hardware, sizeof(info->hardware), "Unknown");
    set_text(info->board, sizeof(info->board), "Unknown");
    set_text(info->security_patch, sizeof(info->security_patch), "Unknown");
    set_text(info->build_display, sizeof(info->build_display), "Unknown");
    set_text(info->composition_edition, sizeof(info->composition_edition), "Unknown");
    set_text(info->product_sku, sizeof(info->product_sku), "Unknown");
    set_text(info->product_type_code, sizeof(info->product_type_code), "Unknown");
    set_text(info->board_revision, sizeof(info->board_revision), "Unknown");
    set_text(info->os_image_id, sizeof(info->os_image_id), "Unknown");
    set_text(info->os_image_version, sizeof(info->os_image_version), "Unknown");
    set_text(info->os_release_type, sizeof(info->os_release_type), "Unknown");
    set_text(info->os_release_type_id, sizeof(info->os_release_type_id), "Unknown");
    set_text(info->android_build_incremental, sizeof(info->android_build_incremental), "Unknown");
    set_text(info->android_soc, sizeof(info->android_soc), "Unknown");
    set_text(info->android_board_platform, sizeof(info->android_board_platform), "Unknown");
    set_text(info->vendor_api_level, sizeof(info->vendor_api_level), "Unknown");
    set_text(info->bootloader, sizeof(info->bootloader), "Unknown");
    set_text(info->device_characteristics, sizeof(info->device_characteristics), "Unknown");
    set_text(info->cpu_vendor, sizeof(info->cpu_vendor), "Unknown");
    set_text(info->cpu_identifier, sizeof(info->cpu_identifier), "Unknown");
    set_text(info->cpu_feature_code, sizeof(info->cpu_feature_code), "Unknown");
    set_text(info->hardware_model_code, sizeof(info->hardware_model_code), "Unknown");
    set_text(info->soc_manufacturer, sizeof(info->soc_manufacturer), "Unknown");
    set_text(info->cpu_source, sizeof(info->cpu_source), "Unknown");
    set_text(info->cpu_model, sizeof(info->cpu_model), "Unknown");
    set_text(info->cpu_family, sizeof(info->cpu_family), "Unknown");
    set_text(info->cpu_model_number, sizeof(info->cpu_model_number), "Unknown");
    set_text(info->cpu_stepping, sizeof(info->cpu_stepping), "Unknown");
    set_text(info->cpu_implementer, sizeof(info->cpu_implementer), "Unknown");
    set_text(info->cpu_part, sizeof(info->cpu_part), "Unknown");
    set_text(info->cpu_architecture, sizeof(info->cpu_architecture), "Unknown");
    set_text(info->cpu_variant, sizeof(info->cpu_variant), "Unknown");
    set_text(info->cpu_revision, sizeof(info->cpu_revision), "Unknown");
    set_text(info->cpu_features, sizeof(info->cpu_features), "Unknown");
    set_text(info->cpu_features_source, sizeof(info->cpu_features_source), "Unknown");
    set_text(info->cpu_feature_masks, sizeof(info->cpu_feature_masks), "Unknown");
    set_text(info->cpu_feature_masks_source, sizeof(info->cpu_feature_masks_source), "Unknown");
    set_text(info->cpu_feature_status, sizeof(info->cpu_feature_status), "Not queried");
    set_text(info->logical_cpu_count, sizeof(info->logical_cpu_count), "Unknown");
    set_text(info->configured_cpu_count, sizeof(info->configured_cpu_count), "Unknown");
    set_text(info->processor_count_source, sizeof(info->processor_count_source), "Unknown");
    set_text(info->device_tree_model, sizeof(info->device_tree_model), "Unknown");
    set_text(info->device_tree_compatible, sizeof(info->device_tree_compatible), "Unknown");
    set_text(info->firmware_vendor, sizeof(info->firmware_vendor), "Unknown");
    set_text(info->firmware_version, sizeof(info->firmware_version), "Unknown");
    set_text(info->firmware_date, sizeof(info->firmware_date), "Unknown");
    set_text(info->virtualization, sizeof(info->virtualization), "Undetected");
    set_text(info->virtualization_source, sizeof(info->virtualization_source), "No recognized virtualization marker");
    set_text(info->runtime_status, sizeof(info->runtime_status), "Not queried");
    set_text(info->virtual_address_bits, sizeof(info->virtual_address_bits),
             "Not queried (platform-specific source required)");
    set_text(info->physical_address_bits, sizeof(info->physical_address_bits),
             "Not queried (platform-specific source required)");
    set_text(info->address_width_source, sizeof(info->address_width_source), "Unknown");
    set_text(info->runtime_api, sizeof(info->runtime_api), "Unknown");
    set_text(info->translation, sizeof(info->translation), "Not queried");
    set_text(info->libc, sizeof(info->libc), "Unknown");
    set_text(info->environment, sizeof(info->environment), "Undetected");
    set_text(info->environment_source, sizeof(info->environment_source), "Unknown");
    set_text(info->product_source, sizeof(info->product_source), "Unknown");
    set_text(info->version_source, sizeof(info->version_source), "Unknown");
    set_text(info->build_source, sizeof(info->build_source), "Unknown");
    set_text(info->revision_source, sizeof(info->revision_source), "Unknown");
    set_text(info->release_source, sizeof(info->release_source), "Unknown");
    set_text(info->edition_source, sizeof(info->edition_source), "Unknown");
    set_text(info->variant_source, sizeof(info->variant_source), "Unknown");
    set_text(info->machine_source, sizeof(info->machine_source), "Unknown");
    set_text(info->hardware_source, sizeof(info->hardware_source), "Unknown");
    info->page_size = 0UL;

    collect_page_size(info);
    collect_processor_counts(info);

#if PLAT_OS == PLAT_ID_WINDOWS
    collect_windows(info);
    collect_windows_machine(info);
    collect_windows_hardware(info);
    collect_windows_cpu(info);
    collect_windows_cpu_features(info);
    if (strcmp(info->translation, "No") == 0)
    {
        set_text(info->environment, sizeof(info->environment),
                 "Windows process on native machine");
        set_text(info->environment_source, sizeof(info->environment_source),
                 "IsWow64Process2 or native-machine fallback");
    }
    else if (strncmp(info->translation, "Yes", 3) == 0)
    {
        set_text(info->environment, sizeof(info->environment),
                 "Windows process under emulation or translation");
        set_text(info->environment_source, sizeof(info->environment_source),
                 "IsWow64Process2");
    }
    else
    {
        set_text(info->environment, sizeof(info->environment),
                 "Windows; translation status unknown");
        set_text(info->environment_source, sizeof(info->environment_source),
                 "IsWow64Process2 unavailable or failed");
    }
#elif PLAT_OS == PLAT_ID_EMSCRIPTEN
    collect_emscripten_runtime_info(info);
#elif PLAT_OS == PLAT_ID_WASI
    collect_wasi_runtime_info(info);
#elif PLAT_OS == PLAT_ID_FUCHSIA
    collect_fuchsia_runtime_info(info);
#elif PLAT_OS == PLAT_ID_ZEPHYR
    collect_zephyr_runtime_info(info);
#elif PLAT_OS == PLAT_ID_RTEMS
    collect_rtems_runtime_info(info);
#elif PLAT_OS == PLAT_ID_NUTTX
    collect_nuttx_runtime_info(info);
#elif PLAT_OS == PLAT_ID_VXWORKS
    collect_vxworks_runtime_info(info);
#elif PLAT_IS_CONSOLE
    set_text(info->runtime_status, sizeof(info->runtime_status),
             "Console SDK required; compile-time information only");
    set_text(info->product, sizeof(info->product), PLAT_DEVICE_NAME);
    set_text(info->product_source, sizeof(info->product_source),
             "platform device macro");
    set_text(info->kernel_name, sizeof(info->kernel_name), "Not queried");
    set_text(info->kernel_version, sizeof(info->kernel_version),
             "Console SDK required");
#elif PLAT_MAIN_HAS_UNAME
    set_text(info->runtime_status, sizeof(info->runtime_status),
             "POSIX uname/page-size queries attempted; OS-specific fields vary");
    collect_kernel_unix(info);

    #if PLAT_MAIN_HAS_BSD_SYSCTL
        collect_bsd_runtime_info(info);
    #elif PLAT_OS == PLAT_ID_SOLARIS
        collect_solaris_runtime_info(info);
    #elif PLAT_OS == PLAT_ID_LINUX
        collect_linux_distribution(info);
        collect_linux_extras(info);
#if PLAT_MAIN_HAS_GETAUXVAL
        collect_auxv_cpu_masks(info, "Linux getauxval(AT_HWCAP/AT_HWCAP2)");
#endif
    #elif PLAT_OS == PLAT_ID_ANDROID
        collect_android(info);
    #elif PLAT_OS == PLAT_ID_OHOS
        set_text(info->os_family, sizeof(info->os_family), "OpenHarmony");
        set_text(info->product, sizeof(info->product), "OpenHarmony");
        set_text(info->product_source, sizeof(info->product_source),
                 "platform OS macro");
        set_text(info->libc, sizeof(info->libc), "Unknown (runtime query unavailable)");
#if defined(PLAT_MAIN_USE_OHOS_SYSPARA)
        collect_ohos_runtime_info(info);
#else
        set_text(info->runtime_status, sizeof(info->runtime_status),
                 "OpenHarmony uname only; enable PLAT_MAIN_USE_OHOS_SYSPARA and link libsystemparam for syspara metadata");
#endif
    #elif PLAT_OS == PLAT_ID_AIX
        collect_aix_runtime_info(info);
    #elif PLAT_OS == PLAT_ID_HPUX
        collect_hpux_runtime_info(info);
    #elif PLAT_OS == PLAT_ID_QNX
        collect_qnx_runtime_info(info);
    #elif PLAT_OS == PLAT_ID_ZOS
        collect_zos_runtime_info(info);
    #elif PLAT_OS == PLAT_ID_HAIKU
        collect_haiku_runtime_info(info);
    #elif PLAT_IS_APPLE
        collect_apple(info);
    #endif
#if PLAT_OS == PLAT_ID_IBMI
    collect_ibmi_runtime_info(info);
#endif
#else
#if PLAT_OS == PLAT_ID_OPENVMS
    collect_openvms_runtime_info(info);
#elif PLAT_OS == PLAT_ID_MSDOS
    set_text(info->runtime_status, sizeof(info->runtime_status),
             "MS-DOS runtime identity depends on DOS extender and compiler runtime; compile-time identity only");
#else
    set_text(info->runtime_status, sizeof(info->runtime_status),
             "No verified native runtime collector for this target");
#endif
#if PLAT_OS != PLAT_ID_OPENVMS
    if (strcmp(PLAT_DEVICE_NAME, "Generic") != 0)
    {
        set_text(info->product, sizeof(info->product), PLAT_DEVICE_NAME);
        set_text(info->product_source, sizeof(info->product_source),
                 "platform device macro");
    }
    else
    {
        set_text(info->product, sizeof(info->product), PLAT_OS_NAME);
        set_text(info->product_source, sizeof(info->product_source),
                 "platform OS macro");
    }
    set_text(info->kernel_name, sizeof(info->kernel_name), "Not queried");
    set_text(info->kernel_version, sizeof(info->kernel_version),
             "Runtime query not implemented for this target");
#endif
#endif

#if defined(PLAT_MAIN_CUSTOM_RUNTIME_COLLECTOR)
    PLAT_MAIN_CUSTOM_RUNTIME_COLLECTOR(info);
#endif
}



/* ====================================================================
 * Emscripten / WebAssembly runtime identity
 * ==================================================================== */

#if PLAT_OS == PLAT_ID_EMSCRIPTEN
static void collect_emscripten_runtime_info(SystemInfo *info)
{
    int logical_cores;
    int threading_supported;
#if defined(__EMSCRIPTEN_major__) && defined(__EMSCRIPTEN_minor__) && \
    defined(__EMSCRIPTEN_tiny__)
    char text[96];
#endif

    if (info == NULL)
    {
        return;
    }

    set_text(info->os_family, sizeof(info->os_family), "Emscripten");
    set_text(info->product, sizeof(info->product),
             "Emscripten WebAssembly application");
    set_text(info->product_source, sizeof(info->product_source),
             "Emscripten compile/runtime environment");
    set_text(info->kernel_name, sizeof(info->kernel_name),
             "WebAssembly virtual machine");
    set_text(info->machine, sizeof(info->machine), "wasm runtime");
    set_text(info->machine_source, sizeof(info->machine_source),
             "Emscripten runtime; host CPU is not exposed by this API");
    set_text(info->environment, sizeof(info->environment),
             "Emscripten-hosted WebAssembly runtime");
    set_text(info->environment_source, sizeof(info->environment_source),
             "Emscripten runtime API");

    logical_cores = emscripten_num_logical_cores();
    if (logical_cores > 0)
    {
        set_unsigned_long_text(info->logical_cpu_count,
                               sizeof(info->logical_cpu_count),
                               (unsigned long)logical_cores);
        set_text(info->processor_count_source,
                 sizeof(info->processor_count_source),
                 "emscripten_num_logical_cores() / navigator.hardwareConcurrency");
    }

    threading_supported = emscripten_has_threading_support();
    if (threading_supported)
    {
        set_text(info->cpu_feature_status, sizeof(info->cpu_feature_status),
                 "WebAssembly shared-memory threading is available in this runtime");
    }
    else
    {
        set_text(info->cpu_feature_status, sizeof(info->cpu_feature_status),
                 "WebAssembly shared-memory threading is unavailable in this runtime");
    }

#if defined(__EMSCRIPTEN_major__) && defined(__EMSCRIPTEN_minor__) && \
    defined(__EMSCRIPTEN_tiny__)
    sprintf(text, "%d.%d.%d", __EMSCRIPTEN_major__,
            __EMSCRIPTEN_minor__, __EMSCRIPTEN_tiny__);
    set_text(info->os_version, sizeof(info->os_version), text);
    set_text(info->version_source, sizeof(info->version_source),
             "Emscripten compiler version macros");
#else
    set_text(info->os_version, sizeof(info->os_version),
             "Unknown (Emscripten version macros unavailable)");
#endif

    set_text(info->runtime_status, sizeof(info->runtime_status),
             "Emscripten runtime queried; browser/Node/standalone host identity is not inferred");
}
#endif


/* ====================================================================
 * WASI runtime identity
 * ==================================================================== */

#if PLAT_OS == PLAT_ID_WASI
static void collect_wasi_runtime_info(SystemInfo *info)
{
    if (info == NULL)
    {
        return;
    }

    set_text(info->os_family, sizeof(info->os_family), "WASI");
    set_text(info->product, sizeof(info->product),
             "WebAssembly System Interface environment");
    set_text(info->product_source, sizeof(info->product_source),
             "WASI target environment");
    set_text(info->kernel_name, sizeof(info->kernel_name),
             "WebAssembly virtual machine");
    set_text(info->machine, sizeof(info->machine), "wasm runtime");
    set_text(info->machine_source, sizeof(info->machine_source),
             "WASI module target; host CPU is not exposed by standard WASI");
    set_text(info->environment, sizeof(info->environment),
             "WASI sandbox (host implementation unknown)");
    set_text(info->environment_source, sizeof(info->environment_source),
             "WASI interface; host OS is not standardized");
    set_text(info->runtime_status, sizeof(info->runtime_status),
             "WASI runtime identified; host operating-system identity is not available through standard WASI");
}
#endif


/* ====================================================================
 * Fuchsia / Zircon runtime identity
 * ==================================================================== */

#if PLAT_OS == PLAT_ID_FUCHSIA
static void collect_fuchsia_runtime_info(SystemInfo *info)
{
    zx_string_view_t version;
    uint32_t cpu_count;
    uint32_t page_size;
    uint32_t cpu_features;
    char feature_text[64];

    if (info == NULL)
    {
        return;
    }

    version = zx_system_get_version_string();
    if (version.data != NULL && version.size > 0U)
    {
        /* Zircon guarantees this view is NUL-terminated and valid UTF-8. */
        set_text_span(info->kernel_version, sizeof(info->kernel_version),
                      version.data, version.size);
        set_text_span(info->kernel_build, sizeof(info->kernel_build),
                      version.data, version.size);
        set_text(info->version_source, sizeof(info->version_source),
                 "zx_system_get_version_string()");
        set_text(info->build_source, sizeof(info->build_source),
                 "zx_system_get_version_string()");
    }

    set_text(info->os_family, sizeof(info->os_family), "Fuchsia");
    set_text(info->product, sizeof(info->product), "Fuchsia");
    set_text(info->product_source, sizeof(info->product_source),
             "Fuchsia platform identity");
    set_text(info->kernel_name, sizeof(info->kernel_name), "Zircon");

    cpu_count = zx_system_get_num_cpus();
    if (cpu_count > 0U)
    {
        set_unsigned_long_text(info->logical_cpu_count,
                               sizeof(info->logical_cpu_count),
                               (unsigned long)cpu_count);
        set_text(info->processor_count_source,
                 sizeof(info->processor_count_source),
                 "zx_system_get_num_cpus()");
    }

    page_size = zx_system_get_page_size();
    if (page_size > 0U)
    {
        info->page_size = (unsigned long)page_size;
    }

#ifdef ZX_FEATURE_KIND_CPU
    cpu_features = 0U;
    if (zx_system_get_features(ZX_FEATURE_KIND_CPU, &cpu_features) == 0)
    {
        sprintf(feature_text, "Zircon CPU feature mask 0x%08lX",
                (unsigned long)cpu_features);
        set_text(info->cpu_features, sizeof(info->cpu_features), feature_text);
        set_text(info->cpu_features_source, sizeof(info->cpu_features_source),
                 "zx_system_get_features(ZX_FEATURE_KIND_CPU)");
        set_text(info->cpu_feature_status, sizeof(info->cpu_feature_status),
                 "Raw Zircon CPU feature mask; decode for the target architecture");
    }
#endif

    set_text(info->runtime_status, sizeof(info->runtime_status),
             "Fuchsia Zircon version, logical CPU count and page size queried");
}
#endif


/* ====================================================================
 * Embedded/RTOS runtime identity
 * ==================================================================== */

#if PLAT_OS == PLAT_ID_ZEPHYR
static void collect_zephyr_runtime_info(SystemInfo *info)
{
    unsigned long version;
    unsigned long major;
    unsigned long minor;
    unsigned long patch;
    char text[64];

    if (info == NULL)
    {
        return;
    }

    version = (unsigned long)sys_kernel_version_get();
    major = (version >> 24) & 0xFFUL;
    minor = (version >> 16) & 0xFFUL;
    patch = (version >> 8) & 0xFFUL;
    sprintf(text, "%lu.%lu.%lu", major, minor, patch);

    set_text(info->os_family, sizeof(info->os_family), "Zephyr");
    set_text(info->product, sizeof(info->product), "Zephyr RTOS");
    set_text(info->os_version, sizeof(info->os_version), text);
    set_text(info->kernel_name, sizeof(info->kernel_name), "Zephyr");
    set_text(info->kernel_version, sizeof(info->kernel_version), text);
    set_text(info->version_source, sizeof(info->version_source),
             "Zephyr sys_kernel_version_get()");
    set_text(info->runtime_status, sizeof(info->runtime_status),
             "Zephyr kernel version API succeeded");
#ifdef CONFIG_BOARD
    set_text(info->device, sizeof(info->device), CONFIG_BOARD);
    set_text(info->native_platform_name, sizeof(info->native_platform_name),
             CONFIG_BOARD);
#endif
#ifdef CONFIG_SOC
    set_text(info->hardware, sizeof(info->hardware), CONFIG_SOC);
#endif
#ifdef CONFIG_ARCH
    set_text(info->machine, sizeof(info->machine), CONFIG_ARCH);
    set_text(info->machine_source, sizeof(info->machine_source),
             "Zephyr CONFIG_ARCH build configuration");
#endif
}
#endif


#if PLAT_OS == PLAT_ID_RTEMS
static void collect_rtems_runtime_info(SystemInfo *info)
{
    const char *version;

    if (info == NULL)
    {
        return;
    }

    version = rtems_get_version_string();
    set_text(info->os_family, sizeof(info->os_family), "RTEMS");
    set_text(info->product, sizeof(info->product), "RTEMS Real-Time Operating System");
    set_text(info->kernel_name, sizeof(info->kernel_name), "RTEMS");
    if (version != NULL && version[0] != '\0')
    {
        set_text(info->os_version, sizeof(info->os_version), version);
        set_text(info->kernel_version, sizeof(info->kernel_version), version);
        set_text(info->version_source, sizeof(info->version_source),
                 "rtems_get_version_string()");
        set_text(info->runtime_status, sizeof(info->runtime_status),
                 "RTEMS version API succeeded");
    }
    else
    {
        set_text(info->runtime_status, sizeof(info->runtime_status),
                 "RTEMS version API returned no value");
    }
}
#endif


#if PLAT_OS == PLAT_ID_NUTTX
static void collect_nuttx_runtime_info(SystemInfo *info)
{
    if (info == NULL)
    {
        return;
    }

    set_text(info->os_family, sizeof(info->os_family), "NuttX");
    set_text(info->product, sizeof(info->product), "Apache NuttX RTOS");
    set_text(info->kernel_name, sizeof(info->kernel_name), "NuttX");
#ifdef CONFIG_VERSION_STRING
    set_text(info->os_version, sizeof(info->os_version), CONFIG_VERSION_STRING);
    set_text(info->kernel_version, sizeof(info->kernel_version), CONFIG_VERSION_STRING);
    set_text(info->version_source, sizeof(info->version_source),
             "nuttx/version.h CONFIG_VERSION_STRING");
#else
    set_text(info->runtime_status, sizeof(info->runtime_status),
             "NuttX version string not defined by generated version.h");
#endif
#ifdef CONFIG_VERSION_BUILD
    set_text(info->os_build, sizeof(info->os_build), CONFIG_VERSION_BUILD);
    set_text(info->build_source, sizeof(info->build_source),
             "nuttx/version.h CONFIG_VERSION_BUILD");
#endif
#ifdef CONFIG_ARCH
    set_text(info->machine, sizeof(info->machine), CONFIG_ARCH);
    set_text(info->machine_source, sizeof(info->machine_source),
             "NuttX CONFIG_ARCH build configuration");
#endif
#ifdef CONFIG_ARCH_BOARD
    set_text(info->device, sizeof(info->device), CONFIG_ARCH_BOARD);
    set_text(info->native_platform_name, sizeof(info->native_platform_name),
             CONFIG_ARCH_BOARD);
#endif
#ifdef CONFIG_ARCH_CHIP
    set_text(info->hardware, sizeof(info->hardware), CONFIG_ARCH_CHIP);
#endif
    if (strcmp(info->runtime_status, "Not queried") == 0)
    {
        set_text(info->runtime_status, sizeof(info->runtime_status),
                 "NuttX generated build metadata queried");
    }
}
#endif


#if PLAT_OS == PLAT_ID_VXWORKS
static void collect_vxworks_runtime_info(SystemInfo *info)
{
    char *model;
    char *bsp_revision;

    if (info == NULL)
    {
        return;
    }

    set_text(info->os_family, sizeof(info->os_family), "VxWorks");
    set_text(info->product, sizeof(info->product), "Wind River VxWorks");
    set_text(info->kernel_name, sizeof(info->kernel_name), "VxWorks");
    model = sysModel();
    if (model != NULL && model[0] != '\0')
    {
        set_text(info->model, sizeof(info->model), model);
        set_text(info->device, sizeof(info->device), model);
        set_text(info->hardware_source, sizeof(info->hardware_source),
                 "VxWorks BSP sysModel()");
    }
    bsp_revision = sysBspRev();
    if (bsp_revision != NULL && bsp_revision[0] != '\0')
    {
        set_text(info->os_build, sizeof(info->os_build), bsp_revision);
        set_text(info->build_source, sizeof(info->build_source),
                 "VxWorks BSP sysBspRev()");
    }
    set_text(info->runtime_status, sizeof(info->runtime_status),
             "VxWorks BSP model/revision APIs queried; kernel release is BSP-specific");
}
#endif


/* ====================================================================
 * Endianness: compile-time value or conservative runtime detection
 * ==================================================================== */

static const char *get_endianness(void)
{
#if defined(PLAT_ENDIAN_NAME)
    return PLAT_ENDIAN_NAME;
#else
    #if CHAR_BIT == 8
        unsigned short probe;
        const unsigned char *bytes;

        if (sizeof(probe) < 2)
        {
            return "Unknown (probe type has fewer than two bytes)";
        }
        probe = 1U;
        bytes = (const unsigned char *)&probe;

        if (bytes[0] == 1U)
        {
            return "Little";
        }
        if (bytes[sizeof(probe) - 1] == 1U)
        {
            return "Big";
        }
        return "Mixed or Unknown";
    #else
        return "Unknown (CHAR_BIT is not 8)";
    #endif
#endif
}


/* ====================================================================
 * Report output - every formatted output operation is checked
 * ==================================================================== */

static int write_field(FILE *out, const char *label, const char *value)
{
    if (out == NULL || label == NULL || value == NULL)
    {
        return -1;
    }

    if (fprintf(out, "%-14s: %s\n", label, value) < 0)
    {
        return -1;
    }
    return 0;
}


static int write_bits(FILE *out, const char *label, int bits)
{
    if (out == NULL || label == NULL)
    {
        return -1;
    }

    if (bits > 0)
    {
        if (fprintf(out, "%-14s: %d bits\n", label, bits) < 0)
        {
            return -1;
        }
    }
    else
    {
        if (fprintf(out, "%-14s: Unknown\n", label) < 0)
        {
            return -1;
        }
    }
    return 0;
}


static int write_page_size(FILE *out, unsigned long page_size)
{
    if (out == NULL)
    {
        return -1;
    }

    if (page_size > 0UL)
    {
        if (fprintf(out, "%-14s: %lu bytes\n", "Page size", page_size) < 0)
        {
            return -1;
        }
    }
    else
    {
        if (write_field(out, "Page size", "Unknown") != 0)
        {
            return -1;
        }
    }
    return 0;
}


static int write_target_api(FILE *out)
{
    if (out == NULL)
    {
        return -1;
    }

#if PLAT_OS == PLAT_ID_WINDOWS
    if (PLAT_TARGET_API > 0)
    {
        if (fprintf(out, "%-14s: 0x%04lX\n", "Target API",
                    (unsigned long)PLAT_TARGET_API) < 0)
        {
            return -1;
        }
    }
    else
    {
        if (write_field(out, "Target API", "Unknown") != 0)
        {
            return -1;
        }
    }
#else
    if (PLAT_TARGET_API > 0)
    {
        if (fprintf(out, "%-14s: %ld\n", "Target API",
                    (long)PLAT_TARGET_API) < 0)
        {
            return -1;
        }
    }
    else
    {
        if (write_field(out, "Target API", "Unknown") != 0)
        {
            return -1;
        }
    }
#endif

    return 0;
}


static int write_size_bits(FILE *out, const char *label, unsigned long size_bytes)
{
    if (out == NULL || label == NULL)
    {
        return -1;
    }

    if (fprintf(out, "%-22s: %lu bits\n", label,
                size_bytes * (unsigned long)CHAR_BIT) < 0)
    {
        return -1;
    }
    return 0;
}


static int write_report(FILE *out, const SystemInfo *info)
{
    if (out == NULL || info == NULL)
    {
        return -1;
    }

    /* Operating-system identity and release. */
    if (write_field(out, "OS family", info->os_family) != 0) return -1;
    if (write_field(out, "Product", info->product) != 0) return -1;
    if (write_field(out, "Edition ID", info->edition) != 0) return -1;
    if (write_field(out, "Variant", info->variant) != 0) return -1;
    if (write_field(out, "OS variant ID", info->os_variant_id) != 0) return -1;
    if (write_field(out, "OS version", info->os_version) != 0) return -1;
    if (write_field(out, "OS release", info->os_release) != 0) return -1;
    if (write_field(out, "OS build", info->os_build) != 0) return -1;
    if (write_field(out, "OS revision", info->os_revision) != 0) return -1;
    if (write_field(out, "OS codename", info->os_codename) != 0) return -1;
    if (write_field(out, "OS ID", info->os_id) != 0) return -1;
    if (write_field(out, "OS ID like", info->os_id_like) != 0) return -1;
    if (write_field(out, "OS CPE", info->os_cpe) != 0) return -1;
    if (write_field(out, "OS image ID", info->os_image_id) != 0) return -1;
    if (write_field(out, "OS image version", info->os_image_version) != 0) return -1;
    if (write_field(out, "OS release type", info->os_release_type) != 0) return -1;
    if (write_field(out, "OS release type ID", info->os_release_type_id) != 0) return -1;
    if (write_field(out, "OS metadata status", info->os_metadata_status) != 0) return -1;
    if (write_field(out, "Installation type", info->installation_type) != 0) return -1;
    if (write_field(out, "Registry ProductName", info->registry_product_name) != 0) return -1;
    if (write_field(out, "Composition edition", info->composition_edition) != 0) return -1;
    if (write_field(out, "Product SKU", info->product_sku) != 0) return -1;
    if (write_field(out, "Product type code", info->product_type_code) != 0) return -1;
    if (write_field(out, "Service pack", info->service_pack) != 0) return -1;
    if (write_field(out, "Build lab", info->build_lab) != 0) return -1;

    /* Kernel identity is deliberately independent from the OS product. */
    if (write_field(out, "Kernel name", info->kernel_name) != 0) return -1;
    if (write_field(out, "Kernel version", info->kernel_version) != 0) return -1;
    if (write_field(out, "Kernel build", info->kernel_build) != 0) return -1;

    /* Build target vs. the machine reported by the running environment. */
    if (write_field(out, "Process arch", PLAT_ARCH_NAME) != 0) return -1;
    if (write_field(out, "Reported machine", info->machine) != 0) return -1;
    if (write_field(out, "Available instruction sets", info->available_instruction_sets) != 0) return -1;
    if (write_field(out, "32-bit ISA name", info->architecture_32_name) != 0) return -1;
    if (write_field(out, "64-bit ISA name", info->architecture_64_name) != 0) return -1;
    if (write_field(out, "Native platform name", info->native_platform_name) != 0) return -1;
    if (write_bits(out, "Word size (header)", PLAT_WORD_BITS) != 0) return -1;
    if (write_bits(out, "Pointer bits (header)", PLAT_POINTER_BITS) != 0) return -1;
    if (write_bits(out, "C byte bits", CHAR_BIT) != 0) return -1;
    if (write_size_bits(out, "sizeof(char)", (unsigned long)sizeof(char)) != 0) return -1;
    if (write_size_bits(out, "sizeof(short)", (unsigned long)sizeof(short)) != 0) return -1;
    if (write_size_bits(out, "sizeof(int)", (unsigned long)sizeof(int)) != 0) return -1;
    if (write_size_bits(out, "sizeof(long)", (unsigned long)sizeof(long)) != 0) return -1;
    if (write_size_bits(out, "sizeof(pointer)", (unsigned long)sizeof(void *)) != 0) return -1;
    if (write_size_bits(out, "sizeof(size_t)", (unsigned long)sizeof(size_t)) != 0) return -1;
    if (write_size_bits(out, "sizeof(ptrdiff_t)", (unsigned long)sizeof(ptrdiff_t)) != 0) return -1;
    if (write_field(out, "Data model", PLAT_DATA_MODEL) != 0) return -1;
    if (write_field(out, "Endianness", get_endianness()) != 0) return -1;
    if (write_page_size(out, info->page_size) != 0) return -1;

    /* Device identity, particularly useful on Android. */
    if (write_field(out, "Manufacturer", info->manufacturer) != 0) return -1;
    if (write_field(out, "Brand", info->brand) != 0) return -1;
    if (write_field(out, "Model", info->model) != 0) return -1;
    if (write_field(out, "Device", info->device) != 0) return -1;
    if (write_field(out, "Device product", info->device_product) != 0) return -1;
    if (write_field(out, "Process ABI", info->process_abi) != 0) return -1;
    if (write_field(out, "Device ABI list", info->device_abi_list) != 0) return -1;
    if (write_field(out, "Device ABI32 list", info->device_abi32_list) != 0) return -1;
    if (write_field(out, "Device ABI64 list", info->device_abi64_list) != 0) return -1;
    if (write_field(out, "Build type", info->build_type) != 0) return -1;
    if (write_field(out, "Build flavor", info->build_flavor) != 0) return -1;
    if (write_field(out, "Build tags", info->build_tags) != 0) return -1;
    if (write_field(out, "Build fingerprint", info->build_fingerprint) != 0) return -1;
    if (write_field(out, "Android preview API", info->android_preview_api) != 0) return -1;
    if (write_field(out, "Hardware", info->hardware) != 0) return -1;
    if (write_field(out, "System family", info->system_family) != 0) return -1;
    if (write_field(out, "Board", info->board) != 0) return -1;
    if (write_field(out, "Board manufacturer", info->board_manufacturer) != 0) return -1;
    if (write_field(out, "Board revision", info->board_revision) != 0) return -1;
    if (write_field(out, "CPU vendor", info->cpu_vendor) != 0) return -1;
    if (write_field(out, "CPU identifier", info->cpu_identifier) != 0) return -1;
    if (write_field(out, "CPU feature code", info->cpu_feature_code) != 0) return -1;
    if (write_field(out, "Hardware model code", info->hardware_model_code) != 0) return -1;
    if (write_field(out, "SoC manufacturer", info->soc_manufacturer) != 0) return -1;
    if (write_field(out, "CPU source", info->cpu_source) != 0) return -1;
    if (write_field(out, "CPU model", info->cpu_model) != 0) return -1;
    if (write_field(out, "CPU family", info->cpu_family) != 0) return -1;
    if (write_field(out, "CPU model number", info->cpu_model_number) != 0) return -1;
    if (write_field(out, "CPU stepping", info->cpu_stepping) != 0) return -1;
    if (write_field(out, "CPU implementer", info->cpu_implementer) != 0) return -1;
    if (write_field(out, "CPU part", info->cpu_part) != 0) return -1;
    if (write_field(out, "CPU architecture", info->cpu_architecture) != 0) return -1;
    if (write_field(out, "CPU variant", info->cpu_variant) != 0) return -1;
    if (write_field(out, "CPU revision", info->cpu_revision) != 0) return -1;
    if (write_field(out, "CPU features", info->cpu_features) != 0) return -1;
    if (write_field(out, "CPU feature source", info->cpu_features_source) != 0) return -1;
    if (write_field(out, "CPU feature masks", info->cpu_feature_masks) != 0) return -1;
    if (write_field(out, "CPU masks source", info->cpu_feature_masks_source) != 0) return -1;
    if (write_field(out, "CPU feature status", info->cpu_feature_status) != 0) return -1;
    if (write_field(out, "Logical CPU count", info->logical_cpu_count) != 0) return -1;
    if (write_field(out, "Configured CPU count", info->configured_cpu_count) != 0) return -1;
    if (write_field(out, "CPU count source", info->processor_count_source) != 0) return -1;
    if (write_field(out, "Device Tree model", info->device_tree_model) != 0) return -1;
    if (write_field(out, "Device Tree compatible", info->device_tree_compatible) != 0) return -1;
    if (write_field(out, "Firmware vendor", info->firmware_vendor) != 0) return -1;
    if (write_field(out, "Firmware version", info->firmware_version) != 0) return -1;
    if (write_field(out, "Firmware date", info->firmware_date) != 0) return -1;
    if (write_field(out, "Hardware source", info->hardware_source) != 0) return -1;
    if (write_field(out, "Hardware status", info->hardware_status) != 0) return -1;
    if (write_field(out, "CPU metadata status", info->cpu_metadata_status) != 0) return -1;
    if (write_field(out, "Security patch", info->security_patch) != 0) return -1;
    if (write_field(out, "Build display", info->build_display) != 0) return -1;
    if (write_field(out, "Android incremental", info->android_build_incremental) != 0) return -1;
    if (write_field(out, "Android SoC", info->android_soc) != 0) return -1;
    if (write_field(out, "Android board platform", info->android_board_platform) != 0) return -1;
    if (write_field(out, "Android vendor API", info->vendor_api_level) != 0) return -1;
    if (write_field(out, "Bootloader", info->bootloader) != 0) return -1;
    if (write_field(out, "Device characteristics", info->device_characteristics) != 0) return -1;

    /* Runtime, ABI, and provenance. */
    if (write_field(out, "Runtime API", info->runtime_api) != 0) return -1;
    if (write_field(out, "Tier", PLAT_TIER_NAME) != 0) return -1;
    if (write_field(out, "Compiler", PLAT_COMPILER_NAME) != 0) return -1;
    if (write_field(out, "ABI", PLAT_ABI_NAME) != 0) return -1;
    if (write_field(out, "Target tag", PLAT_TARGET_TAG) != 0) return -1;
    if (write_field(out, "64-bit target", PLAT_IS_64BIT ? "Yes" : "No") != 0) return -1;
    if (write_field(out, "Translation", info->translation) != 0) return -1;
    if (write_field(out, "Virtualization", info->virtualization) != 0) return -1;
    if (write_field(out, "Virtualization source", info->virtualization_source) != 0) return -1;
    if (write_field(out, "Virtual address bits", info->virtual_address_bits) != 0) return -1;
    if (write_field(out, "Physical address bits", info->physical_address_bits) != 0) return -1;
    if (write_field(out, "Address width source", info->address_width_source) != 0) return -1;
    if (write_field(out, "C library", info->libc) != 0) return -1;
    if (write_field(out, "Runtime status", info->runtime_status) != 0) return -1;
    if (fprintf(out, "%-14s: %lu\n", "Text truncations",
                g_text_truncation_count) < 0) return -1;
    if (write_field(out, "Text status",
                    g_text_truncation_count == 0UL ?
                    "No bounded-copy truncation detected" :
                    "One or more fields were truncated; inspect values and increase buffers") != 0) return -1;
    if (write_field(out, "Environment", info->environment) != 0) return -1;
    if (write_field(out, "Environment source", info->environment_source) != 0) return -1;
    if (write_field(out, "Machine source", info->machine_source) != 0) return -1;
    if (write_field(out, "Product source", info->product_source) != 0) return -1;
    if (write_field(out, "Version source", info->version_source) != 0) return -1;
    if (write_field(out, "Release source", info->release_source) != 0) return -1;
    if (write_field(out, "Build source", info->build_source) != 0) return -1;
    if (write_field(out, "Revision source", info->revision_source) != 0) return -1;
    if (write_field(out, "Edition source", info->edition_source) != 0) return -1;
    if (write_field(out, "Variant source", info->variant_source) != 0) return -1;
    if (write_target_api(out) != 0) return -1;

    /* Detect deferred output errors before reporting success. */
    if (fflush(out) == EOF)
    {
        return -1;
    }

    return 0;
}


/* ====================================================================
 * Program entry point
 * ==================================================================== */

int main(void)
{
    SystemInfo info;
    int status;
#if PLAT_HAS_FILE_IO
    FILE *file;
    int file_status;
    int saved_errno;
#endif

    status = 0;
    collect_system_info(&info);

    /* Console output is attempted even if file creation later fails. */
    if (write_report(stdout, &info) != 0)
    {
        fprintf(stderr, "Error: failed while writing to standard output\n");
        status = 1;
    }

#if PLAT_HAS_FILE_IO
    file_status = 0;
    errno = 0;
    file = fopen(OUTPUT_FILE_NAME, "w");
    saved_errno = errno;

    if (file == NULL)
    {
        /* The system's own message tells apart a missing folder, a read-only
           file system, a permission problem, a full disk, and so on. */
        if (saved_errno != 0)
        {
            fprintf(stderr, "Error: cannot create %s (%s)\n",
                    OUTPUT_FILE_NAME, strerror(saved_errno));
        }
        else
        {
            fprintf(stderr, "Error: cannot create %s\n", OUTPUT_FILE_NAME);
        }
        file_status = 1;
    }
    else
    {
        if (write_report(file, &info) != 0)
        {
            fprintf(stderr, "Error: failed while writing %s\n", OUTPUT_FILE_NAME);
            file_status = 1;
        }

        /* Always close an opened file, even after a write failure. */
        if (fclose(file) == EOF)
        {
            fprintf(stderr, "Error: failed while closing %s\n", OUTPUT_FILE_NAME);
            file_status = 1;
        }

        if (file_status == 0)
        {
            if (fprintf(stdout, "\nSaved to: %s\n", OUTPUT_FILE_NAME) < 0 ||
                fflush(stdout) == EOF)
            {
                fprintf(stderr, "Error: failed while printing the save message\n");
                status = 1;
            }
        }
    }

    if (file_status != 0)
    {
        status = 1;
    }
#else
    if (fprintf(stdout, "\n(File output not available on this platform)\n") < 0 ||
        fflush(stdout) == EOF)
    {
        fprintf(stderr, "Error: failed while printing the file-output status\n");
        status = 1;
    }
#endif

    return status;
}
