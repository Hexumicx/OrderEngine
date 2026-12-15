#include <x86intrin.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <string>
#include <thread>
#include <vector>

#include "WorkloadGenerator.hpp"
#include "core/orderbook.hpp"

inline uint64_t RdtscStart() {
    _mm_lfence();
    return __rdtsc();
}

inline uint64_t RdtscEnd() {
    unsigned int aux;
    uint64_t t = __rdtscp(&aux);
    _mm_lfence();
    return t;
}

inline uint64_t RdtscOverhead() {
    std::vector<uint64_t> samples;
    samples.reserve(1000);
    for (int i = 0; i < 1000; ++i) {
        uint64_t start = RdtscStart();
        uint64_t end = RdtscEnd();
        samples.push_back(end - start);
    }
    std::sort(samples.begin(), samples.end());
    return samples[samples.size() / 2];
}

double CalibrateNsPerTick() {
    using Clock = std::chrono::steady_clock;
    auto wall_start = Clock::now();
    uint64_t start = RdtscStart();

    std::this_thread::sleep_for(std::chrono::milliseconds(100));

    auto wall_end = Clock::now();
    uint64_t end = RdtscEnd();

    double wall_duration = std::chrono::duration<double, std::nano>(wall_end - wall_start).count();
    double ns_per_tick = static_cast<double>(wall_duration) / (end - start);

    return ns_per_tick;
}


int main() {
    const double ns_per_tick = CalibrateNsPerTick();
    const uint64_t rdtsc_overhead = RdtscOverhead();

    OrderBookGenerator generator;
    GeneratedWorkload workload = generator.GenerateWorkload();
    engine::OrderBook book;
    engine::Trades trades;
    trades.reserve(64);
    
    std::vector<uint64_t> passive_add{};
    std::vector<uint64_t> aggressive_add{};
    std::vector<uint64_t> cancel{};
    std::vector<uint64_t> modify{};
    std::vector<uint64_t> overall{};
    passive_add.reserve(workload.cmds.size());
    aggressive_add.reserve(workload.cmds.size());
    cancel.reserve(workload.cmds.size());
    modify.reserve(workload.cmds.size());
    overall.reserve(workload.cmds.size());

    for (const auto& cmd : workload.warmup_cmds) ProcessCommand(book, cmd, trades);
    for (const auto& cmd : workload.cmds) ProcessCommand(book, cmd, trades);

    book.Reset();
    
    for (const auto& cmd : workload.warmup_cmds) ProcessCommand(book, cmd, trades);

    size_t sink = 0;
    for (const auto& cmd : workload.cmds) {
        uint64_t start = RdtscStart();
        size_t count = ProcessCommand(book, cmd, trades);
        uint64_t end = RdtscEnd();
        sink += count;

        uint64_t raw = end - start;
        uint64_t ticks = raw > rdtsc_overhead ? raw - rdtsc_overhead : 0;
        overall.push_back(ticks);

        if (std::holds_alternative<AddOrderCommand>(cmd)) {
            count > 0 ? aggressive_add.push_back(ticks) : passive_add.push_back(ticks);
        } else if (std::holds_alternative<CancelOrderCommand>(cmd)) {
            cancel.push_back(ticks);
        } else {
            modify.push_back(ticks);
        }
    }
    volatile size_t prevent_opt = sink;
    (void)prevent_opt;

    std::sort(passive_add.begin(), passive_add.end());
    std::sort(aggressive_add.begin(), aggressive_add.end());
    std::sort(cancel.begin(), cancel.end());
    std::sort(modify.begin(), modify.end());
    std::sort(overall.begin(), overall.end());

    auto PrintStats = [ns_per_tick](const std::vector<uint64_t>& times, const std::string& label) {
        if (times.empty()) return;
        size_t n = times.size();
        uint64_t sum = 0;
        for (uint64_t t : times) sum += t;
        double avg = static_cast<double>(sum) / n;
        uint64_t p50 = times[n / 2];
        uint64_t p90 = times[static_cast<size_t>(n * 0.9)];
        uint64_t p99 = times[static_cast<size_t>(n * 0.99)];
        uint64_t p999 = times[static_cast<size_t>(n * 0.999)];
        uint64_t max = times.back();

        double avg_ns = avg * ns_per_tick;
        uint64_t p50_ns = static_cast<uint64_t>(p50 * ns_per_tick);
        uint64_t p90_ns = static_cast<uint64_t>(p90 * ns_per_tick);
        uint64_t p99_ns = static_cast<uint64_t>(p99 * ns_per_tick);
        uint64_t p999_ns = static_cast<uint64_t>(p999 * ns_per_tick);
        uint64_t max_ns = static_cast<uint64_t>(max * ns_per_tick);

        printf("%-15s: count=%6zu  avg=%6.1f ns  p50=%4lu ns  p90=%4lu ns  p99=%4lu ns  p99.9=%4lu ns  max=%6lu ns\n",
               label.c_str(), n, avg_ns, p50_ns, p90_ns, p99_ns, p999_ns, max_ns);
    };

    PrintStats(passive_add, "Passive Add");
    PrintStats(aggressive_add, "Aggressive Add");
    PrintStats(cancel, "Cancel");
    PrintStats(modify, "Modify");
    PrintStats(overall, "Overall");
}