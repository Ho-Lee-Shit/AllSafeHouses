/* jh_call_x64.S: Microsoft x64 calling-convention glue for the Linux build of jh-savepack.
 * Original work of this repo's Linux port of jh-savepack; GPL-3.0 (see ../LICENSE-GPL-3.0.txt).
 *
 * The game's save cipher is x86-64 machine code compiled for the Microsoft x64 convention
 * (arguments in rcx, rdx, r8, r9; 32 bytes of shadow space; rbx/rbp/rdi/rsi/r12-r15 preserved).
 * Linux C code uses the System V convention (arguments in rdi, rsi, rdx, rcx, r8; rdi/rsi are
 * caller-saved). These routines bridge the two:
 *
 *   jh_ms_call4  call a game function from C with up to four arguments;
 *   jh_*         the CRT imports the game's save code may call, implemented on top of libc
 *                while keeping the registers Microsoft x64 treats as callee-saved that
 *                System V does not (rdi and rsi), plus rbp.
 *
 * 32-bit arguments (int) live in edx and move to esi as 32-bit moves; everything else is 64-bit.
 */
    .text

/* u32 jh_ms_call4(void* fn, u64 a1, u64 a2, u64 a3, u64 a4)
 * SysV in:  rdi=fn, rsi=a1, rdx=a2, rcx=a3, r8=a4.  Result: eax.
 * Sets up MS x64: rcx=a1, rdx=a2, r8=a3, r9=a4, with shadow space and 16-byte alignment. */
    .globl jh_ms_call4
    .type jh_ms_call4, @function
jh_ms_call4:
    push %rbp
    mov  %rsp, %rbp
    sub  $32, %rsp          /* shadow space; rsp stays 16-byte aligned for the call */
    mov  %rcx, %r10         /* save a3 (rcx is about to become MS arg1) */
    mov  %r8, %r11          /* save a4 (r8 is about to become MS arg3) */
    mov  %rsi, %rcx         /* MS arg1 = a1; a2 is already in rdx */
    mov  %r10, %r8          /* MS arg3 = a3 */
    mov  %r11, %r9          /* MS arg4 = a4 */
    call *%rdi
    leave
    ret
    .size jh_ms_call4, .-jh_ms_call4

/* ---- libc stubs, called by the game through the patched import table ----
 * Each: preserve rbp/rdi/rsi (MS callee-saved), move MS args to SysV, call libc, restore.
 * Stack: entry rsp%16==8; three pushes leave it 16-byte aligned for the call. */

    /* three arguments, all 64-bit: rcx,rdx,r8 -> rdi,rsi,rdx */
    .macro STUB3 name, libc
    .globl \name
    .type \name, @function
\name:
    push %rbp
    push %rdi
    push %rsi
    mov  %rcx, %rdi
    mov  %rdx, %rsi
    mov  %r8, %rdx
    call \libc@PLT
    pop  %rsi
    pop  %rdi
    pop  %rbp
    ret
    .size \name, .-\name
    .endm

    /* two 64-bit arguments: rcx,rdx -> rdi,rsi */
    .macro STUB2 name, libc
    .globl \name
    .type \name, @function
\name:
    push %rbp
    push %rdi
    push %rsi
    mov  %rcx, %rdi
    mov  %rdx, %rsi
    call \libc@PLT
    pop  %rsi
    pop  %rdi
    pop  %rbp
    ret
    .size \name, .-\name
    .endm

    /* one 64-bit argument: rcx -> rdi */
    .macro STUB1 name, libc
    .globl \name
    .type \name, @function
\name:
    push %rbp
    push %rdi
    push %rsi
    mov  %rcx, %rdi
    call \libc@PLT
    pop  %rsi
    pop  %rdi
    pop  %rbp
    ret
    .size \name, .-\name
    .endm

    /* second argument is a 32-bit int: edx -> esi */
    .macro STUB3I name, libc
    .globl \name
    .type \name, @function
\name:
    push %rbp
    push %rdi
    push %rsi
    mov  %rcx, %rdi
    mov  %edx, %esi
    mov  %r8, %rdx
    call \libc@PLT
    pop  %rsi
    pop  %rdi
    pop  %rbp
    ret
    .size \name, .-\name
    .endm

    .macro STUB2I name, libc
    .globl \name
    .type \name, @function
\name:
    push %rbp
    push %rdi
    push %rsi
    mov  %rcx, %rdi
    mov  %edx, %esi
    call \libc@PLT
    pop  %rsi
    pop  %rdi
    pop  %rbp
    ret
    .size \name, .-\name
    .endm

/* void* memcpy(void* dst, const void* src, u64 n) */
    STUB3 jh_memcpy,  memcpy
/* void* memmove(void* dst, const void* src, u64 n) */
    STUB3 jh_memmove, memmove
/* void* memset(void* dst, int val, u64 n) */
    STUB3I jh_memset, memset
/* void* memchr(const void* s, int c, u64 n) */
    STUB3I jh_memchr, memchr
/* int memcmp(const void* a, const void* b, u64 n) */
    STUB3 jh_memcmp,  memcmp
/* char* strncpy(char* dst, const char* src, u64 n) */
    STUB3 jh_strncpy, strncpy
/* int strncmp(const char* a, const char* b, u64 n) */
    STUB3 jh_strncmp, strncmp
/* char* strcpy(char* dst, const char* src) */
    STUB2 jh_strcpy,  strcpy
/* int strcmp(const char* a, const char* b) */
    STUB2 jh_strcmp,  strcmp
/* char* strchr(const char* s, int c) */
    STUB2I jh_strchr,  strchr
/* char* strrchr(const char* s, int c) */
    STUB2I jh_strrchr, strrchr
/* char* strstr(const char* haystack, const char* needle) */
    STUB2 jh_strstr,  strstr
/* u64 strlen(const char* s) */
    STUB1 jh_strlen,  strlen
/* void* malloc(u64 size) */
    STUB1 jh_malloc,  malloc
/* void free(void* p) */
    STUB1 jh_free,    free
/* void* calloc(u64 count, u64 size) */
    STUB2 jh_calloc,  calloc
/* void* realloc(void* p, u64 size) */
    STUB2 jh_realloc, realloc

    .section .note.GNU-stack,"",@progbits