// Exercise the SDK voice code without starting its engine thread or opening a device.
#include <xtl.h>
#undef EnterCriticalSection
#undef LeaveCriticalSection
#undef TryEnterCriticalSection
#define EnterCriticalSection(lock) ((void)0)
#define LeaveCriticalSection(lock) ((void)0)
#define TryEnterCriticalSection(lock) 1
#include "voice.inl"

extern "C" int printf(const char *, ...);
extern "C" void *calloc(size_t, size_t);
extern "C" void free(void *);
extern "C" void port_audio_log(const char *) {}
extern "C" int port_audio_disabled() { return 1; }
extern "C" unsigned port_audio_open() { return 0; }
extern "C" void port_audio_wake_writer() {}
extern "C" void port_audio_close() {}

// Record only requests to the Xbox-visible heap. Use ordinary memory as its
// backing here so this test never claims the game's address windows.
static struct { void *ptr; unsigned bytes; } blocks[12];
static unsigned live, bytes;
static unsigned failure, calls, private_live, private_bytes;
extern "C" void *fixture_calloc(size_t count, size_t size)
{
    if (++calls == failure) return nullptr;
    void *p = calloc(count, size);
    if (p) {
        ++private_live;
        private_bytes += (unsigned)(count * size);
    }
    return p;
}

extern "C" void fixture_free(void *p)
{
    if (p) --private_live;
    free(p);
}

HANDLE WINAPI GetProcessHeap() { return 0; }
void *WINAPI HeapAlloc(HANDLE, DWORD flags, SIZE_T size)
{
    if (flags != HEAP_ZERO_MEMORY || live == 12) return 0;
    void *p = calloc(1, size);
    if (p) {
        blocks[live].ptr = p;
        blocks[live++].bytes = (unsigned)size;
        bytes += (unsigned)size;
    }
    return p;
}
BOOL WINAPI HeapFree(HANDLE, DWORD, void *p)
{
    for (unsigned i = 0; i < live; ++i) {
        if (blocks[i].ptr != p) continue;
        bytes -= blocks[i].bytes;
        blocks[i] = blocks[--live];
        free(p);
        return 1;
    }
    return 0;
}

#define CHECK(condition) do { if (!(condition)) { printf("voice line %d: %s\n", __LINE__, #condition); return 1; } } while (0)

#include "voice_defaults.inl"

static unsigned pool_game, pool_private, pool_direct, high_addresses;

static int check_voice(unsigned channels, unsigned count = 0, unsigned fail = 0)
{
    calls = 0;
    failure = fail;
    private_bytes = 0;
    XAUDIOSOURCEVOICEINIT init = {};
    if (channels) {
        default_format(init, (unsigned char)channels);
    } else {
        init.Format.SampleType = XAUDIOSAMPLETYPE_FLOAT;
        init.Format.ChannelCount = 2;
        init.Format.SampleRate = 48000;
    }
    unsigned streams = channels ? init.Format.NumStreams : 0;
    IXAudioSourceVoice *source = 0;
    HRESULT result = XAudioCreateSourceVoice(&init, &source);
    if (fail) {
        CHECK(result == E_OUTOFMEMORY && !source && !live && !bytes && !g_voices);
        CHECK(calls == fail && !private_live);
        return 0;
    }
    CHECK(result == S_OK);
    s_voice *voice = source_of(source);
    CHECK(voice && (voice->streams != 0) == (streams != 0));
    CHECK(voice->stream_count == streams);
    unsigned scratch = voice->fifo_capacity * voice->channels * sizeof(float)
        + streams * (sizeof(s_xma_stream) + xma_decoder_size());
    if (count) {
        printf("%u x %u-channel XMA: per voice %u game bytes, %u private payload bytes\n",
            count, channels, bytes, scratch);
        pool_game += count * bytes;
        pool_private += count * scratch;
        for (unsigned i = 0; i < live; ++i) {
            // The direct path on both hosts adds a 32-byte header and rounds
            // each request above the largest pooled class to a 64 KiB mapping.
            const unsigned total = blocks[i].bytes + 32;
            if (total > 131072) pool_direct += count * ((total + 65535) & ~65535u);
        }
    }
    CHECK(live == 2 && bytes == sizeof(s_voice) + voice->channels * k_frame_samples * sizeof(float));
    CHECK(private_bytes == scratch && private_live == (streams ? streams + 2 : 1));
    CHECK(((size_t)voice->fifo & 15u) == 0);
    if ((size_t)voice->fifo > 0xffffffffu) high_addresses |= 1;
    for (unsigned i = 0; i < voice->channels * voice->fifo_capacity; ++i)
        CHECK(voice->fifo[i] == 0.0f);
    if ((size_t)voice->streams > 0xffffffffu) high_addresses |= 2;
    for (unsigned i = 0; i < streams; ++i) {
        s_xma_stream &stream = voice->streams[i];
        CHECK(stream.decoder && !((size_t)stream.decoder & 15));
        if ((size_t)stream.decoder > 0xffffffffu) high_addresses |= 4;
        const unsigned samples = stream.channels * XMA_SAMPLES_PER_FRAME;
        for (unsigned j = 0; j < samples; ++j) stream.samples[j] = 1.0f;
        xma_decoder_flush(stream.decoder, stream.samples);
        for (unsigned j = 0; j < samples; ++j) CHECK(stream.samples[j] == 0.0f);
    }
    if (!streams) {
        float samples[2 * 512];
        for (int i = 0; i < 512; ++i) {
            samples[2*i] = (float)i / 1024.0f;
            samples[2*i+1] = -samples[2*i];
        }
        XAUDIOPACKET packet = {};
        packet.pBuffer = samples;
        packet.BufferSize = sizeof(samples);
        CHECK(XAudioSourceVoice_SubmitPacket(source, &packet, (XAUDIOSUBMITPACKET)0) == S_OK);
        for (int frame = 0; frame < 2; ++frame) {
            render_source(voice, -1.0f);
            for (int i = 0; i < 256; ++i) {
                CHECK(voice->mix[i] == samples[512*frame + 2*i]);
                CHECK(voice->mix[256+i] == samples[512*frame + 2*i + 1]);
            }
        }
    }
    CHECK(!XAudioVoice_Release((IXAudioVoice *)source));
    CHECK(!live && !bytes && !g_voices);
    CHECK(!private_live);
    return 0;
}

int main()
{
    CHECK(!check_voice(0));
    for (unsigned i = 0; default_channels[i]; ++i)
        CHECK(!check_voice(default_channels[i], default_counts[i]));
    printf("Default pool model: game %u, private payload %u, direct mappings %u bytes\n",
        pool_game, pool_private, pool_direct);
    CHECK(!pool_direct);
    // A host heap is free to return low addresses. Make high-address test
    // coverage explicit without requiring a particular OS placement policy.
    printf("Pointers observed above 4 GiB: FIFO %u, streams %u, decoder %u\n",
        high_addresses & 1u, (high_addresses >> 1) & 1u, (high_addresses >> 2) & 1u);
    for (unsigned i = 1; i <= 5; ++i) CHECK(!check_voice(6, 0, i));
    CHECK(!check_voice(0));
    CHECK(!port_audio_private_alloc((size_t)-1));
    CHECK(!port_audio_private_alloc(0) && !private_live);
    printf("Audio allocation, PCM samples, partial failure and reuse passed\n");
    return 0;
}
