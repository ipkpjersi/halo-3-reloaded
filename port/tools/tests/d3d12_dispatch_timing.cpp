// CPU-only test of retired timestamp ranges and classification.
#include <cassert>
#include <cstdint>
#include <cstring>
#include "../../sdk/runtime/performance.h"
#include "../../shaders/xenos_spirv_abi.h"
#include "../../sdk/d3d/d3d12_dispatch_timing.h"

int main()
{
    using namespace dx12_timing;
    trace detail = {};
    uint64_t stamps[query_base + query_limit] = {};
    port_profile_pass spans[PORT_PROFILE_PASSES] = {};
    spans[0] = {"render_pass", 2560, 1440, 28, 30, 405};
    spans[1] = spans[2] = spans[3] = spans[4] = {"dispatch", 1, 1, 1, 0, 0};
    spans[5] = {"dispatch", 2, 1, 1, 0, 90};
    for (uint32_t i = 1; i <= 4; ++i) {
        stamps[2+2*i] = 100*i;
        stamps[3+2*i] = 100*i+80;
    }
    detail.jobs[1] = {0, 1, 144, false};
    detail.jobs[2] = {5, 2, 256, true};
    detail.jobs[3] = {13, 0, 0, false};
    detail.jobs[4] = {15, 1, 80, false};
    const uint64_t markers[] = {101,106,146,149,169, 202,204,209,210,212,218,219,225,
                                310,312, 401,406,446,449,469};
    detail.count = sizeof(markers)/sizeof(*markers);
    memcpy(stamps + query_base, markers, sizeof(markers));
    uint32_t n = 6;
    port_profile_pass original[6];
    memcpy(original, spans, sizeof(original));
    assert(summarize(spans, n, detail, stamps, 1.0));
    assert(n == 17 && spans[0].us == 405 && spans[1].us == 90);
    unsigned total = 0;
    for (unsigned i = 2; i < n; ++i) total += spans[i].us;
    assert(total == 4 * 80);
    assert(!strcmp(spans[6].kind, "plain_run") && spans[6].us == 68);
    assert(!strcmp(spans[9].kind, "range_copy") && spans[9].us == 80 &&
           spans[9].width == 2 && spans[9].height == 2 && spans[9].format == 112);
    assert(!strcmp(spans[14].kind, "fallback_copy") && spans[14].us == 11 &&
           spans[14].width == 1 && spans[14].height == 2 && spans[14].format == 128);
    costs c = {};
    assert(!accumulate(c, detail.jobs[1], markers, 4, 100, 180));
    assert(!accumulate(c, detail.jobs[1], markers, 5, 100, 168));
    assert(!accumulate(c, detail.jobs[1], markers, 5, 102, 180));
    uint64_t unordered[] = {101, 99, 103, 104, 105};
    assert(!accumulate(c, detail.jobs[1], unordered, 5, 100, 180));
    assert(!c.calls && !c.copy);

    // Jobs 1 and 4 used different pipelines with identical low digest words.
    // A shared pipeline may have copied on one job and not the next.
    memcpy(spans, original, sizeof(original));
    detail.by_shader = true;
    for (uint32_t i = 1; i <= 4; ++i) {
        detail.digests[i][0] = 9;
        detail.digests[i][3] = i == 4 ? 2 : 1;
    }
    n = 6;
    assert(summarize(spans, n, detail, stamps, 1.0) && n == 26);
    total = 0;
    for (unsigned i = 2; i < n; i += 6) {
        assert(!strcmp(spans[i].kind, "dx12_cs_id") && spans[i].width == 9 && !spans[i].us);
        assert(spans[i].draws == (i == 20 ? 2u : 1u));
        for (unsigned k = 1; k <= 5; ++k) total += spans[i+k].us;
    }
    assert(total == 320 && spans[9].format == 144 && spans[21].format == 80);
    memcpy(spans, original, sizeof(original));
    memset(detail.digests[2], 0, sizeof(detail.digests[2]));
    n = 6;
    assert(!summarize(spans, n, detail, stamps, 1.0));
    return 0;
}
