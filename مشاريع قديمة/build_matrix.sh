#!/bin/bash
# Real-compiler test matrix. For every cross compiler found on this machine it
# builds main.c statically, runs it under qemu-user (or natively when the
# target matches the host), and checks the "Architecture", "Pointer size" and
# "ABI" lines of the report against the expected values below.
# Anything that is not installed is reported as SKIP, never as a failure.
#
# NOTE: the expected values in the rows below were reasoned out, not observed
# on real targets. A FAIL therefore means EITHER platform.h is wrong OR the
# expectation is wrong: read the printed values and decide which, then fix it.
#
# Debian/Ubuntu packages that make most rows runnable:
#   gcc-aarch64-linux-gnu gcc-arm-linux-gnueabihf gcc-arm-linux-gnueabi
#   gcc-i686-linux-gnu gcc-riscv64-linux-gnu gcc-powerpc-linux-gnu
#   gcc-powerpc64-linux-gnu gcc-powerpc64le-linux-gnu gcc-s390x-linux-gnu
#   gcc-mips-linux-gnu gcc-mipsel-linux-gnu gcc-mips64-linux-gnuabi64
#   gcc-sparc64-linux-gnu gcc-loongarch64-linux-gnu gcc-alpha-linux-gnu
#   gcc-m68k-linux-gnu gcc-sh4-linux-gnu gcc-mingw-w64   qemu-user
#
# Usage: ./build_matrix.sh [folder with main.c and platform.h]
set -u
HERE="$(cd "$(dirname "$0")" && pwd)"
SRC="${1:-$HERE/..}"
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT
STRICT="-std=c89 -pedantic-errors -Wall -Wextra -Wundef -Wshadow"

pass=0; fail=0; skip=0

# row: compiler | qemu binary ("native" = run directly, "none" = build only)
#      | expected architecture | expected pointer bits | expected ABI ("*" = any)
rows=(
"gcc|native|*|*|*"
"gcc -m32|native|x86 (32-bit)|32|*"
"i686-linux-gnu-gcc|native|x86 (32-bit)|32|*"
"aarch64-linux-gnu-gcc|qemu-aarch64|ARM64|64|AAPCS64"
"arm-linux-gnueabihf-gcc|qemu-arm|ARM (32-bit)|32|AAPCS-VFP"
"arm-linux-gnueabi-gcc|qemu-arm|ARM (32-bit)|32|AAPCS"
"riscv64-linux-gnu-gcc|qemu-riscv64|RISC-V 64|64|lp64d"
"powerpc-linux-gnu-gcc|qemu-ppc|PowerPC 32|32|*"
"powerpc64-linux-gnu-gcc|qemu-ppc64|PowerPC 64|64|ELFv1"
"powerpc64le-linux-gnu-gcc|qemu-ppc64le|PowerPC 64|64|ELFv2"
"s390x-linux-gnu-gcc|qemu-s390x|s390x|64|*"
"mips-linux-gnu-gcc|qemu-mips|MIPS 32|32|o32"
"mipsel-linux-gnu-gcc|qemu-mipsel|MIPS 32|32|o32"
"mips64-linux-gnuabi64-gcc|qemu-mips64|MIPS 64|64|n64"
"sparc64-linux-gnu-gcc|qemu-sparc64|SPARC 64|64|*"
"loongarch64-linux-gnu-gcc|qemu-loongarch64|LoongArch64|64|*"
"alpha-linux-gnu-gcc|qemu-alpha|Alpha|64|*"
"m68k-linux-gnu-gcc|qemu-m68k|Motorola 68k|32|*"
"sh4-linux-gnu-gcc|qemu-sh4|SuperH|32|*"
"x86_64-w64-mingw32-gcc|none|x86-64|64|Win64"
"i686-w64-mingw32-gcc|none|x86 (32-bit)|32|*"
)

field() { sed -n "s/^$1 *: *//p" | head -1; }

for row in "${rows[@]}"; do
  IFS='|' read -r cc runner want_arch want_ptr want_abi <<<"$row"
  tool="${cc%% *}"
  if ! command -v "$tool" >/dev/null 2>&1; then
    printf 'SKIP  %-30s (compiler not installed)\n' "$cc"; skip=$((skip+1)); continue
  fi
  if [ "$runner" != "native" ] && [ "$runner" != "none" ] && ! command -v "$runner" >/dev/null 2>&1; then
    printf 'SKIP  %-30s (%s not installed)\n' "$cc" "$runner"; skip=$((skip+1)); continue
  fi
  exe="$WORK/pi"; rm -f "$exe"
  static="-static"; case "$tool" in *mingw*) static="";; esac
  # shellcheck disable=SC2086
  if ! $cc $STRICT $static -I "$SRC" -o "$exe" "$SRC/main.c" 2>"$WORK/err.txt"; then
    # a -m32 / static failure is usually a missing multilib or static libc
    if grep -qE "cannot find|No such file|bits/|stubs-32|-lc" "$WORK/err.txt"; then
      printf 'SKIP  %-30s (missing multilib or static libc for this target)\n' "$cc"; skip=$((skip+1)); continue
    fi
    printf 'FAIL  %-30s build error:\n' "$cc"; sed 's/^/        /' "$WORK/err.txt" | head -8; fail=$((fail+1)); continue
  fi
  if [ "$runner" = "none" ]; then
    printf 'PASS  %-30s built only (run %s on the real target)\n' "$cc" "$(basename "$exe")"; pass=$((pass+1)); continue
  fi
  cd "$WORK" || exit 1
  if [ "$runner" = "native" ]; then out="$("$exe" 2>&1)"; else out="$("$runner" "$exe" 2>&1)"; fi
  arch="$(printf '%s\n' "$out" | field Architecture)"
  ptr="$(printf '%s\n' "$out" | field 'Pointer size')"
  abi="$(printf '%s\n' "$out" | field ABI)"
  bad=""
  [ "$want_arch" != "*" ] && [ "$arch" != "$want_arch" ] && bad="$bad arch='$arch' (want '$want_arch')"
  [ "$want_ptr"  != "*" ] && [ "$ptr"  != "$want_ptr bits" ] && bad="$bad ptr='$ptr' (want '$want_ptr bits')"
  [ "$want_abi"  != "*" ] && [ "$abi"  != "$want_abi" ] && bad="$bad abi='$abi' (want '$want_abi')"
  if [ -z "$bad" ]; then printf 'PASS  %-30s %s, %s\n' "$cc" "$arch" "$ptr"; pass=$((pass+1))
  else printf 'FAIL  %-30s%s\n' "$cc" "$bad"; fail=$((fail+1)); fi
  cd "$HERE" || exit 1
done

echo
echo "build matrix: $pass passed, $fail failed, $skip skipped"
[ $fail -eq 0 ]
