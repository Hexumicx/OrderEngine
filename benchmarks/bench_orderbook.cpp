#include <benchmark/benchmark.h>

#include <iostream>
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

    for (auto _ : state) {
        engine::OrderBook book;
        for (size_t i = 0; i < num_orders; i++) {
            auto [orderid, price, side, orderType, quantity] = test_orders[i];
            book.AddOrder(orderid, price, side, orderType, quantity);
            benchmark::DoNotOptimize(book);
        }
    }
    state.SetItemsProcessed(state.iterations() * num_orders);
}
BENCHMARK(BM_AddOrderGTC);

static void BM_CancelOrder(benchmark::State& state) {
    const size_t num_orders = 100'000;
    std::vector<engine::OrderId> test_orderids;

    std::mt19937 rng{42};
    std::uniform_int_distribution<engine::Price> price_dist(1, 1000);

    for (auto _ : state) {
        state.PauseTiming();
        engine::OrderBook book;
        for (size_t i = 0; i < num_orders; i++) {
            book.AddOrder(i, price_dist(rng), engine::Side::Buy, engine::OrderType::GoodTillCancel, 10);
        }
        state.ResumeTiming();
        for (size_t i = 0; i < num_orders; i++) {
            book.CancelOrder(i);
        }
    }

    state.SetItemsProcessed(state.iterations() * num_orders);
}
BENCHMARK(BM_CancelOrder);

static void BM_OrderBook(benchmark::State& state) {
    OrderBookGenerator generator;
    std::vector<InboundCommand> cmds = generator.GenerateCommands();
    engine::OrderBook book;

    for (auto _ : state) {
        state.PauseTiming();
        book.Reset();
        state.ResumeTiming();
        for (auto& cmd : cmds) {
            ProcessCommand(book, cmd);
            benchmark::DoNotOptimize(book);
        }
        benchmark::DoNotOptimize(book);
    }
    state.SetItemsProcessed(state.iterations() * cmds.size());
}
BENCHMARK(BM_OrderBook);

BENCHMARK_MAIN();