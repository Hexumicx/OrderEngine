#pragma once
#include <map>
#include <unordered_map>
#include <expected>

#include "common.hpp"
#include "order.hpp"
#include "tradeinfo.hpp"

namespace engine {

struct OrderInfo {
    Price price;
    Side side;
    OrderList::iterator order_pointer;
};

class OrderBook {
   public:
    std::expected<Trades, std::invalid_argument> AddOrder(OrderId orderId, Price price, Side side, OrderType orderType, Quantity quantity);
    bool CancelOrder(OrderId orderId);
    std::expected<Trades, std::invalid_argument> ModifyOrder(OrderId orderId, Price price, Quantity quantity);
    const std::unordered_map<OrderId, OrderInfo>& GetOrderLookup() { return orders_lookup_; }
    Price GetMidPrice() const noexcept;

   private:
    std::map<Price, OrderList, std::greater<>> bids_{};
    std::map<Price, OrderList, std::less<>> asks_{};
    std::unordered_map<OrderId, OrderInfo> orders_lookup_{};

    Trades MatchTrades(Order& order);
    bool CanFullyMatchTrades(Order& order) const noexcept;
};

}  // namespace engine