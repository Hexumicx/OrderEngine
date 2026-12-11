#include "core/orderbook.hpp"

#include <expected>
#include <stdexcept>

#include "common.hpp"
#include "core/pool.hpp"

namespace engine {

std::expected<Trades, OrderError> OrderBook::AddOrder(OrderId orderId, Price price, Side side, OrderType orderType, Quantity quantity) {
    if (orders_lookup_.contains(orderId)) return std::unexpected(OrderError::DuplicateOrderId);

    Order order = Order(orderId, price, side, orderType, quantity);
    if (order.order_type == OrderType::FillOrKill && !CanFullyMatchTrades(order)) return {};

    // Attempt to Match with current order
    Trades trades = MatchTrades(order);

    if (order.IsFilled()) {
        return trades;
    }

    if (order.order_type == OrderType::GoodTillCancel) {
        Order* allocated_order = pool_.Allocate(order);
        if (allocated_order == nullptr) [[unlikely]] return std::unexpected(OrderError::PoolExhausted);

        PriceLevel& target_list = order.side == Side::Buy ? bids_[order.price] : asks_[order.price];
        target_list.AddOrder(allocated_order);
        target_list.total_volume += allocated_order->remaining_quantity;
        orders_lookup_[allocated_order->order_id] = allocated_order;
    }

    return trades;
}

bool OrderBook::CancelOrder(OrderId orderId) {
    auto lookup_it = orders_lookup_.find(orderId);
    if (lookup_it == orders_lookup_.end()) return false;
    Order* order = lookup_it->second;

    if (order->side == Side::Buy) {
        if (auto it = bids_.find(order->price); it != bids_.end()) {
            PriceLevel& price_level = it->second;
            price_level.RemoveOrder(order);
            price_level.total_volume -= order->remaining_quantity;
            if (price_level.Empty()) {
                bids_.erase(it);
            }
        }
    } else {
        if (auto it = asks_.find(order->price); it != asks_.end()) {
            PriceLevel& price_level = it->second;
            price_level.RemoveOrder(order);
            price_level.total_volume -= order->remaining_quantity;
            if (price_level.Empty()) {
                asks_.erase(it);
            }
        }
    }

    pool_.Deallocate(order);
    orders_lookup_.erase(lookup_it);
    return true;
}

std::expected<Trades, OrderError> OrderBook::ModifyOrder(OrderId orderId, Price price, Quantity quantity) {
    auto it = orders_lookup_.find(orderId);
    if (it == orders_lookup_.end()) return std::unexpected(OrderError::OrderNotFound);
    Order* order = it->second;
    Side side = order->side;
    OrderType orderType = order->order_type;

    CancelOrder(orderId);
    return AddOrder(orderId, price, side, orderType, quantity);
}

Price OrderBook::GetMidPrice() const noexcept {
    if (bids_.empty() && asks_.empty()) return 0;
    if (!bids_.empty() && !asks_.empty()) {
        const Price best_bid = bids_.begin()->first;
        const Price best_ask = asks_.begin()->first;
        return best_bid + (best_ask - best_bid) / 2;
    }
    return asks_.empty() ? bids_.begin()->first : asks_.begin()->first;
}

Trades OrderBook::MatchTrades(Order& order) {
    Trades trades;
    trades.reserve(16);

    if (order.side == Side::Buy) {
        while (!asks_.empty() && !order.IsFilled()) {
            auto it = asks_.begin();
            Price best_ask_price = it->first;
            PriceLevel& best_asks = it->second;

            if (best_ask_price > order.price) return trades;

            Order& first_ask = *best_asks.head;
            Quantity quantity_to_match = std::min(first_ask.remaining_quantity, order.remaining_quantity);

            first_ask.Fill(quantity_to_match);
            order.Fill(quantity_to_match);
            best_asks.total_volume -= quantity_to_match;

            trades.push_back(Trade{order.order_id, first_ask.order_id, best_ask_price, quantity_to_match});

            if (first_ask.IsFilled()) {
                orders_lookup_.erase(first_ask.order_id);
                best_asks.PopHead();
                pool_.Deallocate(&first_ask);
            }

            if (best_asks.Empty()) {
                asks_.erase(it);
            }
        }
    } else {
        while (!bids_.empty() && !order.IsFilled()) {
            auto it = bids_.begin();
            Price best_bid_price = it->first;
            PriceLevel& best_bids = it->second;

            if (best_bid_price < order.price) return trades;

            Order& first_bid = *best_bids.head;
            Quantity quantity_to_match = std::min(first_bid.remaining_quantity, order.remaining_quantity);

            first_bid.Fill(quantity_to_match);
            order.Fill(quantity_to_match);
            best_bids.total_volume -= quantity_to_match;
            
            trades.push_back(Trade{first_bid.order_id, order.order_id, best_bid_price, quantity_to_match});

            if (first_bid.IsFilled()) {
                orders_lookup_.erase(first_bid.order_id);
                best_bids.PopHead();
                pool_.Deallocate(&first_bid);
            }

            if (best_bids.Empty()) {
                bids_.erase(it);
            }

        }
    }
    return trades;
}

bool OrderBook::CanFullyMatchTrades(Order& order) const noexcept {
    if (order.remaining_quantity == 0) return true;
    uint64_t possible_matches = 0;
    if (order.side == Side::Buy) {
        for (auto& [ask_price, ask_orders_list] : asks_) {
            if (ask_price > order.price) return false;
            possible_matches += ask_orders_list.total_volume;
            if (possible_matches >= order.remaining_quantity) return true;
        }
    } else {
        for (auto& [bid_price, bid_orders_list] : bids_) {
            if (bid_price < order.price) return false;
            possible_matches += bid_orders_list.total_volume;
            if (possible_matches >= order.remaining_quantity) return true;
        }
    }
    return false;
}

void OrderBook::Reset() noexcept{
    bids_.clear();
    asks_.clear();
    orders_lookup_.clear();
    pool_.Reset();

}

}  // namespace engine