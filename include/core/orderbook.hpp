#pragma once
#include <expected>

#include "common.hpp"
#include "core/bookside.hpp"
#include "core/order.hpp"
#include "core/ordermap.hpp"
#include "core/pool.hpp"
#include "core/tradeinfo.hpp"

namespace engine {

enum class OrderError : uint8_t {
    DuplicateOrderId,
    OrderNotFound,
    PriceOutOfRange,
    PoolExhausted,
    InvalidQuantity,
};

class OrderBook {
   public:
    OrderBook(Price min_price = 0, Price max_price = 100'000)
        : min_price_(min_price), max_price_(max_price), bids_(max_price - min_price), asks_(max_price - min_price) {};

    std::expected<void, OrderError> AddOrder(OrderId order_id, Price price, Side side, OrderType order_type, Quantity quantity, Trades& out_trades);
    bool CancelOrder(OrderId order_id);
    std::expected<void, OrderError> ModifyOrder(OrderId order_id, Price price, Quantity quantity, Trades& out_trades);
    const OrderMap& GetOrderLookup() { return orders_lookup_; }
    Price GetMidPrice() const noexcept;
    void Reset() noexcept;

   private:
    Price min_price_;
    Price max_price_;
    BookSide<Side::Buy> bids_;
    BookSide<Side::Sell> asks_;
    OrderMap orders_lookup_{};
    Pool pool_{};

    void MatchTrades(Order& order, Trades& out_trades);
    bool CanFullyMatchTrades(Order& order) const noexcept;
};

}  // namespace engine