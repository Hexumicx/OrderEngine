#include <benchmark/benchmark.h>

#include <random>
#include <vector>

#include "WorkloadGenerator.hpp"
#include "core/orderbook.hpp"

static void BM_AddOrderGTC(benchmark::State& state) {
    const size_t num_orders = 100'000;
    std::vector<AddOrderCommand> test_orders;
    test_orders.reserve(num_orders);

    std::mt19937 rng{42};
    std::uniform_int_distribution<engine::Price> bids_dist(10, 90);
    std::uniform_int_distribution<engine::Price> ask_dist(110, 200);
    std::uniform_int_distribution<engine::Quantity> qty_dist(1, 100);

    for (size_t i = 0; i < num_orders; i++) {
        test_orders.push_back({i, (i & 1) == 0 ? bids_dist(rng) : ask_dist(rng), (i & 1) == 0 ? engine::Side::Buy : engine::Side::Sell,
                               engine::OrderType::GoodTillCancel, qty_dist(rng)});
    }

    engine::OrderBook book;
    engine::Trades trades;
    trades.reserve(64);
    for (auto _ : state) {
        state.PauseTiming();
        book.Reset();
        state.ResumeTiming();
        for (size_t i = 0; i < num_orders; i++) {
            const auto& [order_id, price, side, order_type, quantity] = test_orders[i];
            auto res = book.AddOrder(order_id, price, side, order_type, quantity, trades);
            benchmark::DoNotOptimize(res);
        }
    }
    state.SetItemsProcessed(state.iterations() * num_orders);
}
BENCHMARK(BM_AddOrderGTC);

static void BM_CancelOrder(benchmark::State& state) {
    const size_t num_orders = 100'000;

    std::mt19937 rng{42};
    std::uniform_int_distribution<engine::Price> price_dist(1, 1000);
    std::vector<engine::Price> prices;
    prices.reserve(num_orders);
    for (size_t i = 0; i < num_orders; i++) {
        prices.push_back(price_dist(rng));
    }

    engine::OrderBook book;
    engine::Trades trades;
    trades.reserve(64);
    for (auto _ : state) {
        state.PauseTiming();
        book.Reset();
        for (size_t i = 0; i < num_orders; i++) {
            book.AddOrder(i, prices[i], engine::Side::Buy, engine::OrderType::GoodTillCancel, 10, trades);
        }
        state.ResumeTiming();
        for (size_t i = 0; i < num_orders; i++) {
            bool cancelled = book.CancelOrder(i);
            benchmark::DoNotOptimize(cancelled);
        }
    }

    state.SetItemsProcessed(state.iterations() * num_orders);
}
BENCHMARK(BM_CancelOrder);

static void BM_OrderBook(benchmark::State& state) {
    OrderBookGenerator generator;
    GeneratedWorkload workload = generator.GenerateWorkload();
    engine::OrderBook book;
    engine::Trades trades;
    trades.reserve(64);

    for (auto _ : state) {
        state.PauseTiming();
        book.Reset();
        for (const auto& cmd : workload.warmup_cmds) {
            ProcessCommand(book, cmd, trades);
        }
        state.ResumeTiming();

        for (const auto& cmd : workload.cmds) {
            size_t count = ProcessCommand(book, cmd, trades);
            benchmark::DoNotOptimize(count);
        }
    }

    state.SetItemsProcessed(state.iterations() * workload.cmds.size());
    state.counters["trades"] = static_cast<double>(workload.stats.trades_executed);
    state.counters["adds"] = static_cast<double>(workload.stats.adds);
    state.counters["cancels"] = static_cast<double>(workload.stats.cancels);
    state.counters["modifies"] = static_cast<double>(workload.stats.modifies);
    state.counters["resting"] = static_cast<double>(workload.stats.final_resting_orders);
}
BENCHMARK(BM_OrderBook);

BENCHMARK_MAIN();
