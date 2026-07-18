#include <iostream>
#include <list>
#include <map>
#include <stdexcept>
#include <unordered_map>
#include <vector>

enum class OrderType {
    GoodTillCancel,
    ImmediateOrCancel,
};

enum class Side {
    Buy,
    Sell,
};

using OrderId = uint64_t;
using Price = uint32_t;
using Quantity = uint32_t;

class Order {
   public:
    Order(OrderId orderId, Price price, Side side, OrderType orderType, Quantity quantity)
        : order_id_{orderId}, price_{price}, side_{side}, order_type_{orderType}, quantity_{quantity}, remaining_quantity_{quantity} {};

    OrderId GetOrderId() const { return order_id_; }
    Price GetPrice() const { return price_; }
    Side GetSide() const { return side_; }
    OrderType GetOrderType() const { return order_type_; }
    Quantity GetQuantity() const { return quantity_; }
    Quantity GetRemainingQuantity() const { return remaining_quantity_; };

    void Fill(Quantity quantity) {
        if (quantity > remaining_quantity_) {
            throw std::invalid_argument("Fill quantity greater than remaining quantity");
        }
        remaining_quantity_ -= quantity;
    }

    bool IsFilled() const { return remaining_quantity_ == 0; }

   private:
    OrderId order_id_;
    Price price_;
    Side side_;
    OrderType order_type_;
    Quantity quantity_;
    Quantity remaining_quantity_;
};

using OrderList = std::list<Order>;

class TradeInfo {
   public:
    TradeInfo(Price price, Side side, Quantity quantity) : price_{price}, side_{side}, quantity_{quantity} {};

    Price GetPrice() const { return price_; }
    Side GetSide() const { return side_; }
    Quantity GetQuantity() const { return quantity_; }

   private:
    Price price_;
    Side side_;
    Quantity quantity_;
};

class Trade {
   public:
    Trade(const TradeInfo& bidTrade, const TradeInfo& askTrade) : bid_trade_{bidTrade}, ask_trade_{askTrade} {};

    const TradeInfo& GetBidTrade() const { return bid_trade_; }
    const TradeInfo& GetAskTrade() const { return ask_trade_; }

   private:
    TradeInfo bid_trade_;
    TradeInfo ask_trade_;
};

using Trades = std::vector<Trade>;

struct OrderInfo {
    Price price;
    Side side;
    OrderList::iterator order_pointer;
};

class OrderBook {
   public:
    Trades AddOrder(Order& order) {
        if (orders_lookup_.contains(order.GetOrderId())) return {};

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

    void CancelOrder(OrderId order_id) {
        auto it = orders_lookup_.find(order_id);
        if (it == orders_lookup_.end()) return;
        OrderInfo& order_info = it->second;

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
        orders_lookup_.erase(order_id);
    }

   private:
    std::map<Price, OrderList, std::greater<>> bids_{};
    std::map<Price, OrderList, std::less<>> asks_{};
    std::unordered_map<OrderId, OrderInfo> orders_lookup_{};

    Trades MatchTrades(Order& order) {
        Trades trades;
        trades.reserve(16);

        if (order.GetSide() == Side::Buy) {
            while (!asks_.empty() && !order.IsFilled()) {
                auto& [best_ask_price, best_asks] = *asks_.begin();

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
                trades.push_back(Trade{TradeInfo{best_ask_price, Side::Buy, quantity_to_match}, TradeInfo{best_ask_price, Side::Sell, quantity_to_match}});
            }
        } else {
            while (!bids_.empty() && !order.IsFilled()) {
                auto& [best_bid_price, best_bids] = *bids_.begin();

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
                trades.push_back(Trade{TradeInfo{best_bid_price, Side::Buy, quantity_to_match}, TradeInfo{best_bid_price, Side::Sell, quantity_to_match}});
            }
        }
        return trades;
    }
};

int main() { return 0; }