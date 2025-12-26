#pragma once
#include <string>

struct Order{
    int order_id;
    int price;
    float timestamp;
    int quantity;
    std::string type; // "buy" or "sell"
    
    Order(int id, int p, float time, int qty, const std::string& t)
        : order_id(id), price(p), timestamp(time), quantity(qty), type(t) {}
};