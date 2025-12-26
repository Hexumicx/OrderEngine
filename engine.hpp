#pragma once
#include <map>
#include <list>
#include "order.hpp"

class Engine {
    void match_buy_order(Order& order);
    void match_sell_order(Order& order);
public:
    std::map<int, std::list<Order>> bids; // price -> list of buy orders
    std::map<int, std::list<Order>> asks; // price -> list of sell orders

    void match_order(Order& order);
};