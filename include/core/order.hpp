#pragma once
#include <cassert>
#include <stdexcept>

#include "common.hpp"

namespace engine {

struct Order {
    Order(OrderId id, Price p, Side s, OrderType type, Quantity qty) noexcept : order_id(id), price(p), side(s), order_type(type), quantity(qty), remaining_quantity(qty) {}

    OrderId order_id;
    Price price;
    Side side;
    OrderType order_type;
    Quantity quantity;
    Quantity remaining_quantity;
    Order* prev_order = nullptr;
    Order* nxt_order = nullptr;

    void Fill(Quantity quantity) {
        assert(quantity <= remaining_quantity);
        remaining_quantity -= quantity;
    }

    bool IsFilled() const noexcept { return remaining_quantity == 0; }
};

struct PriceLevel {
    void AddOrder(Order* order) {
        order->nxt_order = nullptr;
        if (tail == nullptr) {
            order->prev_order = nullptr;
            head = order;
            tail = order;
        } else {
            order->prev_order = tail;
            tail->nxt_order = order;
            tail = order;
        }
    }
    void PopHead() {
        assert(head != nullptr);
        head = head->nxt_order;
        if (head != nullptr) {
            head->prev_order = nullptr;
        } else {
            tail = nullptr;
        }
    }
    void RemoveOrder(Order* order) {
        if (order->prev_order != nullptr) {
            order->prev_order->nxt_order = order->nxt_order;
        } else {
            head = order->nxt_order;
        }
        if (order->nxt_order != nullptr) {
            order->nxt_order->prev_order = order->prev_order;
        } else {
            tail = order->prev_order;
        }
    }

    bool Empty() const noexcept { return tail == nullptr; }

    Order* head = nullptr;
    Order* tail = nullptr;
    uint64_t total_volume = 0;
};

}  // namespace engine