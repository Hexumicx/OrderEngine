#include "pricelevel.hpp"

#include <iostream>

void PriceLevel::push_back(const Order& order) {
    orders.push_back(order);
    quantity += order.quantity;
}

std::list<Order>::const_iterator PriceLevel::erase(std::list<Order>::const_iterator it) {
    if (it == orders.cend()) return it;
    quantity -= it->quantity;
    it = orders.erase(it);
    return it;
}

uint64_t PriceLevel::consume_front(uint64_t qty) {
    orders.front().quantity -= qty;
    quantity -= qty;
    return qty;
}

void PriceLevel::print_all() const {
    for (const auto& order : orders) {
        std::cout << "Order ID: " << order.order_id << ", Price: " << order.price << ", Quantity: " << order.quantity << ", Timestamp: " << order.timestamp
                  << ", Side: " << (order.side == Side::BUY ? "BUY" : "SELL") << std::endl;
    }
}