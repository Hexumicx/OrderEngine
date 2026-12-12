#pragma once

#include <algorithm>
#include <cstdint>
#include <iostream>
#include <random>
#include <variant>
#include <vector>

#include "core/orderbook.hpp"

struct AddOrderCommand {
    engine::OrderId order_id;
    engine::Price price;
    engine::Side side;
    engine::OrderType order_type;
    engine::Quantity quantity;
};

struct CancelOrderCommand {
    engine::OrderId order_id;
};

struct ModifyOrderCommand {
    engine::OrderId order_id;
    engine::Price price;
    engine::Quantity quantity;
};

template <class... Ts>
struct overloaded : Ts... {
    using Ts::operator()...;
};

using InboundCommand = std::variant<AddOrderCommand, CancelOrderCommand, ModifyOrderCommand>;

inline size_t ProcessCommand(engine::OrderBook& book, const InboundCommand& cmd, engine::Trades& trades) {
    return std::visit(overloaded{[&book, &trades](const AddOrderCommand& c) -> size_t {
                                     auto res = book.AddOrder(c.order_id, c.price, c.side, c.order_type, c.quantity, trades);
                                     return res.has_value() ? trades.size() : 0;
                                 },
                                 [&book](const CancelOrderCommand& c) -> size_t { return book.CancelOrder(c.order_id) ? 1 : 0; },
                                 [&book, &trades](const ModifyOrderCommand& c) -> size_t {
                                     auto res = book.ModifyOrder(c.order_id, c.price, c.quantity, trades);
                                     return res.has_value() ? trades.size() : 0;
                                 }},
                      cmd);
}

struct WorkloadConfig {
    size_t warmup_orders = 20'000;
    size_t num_commands = 100'000;
    int add_pct = 50;
    int cancel_pct = 40;
    // Remaining (100 - add_pct - cancel_pct) is Modify
    int aggressive_pct = 20;  // % of Adds that cross the spread
    int invalid_pct = 2;      // % of commands that are intentionally invalid
    uint32_t seed = 42;
};

struct WorkloadStats {
    size_t adds = 0;
    size_t aggressive_adds = 0;
    size_t cancels = 0;
    size_t modifies = 0;
    size_t invalid = 0;
    size_t trades_executed = 0;
    size_t warmup_resting_orders = 0;
    size_t final_resting_orders = 0;
};

struct GeneratedWorkload {
    std::vector<InboundCommand> warmup_cmds;
    std::vector<InboundCommand> cmds;
    WorkloadStats stats;
};

class OrderBookGenerator {
   public:
    explicit OrderBookGenerator(WorkloadConfig config = {}) : config_(config), rng_(config.seed) {}

    engine::Price GeneratePassivePrice(const engine::OrderBook& book, engine::Side side) {
        engine::Price mid = GetAnchoredMidPrice(book);
        engine::Price ticks_away = static_cast<engine::Price>(passive_distance_dist_(rng_)) + 1;
        if (side == engine::Side::Buy) {
            return mid > ticks_away ? mid - ticks_away : 1;
        }
        return mid + ticks_away;
    }

    engine::Price GenerateAggressivePrice(const engine::OrderBook& book, engine::Side side) {
        engine::Price mid = GetAnchoredMidPrice(book);
        engine::Price ticks_through = static_cast<engine::Price>(aggressive_distance_dist_(rng_)) + 1;
        if (side == engine::Side::Buy) {
            return mid + ticks_through;
        }
        return mid > ticks_through ? mid - ticks_through : 1;
    }

    engine::Quantity GenerateQuantity() {
        engine::Quantity raw_qty = static_cast<engine::Quantity>(qty_dist_(rng_));
        return std::clamp<engine::Quantity>(raw_qty, 1, 10'000);
    }

    engine::OrderType GenerateAggressiveOrderType() {
        int roll = roll_dist_(rng_);
        if (roll <= 40) {
            return engine::OrderType::GoodTillCancel;
        } else if (roll <= 75) {
            return engine::OrderType::FillAndKill;
        } else {
            return engine::OrderType::FillOrKill;
        }
    }

    GeneratedWorkload GenerateWorkload() {
        engine::OrderBook book;
        engine::Trades trades{64};
        GeneratedWorkload workload;
        workload.warmup_cmds.reserve(config_.warmup_orders);
        workload.cmds.reserve(config_.num_commands);

        const auto& lookup = book.GetOrderLookup();
        std::vector<engine::OrderId> active_ids;
        active_ids.reserve(config_.warmup_orders * 2);

        engine::OrderId next_order_id = 1;

        auto PickActiveOrder = [&]() -> engine::Order* {
            while (!active_ids.empty()) {
                std::uniform_int_distribution<size_t> idx_dist(0, active_ids.size() - 1);
                size_t idx = idx_dist(rng_);
                engine::OrderId id = active_ids[idx];
                if (engine::Order* order = lookup.Find(id)) {
                    return order;
                }
                active_ids[idx] = active_ids.back();
                active_ids.pop_back();
            }
            return nullptr;
        };

        // 1. Warmup
        for (size_t i = 0; i < config_.warmup_orders; i++) {
            engine::OrderId order_id = next_order_id++;
            engine::Side side = (i & 1) == 0 ? engine::Side::Buy : engine::Side::Sell;
            engine::Price price = GeneratePassivePrice(book, side);
            InboundCommand cmd = AddOrderCommand{order_id, price, side, engine::OrderType::GoodTillCancel, GenerateQuantity()};
            workload.warmup_cmds.push_back(cmd);
            ProcessCommand(book, cmd, trades);
            if (lookup.Contains(order_id)) {
                active_ids.push_back(order_id);
            }
        }
        workload.stats.warmup_resting_orders = lookup.Size();

        // 2. Generate Valid Workload
        for (size_t i = 0; i < config_.num_commands; i++) {
            int op_roll = roll_dist_(rng_);
            // Bias Add when low number of orders
            if (lookup.Size() < config_.warmup_orders / 2) {
                op_roll = 1;
            }

            if (op_roll <= config_.add_pct || lookup.Empty()) {
                engine::OrderId order_id = next_order_id++;
                engine::Side side = roll_dist_(rng_) <= 50 ? engine::Side::Buy : engine::Side::Sell;
                bool is_aggressive = roll_dist_(rng_) <= config_.aggressive_pct;

                engine::Price price = is_aggressive ? GenerateAggressivePrice(book, side) : GeneratePassivePrice(book, side);
                engine::OrderType type = is_aggressive ? GenerateAggressiveOrderType() : engine::OrderType::GoodTillCancel;

                InboundCommand cmd = AddOrderCommand{order_id, price, side, type, GenerateQuantity()};
                workload.cmds.push_back(cmd);
                size_t trade_cnts = ProcessCommand(book, cmd, trades);

                workload.stats.adds++;
                if (is_aggressive) workload.stats.aggressive_adds++;
                workload.stats.trades_executed += trade_cnts;

                if (lookup.Contains(order_id)) {
                    active_ids.push_back(order_id);
                }
            } else if (op_roll <= config_.add_pct + config_.cancel_pct) {
                engine::Order* target = PickActiveOrder();
                if (target != nullptr) {
                    InboundCommand cmd = CancelOrderCommand{target->order_id};
                    workload.cmds.push_back(cmd);
                    ProcessCommand(book, cmd, trades);
                    workload.stats.cancels++;
                }
            } else {
                engine::Order* target = PickActiveOrder();
                if (target != nullptr) {
                    bool is_aggressive = roll_dist_(rng_) <= config_.aggressive_pct;
                    engine::Price new_price = is_aggressive ? GenerateAggressivePrice(book, target->side) : GeneratePassivePrice(book, target->side);
                    InboundCommand cmd = ModifyOrderCommand{target->order_id, new_price, GenerateQuantity()};
                    workload.cmds.push_back(cmd);
                    size_t trade_cnts = ProcessCommand(book, cmd, trades);

                    workload.stats.modifies++;
                    workload.stats.trades_executed += trade_cnts;
                }
            }
        }

        workload.stats.final_resting_orders = lookup.Size();
        return workload;
    }

   private:
    engine::Price GetAnchoredMidPrice(const engine::OrderBook& book) const noexcept {
        engine::Price mid = book.GetMidPrice();
        return mid == 0 ? 10'000 : mid;
    }

    WorkloadConfig config_;
    std::mt19937 rng_;
    std::uniform_int_distribution<int> roll_dist_{1, 100};
    std::exponential_distribution<double> passive_distance_dist_{0.15};    // Mean ~6-7 ticks from mid
    std::exponential_distribution<double> aggressive_distance_dist_{0.4};  // Crosses 1-5 levels
    std::lognormal_distribution<double> qty_dist_{3.5, 1.0};
};
