#include "engine.hpp"

#include <iostream>
#include <string>

void Engine::match_buy_order(Order& order) {
    auto match_it = asks.begin();
    while (match_it != asks.end() && order.quantity > 0) {
        if (match_it->first > order.price) break;  // No more matching possible

        PriceLevel& ask_list = match_it->second;
        auto ask_it = ask_list.cbegin();

        while (ask_it != ask_list.cend() && order.quantity > 0) {
            if (ask_it->quantity > order.quantity) {
                ask_list.consume_front(order.quantity);
                order.quantity = 0;
            } else {
                order.quantity -= ask_it->quantity;
                order_map.erase(ask_it->order_id);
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
        order_map[order.order_id] = std::prev(bids[order.price].cend());
    }
}

void Engine::match_sell_order(Order& order) {
    auto match_it = bids.begin();
    while (match_it != bids.end() && order.quantity > 0) {
        if (match_it->first < order.price) break;  // No more matching possible

        auto& bid_list = match_it->second;
        auto bid_it = bid_list.cbegin();

        while (bid_it != bid_list.cend() && order.quantity > 0) {
            if (bid_it->quantity > order.quantity) {
                bid_list.consume_front(order.quantity);
                order.quantity = 0;
            } else {
                order.quantity -= bid_it->quantity;
                order_map.erase(bid_it->order_id);
                bid_it = bid_list.erase(bid_it);
            }
        }

        if (bid_list.empty()) {
            match_it = bids.erase(match_it);
        } else {
            ++match_it;
        }
    }
    if (order.quantity > 0) {
        asks[order.price].push_back(order);
        order_map[order.order_id] = std::prev(asks[order.price].cend());
    }
}

void Engine::remove_order(int order_id) {
    auto target_it = order_map.find(order_id);
    if (target_it == order_map.end()) {
        std::cerr << "Order ID " << order_id << " not found." << std::endl;
        return;
    }

    Side side = target_it->second->side;
    int price = target_it->second->price;
    if (side == Side::BUY) {
        auto order_list = bids.find(price);
        if (order_list == bids.end()) {
            std::cerr << "Order price level not found." << std::endl;
            return;
        }

        order_list->second.erase(target_it->second);
        if (order_list->second.empty()) {
            bids.erase(price);
        }
        order_map.erase(target_it);

    } else if (side == Side::SELL) {
        auto order_list = asks.find(price);
        if (order_list == asks.end()) {
            std::cerr << "Order price level not found." << std::endl;
            return;
        }

        order_list->second.erase(target_it->second);
        if (order_list->second.empty()) {
            asks.erase(price);
        }
        order_map.erase(target_it);
    } else {
        std::cerr << "Unknown order side." << std::endl;
    }
}

void Engine::match_order(Order& order) {
    if (order.side == Side::BUY)
        match_buy_order(order);
    else if (order.side == Side::SELL)
        match_sell_order(order);
    else
        std::cerr << "Unknown order side." << std::endl;
}

void Engine::print_order_book() const {
    std::cout << "Order Book:" << std::endl;
    std::cout << "Bids:" << std::endl;
    for (const auto& [price, orders] : bids) {
        for (const auto& order : orders) {
            std::cout << "Price: " << price << ", Quantity: " << order.quantity << ", Timestamp: " << order.timestamp << std::endl;
        }
    }
    std::cout << "Asks:" << std::endl;
    for (const auto& [price, orders] : asks) {
        for (const auto& order : orders) {
            std::cout << "Price: " << price << ", Quantity: " << order.quantity << ", Timestamp: " << order.timestamp << std::endl;
        }
    }
}

void Engine::print_order_book_levels() const {
    std::cout << "Order Book Levels:" << std::endl;
    std::cout << "Bids:" << std::endl;
    for (const auto& [price, level] : bids) {
        std::cout << "Price: " << price << ", Total Quantity: " << level.get_quantity() << std::endl;
    }
    std::cout << "Asks:" << std::endl;
    for (const auto& [price, level] : asks) {
        std::cout << "Price: " << price << ", Total Quantity: " << level.get_quantity() << std::endl;
    }
}