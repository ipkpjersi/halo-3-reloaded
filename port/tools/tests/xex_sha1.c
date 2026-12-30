// CPU-only SHA-1 test. No game files. From the repository root:
// clang -std=gnu11 -O2 -Wall -Wextra -Werror -fms-extensions -fno-builtin -DHALO3_64BIT=1 -include port/sdk/runtime/port_abi.h port/tools/tests/xex_sha1.c -o /tmp/xex_sha1 && /tmp/xex_sha1
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../sdk/kernel/xex_crypt.c"

#if defined(__APPLE__) && defined(__aarch64__) && !defined(__ARM_FEATURE_SHA2)
#error "Apple Silicon builds must use the SHA-1 instructions"
#endif
#if defined(_WIN32)
#error "This test stubs kernel32 imports. Run it on macOS or Linux."
#endif

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); exit(1); } } while (0)

// Hashing uses none of these. The unit's image loader does.
void *PORT_MS_ABI CreateFileA(const char *name, u32 access, u32 share, void *sec, u32 disp, u32 flags, void *tmpl)
{
    (void)name; (void)access; (void)share; (void)sec; (void)disp; (void)flags; (void)tmpl;
    abort();
}
u32 PORT_MS_ABI GetFileSize(void *handle, u32 *high) { (void)handle; (void)high; abort(); }
int PORT_MS_ABI ReadFile(void *handle, void *buf, u32 bytes, u32 *done, void *overlapped)
{
    (void)handle; (void)buf; (void)bytes; (void)done; (void)overlapped;
    abort();
}
int PORT_MS_ABI CloseHandle(void *handle) { (void)handle; abort(); }
void *PORT_MS_ABI GetProcessHeap(void) { abort(); }
void *PORT_MS_ABI RtlAllocateHeap(void *heap, u32 flags, u32 bytes) { (void)heap; (void)flags; (void)bytes; abort(); }
int PORT_MS_ABI RtlFreeHeap(void *heap, u32 flags, void *mem) { (void)heap; (void)flags; (void)mem; abort(); }
int port_host_random(void *buffer, unsigned long size) { (void)buffer; (void)size; abort(); }
int port_map_swap_after_verify(int verified) { return verified; }
const void *port_map_swap_before_hash(const void *data, unsigned long size, void *scratch)
{
    (void)size; (void)scratch;
    return data;
}

// The portable block function alone, as the reference.
static void reference(const u8 *data, u32 size, u8 digest[20])
{
    u32 state[5] = { 0x67452301u, 0xefcdab89u, 0x98badcfeu, 0x10325476u, 0xc3d2e1f0u };
    u8 tail[128] = { 0 };
    u32 rest = size & 63u, whole = size - rest, end = rest < 56u ? 64u : 128u;
    for (u32 i = 0; i < whole; i += 64u) sha1_block(state, data + i);
    memcpy(tail, data + whole, rest);
    tail[rest] = 0x80;
    wr_be64(tail + end - 8, (u64)size * 8u);
    for (u32 i = 0; i < end; i += 64u) sha1_block(state, tail + i);
    for (int i = 0; i < 5; i++) wr_be32(digest + 4 * i, state[i]);
}

static void check_text(const char *text, u32 repeat, const char *expected)
{
    port_sha1_state state;
    u8 digest[20];
    char hex[41];
    XHashMemoryBegin(&state);
    for (u32 i = 0; i < repeat; i++) XHashMemoryUpdate(&state, text, (u32)strlen(text));
    XHashMemoryEnd(&state, digest);
    for (int i = 0; i < 20; i++) snprintf(hex + 2 * i, 3, "%02x", digest[i]);
    CHECK(!strcmp(hex, expected));
}

static u32 next_random(void)
{
    static u32 seed = 0x2545f491u;
    seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
    return seed;
}

int main(void)
{
    enum { bytes = 1 << 20 };
    static u8 data[bytes + 16];
    port_sha1_state state;
    u8 got[20], want[20];

    // FIPS 180 examples. The last also crosses many block boundaries.
    check_text("", 1, "da39a3ee5e6b4b0d3255bfef95601890afd80709");
    check_text("abc", 1, "a9993e364706816aba3e25717850c26c9cd0d89d");
    check_text("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq", 1, "84983e441c3bd26ebaae4aa1f95129e5e54670f1");
    check_text("aaaaaaaaaa", 100000, "34aa973cd4c4daa4f61eeb2bdbad27316534016f");

    for (u32 i = 0; i < sizeof(data); i++) data[i] = (u8)(next_random() >> 11);

    // Every short length at every alignment.
    for (u32 offset = 0; offset < 16; offset++)
        for (u32 size = 0; size <= 400; size++) {
            XeCryptSha(data + offset, size, 0, 0, 0, 0, got, 20);
            reference(data + offset, size, want);
            CHECK(!memcmp(got, want, 20));
        }
    // Every split of one message, so the buffered block meets the block run at each fill level.
    reference(data, 400, want);
    for (u32 split = 0; split <= 400; split++) {
        XeCryptSha(data, split, data + split, 400 - split, 0, 0, got, 20);
        CHECK(!memcmp(got, want, 20));
    }
    // A megabyte in uneven pieces, as pages arrive from the decompressor.
    reference(data, bytes, want);
    for (int pass = 0; pass < 32; pass++) {
        XHashMemoryBegin(&state);
        for (u32 done = 0; done < bytes;) {
            u32 size = next_random() % 70000u;
            if (size > bytes - done) size = bytes - done;
            XHashMemoryUpdate(&state, data + done, size);
            done += size;
        }
        XHashMemoryEnd(&state, got);
        CHECK(!memcmp(got, want, 20));
    }
#if defined(__aarch64__) && defined(__ARM_FEATURE_SHA2)
    puts("Passed SHA-1 vectors, lengths, alignments and splits (ARM instructions)");
#elif defined(__clang__) && defined(__x86_64__)
    puts(cpu_has_sha1() ? "Passed SHA-1 vectors, lengths, alignments and splits (x86 instructions)"
                        : "Passed SHA-1 vectors, lengths, alignments and splits (portable)");
#else
    puts("Passed SHA-1 vectors, lengths, alignments and splits (portable)");
#endif
    return 0;
}
