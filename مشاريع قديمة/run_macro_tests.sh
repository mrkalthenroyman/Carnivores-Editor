#!/bin/bash
# Preprocessor-only regression tests for platform.h.
#
# WHAT THIS PROVES: given a set of predefined macros, platform.h picks the
# expected OS, architecture, pointer size, data model, ABI and tag.
# WHAT IT DOES NOT PROVE: that a real compiler defines those macros. That is
# what build_matrix.sh and TESTING.md are for.
#
# Usage: ./run_macro_tests.sh [path-to-folder-with-platform.h]   (needs gcc)
set -u
HERE="$(cd "$(dirname "$0")" && pwd)"
SRC="${1:-$HERE/..}"
CC="${CC:-gcc}"
command -v "$CC" >/dev/null 2>&1 || { echo "SKIP: $CC not found"; exit 2; }

NOLIN="-U__linux__ -U__linux -Ulinux -U__gnu_linux__ -U__unix__ -U__unix -Uunix"
NOX86="-U__x86_64__ -U__x86_64 -U__amd64__ -U__amd64"
P32="-U__SIZEOF_POINTER__ -D__SIZEOF_POINTER__=4 -U__LP64__ -U_LP64 -DFAKE_ILP32"
P64="-DFAKE_LP64"
BE="-U__BYTE_ORDER__ -D__BYTE_ORDER__=__ORDER_BIG_ENDIAN__"

pass=0; fail=0
run() {   # run "name" "expected k=v;k=v" flags...
  local name="$1" expected="$2"; shift 2
  local out
  out="$("$CC" -E -P -x c -I "$HERE/fake" -I "$SRC" "$@" "$HERE/macro_probe.in" 2>&1 \
        | sed -E 's/ZZ_//; s/= */=/; s/" "//g; s/"//g; s/ +$//')"
  local ok=1 pair key want got
  local IFS=';'
  for pair in $expected; do
    key="${pair%%=*}"; want="${pair#*=}"
    got="$(printf '%s\n' "$out" | sed -n "s/^${key}=//p" | head -1)"
    if [ "$got" != "$want" ]; then
      ok=0; echo "  FAIL [$name] $key: expected '$want' got '$got'"
    fi
  done
  if [ $ok -eq 1 ]; then pass=$((pass+1)); else fail=$((fail+1)); fi
}

# ---------- 64-bit architectures ----------
run "x86-64 Linux"        "os=Linux;arch=x86-64;word=64;ptr=64;model=LP64;is64=1;abi=SysV;endian=Little;tag=x86_64-linux-unknown" $P64
run "x86-64 MinGW"        "os=Windows;arch=x86-64;ptr=64;model=LLP64;is64=1;abi=Win64;tag=x86_64-windows-mingw;endian=Little" -D_WIN32 -D_WIN64 -D__MINGW32__ -DFAKE_LLP64 -U__SIZEOF_POINTER__
run "x86-64 via __amd64"  "arch=x86-64;word=64" $NOX86 -D__amd64__
run "ARM64 Linux"         "os=Linux;arch=ARM64;word=64;ptr=64;abi=AAPCS64;is64=1;tag=aarch64-linux-unknown" $NOX86 -D__aarch64__
run "ARM64 Android"       "os=Android;arch=ARM64;abi=AAPCS64;tag=aarch64-android-bionic" -D__ANDROID__ $NOX86 -D__aarch64__
run "ARM64 OpenHarmony"   "os=OpenHarmony;arch=ARM64;tag=aarch64-ohos-musl" -D__OHOS__ $NOX86 -D__aarch64__
run "ARM64 Windows MSVC"  "os=Windows;arch=ARM64;abi=AAPCS64;model=LLP64;tag=aarch64-windows-msvc;cc=MSVC;endian=Little" $NOLIN $NOX86 -U__GNUC__ -U__clang__ -D_MSC_VER=1940 -D_WIN32 -D_WIN64 -D_M_ARM64 -U__BYTE_ORDER__ -U__SIZEOF_POINTER__ -DFAKE_LLP64
run "ARM64EC (not x64)"   "arch=ARM64EC;abi=ARM64EC;tag=arm64ec-windows-msvc;model=LLP64" $NOLIN $NOX86 -U__GNUC__ -U__clang__ -D_MSC_VER=1940 -D_WIN32 -D_WIN64 -D_M_ARM64EC -D_M_X64 -U__BYTE_ORDER__ -U__SIZEOF_POINTER__ -DFAKE_LLP64
run "arm64e flag"         "arch=ARM64;abi=arm64e" $NOX86 -D__aarch64__ -D__arm64e__
run "RISC-V 64 lp64d"     "arch=RISC-V 64;word=64;abi=lp64d;is64=1;tag=riscv64-linux-unknown" $NOX86 -D__riscv -D__riscv_xlen=64 -D__riscv_float_abi_double
run "PPC64 LE ELFv2"      "arch=PowerPC 64;abi=ELFv2;endian=Little;is64=1" $NOX86 -D__powerpc64__ -D_CALL_ELF=2
run "PPC64 BE ELFv1"      "arch=PowerPC 64;abi=ELFv1;endian=Big" $NOX86 -D__powerpc64__ -D_CALL_ELF=1 $BE
run "MIPS64 n64"          "arch=MIPS 64;abi=n64;ptr=64;is64=1" $NOX86 -D__mips64 -D__mips__ -D_MIPS_SIM=3 -D_ABIO32=1 -D_ABIN32=2 -D_ABI64=3
run "MIPS64 n32 (ptr 32)" "arch=MIPS 64;abi=n32;ptr=32;is64=0;model=ILP32" $NOX86 -D__mips64 -D__mips__ -D_MIPS_SIM=2 -D_ABIO32=1 -D_ABIN32=2 -D_ABI64=3 $P32
run "MIPS64 via __mips=64" "arch=MIPS 64;word=64" $NOX86 -D__mips=64 -D__mips__
run "s390x"               "arch=s390x;word=64;endian=Big;is64=1" $NOX86 -D__s390x__ $BE
run "SPARC64"             "arch=SPARC 64;word=64;endian=Big" $NOX86 -D__sparc__ -D__arch64__ $BE
run "IA-64 via _IA64"     "arch=IA-64;word=64" $NOX86 -D_IA64
run "Alpha"               "arch=Alpha;word=64" $NOX86 -D__alpha__
run "LoongArch64"         "arch=LoongArch64;word=64" $NOX86 -D__loongarch__ -D__loongarch_grlen=64
run "WASM64"              "arch=WebAssembly 64;word=64" $NOX86 -D__wasm64__
run "E2K (Elbrus)"        "arch=E2K (Elbrus);word=64;is64=1;cc=MCST lcc;endian=Little" $NOX86 -D__e2k__ -D__MCST__
run "SW64 (Sunway)"       "arch=SW64 (Sunway);word=64;endian=Little" $NOX86 -D__sw_64__
run "PA-RISC 64 HP-UX"    "os=HP-UX;arch=PA-RISC 64;word=64;endian=Big;cc=HP aC++;tag=hppa64-hpux-unknown" $NOLIN $NOX86 -D__hppa__ -D__LP64__ -D__hpux -D__HP_aCC -U__BYTE_ORDER__
run "NEC VE"              "arch=NEC VE;word=64;cc=NEC" $NOX86 -D__ve__ -D__NEC__
run "x32 ABI"             "arch=x86-64;abi=x32;ptr=32;is64=0;model=ILP32" -D__ILP32__ $P32
run "CHERI 128-bit ptr"   "ptr=128;model=L64P128;is64=0" $NOX86 -D__aarch64__ -U__SIZEOF_POINTER__ -D__SIZEOF_POINTER__=16

# ---------- 32-bit architectures ----------
run "x86 32 Linux"        "os=Linux;arch=x86 (32-bit);word=32;ptr=32;model=ILP32;is64=0;endian=Little;tag=i386-linux-unknown" $NOX86 -D__i386__ $P32
run "x86 32 MSVC"         "os=Windows;arch=x86 (32-bit);word=32;ptr=32;model=ILP32;tag=i386-windows-msvc;endian=Little" $NOLIN $NOX86 -U__GNUC__ -D_MSC_VER=1900 -D_WIN32 -D_M_IX86 -U__BYTE_ORDER__ -U__SIZEOF_POINTER__ -DFAKE_ILP32
run "Watcom 16-bit guard" "arch=x86 (16-bit);word=16" $NOLIN $NOX86 -D_M_IX86 -D_M_I86 -U__BYTE_ORDER__ -U__SIZEOF_POINTER__ -U__LP64__ -U_LP64
run "Watcom 32-bit"       "arch=x86 (32-bit);word=32" $NOLIN $NOX86 -D_M_IX86 -D__386__ -U__BYTE_ORDER__ $P32
run "ARM32 hard-float"    "arch=ARM (32-bit);word=32;ptr=32;model=ILP32;abi=AAPCS-VFP;tag=arm-linux-unknown;is64=0" $NOX86 -D__arm__ -D__ARM_PCS_VFP -D__ARM_EABI__ $P32
run "ARM32 soft/EABI"     "arch=ARM (32-bit);abi=AAPCS" $NOX86 -D__arm__ -D__ARM_EABI__ $P32
run "ARM32 Android"       "os=Android;arch=ARM (32-bit);abi=AAPCS;tag=arm-android-bionic" -D__ANDROID__ $NOX86 -D__arm__ -D__ARM_EABI__ $P32
run "ARM32 via _M_ARM"    "arch=ARM (32-bit)" $NOLIN $NOX86 -D_M_ARM -U__BYTE_ORDER__ $P32
run "RISC-V 32 ilp32"     "arch=RISC-V 32;word=32;abi=ilp32;ptr=32" $NOX86 -D__riscv -D__riscv_xlen=32 -D__riscv_float_abi_soft $P32
run "PPC32"               "arch=PowerPC 32;word=32;tag=powerpc-linux-unknown" $NOX86 -D__powerpc__ $P32
run "PPC32 via __POWERPC__" "arch=PowerPC 32" $NOX86 -D__POWERPC__ $P32
run "MIPS32 o32"          "arch=MIPS 32;word=32;abi=o32;ptr=32" $NOX86 -D__mips__ -D__mips=32 -D_MIPS_SIM=1 -D_ABIO32=1 -D_ABIN32=2 -D_ABI64=3 $P32
run "s390 31-bit"         "arch=s390 (31-bit);word=32;endian=Big;tag=s390-linux-unknown" $NOX86 -D__s390__ -U__BYTE_ORDER__ $P32
run "SPARC32"             "arch=SPARC 32;word=32" $NOX86 -D__sparc__ $BE $P32
run "PA-RISC 32"          "arch=PA-RISC 32;word=32;endian=Big" $NOLIN $NOX86 -D__hppa__ -U__BYTE_ORDER__ $P32
run "m68k"                "arch=Motorola 68k;word=32" $NOX86 -D__m68k__ $BE $P32
run "SuperH"              "arch=SuperH;word=32" $NOX86 -D__sh__ $P32
run "Xtensa (ESP32)"      "arch=Xtensa;word=32" $NOX86 -D__XTENSA__ $P32
run "WASM32 Emscripten"   "os=Emscripten;arch=WebAssembly 32;word=32;endian=Little" $NOLIN $NOX86 -D__EMSCRIPTEN__ -D__wasm__ -U__BYTE_ORDER__ $P32

# ---------- OS precedence and detection ----------
run "Windows beats Linux" "os=Windows" -D_WIN32
run "Android beats Linux" "os=Android" -D__ANDROID__
run "OHOS beats Linux"    "os=OpenHarmony" -D__OHOS__
run "Linux plain"         "os=Linux"
run "FreeBSD"             "os=FreeBSD" $NOLIN -D__FreeBSD__
run "HP-UX"               "os=HP-UX" $NOLIN -D__hpux
run "z/OS"                "os=z/OS" $NOLIN -D__MVS__
run "GNU Hurd"            "os=GNU Hurd" $NOLIN -D__GNU__
run "INTEGRITY"           "os=INTEGRITY" $NOLIN -D__INTEGRITY
run "Solaris"             "os=Solaris" $NOLIN -D__sun
run "illumos"             "os=illumos" $NOLIN -D__sun -D__illumos__
run "Zephyr"              "os=Zephyr" $NOLIN -D__ZEPHYR__
run "NuttX sim beats host" "os=NuttX" -D__NuttX__
run "VxWorks"             "os=VxWorks" $NOLIN -D__vxworks
run "RTEMS"               "os=RTEMS" $NOLIN -D__rtems__
run "Custom OS"           "os=FreeRTOS" $NOLIN '-DPLAT_CUSTOM_OS_NAME="FreeRTOS"'
run "PlayStation 5"       "os=PlayStation;arch=x86-64;is64=1" $NOLIN -D__PROSPERO__
run "Xbox Series (LLP64)" "os=Xbox;arch=x86-64;model=LLP64" $NOLIN -D_GAMING_XBOX -D_GAMING_XBOX_SCARLETT -DFAKE_LLP64 -U__SIZEOF_POINTER__ -D_WIN64
run "Switch on ARM64"     "os=Nintendo Switch;arch=ARM64" $NOLIN $NOX86 -D__SWITCH__ -D__aarch64__
run "Custom arch (ternary)" "arch=Balanced-Ternary;word=0;tier=TierCustom;tag=custom-linux-unknown" '-DPLAT_CUSTOM_ARCH_NAME="Balanced-Ternary"'

echo
echo "macro tests: $pass passed, $fail failed"
[ $fail -eq 0 ]
