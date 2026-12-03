; Selected exact x86 instructions from IceAge.exe
; Produced by GNU objdump -d -Mintel.
; Addresses are virtual addresses. No original source symbols are available.
; The full raw disassembly is supplied separately in the companion archive.

; Resource loading setup: 0x00401420
; This routine calls the _res parser at 0x00406E00.
  00401420: 51                    push   ecx
  00401421: 53                    push   ebx
  00401422: 55                    push   ebp
  00401423: 56                    push   esi
  00401424: 57                    push   edi
  00401425: e8 d6 59 00 00        call   0x406e00

; _res section dispatch: 0x00406E00
; Opens HUNTDAT\_res.txt and dispatches resource sections.
  00406e00: 81 ec 00 01 00 00     sub    esp,0x100
  00406e06: 53                    push   ebx
  00406e07: 56                    push   esi
  00406e08: 68 20 f1 40 00        push   0x40f120
  00406e0d: 68 cc 16 41 00        push   0x4116cc
  00406e12: e8 69 03 00 00        call   0x407180
  00406e17: 8b f0                 mov    esi,eax
  00406e19: 83 c4 08              add    esp,0x8
  00406e1c: 85 f6                 test   esi,esi
  00406e1e: 75 0d                 jne    0x406e2d
  00406e20: 68 a8 16 41 00        push   0x4116a8
  00406e25: e8 96 b8 ff ff        call   0x4026c0
  00406e2a: 83 c4 04              add    esp,0x4
  00406e2d: 56                    push   esi
  00406e2e: 8d 44 24 0c           lea    eax,[esp+0xc]
  00406e32: 68 ff 00 00 00        push   0xff
  00406e37: 50                    push   eax
  00406e38: e8 93 02 00 00        call   0x4070d0
  00406e3d: 83 c4 0c              add    esp,0xc
  00406e40: 85 c0                 test   eax,eax
  00406e42: 74 7c                 je     0x406ec0
  00406e44: b3 2e                 mov    bl,0x2e
  00406e46: 38 5c 24 08           cmp    BYTE PTR [esp+0x8],bl
  00406e4a: 74 74                 je     0x406ec0
  00406e4c: 8d 4c 24 08           lea    ecx,[esp+0x8]
  00406e50: 68 a0 16 41 00        push   0x4116a0
  00406e55: 51                    push   ecx
  00406e56: e8 45 03 00 00        call   0x4071a0
  00406e5b: 83 c4 08              add    esp,0x8
  00406e5e: 85 c0                 test   eax,eax
  00406e60: 74 09                 je     0x406e6b
  00406e62: 56                    push   esi
  00406e63: e8 a8 f6 ff ff        call   0x406510
  00406e68: 83 c4 04              add    esp,0x4
  00406e6b: 8d 54 24 08           lea    edx,[esp+0x8]
  00406e6f: 68 94 16 41 00        push   0x411694
  00406e74: 52                    push   edx
  00406e75: e8 26 03 00 00        call   0x4071a0
  00406e7a: 83 c4 08              add    esp,0x8
  00406e7d: 85 c0                 test   eax,eax
  00406e7f: 74 09                 je     0x406e8a
  00406e81: 56                    push   esi
  00406e82: e8 49 f9 ff ff        call   0x4067d0
  00406e87: 83 c4 04              add    esp,0x4
  00406e8a: 8d 44 24 08           lea    eax,[esp+0x8]
  00406e8e: 68 8c 16 41 00        push   0x41168c
  00406e93: 50                    push   eax
  00406e94: e8 07 03 00 00        call   0x4071a0
  00406e99: 83 c4 08              add    esp,0x8
  00406e9c: 85 c0                 test   eax,eax
  00406e9e: 74 09                 je     0x406ea9
  00406ea0: 56                    push   esi
  00406ea1: e8 ea fd ff ff        call   0x406c90
  00406ea6: 83 c4 04              add    esp,0x4
  00406ea9: 56                    push   esi
  00406eaa: 8d 4c 24 0c           lea    ecx,[esp+0xc]
  00406eae: 68 ff 00 00 00        push   0xff
  00406eb3: 51                    push   ecx
  00406eb4: e8 17 02 00 00        call   0x4070d0
  00406eb9: 83 c4 0c              add    esp,0xc
  00406ebc: 85 c0                 test   eax,eax
  00406ebe: 75 86                 jne    0x406e46
  00406ec0: 56                    push   esi
  00406ec1: e8 8a 01 00 00        call   0x407050
  00406ec6: 83 c4 04              add    esp,0x4
  00406ec9: 5e                    pop    esi
  00406eca: 5b                    pop    ebx
  00406ecb: 81 c4 00 01 00 00     add    esp,0x100
  00406ed1: c3                    ret

; Section identity (weapons/characters/prices) comes from the strings
; passed to the parser at the call sites. This is not the Yeti AI switch.
