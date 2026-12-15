/* Standalone freestanding runtime for the link-only ARM fixture.
 * Compile without LTO: GCC can generate libc calls after LTO symbol analysis.
 * Volatile byte accesses prevent the implementation becoming a recursive call.
 * Not part of BEVH or production firmware.
 */
#include <stddef.h>

void *memset(void *dst, int value, size_t count) {
    volatile unsigned char *p = dst;
    while (count != 0u) {
        *p++ = (unsigned char)value;
        count--;
    }
    return dst;
}

void *memcpy(void *restrict dst, const void *restrict src, size_t count) {
    volatile unsigned char *d = dst;
    const volatile unsigned char *s = src;
    while (count != 0u) {
        *d++ = *s++;
        count--;
    }
    return dst;
}
