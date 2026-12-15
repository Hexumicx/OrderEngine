#include "core/orderbook.hpp"

#include <expected>

#include "common.hpp"
#include "core/pool.hpp"

namespace engine {

std::expected<void, OrderError> OrderBook::AddOrder(OrderId order_id, Price price, Side side, OrderType order_type, Quantity quantity, Trades& out_trades) {
    out_trades.clear();
    if (quantity == 0) [[unlikely]]
        return std::unexpected(OrderError::InvalidQuantity);
    if (orders_lookup_.Contains(order_id)) [[unlikely]]
        return std::unexpected(OrderError::DuplicateOrderId);
    if (price < min_price_ || price >= max_price_) [[unlikely]]
        return std::unexpected(OrderError::PriceOutOfRange);

    Order order = Order(order_id, price, side, order_type, quantity);
    if (order.order_type == OrderType::FillOrKill && !CanFullyMatchTrades(order)) return {};

    // Attempt to Match with current order
    MatchTrades(order, out_trades);

    if (order.IsFilled()) {
        return {};
    }

    if (order.order_type == OrderType::GoodTillCancel) {
        Order* allocated_order = pool_.Allocate(order);
        if (allocated_order == nullptr) [[unlikely]]
            return std::unexpected(OrderError::PoolExhausted);

        if (side == Side::Buy) {
            bids_.AddOrder(order.price - min_price_, allocated_order);
        } else {
            asks_.AddOrder(order.price - min_price_, allocated_order);
        }
        orders_lookup_.Insert(allocated_order->order_id, allocated_order);
    }
    return {};
}

bool OrderBook::CancelOrder(OrderId order_id) {
    Order* order = orders_lookup_.Erase(order_id);
    if (order == nullptr) return false;

    if (order->side == Side::Buy) {
        bids_.RemoveOrder(order->price - min_price_, order);
    } else {
        asks_.RemoveOrder(order->price - min_price_, order);
    }

    pool_.Deallocate(order);
    return true;
}

std::expected<void, OrderError> OrderBook::ModifyOrder(OrderId order_id, Price price, Quantity quantity, Trades& out_trades) {
    out_trades.clear();

    if (price < min_price_ || price >= max_price_) [[unlikely]]
        return std::unexpected(OrderError::PriceOutOfRange);

    Order* order = orders_lookup_.Find(order_id);
    if (order == nullptr) return std::unexpected(OrderError::OrderNotFound);

    Quantity filled = order->quantity - order->remaining_quantity;

    if (quantity <= filled) {
        CancelOrder(order_id);
        return {};
    }
    Quantity new_remaining = quantity - filled;

    if (price == order->price && new_remaining <= order->remaining_quantity) {
        Quantity delta = order->remaining_quantity - new_remaining;
        order->remaining_quantity = new_remaining;
        order->quantity = quantity;

        if (order->side == Side::Buy) {
            bids_.Level(order->price - min_price_).total_volume -= delta;
        } else {
            asks_.Level(order->price - min_price_).total_volume -= delta;
        }
        return {};
    }

    Side side = order->side;
    OrderType orderType = order->order_type;
    CancelOrder(order_id);
    return AddOrder(order_id, price, side, orderType, new_remaining, out_trades);
}

Price OrderBook::GetMidPrice() const noexcept {
    if (bids_.Empty() && asks_.Empty()) return 0;
    if (!bids_.Empty() && !asks_.Empty()) {
        const Price best_bid = bids_.BestIdx() + min_price_;
        const Price best_ask = asks_.BestIdx() + min_price_;
        return best_bid + (best_ask - best_bid) / 2;
    }
    return asks_.Empty() ? bids_.BestIdx() + min_price_ : asks_.BestIdx() + min_price_;
}

void OrderBook::MatchTrades(Order& order, Trades& out_trades) {
    if (order.side == Side::Buy) {
        while (!asks_.Empty() && !order.IsFilled()) {
            Price best_ask_price = asks_.BestIdx() + min_price_;
            PriceLevel& best_asks = asks_.BestLevel();

            if (best_ask_price > order.price) return;

            Order& first_ask = *best_asks.head;
            Quantity quantity_to_match = std::min(first_ask.remaining_quantity, order.remaining_quantity);

            order.Fill(quantity_to_match);
            best_asks.FillHead(quantity_to_match);

            out_trades.push_back(Trade{order.order_id, first_ask.order_id, best_ask_price, quantity_to_match});

            if (first_ask.IsFilled()) {
                orders_lookup_.Erase(first_ask.order_id);
                asks_.PopBestHead();
                pool_.Deallocate(&first_ask);
            }
        }
    } else {
        while (!bids_.Empty() && !order.IsFilled()) {
            Price best_bid_price = bids_.BestIdx() + min_price_;
            PriceLevel& best_bids = bids_.BestLevel();

            if (best_bid_price < order.price) return;

            Order& first_bid = *best_bids.head;
            Quantity quantity_to_match = std::min(first_bid.remaining_quantity, order.remaining_quantity);

            order.Fill(quantity_to_match);
            best_bids.FillHead(quantity_to_match);

            out_trades.push_back(Trade{first_bid.order_id, order.order_id, best_bid_price, quantity_to_match});

            if (first_bid.IsFilled()) {
                orders_lookup_.Erase(first_bid.order_id);
                bids_.PopBestHead();
                pool_.Deallocate(&first_bid);
            }
        }
    }
}

bool OrderBook::CanFullyMatchTrades(Order& order) const noexcept {
    if (order.remaining_quantity == 0) return true;
    uint64_t possible_matches = 0;
    if (order.side == Side::Buy) {
        size_t idx = asks_.BestIdx();
        while (idx != INVALID_IDX) {
            if (idx + min_price_ > order.price) return false;
            possible_matches += asks_.Level(idx).total_volume;
            if (possible_matches >= order.remaining_quantity) return true;
            idx = asks_.NextActive(idx);
        }
    } else {
        size_t idx = bids_.BestIdx();
        while (idx != INVALID_IDX) {
            if (idx + min_price_ < order.price) return false;
            possible_matches += bids_.Level(idx).total_volume;
            if (possible_matches >= order.remaining_quantity) return true;
            idx = bids_.NextActive(idx);
        }
    }
    return false;
}

void OrderBook::Reset() noexcept {
    bids_.Reset();
    asks_.Reset();
    orders_lookup_.Clear();
    pool_.Reset();
}

}  // namespace engine