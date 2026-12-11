#pragma once
#include <expected>
#include <map>
#include <unordered_map>

#include "common.hpp"
#include "core/pool.hpp"
#include "order.hpp"
#include "tradeinfo.hpp"

namespace engine {

enum class OrderError : uint8_t {
    DuplicateOrderId,
    OrderNotFound,
    PoolExhausted,
};

class OrderBook {
   public:
    std::expected<Trades, OrderError> AddOrder(OrderId order_id, Price price, Side side, OrderType orderType, Quantity quantity);
    bool CancelOrder(OrderId order_id);
    std::expected<Trades, OrderError> ModifyOrder(OrderId order_id, Price price, Quantity quantity);
    const std::unordered_map<OrderId, Order*>& GetOrderLookup() { return orders_lookup_; }
    Price GetMidPrice() const noexcept;
    void Reset() noexcept;

   private:
    std::map<Price, PriceLevel, std::greater<>> bids_{};
    std::map<Price, PriceLevel, std::less<>> asks_{};
    std::unordered_map<OrderId, Order*> orders_lookup_{};
    Pool pool_{};

    Trades MatchTrades(Order& order);
    bool CanFullyMatchTrades(Order& order) const noexcept;
};

}  // namespace engine