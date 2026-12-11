#include <algorithm>
#include <cstdint>
#include <limits>
#include <random>
#include <variant>
#include <vector>

#include "core/orderbook.hpp"

struct AddOrderCommand {
    engine::OrderId order_id;
    engine::Price price;
    engine::Side side;
    engine::OrderType orderType;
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

void ProcessCommand(engine::OrderBook& book, const InboundCommand& cmd) {
    std::visit(overloaded{[&book](const AddOrderCommand& c) { book.AddOrder(c.order_id, c.price, c.side, c.orderType, c.quantity); },
                          [&book](const CancelOrderCommand& c) { book.CancelOrder(c.order_id); },
                          [&book](const ModifyOrderCommand& c) { book.ModifyOrder(c.order_id, c.price, c.quantity); }},
               cmd);
}

class OrderBookGenerator {
   public:
    engine::Price GenerateBidPrice(const engine::OrderBook& book) {
        engine::Price current_mid_price = book.GetMidPrice();
        if (current_mid_price == 0) current_mid_price = 10'000;
        engine::Price ticks_away = static_cast<engine::Price>(distance_dist_(rng_)) + 1;
        return std::max<engine::Price>(1, current_mid_price - ticks_away);
    }

    engine::Price GenerateAskPrice(const engine::OrderBook& book) {
        engine::Price current_mid_price = book.GetMidPrice();
        if (current_mid_price == 0) current_mid_price = 10'000;
        engine::Price ticks_away = static_cast<engine::Price>(distance_dist_(rng_)) + 1;
        return current_mid_price + ticks_away;
    }

    engine::Price GeneratePrice(const engine::OrderBook& book, engine::Side side) { return side == engine::Side::Buy ? GenerateBidPrice(book) : GenerateAskPrice(book); }

    engine::Quantity GenerateQuantity() {
        engine::Quantity raw_qty = static_cast<engine::Quantity>(qty_dist_(rng_));
        return std::clamp<engine::Quantity>(raw_qty, 1, 10'000);
    }

    engine::OrderType GenerateOrderType() {
        int roll = roll_dist_(rng_);
        if (roll <= 70) {
            return engine::OrderType::GoodTillCancel;
        } else if (roll <= 90) {
            return engine::OrderType::FillAndKill;
        } else {
            return engine::OrderType::FillOrKill;
        }
    }

    std::vector<InboundCommand> GenerateCommands(size_t num_of_cmds = 100'000) {
        engine::OrderBook book;

        std::vector<InboundCommand> cmds;
        cmds.reserve(num_of_cmds);

        const auto& lookup = book.GetOrderLookup();
        // warmup
        for (size_t i = 0; i < num_of_cmds / 10; i++) {
            engine::OrderId order_id = order_id_dist_(rng_);
            engine::Side side = roll_dist_(rng_) > 50 ? engine::Side::Buy : engine::Side::Sell;
            InboundCommand cmd = AddOrderCommand{order_id, GeneratePrice(book, side), side, engine::OrderType::GoodTillCancel, GenerateQuantity()};
            cmds.push_back(cmd);
            ProcessCommand(book, cmd);
        }

        for (size_t i = 0; i < num_of_cmds; i++) {
            engine::OrderId order_id = order_id_dist_(rng_);
            if (auto it = lookup.find(order_id); it != lookup.end()) {
                engine::Side side = it->second->side;
                int roll = roll_dist_(rng_);
                if (roll <= 70) {
                    InboundCommand cmd = ModifyOrderCommand{order_id, GeneratePrice(book, side), GenerateQuantity()};
                    cmds.push_back(cmd);
                    ProcessCommand(book, cmd);
                } else if (roll <= 90) {
                    InboundCommand cmd = CancelOrderCommand{order_id};
                    cmds.push_back(cmd);
                    ProcessCommand(book, cmd);
                } else {
                    // Invalid command
                    InboundCommand cmd = AddOrderCommand{order_id, GeneratePrice(book, side), side, GenerateOrderType(), GenerateQuantity()};
                    cmds.push_back(cmd);
                }
            } else {
                int roll = roll_dist_(rng_);
                engine::Side side = order_id % 2 ? engine::Side::Buy : engine::Side::Sell;
                if (roll <= 90) {
                    InboundCommand cmd = AddOrderCommand{order_id, GeneratePrice(book, side), side, GenerateOrderType(), GenerateQuantity()};
                    cmds.push_back(cmd);
                    ProcessCommand(book, cmd);
                } else if (roll <= 95) {
                    // Invalid Command
                    InboundCommand cmd = CancelOrderCommand(order_id);
                    cmds.push_back(cmd);
                } else {
                    // Invalid Command
                    InboundCommand cmd = ModifyOrderCommand(order_id, GeneratePrice(book, side), GenerateQuantity());
                    cmds.push_back(cmd);
                }
            }
        }
        return cmds;
    }

   private:
    std::mt19937 rng_{42};
    std::uniform_int_distribution<int> roll_dist_{1, 100};
    std::uniform_int_distribution<engine::OrderId> order_id_dist_{1, 20'000};
    std::exponential_distribution<double> distance_dist_{0.5};  // Price
    std::lognormal_distribution<double> qty_dist_{3.5, 1.0};
};