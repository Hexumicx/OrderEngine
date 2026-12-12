#pragma once
#include <expected>
#include <map>

#include "common.hpp"
#include "core/order.hpp"
#include "core/ordermap.hpp"
#include "core/pool.hpp"
#include "core/tradeinfo.hpp"

namespace engine {

enum class OrderError : uint8_t {
    DuplicateOrderId,
    OrderNotFound,
    PoolExhausted,
};

class OrderBook {
   public:
    std::expected<void, OrderError> AddOrder(OrderId order_id, Price price, Side side, OrderType order_type, Quantity quantity, Trades& out_trades);
    bool CancelOrder(OrderId order_id);
    std::expected<void, OrderError> ModifyOrder(OrderId order_id, Price price, Quantity quantity, Trades& out_trades);
    const OrderMap& GetOrderLookup() { return orders_lookup_; }
    Price GetMidPrice() const noexcept;
    void Reset() noexcept;

   private:
    std::map<Price, PriceLevel, std::greater<>> bids_{};
    std::map<Price, PriceLevel, std::less<>> asks_{};
    OrderMap orders_lookup_{};
    Pool pool_{};

    void MatchTrades(Order& order, Trades& out_trades);
    bool CanFullyMatchTrades(Order& order) const noexcept;
};

}  // namespace engine