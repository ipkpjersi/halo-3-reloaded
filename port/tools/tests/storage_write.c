// The play recorder writes a file every minute on the game's own thread. That write must not wait for the disk; the
// writes that protect saves must. Runs the host's real file functions in the current directory and counts the flushes.
// Windows: clang -Wall -Wextra -Werror storage_write.c -o storage_write.exe
// Linux:   clang -Wall -Wextra -Werror storage_write.c -o storage_write
static int flushes;
#ifdef _WIN32
#include "../../sdk/kernel/storage_windows.c"
static int count_flush(void *file) { (void)file; return ++flushes; }
int (*counted_flush)(void *file) __asm__("__imp_FlushFileBuffers") = count_flush;
#else
#define _GNU_SOURCE
#include <unistd.h>
static int count_flush(int fd) { (void)fd; ++flushes; return 0; }
#define fsync count_flush
#ifdef __APPLE__
#include "../../sdk/kernel/storage_macos.c"
#else
#include "../../sdk/kernel/storage_linux.c"
#endif
#endif

#define CHECK(x) do { if (!(x)) return __LINE__; } while (0)
static unsigned char data[300 * 1024], back[sizeof(data)];

static int holds(const char *path, unsigned int size)
{
    unsigned int got = 0;
    if (port_host_read_file(path, back, sizeof(back), &got) != 0 || got != size)
        return 0;
    for (unsigned int i = 0; i < size; i++)
        if (back[i] != data[i])
            return 0;
    return 1;
}

int main(void)
{
    const char *path = "storage_write_test.tmp";
    for (unsigned int i = 0; i < sizeof(data); i++)
        data[i] = (unsigned char)(i * 31u + (i >> 8));

    CHECK(port_host_write_file_unflushed(path, data, sizeof(data)) == 0);
    CHECK(flushes == 0 && holds(path, sizeof(data)));
    // Written over a longer file, it holds the new data only.
    CHECK(port_host_write_file_unflushed(path, data, 1000) == 0);
    CHECK(flushes == 0 && holds(path, 1000));
    CHECK(port_host_write_file_unflushed("no such directory/x.tmp", data, 10) != 0);

    CHECK(port_host_write_file_durable(path, data, 2000) == 0);
    CHECK(flushes > 0 && holds(path, 2000));
    flushes = 0;
    CHECK(port_host_write_file_atomic(path, data, 3000) == 0);
    CHECK(flushes > 0 && holds(path, 3000));
    CHECK(port_host_remove_file(path) == 0);
    return 0;
}
