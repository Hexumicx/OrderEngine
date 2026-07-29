#pragma once
#include <list>
#include <stdexcept>

#include "common.hpp"

namespace engine {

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

}  // namespace engine