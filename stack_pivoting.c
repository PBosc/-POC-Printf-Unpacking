// gcc -m32 -fno-omit-frame-pointer -O0 stack_trick.c -o stack_trick
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <alloca.h>
#include <stdint.h>

/*
 * Proof of concept:
 * - Build `fmt` and the contiguous region: [ret_addr][fmt_ptr][arg0][arg1]...
 * - Place the region inside a large buffer (alloca) and choose crafted_esp
 *   so there's a guard area *below* it for printf to push into.
 * - Save original ESP into EBX (callee-saved), mov esp, crafted_esp, jmp printf
 * - printf will RET to our ret_addr -> label after_printf restores esp from EBX.
 *
 * Assumptions:
 * - x86 32-bit, cdecl, EBX is preserved by printf
 * - Using GNU extension "labels as values" (&&label)
 * - VERY brittle: adjust guard size if printf uses more stack
 */

void dynamic_printf_by_stacking(char **arr, int n) {
    // Build format string: "%s%s%s..." (no separators)
    char fmt[1024];
    int i;
    for (i = 0; i < n; ++i) {
        fmt[i*2]   = '%';
        fmt[i*2+1] = 's';
    }
    fmt[n*2] = '\0';

    // Safety sizes
    const size_t BUF_SZ = 8192;      // total buffer space
    const size_t GUARD   = 1024;     // room for printf's pushes below crafted_esp

    // allocate on stack so the memory is reachable and writable
    void *buf = alloca(BUF_SZ);

    // We'll put crafted_esp somewhat inside the buffer leaving GUARD bytes "below"
    uintptr_t base = (uintptr_t)buf;
    uintptr_t crafted_esp = base + GUARD; // crafted_esp will point to our fake "ret"

    // treat crafted_esp as pointer-to-words
    void **p = (void **)crafted_esp;

    // ret address: address of label after_printf (GNU label-as-value)
    void *ret_addr = &&after_printf;

    // layout: [0]=ret_addr, [1]=fmt_ptr, [2]=arr[0], [3]=arr[1], ...
    p[0] = ret_addr;
    p[1] = (void *)fmt;
    for (i = 0; i < n; ++i) {
        p[2 + i] = (void *)arr[i];
    }

    // Now jump into printf with ESP pointing to &p[0].
    // Save real ESP in EBX (callee-saved), swap ESP to crafted, jmp into printf.
    asm volatile (
        "movl %%esp, %%ebx\n"      /* save real ESP into EBX (callee-saved) */
        "movl %0, %%esp\n"         /* set ESP = crafted_esp (points at our ret addr) */
        "jmp *%1\n"                /* jmp to printf (no call) */
        :
        : "r"(p), "r"(printf)
        : "memory"
    );

    // Control will return here via the 'ret_addr' we placed at p[0]
after_printf:
    // restore ESP from EBX (printf preserved EBX)
    asm volatile (
        "movl %%ebx, %%esp\n"
        :
        :
        : "memory"
    );
    // Done: we returned to the normal stack and can continue in C.
}

int main(void) {
    char *words[] = { "Hello,", " world", " from", " crafted", " stack", "!\n" };
    dynamic_printf_by_stacking(words, sizeof(words)/sizeof(words[0]));
    return 0;
}
