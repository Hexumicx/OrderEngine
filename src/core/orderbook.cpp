#include "core/orderbook.hpp"

#include <expected>
#include <stdexcept>

#include "common.hpp"

namespace engine {

std::expected<Trades, std::invalid_argument> OrderBook::AddOrder(OrderId orderId, Price price, Side side, OrderType orderType, Quantity quantity) {
    if (orders_lookup_.contains(orderId)) return std::unexpected(std::invalid_argument("OrderId already exist"));

    Order order = Order(orderId, price, side, orderType, quantity);
    // Attempt to Match with current order
    Trades trades = MatchTrades(order);

    if (order.IsFilled()) return trades;

    if (order.GetOrderType() == OrderType::GoodTillCancel) {
        if (order.GetSide() == Side::Buy) {
            OrderList& target_bid_list = bids_[order.GetPrice()];
            target_bid_list.push_back(order);
            orders_lookup_[order.GetOrderId()] = OrderInfo{order.GetPrice(), order.GetSide(), std::prev(target_bid_list.end())};
        } else {
            OrderList& target_ask_list = asks_[order.GetPrice()];
            target_ask_list.push_back(order);
            orders_lookup_[order.GetOrderId()] = OrderInfo{order.GetPrice(), order.GetSide(), std::prev(target_ask_list.end())};
        }
    }

    return trades;
}

bool OrderBook::CancelOrder(OrderId orderId) {
    auto lookup_it = orders_lookup_.find(orderId);
    if (lookup_it == orders_lookup_.end()) return false;
    OrderInfo& order_info = lookup_it->second;

    if (order_info.side == Side::Buy) {
        if (auto it = bids_.find(order_info.price); it != bids_.end()) {
            OrderList& orders = it->second;
            orders.erase(order_info.order_pointer);
            if (orders.empty()) {
                bids_.erase(order_info.price);
            }
        }
    } else {
        if (auto it = asks_.find(order_info.price); it != asks_.end()) {
            OrderList& orders = it->second;
            orders.erase(order_info.order_pointer);
            if (orders.empty()) {
                asks_.erase(order_info.price);
            }
        }
    }
    orders_lookup_.erase(orderId);
    return true;
}

std::expected<Trades, std::invalid_argument> OrderBook::ModifyOrder(OrderId orderId, Price price, Quantity quantity) {
    auto it = orders_lookup_.find(orderId);
    if (it == orders_lookup_.end()) return std::unexpected(std::invalid_argument("OrderId does not exist"));
    OrderInfo& order_info = it->second;
    Side side = order_info.side;
    OrderType orderType = order_info.order_pointer->GetOrderType();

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

    if (order.GetSide() == Side::Buy) {
        while (!asks_.empty() && !order.IsFilled()) {
            auto it = asks_.begin();
            Price best_ask_price = it->first;
            OrderList& best_asks = it->second;

            if (best_ask_price > order.GetPrice()) return trades;

            Order& first_ask = *best_asks.begin();
            Quantity quantity_to_match = std::min(first_ask.GetRemainingQuantity(), order.GetRemainingQuantity());

            first_ask.Fill(quantity_to_match);
            order.Fill(quantity_to_match);

            if (first_ask.IsFilled()) {
                orders_lookup_.erase(first_ask.GetOrderId());
                best_asks.erase(best_asks.begin());
            }

            if (best_asks.empty()) {
                asks_.erase(best_ask_price);
            }
            trades.push_back(Trade{order.GetOrderId(), first_ask.GetOrderId(), best_ask_price, quantity_to_match});
        }
    } else {
        while (!bids_.empty() && !order.IsFilled()) {
            auto it = bids_.begin();
            Price best_bid_price = it->first;
            OrderList& best_bids = it->second;

            if (best_bid_price < order.GetPrice()) return trades;

            Order& first_bid = *best_bids.begin();
            Quantity quantity_to_match = std::min(first_bid.GetRemainingQuantity(), order.GetRemainingQuantity());

            first_bid.Fill(quantity_to_match);
            order.Fill(quantity_to_match);

            if (first_bid.IsFilled()) {
                orders_lookup_.erase(first_bid.GetOrderId());
                best_bids.erase(best_bids.begin());
            }

            if (best_bids.empty()) {
                bids_.erase(best_bid_price);
            }

            trades.push_back(Trade{first_bid.GetOrderId(), order.GetOrderId(), best_bid_price, quantity_to_match});
        }
    }
    return trades;
}

bool OrderBook::CanFullyMatchTrades(Order& order) const noexcept {
    if (order.GetRemainingQuantity() == 0) return true;
    Quantity possible_matches = 0;
    if (order.GetSide() == Side::Buy) {
        for (auto& [ask_price, ask_orders_list] : asks_) {
            if (ask_price > order.GetPrice()) return false;
            for (const Order& cand_order : ask_orders_list) {
                possible_matches += cand_order.GetRemainingQuantity();
                if (possible_matches >= order.GetRemainingQuantity()) return true;
            }
        }
    } else {
        for (auto& [bid_price, bid_orders_list] : bids_) {
            if (bid_price < order.GetPrice()) return false;
            for (const Order& cand_order : bid_orders_list) {
                possible_matches += cand_order.GetRemainingQuantity();
                if (possible_matches >= order.GetRemainingQuantity()) return true;
            }
        }
    }
    return false;
}

}  // namespace engine