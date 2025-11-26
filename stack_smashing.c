// gcc -m32 -O0 -fno-omit-frame-pointer -pie -fpie stack_smashing.c -o stack_smashing
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>

void call_printf_from_array(const char **arr, int n, const char *fmt)
{
    size_t words = 2 + n;        // return addr + fmt + n arguments
    void **frame = alloca(words * 4);

    void *safe_ret = &&after_printf;   // real return address

    asm volatile(
        "movl %0, %%edi\n"        // frame pointer
        "movl %1, %%esi\n"        // arr pointer
        "movl %2, %%ebx\n"        // fmt pointer
        "movl %3, %%ecx\n"        // n
        "movl %4, %%eax\n"        // safe return addr

        "stosl\n"                 // frame[0] = safe_ret
        "movl %%ebx, %%eax\n"
        "stosl\n"                 // frame[1] = fmt

        "rep movsl\n"             // frame[2..] = arr[]
        :
        : "m"(frame), "m"(arr), "m"(fmt), "m"(n), "m"(safe_ret)
        : "eax", "ecx", "edi", "esi", "ebx", "memory"
    );

    // Jump to printf using function pointer (PIC-safe)
    asm volatile(
        "mov %0, %%eax\n"
        "jmp *%%eax\n"
        :
        : "r"(printf)
        : "eax"
    );

after_printf:
    return;
}



int main() {
    const char *arr[] = { "hello", "world", "!!!", "abc", "bonjour" };
    const char *fmt = "%s %s %s %s %s\n";

    call_printf_from_array(arr, 5, fmt);

    puts("Returned normally after printf!");

    return 0;
}
