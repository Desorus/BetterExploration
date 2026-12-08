/* version.dll exports (and DirectInput8Create): forwarded to the real system DLL */
.intel_syntax noprefix
.text
.macro STUB name idx
.globl \name
\name:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 0x28
    mov ecx, \idx
    call ResolveReal
    add rsp, 0x28
    pop r9
    pop r8
    pop rdx
    pop rcx
    test rax, rax
    jz 1f
    jmp rax
1:  mov eax, 0x80004005
    ret
.endm
STUB GetFileVersionInfoA 0
STUB GetFileVersionInfoByHandle 1
STUB GetFileVersionInfoExA 2
STUB GetFileVersionInfoExW 3
STUB GetFileVersionInfoSizeA 4
STUB GetFileVersionInfoSizeExA 5
STUB GetFileVersionInfoSizeExW 6
STUB GetFileVersionInfoSizeW 7
STUB GetFileVersionInfoW 8
STUB VerFindFileA 9
STUB VerFindFileW 10
STUB VerInstallFileA 11
STUB VerInstallFileW 12
STUB VerLanguageNameA 13
STUB VerLanguageNameW 14
STUB VerQueryValueA 15
STUB VerQueryValueW 16
STUB DirectInput8Create 17
