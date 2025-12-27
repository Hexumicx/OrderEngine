#pragma once
#include <list>

#include "order.hpp"

class PriceLevel {
    uint64_t quantity;
    std::list<Order> orders;

   public:
    PriceLevel() : quantity(0) {}

    void push_back(const Order& order);
    bool empty() const { return orders.empty(); }
    uint64_t consume_front(uint64_t qty);

    uint64_t get_quantity() const { return quantity; }
    void print_all() const;
    auto cbegin() const { return orders.cbegin(); }
    auto cend() const { return orders.cend(); }
    auto begin() const { return orders.cbegin(); }
    auto end() const { return orders.cend(); }
    std::list<Order>::const_iterator erase(std::list<Order>::const_iterator it);
};