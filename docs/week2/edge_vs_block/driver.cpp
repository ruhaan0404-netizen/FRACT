#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <set>
#include <utility>
#include <vector>

void target(const uint8_t* data, size_t size);

#ifdef MODE_BLOCK
static uint8_t* g_cov_start = nullptr;
static uint8_t* g_cov_stop = nullptr;

extern "C" void __sanitizer_cov_8bit_counters_init(uint8_t* start, uint8_t* stop) {
    g_cov_start = start;
    g_cov_stop = stop;
}

static void reset_counters() {
    for (uint8_t* p = g_cov_start; p < g_cov_stop; ++p) *p = 0;
}

static std::vector<size_t> active_blocks() {
    std::vector<size_t> ids;
    for (uint8_t* p = g_cov_start; p < g_cov_stop; ++p) {
        if (*p != 0) ids.push_back(static_cast<size_t>(p - g_cov_start));
    }
    return ids;
}
#endif

#ifdef MODE_EDGE
static std::vector<uint32_t> g_trace;
static bool g_tracing = false;

extern "C" void __sanitizer_cov_trace_pc_guard_init(uint32_t* start, uint32_t* stop) {
    static uint32_t next_id = 1;
    if (start == stop || *start) return;
    for (uint32_t* x = start; x < stop; ++x) *x = next_id++;
}

extern "C" void __sanitizer_cov_trace_pc_guard(uint32_t* guard) {
    if (!g_tracing || !guard || *guard == 0) return;
    g_trace.push_back(*guard);
}
#endif

int main() {
    const uint8_t even_in[1] = {0x02};
    const uint8_t odd_in[1]  = {0x03};

#ifdef MODE_BLOCK
    printf("Total instrumented counter slots in target.cpp: %td\n", g_cov_stop - g_cov_start);

    reset_counters();
    target(even_in, 1);
    auto b1 = active_blocks();

    reset_counters();
    target(odd_in, 1);
    auto b2 = active_blocks();

    printf("Path 1 (even 0x02) non-zero counters:");
    for (size_t id : b1) printf(" %zu", id);
    printf("\nPath 2 (odd  0x03) non-zero counters:");
    for (size_t id : b2) printf(" %zu", id);
    printf("\nIdentical block set? %s\n", (b1 == b2) ? "YES" : "NO");
#endif

#ifdef MODE_EDGE
    auto run_trace = [](const char* label, const uint8_t* in, size_t len) {
        g_trace.clear();
        g_tracing = true;
        target(in, len);
        g_tracing = false;
        printf("%s guard sequence:", label);
        for (uint32_t g : g_trace) printf(" %u", g);
        printf("\n%s edge pairs:", label);
        std::set<std::pair<uint32_t, uint32_t>> edges;
        for (size_t i = 1; i < g_trace.size(); ++i) {
            edges.insert({g_trace[i - 1], g_trace[i]});
        }
        for (auto [u, v] : edges) printf(" (%u->%u)", u, v);
        printf("\n");
        return edges;
    };

    auto e1 = run_trace("Path 1 (even 0x02)", even_in, 1);
    auto e2 = run_trace("Path 2 (odd  0x03)", odd_in, 1);
    printf("Identical edge-pair set? %s\n", (e1 == e2) ? "YES" : "NO");
#endif
    return 0;
}
