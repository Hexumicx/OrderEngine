#pragma once
#include <map>
#include <list>
#include "order.hpp"
#include "pricelevel.hpp"

class Engine {
    void match_buy_order(Order& order);
    void match_sell_order(Order& order);
public:
    std::map<uint64_t, PriceLevel, std::greater<uint64_t>> bids; // price -> list of buy orders
    std::map<uint64_t, PriceLevel> asks; // price -> list of sell orders
    std::map<uint64_t, std::list<Order>::const_iterator> order_map; // order_id -> iterator to the order in bids or asks

    void remove_order(int order_id);
    void match_order(Order& order);
    void print_order_book() const;
    void print_order_book_levels() const;
};