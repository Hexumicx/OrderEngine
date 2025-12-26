#include "engine.hpp"

#include <list>
#include <map>

void Engine::match_buy_order(Order& order) {
    auto match_it = asks.begin();
    while (match_it != asks.end() && order.quantity > 0) {
        if (match_it->first > order.price) break;  // No more matching possible

        auto& ask_list = match_it->second;
        auto ask_it = ask_list.begin();

        while (ask_it != ask_list.end() && order.quantity > 0) {
            if (ask_it->quantity > order.quantity) {
                ask_it->quantity -= order.quantity;
                order.quantity = 0;
            } else {
                order.quantity -= ask_it->quantity;
                ask_it = ask_list.erase(ask_it);
            }
        }

        if (ask_list.empty()) {
            match_it = asks.erase(match_it);
        } else {
            ++match_it;
        }
    }
    if (order.quantity > 0) {
        bids[order.price].push_back(order);
    }
}

void Engine::match_sell_order(Order& order) {
    auto match_it = bids.rbegin();
    while (match_it != bids.rend() && order.quantity > 0) {
        if (match_it->first < order.price) break;  // No more matching possible

        auto& bid_list = match_it->second;
        auto bid_it = bid_list.begin();

        while (bid_it != bid_list.end() && order.quantity > 0) {
            if (bid_it->quantity > order.quantity) {
                bid_it->quantity -= order.quantity;
                order.quantity = 0;
            } else {
                order.quantity -= bid_it->quantity;
                bid_it = bid_list.erase(bid_it);
            }
        }

        if (bid_list.empty()) {
            auto to_erase = std::next(match_it).base();
            bids.erase(to_erase);
            match_it = std::make_reverse_iterator(to_erase);
        } else {
            ++match_it;
        }
    }
    if (order.quantity > 0) {
        asks[order.price].push_back(order);
    }
}

void Engine::match_order(Order& order) {
    if (order.type == "buy")
        match_buy_order(order);
    else
        match_sell_order(order);
}