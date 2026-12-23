/*
 * main.c (revision 6 - C89-compatible source)
 * -------------------------------------------
 * Collects compile-time platform information and runtime system details.
 * It prints a report to stdout and writes the same report to a file when
 * ordinary file I/O is enabled for the selected platform.
 *
 * Platform-specific runtime queries:
 *   Windows : RtlGetVersion, product name and feature release from the
 *             registry, native machine via IsWow64Process2 (with fallbacks),
 *             emulation detection, page size
 *   Linux   : uname, os-release, C library, WSL/container hints, page size
 *   Android : uname, system properties, page size
 *   Apple   : uname, sysctlbyname, marketing name (macOS), Rosetta detection
 *   OpenHarmony / HP-UX / z/OS / BSD / other POSIX: uname and page size
 *   Consoles / bare-metal / other targets: compile-time information only
 *
 * The source follows C89 declaration and syntax rules. It still requires a
 * C library implementation that provides stdio. On embedded targets, the
 * application must connect stdout/stderr to a usable output device.
 *
 * Example builds:
 *   gcc -std=c89 -Wall -Wextra -pedantic -o platform_info main.c
 *   cl /TC /W4 /utf-8 main.c
 */

/* Must precede the Microsoft CRT headers. */
#if defined(_MSC_VER) && !defined(_CRT_SECURE_NO_WARNINGS)
    #define _CRT_SECURE_NO_WARNINGS
#endif

#include <stdio.h>
#include <string.h>
#include <limits.h>
#include <errno.h>

#include "platform.h"


/* ====================================================================
 * Platform-specific headers
 * ==================================================================== */

#if PLAT_OS == PLAT_ID_WINDOWS
    #include <windows.h>
#elif PLAT_IS_POSIX
    #include <sys/utsname.h>
    #include <unistd.h>

    #if PLAT_IS_APPLE
        #include <sys/types.h>
        #include <sys/sysctl.h>
    #endif

    #if PLAT_OS == PLAT_ID_ANDROID
        #include <sys/system_properties.h>
    #endif

    /* gnu_get_libc_version() exists only in glibc. __GLIBC__ is defined by
       the C library headers already included above. */
    #if PLAT_OS == PLAT_ID_LINUX && defined(__GLIBC__)
        #include <gnu/libc-version.h>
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
    char product[160];
    char kernel[160];
    char machine[128];
    char runtime_api[32];
    char translation[128];  /* running under emulation or translation? */
    char libc[64];          /* C library                               */
    char environment[96];   /* native, WSL, container ...              */
    char edition[96];       /* Windows edition (Home, Pro, Server Core) */
    char form_factor[64];   /* Android: tablet, tv, watch, automotive   */
    unsigned long page_size;
} SystemInfo;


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
        return 1;
    }
    return 0;
}


#if PLAT_IS_POSIX || PLAT_OS == PLAT_ID_WINDOWS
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
        return 1;
    }

    if (i > 0 && second[0] != '\0')
    {
        if (i >= size - 1)
        {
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
#elif PLAT_IS_POSIX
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


/* ====================================================================
 * Windows
 * ==================================================================== */

#if PLAT_OS == PLAT_ID_WINDOWS

typedef LONG (WINAPI *RtlGetVersionFn)(PRTL_OSVERSIONINFOW);
typedef BOOL (WINAPI *IsWow64Process2Fn)(HANDLE, USHORT *, USHORT *);
typedef void (WINAPI *GetNativeSystemInfoFn)(LPSYSTEM_INFO);
typedef LONG (WINAPI *RegOpenKeyExAFn)(HKEY, LPCSTR, DWORD, REGSAM, PHKEY);
typedef LONG (WINAPI *RegQueryValueExAFn)(HKEY, LPCSTR, LPDWORD, LPDWORD,
                                          LPBYTE, LPDWORD);
typedef LONG (WINAPI *RegCloseKeyFn)(HKEY);

/* Machine numbers from the PE format. Defined here so that old SDK headers
   are not required. */
#define PLAT_PE_MACHINE_I386  0x014CU
#define PLAT_PE_MACHINE_ARMNT 0x01C4U
#define PLAT_PE_MACHINE_IA64  0x0200U
#define PLAT_PE_MACHINE_AMD64 0x8664U
#define PLAT_PE_MACHINE_ARM64 0xAA64U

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
}


/* Reads one string value from HKLM\SOFTWARE\Microsoft\Windows NT\CurrentVersion.
   advapi32 is loaded dynamically so that no extra import library is needed.
   Returns 1 and a non-empty string on success, otherwise 0. */
static int read_current_version_value(const char *value_name,
                                      char *output, size_t output_size)
{
    HMODULE advapi32;
    RegOpenKeyExAFn reg_open;
    RegQueryValueExAFn reg_query;
    RegCloseKeyFn reg_close;
    HKEY key;
    DWORD type;
    DWORD size;
    int ok;

    if (value_name == NULL || output == NULL || output_size < 2)
    {
        return 0;
    }

    output[0] = '\0';
    ok = 0;

    advapi32 = LoadLibraryA("advapi32.dll");
    if (advapi32 == NULL)
    {
        return 0;
    }

    reg_open = (RegOpenKeyExAFn)(void (*)(void))GetProcAddress(advapi32, "RegOpenKeyExA");
    reg_query = (RegQueryValueExAFn)(void (*)(void))GetProcAddress(advapi32, "RegQueryValueExA");
    reg_close = (RegCloseKeyFn)(void (*)(void))GetProcAddress(advapi32, "RegCloseKey");

    if (reg_open != NULL && reg_query != NULL && reg_close != NULL)
    {
        key = NULL;
        if (reg_open(HKEY_LOCAL_MACHINE,
                     "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion",
                     0, KEY_READ | KEY_WOW64_64KEY, &key) == ERROR_SUCCESS)
        {
            type = 0;
            size = (DWORD)(output_size - 1);
            if (reg_query(key, value_name, NULL, &type,
                          (LPBYTE)output, &size) == ERROR_SUCCESS &&
                type == REG_SZ)
            {
                output[output_size - 1] = '\0';
                if (output[0] != '\0')
                {
                    ok = 1;
                }
            }
            reg_close(key);
        }
    }

    FreeLibrary(advapi32);

    if (!ok)
    {
        output[0] = '\0';
    }
    return ok;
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


/* Server names. For 10.0 only exact build numbers are named (a range test
   would mislabel the in-between semi-annual releases). The numbers 14393,
   17763, 20348, 25398 and 26100 were cross-checked against Microsoft release
   information and several independent tables; builds shared with a client
   release (17763 is also Windows 10 1809) are told apart by the product type. */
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
        if (build == 25398UL)
        {
            return "Windows Server 23H2";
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
    char text[128];
    char base[96];
    char release[48];
    char edition_id[48];
    char install_type[32];
    const char *name;
    int is_server;

    if (info == NULL)
    {
        return;
    }

    ntdll = GetModuleHandleA("ntdll.dll");
    if (ntdll == NULL)
    {
        return;
    }

    rtl_get_version = (RtlGetVersionFn)(void (*)(void))GetProcAddress(ntdll, "RtlGetVersion");
    if (rtl_get_version == NULL)
    {
        return;
    }

    memset(&version, 0, sizeof(version));
    version.dwOSVersionInfoSize = (DWORD)sizeof(version);

    /* RtlGetVersion returns STATUS_SUCCESS (zero) on success. */
    if (rtl_get_version((PRTL_OSVERSIONINFOW)&version) != 0)
    {
        return;
    }

    /* The fields below are DWORD values, so this fixed buffer is sufficient. */
    sprintf(text, "NT %lu.%lu.%lu",
            (unsigned long)version.dwMajorVersion,
            (unsigned long)version.dwMinorVersion,
            (unsigned long)version.dwBuildNumber);
    set_text(info->kernel, sizeof(info->kernel), text);

    is_server = (version.wProductType != VER_NT_WORKSTATION);
    if (is_server)
    {
        name = windows_server_name((unsigned long)version.dwMajorVersion,
                                   (unsigned long)version.dwMinorVersion,
                                   (unsigned long)version.dwBuildNumber);
    }
    else
    {
        name = windows_client_name((unsigned long)version.dwMajorVersion,
                                   (unsigned long)version.dwMinorVersion,
                                   (unsigned long)version.dwBuildNumber);
    }

    if (name != NULL)
    {
        set_text(base, sizeof(base), name);
    }
    else if (is_server)
    {
        sprintf(text, "Windows Server (build %lu)",
                (unsigned long)version.dwBuildNumber);
        set_text(base, sizeof(base), text);
    }
    else
    {
        sprintf(text, "Windows NT %lu.%lu",
                (unsigned long)version.dwMajorVersion,
                (unsigned long)version.dwMinorVersion);
        set_text(base, sizeof(base), text);
    }

    /* Feature release such as 22H2 or 24H2 (Windows 10 and later only).
       DisplayVersion exists from 20H2; ReleaseId covers the older ones. */
    release[0] = '\0';
    if (version.dwMajorVersion == 10UL)
    {
        if (!read_current_version_value("DisplayVersion", release, sizeof(release)))
        {
            read_current_version_value("ReleaseId", release, sizeof(release));
        }
    }

    if (release[0] != '\0')
    {
        join_text(info->product, sizeof(info->product), base, release);
    }
    else
    {
        set_text(info->product, sizeof(info->product), base);
    }

    /* Edition (Home, Professional, Enterprise, ServerStandard ...) and the
       installation type ("Client", "Server", "Server Core" ...) tell Home
       from Pro and a Server Core install from a full one. Both registry
       values are well known but not yet checked against Microsoft's own
       documentation. */
    edition_id[0] = '\0';
    install_type[0] = '\0';
    if (read_current_version_value("EditionID", edition_id, sizeof(edition_id)))
    {
        if (read_current_version_value("InstallationType", install_type,
                                       sizeof(install_type)))
        {
            sprintf(text, "%s (%s)", edition_id, install_type);
            set_text(info->edition, sizeof(info->edition), text);
        }
        else
        {
            set_text(info->edition, sizeof(info->edition), edition_id);
        }
    }
}

#endif


/* ====================================================================
 * POSIX: kernel release and machine name
 * ==================================================================== */

#if PLAT_IS_POSIX
static void collect_kernel_unix(SystemInfo *info)
{
    struct utsname name;

    if (info == NULL)
    {
        return;
    }

    if (uname(&name) == 0)
    {
        join_text(info->kernel, sizeof(info->kernel), name.sysname, name.release);
        set_text(info->machine, sizeof(info->machine), name.machine);

        /* Linux, Android, and Apple have dedicated product-version sources.
           Do not mislabel a kernel release as their user-visible OS version
           when those dedicated queries are unavailable. */
#if PLAT_OS == PLAT_ID_LINUX || PLAT_OS == PLAT_ID_ANDROID || \
    PLAT_OS == PLAT_ID_OHOS || PLAT_IS_APPLE
        set_text(info->product, sizeof(info->product), PLAT_OS_NAME);
#else
        /* For generic POSIX targets, uname release is the available fallback. */
        join_text(info->product, sizeof(info->product), PLAT_OS_NAME, name.release);
#endif
    }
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


/* Reads one complete line, discarding a line that exceeds the buffer. */
static int read_text_line(FILE *file, char *buffer, size_t size)
{
    size_t used;
    int ch;
    int got_character;
    int too_long;

    if (file == NULL || buffer == NULL || size == 0)
    {
        return OS_RELEASE_LINE_ERR;
    }

    used = 0;
    got_character = 0;
    too_long = 0;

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


/*
 * Return values:
 *   OS_RELEASE_OK          file was read successfully
 *   OS_RELEASE_NOT_FOUND   path does not exist (fallback may be attempted)
 *   OS_RELEASE_ERROR       another open/read/close error occurred
 */
static int read_os_release_file(const char *path,
                                char *pretty_name, size_t pretty_size,
                                char *name, size_t name_size,
                                char *version, size_t version_size)
{
    FILE *file;
    char line[1024] = "";
    char *key;
    int line_status;
    int read_ok;

    if (pretty_name == NULL || name == NULL || version == NULL ||
        pretty_size == 0 || name_size == 0 || version_size == 0 || path == NULL)
    {
        return OS_RELEASE_ERROR;
    }

    pretty_name[0] = '\0';
    name[0] = '\0';
    version[0] = '\0';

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
        if (line_status == OS_RELEASE_LINE_LONG)
        {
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

        if (strncmp(key, "PRETTY_NAME=", 12) == 0)
        {
            decode_os_release_value(key + 12, pretty_name, pretty_size);
        }
        else if (strncmp(key, "NAME=", 5) == 0)
        {
            decode_os_release_value(key + 5, name, name_size);
        }
        else if (strncmp(key, "VERSION_ID=", 11) == 0)
        {
            decode_os_release_value(key + 11, version, version_size);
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
        pretty_name[0] = '\0';
        name[0] = '\0';
        version[0] = '\0';
        return OS_RELEASE_ERROR;
    }

    return OS_RELEASE_OK;
}


static void collect_linux_distribution(SystemInfo *info)
{
    char pretty_name[160];
    char name[96];
    char version[64];
    int result;

    if (info == NULL)
    {
        return;
    }

    pretty_name[0] = '\0';
    name[0] = '\0';
    version[0] = '\0';

    result = read_os_release_file(PLAT_OS_RELEASE_ETC_PATH,
                                  pretty_name, sizeof(pretty_name),
                                  name, sizeof(name),
                                  version, sizeof(version));

    /* The /usr/lib file is consulted only when /etc/os-release is absent. */
    if (result == OS_RELEASE_NOT_FOUND)
    {
        result = read_os_release_file(PLAT_OS_RELEASE_USR_PATH,
                                      pretty_name, sizeof(pretty_name),
                                      name, sizeof(name),
                                      version, sizeof(version));
    }

    if (result != OS_RELEASE_OK)
    {
        return;
    }

    if (pretty_name[0] != '\0')
    {
        set_text(info->product, sizeof(info->product), pretty_name);
    }
    else if (name[0] != '\0' && version[0] != '\0')
    {
        join_text(info->product, sizeof(info->product), name, version);
    }
    else if (name[0] != '\0')
    {
        set_text(info->product, sizeof(info->product), name);
    }
}


/* Returns 1 when the file can be opened for reading. */
static int plat_file_exists(const char *path)
{
    FILE *file;

    file = fopen(path, "r");
    if (file == NULL)
    {
        return 0;
    }
    fclose(file);
    return 1;
}


/*
 * C library name and a best-effort guess at the execution environment.
 * The environment checks are heuristics: they can miss unusual setups, so the
 * fallback text says "undetected" rather than claiming a native system.
 */
static void collect_linux_extras(SystemInfo *info)
{
    FILE *file;
    char line[256];
    int is_wsl;

    if (info == NULL)
    {
        return;
    }

#if defined(__GLIBC__)
    join_text(info->libc, sizeof(info->libc), "glibc", gnu_get_libc_version());
#elif defined(__UCLIBC__)
    set_text(info->libc, sizeof(info->libc), "uClibc");
#else
    /* musl defines no macro on purpose, so it cannot be named here. */
    set_text(info->libc, sizeof(info->libc), "Not glibc (musl or other)");
#endif

    /* WSL 1 and WSL 2 both put "Microsoft"/"microsoft" or "WSL" in the
       kernel release string. */
    is_wsl = 0;
    file = fopen("/proc/sys/kernel/osrelease", "r");
    if (file != NULL)
    {
        if (fgets(line, sizeof(line), file) != NULL)
        {
            if (strstr(line, "icrosoft") != NULL || strstr(line, "WSL") != NULL)
            {
                is_wsl = 1;
            }
        }
        fclose(file);
    }

    if (is_wsl)
    {
        set_text(info->environment, sizeof(info->environment),
                 "WSL (Windows Subsystem for Linux)");
    }
    else if (plat_file_exists("/.dockerenv"))
    {
        set_text(info->environment, sizeof(info->environment),
                 "Container (Docker)");
    }
    else if (plat_file_exists("/run/.containerenv"))
    {
        set_text(info->environment, sizeof(info->environment),
                 "Container (Podman or compatible)");
    }
    else
    {
        set_text(info->environment, sizeof(info->environment),
                 "Native or undetected");
    }
}

#endif


/* ====================================================================
 * Android: release and API level from system properties
 * ==================================================================== */

#if PLAT_OS == PLAT_ID_ANDROID
static int get_android_property(const char *property_name,
                                char *output, size_t output_size)
{
    char value[PROP_VALUE_MAX];
    int length;

    if (property_name == NULL || output == NULL || output_size == 0)
    {
        return 0;
    }

    output[0] = '\0';
    value[0] = '\0';
    /* Keep this API for builds targeting Android 21 and later. It is
       deprecated in newer Android releases, but remains the compatibility
       path needed by our current minimum API target. */
    length = __system_property_get(property_name, value);

    if (length <= 0)
    {
        return 0;
    }

    value[sizeof(value) - 1] = '\0';
    set_text(output, output_size, value);
    return output[0] != '\0';
}


static void collect_android(SystemInfo *info)
{
    char release[PROP_VALUE_MAX];
    char api[PROP_VALUE_MAX];
    char characteristics[PROP_VALUE_MAX];

    if (info == NULL)
    {
        return;
    }

    if (get_android_property("ro.build.version.release",
                             release, sizeof(release)))
    {
        join_text(info->product, sizeof(info->product), "Android", release);
    }

    if (get_android_property("ro.build.version.sdk", api, sizeof(api)))
    {
        set_text(info->runtime_api, sizeof(info->runtime_api), api);
    }

    /* ro.build.characteristics lists the device class (for example "tablet",
       "tv", "watch" or "automotive"; plain phones usually say "default").
       The property is well known but not yet checked on real devices. */
    if (get_android_property("ro.build.characteristics",
                             characteristics, sizeof(characteristics)))
    {
        set_text(info->form_factor, sizeof(info->form_factor), characteristics);
    }

    set_text(info->libc, sizeof(info->libc), "Bionic");
}
#endif


/* ====================================================================
 * Apple: user-visible OS version through sysctlbyname
 * ==================================================================== */

#if PLAT_IS_APPLE

/* Appends text to the string already stored in the buffer.
   Returns 0 when complete, 1 when truncated, -1 for invalid arguments. */
static int append_text(char *destination, size_t size, const char *suffix)
{
    size_t used;

    if (destination == NULL || suffix == NULL || size == 0)
    {
        return -1;
    }

    used = strlen(destination);
    if (used >= size)
    {
        return -1;
    }
    return set_text(destination + used, size - used, suffix);
}


/* Parses the leading decimal digits of a version string (the major number). */
static unsigned long parse_major_version(const char *version)
{
    unsigned long value;

    value = 0UL;
    while (*version >= '0' && *version <= '9')
    {
        value = value * 10UL + (unsigned long)(*version - '0');
        if (value > 100000UL)
        {
            break;
        }
        version++;
    }
    return value;
}


#if PLAT_OS == PLAT_ID_MACOS
/* macOS marketing names by major version. Apple moved to year-based version
   numbers in 2025 (26 = Tahoe) and macOS 27 "Golden Gate" was released on
   14 September 2026 (Macworld). 11 (Big Sur) and 12 (Monterey) are from
   memory. Unknown versions simply get no name. */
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
        case 27UL: return "Golden Gate";
        default:   return NULL;
    }
}
#endif


static void collect_apple(SystemInfo *info)
{
    char version[64];
    size_t length;
#if PLAT_OS == PLAT_ID_MACOS
    const char *marketing_name;
    int translated;
    size_t translated_size;
#endif

    if (info == NULL)
    {
        return;
    }

    version[0] = '\0';
    length = sizeof(version);

    if (sysctlbyname("kern.osproductversion", version, &length, NULL, 0) == 0)
    {
        version[sizeof(version) - 1] = '\0';
        if (version[0] != '\0')
        {
            join_text(info->product, sizeof(info->product), PLAT_OS_NAME, version);

#if PLAT_OS == PLAT_ID_MACOS
            marketing_name = macos_marketing_name(parse_major_version(version));
            if (marketing_name != NULL)
            {
                append_text(info->product, sizeof(info->product), " (");
                append_text(info->product, sizeof(info->product), marketing_name);
                append_text(info->product, sizeof(info->product), ")");
            }
#endif
        }
    }

#if PLAT_OS == PLAT_ID_MACOS
    /* Rosetta 2: sysctl.proc_translated is 1 for a translated process and
       the name is missing (ENOENT) where nothing is translated. This follows
       Apple's own documentation example. Not yet run on a real Mac. */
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


/* ====================================================================
 * Main platform information dispatcher
 * ==================================================================== */

static void collect_system_info(SystemInfo *info)
{
    if (info == NULL)
    {
        return;
    }

    set_text(info->product, sizeof(info->product), "Unknown");
    set_text(info->kernel, sizeof(info->kernel), "Unknown");
    set_text(info->machine, sizeof(info->machine), "Unknown");
    set_text(info->runtime_api, sizeof(info->runtime_api), "Unknown");
    set_text(info->translation, sizeof(info->translation), "Not queried");
    set_text(info->libc, sizeof(info->libc), "Not queried");
    set_text(info->environment, sizeof(info->environment), "Not queried");
    set_text(info->edition, sizeof(info->edition), "Not queried");
    set_text(info->form_factor, sizeof(info->form_factor), "Not queried");
    info->page_size = 0UL;

    collect_page_size(info);

#if PLAT_OS == PLAT_ID_WINDOWS
    collect_windows(info);
    collect_windows_machine(info);
#elif PLAT_IS_CONSOLE
    set_text(info->product, sizeof(info->product), PLAT_DEVICE_NAME);
    set_text(info->kernel, sizeof(info->kernel),
             "Not queried (console SDK required)");
#elif PLAT_IS_POSIX
    collect_kernel_unix(info);

    #if PLAT_OS == PLAT_ID_LINUX
        collect_linux_distribution(info);
        collect_linux_extras(info);
    #elif PLAT_OS == PLAT_ID_ANDROID
        collect_android(info);
    #elif PLAT_OS == PLAT_ID_OHOS
        /* OpenHarmony uses musl; the OS version has no portable C query here. */
        set_text(info->libc, sizeof(info->libc), "musl");
    #elif PLAT_IS_APPLE
        collect_apple(info);
    #endif
#else
    if (strcmp(PLAT_DEVICE_NAME, "Generic") != 0)
    {
        set_text(info->product, sizeof(info->product), PLAT_DEVICE_NAME);
    }
    else
    {
        set_text(info->product, sizeof(info->product), PLAT_OS_NAME);
    }
    set_text(info->kernel, sizeof(info->kernel),
             "Not queried (compile-time information only)");
#endif
}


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


static int write_report(FILE *out, const SystemInfo *info)
{
    if (out == NULL || info == NULL)
    {
        return -1;
    }

    if (write_field(out, "OS", PLAT_OS_NAME) != 0)
        return -1;
    if (write_field(out, "Device", PLAT_DEVICE_NAME) != 0)
        return -1;
    if (write_field(out, "Product", info->product) != 0)
        return -1;
    if (write_field(out, "Kernel", info->kernel) != 0)
        return -1;
    if (write_field(out, "Machine", info->machine) != 0)
        return -1;
    if (write_field(out, "Architecture", PLAT_ARCH_NAME) != 0)
        return -1;
    if (write_bits(out, "Word size", PLAT_WORD_BITS) != 0)
        return -1;
    if (write_bits(out, "Pointer size", PLAT_POINTER_BITS) != 0)
        return -1;
    if (write_field(out, "Data model", PLAT_DATA_MODEL) != 0)
        return -1;
    if (write_field(out, "Endianness", get_endianness()) != 0)
        return -1;
    if (write_page_size(out, info->page_size) != 0)
        return -1;
    if (write_field(out, "Runtime API", info->runtime_api) != 0)
        return -1;
    if (write_field(out, "Tier", PLAT_TIER_NAME) != 0)
        return -1;
    if (write_field(out, "Compiler", PLAT_COMPILER_NAME) != 0)
        return -1;
    if (write_field(out, "ABI", PLAT_ABI_NAME) != 0)
        return -1;
    if (write_field(out, "Target tag", PLAT_TARGET_TAG) != 0)
        return -1;
    if (write_field(out, "64-bit", PLAT_IS_64BIT ? "Yes" : "No") != 0)
        return -1;
    if (write_field(out, "Translation", info->translation) != 0)
        return -1;
    if (write_field(out, "C library", info->libc) != 0)
        return -1;
    if (write_field(out, "Environment", info->environment) != 0)
        return -1;
    if (write_field(out, "Edition", info->edition) != 0)
        return -1;
    if (write_field(out, "Form factor", info->form_factor) != 0)
        return -1;
    if (write_target_api(out) != 0)
        return -1;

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
