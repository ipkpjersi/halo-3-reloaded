#pragma once
// The game's qsort for Linux and macOS, in the order the Windows C library uses.
// Enemy AI, damage and collisions sort lists that hold ties, and the order of tied entries decides what happens next.
// Lockstep co-op needs every machine to choose the same order; glibc and Apple's libc each choose their own.
// port/tools/tests/sort_order.c checks this against the Windows C library.
#include <stddef.h>
#include <stdint.h>

#include "port_abi.h"

typedef int (PORT_MS_ABI *port_ms_cmp_fn)(const void *, const void *);

static void sort_swap(unsigned char *a, unsigned char *b, size_t width)
{
    if (a == b)
        return;
    for (size_t i = 0; i < width; ++i) {
        unsigned char byte = a[i];
        a[i] = b[i];
        b[i] = byte;
    }
}

static void sort_windows(unsigned char *base, size_t count, size_t width, port_ms_cmp_fn compare)
{
    // The simulation depends on the Windows CRT's comparison and swap order.
    // Several game comparators return -1 or +1 even for equivalent inputs.
    while (count > 8) {
        size_t pivot = count / 2;
        size_t last = count - 1;
        if (compare(base, base + pivot * width) > 0)
            sort_swap(base, base + pivot * width, width);
        if (compare(base, base + last * width) > 0)
            sort_swap(base, base + last * width, width);
        if (compare(base + pivot * width, base + last * width) > 0)
            sort_swap(base + pivot * width, base + last * width, width);

        size_t left = 0;
        size_t right = last;
        for (;;) {
            do {
                if (++left == pivot)
                    ++left;
            } while (left < count && compare(base + left * width, base + pivot * width) <= 0);

            do {
                --right;
            } while (right > pivot && compare(base + right * width, base + pivot * width) > 0);

            if (right < left)
                break;
            sort_swap(base + left * width, base + right * width, width);
            if (right == pivot)
                pivot = left;
        }

        // Skip the run that compares equal to the pivot, including the pivot itself.
        size_t lower_last = right + 1;
        if (lower_last > pivot) {
            do {
                --lower_last;
            } while (lower_last > pivot && compare(base + lower_last * width, base + pivot * width) == 0);
        }
        if (lower_last <= pivot) {
            do {
                --lower_last;
            } while (lower_last > 0 && compare(base + lower_last * width, base + pivot * width) == 0);
        }

        // Process the smaller partition first (right on ties), keeping stack use logarithmic.
        size_t lower_count = lower_last + 1;
        size_t upper_count = count - left;
        if (lower_count < upper_count) {
            sort_windows(base, lower_count, width, compare);
            base += left * width;
            count = upper_count;
        } else {
            sort_windows(base + left * width, upper_count, width, compare);
            count = lower_count;
        }
    }

    // The Windows CRT fills short ranges from the end, choosing the first maximum.
    while (count > 1) {
        size_t greatest = 0;
        for (size_t i = 1; i < count; ++i) {
            if (compare(base + i * width, base + greatest * width) > 0)
                greatest = i;
        }
        sort_swap(base + greatest * width, base + --count * width, width);
    }
}

static void sort_windows_checked(void *base, size_t nmemb, size_t size, port_ms_cmp_fn cmp)
{
    if (base && nmemb > 1 && size && cmp && nmemb <= SIZE_MAX / size)
        sort_windows(base, nmemb, size, cmp);
}
