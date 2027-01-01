#pragma once

// The archive queue is the only writer. A torn record must never shift every subsequent record.
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif

namespace metal_cache {
struct Header {
    uint32_t magic, version, record_size, reserved;
};

inline bool matches(const void *data, size_t size, const Header &header)
{
    return size >= sizeof(header) && memcmp(data, &header, sizeof(header)) == 0;
}

inline bool write(FILE *f, const void *record, size_t length)
{
    return fwrite(record, length, 1, f) == 1 && fflush(f) == 0;
}

inline FILE *open_list(const char *path, const Header &expected)
{
#ifdef _WIN32
    FILE *f = nullptr;
    fopen_s(&f, path, "a+b");
#else
    FILE *f = fopen(path, "a+b");
#endif
    if (!f)
        return nullptr;
    const auto fail = [&]() -> FILE * { fclose(f); return nullptr; };
    if (fseek(f, 0, SEEK_END))
        return fail();
    const long size = ftell(f);
    if (size < 0 || fseek(f, 0, SEEK_SET) || !expected.record_size)
        return fail();
    Header actual = {};
    const bool valid = fread(&actual, sizeof(actual), 1, f) == 1 && matches(&actual, sizeof(actual), expected);
    if (ferror(f))
        return fail();
    const long complete = valid ? size - (size - (long)sizeof(actual)) % expected.record_size : 0;
    if (size != complete) {
#ifdef _WIN32
        if (_chsize_s(_fileno(f), complete))
#else
        if (ftruncate(fileno(f), complete))
#endif
            return fail();
    }
    if (fseek(f, 0, SEEK_END) || (!valid && !write(f, &expected, sizeof(expected))))
        return fail();
    return f;
}
} // namespace metal_cache
